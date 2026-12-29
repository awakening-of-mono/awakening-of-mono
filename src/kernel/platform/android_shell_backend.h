#pragma once
// Android shell executable: run under `adb shell`, no Java.
// AOM_ANDROID_APK: the same game as libmain.so, SDL_main called from SDLActivity (tools/android/apk/).
#ifdef __ANDROID__
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <cstdio>
#include <string>
#if AOM_ANDROID_APK
#include <android/log.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>
#include "../debug/crash_report_writer.h"
#endif

namespace kernel {
namespace platform {

#if AOM_ANDROID_APK
// SDL_main runs again on a thread whose stack lies below every fiber stack. ART treats a JNI call whose stack pointer is
// below its thread's stack end as a stack overflow and leaves a StackOverflowError pending, which SDL never clears;
// the next JNI call aborts the app. The game's SDL calls run on fibers (mmap'd top-down, so below a thread stack
// mapped earlier). This stack is mapped at a low hint, above the PS2 regions (all below 4 GB), so every fiber's stack
// pointer is above its end. 8 MB, a Linux main thread's stack. SDL attaches the thread to the JVM on its first JNI call.
inline thread_local bool androidOnGameThread = false;

// aom_log.txt lines androidArchivePreviousLog reads back.
inline constexpr char kAndroidLogStartTag[] = "[aom] run started ";
inline constexpr char kAndroidLogCleanExit[] = "[aom] clean exit";
inline constexpr char kAndroidLogFatalExit[] = "[aom] fatal exit rc=";
inline constexpr char kAndroidLogBackground[] = "[aom] backgrounded";
inline constexpr char kAndroidLogForeground[] = "[aom] foregrounded";

// The app process outlives SDL_main, so a relaunch would reuse this run's state; _exit skips static destructors.
[[noreturn]] inline void androidEndProcess(int rc) {
    if (rc != 0)
        std::fprintf(stderr, "%s%d\n", kAndroidLogFatalExit, rc);
    std::fflush(stderr);
    ::kernel::debug::noteRunEnded();
    _exit(rc);
}

// AomActivity.restartApp: the app starts again once this process has ended. After the whole shutdown.
inline bool androidRestartApp() {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env == nullptr || activity == nullptr)
        return false;
    jclass cls = env->GetObjectClass(activity);
    jmethodID restart = env->GetStaticMethodID(cls, "restartApp", "()Z");
    const bool started = restart != nullptr && env->CallStaticBooleanMethod(cls, restart);
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        return false;
    }
    return started;
}

[[noreturn]] inline void androidRunOnGameThread(int (*entry)(int, char**), int argc, char** argv) {
    struct Call {
        int (*entry)(int, char**);
        int argc;
        char** argv;
        int rc;
    } call{entry, argc, argv, 1};
    constexpr std::size_t kStack = 8u << 20, kGuard = 64u << 10;
    void* map = mmap(reinterpret_cast<void*>(std::uintptr_t{0x1000000000}), kStack + kGuard, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK, -1, 0);
    if (map == MAP_FAILED) {
        SDL_Log("[android] cannot map the game thread's stack");
        androidEndProcess(1);
    }
    mprotect(map, kGuard, PROT_NONE);
    SDL_Log("[android] game thread stack at %p", static_cast<char*>(map) + kGuard);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstack(&attr, static_cast<char*>(map) + kGuard, kStack);
    pthread_t thread;
    const int err = pthread_create(
        &thread, &attr,
        [](void* p) -> void* {
            Call* c = static_cast<Call*>(p);
            androidOnGameThread = true;
            c->rc = c->entry(c->argc, c->argv);
            return nullptr;
        },
        &call);
    pthread_attr_destroy(&attr);
    if (err != 0) {
        SDL_Log("[android] cannot start the game thread: %d", err);
        androidEndProcess(1);
    }
    pthread_join(thread, nullptr);
    androidEndProcess(call.rc);
}
#endif

// SDL2 on Android logs to logcat; the gates read stderr, in the "<PRIORITY>: <message>" form SDL writes on Linux.
inline void androidShellLogToStderr(void*, int, SDL_LogPriority priority, const char* message) {
    static const char* const kPrefix[SDL_NUM_LOG_PRIORITIES] = {nullptr, "VERBOSE", "DEBUG",   "INFO",
                                                                "WARN",  "ERROR",   "CRITICAL"};
    const char* const p = priority > 0 && priority < SDL_NUM_LOG_PRIORITIES ? kPrefix[priority] : "INFO";
    std::fprintf(stderr, "%s: %s\n", p, message);
#if AOM_ANDROID_APK
    // A release build's own storage cannot be read, so logcat is the only live log a player can send.
    static const int kLogcat[SDL_NUM_LOG_PRIORITIES] = {ANDROID_LOG_INFO, ANDROID_LOG_VERBOSE, ANDROID_LOG_DEBUG,
                                                        ANDROID_LOG_INFO, ANDROID_LOG_WARN,    ANDROID_LOG_ERROR,
                                                        ANDROID_LOG_FATAL};
    __android_log_write(priority > 0 && priority < SDL_NUM_LOG_PRIORITIES ? kLogcat[priority] : ANDROID_LOG_INFO, "aom",
                        message);
#endif
}

#if AOM_ANDROID_APK
inline void androidMarkCleanExit() {
    std::fprintf(stderr, "%s\n", kAndroidLogCleanExit);
}

// Swiping the app away from recents SIGKILLs it, so the last of these tells a background end from a foreground kill.
inline void androidLogLifecycle(const SDL_Event& e) {
    if (e.type == SDL_APP_WILLENTERBACKGROUND || e.type == SDL_APP_DIDENTERFOREGROUND)
        ::kernel::debug::noteRunBackground(e.type == SDL_APP_WILLENTERBACKGROUND);
    const char* line = e.type == SDL_APP_WILLENTERBACKGROUND ? kAndroidLogBackground
                       : e.type == SDL_APP_DIDENTERFOREGROUND ? kAndroidLogForeground
                       : e.type == SDL_APP_LOWMEMORY          ? "[aom] low memory warning"
                                                              : nullptr;
    if (line) {
        std::fprintf(stderr, "%s\n", line);
        std::fflush(stderr);
    }
}

// A previous aom_log.txt that crashed or never reached the clean-exit line is kept in crash_logs/, never deleted.
inline void androidArchivePreviousLog() {
    std::FILE* in = std::fopen("aom_log.txt", "rb");
    if (!in)
        return;
    bool crashed = false, clean = false, first = true, background = false;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0, stamped = 0, fatalRc = 0;
    bool fatal = false;
    char line[4096];
    while (std::fgets(line, sizeof line, in)) {
        if (first) {
            first = false;
            if (std::strncmp(line, kAndroidLogStartTag, sizeof kAndroidLogStartTag - 1) == 0)
                stamped = std::sscanf(line + sizeof kAndroidLogStartTag - 1, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h,
                                      &mi, &s);
        }
        crashed = crashed || std::strstr(line, "========== CRASH ==========");
        clean = clean || std::strstr(line, kAndroidLogCleanExit);
        if (const char* f = std::strstr(line, kAndroidLogFatalExit))
            fatal = std::sscanf(f + sizeof kAndroidLogFatalExit - 1, "%d", &fatalRc) == 1;
        if (std::strstr(line, kAndroidLogBackground))
            background = true;
        else if (std::strstr(line, kAndroidLogForeground))
            background = false;
    }
    if (clean && !crashed) {
        std::fclose(in);
        std::rename("aom_log.txt", "aom_log.prev.txt");
        return;
    }
    char stamp[32];
    if (stamped == 6) {
        std::snprintf(stamp, sizeof stamp, "%04d-%02d-%02d_%02d-%02d-%02d", y, mo, d, h, mi, s);
    } else {
        struct stat st {};
        std::tm tm{};
        const std::time_t t = fstat(fileno(in), &st) == 0 ? st.st_mtime : std::time(nullptr);
        localtime_r(&t, &tm);
        std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &tm);
    }
    char label[96];
    const char* prefix = "crash";
    if (crashed) {
        std::snprintf(label, sizeof label, "CRASH (signal)");
    } else if (fatal) {
        std::snprintf(label, sizeof label, "FATAL EXIT (rc=%d)", fatalRc);
    } else if (background) {
        std::snprintf(label, sizeof label, "ENDED IN BACKGROUND (swiped away or killed by Android while not visible)");
        prefix = "bg";
    } else {
        std::snprintf(label, sizeof label, "UNCLEAN END (killed or hung while in the foreground)");
    }
    mkdir("crash_logs", 0700);
    char path[96];
    std::FILE* out = nullptr;
    for (int n = 1; !out && n < 1000; ++n) {
        if (n == 1)
            std::snprintf(path, sizeof path, "crash_logs/%s_%s.txt", prefix, stamp);
        else
            std::snprintf(path, sizeof path, "crash_logs/%s_%s_%d.txt", prefix, stamp, n);
        out = std::fopen(path, "wbx");
        if (!out && errno != EEXIST)
            break;
    }
    if (!out) {
        std::fclose(in);
        return;
    }
    std::fprintf(out, "%s\n\n", label);
    std::rewind(in);
    char buf[8192];
    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, in)) > 0;)
        std::fwrite(buf, 1, n, out);
    const bool ok = !std::ferror(in) && !std::ferror(out);
    std::fclose(in);
    if (std::fclose(out) == 0 && ok)
        std::remove("aom_log.txt");
    else if (std::remove(path) == 0)
        std::rename("aom_log.txt", path);
}

// The app's files provider (SaveProvider.java, a process of its own) changes nothing while byte 0 of .files_lock is
// locked: the settings and records are written back whole from memory. It holds byte 1 while a copy is under way; this
// waits up to 5 s for it, then locks byte 2 and the first file can be read. The locks end with the process. The
// descriptor stays open: closing it would unlock.
inline void androidLockPlayerFiles() {
    const int fd = open(".files_lock", O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return;
    const auto lock = [fd](int cmd, short type, off_t byte) {
        struct flock l{};
        l.l_type = type;
        l.l_whence = SEEK_SET;
        l.l_start = byte;
        l.l_len = 1;
        return fcntl(fd, cmd, &l) == 0;
    };
    bool running = false, idle = false;
    for (int i = 0; i < 100 && !(running && idle); ++i) {
        if (i != 0)
            usleep(50000);
        running = running || lock(F_SETLK, F_WRLCK, 0);
        idle = running && lock(F_SETLK, F_WRLCK, 1);
    }
    const bool reading = lock(F_SETLKW, F_WRLCK, 2);  // held elsewhere only for the length of a rename
    lock(F_SETLK, F_UNLCK, 1);
    if (!running || !idle || !reading)
        SDL_Log("[android] player files: locks %d %d, copy under way %d", running, reading, !idle);
}
#endif

inline void androidShellInit() {
#if AOM_ANDROID_APK
    // An app's stderr is /dev/null: it goes to aom_log.txt in the app's internal storage, which is also the
    // working directory (settings, saves).
    if (const char* dir = SDL_AndroidGetInternalStoragePath(); dir && chdir(dir) == 0) {
        androidLockPlayerFiles();
        androidArchivePreviousLog();
        if (std::freopen("aom_log.txt", "w", stderr)) {
            std::setvbuf(stderr, nullptr, _IOLBF, 0);
            const std::time_t t = std::time(nullptr);
            std::tm tm{};
            localtime_r(&t, &tm);
            char now[32];
            std::strftime(now, sizeof now, "%Y-%m-%d %H:%M:%S", &tm);
            std::fprintf(stderr, "%s%s\n", kAndroidLogStartTag, now);
        }
    }
#else
    SDL_SetMainReady();  // main() is the process entry here, not SDL_main called from SDLActivity
#endif
    SDL_LogSetOutputFunction(androidShellLogToStderr, nullptr);
}

#if defined(AOM_PGO_GEN)
extern "C" int __llvm_profile_write_file(void);
extern "C" void __llvm_profile_set_filename(const char*);
#endif

// AOM_PGO=GEN (tools/android/apk/build.sh AOM_APK_PGO): the app process ends in _exit, so the profile runtime's
// exit-time write never runs; the instrumented library writes aom_pgo.profraw into the working directory here.
inline void androidShellWriteProfile() {
#if defined(AOM_PGO_GEN)
    __llvm_profile_set_filename("aom_pgo.profraw");
    SDL_Log("[pgo] aom_pgo.profraw written: rc=%d", __llvm_profile_write_file());
#endif
}

// After bgfx::init: each texture format the host renderer uses that this GPU cannot use that way. Logged only; what an
// Android build does without one (BCn texture packs, half-float targets) is open decision 7 of the plan.
inline void androidLogRenderCaps() {
    const bgfx::Caps* caps = bgfx::getCaps();
    if (!caps)
        return;
    struct Need {
        bgfx::TextureFormat::Enum format;
        uint16_t flags;
        const char* name;
        const char* use;
    };
    static const Need kNeeds[] = {
        {bgfx::TextureFormat::RGBA8, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER, "RGBA8", "GS targets"},
        {bgfx::TextureFormat::BGRA8, BGFX_CAPS_FORMAT_TEXTURE_2D, "BGRA8", "ImGui"},
        {bgfx::TextureFormat::D24S8, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER, "D24S8", "GS depth"},
        {bgfx::TextureFormat::RGBA16F, BGFX_CAPS_FORMAT_TEXTURE_2D, "RGBA16F", "model textures, eye glow"},
        {bgfx::TextureFormat::RGBA16F, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER, "RGBA16F target", "path-1, eye glow"},
        {bgfx::TextureFormat::R8, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER, "R8 target", "SMAA"},
        {bgfx::TextureFormat::RG8, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER, "RG8 target", "SMAA"},
        {bgfx::TextureFormat::A8, BGFX_CAPS_FORMAT_TEXTURE_2D, "A8", "game-over images"},
        {bgfx::TextureFormat::BC1, BGFX_CAPS_FORMAT_TEXTURE_2D, "BC1", "texture packs"},
        {bgfx::TextureFormat::BC2, BGFX_CAPS_FORMAT_TEXTURE_2D, "BC2", "texture packs"},
        {bgfx::TextureFormat::BC3, BGFX_CAPS_FORMAT_TEXTURE_2D, "BC3", "texture packs"},
        {bgfx::TextureFormat::BC7, BGFX_CAPS_FORMAT_TEXTURE_2D, "BC7", "texture packs"},
    };
    std::string missing;
    for (const Need& n : kNeeds)
        if ((caps->formats[n.format] & n.flags) != n.flags)
            missing += std::string(missing.empty() ? "" : ", ") + n.name + " (" + n.use + ")";
    SDL_Log("[android-caps] %s vendor 0x%04x device 0x%04x, max texture %u, missing: %s",
            bgfx::getRendererName(caps->rendererType), caps->vendorId, caps->deviceId, caps->limits.maxTextureSize,
            missing.empty() ? "none" : missing.c_str());
}

}  // namespace platform
}  // namespace kernel
#endif
