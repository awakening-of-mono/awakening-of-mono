#pragma once
// A host-drawn menu that takes the mouse (PC upgrade, setting options_ui): while set, the window lets
// go of a captured mouse and a click does not capture it again (aom::dbg::debugOwnsMouse); cleared,
// the window takes the mouse back if it held it before.
//
// The game's own sprite menus take it the same way while one reads the pad (spriteMenuTouch, from the
// sprite menus' mouse layer, manager/sprite/sprite_menu_mouse_backend.h): the host frame samples the
// pointer and its buttons once (hostMenuMouseSample) and the wheel notches the window gets while the
// mouse is free (hostMenuMouseWheel).
#include <SDL.h>

#include <cstdint>

#include "../../debug/harness/mouse_script.h"

namespace kernel {
namespace platform {

inline bool& hostMenuOwnsMouse() {
    static bool owns = false;
    return owns;
}

struct HostMenuMouse {
    std::uint32_t seq = 0;            // host frames sampled
    std::uint32_t spriteMenuSeq = 0;  // the frame a sprite menu last read the pad with the mouse on
    int x = 0, y = 0;                 // window pixels
    int winW = 0, winH = 0;           // the window's size in those pixels
    bool valid = false, moved = false;
    bool heldBack = false;                           // hostMenuMouseHeldBack at the last sample
    bool left = false, right = false;                // held
    bool leftPressed = false, rightPressed = false;  // this frame's edges
    bool tapped = false;                             // a finger went down since the last sample
    int wheelQueue = 0;                              // notches the window got while the mouse was free (+ up)
    int wheel = 0;                                   // this frame's notches, taken by the first reader
};
inline HostMenuMouse& hostMenuMouse() {
    static HostMenuMouse m;
    return m;
}

// A sprite menu read the pad this frame with the mouse layer on, or a host menu read its input
// (manager::menuui::MenuInputReader).
inline void spriteMenuTouch() {
    hostMenuMouse().spriteMenuSeq = hostMenuMouse().seq;
}

// The window lets go of the mouse: a host menu holds it, or a sprite menu read the pad within the last
// 20 frames (a menu fading between its layers keeps it).
inline bool hostMenuWantsMouse() {
    const HostMenuMouse& m = hostMenuMouse();
    return hostMenuOwnsMouse() || (m.spriteMenuSeq != 0 && m.seq - m.spriteMenuSeq <= 20u);
}

// A debug window took the last tap (aom::dbg::handleEvent): until the pointer is used elsewhere, no menu and no
// mouse binding sees it.
inline bool& hostMenuMouseHeldBack() {
    static bool held = false;
    return held;
}

// Once per host frame, after the window's events.
inline void hostMenuMouseSample(SDL_Window* window) {
    HostMenuMouse& m = hostMenuMouse();
    ++m.seq;
    int x = 0, y = 0;
    Uint32 b = SDL_GetMouseState(&x, &y);
    bool valid = window && SDL_GetMouseFocus() == window && !hostMenuMouseHeldBack();
    if (::aom::dbg::mouseScriptActive()) {
        float sx = 0, sy = 0;
        bool down = false;
        valid = window && !hostMenuMouseHeldBack() && ::aom::dbg::mouseScriptAt(m.seq - 1u, sx, sy, &down);
        x = static_cast<int>(sx);
        y = static_cast<int>(sy);
        b = down ? SDL_BUTTON(SDL_BUTTON_LEFT) : 0;
    }
    if (m.tapped)
        b |= SDL_BUTTON(SDL_BUTTON_LEFT);  // it may be up again within the frame
    m.tapped = false;
    if (window)
        SDL_GetWindowSize(window, &m.winW, &m.winH);
    valid = valid && m.winW > 0 && m.winH > 0;
    m.moved = valid && (m.valid || m.heldBack) && (x != m.x || y != m.y);
    m.heldBack = hostMenuMouseHeldBack();
    m.valid = valid;
    m.x = x;
    m.y = y;
    const bool l = valid && (b & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    const bool r = valid && (b & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
    m.leftPressed = l && !m.left;
    m.rightPressed = r && !m.right;
    m.left = l;
    m.right = r;
    m.wheel = m.wheelQueue;
    m.wheelQueue = 0;
}

}  // namespace platform
}  // namespace kernel
