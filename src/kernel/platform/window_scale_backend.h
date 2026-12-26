#pragma once
// The desktop's display scaling (Windows; everywhere else the scale is 1). The window is in the screen's own pixels
// (windows_dpi_backend.manifest). Version 1.0.0 declared no DPI awareness, so what it saved in window_size / window_pos
// counts in the scaled units Windows showed it; fromScaledUnits turns those into pixels.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace kernel {
namespace platform {

// One monitor as a process without a declared DPI awareness sees it, and in pixels.
struct ScaledMonitor {
    SDL_Rect scaled, pixels;
};

// The primary monitor first; empty where the system does not scale or cannot say.
inline std::vector<ScaledMonitor> scaledMonitors() {
    std::vector<ScaledMonitor> out;
#ifdef _WIN32
    using SetContext = void*(WINAPI*)(void*);
    const HMODULE user = ::GetModuleHandleW(L"user32.dll");
    const auto setContext = user ? reinterpret_cast<SetContext>(reinterpret_cast<void*>(
                                       ::GetProcAddress(user, "SetThreadDpiAwarenessContext")))  // Windows 10 1607
                                 : nullptr;
    if (!setContext)
        return out;
    std::vector<HMONITOR> monitors;
    ::EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR m, HDC, LPRECT, LPARAM list) -> BOOL {
            reinterpret_cast<std::vector<HMONITOR>*>(list)->push_back(m);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&monitors));
    const auto rectOf = [](HMONITOR m, bool& primary) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        ::GetMonitorInfoW(m, &mi);
        primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        return SDL_Rect{static_cast<int>(mi.rcMonitor.left), static_cast<int>(mi.rcMonitor.top),
                        static_cast<int>(mi.rcMonitor.right - mi.rcMonitor.left),
                        static_cast<int>(mi.rcMonitor.bottom - mi.rcMonitor.top)};
    };
    for (HMONITOR m : monitors) {
        ScaledMonitor s{};
        bool primary = false;
        s.pixels = rectOf(m, primary);
        void* const was = setContext(reinterpret_cast<void*>(static_cast<std::intptr_t>(-1)));  // unaware
        s.scaled = rectOf(m, primary);
        if (was)
            setContext(was);
        if (s.pixels.w > 0 && s.pixels.h > 0 && s.scaled.w > 0 && s.scaled.h > 0)
            out.insert(primary ? out.begin() : out.end(), s);
    }
#endif
    return out;
}

// The monitor a window in scaled units is on: the one most of it covers, else the primary; nullptr for an empty list.
inline const ScaledMonitor* monitorOfScaled(const std::vector<ScaledMonitor>& monitors, const SDL_Rect& window) {
    const ScaledMonitor* best = monitors.empty() ? nullptr : &monitors.front();
    std::int64_t most = 0;
    for (const ScaledMonitor& m : monitors) {
        SDL_Rect o{};
        if (!SDL_IntersectRect(&window, &m.scaled, &o))
            continue;
        const std::int64_t area = static_cast<std::int64_t>(o.w) * o.h;
        if (area > most) {
            most = area;
            best = &m;
        }
    }
    return best;
}

// A window's rectangle from scaled units into pixels; without `hasPos` it is on the primary monitor and only its size
// is meant.
inline void fromScaledUnits(const std::vector<ScaledMonitor>& monitors, SDL_Rect& r, bool hasPos) {
    const ScaledMonitor* m = hasPos ? monitorOfScaled(monitors, r) : monitors.empty() ? nullptr : &monitors.front();
    if (m == nullptr)
        return;
    const double kx = static_cast<double>(m->pixels.w) / m->scaled.w,
                 ky = static_cast<double>(m->pixels.h) / m->scaled.h;
    r.x = m->pixels.x + static_cast<int>(std::lround((r.x - m->scaled.x) * kx));
    r.y = m->pixels.y + static_cast<int>(std::lround((r.y - m->scaled.y) * ky));
    r.w = static_cast<int>(std::lround(r.w * kx));
    r.h = static_cast<int>(std::lround(r.h * ky));
}

// The first window on a scaled desktop, in pixels: as large as it would look unscaled, kept inside `usable` with room
// for its frame. At a scale of 1 the size stays as asked.
inline void firstWindowSize(double scale, const SDL_Rect& usable, int& w, int& h) {
    if (scale <= 1.0)
        return;
    double k = scale;
    if (usable.w > 0 && usable.h > 0)
        k = std::min({k, usable.w * 0.9 / w, usable.h * 0.9 / h});
    w = static_cast<int>(std::lround(w * k));
    h = static_cast<int>(std::lround(h * k));
}

// The scaling of the display `window` is on: 2 at 200 %. AOM_SIM_DISPLAY_SCALE=<percent> (debug tools) stands in.
inline float windowDisplayScale([[maybe_unused]] SDL_Window* window) {
#if defined(AOM_DEBUG_TOOLS) && AOM_DEBUG_TOOLS
    static const float s_sim = [] {
        const char* v = std::getenv("AOM_SIM_DISPLAY_SCALE");
        return v ? static_cast<float>(std::atof(v)) / 100.0f : 0.0f;
    }();
    if (s_sim >= 1.0f)
        return s_sim;
#endif
#ifdef _WIN32
    float dpi = 0.0f;
    const int display = window ? SDL_GetWindowDisplayIndex(window) : -1;
    if (display >= 0 && SDL_GetDisplayDPI(display, nullptr, &dpi, nullptr) == 0 && dpi > 96.0f)
        return dpi / 96.0f;
#endif
    return 1.0f;
}

}  // namespace platform
}  // namespace kernel
