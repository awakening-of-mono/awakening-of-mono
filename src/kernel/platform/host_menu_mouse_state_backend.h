#pragma once
// The pointer as the host's menus read it (host_menu_mouse_backend.h), on its own for tests/test_menu_mouse.cpp.
#include <SDL.h>

#include <cstdint>

namespace kernel {
namespace platform {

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
    // No menu has read the last sample: with frame_interpolation a display frame may run no game pass. Its presses,
    // its movement and its notches then stay for the next one.
    bool unread = false;

    void take(int nx, int ny, Uint32 buttons, bool nowValid) {
        const bool keep = unread && nowValid;
        if (tapped)
            buttons |= SDL_BUTTON(SDL_BUTTON_LEFT);  // it may be up again within the frame
        tapped = false;
        const bool l = nowValid && ((buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0 || (keep && leftPressed));
        const bool r = nowValid && ((buttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0 || (keep && rightPressed));
        moved = (keep && moved) || (nowValid && (valid || heldBack) && (nx != x || ny != y));
        leftPressed = l && (!left || (keep && leftPressed));
        rightPressed = r && (!right || (keep && rightPressed));
        valid = nowValid;
        x = nx;
        y = ny;
        left = l;
        right = r;
        wheel = wheelQueue + (keep ? wheel : 0);
        wheelQueue = 0;
        unread = true;
    }
};

}  // namespace platform
}  // namespace kernel
