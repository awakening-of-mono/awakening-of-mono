#pragma once
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <SDL.h>
#include "../debug_hooks_backend.h"
#include "../../kernel/platform/host_env_backend.h"

namespace aom::dbg {

// The mouse SDL makes of the first finger, for scripted fingers (touch_script.h).
struct TouchMouse {
    bool on = false, down = false;
    float x = 0.0f, y = 0.0f;
};
inline TouchMouse& touchMouse() {
    static TouchMouse m;
    return m;
}

// AOM_MOUSE_SCRIPT=<frame>:<x>:<y>[:L],... puts the host menu mouse at window pixel (x, y) from host frame
// <frame> on, for runs without a real pointer (hidden window). The last point holds; :L holds the left button down
// while that point is the current one.
inline bool mouseScriptAt(std::uint64_t frame, float& x, float& y, bool* left = nullptr) {
#if AOM_DEBUG_TOOLS
    if (touchMouse().on) {
        x = touchMouse().x;
        y = touchMouse().y;
        if (left)
            *left = touchMouse().down;
        return true;
    }
    struct Point {
        std::uint64_t frame;
        float x, y;
        bool left;
    };
    static const std::vector<Point> points = [] {
        std::vector<Point> out;
        const char* p = std::getenv("AOM_MOUSE_SCRIPT");
        while (p && *p) {
            char* end = nullptr;
            const unsigned long long f = std::strtoull(p, &end, 10);
            if (end == p || *end != ':')
                break;
            const float px = std::strtof(end + 1, &end);
            if (*end != ':')
                break;
            const float py = std::strtof(end + 1, &end);
            const bool down = end[0] == ':' && end[1] == 'L';
            if (down)
                end += 2;
            out.push_back({f, px, py, down});
            p = (*end == ',') ? end + 1 : end;
            if (*end != ',')
                break;
        }
        if (!out.empty())
            SDL_Log("[mouse-script] %u point(s) from AOM_MOUSE_SCRIPT", static_cast<unsigned>(out.size()));
        return out;
    }();
    const Point* hit = nullptr;
    for (const auto& pt : points)
        if (frame >= pt.frame)
            hit = &pt;
    if (!hit)
        return false;
    x = hit->x;
    y = hit->y;
    if (left)
        *left = hit->left;
    return true;
#else
    (void)frame;
    (void)x;
    (void)y;
    (void)left;
    return false;
#endif
}

inline bool mouseScriptActive() {
#if AOM_DEBUG_TOOLS
    return touchMouse().on || ::kernel::platform::hostGetEnv("AOM_MOUSE_SCRIPT") != nullptr;
#else
    return false;
#endif
}

}  // namespace aom::dbg
