#pragma once
// Android CPU pacing and placement: the panel's mode follows
// frame_rate, the waits sleep instead of spinning, and the game and render threads run in an ADPF hint session so
// the scheduler keeps them on the big cores at the clock the frame needs. Nothing here changes what the game sees.
#include <SDL.h>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include "frame_rate_backend.h"
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <dirent.h>
#include <dlfcn.h>
#include <jni.h>
#include <unistd.h>
#include <cstdlib>
#include <vector>
#endif

namespace kernel {
namespace platform {

// Before a pacing spin to the perf-counter `target`: on Android a nanosleep wakes within ~0.1 ms, so it sleeps to
// 0.25 ms before the target and the spin that follows is short. Elsewhere (Windows timer granularity) it does nothing.
inline void hostSleepNear([[maybe_unused]] std::int64_t target) {
#if defined(__ANDROID__)
    const std::int64_t freq = static_cast<std::int64_t>(SDL_GetPerformanceFrequency());
    const std::int64_t left = target - static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    // A target long past (or near 0) must not reach the multiply: left * 1e6 wraps past 2.5 h of uptime.
    if (left <= 0)
        return;
    const std::int64_t ns =
        static_cast<std::int64_t>(static_cast<double>(left) * 1e9 / static_cast<double>(freq)) - 250000;
    if (ns <= 0)
        return;
    timespec ts{static_cast<time_t>(ns / 1000000000), static_cast<long>(ns % 1000000000)};
    nanosleep(&ts, nullptr);
#endif
}

#if defined(__ANDROID__) && AOM_ANDROID_APK

inline std::vector<int> androidThreadIds() {
    std::vector<int> ids;
    if (DIR* d = opendir("/proc/self/task")) {
        while (dirent* e = readdir(d))
            if (const int id = std::atoi(e->d_name); id > 0)
                ids.push_back(id);
        closedir(d);
    }
    return ids;
}

struct AndroidPerf {
    using GetManager = void* (*)();
    using CreateSession = void* (*)(void*, const std::int32_t*, std::size_t, std::int64_t);
    using UpdateTarget = int (*)(void*, std::int64_t);
    using ReportActual = int (*)(void*, std::int64_t);
    UpdateTarget updateTarget = nullptr;
    ReportActual reportActual = nullptr;
    void* session = nullptr;
    std::int64_t targetNs = 0;
    std::vector<int> beforeRenderer;
    int renderTid = 0;
    // The work of the display frame so far: from the last bgfx::frame() return to the pacing wait, per pass.
    std::uint64_t segStart = 0;
    std::uint64_t work = 0;
    float requestedHz = -1.0f;
    int displayHz = 0;
};

inline AndroidPerf& androidPerf() {
    static AndroidPerf p;
    return p;
}

// Around the renderer's init: the first thread it started that is still alive is bgfx's render thread (the driver's
// threads start after it, on it).
inline void androidPerfBeforeRenderer() {
    androidPerf().beforeRenderer = androidThreadIds();
}

inline void androidPerfAfterRenderer() {
    AndroidPerf& p = androidPerf();
    for (const int id : androidThreadIds()) {
        bool old = false;
        for (const int b : p.beforeRenderer)
            old = old || b == id;
        if (!old && (p.renderTid == 0 || id < p.renderTid))
            p.renderTid = id;
    }
    // AOM_ADPF=0: no hint session (measurement).
    const char* off = std::getenv("AOM_ADPF");
    if (off != nullptr && off[0] == '0')
        return;
    void* lib = dlopen("libandroid.so", RTLD_NOW);
    const auto getManager =
        lib ? reinterpret_cast<AndroidPerf::GetManager>(dlsym(lib, "APerformanceHint_getManager")) : nullptr;
    const auto create =
        lib ? reinterpret_cast<AndroidPerf::CreateSession>(dlsym(lib, "APerformanceHint_createSession")) : nullptr;
    p.updateTarget =
        lib ? reinterpret_cast<AndroidPerf::UpdateTarget>(dlsym(lib, "APerformanceHint_updateTargetWorkDuration"))
            : nullptr;
    p.reportActual =
        lib ? reinterpret_cast<AndroidPerf::ReportActual>(dlsym(lib, "APerformanceHint_reportActualWorkDuration"))
            : nullptr;
    void* mgr = getManager ? getManager() : nullptr;
    std::int32_t tids[2] = {static_cast<std::int32_t>(gettid()), static_cast<std::int32_t>(p.renderTid)};
    p.targetNs = 16683333;
    if (mgr != nullptr && create != nullptr && p.updateTarget != nullptr && p.reportActual != nullptr)
        p.session = create(mgr, tids, p.renderTid != 0 ? 2u : 1u, p.targetNs);
    char name[32] = "?";
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/self/task/%d/comm", p.renderTid);
    if (std::FILE* f = std::fopen(path, "r")) {
        if (std::fgets(name, sizeof(name), f) != nullptr)
            for (char* c = name; *c; ++c)
                if (*c == '\n')
                    *c = 0;
        std::fclose(f);
    }
    SDL_Log("[android-perf] hint session %s: main %d, render %d (%s)", p.session ? "on" : "unavailable",
            static_cast<int>(gettid()), p.renderTid, name);
}

// Before the frame's pacing wait.
inline void androidPerfWorkEnd() {
    AndroidPerf& p = androidPerf();
    const std::uint64_t now = SDL_GetPerformanceCounter();
    if (p.segStart != 0)
        p.work += now - p.segStart;
    p.segStart = 0;
}

// After bgfx::frame(). A presented frame reports its work against the display frame's period.
inline void androidPerfFrameDone(bool presented, std::int64_t periodNs) {
    AndroidPerf& p = androidPerf();
    p.segStart = SDL_GetPerformanceCounter();
    if (!presented)
        return;
    if (p.session != nullptr && p.work != 0) {
        if (periodNs > 0 && periodNs != p.targetNs) {
            p.targetNs = periodNs;
            p.updateTarget(p.session, periodNs);
        }
        const std::uint64_t freq = SDL_GetPerformanceFrequency();
        p.reportActual(p.session, static_cast<std::int64_t>(p.work * 1000000 / (freq / 1000)));
    }
    p.work = 0;
}

// AomActivity's static methods, on the activity's class (FindClass on a thread SDL attached sees only the system's).
inline float androidCallRefresh(float requestHz) {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env == nullptr || activity == nullptr)
        return 0.0f;
    jclass cls = env->GetObjectClass(activity);
    float hz = 0.0f;
    if (requestHz >= 0.0f) {
        if (jmethodID m = env->GetStaticMethodID(cls, "requestRefreshRate", "(F)V"))
            env->CallStaticVoidMethod(cls, m, static_cast<jfloat>(requestHz));
    } else if (jmethodID m = env->GetStaticMethodID(cls, "displayRefreshRate", "()F")) {
        hz = env->CallStaticFloatMethod(cls, m);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
    }
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return hz;
}

// Polled by dlSwap: asks for the panel mode frame_rate wants (60 and 30: a 60 Hz mode, so the vsync'd swap paces;
// Match Screen and Unlimited: the highest) and returns the display's current refresh, which SDL reads only when the
// surface changes. AOM_ANDROID_REFRESH=0 leaves the mode to the system.
inline int androidDisplayRefreshPoll() {
    AndroidPerf& p = androidPerf();
    static const bool s_keep = [] {
        const char* v = std::getenv("AOM_ANDROID_REFRESH");
        return v != nullptr && v[0] == '0';
    }();
    const FrameRateLimit l = frameRateLimit();
    const float want = (l == FrameRateLimit::Fps60 || l == FrameRateLimit::Fps30) ? 60.0f : 0.0f;
    if (!s_keep && want != p.requestedHz) {
        p.requestedHz = want;
        androidCallRefresh(want);
    }
    const float hz = androidCallRefresh(-1.0f);
    const int rounded = static_cast<int>(hz + 0.5f);
    if (rounded != p.displayHz) {
        SDL_Log("[android-perf] display %.2f Hz (asked for %s)", hz,
                s_keep ? "nothing" : (want > 0.0f ? "60" : "the highest"));
        p.displayHz = rounded;
    }
    return rounded;
}

#endif

}  // namespace platform
}  // namespace kernel
