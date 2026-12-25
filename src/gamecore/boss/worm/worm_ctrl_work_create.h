#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../ios/isys_accessors.h"
#include "worm_move_data_struct.h"
#include "../../motion/reset_base_move_fields.h"
#include "worm_base_move_tuning.h"
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Exact port of createWormCtrlWork (RETAIL GAMECORE 0x402107D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F1118 -- character class and worm ctrl work offsets; retail def record and stores
// UPGRADED: mods -- createWormCtrlWork is hookable
inline void createWormCtrlWork(void* charaObj, uint8_t* wormWorkBytes, uint32_t* defRef, uint8_t* pathWorkBytes) {
    AOM_MOD_HOOK(createWormCtrlWork, charaObj, wormWorkBytes, defRef, pathWorkBytes);
    // 401f1140..1180: the def ref's container +0x10 (no index term, no null test after).
    uint32_t initData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(defRef));  // 401f1140
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            initData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const ::gamecore::WormMoveData* const moveData = ::kernel::ps2mem::ps2ptr<::gamecore::WormMoveData>(initData);
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(wormWorkBytes);

    ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj))->hSlideMode = 2;
    ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj))->keepPrevPosOnSlide = 1;

    // 0x40490FDA, one ULP below pi.
    setAttainRadPathWork(0x40490fdau, static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)));

    workObj->maxAttainSpeed = moveData->maxAttainSpeed;
    workObj->acceleParam5C = moveData->accel1;
    workObj->acceleParam60 = moveData->accel2;
    workObj->decelAccel = moveData->decelAccel;
    workObj->decelInterp = moveData->decelInterp;

    // Resolve and set stop control mode from index 0
    uint32_t ref00 = 0;
    {
        const uint32_t ref = initData;  // 401f11d8
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref00 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int stopMotion = static_cast<int>(ref00);
    _setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(wormWorkBytes), stopMotion);

    workObj->rotParam6C = 0.0f;
    workObj->rotParam70 = 0x1.921fb4p+0f;  // pi/2
    workObj->pathReachRadius = moveData->pathReachRadius;
    workObj->type = ::gamecore::kWormTypeDefault;
    workObj->rotColCheckWidth = moveData->rotColCheckWidth;
    workObj->colOffsetJudgeFunc = 0u;

    // Motion references at def indices 8 and 9.
    uint32_t ref09 = 0;
    {
        const uint32_t ref = initData + offsetof(::gamecore::WormMoveData, groundCheckMode0Ref);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref09 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    workObj->groundCheckMode0 = ref09;
    uint32_t ref0A = 0;
    {
        const uint32_t ref = initData + offsetof(::gamecore::WormMoveData, groundCheckMode1Ref);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0A = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    workObj->groundCheckMode1 = ref0A;

    workObj->attackParam = 0.0f;
    workObj->onFlatGround = 0;
    workObj->burying = 0;
    if (workObj->offsetMode != ::gamecore::kWormOffsetHeightLock) {
        const ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(charaObj))));
        const uint32_t pos = layoutClass->posPtr.addr;
        workObj->offsetBaseY = *::kernel::ps2mem::ps2ptr<float>(pos + 4u);
    }
    workObj->offsetHeightLock = 0;
    workObj->offsetMode = ::gamecore::kWormOffsetNone;
    workObj->offsetParamC0 = 0.0f;
    workObj->offsetParamC4 = 0.0f;

    ::init_base_move_tuning(reinterpret_cast<std::uintptr_t>(charaObj), wormWorkBytes);
}

}  // namespace gamecore
