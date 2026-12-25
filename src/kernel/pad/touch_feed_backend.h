#pragma once
// What the on-screen touch pad (touch_pad_backend.h) holds for port 0, read by the pad poll and the host menus.
#include <cstdint>

namespace kernel {
namespace touchpad {

struct Feed {
    bool active = false;     // the pad is the player's input device now
    bool pictures = false;   // no controller and the option on: legends show PlayStation buttons, the pad up or not
    std::uint16_t bits = 0;  // PadButton bits held
    std::uint8_t sticks[4] = {128, 128, 128, 128};  // left x, left y, right x, right y
    bool ownsMouse = false;                         // the last mouse press was SDL's copy of a finger
    std::uint32_t polls = 0;                        // times port 0 was polled
    std::uint32_t mapPoll = 0;                      // polls when the pause map last read the sticks, 0 never

    bool mapUp() const { return mapPoll != 0 && polls - mapPoll < 4; }
};
inline Feed& feed() {
    static Feed f;
    return f;
}

inline std::uint16_t heldBits() {
    return feed().active ? feed().bits : 0;
}

}  // namespace touchpad
}  // namespace kernel
