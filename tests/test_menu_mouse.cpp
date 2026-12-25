// The pointer the host's menus read (host_menu_mouse_state_backend.h): a press that begins and ends on a display frame
// without a game pass still reaches the next pass, once.
// Build: cmake --build <dir> --target test_menu_mouse ; exit code 0 = all pass.
#include <cstdio>

#include "../src/kernel/platform/host_menu_mouse_state_backend.h"

using kernel::platform::HostMenuMouse;

static int failed = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++failed;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

// A game pass reads the sample.
static bool pass(HostMenuMouse& m) {
    m.unread = false;
    return m.leftPressed;
}

int main() {
    const Uint32 kLeft = SDL_BUTTON(SDL_BUTTON_LEFT);
    {
        // A finger: SDL's own button state never shows it.
        HostMenuMouse m;
        m.take(1, 1, 0, true);
        pass(m);
        m.tapped = true;
        m.take(50, 60, 0, true);
        CHECK(m.leftPressed && m.left);
        m.take(50, 60, 0, true);
        CHECK(m.leftPressed && m.left && m.moved && m.x == 50 && m.y == 60);
        CHECK(pass(m));
        m.take(50, 60, 0, true);
        CHECK(!pass(m) && !m.left && !m.moved);
        m.tapped = true;
        m.take(50, 60, 0, true);
        CHECK(pass(m));
    }
    {
        // A mouse button held over several frames is one press.
        HostMenuMouse m;
        m.take(1, 1, 0, true);
        pass(m);
        m.take(1, 1, kLeft, true);
        m.take(1, 1, kLeft, true);
        CHECK(pass(m));
        m.take(1, 1, kLeft, true);
        CHECK(!pass(m) && m.left);
        m.take(1, 1, 0, true);
        CHECK(!pass(m) && !m.left);
    }
    {
        // The wheel adds up; a pointer that left the window keeps nothing.
        HostMenuMouse m;
        m.wheelQueue = 1;
        m.take(1, 1, 0, true);
        m.wheelQueue = 2;
        m.take(1, 1, kLeft, true);
        CHECK(m.wheel == 3);
        m.take(1, 1, kLeft, false);
        CHECK(!m.leftPressed && !m.left && !m.moved);
    }
    std::printf("%s\n", failed ? "FAILED" : "all ok");
    return failed ? 1 : 0;
}
