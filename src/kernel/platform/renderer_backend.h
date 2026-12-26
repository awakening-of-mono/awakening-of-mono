#pragma once
// Host renderer choice (no PS2 equivalent), setting renderer: auto, vulkan, d3d11 (Windows only) or opengl,
// read once at start. auto is Direct3D 11 on Windows, OpenGL ES then Vulkan on Android, Vulkan alone on macOS (its
// OpenGL ends at 4.1; the shaders need 4.4), else Vulkan then
// OpenGL. A renderer that does not start falls back to auto's order, then to bgfx's own pick, and the start
// logs what was asked for and what started. On Linux a renderer whose start raises a bgfx fatal (EGL context creation, which bgfx cannot
// return from) restarts the game once with AOM_RENDERER_FAILED naming it, and the restart skips it.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "settings_backend.h"
#include "../debug/crash_report_writer.h"
#ifndef _WIN32
#include <unistd.h>
#endif

namespace kernel {
namespace platform {
namespace renderer {

enum class Choice { Auto, Vulkan, Direct3D11, OpenGL };

inline constexpr bool kHasDirect3D11 =
#ifdef _WIN32
    true;
#else
    false;
#endif

inline constexpr bool kHasOpenGL =
#ifdef __APPLE__
    false;
#else
    true;
#endif

// opengl is OpenGL ES on Android.
inline constexpr bgfx::RendererType::Enum kOpenGLType =
#ifdef __ANDROID__
    bgfx::RendererType::OpenGLES;
#else
    bgfx::RendererType::OpenGL;
#endif

// The menu's choices in order; Direct3D 11 and OpenGL only where they exist.
inline const std::vector<Choice>& choices() {
    static const std::vector<Choice> v =
        kHasDirect3D11 ? std::vector<Choice>{Choice::Auto, Choice::Vulkan, Choice::Direct3D11, Choice::OpenGL}
        : kHasOpenGL   ? std::vector<Choice>{Choice::Auto, Choice::Vulkan, Choice::OpenGL}
                       : std::vector<Choice>{Choice::Auto, Choice::Vulkan};
    return v;
}

inline const char* iniValue(Choice c) {
    switch (c) {
    case Choice::Vulkan:
        return "vulkan";
    case Choice::Direct3D11:
        return "d3d11";
    case Choice::OpenGL:
        return "opengl";
    default:
        return "auto";
    }
}

// The saved choice (AOM_RENDERER wins over the file); an unknown value, or a renderer this system lacks, is auto.
inline Choice saved() {
    const char* v = setting("AOM_RENDERER");
    if (!v)
        return Choice::Auto;
    if (SDL_strcasecmp(v, "vulkan") == 0)
        return Choice::Vulkan;
    if (kHasOpenGL && SDL_strcasecmp(v, "opengl") == 0)
        return Choice::OpenGL;
    if (kHasDirect3D11 && SDL_strcasecmp(v, "d3d11") == 0)
        return Choice::Direct3D11;
    return Choice::Auto;
}

inline void save(Choice c) {
    SettingsBackend::get().save("renderer", c == Choice::Auto ? "" : iniValue(c));
}

inline bgfx::RendererType::Enum typeOf(Choice c) {
    switch (c) {
    case Choice::Vulkan:
        return bgfx::RendererType::Vulkan;
    case Choice::Direct3D11:
        return bgfx::RendererType::Direct3D11;
    case Choice::OpenGL:
        return kOpenGLType;
    default:
        return bgfx::RendererType::Count;
    }
}

// The renderer bgfx::init is starting, or Count outside it; read by the bgfx fatal callback on the render thread.
inline std::atomic<int> starting{bgfx::RendererType::Count};

inline const char* failedEnvName() {
    return "AOM_RENDERER_FAILED";
}

// The renderer a previous start of this run failed to start (AOM_RENDERER_FAILED), or Count.
inline bgfx::RendererType::Enum failedBefore() {
    const char* v = std::getenv(failedEnvName());
    if (!v || !*v)
        return bgfx::RendererType::Count;
    if (SDL_strcasecmp(v, "vulkan") == 0)
        return bgfx::RendererType::Vulkan;
    if (SDL_strcasecmp(v, "opengl") == 0)
        return kOpenGLType;
    if (SDL_strcasecmp(v, "d3d11") == 0)
        return bgfx::RendererType::Direct3D11;
    return bgfx::RendererType::Count;
}

inline const char* iniValueOf(bgfx::RendererType::Enum t) {
    switch (t) {
    case bgfx::RendererType::Vulkan:
        return "vulkan";
    case bgfx::RendererType::Direct3D11:
        return "d3d11";
    case kOpenGLType:
        return "opengl";
    default:
        return "other";
    }
}

// Called from the bgfx fatal callback before it aborts. A fatal while a renderer is starting, in a run that has
// not restarted yet, restarts the game with the same command line and that renderer named in AOM_RENDERER_FAILED;
// it returns only when that cannot happen (Windows, Android, macOS, after init, already restarted, exec failed). An
// Android app's /proc/self/exe is app_process, not the game.
inline void onFatal([[maybe_unused]] bgfx::Fatal::Enum code) {
#if !defined(_WIN32) && !defined(__ANDROID__) && !defined(__APPLE__)
    const int t = starting.load();
    if (code != bgfx::Fatal::UnableToInitialize || t == bgfx::RendererType::Count)
        return;
    const char* name = iniValueOf(static_cast<bgfx::RendererType::Enum>(t));
    if (failedBefore() != bgfx::RendererType::Count) {
        std::fprintf(stderr, "[renderer] %s failed to start after %s failed: no renderer could start\n", name,
                     std::getenv(failedEnvName()));
        std::fflush(stderr);
        return;
    }
    std::string cmdline;
    if (FILE* f = std::fopen("/proc/self/cmdline", "rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0)
            cmdline.append(buf, n);
        std::fclose(f);
    }
    std::vector<char*> argv;
    for (size_t i = 0; i < cmdline.size(); i += std::strlen(&cmdline[i]) + 1)
        argv.push_back(&cmdline[i]);
    argv.push_back(nullptr);
    char self[4096];
    const ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0 || argv.size() < 2)
        return;
    self[n] = 0;
    setenv(failedEnvName(), name, 1);
    std::fprintf(stderr, "[renderer] %s failed to start: restarting without it\n", name);
    std::fflush(stderr);
    std::fflush(stdout);
    ::kernel::debug::noteRunRestarting();
    execv(self, argv.data());
    std::fprintf(stderr, "[renderer] could not restart %s\n", self);
    std::fflush(stderr);
#endif
}

// bgfx::init with the saved choice, then auto's order, then bgfx's own pick. Every attempt but the last
// disables bgfx's own fallback, which would otherwise walk on to Noop. A restart skips the renderer that failed
// and has no last pick, which could be that renderer again.
inline bool init(bgfx::Init& init) {
    const bgfx::RendererType::Enum failed = failedBefore();
    const Choice asked = saved();
    std::vector<bgfx::RendererType::Enum> order;
    if (asked != Choice::Auto)
        order.push_back(typeOf(asked));
    if (kHasDirect3D11) {
        order.push_back(bgfx::RendererType::Direct3D11);
    } else {
#ifdef __ANDROID__
        // Vulkan ran OP1 at 17-24 fps on Adreno 740, OpenGL ES at 34-60.
        order.push_back(kOpenGLType);
        order.push_back(bgfx::RendererType::Vulkan);
#else
        order.push_back(bgfx::RendererType::Vulkan);
        if (kHasOpenGL)
            order.push_back(kOpenGLType);
#endif
    }

    bgfx::RendererType::Enum supported[bgfx::RendererType::Count];
    const uint8_t numSupported = bgfx::getSupportedRenderers(bgfx::RendererType::Count, supported);
    auto isSupported = [&](bgfx::RendererType::Enum t) {
        for (uint8_t i = 0; i < numSupported; ++i)
            if (supported[i] == t)
                return true;
        return false;
    };

#ifdef __ANDROID__
    // AOM_VK_VALIDATION=1: bgfx enables VK_LAYER_KHRONOS_validation, found in a debuggable APK's lib/arm64-v8a
    // (tools/android/apk/build.sh, AOM_APK_VK_VALIDATION=1); its messages go to logcat, tag bgfx-vk
    // (tools/patches/bgfx_vk_android_suboptimal.patch).
    if (std::getenv("AOM_VK_VALIDATION"))
        init.debug = true;
    // bgfx's default backbuffer format is BGRA8; an Android window's buffers are RGBA_8888.
    init.resolution.formatColor = bgfx::TextureFormat::RGBA8;
#endif
    std::vector<bgfx::RendererType::Enum> tried;
    bool ok = false;
    for (bgfx::RendererType::Enum t : order) {
        bool seen = false;
        for (bgfx::RendererType::Enum u : tried)
            seen = seen || u == t;
        if (seen || t == failed || !isSupported(t))
            continue;
        tried.push_back(t);
        init.type = t;
        init.fallback = false;
        starting = t;
        ok = bgfx::init(init);
        starting = bgfx::RendererType::Count;
        if (ok)
            break;
    }
    // On macOS bgfx's own pick would be Metal, which the game has no shaders for.
    if (!ok && kHasOpenGL && failed == bgfx::RendererType::Count) {
        init.type = bgfx::RendererType::Count;
        init.fallback = true;
        ok = bgfx::init(init);
    }
    const bgfx::RendererType::Enum got = ok ? bgfx::getRendererType() : bgfx::RendererType::Count;
    if (failed != bgfx::RendererType::Count)
        SDL_Log("[renderer] %s failed to start in the previous run", iniValueOf(failed));
    SDL_Log("[renderer] asked %s, started %s", iniValue(asked), ok ? bgfx::getRendererName(got) : "nothing");
    return ok;
}

}  // namespace renderer
}  // namespace platform
}  // namespace kernel
