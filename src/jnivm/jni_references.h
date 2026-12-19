#ifndef MOCKTAIL_JNIVM_JNI_REFERENCES_H_
#define MOCKTAIL_JNIVM_JNI_REFERENCES_H_

#include <string_view>
#include <unordered_set>

#include "jnivm/jnivm.h"

namespace jnivm::internal {

// Shared by reference ownership and object/field access. Callers retaining a
// raw PseudoJavaObject pointer must keep its JNI reference alive.
extern std::recursive_mutex g_jni_state_mutex;

inline constexpr uint32_t kJniSegmentCapacity = 100000;
inline constexpr uint32_t kJniHandleShift = 16;

enum class FieldKind : std::uint8_t {
  kObject,
  kInt,
  kLong,
  kFloat,
  kBoolean,
};

struct FieldEntry {
  const char* name;
  FieldKind kind;
  union {
    jobject object;
    jint i;
    jlong j;
    jfloat f;
    jboolean z;
  };
};

struct PseudoArray {
  std::vector<jbyte> bytes;
  std::vector<jfloat> floats;
  std::vector<jobject> objects;
};

struct PseudoJavaObject : Object {
  explicit PseudoJavaObject(std::shared_ptr<Class> cls)
      : Object(std::move(cls)) {}

  ~PseudoJavaObject() override;

  // Most objects hold only a handful of fields. Keep those inline and spill
  // only the rare larger objects, avoiding one hash table per primitive type.
  static constexpr std::size_t kInlineFieldCount = 4;
  FieldEntry inline_fields[kInlineFieldCount];
  std::uint8_t inline_field_count = 0;
  std::vector<FieldEntry> extra_fields;
};

bool TraceEnabled();
void RegisterLocalRef(jobject obj);
void UnregisterLocalRef(jobject obj);
void ReleaseThreadLocalRefs();
void RetainJniReference(jobject obj);
void ReleaseJniReference(jobject obj);
jobject NewLocalJniReference(jobject obj);
void DeleteLocalJniReference(jobject obj);
void PushLocalJniFrame();
jobject PopLocalJniFrame(jobject result);
std::shared_ptr<Class> FallbackClassForName(const std::string& name);
std::shared_ptr<Class> ClassFromJClass(jclass clazz);
jclass StoreClass(std::shared_ptr<Class> cls);
jobject StoreObject(std::unique_ptr<Object> object, bool is_string = false);
PseudoJavaObject* PseudoObjectFromRef(jobject obj);
bool IsSegmentHandle(jobject obj);
bool IsStringHandle(jobject obj);
jobject MakeObjectForClass(const std::string& name);
jobject MakeObject(jclass clazz);
jobject SingletonObject(const std::string& name);
// Marks a VM-owned handle so detaching its creating thread does not free it.
void MarkSingletonHandle(jobject obj);
std::string_view ObjectClassName(jobject obj);
PseudoArray* ArrayFromRef(jarray array);
jbyteArray MakeByteArray(jsize len);
jfloatArray MakeFloatArray(jsize len);
jobjectArray MakeObjectArray(jsize len, jobject init);

}  // namespace jnivm::internal
#endif
