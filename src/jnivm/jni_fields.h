#ifndef MOCKTAIL_JNIVM_JNI_FIELDS_H_
#define MOCKTAIL_JNIVM_JNI_FIELDS_H_

#include <jni.h>

namespace jnivm::internal {

// Field names are interned for the lifetime of the process. Object getters
// return independently owned local references; setters retain their values.
jfieldID StoreFieldId(const char* name);
const char* FieldIdName(jfieldID field_id);
void SetStaticObjectFieldRaw(const char* name, jobject value);
jobject StaticObjectFieldValue(const char* name);
void SetObjectFieldRaw(jobject obj, const char* name, jobject value);
void SetIntFieldRaw(jobject obj, const char* name, jint value);
void SetLongFieldRaw(jobject obj, const char* name, jlong value);
void SetFloatFieldRaw(jobject obj, const char* name, jfloat value);
void SetBooleanFieldRaw(jobject obj, const char* name, jboolean value);
jobject ObjectFieldValue(jobject obj, const char* name);
jint IntFieldValue(jobject obj, const char* name);
jlong LongFieldValue(jobject obj, const char* name);
jfloat FloatFieldValue(jobject obj, const char* name);
jboolean BooleanFieldValue(jobject obj, const char* name);

// JNI field ids already point at interned names, so the hot accessors skip
// the global name lookup.
void SetObjectFieldId(jobject obj, jfieldID name, jobject value);
void SetIntFieldId(jobject obj, jfieldID name, jint value);
void SetLongFieldId(jobject obj, jfieldID name, jlong value);
void SetFloatFieldId(jobject obj, jfieldID name, jfloat value);
void SetBooleanFieldId(jobject obj, jfieldID name, jboolean value);
jobject ObjectFieldIdValue(jobject obj, jfieldID name);
jint IntFieldIdValue(jobject obj, jfieldID name);
jlong LongFieldIdValue(jobject obj, jfieldID name);
jfloat FloatFieldIdValue(jobject obj, jfieldID name);
jboolean BooleanFieldIdValue(jobject obj, jfieldID name);

}  // namespace jnivm::internal
#endif
