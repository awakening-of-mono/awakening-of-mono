#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"

#include <cstring>
#include <cstdint>

#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncStartEventDemoGameModeCheck (RETAIL GAMECORE 0x40218208)
// UPGRADED: mods -- SCRFuncStartEventDemoGameModeCheck is hookable
inline void SCRFuncStartEventDemoGameModeCheck(int obj, std::int32_t flagId, int lwsMode, int spawnChild,
                                               uint32_t* lwsRef, uint32_t* bgmRef, std::int32_t condRef, float duration,
                                               float activeFlagId, float clsFlagId, float gateFlags) {
    AOM_MOD_HOOK(SCRFuncStartEventDemoGameModeCheck, obj, flagId, lwsMode, spawnChild, lwsRef, bgmRef, condRef,
                 duration, activeFlagId, clsFlagId, gateFlags);
    // getGameClearCnt: declared at global scope above (its body is global scope).
    extern std::int32_t getGameHardMode();  // canonical: scr_chara.h:14
    extern const int32_t& gstatTimeAttackMode;

    // Game-mode gates.
    if (getGameClearCnt() != 0) {
        return;
    }
    if (getGameHardMode() != 0) {
        return;
    }
    if (gstatTimeAttackMode != 0) {
        return;
    }
    if (flagId != 0 && _gameFlagChk(static_cast<uint32_t>(flagId)) != 0) {
        return;
    }
    if (execCondition(static_cast<uint64_t>(static_cast<uint32_t>(obj)),
                      static_cast<uint64_t>(static_cast<uint64_t>(condRef))) == 0) {
        return;
    }

    // Resolve the t1 ref (no array index/stride term) -> lws.
    int lws;
    {
        int base;
        uint32_t o = *lwsRef & ::kernel::ps2mem::kBackRefOffsetMask;
        if (o == 0) {
            base = 0;
        } else {
            base = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(lwsRef) - o);
        }
        if (base == 0 || base == static_cast<int>(DldSysUndefSymbol)) {
            lws = 0;
        } else {
            lws = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs);
        }
    }

    // Resolve the t2 ref (applies index*stride) -> bgm.
    int bgm;
    {
        int base;
        uint32_t packed = *bgmRef;
        uint32_t o = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        if (o == 0) {
            base = 0;
        } else {
            base = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(bgmRef) - o);
        }
        if (base == 0 || base == static_cast<int>(DldSysUndefSymbol)) {
            bgm = 0;
        } else {
            bgm =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs) +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))
                            ->type->recordSize);
        }
    }

    // t2 (the condition list) is t3 again: 0x40218390 daddu t2,s3,zero.
    int durationBits = 0;
    std::memcpy(&durationBits, &duration, sizeof durationBits);
    createScrEventDemoManager(durationBits, obj, lws, lwsMode, bgm, static_cast<int>(flagId),
                              static_cast<int64_t>(static_cast<int>(activeFlagId)), static_cast<int>(condRef),
                              static_cast<int>(clsFlagId), spawnChild, static_cast<int>(gateFlags));
}

}  // namespace gamecore
