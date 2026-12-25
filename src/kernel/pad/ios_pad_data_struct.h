#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

enum IosPadButtons : std::uint32_t {
    kIosPadL2 = 0x1u,         // guess
    kIosPadR2 = 0x2u,         // guess
    kIosPadL1 = 0x4u,         // guess
    kIosPadR1 = 0x8u,         // guess
    kIosPadTriangle = 0x10u,  // guess
    kIosPadCircle = 0x20u,    // guess
    kIosPadCross = 0x40u,     // guess
    kIosPadSquare = 0x80u,    // guess
    kIosPadSelect = 0x100u,   // guess
    kIosPadL3 = 0x200u,       // guess
    kIosPadR3 = 0x400u,       // guess
    kIosPadStart = 0x800u,    // guess
    kIosPadUp = 0x1000u,      // guess
    kIosPadRight = 0x2000u,   // guess
    kIosPadDown = 0x4000u,    // guess
    kIosPadLeft = 0x8000u,    // guess
};

// GAMEUTIL_is_push_or_down_1p_button's mode: the IosPadData button word it tests (any other value reads held).
enum IosPadButtonWord : std::int32_t {
    kIosPadWordHeld = 0,
    kIosPadWordPressed = 1,
    kIosPadWordReleased = 2,
    kIosPadWordRepeat = 3,
};

// One port's record of iosDefaultPadData (0x78 x 2, written by iosPadTickProc, copied whole by iosPadRead).
// The same record heads each padManagerData port block and fills its history ring. Button words are
// (byte 0x104 << 8) | byte 0x105 of the pad driver record; leftStickX..rightStickY are its bytes 0x108,
// 0x109, 0x106, 0x107.
struct IosPadData {
    std::uint32_t held;        // guess
    std::uint32_t prevHeld;    // guess
    std::uint32_t pressed;     // guess
    std::uint32_t released;    // guess
    std::uint32_t repeat;      // guess
    float repeatDeadline[16];  // guess
    std::uint8_t leftStickX;   // guess
    std::uint8_t leftStickY;   // guess
    std::uint8_t rightStickX;  // guess
    std::uint8_t rightStickY;  // guess
    std::uint32_t shockList;   // guess
    std::uint32_t shockAlloc;  // guess
    std::uint32_t shockFree;   // guess
    std::uint32_t shockPool;   // guess
    std::uint8_t motorA;       // guess
    std::uint8_t motorB;       // guess
    std::uint8_t pad6A[0x2];
    std::uint16_t motorRamp;      // guess
    std::uint16_t motorAccum;     // guess
    std::uint8_t actuatorParams;  // guess
    std::uint8_t actuatorLarge;   // guess
    std::uint8_t pad72[0x6];
};
static_assert(offsetof(IosPadData, held) == 0x00);
static_assert(offsetof(IosPadData, prevHeld) == 0x04);
static_assert(offsetof(IosPadData, pressed) == 0x08);
static_assert(offsetof(IosPadData, released) == 0x0C);
static_assert(offsetof(IosPadData, repeat) == 0x10);
static_assert(offsetof(IosPadData, repeatDeadline) == 0x14);
static_assert(offsetof(IosPadData, leftStickX) == 0x54);
static_assert(offsetof(IosPadData, leftStickY) == 0x55);
static_assert(offsetof(IosPadData, rightStickX) == 0x56);
static_assert(offsetof(IosPadData, rightStickY) == 0x57);
static_assert(offsetof(IosPadData, shockList) == 0x58);
static_assert(offsetof(IosPadData, shockAlloc) == 0x5C);
static_assert(offsetof(IosPadData, shockFree) == 0x60);
static_assert(offsetof(IosPadData, shockPool) == 0x64);
static_assert(offsetof(IosPadData, motorA) == 0x68);
static_assert(offsetof(IosPadData, motorB) == 0x69);
static_assert(offsetof(IosPadData, motorRamp) == 0x6C);
static_assert(offsetof(IosPadData, motorAccum) == 0x6E);
static_assert(offsetof(IosPadData, actuatorParams) == 0x70);
static_assert(offsetof(IosPadData, actuatorLarge) == 0x71);
static_assert(sizeof(IosPadData) == 0x78);

}  // namespace kernel
