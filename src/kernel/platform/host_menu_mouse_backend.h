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
#include "host_menu_mouse_state_backend.h"

namespace kernel {
namespace platform {

inline bool& hostMenuOwnsMouse() {
    static bool owns = false;
    return owns;
}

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
    if (window)
        SDL_GetWindowSize(window, &m.winW, &m.winH);
    m.take(x, y, b, valid && m.winW > 0 && m.winH > 0);
    m.heldBack = hostMenuMouseHeldBack();
}

}  // namespace platform
}  // namespace kernel
