#include "jni_references.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace jnivm {
// Encoded handles are also read by the guest ABI boundary.
void* my_segment[100000] = {};
int g_jni_ref_index = 1;
}  // namespace jnivm

namespace jnivm::internal {

enum class SegmentType : uint8_t {
  kEmpty = 0,
  kObject = 1,
  kClass = 2,
  kString = 3,
  kArray = 4,
};

struct LocalRefEntry {
  jobject object;
  uint32_t count;
};
// Most local frames hold only a handful of references, where a linear scan is
// cheaper than hashing. Large frames switch to an index map so creating or
// deleting tens of thousands of references stays linear.
struct LocalFrame {
  static constexpr std::size_t kLinearLimit = 16;
  std::vector<LocalRefEntry> entries;
  std::unordered_map<jobject, std::size_t> index;
  bool indexed = false;

  void clear() {
    entries.clear();
    index.clear();
    indexed = false;
  }
};
thread_local std::vector<LocalFrame> g_local_frames;
thread_local std::vector<LocalFrame> g_local_frame_pool;
std::recursive_mutex g_jni_state_mutex;
std::unique_ptr<Object> g_object_slots[kJniSegmentCapacity];
std::unique_ptr<PseudoArray> g_array_slots[kJniSegmentCapacity];
uint32_t g_slot_ref_counts[kJniSegmentCapacity] = {};
std::unordered_map<jobject, uint32_t> g_raw_ref_counts;
uint8_t g_singleton_slots[kJniSegmentCapacity] = {};
std::shared_ptr<void> g_segment_owners[kJniSegmentCapacity];
// One handle per Class. Class slots are never freed, so the table holds at
// most one slot per distinct class.
std::unordered_map<const Class*, jclass> g_class_handles;
std::unordered_map<std::string, jobject> g_singleton_objects;
std::unordered_map<std::string, std::shared_ptr<Class>> g_fallback_classes;
static std::atomic<uint8_t> g_segment_types[kJniSegmentCapacity] = {};
std::vector<int> g_free_slots;

static bool g_shutting_down_jnivm = false;

struct JniVmShutdownHook {
  JniVmShutdownHook() {
    std::atexit([]() { g_shutting_down_jnivm = true; });
  }
};
static JniVmShutdownHook g_shutdown_hook;

bool TraceEnabled() {
  static const bool enabled = std::getenv("MOCKTAIL_JNI_TRACE") != nullptr;
  return enabled;
}

jobject JniHandleFromIndex(uint32_t index) {
  return reinterpret_cast<jobject>(static_cast<uintptr_t>(index)
                                   << kJniHandleShift);
}

uint32_t JniIndexFromHandle(jobject obj) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj) >>
                               kJniHandleShift);
}

bool IsSegmentHandle(jobject obj) {
  const uintptr_t value = reinterpret_cast<uintptr_t>(obj);
  return value != 0 && (value & 0xffff) == 0 &&
         (value >> kJniHandleShift) < kJniSegmentCapacity;
}

bool IsStringHandle(jobject obj) {
  if (!IsSegmentHandle(obj)) return false;
  const uint32_t index = JniIndexFromHandle(obj);
  return index > 0 && index < kJniSegmentCapacity &&
         g_segment_types[index].load(std::memory_order_acquire) ==
             static_cast<uint8_t>(SegmentType::kString);
}

LocalFrame TakeLocalFrame() {
  LocalFrame frame;
  if (!g_local_frame_pool.empty()) {
    frame = std::move(g_local_frame_pool.back());
    g_local_frame_pool.pop_back();
    frame.clear();
  }
  return frame;
}

void IndexLocalFrame(LocalFrame& frame) {
  frame.index.reserve(frame.entries.size() * 2);
  for (std::size_t i = 0; i < frame.entries.size(); ++i) {
    frame.index.emplace(frame.entries[i].object, i);
  }
  frame.indexed = true;
}

void EnsureLocalFrame() {
  if (g_local_frames.empty()) {
    g_local_frames.push_back(TakeLocalFrame());
  }
}

void RegisterLocalRef(jobject obj) {
  if (obj == nullptr) {
    return;
  }
  EnsureLocalFrame();
  LocalFrame& frame = g_local_frames.back();
  if (frame.indexed) {
    auto it = frame.index.find(obj);
    if (it != frame.index.end()) {
      ++frame.entries[it->second].count;
      return;
    }
    it = frame.index.emplace(obj, frame.entries.size()).first;
    frame.entries.push_back({obj, 1});
    return;
  }
  for (LocalRefEntry& entry : frame.entries) {
    if (entry.object == obj) {
      ++entry.count;
      return;
    }
  }
  frame.entries.push_back({obj, 1});
  if (frame.entries.size() > LocalFrame::kLinearLimit) {
    IndexLocalFrame(frame);
  }
}

void UnregisterLocalRef(jobject obj) {
  if (obj == nullptr) {
    return;
  }
  for (auto frame = g_local_frames.rbegin(); frame != g_local_frames.rend();
       ++frame) {
    if (frame->indexed) {
      auto it = frame->index.find(obj);
      if (it == frame->index.end()) continue;
      const std::size_t index = it->second;
      if (--frame->entries[index].count != 0) return;
      const LocalRefEntry moved = frame->entries.back();
      frame->entries[index] = moved;
      frame->entries.pop_back();
      frame->index.erase(it);
      if (index < frame->entries.size()) {
        frame->index[moved.object] = index;
      }
      return;
    }
    for (auto it = frame->entries.begin(); it != frame->entries.end(); ++it) {
      if (it->object == obj) {
        if (--it->count == 0) {
          *it = frame->entries.back();
          frame->entries.pop_back();
        }
        return;
      }
    }
  }
}

// A detached thread can no longer use its local references, so they go the
// way ART drops them on detach.
void ReleaseThreadLocalRefs() {
  std::vector<LocalFrame> frames = std::move(g_local_frames);
  g_local_frames.clear();
  g_local_frame_pool.clear();
  for (const LocalFrame& frame : frames) {
    for (const auto& entry : frame.entries) {
      for (uint32_t i = 0; i < entry.count; ++i) {
        ReleaseJniReference(entry.object);
      }
    }
  }
}

void RetainJniReference(jobject obj) {
  if (obj == nullptr) {
    return;
  }
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (IsSegmentHandle(obj)) {
    const uint32_t index = JniIndexFromHandle(obj);
    if (index > 0 && index < kJniSegmentCapacity) {
      ++g_slot_ref_counts[index];
      return;
    }
  }
  ++g_raw_ref_counts[obj];
}

void ReportHandleTableFull();

int AllocateSlotIndexLocked() {
  if (!g_free_slots.empty()) {
    const int index = g_free_slots.back();
    g_free_slots.pop_back();
    return index;
  }
  if (g_jni_ref_index > 0 &&
      static_cast<uint32_t>(g_jni_ref_index) < kJniSegmentCapacity) {
    return g_jni_ref_index++;
  }
  ReportHandleTableFull();
  return 0;
}

void ClearSlotLocked(uint32_t index) {
  g_segment_types[index].store(static_cast<uint8_t>(SegmentType::kEmpty),
                               std::memory_order_release);
  my_segment[index] = nullptr;
  g_segment_owners[index].reset();
  g_singleton_slots[index] = 0;
  g_slot_ref_counts[index] = 0;
}

void FreeSlotLocked(uint32_t index) {
  ClearSlotLocked(index);
  g_free_slots.push_back(static_cast<int>(index));
}

std::shared_ptr<Class> FallbackClassForName(const std::string& class_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  auto it = g_fallback_classes.find(class_name);
  if (it != g_fallback_classes.end()) {
    return it->second;
  }
  auto cls = std::make_shared<Class>(class_name);
  g_fallback_classes[class_name] = cls;
  return cls;
}

std::shared_ptr<Class> ClassFromJClass(jclass clazz) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (!clazz) {
    return nullptr;
  }
  const uint32_t index = JniIndexFromHandle(reinterpret_cast<jobject>(clazz));
  Class* cls = nullptr;
  if (IsSegmentHandle(reinterpret_cast<jobject>(clazz)) && index > 0 &&
      index < kJniSegmentCapacity) {
    cls = reinterpret_cast<Class*>(my_segment[index]);
    if (g_segment_owners[index]) {
      return std::static_pointer_cast<Class>(g_segment_owners[index]);
    }
  } else {
    cls = reinterpret_cast<Class*>(clazz);
  }
  if (!cls) {
    return nullptr;
  }
  return FallbackClassForName(cls->GetName());
}

jclass StoreClass(std::shared_ptr<Class> cls) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (!cls) {
    return nullptr;
  }
  Class* raw_ptr = cls.get();
  if (const auto cached = g_class_handles.find(raw_ptr);
      cached != g_class_handles.end()) {
    return cached->second;
  }
  int index = AllocateSlotIndexLocked();
  if (index <= 0) {
    return nullptr;
  }
  my_segment[index] = raw_ptr;
  g_segment_owners[index] = std::move(cls);
  g_slot_ref_counts[index] = 0;
  g_segment_types[index].store(static_cast<uint8_t>(SegmentType::kClass),
                               std::memory_order_release);
  jclass handle = reinterpret_cast<jclass>(
      JniHandleFromIndex(static_cast<uint32_t>(index)));
  g_class_handles.emplace(raw_ptr, handle);
  return handle;
}

jobject StoreObject(std::unique_ptr<Object> object, bool is_string) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  int index = AllocateSlotIndexLocked();
  if (index <= 0) {
    return nullptr;
  }
  jobject handle =
      JniHandleFromIndex(static_cast<uint32_t>(index));
  my_segment[index] = object.get();
  g_object_slots[index] = std::move(object);
  g_slot_ref_counts[index] = 1;
  g_segment_types[index].store(
      static_cast<uint8_t>(is_string ? SegmentType::kString
                                     : SegmentType::kObject),
      std::memory_order_release);
  RegisterLocalRef(handle);
  return handle;
}

void ReleaseJniReference(jobject obj) {
  if (obj == nullptr || g_shutting_down_jnivm) {
    return;
  }
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (g_shutting_down_jnivm) {
    return;
  }
  if (IsSegmentHandle(obj)) {
    const uint32_t index = JniIndexFromHandle(obj);
    if (index == 0 || index >= kJniSegmentCapacity) {
      return;
    }
    uint32_t& count = g_slot_ref_counts[index];
    if (count == 0) {
      return;
    }
    if (--count > 0) {
      return;
    }
    const uint8_t type = g_segment_types[index].load(std::memory_order_acquire);
    if (type == static_cast<uint8_t>(SegmentType::kEmpty) ||
        type == static_cast<uint8_t>(SegmentType::kClass)) {
      return;
    }
    if (g_singleton_slots[index] != 0) {
      return;
    }
    if (type == static_cast<uint8_t>(SegmentType::kArray)) {
      std::unique_ptr<PseudoArray> dying = std::move(g_array_slots[index]);
      ClearSlotLocked(index);
      g_free_slots.push_back(static_cast<int>(index));
      if (dying != nullptr) {
        std::vector<jobject> elements = std::move(dying->objects);
        // Release after detaching the array: elements may recursively erase
        // other arrays. Keep dying alive until those releases have completed.
        for (jobject element : elements) {
          ReleaseJniReference(element);
        }
      }
      return;
    }
    std::unique_ptr<Object> dying = std::move(g_object_slots[index]);
    ClearSlotLocked(index);
    g_free_slots.push_back(static_cast<int>(index));
    // dying destroys the object and releases its object fields after the slot
    // is already reusable, matching the previous storage-erase order.
    return;
  }
  auto ref_it = g_raw_ref_counts.find(obj);
  if (ref_it == g_raw_ref_counts.end()) {
    return;
  }
  if (ref_it->second > 1) {
    --ref_it->second;
    return;
  }
  g_raw_ref_counts.erase(ref_it);
}

PseudoJavaObject* PseudoObjectFromRef(jobject obj) {
  if (__builtin_expect(obj == nullptr, 0)) {
    return nullptr;
  }
  if (!IsSegmentHandle(obj)) {
    return nullptr;
  }
  const uint32_t index = JniIndexFromHandle(obj);
  if (__builtin_expect(index > 0 && index < kJniSegmentCapacity, 1)) {
    const uint8_t type = g_segment_types[index].load(std::memory_order_acquire);
    if (type == static_cast<uint8_t>(SegmentType::kObject) ||
        type == static_cast<uint8_t>(SegmentType::kString)) {
      void* raw_ptr = my_segment[index];
      if (__builtin_expect(raw_ptr != nullptr, 1)) {
        return static_cast<PseudoJavaObject*>(
            reinterpret_cast<Object*>(raw_ptr));
      }
    }
  }
  return nullptr;
}

jobject MakeObjectForClass(const std::string& class_name) {
  auto cls = FallbackClassForName(class_name);
  return StoreObject(std::make_unique<PseudoJavaObject>(std::move(cls)));
}

jobject MakeObject(jclass clazz) {
  auto cls = ClassFromJClass(clazz);
  if (!cls) {
    cls = FallbackClassForName("java/lang/Object");
  }
  return StoreObject(std::make_unique<PseudoJavaObject>(std::move(cls)));
}

jobject SingletonObject(const std::string& class_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  auto it = g_singleton_objects.find(class_name);
  if (it != g_singleton_objects.end()) {
    return it->second;
  }
  jobject object = MakeObjectForClass(class_name);
  g_singleton_objects[class_name] = object;
  if (IsSegmentHandle(object)) {
    const uint32_t index = JniIndexFromHandle(object);
    if (index > 0 && index < kJniSegmentCapacity) {
      g_singleton_slots[index] = 1;
    }
  }
  return object;
}

std::string_view ObjectClassName(jobject obj) {
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (!pseudo_object) {
    return {};
  }
  const std::shared_ptr<Class>& cls = pseudo_object->GetClass();
  if (!cls) {
    return {};
  }
  return cls->GetName();
}

void MarkSingletonHandle(jobject obj) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (!IsSegmentHandle(obj)) return;
  const uint32_t index = JniIndexFromHandle(obj);
  if (index > 0 && index < kJniSegmentCapacity) {
    g_singleton_slots[index] = 1;
  }
}

size_t LiveObjectSlotCountLocked() {
  size_t count = 0;
  const int limit = std::min<int>(g_jni_ref_index, kJniSegmentCapacity);
  for (int i = 1; i < limit; ++i) {
    const uint8_t type = g_segment_types[i].load(std::memory_order_relaxed);
    if (type == static_cast<uint8_t>(SegmentType::kObject) ||
        type == static_cast<uint8_t>(SegmentType::kString)) {
      ++count;
    }
  }
  return count;
}

size_t LiveArraySlotCountLocked() {
  size_t count = 0;
  const int limit = std::min<int>(g_jni_ref_index, kJniSegmentCapacity);
  for (int i = 1; i < limit; ++i) {
    if (g_segment_types[i].load(std::memory_order_relaxed) ==
        static_cast<uint8_t>(SegmentType::kArray)) {
      ++count;
    }
  }
  return count;
}

// Logs once per process which classes hold the live handles, so the leak
// behind a later null FindClass or NewStringUTF can be named.
void ReportHandleTableFull() {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  static bool reported = false;
  if (reported) {
    return;
  }
  reported = true;
  std::unordered_map<std::string_view, std::size_t> live_by_class;
  const int limit = std::min<int>(g_jni_ref_index, kJniSegmentCapacity);
  for (int i = 1; i < limit; ++i) {
    const uint8_t type = g_segment_types[i].load(std::memory_order_relaxed);
    if (type != static_cast<uint8_t>(SegmentType::kObject) &&
        type != static_cast<uint8_t>(SegmentType::kString)) {
      continue;
    }
    jobject handle = JniHandleFromIndex(static_cast<uint32_t>(i));
    std::string_view name = ObjectClassName(handle);
    ++live_by_class[name.empty() ? std::string_view("<unknown>") : name];
  }
  std::vector<std::pair<std::string_view, std::size_t>> ranked(
      live_by_class.begin(), live_by_class.end());
  const std::size_t shown = std::min<std::size_t>(ranked.size(), 10);
  std::partial_sort(ranked.begin(), ranked.begin() + shown, ranked.end(),
                    [](const auto& a, const auto& b) {
                      return a.second > b.second;
                    });
  fprintf(stderr,
          "[JNI] handle table full (%u slots): %zu objects, %zu classes, "
          "%zu arrays live; new objects return null\n",
          kJniSegmentCapacity, LiveObjectSlotCountLocked(),
          g_class_handles.size(), LiveArraySlotCountLocked());
  for (std::size_t i = 0; i < shown; ++i) {
    fprintf(stderr, "[JNI]   %zu x %.*s\n", ranked[i].second,
            static_cast<int>(ranked[i].first.size()), ranked[i].first.data());
  }
}

PseudoArray* ArrayFromRef(jarray array) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  if (!IsSegmentHandle(reinterpret_cast<jobject>(array))) {
    return nullptr;
  }
  const uint32_t index =
      JniIndexFromHandle(reinterpret_cast<jobject>(array));
  if (index == 0 || index >= kJniSegmentCapacity) {
    return nullptr;
  }
  if (g_segment_types[index].load(std::memory_order_acquire) !=
      static_cast<uint8_t>(SegmentType::kArray)) {
    return nullptr;
  }
  return g_array_slots[index].get();
}

jbyteArray MakeByteArray(jsize len) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  auto array = std::make_unique<PseudoArray>();
  if (len > 0) {
    array->bytes.resize(static_cast<std::size_t>(len));
  }
  int index = AllocateSlotIndexLocked();
  if (index <= 0) {
    return nullptr;
  }
  jbyteArray ref = reinterpret_cast<jbyteArray>(
      JniHandleFromIndex(static_cast<uint32_t>(index)));
  my_segment[index] = array.get();
  g_array_slots[index] = std::move(array);
  g_slot_ref_counts[index] = 1;
  g_segment_types[index].store(static_cast<uint8_t>(SegmentType::kArray),
                               std::memory_order_release);
  RegisterLocalRef(reinterpret_cast<jobject>(ref));
  return ref;
}

jfloatArray MakeFloatArray(jsize len) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  auto array = std::make_unique<PseudoArray>();
  if (len > 0) {
    array->floats.resize(static_cast<std::size_t>(len));
  }
  int index = AllocateSlotIndexLocked();
  if (index <= 0) {
    return nullptr;
  }
  jfloatArray ref = reinterpret_cast<jfloatArray>(
      JniHandleFromIndex(static_cast<uint32_t>(index)));
  my_segment[index] = array.get();
  g_array_slots[index] = std::move(array);
  g_slot_ref_counts[index] = 1;
  g_segment_types[index].store(static_cast<uint8_t>(SegmentType::kArray),
                               std::memory_order_release);
  RegisterLocalRef(reinterpret_cast<jobject>(ref));
  return ref;
}

jobjectArray MakeObjectArray(jsize len, jobject init) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  auto array = std::make_unique<PseudoArray>();
  if (len > 0) {
    array->objects.resize(static_cast<std::size_t>(len), init);
    if (init != nullptr) {
      if (IsSegmentHandle(init)) {
        const uint32_t init_index = JniIndexFromHandle(init);
        if (init_index > 0 && init_index < kJniSegmentCapacity) {
          g_slot_ref_counts[init_index] += static_cast<uint32_t>(len);
        }
      } else {
        g_raw_ref_counts[init] += static_cast<uint32_t>(len);
      }
    }
  }
  int index = AllocateSlotIndexLocked();
  if (index <= 0) {
    return nullptr;
  }
  jobjectArray ref = reinterpret_cast<jobjectArray>(
      JniHandleFromIndex(static_cast<uint32_t>(index)));
  my_segment[index] = array.get();
  g_array_slots[index] = std::move(array);
  g_slot_ref_counts[index] = 1;
  g_segment_types[index].store(static_cast<uint8_t>(SegmentType::kArray),
                               std::memory_order_release);
  RegisterLocalRef(reinterpret_cast<jobject>(ref));
  return ref;
}

PseudoJavaObject::~PseudoJavaObject() {
  for (std::uint8_t i = 0; i < inline_field_count; ++i) {
    if (inline_fields[i].kind == FieldKind::kObject &&
        inline_fields[i].object != nullptr) {
      ReleaseJniReference(inline_fields[i].object);
    }
  }
  for (const FieldEntry& entry : extra_fields) {
    if (entry.kind == FieldKind::kObject && entry.object != nullptr) {
      ReleaseJniReference(entry.object);
    }
  }
}

jobject NewLocalJniReference(jobject obj) {
  if (obj != nullptr) {
    RetainJniReference(obj);
    RegisterLocalRef(obj);
  }
  return obj;
}

void DeleteLocalJniReference(jobject obj) {
  UnregisterLocalRef(obj);
  ReleaseJniReference(obj);
}

void PushLocalJniFrame() {
  EnsureLocalFrame();
  g_local_frames.push_back(TakeLocalFrame());
}

jobject PopLocalJniFrame(jobject result) {
  EnsureLocalFrame();
  RetainJniReference(result);
  LocalFrame frame = std::move(g_local_frames.back());
  if (g_local_frames.size() > 1) {
    g_local_frames.pop_back();
  } else {
    g_local_frames.back().clear();
  }
  for (const LocalRefEntry& entry : frame.entries) {
    for (uint32_t i = 0; i < entry.count; ++i) {
      ReleaseJniReference(entry.object);
    }
  }
  RegisterLocalRef(result);
  if (g_local_frame_pool.size() < 8) {
    frame.clear();
    g_local_frame_pool.push_back(std::move(frame));
  }
  return result;
}

}  // namespace jnivm::internal
