#pragma once
#include "../../gamecore/gamecore_cells_scalar.h"
#include "../../gamecore/boot/gc_global_var_struct.h"
// coop (PC upgrade): any pad drives the menus and can pause (split-screen plan, decision 6).
// FlushPadHistory folds each port's samples into its own block of padManagerData (stride 0xF98).
// After it, port 1's block is merged into block 0, which the menus, the title and the pause test read:
// every button and the sticks while no player is driven, only START and SELECT while one is. Before
// the next flush the merged words go back to port 0's own values, so port 0's edge and hold history
// (+4 last, +0xE88 hold counts) never sees port 1.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "pad_manager_data.h"

namespace manager {

namespace coop_pad_detail {

// The header words FlushPadHistory writes: +0 held, +4 last, +8 pressed, +0xC released, +0x10
// auto-repeat, +0x54 sticks; and its tail: +0xE88 hold counts, +0xF08 hold maxima, +0xF88 stick stability.
constexpr std::uint32_t kHeadLen = offsetof(::kernel::IosPadData, shockList);
constexpr std::uint32_t kTailOff = offsetof(PadManagerChannel, holdFrames),
                        kTailLen = sizeof(PadManagerChannel) - kTailOff;
constexpr std::uint32_t kStartSelect = 0x900u;  // padManagerData bits 11 (START) and 8 (SELECT)

struct Snapshot {
    bool active = false;
    std::uint8_t origHead[kHeadLen], mergedHead[kHeadLen];
    std::uint8_t origTail[kTailLen], mergedTail[kTailLen];
};
inline Snapshot& snapshot() {
    static Snapshot s;
    return s;
}

inline void restoreRange(std::uint8_t* cur, const std::uint8_t* orig, const std::uint8_t* merged, std::uint32_t len) {
    for (std::uint32_t i = 0; i < len; i += 4)
        if (std::memcmp(cur + i, merged + i, 4) == 0)  // a word the game changed since the merge stays
            std::memcpy(cur + i, orig + i, 4);
}

// A player is driven when the game is not paused (gcGlobalVar+0x1AC, PauseGame/ReleaseGame: the pause
// menu, the map, cutscenes, fades and the title hold it), the game-state change bit of __gameMode
// (0x4022CBD8 bit 0, which also refuses the pause in st_gameflow) is clear, and the player group
// (gcGlobalVar+0x2B0) holds an object.
inline bool playerDriven() {
    const std::int32_t paused = gcGlobal()->pauseGame;
    const std::int32_t gameMode = ::__gameMode();
    if (paused != 0 || (gameMode & 1) != 0)
        return false;
    std::int32_t first = 0;
    return ::kernel::isysGroupCollect(
               static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), &first, 1) > 0;
}

}  // namespace coop_pad_detail

// Before FlushPadHistory (the iStart hook): give block 0 back the words the last merge changed.
inline void coopPadMergeRestore() {
    using namespace coop_pad_detail;
    Snapshot& s = snapshot();
    if (!s.active)
        return;
    s.active = false;
    std::uint8_t* const b0 = reinterpret_cast<std::uint8_t*>(padManagerData());
    restoreRange(b0, s.origHead, s.mergedHead, kHeadLen);
    restoreRange(b0 + kTailOff, s.origTail, s.mergedTail, kTailLen);
}

// The player whose pad pressed START while play was driven: the pause menu's owner (0 or 1).
inline int& coopMenuOwner() {
    static int owner = 0;
    return owner;
}

// After FlushPadHistory: merge port 1's block into block 0.
inline void coopPadMergeApply() {
    using namespace coop_pad_detail;
    if (!::kernel::platform::coopOn())
        return;
    if (!::kernel::getPadSystem().fed(1)) {  // no second controller: a menu it drove answers to the first one
        ::kernel::platform::coop::padUntagPlayer(1);
        return;
    }
    Snapshot& s = snapshot();
    PadManagerChannel* const c0 = padManagerData();
    const PadManagerChannel* const c1 = c0 + 1;
    std::uint8_t* const b0 = reinterpret_cast<std::uint8_t*>(c0);
    std::memcpy(s.origHead, b0, kHeadLen);
    std::memcpy(s.origTail, b0 + kTailOff, kTailLen);

    const bool menus = !playerDriven();
    const std::uint32_t mask = menus ? 0xFFFFFFFFu : kStartSelect;
    if (!menus) {
        constexpr std::uint32_t kStart = 0x800u;  // padManagerData bit 11
        if ((c1->state.pressed & kStart) != 0)
            coopMenuOwner() = 1;
        else if ((c0->state.pressed & kStart) != 0)
            coopMenuOwner() = 0;
    }
    for (auto f : {&::kernel::IosPadData::held, &::kernel::IosPadData::prevHeld, &::kernel::IosPadData::pressed,
                   &::kernel::IosPadData::released, &::kernel::IosPadData::repeat})
        c0->state.*f = c0->state.*f | (c1->state.*f & mask);
    for (std::uint32_t bit = 0; bit < 32; ++bit) {
        if (((mask >> bit) & 1u) == 0)
            continue;
        // hold counts, hold maxima: the longer hold
        for (auto tbl : {&PadManagerChannel::holdFrames, &PadManagerChannel::maxHoldFrames}) {
            if ((c1->*tbl)[bit] > (c0->*tbl)[bit])
                (c0->*tbl)[bit] = (c1->*tbl)[bit];
        }
    }
    if (menus) {
        for (std::uint32_t axis = 0; axis < 4; ++axis) {  // the stick further from centre, with its stability
            std::uint8_t& stick0 = (&c0->state.leftStickX)[axis];
            const std::uint8_t stick1 = (&c1->state.leftStickX)[axis];
            if (std::abs(stick1 - 128) > std::abs(stick0 - 128)) {
                stick0 = stick1;
                c0->stickStableFrames[axis] = c1->stickStableFrames[axis];
            }
        }
    }

    std::memcpy(s.mergedHead, b0, kHeadLen);
    std::memcpy(s.mergedTail, b0 + kTailOff, kTailLen);
    s.active = true;
}

}  // namespace manager
