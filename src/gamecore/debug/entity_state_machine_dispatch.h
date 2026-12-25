#pragma once
#include <cstring>
#include "entity_state_machine_dispatch_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../ai/gex_data_struct.h"

namespace gamecore {
inline int32_t AI_CheckDamage_Sword(void* obj);     // ai/ai_util/damage_checks.h
inline int32_t AI_CheckDamage_Reaction(void* obj);  // ai/ai_util/damage_checks.h
inline int32_t AI_GetCurMotionKind(int32_t objHandle);
inline int32_t AI_GetCurControlMode(int32_t objHandle);
inline int32_t AI_CheckHorseParent(int32_t objHandle);                        // horse/horse_parent_checks.h
inline void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeStructPtr);  // script/scr_get.h
extern int32_t DldSysUndefSymbol;
}  // namespace gamecore
namespace manager {
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);  // collision/get_collision_db_plane.h
}  // namespace manager
inline int32_t AI_CheckDamage_SoundBow(uintptr_t unused, uintptr_t target);  // ai/small_manager_update.h

// Exact port of isMotionKindOutsideSetupList (RETAIL GAMECORE 0x401AC9F8), unnamed FUN_401ac9f8
// Name invented: not in the binary
// 1 unless the target's current motion kind is one of the records linked from setup +0x18.
inline bool isMotionKindOutsideSetupList(::gamecore::GexWork* work) {
    const uintptr_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    const uintptr_t head = work->setupRecord.addr + offsetof(::gamecore::GexData, motionListRef);
    uint32_t w = *reinterpret_cast<uint32_t*>(head);
    uintptr_t cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                         ? *reinterpret_cast<uint32_t*>(head - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                         : 0;
    uintptr_t list = 0;
    if (cont != 0 && cont != undef) {
        list = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
    }
    const uintptr_t kind = static_cast<uint32_t>(::gamecore::AI_GetCurMotionKind(work->playerObj));
    int32_t count = 0;
    if (list != 0) {  // 401aca80
        const uintptr_t head2 = work->setupRecord.addr + offsetof(::gamecore::GexData, motionListRef);
        w = *reinterpret_cast<uint32_t*>(head2);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(head2 - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        count = (cont != 0 && cont != undef)
                    ? static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(cont)->count)
                    : 0;
    }
    for (int32_t i = 0; i < count; ++i) {
        const uintptr_t p = list + 4u * static_cast<uint32_t>(i);
        w = *reinterpret_cast<uint32_t*>(p);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(p - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        uintptr_t item = 0;
        if (cont != 0 && cont != undef) {
            item = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
                   ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
        }
        if (kind == static_cast<uint32_t>(item)) {
            return false;
        }
    }
    return true;
}

// Exact port of isControlModeOutsideSetupList (RETAIL GAMECORE 0x401ACB80), unnamed FUN_401acb80
// Name invented: not in the binary
// 1 unless the target's current control mode is one of the records linked from setup +0x1C.
inline bool isControlModeOutsideSetupList(::gamecore::GexWork* work) {
    const uintptr_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    const uintptr_t head = work->setupRecord.addr + offsetof(::gamecore::GexData, ctrlModeListRef);
    uint32_t w = *reinterpret_cast<uint32_t*>(head);
    uintptr_t cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                         ? *reinterpret_cast<uint32_t*>(head - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                         : 0;
    uintptr_t list = 0;
    if (cont != 0 && cont != undef) {
        list = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
    }
    const uintptr_t mode = static_cast<uint32_t>(::gamecore::AI_GetCurControlMode(work->playerObj));
    int32_t count = 0;
    if (mode != 0) {  // 401acc08: the mode, not the list as in 0x401AC9F8
        const uintptr_t head2 = work->setupRecord.addr + offsetof(::gamecore::GexData, ctrlModeListRef);
        w = *reinterpret_cast<uint32_t*>(head2);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(head2 - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        count = (cont != 0 && cont != undef)
                    ? static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(cont)->count)
                    : 0;
    }
    for (int32_t i = 0; i < count; ++i) {
        const uintptr_t p = list + 4u * static_cast<uint32_t>(i);
        w = *reinterpret_cast<uint32_t*>(p);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(p - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        uintptr_t item = 0;
        if (cont != 0 && cont != undef) {
            item = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
                   ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
        }
        if (mode == static_cast<uint32_t>(item)) {
            return false;
        }
    }
    return true;
}

// Exact port of isNearSetupNode (RETAIL GAMECORE 0x401ACD08), unnamed FUN_401acd08
// Name invented: not in the binary
// 1 when this object is inside the radius of any {node, radius} pair linked from setup +0x20.
inline bool isNearSetupNode(::gamecore::GexWork* work) {
    namespace pm = ::kernel::ps2mem;
    const uintptr_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    const int32_t self = ::kernel::isysGetThisSubThread();
    const uintptr_t head = work->setupRecord.addr + offsetof(::gamecore::GexData, boneListRef);
    uint32_t w = *reinterpret_cast<uint32_t*>(head);
    uintptr_t cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                         ? *reinterpret_cast<uint32_t*>(head - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                         : 0;
    uintptr_t entry = 0;
    if (cont != 0 && cont != undef) {
        entry = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
                ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
    }
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    int32_t count = 0;
    if (entry != 0) {
        const uintptr_t head2 = work->setupRecord.addr + offsetof(::gamecore::GexData, boneListRef);
        w = *reinterpret_cast<uint32_t*>(head2);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(head2 - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        count = (cont != 0 && cont != undef)
                    ? static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(cont)->count)
                    : 0;
    }
    static thread_local const uintptr_t s_pos = pm::createPartition(0x10, 0x10);
    float* const pos = reinterpret_cast<float*>(s_pos);
    for (int32_t i = 0; i < count; ++i, entry += 8) {
        const float radius = reinterpret_cast<const ::gamecore::AnimalBoneList*>(entry)->radius;
        w = *reinterpret_cast<uint32_t*>(entry);
        cont = (w & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *reinterpret_cast<uint32_t*>(entry - (w & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0;
        uintptr_t node = 0;
        if (cont != 0 && cont != undef) {
            node = reinterpret_cast<const ::kernel::SheetHeader*>(cont)->dataAdrs +
                   ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                       reinterpret_cast<const ::kernel::SheetHeader*>(cont)->type->recordSize;
        }
        ::gamecore::SCRGetCharNodePos(pos, static_cast<uint32_t>(work->playerObj), reinterpret_cast<void*>(node));
        const float* const me = pm::ps2ptr<float>(lc->posPtr.addr);
        const float dx = ::vu0::ps2_fsub(pos[0], me[0]);
        const float dy = ::vu0::ps2_fsub(pos[1], me[1]);
        const float dz = ::vu0::ps2_fsub(pos[2], me[2]);
        const float d2 =
            ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(dx, dx), ::vu0::ps2_fmul(dy, dy)), ::vu0::ps2_fmul(dz, dz));
        if (d2 < ::vu0::ps2_fmul(radius, radius)) {
            return true;
        }
    }
    return false;
}

// Exact port of checkEntityEngageRange (RETAIL GAMECORE 0x401ACF00), unnamed FUN_401acf00
// Name invented: not in the binary
inline bool checkEntityEngageRange(::gamecore::GexWork* work) {
    if (20.0f < work->playerAIParam.dist) {
        return false;
    }
    if (work->playerAIParam.dist < 3.0f && isNearSetupNode(work) != 0) {
        return true;
    }
    if (isMotionKindOutsideSetupList(work) == 0) {
        return false;
    }
    if (isControlModeOutsideSetupList(work) == 0) {
        return false;
    }
    if (::gamecore::AI_CheckHorseParent(work->playerObj) != 0) {
        const float d = work->playerAIParam.dist;
        if (d < ::vu0::ps2_fmul(work->playerSpeed, 4.0f)) {
            return true;
        }
        if (d < 3.0f) {
            return true;
        }
        if (!(d < 10.0f)) {
            return false;
        }
        return 5.0f < work->playerAccel;
    }
    const float d = work->playerAIParam.dist;
    if (d < 1.0f) {
        return true;
    }
    if (d < ::vu0::ps2_fadd(work->playerSpeed, work->playerSpeed)) {
        return true;
    }
    if (!(d < 3.0f)) {
        return false;
    }
    return 5.0f < work->playerAccel;
}

// Exact port of entityStateMachineDispatch (RETAIL GAMECORE 0x401AD538)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019C8C8 -- a rewrite: the state block moves +0x10, the
// engage-range gate 0x401ACF00, the sword/reaction/sound-bow damage checks and states 23/24/26/28-30
// UPGRADED: mods -- entityStateMachineDispatch is hookable
inline void entityStateMachineDispatch(void* entity) {
    AOM_MOD_HOOK(entityStateMachineDispatch, entity);
    namespace pm = ::kernel::ps2mem;
    ::gamecore::GexWork* const gex = reinterpret_cast<::gamecore::GexWork*>(entity);
    auto set = [gex](int32_t next) { gex->state = next; };
    auto mode = [] {
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        return cc->controlMode;
    };
    auto cm = [](const char* name) { return ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(name)); };
    auto reFall = [&] {
        const uint32_t m = mode();
        return m == cm("ControlMode_GEX_RE_FALL") || m == cm("ControlMode_GEX_RE_FALL_DEATH") ||
               m == cm("ControlMode_GEX_RE_CUT_TAIL") || m == cm("ControlMode_GEX_RE_FALL_CUT_TAIL");
    };
    auto inBounds = [&]() {
        return gex->aiParamB0.distXZ < gex->layout.radius && gex->aiParamB0.dY < gex->layout.halfHeight &&
               -gex->layout.halfHeight < gex->aiParamB0.dY;
    };
    auto sideFlag = [&]() {
        return (gex->targetOffsetOn != 0 && gex->targetOffset[2] < 0.0f) ||
               (gex->fallbackTargetOffsetOn != 0 && gex->fallbackTargetOffset[2] < 0.0f);
    };
    auto surfaceFlag = [&]() {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        if (lc->hasGeometryPointer == 0)
            return false;
        const uint32_t attr = static_cast<uint32_t>(
            ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(&lc->geometryPointer)));
        const uint64_t bits = *pm::ps2ptr<uint64_t>(attr);
        return (bits & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcAnimalNotEnter;
    };
    auto timer = [&]() { return gex->stateDuration < gex->stateTime; };
    // 401adb78..401adc18 and 401ae068..401ae108: 1 = far enough to give up
    auto farFlag = [&]() {
        const float half = ::vu0::ps2_fmul(gex->layout.radius, 0.5f);
        const float lim = (6.0f < half) ? 6.0f : half;
        if (gex->stateTime < gex->stateDuration)
            return false;
        if (::gamecore::AI_CheckHorseParent(gex->playerObj) != 0 && 3.0f < gex->playerSpeed)
            return !(gex->playerAIParam.dist < ::vu0::ps2_fmul(gex->playerSpeed, 3.0f));
        return !(gex->playerAIParam.dist < lim);
    };
    auto engage = [gex]() { return checkEntityEngageRange(gex) != 0; };

    if (gex->deathStarted == 0) {
        const int32_t self = ::kernel::isysGetThisSubThread();
        const uint32_t m = mode();
        bool dead = m == cm("ControlMode_GEX_DEATH") || m == cm("ControlMode_GEX_RE_FALL_DEATH") ||
                    m == cm("ControlMode_GEX_DEATH_RE") || m == cm("ControlMode_SMALL_KAME_DEATH");
        void* const selfObj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(self)));
        if (!dead && gex->impactKills != 0)
            dead = ::gamecore::AI_CheckDamage_Impact(0, selfObj) != 0;
        if (!dead && gex->animal.type == ::gamecore::kAnimalLizard)
            dead = ::gamecore::AI_CheckDamage_Sword(selfObj) != 0;
        if (dead) {
            set(::gamecore::kGexStateDeath);
            return;
        }
    }

    int32_t state = gex->prevState;
    if (state < ::gamecore::kGexStateDeath) {
        static thread_local const std::uintptr_t s_sp = pm::createPartition(0x40, 0x10);
        if (gex->gexCommon.tailShot == 1) {  // 401ad620: on a slope steeper than 45 degrees, 24
            ::manager::LayoutClass* const lcObj =
                ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
            uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
            float* const plane = reinterpret_cast<float*>(s_sp);
            std::memset(plane, 0, 16);
            plane[1] = 1.0f;
            if (lcObj->hasGeometryPointer != 0)
                std::memcpy(plane, ::manager::GetCollisionDBPlane(lc + 0xC0), 16);
            set(plane[1] <= ::vu0::detail_vu0::bitsToFloat(0x3F3504F1u) ? ::gamecore::kGexStateTailShotSlope
                                                                        : ::gamecore::kGexStateTailShot);
            return;
        }
        if (state != ::gamecore::kGexStateTailShot && state != ::gamecore::kGexStateTailShotSlope) {
            const int32_t self = ::kernel::isysGetThisSubThread();
            ::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            int32_t hit = 0;
            if (gex->impactKills == 0)
                hit = ::gamecore::AI_CheckDamage_Impact(0, ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(self)));
            if (hit == 0)
                hit = ::gamecore::AI_CheckNearArrow(reinterpret_cast<uint32_t*>(s_sp),
                                                    pm::ps2ptr<uint8_t>(lc->posPtr.addr),
                                                    reinterpret_cast<uint8_t*>(&gex->surpriseArrow.unused_00));
            if (hit != 0) {
                set(::gamecore::kGexStateStartled);
                return;
            }
            state = gex->prevState;
        }
        if (state < ::gamecore::kGexStateDeath) {  // 401ad714
            const int32_t self = ::kernel::isysGetThisSubThread();
            bool shot = false;
            if (gex->animal.type == ::gamecore::kAnimalLizard) {
                void* const selfObj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(self)));
                shot = ::gamecore::AI_CheckDamage_Reaction(selfObj) != 0 ||
                       ::AI_CheckDamage_SoundBow(0, static_cast<uint32_t>(self)) != 0;
            }
            if (shot) {
                if (!reFall()) {
                    set(::gamecore::kGexStateShot);
                    return;
                }
                state = gex->prevState;
            }
        }
    }

    switch (state) {                 // table 0x40232540, index state - 1
    case ::gamecore::kGexStateIdle:  // 0x401AD7E8
        if (gex->stateTime < pm::ps2ptr<float>(gex->editWorkInitData.addr)[1]) {
            if (engage())
                set(inBounds() ? ::gamecore::kGexStateDash : ::gamecore::kGexStateFlee);
            return;
        }
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (sideFlag())
            return set(::gamecore::kGexStateBackAway);
        if (20.0f < gex->onAttrGroundTime)
            return set(::gamecore::kGexStateOnAttrGround);
        if (!inBounds() && 20.0f < gex->outOfBoundsTime)
            return set(::gamecore::kGexStateOutOfBounds);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (engage())
            return set(inBounds() ? ::gamecore::kGexStateDash : ::gamecore::kGexStateFlee);
        if (!inBounds())
            return set(::gamecore::kGexStateReturn);
        if (timer())
            set(::gamecore::kGexStateTurn);
        return;
    case ::gamecore::kGexStateTurn:  // 0x401ADC50
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (sideFlag())
            return set(::gamecore::kGexStateBackAway);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (engage())
            return set(inBounds() ? ::gamecore::kGexStateDash : ::gamecore::kGexStateFlee);
        if (!inBounds())
            return set(gex->wasInBounds == 0 ? ::gamecore::kGexStateFlee : ::gamecore::kGexStateReturn);
        if (timer())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateDash:  // 0x401ADA58
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (sideFlag())
            return set(::gamecore::kGexStateBackAway);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (!inBounds()) {
            if (gex->playerAIParam.dist < 4.0f)
                return set(::gamecore::kGexStateFlee);
            return set(gex->wasInBounds != 0 ? ::gamecore::kGexStateReturn : ::gamecore::kGexStateFlee);
        }
        if (farFlag())
            return set(::gamecore::kGexStateIdle);
        if (!timer())
            return;
        if (!engage())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStatePlayerOn: {  // 0x401AE568
        const int32_t self = ::kernel::isysGetThisSubThread();
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(gex->playerObj)));
        if (gex->stateTime < gex->stateDuration)
            return;
        if (::manager::GetGeometryPointerObject(&lc->geometryPointer) != self)
            set(::gamecore::kGexStateJump);
        return;
    }
    case ::gamecore::kGexStateJump:  // 0x401AE5B8
        if (checkLinkedRecordMismatch() != 0)
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateReturn:  // 0x401ADDC8
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (engage())
            return set(inBounds() ? ::gamecore::kGexStateDash : ::gamecore::kGexStateFlee);
        if (timer())
            set(inBounds() ? ::gamecore::kGexStateReturnTurn : ::gamecore::kGexStateWanderOut);
        return;
    case ::gamecore::kGexStateReturnTurn:  // 0x401ADE98
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (gex->aiParamB0.quat[2] <= 0.0f)
            set(::gamecore::kGexStateTurn);
        return;
    case ::gamecore::kGexStateFlee:  // 0x401ADED0
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (sideFlag())
            return set(::gamecore::kGexStateBackAway);
        if (20.0f < gex->onAttrGroundTime)
            return set(::gamecore::kGexStateOnAttrGround);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (!inBounds() && 20.0f < gex->outOfBoundsTime)
            return set(::gamecore::kGexStateOutOfBounds);
        if (inBounds() && engage())  // 401ae040: inside the bounds the gate is asked twice
            return set(::gamecore::kGexStateDash);
        if (engage())
            return set(::gamecore::kGexStateFlee);
        if (farFlag())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateOnSurface:  // 0x401AE2C0
        if (20.0f < gex->onAttrGroundTime)
            return set(::gamecore::kGexStateOnAttrGround);
        if (surfaceFlag()) {
            if (timer())
                set(::gamecore::kGexStateIdle);
            return;
        }
        set((!inBounds() && 20.0f < gex->outOfBoundsTime) ? ::gamecore::kGexStateOutOfBounds
                                                          : ::gamecore::kGexStateTurn);
        return;
    case ::gamecore::kGexStateOutOfBounds:  // 0x401AE3C0
        if (20.0f < gex->onAttrGroundTime)
            return set(::gamecore::kGexStateOnAttrGround);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (inBounds())
            return set(::gamecore::kGexStateTurn);
        if (engage())
            return set(::gamecore::kGexStateFlee);
        if (timer())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateOnAttrGround:  // 0x401AE4B0
        if (!surfaceFlag())
            return set(::gamecore::kGexStateTurn);
        if (timer())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateWanderOut:  // 0x401AE118
        if (matchLinkedRecord() != 0)
            return set(::gamecore::kGexStatePlayerOn);
        if (sideFlag())
            return set(::gamecore::kGexStateBackAway);
        if (engage())
            return set(::gamecore::kGexStateFlee);
        if (20.0f < gex->onAttrGroundTime)
            return set(::gamecore::kGexStateOnAttrGround);
        if (surfaceFlag())
            return set(::gamecore::kGexStateOnSurface);
        if (inBounds())
            return set(::gamecore::kGexStateIdle);
        if (!inBounds() && 20.0f < gex->outOfBoundsTime)
            return set(::gamecore::kGexStateOutOfBounds);
        if (timer())
            set(::gamecore::kGexStateIdle);
        return;
    case ::gamecore::kGexStateBackAway:  // 0x401AE528
        if (timer())
            set(::gamecore::kGexStateBackStop);
        return;
    case ::gamecore::kGexStateBackStop:  // 0x401AE548
        if (timer())
            set(::gamecore::kGexStateTurn);
        return;
    case ::gamecore::kGexStateTailShot:       // 0x401AE5D0
    case ::gamecore::kGexStateTailShotSlope:  // 0x401AE638
        if (gex->gexCommon.tailDetached == 0)
            return;
        if (!reFall())
            set(::gamecore::kGexStateDash);
        return;
    case ::gamecore::kGexStateStartled:  // 0x401AE6A0
    case ::gamecore::kGexStateShot:      // 0x401AE6A8
        set(::gamecore::kGexStateDash);
        return;
    case ::gamecore::kGexStateDeath:  // 0x401AE6B0
        if (matchDualLinkedRecords() != 0)
            set(::gamecore::kGexStateSink);
        return;
    case ::gamecore::kGexStateSink: {  // 0x401AE6C8
        const int32_t self = ::kernel::isysGetThisSubThread();
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(pm::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        alignas(16) float scale[4];
        ::gamecore::GAMEUTIL_get_object_scale(scale, static_cast<std::uintptr_t>(static_cast<uint32_t>(self)));
        const float drop = -::vu0::ps2_fmul(scale[1], ::vu0::detail_vu0::bitsToFloat(0x3DCCCCCCu));
        const float dy = ::vu0::ps2_fsub(pm::ps2ptr<float>(lc->posPtr.addr)[1], gex->sinkStartY);
        if (dy < drop)
            set(::gamecore::kGexStateHidden);
        return;
    }
    default:  // 3, 5..9, 12, 13, 27 and out of range
        return;
    }
}
