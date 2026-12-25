#pragma once
// frame_rate and vsync (PC settings, no PS2 equivalent).
// The game runs one field per GP pass at 59.94 Hz whatever they say; they choose only how often a
// picture is presented and what paces it.
// - 30: at most every second field, so a GPU that cannot hold 60 but fits two fields shows a steady 30
//   instead of alternating 1 and 2 vblanks. padRead still raises every field that came due and
//   iosGetTCount gives the frame's wall time, so the game runs one GP pass per two fields with two fields
//   of dt, as the console does when it drops to 30.
// - 60 (empty): one picture per field.
// - match / unlimited: frame_interpolation; the display frame paces the loop and replays the held tick
//   between fields. With vsync on both wait for the vblank; with vsync off match waits on a timer at the
//   display's refresh and unlimited does not wait. On a display of 62 Hz or less both run as 60.
#include <SDL.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "settings_backend.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// commctrl.h (through dwmapi.h) spells pointers with the legacy near/far macros, which kernel_decls.h
// undefines because ported code uses them as names; afterwards they go again.
#ifndef near
#define near
#endif
#ifndef far
#define far
#endif
#include <dwmapi.h>
#undef near
#undef far
#undef small  // rpcndr.h's, a name in ported code
#endif

namespace kernel {
namespace platform {

enum class FrameRateLimit { Fps30, Fps60, MatchScreen, Unlimited };

// An empty frame_rate means match on every platform (the user, 2026-11-23).
inline constexpr FrameRateLimit kFrameRateDefault = FrameRateLimit::MatchScreen;

// Re-read when a setting is saved (the Options menu and the debug menu change it in place). The older
// frame_interpolation = 1 (debug) still turns 60 into match.
inline FrameRateLimit frameRateLimit() {
    static uint32_t s_gen = ~0u;
    static FrameRateLimit s_limit = FrameRateLimit::Fps60;
    if (s_gen != settingsGeneration()) {
        s_gen = settingsGeneration();
        const char* v = setting("AOM_FRAME_RATE");
        const char* fi = setting("AOM_FRAME_INTERPOLATION");
        if (v && std::strcmp(v, "30") == 0)
            s_limit = FrameRateLimit::Fps30;
        else if (v && std::strcmp(v, "match") == 0)
            s_limit = FrameRateLimit::MatchScreen;
        else if (v && std::strcmp(v, "unlimited") == 0)
            s_limit = FrameRateLimit::Unlimited;
        else if (fi && std::strcmp(fi, "1") == 0)
            s_limit = FrameRateLimit::MatchScreen;
        else if (v && std::strcmp(v, "60") == 0)
            s_limit = FrameRateLimit::Fps60;
        else
            s_limit = kFrameRateDefault;
    }
    return s_limit;
}

// 60 or 30.
inline int frameRateCap() {
    return frameRateLimit() == FrameRateLimit::Fps30 ? 30 : 60;
}

// vsync = 0 presents without waiting for the vblank; AOM_NO_VSYNC (measurement) does too.
inline bool hostVsync() {
    static uint32_t s_gen = ~0u;
    static bool s_on = true;
    if (s_gen != settingsGeneration()) {
        s_gen = settingsGeneration();
        const char* v = setting("AOM_VSYNC");
        s_on = !(v && std::strcmp(v, "0") == 0) && std::getenv("AOM_NO_VSYNC") == nullptr;
    }
    return s_on;
}

// The refresh the pacing reads, polled by runtime::dlSwap: AOM_SIM_REFRESH_HZ or the window's display; 0
// while unknown.
inline int& pacingRefreshHz() {
    static int hz = 0;
    return hz;
}

// Match Screen and Unlimited, only where a display frame
// can fall between two ticks, a display above 62 Hz (runtime::cameraBlendOn). On a slower one a replay
// shows the tick again for the cost of a frame, so they run as 60.
inline bool frameInterpolation() {
    const FrameRateLimit l = frameRateLimit();
    if (l != FrameRateLimit::MatchScreen && l != FrameRateLimit::Unlimited)
        return false;
    const int hz = pacingRefreshHz();
    return hz == 0 || hz > 62;
}

// The compositor's latest vblank and its refresh period, both on SDL's performance counter (QPC on
// Windows). False where the system does not report them.
inline bool hostVBlankGrid([[maybe_unused]] std::int64_t& lastVBlank, [[maybe_unused]] std::int64_t& period) {
#ifdef _WIN32
    using Fn = HRESULT(WINAPI*)(HWND, DWM_TIMING_INFO*);
    static const Fn s_fn = [] {
        const HMODULE m = ::LoadLibraryW(L"dwmapi.dll");
        return m ? reinterpret_cast<Fn>(reinterpret_cast<void*>(::GetProcAddress(m, "DwmGetCompositionTimingInfo")))
                 : nullptr;
    }();
    if (!s_fn)
        return false;
    DWM_TIMING_INFO ti{};
    ti.cbSize = sizeof(ti);
    if (FAILED(s_fn(nullptr, &ti)) || ti.qpcRefreshPeriod == 0 || ti.qpcVBlank == 0)
        return false;
    lastVBlank = static_cast<std::int64_t>(ti.qpcVBlank);
    period = static_cast<std::int64_t>(ti.qpcRefreshPeriod);
    return true;
#else
    return false;
#endif
}

}  // namespace platform
}  // namespace kernel
