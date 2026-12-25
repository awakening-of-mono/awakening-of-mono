#pragma once
// The phone's side of the on-screen touch pad: its vibrator and the display's cutouts, through AomActivity. Every call
// reaches Java, so each runs on the thread's own stack (androidOnThreadStack).
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <SDL.h>
#include <jni.h>

#include "../platform/android_lifecycle_backend.h"

namespace kernel {
namespace touchpad {

template <class F> inline void withActivityClass(F&& fn) {
    ::kernel::platform::androidOnThreadStack([&] {
        JNIEnv* const env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
        jobject const activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (!env || !activity)
            return;
        jclass const cls = env->GetObjectClass(activity);
        fn(env, cls);
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        }
        env->DeleteLocalRef(cls);
        env->DeleteLocalRef(activity);
    });
}

// The phone's motor at level 1..255 for ms; level 0 stops it, ms 0 is the light tick. False: it has none.
inline bool phoneVibrate(int level, int ms) {
    bool ok = false;
    withActivityClass([&](JNIEnv* env, jclass cls) {
        if (jmethodID const m = env->GetStaticMethodID(cls, "vibrate", "(II)Z"))
            ok = env->CallStaticBooleanMethod(cls, m, level, ms) == JNI_TRUE;
    });
    return ok;
}

// The window's unsafe left, top, right and bottom in pixels.
inline void phoneInsets(float (&inset)[4]) {
    withActivityClass([&](JNIEnv* env, jclass cls) {
        jmethodID const m = env->GetStaticMethodID(cls, "safeInsets", "()[I");
        jintArray const a = m ? static_cast<jintArray>(env->CallStaticObjectMethod(cls, m)) : nullptr;
        if (!a || env->GetArrayLength(a) != 4)
            return;
        jint v[4];
        env->GetIntArrayRegion(a, 0, 4, v);
        for (int i = 0; i < 4; ++i)
            inset[i] = static_cast<float>(v[i]);
        env->DeleteLocalRef(a);
    });
}

}  // namespace touchpad
}  // namespace kernel
#endif
