#pragma once
// Host window (no PS2 equivalent): display_mode (a window, or fullscreen at the desktop's
// resolution), and the window's size and position kept in window_size / window_pos between runs.
// Automated runs (AOM_HEADLESS, AOM_HIDDEN_WINDOW) and Android neither apply nor save the window's state.
#include <SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "settings_backend.h"
#include "window_scale_backend.h"

namespace kernel {
namespace platform {

struct HostWindowBackend {
    SDL_Window* window = nullptr;
    bool full = false;
    // The last size and position seen in a plain window (not fullscreen, maximized or minimized).
    int x = 0, y = 0, w = 0, h = 0;
    bool seen = false;
    uint32_t dirtyAt = 0;  // SDL ticks of a move or resize not yet saved; 0: none

    static HostWindowBackend& get() {
        static HostWindowBackend b = [] {
            HostWindowBackend r;
            r.full = fullscreenSetting();
            return r;
        }();
        return b;
    }

    // Android has one window, the whole screen; AomActivity hides the system bars.
    static bool fixedWindow() {
#ifdef __ANDROID__
        return true;
#else
        return std::getenv("AOM_HEADLESS") != nullptr || std::getenv("AOM_HIDDEN_WINDOW") != nullptr;
#endif
    }

    static bool fullscreenSetting() {
        const char* v = setting("AOM_DISPLAY_MODE");
        return v != nullptr && std::strcmp(v, "fullscreen") == 0;
    }

    // The new window's size and place. ww x wh is window_size (`saved`) or the default; the place is window_pos when
    // the window's top edge lies on a display, else centred. An automated run takes its size as it is.
    static void initialPlace(bool saved, int& ww, int& wh, int& px, int& py) {
        px = static_cast<int>(SDL_WINDOWPOS_CENTERED);
        py = static_cast<int>(SDL_WINDOWPOS_CENTERED);
        if (fixedWindow())
            return;
        const char* v = setting("AOM_WINDOW_POS");
        int sx = 0, sy = 0;
        const bool hasPos = v != nullptr && std::sscanf(v, "%d,%d", &sx, &sy) == 2;
        const auto monitors = scaledMonitors();
        if (saved && setting("AOM_WINDOW_PIXELS") == nullptr) {
            SDL_Rect r{sx, sy, ww, wh};
            fromScaledUnits(monitors, r, hasPos);
            sx = r.x;
            sy = r.y;
            ww = r.w;
            wh = r.h;
        } else if (!saved && !monitors.empty()) {
            SDL_Rect usable{};
            SDL_GetDisplayUsableBounds(0, &usable);
            firstWindowSize(static_cast<double>(monitors[0].pixels.w) / monitors[0].scaled.w, usable, ww, wh);
        }
        if (!hasPos)
            return;
        // The strip under the title bar must show on a display: 100 pixels across (or the whole
        // width) and 16 down, so the window can still be grabbed and moved.
        const SDL_Rect top{sx, sy, ww, 16};
        const int needW = std::min(ww, 100);
        for (int i = 0; i < SDL_GetNumVideoDisplays(); ++i) {
            SDL_Rect b{}, o{};
            if (SDL_GetDisplayUsableBounds(i, &b) != 0)
                continue;
            if (SDL_IntersectRect(&top, &b, &o) && o.w >= needW && o.h >= 16 && sy >= b.y) {
                px = sx;
                py = sy;
                return;
            }
        }
    }

    // online_test: the copies share the screen, the first one large and the others in a column beside it.
    static void shareScreen(int& ww, int& wh, int& px, int& py) {
        int copies = 0;
        const int copy = onlineTestCopy(&copies);
        SDL_Rect screen{};
        if (copy == 0 || copies < 2 || fixedWindow() || SDL_GetDisplayUsableBounds(0, &screen) != 0)
            return;
        // HOST CHOICE: the first window's part of the width, and the height a title bar takes.
        constexpr float kLarge = 0.7f;
        constexpr int kBar = 32;
        const int large = static_cast<int>(static_cast<float>(screen.w) * kLarge);
        ww = copy == 1 ? large : screen.w - large;
        const int rows = copy == 1 ? 1 : copies - 1, each = screen.h / rows;
        wh = each - kBar;
        px = screen.x + (copy == 1 ? 0 : large);
        py = screen.y + kBar + (copy == 1 ? 0 : (copy - 2) * each);
    }

    // main: the new window. Applies display_mode, and returns the window's size after it.
    void attach(SDL_Window* win, int& ww, int& wh) {
        window = win;
        if (fixedWindow()) {
            full = false;
            return;
        }
        SDL_GetWindowPosition(window, &x, &y);
        SDL_GetWindowSize(window, &w, &h);
        seen = true;
        if (full && SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
            full = false;
        SDL_GetWindowSize(window, &ww, &wh);
    }

    bool isFullscreen() const { return full; }

    // The menu's Display Mode, F11 and the double-click. Saved as display_mode.
    void setFullscreen(bool on) {
        if (window != nullptr && !fixedWindow()) {
            if (SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) != 0)
                return;
        }
        full = on;
        SettingsBackend::get().save("display_mode", on ? "fullscreen" : "window");
    }
    void toggleFullscreen() { setFullscreen(!full); }

    // main's SDL_WINDOWEVENT: notes a plain window's new size or position.
    void onWindowEvent(const SDL_WindowEvent& e) {
        if (window == nullptr || fixedWindow())
            return;
        if (e.event != SDL_WINDOWEVENT_MOVED && e.event != SDL_WINDOWEVENT_SIZE_CHANGED)
            return;
        const uint32_t flags = SDL_GetWindowFlags(window);
        if ((flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED |
                      SDL_WINDOW_MINIMIZED)) != 0)
            return;
        SDL_GetWindowPosition(window, &x, &y);
        SDL_GetWindowSize(window, &w, &h);
        seen = true;
        dirtyAt = SDL_GetTicks() | 1u;
    }

    // Once a frame: saves a move or resize a second after the last one.
    void tick() {
        if (dirtyAt != 0 && SDL_GetTicks() - dirtyAt >= 1000u)
            saveGeometry();
    }

    // At exit, and from tick().
    void saveGeometry() {
        dirtyAt = 0;
        if (!seen || fixedWindow() || onlineTestCopy() != 0 || w < 64 || h < 64)
            return;
        auto put = [](const char* key, const char* env, const std::string& v) {
            const char* cur = setting(env);
            if (cur == nullptr || v != cur)
                SettingsBackend::get().save(key, v);
        };
        put("window_size", "AOM_WINDOW_SIZE", std::to_string(w) + "x" + std::to_string(h));
        put("window_pos", "AOM_WINDOW_POS", std::to_string(x) + "," + std::to_string(y));
#ifdef _WIN32
        put("window_pixels", "AOM_WINDOW_PIXELS", "1");
#endif
    }
};

}  // namespace platform
}  // namespace kernel
