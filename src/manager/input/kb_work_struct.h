#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One key of the keyboard work: kbInit and kbGetStatus touch only bit 0 (held) of the first word.
struct KbKeyState {
    std::uint32_t flags;
    std::uint8_t pad04[0x8];
};
static_assert(sizeof(KbKeyState) == 0xC);

// The keyboard work kbInit clears and kbGetStatus latches (MANAGER .bss +0x33D0, no retail symbol): the IOP-filled
// key table and modifier, two history banks that alternate each kbGetStatus, the latched modifier and the bank.
struct KbWork {
    KbKeyState keys[256];
    std::uint32_t modifier;
    KbKeyState history[2][256];
    std::uint32_t latchedModifier;
    std::uint32_t bank;
};
static_assert(offsetof(KbWork, modifier) == 0xC00);
static_assert(offsetof(KbWork, history) == 0xC04);
static_assert(offsetof(KbWork, latchedModifier) == 0x2404);
static_assert(offsetof(KbWork, bank) == 0x2408);
static_assert(sizeof(KbWork) == 0x240C);

}  // namespace manager
