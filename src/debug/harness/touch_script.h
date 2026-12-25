#pragma once
// AOM_TOUCH_SCRIPT=<poll>:<finger>:<x>:<y>,<poll>:<finger>:up,<poll>:shot:<file>,... plays fingers on the on-screen pad
// for runs without a touch screen. <poll> counts port 0's pad polls; x and y are window pixels. A finger's first point
// puts it down, it moves evenly between its points, and "up" lifts it; "shot" saves the display to <file>. The first
// finger down is also the menus' mouse, as SDL makes it.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/pad/touch_pad_backend.h"
#include "../debug_hooks_backend.h"
#include "../frame_timing.h"
#include "mouse_script.h"

namespace aom::dbg {

inline void touchScriptFrame() {
#if AOM_DEBUG_TOOLS
    struct Point {
        std::uint32_t poll;
        int finger;
        float x, y;
        bool up;
        std::string shot;
    };
    static std::vector<Point> points = [] {
        std::vector<Point> out;
        const char* p = std::getenv("AOM_TOUCH_SCRIPT");
        while (p && *p) {
            char* end = nullptr;
            Point pt{};
            pt.poll = static_cast<std::uint32_t>(std::strtoul(p, &end, 10));
            if (end == p || *end != ':')
                break;
            if (std::strncmp(end + 1, "shot:", 5) == 0) {
                const char* const from = end + 6;
                const char* const to = std::strchr(from, ',');
                pt.finger = -1;
                pt.shot = to ? std::string(from, to) : std::string(from);
                out.push_back(pt);
                if (!to)
                    break;
                p = to + 1;
                continue;
            }
            pt.finger = static_cast<int>(std::strtol(end + 1, &end, 10));
            if (*end != ':')
                break;
            if (end[1] == 'u') {
                pt.up = true;
                end += 3;
            } else {
                pt.x = std::strtof(end + 1, &end);
                if (*end != ':')
                    break;
                pt.y = std::strtof(end + 1, &end);
            }
            out.push_back(pt);
            if (*end != ',')
                break;
            p = end + 1;
        }
        std::stable_sort(out.begin(), out.end(), [](const Point& a, const Point& b) { return a.poll < b.poll; });
        if (!out.empty())
            SDL_Log("[touch-script] %u point(s)", static_cast<unsigned>(out.size()));
        return out;
    }();
    if (points.empty())
        return;
    namespace tp = ::kernel::touchpad;
    static std::uint32_t s_done = 0;
    static int s_mouse = -1;
    struct At {
        bool down;
        float x, y;
    };
    static At s_at[10] = {};
    const std::uint32_t now = tp::feed().polls;
    const float w = static_cast<float>(std::max(1, tp::pad().winW)),
                h = static_cast<float>(std::max(1, tp::pad().winH));
    auto send = [&](Uint32 type, int finger, float x, float y) {
        const bool first = type == SDL_FINGERDOWN && s_mouse < 0;
        if (first) {
            s_mouse = finger;
            SDL_Event m{};
            m.type = SDL_MOUSEBUTTONDOWN;
            m.button.which = SDL_TOUCH_MOUSEID;
            tp::onEvent(m);
        }
        SDL_Event e{};
        e.type = type;
        e.tfinger.fingerId = finger;
        e.tfinger.x = x / w;
        e.tfinger.y = y / h;
        tp::onEvent(e);
        if (finger == s_mouse) {
            touchMouse() = {true, type != SDL_FINGERUP, x, y};
            if (type == SDL_FINGERUP)
                s_mouse = -1;
        }
    };
    for (; s_done < points.size() && points[s_done].poll <= now; ++s_done) {
        const Point& pt = points[s_done];
        if (!pt.shot.empty()) {
            requestFrameShot(pt.shot.c_str());
            continue;
        }
        At& at = s_at[pt.finger % 10];
        if (pt.up) {
            if (at.down)
                send(SDL_FINGERUP, pt.finger, at.x, at.y);
            at.down = false;
            continue;
        }
        send(at.down ? SDL_FINGERMOTION : SDL_FINGERDOWN, pt.finger, pt.x, pt.y);
        at = {true, pt.x, pt.y};
        SDL_Log("[touch-script] poll %u finger %d at %.0f,%.0f", now, pt.finger, pt.x, pt.y);
    }
    for (int f = 0; f < 10; ++f) {
        if (!s_at[f].down)
            continue;
        const Point *a = nullptr, *b = nullptr;
        for (const Point& pt : points)
            if (pt.finger == f) {
                if (pt.poll <= now)
                    a = &pt;
                else if (!b)
                    b = &pt;
            }
        if (!a || !b || a->up || b->up || b->poll == a->poll)
            continue;
        const float t = static_cast<float>(now - a->poll) / static_cast<float>(b->poll - a->poll);
        const float x = a->x + (b->x - a->x) * t, y = a->y + (b->y - a->y) * t;
        if (x != s_at[f].x || y != s_at[f].y) {
            send(SDL_FINGERMOTION, f, x, y);
            s_at[f].x = x;
            s_at[f].y = y;
        }
    }
#endif
}

}  // namespace aom::dbg
