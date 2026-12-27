#pragma once

#ifdef __ANDROID__
#include <android_native_app_glue.h>
#include <jni.h>
#include <string>

extern "C" struct android_app* GetAndroidApp(void);

namespace drag {

// Java calls of one block: attaches the thread, frees every local reference at the end and never leaves an exception behind
class JniScope {
public:
    // Set from the main thread at the start: other threads can outlive the android_app of a closed game
    static JavaVM*& Vm() {
        static JavaVM* vm = nullptr;
        return vm;
    }
    static jobject Activity() { return GetAndroidApp()->activity->clazz; }

    JniScope() {
        if (Vm() == nullptr) return;
        if (Vm()->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) != JNI_OK) attached_ = Vm()->AttachCurrentThread(&env_, nullptr) == JNI_OK;
        if (env_ != nullptr) env_->PushLocalFrame(48);
    }
    ~JniScope() {
        if (env_ == nullptr) return;
        Failed();
        env_->PopLocalFrame(nullptr);
        if (attached_) Vm()->DetachCurrentThread();
    }
    JniScope(const JniScope&) = delete;
    JniScope& operator=(const JniScope&) = delete;

    bool Ok() const { return env_ != nullptr; }
    JNIEnv* operator->() const { return env_; }

    // True when the last call threw
    bool Failed() const {
        if (!env_->ExceptionCheck()) return false;
        env_->ExceptionClear();
        return true;
    }
    jmethodID Method(const char* cls, const char* name, const char* signature) const { return env_->GetMethodID(env_->FindClass(cls), name, signature); }
    jstring Text(const std::string& s) const { return env_->NewStringUTF(s.c_str()); }

    // Context.getSystemService() of the activity
    jobject Service(const char* name) const {
        jobject service = env_->CallObjectMethod(Activity(), Method("android/content/Context", "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), Text(name));
        return Failed() ? nullptr : service;
    }

private:
    JNIEnv* env_ = nullptr;
    bool attached_ = false;
};

}  // namespace drag
#endif
