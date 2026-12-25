#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// The boot ELF's per-port driver record padSysGet returns (port * 0x140 into a .bss array): padSysTickProc's masks,
// buttons, sticks, port state and phase, and the socket padsysInit stores and padSysVibSetAcrParam reads back.
struct PadSysRecord {
    std::uint8_t pad00[0x100];
    std::uint8_t buttonMask[2];  // ANDed into buttons each tick
    std::uint8_t stickMask;      // zero: the sticks read centred (0x7F)
    std::uint8_t pad103;
    std::uint8_t buttons[2];  // held, active high: buttons[0] << 8 | buttons[1]
    std::uint8_t sticks[4];   // right x, right y, left x, left y
    std::uint8_t pad10A[0xE];
    std::int32_t state;
    std::int32_t socket;
    std::int32_t phase;
    std::uint8_t pad124[0x1C];
};
static_assert(offsetof(PadSysRecord, buttonMask) == 0x100);
static_assert(offsetof(PadSysRecord, stickMask) == 0x102);
static_assert(offsetof(PadSysRecord, buttons) == 0x104);
static_assert(offsetof(PadSysRecord, sticks) == 0x106);
static_assert(offsetof(PadSysRecord, state) == 0x118);
static_assert(offsetof(PadSysRecord, socket) == 0x11C);
static_assert(offsetof(PadSysRecord, phase) == 0x120);
static_assert(sizeof(PadSysRecord) == 0x140);

}  // namespace kernel
