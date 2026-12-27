#pragma once
// The APK: memory the game needs at a fixed address, taken from ART's large-object space where that space covers it.
// ART never moves an array in that space, so a live byte array laid over the range owns it for the whole run.
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <SDL.h>
#include <jni.h>
#include <sys/mman.h>
#include <sys/system_properties.h>
#include <sys/utsname.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../memory/host_map_backend.h"

namespace kernel {
namespace platform {
namespace javaheap {

// The largest alignment ART gives a large object: its largest page size.
inline constexpr std::uintptr_t kAlign = 0x4000;
// No less than an array's header; the first array's address gives the real size.
inline constexpr std::uintptr_t kHeader = 16;

struct Block {
    jbyteArray array = nullptr;
    std::uintptr_t data = 0;
};

inline void collect(JNIEnv* env) {
    jclass cls = env->FindClass("java/lang/Runtime");
    jmethodID get = cls != nullptr ? env->GetStaticMethodID(cls, "getRuntime", "()Ljava/lang/Runtime;") : nullptr;
    jmethodID gc = get != nullptr ? env->GetMethodID(cls, "gc", "()V") : nullptr;
    if (gc != nullptr) {
        jobject runtime = env->CallStaticObjectMethod(cls, get);
        if (runtime != nullptr)
            env->CallVoidMethod(runtime, gc);
        env->DeleteLocalRef(runtime);
    }
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->DeleteLocalRef(cls);
}

inline void drop(JNIEnv* env, Block& b) {
    env->DeleteLocalRef(b.array);
    b = {};
}

// A byte array of `bytes` of data. Its address stays valid without a release only where ART hands out no copy.
inline Block allocate(JNIEnv* env, std::uintptr_t bytes) {
    Block b;
    b.array = env->NewByteArray(static_cast<jsize>(bytes));
    if (b.array == nullptr) {
        env->ExceptionClear();
        return {};
    }
    jboolean copy = JNI_FALSE;
    jbyte* const p = env->GetByteArrayElements(b.array, &copy);
    if (p == nullptr || copy != JNI_FALSE) {
        if (p != nullptr)
            env->ReleaseByteArrayElements(b.array, p, JNI_ABORT);
        if (env->ExceptionCheck())
            env->ExceptionClear();
        drop(env, b);
        return {};
    }
    b.data = reinterpret_cast<std::uintptr_t>(p);
    return b;
}

// Takes [lo, end) out of the large-object space [space.lo, space.hi). ART places an array that fits no gap at the start
// of the space's free end, so arrays before it move that start to just below lo.
inline bool take(JNIEnv* env, const ::kernel::ps2mem::hostmap::Span& space, std::uintptr_t lo, std::uintptr_t end) {
    constexpr std::uintptr_t kProbe = 4 * kAlign;
    std::uintptr_t freeStart = 0, header = 0;
    for (int attempt = 0; attempt < 6; ++attempt) {
        std::vector<Block> held;
        bool taken = false;
        std::uintptr_t corrected = 0;
        if (freeStart == 0) {
            held.push_back(allocate(env, kProbe - kHeader));
            const std::uintptr_t at = held.back().data;
            if (at >= space.lo && at < space.hi) {
                header = at % 0x1000;
                freeStart = at - header + kProbe;
            }
        }
        if (header != 0 && header <= kHeader && freeStart != 0 && freeStart + kHeader <= lo) {
            const std::uintptr_t fill = (lo - kHeader - freeStart) / kAlign * kAlign;
            const std::uintptr_t coverAt = freeStart + fill;
            // An array over [freeStart, coverAt), or its larger second half behind a gap too small for it.
            bool filled = fill == 0;
            if (!filled) {
                Block f = allocate(env, fill - kHeader);
                const std::uintptr_t at = f.data - f.data % 0x1000;
                if (f.array != nullptr) {
                    filled = at == freeStart;
                    if (!filled && at >= space.lo && at < space.hi)
                        corrected = at;
                    held.push_back(f);
                } else if (fill > 8 * kProbe) {
                    const std::uintptr_t half = (fill / 2 - kProbe) / kAlign * kAlign;
                    Block a = allocate(env, half - kHeader);
                    held.push_back(allocate(env, kProbe - kHeader));
                    drop(env, a);
                    collect(env);
                    Block b = allocate(env, fill - half - kProbe - kHeader);
                    filled = b.data - b.data % 0x1000 == freeStart + half + kProbe;
                    held.push_back(b);
                }
            }
            if (filled) {
                Block cover = allocate(env, end - coverAt - header);
                taken = cover.data == coverAt + header && env->NewGlobalRef(cover.array) != nullptr;
                held.push_back(cover);
            }
        }
        for (Block& b : held)
            drop(env, b);
        collect(env);
        if (taken)
            return true;
        freeStart = corrected;
    }
    return false;
}

// The whole [base, base + size): from the large-object space as far as it reaches, the rest mapped.
inline bool borrow(std::uintptr_t base, std::size_t size) {
    JNIEnv* const env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if (env == nullptr)
        return false;
    const std::vector<::kernel::ps2mem::hostmap::Span> spans = ::kernel::ps2mem::hostmap::read();
    const ::kernel::ps2mem::hostmap::Span* const space = ::kernel::ps2mem::hostmap::find(spans, base, base + 1);
    if (space == nullptr || !::kernel::ps2mem::hostmap::isLargeObjectSpace(*space) || space->lo >= base)
        return false;
    const std::uintptr_t end = base + size, taken = space->hi < end ? space->hi : end;
    if (taken < end) {
        void* const want = reinterpret_cast<void*>(taken);
        void* const p =
            mmap(want, end - taken, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p != want) {
            if (p != MAP_FAILED)
                munmap(p, end - taken);
            return false;
        }
    }
    const bool ok = take(env, *space, base, taken);
    if (!ok && taken < end)
        munmap(reinterpret_cast<void*>(taken), end - taken);
    return ok;
}

inline std::string property(const char* name) {
    char v[PROP_VALUE_MAX] = {};
    __system_property_get(name, v);
    return v;
}

// The Java heap settings, the collector, the versions of Android, ART (a number only where it is its own module) and the
// kernel.
inline std::string factsText(const std::vector<::kernel::ps2mem::hostmap::Span>& spans) {
    std::string art = "built-in", collector = "?";
    if (std::FILE* f = std::fopen("/proc/self/mountinfo", "r")) {
        char line[1024];
        while (std::fgets(line, sizeof line, f))
            if (const char* v = std::strstr(line, "/apex/com.android.art@"))
                art = std::string(v + 22, std::strspn(v + 22, "0123456789"));
        std::fclose(f);
    }
    for (const auto& s : spans)
        if (::kernel::ps2mem::hostmap::isMainSpace(s))
            collector = s.name.find("region space") != std::string::npos ? "CC" : "CMC";
    utsname u{};
    uname(&u);
    return "heap " + property("dalvik.vm.heapsize") + "/" + property("dalvik.vm.heapgrowthlimit") + ", " + collector +
           ", Android " + property("ro.build.version.release") + ", ART " + art + ", kernel " +
           std::string(u.release, std::strspn(u.release, "0123456789."));
}

}  // namespace javaheap
}  // namespace platform
}  // namespace kernel
#endif
