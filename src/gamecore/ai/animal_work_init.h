#pragma once
#include "animal_ai_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "small_manager_work_struct.h"
#include "gex_data_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"

// Exact port of initWorkFromSetupContainer (RETAIL GAMECORE 0x401B0AC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019F088 -- the work cells move +0x10 / +0x14 and the record pointer is kept at +0x20C
// UPGRADED: mods -- initWorkFromSetupContainer is hookable
//   Reads the current script object's linked setup container, stores default
//   scale/height fields in work, and when a valid indexed setup record exists,
//   copies its scale and applies its +0xc float through AI_SetSurprisedArea.
inline void initWorkFromSetupContainer(std::uintptr_t gexWorkAddr) {
    AOM_MOD_HOOK(initWorkFromSetupContainer, gexWorkAddr);
    ::gamecore::GexWork* work = reinterpret_cast<::gamecore::GexWork*>(gexWorkAddr);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* obj_work =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
    std::uintptr_t obj_state = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    std::uintptr_t link = reinterpret_cast<::manager::ScriptClassHeader*>(obj_state)->scriptDataRef;
    std::uint32_t link_word = *reinterpret_cast<std::uint32_t*>(link);
    std::uint32_t back_ofs = link_word & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(link - back_ofs);
    }

    std::uintptr_t child = 0;
    if (container != 0) {
        if (container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
            child = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
        }
    }

    std::uintptr_t data = obj_work->classDef;
    reinterpret_cast<std::uint32_t&>(work->rootScaleRatio) = 0x3f800000;
    reinterpret_cast<std::uint32_t&>(work->stateTimeRate) =
        reinterpret_cast<const std::uint32_t&>(reinterpret_cast<::manager::CharacterClassDef*>(data)->speedRate);

    if (child == 0) {
        return;
    }

    std::uint32_t child_word = *reinterpret_cast<std::uint32_t*>(child);
    back_ofs = child_word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(child - back_ofs);
    }

    std::uintptr_t record = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t stride_source = reinterpret_cast<::kernel::SheetHeader*>(container)->type.addr;
        std::uintptr_t record_base = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
        std::uint32_t index =
            (child_word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride = reinterpret_cast<::kernel::SheetType*>(stride_source)->recordSize;
        record = record_base + static_cast<std::uintptr_t>(index) * stride;
    }

    reinterpret_cast<std::uint32_t&>(work->optimize.distance) = reinterpret_cast<const std::uint32_t&>(
        reinterpret_cast<const ::gamecore::SmallAnimalData*>(child)->optimizeDistance);
    if (record == 0) {
        return;
    }

    work->setupRecord.addr = static_cast<std::uint32_t>(record);
    reinterpret_cast<std::uint32_t&>(work->rootScaleRatio) =
        reinterpret_cast<const std::uint32_t&>(reinterpret_cast<const ::gamecore::GexData*>(record)->rootScaleRatio);
    ::AI_SetSurprisedArea(reinterpret_cast<const ::gamecore::GexData*>(record)->surprisedArea,
                          reinterpret_cast<std::int32_t*>(&work->surpriseArrow));
}

// Forward declaration: initWorkFromSetupContainer defined earlier in this file (0x4019f088)
inline void initWorkFromSetupContainer(std::uintptr_t gexWorkAddr);

// Exact port of initAnimalWorkObject (RETAIL GAMECORE 0x401B1370)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019F908 -- the work layout grows (+0x10 from +0x180) and seeds the player-tracking cells
// UPGRADED: mods -- initAnimalWorkObject is hookable
inline void initAnimalWorkObject(std::uintptr_t workAddr) {
    AOM_MOD_HOOK(initAnimalWorkObject, workAddr);
    std::uintptr_t work = workAddr;
    ::gamecore::GexWork* const workObj = reinterpret_cast<::gamecore::GexWork*>(work);
    auto copyPos = [](float* dst, const uint8_t* lc) {
        std::memcpy(dst,
                    ::kernel::ps2mem::ps2ptr<const std::uint8_t>(
                        reinterpret_cast<const ::manager::LayoutClass*>(lc)->posPtr.addr),
                    16);
    };
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    uint8_t* obj_data = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    ::gamecore::AI_InitAnimalOptimize(reinterpret_cast<std::uintptr_t>(&workObj->optimize));

    workObj->unused_4C = 0;
    workObj->turn = ::gamecore::kGexTurnNone;
    workObj->prevTurn = ::gamecore::kGexTurnNone;
    workObj->prevState = 0;
    workObj->state = ::gamecore::kGexStateIdle;
    reinterpret_cast<std::uint32_t&>(workObj->turnRerollTimer) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->prevPlayerDist) = 0;
    workObj->speedRate = 1.0f;
    reinterpret_cast<std::uint32_t&>(workObj->stateDuration) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->stateTime) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->onAttrGroundTime) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->outOfBoundsTime) = 0;
    workObj->wasInBounds = 1;
    workObj->deathStarted = 0;

    ::AI_InitSurpriseArrow(reinterpret_cast<std::int32_t*>(&workObj->surpriseArrow));

    workObj->impactKills = 1;
    workObj->targetOffsetOn = 0;
    workObj->fallbackTargetOffsetOn = 0;
    // .rodata 0x40232704 holds 0x7F7FFFFF.
    workObj->unused_1DC = animalWorkFltMax();
    static constexpr float kVf0[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // sqc2 vf0
    std::memcpy(workObj->targetOffset, kVf0, 16);
    std::memcpy(workObj->fallbackTargetOffset, kVf0, 16);
    copyPos(workObj->lastClearPos, obj_data);

    uint8_t* const player = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(workObj->playerObj))));
    workObj->motionSpeedRatio = 1.0f;
    copyPos(workObj->playerPrevPos, player);
    reinterpret_cast<std::uint32_t&>(workObj->playerSpeed) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->playerAccel) = 0;
    reinterpret_cast<std::uint32_t&>(workObj->turnInput) = 0;
    workObj->unused_208 = 0;
    workObj->setupRecord.addr = 0;

    ::AI_InitGexCommonWork(&workObj->gexCommon.tailCut);
    ::AI_SetAnimalWorkParam(work, reinterpret_cast<std::uintptr_t>(&workObj->gexCommon));
    initWorkFromSetupContainer(work);

    current = ::kernel::isysGetThisSubThread();
    std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(getSObjNode(static_cast<std::int32_t>(current)));
    if (setup != 0) {
        const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                            ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                            ->dataAdrs;
        if (tableBase != 0) {
            std::int16_t index = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.animalType;
            std::uintptr_t record = static_cast<std::uintptr_t>(tableBase) + static_cast<std::uintptr_t>(index) * 0x34;
            workObj->impactKills = reinterpret_cast<::gamecore::SmallAnimalType*>(record)->impactDamageOn;
        }

        reinterpret_cast<std::uint32_t&>(workObj->layout.halfHeight) = reinterpret_cast<std::uint32_t&>(
            reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.halfHeight);
        reinterpret_cast<std::uint32_t&>(workObj->layout.radius) =
            reinterpret_cast<std::uint32_t&>(reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.radius);
        std::memcpy(workObj->layout.pos, reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.pos, 16);
        workObj->animal.group08 = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->pointIndex;
        workObj->animal.group04 = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->area;
        return;
    }

    reinterpret_cast<std::uint32_t&>(workObj->layout.halfHeight) = 0x42c80000;  // 100.0f
    reinterpret_cast<std::uint32_t&>(workObj->layout.radius) = 0x41700000;      // 15.0f
    obj_data = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));
    copyPos(workObj->layout.pos, obj_data);
}
