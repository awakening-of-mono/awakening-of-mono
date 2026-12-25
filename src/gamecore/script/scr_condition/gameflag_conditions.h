#pragma once
#include "../../stage/stage_layout_struct.h"
#include "scr_condition_decls.h"
#include <cstdint>
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

inline std::int32_t _gameFlagChk(uint32_t flag);
// Exact port of SCRConditionGameFlagCheck (RETAIL GAMECORE 0x4021FA90)
// UPGRADED: mods -- SCRConditionGameFlagCheck is hookable
inline uint32_t SCRConditionGameFlagCheck(uint64_t scriptObj, int32_t flagId) {
    AOM_MOD_HOOK(SCRConditionGameFlagCheck, scriptObj, flagId);
    return static_cast<uint32_t>(_gameFlagChk(flagId));
}

// Exact port of SCRConditionGameFlagCheckByGameObj (PREVIEW GAMECORE 0x401FD400):
// UPGRADED: mods -- SCRConditionGameFlagCheckByGameObj is hookable
inline uint64_t SCRConditionGameFlagCheckByGameObj(uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRConditionGameFlagCheckByGameObj, gameObjRef);
    int objSheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {
        objSheet = 0;
    } else {
        objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                           (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    if (objSheet == 0) {
        gameObj = 0;
    } else if (static_cast<uint32_t>(objSheet) == DldSysUndefSymbol) {
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(objSheet))->dataAdrs);
    }

    if (gameObj != 0 &&
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) !=
            0) {
        uint32_t* statRef = reinterpret_cast<uint32_t*>(gameObj + offsetof(::gamecore::GameObject, gobjStatRef));
        uint32_t relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int statSheet;

        if (relOffset == 0) {
            statSheet = 0;
        } else {
            statSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(statRef) - relOffset);
        }

        int statRecord;
        if (statSheet == 0 || static_cast<uint32_t>(statSheet) == DldSysUndefSymbol) {
            statRecord = 0;
        } else {
            int base = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheet))->dataAdrs);
            int stride =
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheet))
                                     ->type->recordSize);
            int index = (*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            statRecord = base + index * stride;
        }

        if (statRecord != 0) {
            relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
            int statSheetNow;
            if (relOffset == 0) {
                statSheetNow = 0;
            } else {
                statSheetNow = *reinterpret_cast<int*>(reinterpret_cast<char*>(statRef) - relOffset);
            }

            int statRecordNow;
            if (statSheetNow == 0 || static_cast<uint32_t>(statSheetNow) == DldSysUndefSymbol) {
                statRecordNow = 0;
            } else {
                int base = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheetNow))
                        ->dataAdrs);
                int stride = static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheetNow))
                        ->type->recordSize);
                int index = (*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                statRecordNow = base + index * stride;
            }

            return gStatGobjDispGflagChk(statRecordNow);
        }
    }
    return 0;
}
}  // namespace gamecore
