#include "jni_fields.h"

#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "jni_references.h"

namespace jnivm::internal {
namespace {
// deque keeps element addresses as it grows, so the views stay valid.
std::deque<std::string> g_field_name_storage;
std::unordered_set<std::string_view> g_field_names;
std::unordered_map<std::string, jobject> g_static_object_fields;

// Looks up by view first, so a known name never allocates.
const char* InternFieldName(const char* name) {
  if (name == nullptr) return nullptr;
  const std::string_view key(name);
  if (const auto found = g_field_names.find(key); found != g_field_names.end()) {
    return found->data();
  }
  return g_field_names.insert(g_field_name_storage.emplace_back(key)).first->data();
}

FieldEntry* FindField(PseudoJavaObject* object, const char* name,
                      FieldKind kind) {
  for (std::uint8_t i = 0; i < object->inline_field_count; ++i) {
    FieldEntry& entry = object->inline_fields[i];
    if (entry.name == name && entry.kind == kind) return &entry;
  }
  for (FieldEntry& entry : object->extra_fields) {
    if (entry.name == name && entry.kind == kind) return &entry;
  }
  return nullptr;
}

FieldEntry& FieldSlot(PseudoJavaObject* object, const char* name,
                      FieldKind kind) {
  if (FieldEntry* found = FindField(object, name, kind)) return *found;
  if (object->inline_field_count < PseudoJavaObject::kInlineFieldCount) {
    FieldEntry& entry = object->inline_fields[object->inline_field_count++];
    entry.name = name;
    entry.kind = kind;
    entry.j = 0;
    return entry;
  }
  FieldEntry entry{};
  entry.name = name;
  entry.kind = kind;
  object->extra_fields.push_back(entry);
  return object->extra_fields.back();
}

void SetObjectFieldCanonical(jobject obj, const char* name, jobject value) {
  if (name == nullptr) return;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return;
  RetainJniReference(value);
  FieldEntry& slot = FieldSlot(pseudo_object, name, FieldKind::kObject);
  const jobject prev = slot.object;
  slot.object = value;
  if (prev != nullptr) {
    ReleaseJniReference(prev);
  }
}

void SetIntFieldCanonical(jobject obj, const char* name, jint value) {
  if (name == nullptr) return;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object != nullptr) {
    FieldSlot(pseudo_object, name, FieldKind::kInt).i = value;
  }
}

void SetLongFieldCanonical(jobject obj, const char* name, jlong value) {
  if (name == nullptr) return;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object != nullptr) {
    FieldSlot(pseudo_object, name, FieldKind::kLong).j = value;
  }
}

void SetFloatFieldCanonical(jobject obj, const char* name, jfloat value) {
  if (name == nullptr) return;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object != nullptr) {
    FieldSlot(pseudo_object, name, FieldKind::kFloat).f = value;
  }
}

void SetBooleanFieldCanonical(jobject obj, const char* name, jboolean value) {
  if (name == nullptr) return;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object != nullptr) {
    FieldSlot(pseudo_object, name, FieldKind::kBoolean).z = value;
  }
}

jobject ObjectFieldCanonical(jobject obj, const char* name) {
  if (name == nullptr) return nullptr;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return nullptr;
  FieldEntry* entry = FindField(pseudo_object, name, FieldKind::kObject);
  return entry == nullptr ? nullptr : NewLocalJniReference(entry->object);
}

jint IntFieldCanonical(jobject obj, const char* name) {
  if (name == nullptr) return 0;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return 0;
  FieldEntry* entry = FindField(pseudo_object, name, FieldKind::kInt);
  return entry == nullptr ? 0 : entry->i;
}

jlong LongFieldCanonical(jobject obj, const char* name) {
  if (name == nullptr) return 0;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return 0;
  FieldEntry* entry = FindField(pseudo_object, name, FieldKind::kLong);
  return entry == nullptr ? 0 : entry->j;
}

jfloat FloatFieldCanonical(jobject obj, const char* name) {
  if (name == nullptr) return 0.0f;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return 0.0f;
  FieldEntry* entry = FindField(pseudo_object, name, FieldKind::kFloat);
  return entry == nullptr ? 0.0f : entry->f;
}

jboolean BooleanFieldCanonical(jobject obj, const char* name) {
  if (name == nullptr) return JNI_FALSE;
  PseudoJavaObject* pseudo_object = PseudoObjectFromRef(obj);
  if (pseudo_object == nullptr) return JNI_FALSE;
  FieldEntry* entry = FindField(pseudo_object, name, FieldKind::kBoolean);
  return entry == nullptr ? JNI_FALSE : entry->z;
}
}  // namespace

jfieldID StoreFieldId(const char* name) {
  if (name == nullptr) return nullptr;
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return reinterpret_cast<jfieldID>(const_cast<char*>(InternFieldName(name)));
}

const char* FieldIdName(jfieldID field_id) {
  return reinterpret_cast<const char*>(field_id);
}

void SetStaticObjectFieldRaw(const char* name, jobject value) {
  if (name == nullptr) return;
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  RetainJniReference(value);
  auto& field = g_static_object_fields[name];
  const jobject previous = field;
  field = value;
  ReleaseJniReference(previous);
}

jobject StaticObjectFieldValue(const char* name) {
  if (name == nullptr) return nullptr;
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  const auto found = g_static_object_fields.find(name);
  return found == g_static_object_fields.end()
             ? nullptr
             : NewLocalJniReference(found->second);
}

void SetObjectFieldRaw(jobject obj, const char* field_name, jobject value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetObjectFieldCanonical(obj, InternFieldName(field_name), value);
}

void SetIntFieldRaw(jobject obj, const char* field_name, jint value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetIntFieldCanonical(obj, InternFieldName(field_name), value);
}

void SetLongFieldRaw(jobject obj, const char* field_name, jlong value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetLongFieldCanonical(obj, InternFieldName(field_name), value);
}

void SetFloatFieldRaw(jobject obj, const char* field_name, jfloat value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetFloatFieldCanonical(obj, InternFieldName(field_name), value);
}

void SetBooleanFieldRaw(jobject obj, const char* field_name, jboolean value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetBooleanFieldCanonical(obj, InternFieldName(field_name), value);
}

jobject ObjectFieldValue(jobject obj, const char* field_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return ObjectFieldCanonical(obj, InternFieldName(field_name));
}

jint IntFieldValue(jobject obj, const char* field_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return IntFieldCanonical(obj, InternFieldName(field_name));
}

jboolean BooleanFieldValue(jobject obj, const char* field_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return BooleanFieldCanonical(obj, InternFieldName(field_name));
}

jlong LongFieldValue(jobject obj, const char* field_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return LongFieldCanonical(obj, InternFieldName(field_name));
}

jfloat FloatFieldValue(jobject obj, const char* field_name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return FloatFieldCanonical(obj, InternFieldName(field_name));
}

void SetObjectFieldId(jobject obj, jfieldID name, jobject value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetObjectFieldCanonical(obj, FieldIdName(name), value);
}

void SetIntFieldId(jobject obj, jfieldID name, jint value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetIntFieldCanonical(obj, FieldIdName(name), value);
}

void SetLongFieldId(jobject obj, jfieldID name, jlong value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetLongFieldCanonical(obj, FieldIdName(name), value);
}

void SetFloatFieldId(jobject obj, jfieldID name, jfloat value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetFloatFieldCanonical(obj, FieldIdName(name), value);
}

void SetBooleanFieldId(jobject obj, jfieldID name, jboolean value) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  SetBooleanFieldCanonical(obj, FieldIdName(name), value);
}

jobject ObjectFieldIdValue(jobject obj, jfieldID name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return ObjectFieldCanonical(obj, FieldIdName(name));
}

jint IntFieldIdValue(jobject obj, jfieldID name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return IntFieldCanonical(obj, FieldIdName(name));
}

jlong LongFieldIdValue(jobject obj, jfieldID name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return LongFieldCanonical(obj, FieldIdName(name));
}

jfloat FloatFieldIdValue(jobject obj, jfieldID name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return FloatFieldCanonical(obj, FieldIdName(name));
}

jboolean BooleanFieldIdValue(jobject obj, jfieldID name) {
  std::lock_guard<std::recursive_mutex> lock(g_jni_state_mutex);
  return BooleanFieldCanonical(obj, FieldIdName(name));
}

}  // namespace jnivm::internal
