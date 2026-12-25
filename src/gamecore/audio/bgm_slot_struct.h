#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

enum BgmSlotState : std::int32_t {  // guess
    kBgmSlotFree = 0,               // guess
    kBgmSlotOpenRequest = 1,        // guess
    kBgmSlotOpening = 2,            // guess
    kBgmSlotStandby = 3,            // guess
    kBgmSlotPlayRequest = 4,        // guess
    kBgmSlotPlaying = 5,            // guess
    kBgmSlotFadeCloseRequest = 6,   // guess
    kBgmSlotCloseRequest = 7,       // guess
    kBgmSlotClosing = 8,            // guess
    kBgmSlotClosed = 9,             // guess
};

// bgmSlots: 3 records (CreateBgmThread clears 0x9C, bgmStandby 0x34 per slot). +0x04 is also read
// as its low byte (0x40130B0C lbu a1,4(s0)).
struct BgmSlot {
    std::int32_t adpcm;
    std::uint32_t attr;
    std::int32_t state;  // guess
    float playVol;       // guess
    float volTarget;     // guess
    float volRate;       // guess
    float fadeTime;      // guess
    std::int32_t closeComplete;
    std::uint32_t stopCallback;  // guess
    std::int32_t flags;          // guess
    std::uint32_t voiceSetup;    // guess
    std::uint32_t hook;          // guess
    std::uint32_t hookArg;       // guess
};

static_assert(offsetof(BgmSlot, adpcm) == 0x00);
static_assert(offsetof(BgmSlot, attr) == 0x04);
static_assert(offsetof(BgmSlot, state) == 0x08);
static_assert(offsetof(BgmSlot, playVol) == 0x0C);
static_assert(offsetof(BgmSlot, volTarget) == 0x10);
static_assert(offsetof(BgmSlot, volRate) == 0x14);
static_assert(offsetof(BgmSlot, fadeTime) == 0x18);
static_assert(offsetof(BgmSlot, closeComplete) == 0x1C);
static_assert(offsetof(BgmSlot, stopCallback) == 0x20);
static_assert(offsetof(BgmSlot, flags) == 0x24);
static_assert(offsetof(BgmSlot, voiceSetup) == 0x28);
static_assert(offsetof(BgmSlot, hook) == 0x2C);
static_assert(offsetof(BgmSlot, hookArg) == 0x30);
static_assert(sizeof(BgmSlot) == 0x34);
// BgmSlot::attr bits as bgmScriptThreadEntry reads them: bit 0 (bgmAutoStart sets it) plays as soon as the slot is
// open instead of standing by; with bit 8 a standing-by or playing slot closes once bossGroup has no object.
inline constexpr std::uint32_t kBgmSlotAttrAutoPlay = 0x1u;
inline constexpr std::uint32_t kBgmSlotAttrBossBound = 0x100u;  // guess

}  // namespace gamecore
