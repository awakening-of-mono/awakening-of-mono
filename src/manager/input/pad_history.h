#pragma once
#include "../manager_cells_scalar.h"

#include <cstddef>
#include <cstdint>
#include <cstring>  // std::memcpy -- the lwl/lwr template load in shockRequest
#include "pad_manager_data.h"
#include "../animation/anime_table_sheet_struct.h"
#include "../../kernel/platform/coop_options_backend.h"

// Forward declarations for globals referenced by FlushPadHistory.
// Canonical definitions in src/manager/input/pad_history_count_decls.h.
namespace manager {
extern uint32_t& padHistoryCount;
extern uint32_t& padHistoryWriteIndex;
}  // namespace manager

namespace manager {

// Exact port of InitPadHistory (PREVIEW MANAGER 0x402C4948)
// UPGRADED: mods -- InitPadHistory is hookable
inline void InitPadHistory() {
    AOM_MOD_HOOK(InitPadHistory);
    ::padHistorySema() =                // 40114964/68
        ::kernel::iosCreateSema(1, 1);  // 40114958
}

// Exact port of shockRequest (RETAIL MANAGER 0x402D2790)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C4B08 -- returns 0 without a request while the cell 0x40322B54 is set
// UPGRADED: coop -- in player 2's context the request tests its Vibration and goes to port 1's pad
// UPGRADED: mods -- shockRequest is hookable
inline int32_t shockRequest(const void* node) {
    AOM_MOD_HOOK(shockRequest, node);
    uint32_t tmpl;
    std::memcpy(&tmpl, ::kernel::ps2mem::ps2ptr<uint8_t>(cell::manager::shockRequestTemplate), 4);

    const int16_t seId = static_cast<const ::manager::ShockList*>(node)->shockId;

    int32_t result = 0;  // 40114b40 daddu v1,zero,zero (always)

    // 40114b30 lw v0,<sect6 +0x96A0> -> the vibration-enable work POINTER at 0x40313120, the
    // very cell setVibrationEnableWorkAdrs (0x402C4AF8, just below) writes -- one PS2 cell, one
    // host storage. Both guards are PLAIN beq, so the zeroed result above always stands.
    const int32_t p = reinterpret_cast<const int32_t&>(vibrationEnableWorkAdrs());
    if (p != 0 &&
        ::kernel::platform::coop::vibrationOn(*::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(p))) !=
            0 &&
        *::kernel::ps2mem::ps2ptr<const int32_t>(cell::manager::shockManagerVibePause) == 0) {  // 402d27d8/dc
        // 40114b58 addiu v1,<sect6 +0x96A4> -> the request SEQUENCE counter at 0x40313124.
        // (shockRequestCalcVol above uses 0x40313128 -- a different cell, addend 0xFFFF96A8,
        //  verified separately; the two are adjacent, not the same counter.)
        int32_t* const seq = &shockRequestSeq();
        const int32_t old = *seq;  // 40114b68 lw v0,0(v1)
        *seq = old + 1;            // 40114b7c sw v0,0(v1) (delay slot)

        result = ::kernel::ios::Shock_Request(
            ::kernel::platform::coop::shockPadData(
                static_cast<std::int32_t>(cell::kernel::iosDefaultPadData + offsetof(::kernel::IosPadData, shockList))),
            seId, tmpl, old, 0);
    }
    return result;  // 40114b88 daddu v0,v1,zero
}

// Exact port of setVibrationEnableWorkAdrs (PREVIEW MANAGER 0x402C4AF8)
// UPGRADED: mods -- setVibrationEnableWorkAdrs is hookable
inline void setVibrationEnableWorkAdrs(void* address) {
    AOM_MOD_HOOK(setVibrationEnableWorkAdrs, address);
    vibrationEnableWorkAdrs() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(address));
}

// Exact port of FlushPadHistory (PREVIEW MANAGER 0x402C4620)
// UPGRADED: mods -- FlushPadHistory is hookable
// Folds the samples EntryPadHistory queued since the last call into each port's header words:
// +0 held, +4 last, +8 pressed, +0xC released, +0x10 auto-repeat, +0x54 sticks, +0xE88 hold
// counts, +0xF08 hold maxima, +0xF88 per-axis stick stability.
inline void FlushPadHistory() {
    AOM_MOD_HOOK(FlushPadHistory);
    PadManagerChannel* const kBase = padManagerData();
    constexpr std::int32_t kSlots = 30;

    // 0x40321A4C: sect-13 NOBITS base 0x4031B200 + addend 0x684C, the id InitPadHistory stores.
    ::kernel::iosWaitSema(reinterpret_cast<volatile std::int32_t&>(::padHistorySema()));  // 40114654

    for (PadManagerChannel* h = kBase; h < kBase + 2; ++h) {
        h->state.pressed = 0;  // 40114668/88
        h->state.released = 0;
        h->state.repeat = 0;
    }

    std::uint32_t& count = ::padHistoryCount();
    std::uint32_t& index = ::padHistoryWriteIndex();
    if (count != 0) {  // 40114698
        for (std::uint32_t port = 0; port < 2; ++port) {
            PadManagerChannel* const h = kBase + port;
            std::int32_t first = static_cast<std::int32_t>(index) - static_cast<std::int32_t>(count);
            if (first < 0)
                first += kSlots;      // 401146e0 movn
            h->state.held = 0;    // 401146e4
            for (std::int32_t i = 31; i >= 0; --i)
                h->maxHoldFrames[i] = 0;  // 401146f0..708

            for (std::int32_t n = 0; n < static_cast<std::int32_t>(count); ++n) {
                std::int32_t k = n + first;
                if (k >= kSlots)
                    k -= kSlots;  // 40114744 movz
                const ::kernel::IosPadData* const slot = &h->history[k];
                const std::uint32_t buttons = slot->held;  // 40114768
                const std::uint32_t changed = buttons ^ h->state.prevHeld;
                h->state.pressed |= changed & buttons;    // 40114788
                h->state.prevHeld = buttons;              // 4011478c
                h->state.released |= changed & ~buttons;  // 401147a4
                h->state.held |= buttons;                 // 401147a8
                h->state.repeat |= slot->repeat;          // 401147b4
                for (std::uint32_t b = 0; b < 4; ++b)
                    (&h->state.leftStickX)[b] = (&slot->leftStickX)[b];
                for (std::uint32_t bit = 0; bit < 32; ++bit) {
                    std::uint32_t& held = h->holdFrames[bit];
                    std::uint32_t& maxHeld = h->maxHoldFrames[bit];
                    if (((buttons >> bit) & 1u) != 0) {
                        ++held;  // 401147f4..800
                    } else {
                        if (maxHeld < held)
                            maxHeld = held;  // 40114810..818
                        held = 0;            // 4011481c
                    }
                }
            }

            const std::int32_t cur = static_cast<std::int32_t>(index);  // 40114844/50
            for (std::uint32_t axis = 0; axis < 4; ++axis) {
                const std::int32_t now = (&h->state.leftStickX)[axis];  // 40114868
                std::uint32_t stable = 0;
                bool broke = false;
                for (std::int32_t back = 1; back < kSlots; ++back) {
                    std::int32_t k = cur - back;
                    if (k < 0)
                        k += kSlots;  // 40114888 movz
                    const std::int32_t ref = (&h->history[k].leftStickX)[axis];
                    const std::int32_t d = (ref - now < 0) ? now - ref : ref - now;
                    if (d >= 97) {
                        broke = true;
                        break;
                    }  // 401148ac/b4 slti 97
                    ++stable;
                }
                h->stickStableFrames[axis] = static_cast<std::int32_t>(broke ? stable : 30u);  // 401148dc/e4
            }
        }
        count = 0;  // 40114908
    }

    ::kernel::iosSignalSema(reinterpret_cast<volatile std::int32_t&>(::padHistorySema()));  // 4011493c j
}

// Exact port of EntryPadHistory (PREVIEW MANAGER 0x402C4418)
// UPGRADED: mods -- EntryPadHistory is hookable
inline void EntryPadHistory() {
    AOM_MOD_HOOK(EntryPadHistory);
    std::uint32_t* const writeIndex = &::padHistoryWriteIndex();
    std::uint32_t* const sampleCount = &::padHistoryCount();
    PadManagerChannel* const blocks = padManagerData();  // s5 @40114470 is its +0x78

    constexpr std::int32_t kSlots = 30;    // the 29 at 4011441c / the 30s at 401145d0/e4
    constexpr std::int32_t kPadCount = 2;  // slti v0,s2,2 @40114598

    // 40114438 `addiu v1,v1,-1` / 40114440 `slti a0,v1,0` / 40114448 `movn v1,a1,a0`
    // (a1 was preloaded with 29 at 4011441c): prev = index-1, wrapping to 29 at -1.
    std::int32_t prev = static_cast<std::int32_t>(*writeIndex) - 1;
    if (prev < 0) {
        prev = kSlots - 1;
    }

    for (std::int32_t pad = 0; pad < kPadCount; ++pad) {  // 40114598/9c
        // 40114478 reloads the index every pass (s3-relative lw), so it is read here too.
        const std::int32_t cur = static_cast<std::int32_t>(*writeIndex);
        ::kernel::IosPadData* const dst = &blocks[pad].history[cur];
        const ::kernel::IosPadData* const src = &blocks[pad].history[prev];

        std::memcpy(dst, src, sizeof(::kernel::IosPadData));

        // 40114590 jal iosPadRead, a0 = the pad number captured at 40114540 (BEFORE s2 is
        // bumped at 40114570), a1 = the same slot the copy just filled (40114588 uses s1
        // before its 4011458c increment; 40114594 is the delay slot adding s5).
        ::kernel::iosPadRead(pad, dst);
    }

    // 0x40321A4C: sect-13 NOBITS base 0x4031B200 + addend 0x684C (401145a4/a8).
    const std::int32_t padHistorySema = reinterpret_cast<volatile std::int32_t&>(::padHistorySema());
    ::kernel::iosWaitSema(padHistorySema);  // 401145ac

    // 401145bc..401145e0.  Note the ORDER: the count store at 401145dc is the `bne` delay
    // slot, so it ALWAYS runs -- the count is bumped before the index is tested for wrap.
    const std::int32_t index = static_cast<std::int32_t>(*writeIndex) + 1;   // 401145c8
    *writeIndex = static_cast<std::uint32_t>(index);                         // 401145cc
    const std::int32_t count = static_cast<std::int32_t>(*sampleCount) + 1;  // 401145d4
    *sampleCount = static_cast<std::uint32_t>(count);                        // 401145dc
    if (index >= kSlots) {                                                   // 401145d0/d8
        *writeIndex = 0;                                                     // 401145e0
    }
    // 401145e4/e8 is a BRANCH-LIKELY (`bnel`): its delay slot runs only when count < 30, so
    // the saturation store at 401145f4 is reached exactly when count >= 30.
    if (count >= kSlots) {
        *sampleCount = static_cast<std::uint32_t>(kSlots - 1);  // 401145f0/f4
    }
    ::kernel::iosSignalSema(padHistorySema);  // 40114618 j
}

}  // namespace manager
