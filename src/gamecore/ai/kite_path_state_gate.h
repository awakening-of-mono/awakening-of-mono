#pragma once
#include "entity_judge_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "small_manager_work_struct.h"

namespace gamecore {

// Exact port of deleteCharacterPathWork (PREVIEW GAMECORE 0x40188D20)
// Name invented: not in the binary
// UPGRADED: mods -- deleteCharacterPathWork is hookable
//   Deletes the user path work attached to the current character AI work.
// a0 is the deleted script object, forwarded untouched into the 0x40188D28 jal.
inline void deleteCharacterPathWork(void* scriptObj) {
    AOM_MOD_HOOK(deleteCharacterPathWork, scriptObj);
    std::uintptr_t ai_work = reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(scriptObj));
    deleteUserPathWork(static_cast<int>(ai_work + 0x10));
}

// Exact port of canProceedState (RETAIL GAMECORE 0x4019A730)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018C8F8 -- container tail offsets; kite path points in the 0x5A0 bat layout
// UPGRADED: mods -- canProceedState is hookable
inline bool canProceedState(std::uintptr_t batAddr) {
    AOM_MOD_HOOK(canProceedState, batAddr);
    ::gamecore::BatWork* const bat = reinterpret_cast<::gamecore::BatWork*>(batAddr);
    bool result;

    if (bat->isLeader == 0) {
        result = false;
        if ((bat->leaderObj != 0) && (static_cast<int32_t>(bat->leaderWork.addr) != 0) &&
            (bat->prevRequest != ::gamecore::kBatStateLand) && (bat->state != ::gamecore::kBatStateLand)) {
            ::gamecore::BatWork* other =
                ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(static_cast<std::uint32_t>(bat->leaderWork.addr));
            int32_t key = bat->curPathPoint.pointIdx;
            if (other->prevPathPoint.pointIdx == key) {
                result = true;
            } else if (other->curPathPoint.pointIdx == key || other->nextPathPoint.pointIdx == key) {
                result = false;
            } else {
                result = other->pendingNextPathPoint.pointIdx != key;
            }
        }
    } else if (bat->modeDuration <= bat->modeTimer) {
        result = true;
        std::uintptr_t last_obj = 0;
        for (std::uintptr_t node = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
             node != 0; node = ::kernel::isysGroupForNext(node)) {
            // Host isysGroupForFirst returns objDataPtr directly (PS2's lw at offset 0 is already applied)
            last_obj = node;
            // ::manager::GetScriptCharacterClass returns uint8_t*, not an integer.
            ::manager::ScriptCharacterClass* work =
                ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(last_obj)));
            const std::uint32_t status_addr = work->aiWork.addr;
            ::gamecore::BatWork* const status_addrObj = ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(status_addr);
            ::gamecore::BatWork* status = status_addrObj;
            if ((status_addr != 0) && (status->animal.type == ::gamecore::kAnimalBat) &&
                (status->animal.group08 == bat->animal.group08) && (status->animal.group08 != -1) &&
                (bat->nextPathPoint.pointIdx != status->curPathPoint.pointIdx) &&
                (bat->pendingNextPathPoint.pointIdx != status->curPathPoint.pointIdx)) {
                if (bat->mode != status->mode) {
                    result = false;
                }
                if (bat->curPathPoint.pointIdx != status->curPathPoint.pointIdx) {
                    result = false;
                }
            }
        }
        if (last_obj != 0) {
            ::kernel::isysGroupForExit(last_obj);
        }
    } else {
        result = false;
    }

    return result;
}

extern "C" inline int AI_CheckDamage_Bow(int unread, void* obj);  // ai/ai_util/damage_checks.h
inline int32_t AI_CheckDamage_Sword(void* obj);                   // ai/ai_util/damage_checks.h
}  // namespace gamecore
inline int32_t AI_CheckDamage_SoundBow(uintptr_t unused, uintptr_t target);  // ai/small_manager_update.h, global scope
namespace gamecore {

// Exact port of mapActionToStateField (RETAIL GAMECORE 0x4019AFC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018D080 -- secondary state 5 no longer accepted; damage checks force state 5
// UPGRADED: mods -- mapActionToStateField is hookable
inline void mapActionToStateField(std::uintptr_t batAddr) {
    AOM_MOD_HOOK(mapActionToStateField, batAddr);
    ::gamecore::BatWork* const bat = reinterpret_cast<::gamecore::BatWork*>(batAddr);
    const std::int32_t self = ::kernel::isysGetThisSubThread();

    int32_t state = bat->prevRequest;
    bat->stateChanged = 0;

    if (state == ::gamecore::kBatStateDrop) {
        if (bat->controlMode == kBatCtrlFly) {
            bat->stateChanged = 1;
            bat->state = ::gamecore::kBatStateDrop;
        }
    } else if (state < ::gamecore::kBatStateTurnUp) {
        if ((state == ::gamecore::kBatStateRest) && (bat->controlMode == kBatCtrlDefault)) {
            bat->stateChanged = 1;
            bat->state = ::gamecore::kBatStateRest;
        }
    } else {
        int32_t command = 0;
        if ((state == ::gamecore::kBatStateTurnUp) || (state == ::gamecore::kBatStateFly)) {
            command = bat->controlMode;
        } else {
            command = -1;
        }

        if (command == kBatCtrlFly) {
            bat->state = state;
            bat->stateChanged = 1;
        }
    }

    int32_t secondary = bat->request;
    if (secondary == ::gamecore::kBatStateLand || secondary == ::gamecore::kBatStateDead) {
        bat->state = secondary;
        bat->stateChanged = 1;
    }

    if (bat->state >= ::gamecore::kBatStateDamage)
        return;
    void* const selfp = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self));
    const std::uintptr_t selfw = static_cast<std::uint32_t>(self);
    if (AI_CheckDamage_Bow(0, selfp) != 0 || AI_CheckDamage_Sword(selfp) != 0 ||
        ::AI_CheckDamage_SoundBow(0, selfw) != 0 || (bat->checkImpact != 0 && AI_CheckDamage_Impact(0, selfp) != 0)) {
        bat->stateChanged = 1;
        bat->state = ::gamecore::kBatStateDamage;
    }
}

// Exact port of initKiteAnimalLayout (RETAIL GAMECORE 0x4019D1D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018F0C8 -- small animal type entries, stage-object node offsets, bat path work layout at +0x380
// UPGRADED: mods -- initKiteAnimalLayout is hookable
inline void initKiteAnimalLayout(std::uintptr_t batAddr) {
    AOM_MOD_HOOK(initKiteAnimalLayout, batAddr);
    ::gamecore::BatWork* const bat = reinterpret_cast<::gamecore::BatWork*>(batAddr);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(getSObjNode(static_cast<std::int32_t>(current)));
    if (setup != 0) {
        const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                            ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                            ->dataAdrs;
        if (tableBase != 0) {
            int32_t index = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.animalType;
            std::uintptr_t record = static_cast<std::uintptr_t>(tableBase) + static_cast<std::uintptr_t>(index * 0x34);
            bat->checkImpact = reinterpret_cast<::gamecore::SmallAnimalType*>(record)->impactDamageOn;
        }

        ::gamecore::BatEditWorkInitData* data = bat->editWorkInitData.get();
        Kite_SetAnimalLayout(reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.radius,
                             reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.halfHeight,
                             data->groupArea, reinterpret_cast<float*>(&bat->kitePathWork.layout),
                             reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->point20.pos);
        bat->animal.group08 = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->pointIndex;
        bat->animal.group04 = reinterpret_cast<::gamecore::SmallManagerNode*>(setup)->area;
        return;
    }

    ::manager::LayoutClass* current_work =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
    ::gamecore::BatEditWorkInitData* data = bat->editWorkInitData.get();
    Kite_SetAnimalLayout(10.0f, 3.0f, data->groupArea, reinterpret_cast<float*>(&bat->kitePathWork.layout),
                         reinterpret_cast<const float*>(static_cast<std::uintptr_t>(current_work->posPtr.addr)));
    bat->animal.group08 = 0;
    bat->animal.group04 = -1;
}

// Exact port of Kite_RefreshPathWork (RETAIL GAMECORE 0x4019D6A0)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_RefreshPathWork is hookable
inline void Kite_RefreshPathWork(std::uintptr_t workRaw) {
    AOM_MOD_HOOK(Kite_RefreshPathWork, workRaw);
    ::gamecore::KiteWork* const work = reinterpret_cast<::gamecore::KiteWork*>(workRaw);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));
    SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(self)), 0.0f);
    Kite_ResetEventFrameCheck(&work->eventCheck);
    work->groundYValid = 0;

    const auto pathPointsFollow = [&]() {
        const std::int32_t mode = work->mode;
        if (mode == ::gamecore::kKiteModeSelectNext || mode == ::gamecore::kKiteModeSway ||
            mode == ::gamecore::kKiteModeParentedGround || mode == ::gamecore::kKiteModeParentedSurf)
            return true;
        return Kite_CmpPathPoint(reinterpret_cast<const int32_t*>(&work->curPathPoint),
                                 reinterpret_cast<const int32_t*>(&work->pendingPathPoint)) != 0;
    };

    bool useLeader = false;
    if (work->moveRequest != kKiteMoveDeath && work->mode != ::gamecore::kKiteModeTurn) {
        if (work->flockState == kKiteFlockOnPlayer)
            useLeader = true;
        else if (work->isLeader != 0 && work->surprised != 0)
            useLeader = pathPointsFollow();
    }
    const std::uint32_t path = static_cast<std::uint32_t>(static_cast<std::int32_t>(work->userPathWork.addr));
    if (useLeader) {
        AI_UpdateLeaderPathWork(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(path)),
                                reinterpret_cast<std::uint8_t*>(&work->kitePathWork));
    } else if (path != 0) {
        setDataHeaderFromAreaIdx(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(path)));
    }

    bool useChild = false;
    if (work->moveRequest != kKiteMoveDeath && work->isLeader == 0 && work->flockState != kKiteFlockOnPlayer &&
        work->surprised != 0)
        useChild = pathPointsFollow();
    if (useChild)
        AI_UpdateChildPathWork(reinterpret_cast<std::uint8_t*>(&work->kitePathWork));

    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(self)));
    float* const pos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(layout->posPtr.addr));
    const vu0::vec4f p = vu0::load(pos);
    vu0::store(pos, vu0::vmove_xyz(p, vu0::vsub(p, vu0::load(work->swayOffset))));
}

// Exact port of checkStateFieldConditions (RETAIL GAMECORE 0x4019DCB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018FA78 -- one argument; state 8 and state 6 arms; kite work layout
// UPGRADED: mods -- checkStateFieldConditions is hookable
inline int32_t checkStateFieldConditions(::gamecore::KiteWork* w) {
    AOM_MOD_HOOK(checkStateFieldConditions, w);
    auto initFloor = [w]() { return w->editWorkInitData->flyHeightRange; };
    const int32_t state = w->animal.type;

    if (state == ::gamecore::kAnimalKiteSpecial) {
        if (static_cast<uint32_t>(w->mode - ::gamecore::kKiteModeParentedGround) < 2u)
            return 0;
        return initFloor() < w->goalAIParam.dY ? 1 : 0;
    }
    if (state == ::gamecore::kAnimalKiteAdvertise)
        return initFloor() < w->goalLineAIParam.dY * w->goalSlopeCos ? 1 : 0;

    if (w->hasPathPoint == 0)
        return initFloor() < w->goalAIParam.dY ? 1 : 0;

    if (w->goalLineAIParam.dY < initFloor())
        return 0;
    if (w->curPointAIParam.dY < 0.0f)
        return 0;
    const float dist = w->curPointAIParam.dist;
    if (dist < 15.0f)
        return 0;
    if (w->modeTimer < 3.0f)
        return 0;
    if (w->facingDot < 0.5f)
        return 0;
    if (w->velocity[2] < 5.0f)
        return 0;
    if (!(dist < 50.0f))
        return 1;

    const vu0::vec4f d = vu0::vsub(vu0::load(w->goalNextPos), vu0::load(w->goalPos));
    const float len = vu0::vsqrt(vu0::dot3(d, d));
    return 0.5f < ::vu0::ps2_div(w->goalNextPos[1] - w->goalPos[1], len) ? 0 : 1;
}

// Exact port of checkLinkRecordMotionKind (RETAIL GAMECORE 0x4019AC78)
// Name invented: not in the binary
// UPGRADED: mods -- checkLinkRecordMotionKind is hookable
inline std::int32_t checkLinkRecordMotionKind() {
    AOM_MOD_HOOK(checkLinkRecordMotionKind);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::uintptr_t state = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))));
    const std::uintptr_t link = reinterpret_cast<::manager::ScriptClassHeader*>(state)->scriptDataRef;
    uint32_t word = *reinterpret_cast<uint32_t*>(link);
    uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = back != 0 ? *reinterpret_cast<uint32_t*>(link - back) : 0;

    std::uintptr_t child = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol))
        child = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
    if (child == 0)
        return 0;

    word = *reinterpret_cast<uint32_t*>(child);
    back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = back != 0 ? *reinterpret_cast<uint32_t*>(child - back) : 0;
    std::uintptr_t record = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol)) {
        const uint32_t stride = reinterpret_cast<::kernel::SheetHeader*>(container)->type->recordSize;
        record = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs +
                 ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }
    if (record == 0)
        return 0;

    word = *reinterpret_cast<uint32_t*>(record);
    back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = back != 0 ? *reinterpret_cast<uint32_t*>(record - back) : 0;
    uint32_t kind = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol)) {
        const uint32_t stride = reinterpret_cast<::kernel::SheetHeader*>(container)->type->recordSize;
        kind = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs +
               ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }
    return kind == static_cast<uint32_t>(AI_GetCurMotionKind(self)) ? 1 : 0;
}

// Exact port of checkNestedLinkRecordMatch (RETAIL GAMECORE 0x4019DE48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018FBC0 -- compares against AI_GetCurMotionKind, not character class +0x1C0
// UPGRADED: mods -- checkNestedLinkRecordMatch is hookable
inline bool checkNestedLinkRecordMatch() {
    AOM_MOD_HOOK(checkNestedLinkRecordMatch);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    std::uintptr_t state = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));
    std::uintptr_t link = reinterpret_cast<::manager::ScriptClassHeader*>(state)->scriptDataRef;
    uint32_t word = *reinterpret_cast<uint32_t*>(link);
    uint32_t back_offset = word & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_offset != 0) {
        container = *reinterpret_cast<uint32_t*>(link - back_offset);
    }

    std::uintptr_t child = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol)) {
        child = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
    }
    if (child == 0) {
        return false;
    }

    word = *reinterpret_cast<uint32_t*>(child);
    back_offset = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_offset != 0) {
        container = *reinterpret_cast<uint32_t*>(child - back_offset);
    }

    std::uintptr_t record = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol)) {
        std::uintptr_t stride_source = reinterpret_cast<::kernel::SheetHeader*>(container)->type.addr;
        std::uintptr_t record_base = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
        uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        uint32_t stride = reinterpret_cast<::kernel::SheetType*>(stride_source)->recordSize;
        record = record_base + static_cast<std::uintptr_t>(index * stride);
    }
    if (record == 0) {
        return false;
    }

    std::uintptr_t second_link = record + 4;
    word = *reinterpret_cast<uint32_t*>(second_link);
    back_offset = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_offset != 0) {
        container = *reinterpret_cast<uint32_t*>(second_link - back_offset);
    }

    std::uintptr_t resolved = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(DldSysUndefSymbol)) {
        std::uintptr_t stride_source = reinterpret_cast<::kernel::SheetHeader*>(container)->type.addr;
        std::uintptr_t record_base = reinterpret_cast<::kernel::SheetHeader*>(container)->dataAdrs;
        uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        uint32_t stride = reinterpret_cast<::kernel::SheetType*>(stride_source)->recordSize;
        resolved = record_base + static_cast<std::uintptr_t>(index * stride);
    }

    return static_cast<uint32_t>(resolved) ==
           static_cast<uint32_t>(AI_GetCurMotionKind(static_cast<std::int32_t>(current)));
}
}  // namespace gamecore
