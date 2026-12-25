#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One 0x30-byte block of the cell debugMotionTurnTextWork, indexed by the motion-direction request (1..5) in
// DebugDispMotionTurnRequest and handed to debugAnimatedTextLoop, which copies all six doublewords: +0x00 the RGBA
// floats, +0x10 the text, +0x20 the position pointer.
struct DebugMotionTurnText {
    float color[4];         // guess
    char text[0x10];        // guess
    std::uint32_t posAddr;  // guess
    std::uint8_t pad24[0xC];
};

static_assert(offsetof(DebugMotionTurnText, color) == 0x00);
static_assert(offsetof(DebugMotionTurnText, text) == 0x10);
static_assert(offsetof(DebugMotionTurnText, posAddr) == 0x20);
static_assert(sizeof(DebugMotionTurnText) == 0x30);

}  // namespace gamecore
