#pragma once
#include <cstdint>
#include "../sscript_work_struct.h"
#include "../scr_condition/exec_condition.h"  // gamecore::execCondition (0x401FA890), DldSysUndefSymbol
#include "../../audio/bgm_package_tick.h"  // gamecore::execConditionSlotLoop (0x4012AB10) + its bgmStandbyWithPriority

namespace gamecore {

inline std::uint64_t SCRGetFirstObj(std::uint32_t listAddr);

// Exact port of soundScriptTickProc (RETAIL GAMECORE 0x4012F7B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012B668 -- both condition passes per package (execConditionSlotLoop, execConditionSlotLoopCurrent)
// UPGRADED: mods -- soundScriptTickProc is hookable
inline void soundScriptTickProc(void* scriptObj) {
    AOM_MOD_HOOK(soundScriptTickProc, scriptObj);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kSlots = cell::gamecore::adpcmPackageSlots3;
    constexpr std::uint32_t kCurrent = cell::gamecore::soundScriptCurrent;
    constexpr std::uint32_t kCurObj = cell::gamecore::bgmCurrentObj;
    const std::int32_t ctx = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(scriptObj));
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t hook =
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(fn::gamecore::scriptNormalHook));
    const std::int32_t cb =
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(fn::gamecore::clearScriptBgmSlots));
    for (std::int32_t slot = 0; slot < 5; ++slot) {
        const std::uint32_t obj = *ps2ptr<std::uint32_t>(kSlots + 4u * static_cast<std::uint32_t>(slot));
        if (obj == 0)
            continue;
        const std::uint32_t ref = obj + 4u;
        std::uint32_t recs = 0;
        {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                recs = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (recs == 0 || 8 < bgmMinPriority())
            continue;
        std::int32_t count = 0;
        {
            const std::uint32_t ref2 = *ps2ptr<std::uint32_t>(kSlots + 4u * static_cast<std::uint32_t>(slot)) + 4u;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref2);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref2 - tag.back()) : 0u;
            if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);
        }
        execConditionSlotLoop(static_cast<std::int32_t>(recs), count, 8, *ps2ptr<std::int32_t>(kCurrent),
                              ps2ptr<std::int32_t>(kCurObj), ctx, hook, cb);
        execConditionSlotLoopCurrent(static_cast<std::int32_t>(recs), count, 8, ps2ptr<std::int32_t>(kCurrent),
                                     ps2ptr<std::int32_t>(kCurObj), ctx, hook, cb);
    }
}

// Exact port of updateSScriptSystem (PREVIEW GAMECORE 0x40208D30).
// UPGRADED: mods -- updateSScriptSystem is hookable
inline void updateSScriptSystem(void* scriptObj) {
    AOM_MOD_HOOK(updateSScriptSystem, scriptObj);
    SScriptWork* const work = ::kernel::ps2mem::ps2ptr<SScriptWork>(cell::gamecore::sScriptWork);

    // gcGlobalVar (sect5, sym.addr 0x210 -> 0x40209000) + 0x268: the LO16 at 0x40208D44.
    const std::uint64_t obj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 0x40208D50
    // 0x40208D60 is the delay slot of a PLAIN `beq v0,zero`, so the store precedes the test.
    work->playerObj = static_cast<std::int32_t>(obj);
    if (obj == 0)
        return;  // 0x40208D5C
    work->playerLayout = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 0x40208D64/70
    soundScriptTickProc(scriptObj);  // 0x40208D80  j, tail call
}

}  // namespace gamecore
