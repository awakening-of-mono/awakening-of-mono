#pragma once
#include <cstdint>
#include "../script/scr_condition/exec_condition.h"  // gamecore::execCondition (0x401FA890)
#include "adpcm_orient_struct.h"
#include "bgm_channel_struct.h"

namespace gamecore {

std::int32_t bgmStandbyWithPriority(std::int32_t entry, std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                    std::int32_t cb0, std::int32_t cb1, float vol);

// Exact port of execConditionSlotLoop (RETAIL GAMECORE 0x4012E8A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012AB10 -- 0x50-byte records; a playing record is stopped only
// after its condition has failed for longer than its delay (+0x10)
// UPGRADED: mods -- execConditionSlotLoop is hookable
// UNRECOVERABLE: whether the function returns a value: v0 at the exits is the frame teardown's leftover and
// both callers discard it. CHOICE: `void`; the result goes through outSlot.
inline void execConditionSlotLoop(std::int32_t entries, std::int32_t count, std::int32_t priority,
                                  std::int32_t currentChannel, std::int32_t* outSlot, std::int32_t scriptCtx,
                                  std::int32_t hook, std::int32_t callback) {
    AOM_MOD_HOOK(execConditionSlotLoop, entries, count, priority, currentChannel, outSlot, scriptCtx, hook, callback);
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t slot = *outSlot;  // s0
    if (slot != 0) {
        if (ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->state == ::gamecore::kBgmChannelStandby)
            return;
        if (priority < ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->pri)
            return;
    }
    auto stop = [](std::uint32_t chan) {
        if (static_cast<std::uint32_t>(ps2ptr<BgmChannel>(chan)->state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->retryFlags &= ~3u;
            ps2ptr<BgmChannel>(chan)->state = ::gamecore::kBgmChannelStop;
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->channel = 0;
        }
    };
    std::uint32_t rec = static_cast<std::uint32_t>(entries);
    for (std::int32_t i = 0; i < count; ++i, rec += sizeof(AdpcmOrient)) {
        const std::uint32_t cond = rec + offsetof(AdpcmOrient, startCondition);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(cond);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(cond - tag.back()) : 0u;
        if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol))
            continue;
        if (currentChannel != 0 && currentChannel == static_cast<std::int32_t>(ps2ptr<AdpcmOrient>(rec)->channel))
            continue;
        if (slot != 0 && ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->attr == rec) {
            if (ps2ptr<AdpcmOrient>(rec)->startHold != 0)
                break;
            if (execCondition(static_cast<std::uint64_t>(static_cast<std::uint32_t>(scriptCtx)), cond) != 0) {
                reinterpret_cast<std::int32_t&>(ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond1FalseTime) =
                    0;
                break;
            }
            const float waited =
                ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond1FalseTime + gcGlobal()->gameDelta;
            ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond1FalseTime = waited;
            if (!(ps2ptr<AdpcmOrient>(rec)->startStopDelay < waited))
                break;
            stop(static_cast<std::uint32_t>(slot));
            slot = 0;
        }
        if (((ps2ptr<AdpcmOrient>(rec)->retryFlags >> 1) & 1u) == 0) {
            if (static_cast<std::int32_t>(ps2ptr<AdpcmOrient>(rec)->channel) != 0)
                continue;
            if (execCondition(static_cast<std::uint64_t>(static_cast<std::uint32_t>(scriptCtx)), cond) == 0)
                continue;
        }
        if (slot != 0)
            stop(static_cast<std::uint32_t>(slot));
        slot = bgmStandbyWithPriority(static_cast<std::int32_t>(rec), priority, 1, scriptCtx, hook, callback, 100.0f);
        if (slot == 0 && ps2ptr<AdpcmOrient>(rec)->startHold != 0)
            ps2ptr<AdpcmOrient>(rec)->retryFlags |= 2u;
        break;
    }
    *outSlot = slot;
}

// Exact port of execConditionSlotLoopCurrent (RETAIL GAMECORE 0x4012EB40), unnamed FUN_4012eb40
// Name invented: not in the binary
// UPGRADED: mods -- execConditionSlotLoopCurrent is hookable
// The second pass over the same records, on the second condition (+0x14) and its delay (+0x1C): a record
// whose channel is the caller's current one (*current) releases it.
inline void execConditionSlotLoopCurrent(std::int32_t entries, std::int32_t count, std::int32_t priority,
                                         std::int32_t* outSlot, std::int32_t* current, std::int32_t scriptCtx,
                                         std::int32_t hook, std::int32_t callback) {
    AOM_MOD_HOOK(execConditionSlotLoopCurrent, entries, count, priority, outSlot, current, scriptCtx, hook, callback);
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t slot = *outSlot;  // s0
    if (slot != 0 && ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->state == ::gamecore::kBgmChannelStandby)
        return;
    auto stop = [](std::uint32_t chan) {
        if (static_cast<std::uint32_t>(ps2ptr<BgmChannel>(chan)->state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->retryFlags &= ~3u;
            ps2ptr<BgmChannel>(chan)->state = ::gamecore::kBgmChannelStop;
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->channel = 0;
        }
    };
    std::uint32_t rec = static_cast<std::uint32_t>(entries);
    for (std::int32_t i = 0; i < count; ++i, rec += sizeof(AdpcmOrient)) {
        const std::uint32_t cond = rec + offsetof(AdpcmOrient, currentCondition);
        if (slot != 0 && ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->attr == rec) {
            if (ps2ptr<AdpcmOrient>(rec)->currentHold != 0)
                break;
            if (execCondition(static_cast<std::uint64_t>(static_cast<std::uint32_t>(scriptCtx)), cond) != 0) {
                reinterpret_cast<std::int32_t&>(ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond2FalseTime) =
                    0;
                break;
            }
            const float waited =
                ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond2FalseTime + gcGlobal()->gameDelta;
            ps2ptr<BgmChannel>(static_cast<std::uint32_t>(slot))->cond2FalseTime = waited;
            if (!(ps2ptr<AdpcmOrient>(rec)->currentStopDelay < waited))
                break;
            stop(static_cast<std::uint32_t>(slot));
            slot = 0;
        }
        const std::int32_t owner =
            static_cast<std::int32_t>(ps2ptr<AdpcmOrient>(rec)->channel);  // s1, the bne's delay slot
        if ((ps2ptr<AdpcmOrient>(rec)->retryFlags & 1u) == 0) {
            if (owner != 0 && owner != *current)
                continue;
            if (execCondition(static_cast<std::uint64_t>(static_cast<std::uint32_t>(scriptCtx)), cond) == 0)
                continue;
        }
        if (slot != 0)
            stop(static_cast<std::uint32_t>(slot));
        if (owner != 0) {
            slot = owner;  // 0x4012ECD8, the bne's delay slot: taken or not
            if (owner == *current) {
                ps2ptr<BgmChannel>(static_cast<std::uint32_t>(owner))->standbyHold = 0;
                *current = 0;
                ps2ptr<AdpcmOrient>(rec)->retryFlags &= ~3u;
                break;
            }
        }
        slot = bgmStandbyWithPriority(static_cast<std::int32_t>(rec), priority, 0, scriptCtx, hook, callback, 100.0f);
        if (slot == 0 && ps2ptr<AdpcmOrient>(rec)->currentHold != 0)
            ps2ptr<AdpcmOrient>(rec)->retryFlags |= 1u;
        break;
    }
    *outSlot = slot;
}

// Exact port of bgmPackageTickProc (RETAIL GAMECORE 0x4012ED90), unnamed FUN_4012ed90
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012AD80 -- both condition passes per entry, the 0x50-byte records
// UPGRADED: mods -- bgmPackageTickProc is hookable
// The kind-1 package's two entries, priority 4 - i, with the bossNormalHook / clearBossBgmSlots words.
// Reached only by bgmScriptBossTickProc's tail `j`.
inline void bgmPackageTickProc(void* scriptObj) {
    AOM_MOD_HOOK(bgmPackageTickProc, scriptObj);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kPkg = cell::gamecore::adpcmPackageSingle;
    constexpr std::uint32_t kCurrent = cell::gamecore::bgmPackageCurrent;
    constexpr std::uint32_t kCurObj = cell::gamecore::bgmCurrentObj;
    if (kPkg == 0) {  // 0x4012EDC4 tests the cell's ADDRESS, never 0
        *ps2ptr<std::int32_t>(kCurObj) = 0;
        ps2ptr<std::int32_t>(kCurrent)[0] = 0;
        ps2ptr<std::int32_t>(kCurrent)[1] = 0;
        return;
    }
    const std::int32_t ctx = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(scriptObj));
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t hook =
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(fn::gamecore::bossNormalHook));
    const std::int32_t cb =
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(fn::gamecore::clearBossBgmSlots));
    for (std::int32_t i = 0; i < 2; ++i) {
        const std::uint32_t ref = *ps2ptr<std::uint32_t>(kPkg) + 4u * static_cast<std::uint32_t>(i) + 4u;
        std::uint32_t recs = 0;
        {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                recs = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        const std::int32_t pri = 4 - i;
        if (recs == 0 || pri < bgmMinPriority())
            continue;
        std::int32_t count = 0;
        {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);
        }
        std::int32_t* const cur = &ps2ptr<std::int32_t>(kCurrent)[i];
        execConditionSlotLoop(static_cast<std::int32_t>(recs), count, pri, *cur, ps2ptr<std::int32_t>(kCurObj), ctx,
                              hook, cb);
        execConditionSlotLoopCurrent(static_cast<std::int32_t>(recs), count, pri, cur, ps2ptr<std::int32_t>(kCurObj),
                                     ctx, hook, cb);
    }
}

}  // namespace gamecore
