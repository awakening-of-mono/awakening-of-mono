// The window on a scaled desktop (window_scale_backend.h): a size and place that version 1.0.0 saved in scaled units come
// back as the same rectangle in pixels, and the first window neither shrinks with the scaling nor leaves the screen.
// Build: cmake --build <dir> --target test_window_scale ; exit code 0 = all pass.
#include <cstdio>

#include "../src/kernel/platform/window_scale_backend.h"

using namespace kernel::platform;

static int failed = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++failed;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

static bool same(const SDL_Rect& r, int x, int y, int w, int h) {
    return r.x == x && r.y == y && r.w == w && r.h == h;
}

int main() {
    const std::vector<ScaledMonitor> uhd = {{{0, 0, 1920, 1080}, {0, 0, 3840, 2160}}};
    {
        SDL_Rect r{320, 60, 1280, 960};
        fromScaledUnits(uhd, r, true);
        CHECK(same(r, 640, 120, 2560, 1920));
    }
    {
        // No position: only the size.
        SDL_Rect r{0, 0, 1280, 960};
        fromScaledUnits(uhd, r, false);
        CHECK(r.w == 2560 && r.h == 1920);
    }
    {
        // 150 % of a 2560x1440 display.
        const std::vector<ScaledMonitor> m = {{{0, 0, 1707, 960}, {0, 0, 2560, 1440}}};
        SDL_Rect r{100, 50, 1000, 750};
        fromScaledUnits(m, r, true);
        CHECK(same(r, 150, 75, 1500, 1125));
    }
    // An unscaled display on the right of a scaled primary, and one on its left.
    const std::vector<ScaledMonitor> three = {{{0, 0, 1920, 1080}, {0, 0, 3840, 2160}},
                                              {{3840, 0, 1920, 1080}, {3840, 0, 1920, 1080}},
                                              {{-2560, 0, 2560, 1440}, {-2560, 0, 2560, 1440}}};
    {
        SDL_Rect r{4000, 100, 1280, 900};
        fromScaledUnits(three, r, true);
        CHECK(same(r, 4000, 100, 1280, 900));
        r = {-2000, 100, 1280, 900};
        fromScaledUnits(three, r, true);
        CHECK(same(r, -2000, 100, 1280, 900));
        r = {100, 100, 1280, 900};
        fromScaledUnits(three, r, true);
        CHECK(same(r, 200, 200, 2560, 1800));
        // On no monitor: the primary's scale.
        r = {9000, 9000, 640, 480};
        fromScaledUnits(three, r, true);
        CHECK(r.w == 1280 && r.h == 960);
    }
    {
        SDL_Rect r{7, 8, 1280, 960};
        fromScaledUnits({}, r, true);
        CHECK(same(r, 7, 8, 1280, 960));
    }
    {
        int w = 1280, h = 960;
        firstWindowSize(1.0, {0, 0, 1280, 680}, w, h);
        CHECK(w == 1280 && h == 960);
        firstWindowSize(2.0, {0, 0, 3840, 2080}, w, h);
        CHECK(w == 2496 && h == 1872);  // 2560x1920 would leave no room for the title bar
        w = 1280, h = 960;
        firstWindowSize(1.5, {0, 0, 3840, 2100}, w, h);
        CHECK(w == 1920 && h == 1440);
        w = 1280, h = 960;
        firstWindowSize(1.5, {0, 0, 1920, 1020}, w, h);
        CHECK(w == 1224 && h == 918);
    }
#ifdef _WIN32
    {
        // This machine's monitors: at least one, and the thread's own awareness is unchanged by the question.
        const HMODULE user = ::GetModuleHandleW(L"user32.dll");
        using Get = void*(WINAPI*)();
        const auto get =
            reinterpret_cast<Get>(reinterpret_cast<void*>(::GetProcAddress(user, "GetThreadDpiAwarenessContext")));
        void* const was = get ? get() : nullptr;
        const auto monitors = scaledMonitors();
        CHECK(!get || (!monitors.empty() && get() == was));
        for (const ScaledMonitor& m : monitors)
            std::printf("monitor: scaled %d,%d %dx%d, pixels %d,%d %dx%d\n", m.scaled.x, m.scaled.y, m.scaled.w,
                        m.scaled.h, m.pixels.x, m.pixels.y, m.pixels.w, m.pixels.h);
    }
#endif
    std::printf(failed ? "%d failed\n" : "all pass\n", failed);
    return failed ? 1 : 0;
}
