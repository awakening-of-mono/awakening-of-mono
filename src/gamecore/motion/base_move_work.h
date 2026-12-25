#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>                                 // std::memcmp — _compPassagePos (0x401DF4C0) calls the real one
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../path/user_path_work_struct.h"
#include "move_ctrl_work_struct.h"
// std::memcpy — the swc1 bit-pattern stores in _initBaseMoveTmpWork
#include "../boot/gamecore_data.h"             // chkTime2Int (0x4020F828) — read by _initBaseMoveTmpWork
#include "../../kernel/math/vu0_intrinsics.h"  // VU0 block in estimateAttainPos2 (0x401DF700)
#include "../boss/bird/bird_ctrl_state_clear.h"
#include "../math/transform_vector_with_negation.h"
#include "../../manager/motion/motion_kind_struct.h"

namespace manager {

extern int32_t PredictMotionOrientByScriptCtrl(uint64_t objHandle, int32_t maskBit);

extern void PredictMotionChangeState(int32_t* out, int32_t objHandle, int32_t motionId);

}  // namespace manager

namespace gamecore {

// Exact port of _resetBaseMoveWork (PREVIEW GAMECORE 0x401DF408)
// UPGRADED: mods -- _resetBaseMoveWork is hookable
inline void _resetBaseMoveWork(void* unread /* a real parameter slot; the body never reads it */, void* baseMoveWork) {
    AOM_MOD_HOOK(_resetBaseMoveWork, unread, baseMoveWork);
    BaseMoveWork* const work = static_cast<BaseMoveWork*>(baseMoveWork);
    // passagePos takes raw bit patterns: 0x7FFFFFFF is max-finite on the EE but a NaN as a host float.
    std::uint32_t* const passageBits = reinterpret_cast<std::uint32_t*>(work->passagePos);

    work->exec = 0;        // 401df414 sw zero,4(a1)
    work->backVolume = 0;  // 401df41c sw zero,36(a1)

    // ---- inlined tail call j 0x401DFE08 (unnamed file-static), a0 = work ----
    const std::uint32_t kFltMax = 0x7fffffffu;  // *(0x4020F670), sect 8
    passageBits[3] = 0x3f800000u;               // 401dfe18 (1.0f)
    passageBits[2] = kFltMax;                   // 401dfe1c
    passageBits[0] = kFltMax;                   // 401dfe20
    passageBits[1] = kFltMax;                   // 401dfe28 (delay slot)
}

// Exact port of _sendStopKeyMoveWork (RETAIL GAMECORE 0x401FE7B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DF428 -- character class offsets
// UPGRADED: mods -- _sendStopKeyMoveWork is hookable
inline uint32_t _sendStopKeyMoveWork(void* charaObj, int baseMoveWorkAddr, std::int32_t slowDown) {
    AOM_MOD_HOOK(_sendStopKeyMoveWork, charaObj, baseMoveWorkAddr, slowDown);
    ::manager::CharacterClass* objData = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));

    if (::kernel::ps2mem::ps2ptr<BaseMoveWork>(static_cast<std::uint32_t>(baseMoveWorkAddr))->exec != 0) {
        return 0;
    }

    if (static_cast<int>(objData->controlMode) ==
        static_cast<int>(
            ::kernel::ps2mem::ps2ptr<BaseMoveWork>(static_cast<std::uint32_t>(baseMoveWorkAddr))->stopCtrlMode)) {
        return 1;
    }

    // 401df46c beq s2,zero,0x401df490.  Each arm loads the record pointer with
    // `lw v0,0(&sym)` (401df478 / 401df498) and reads rec[1] in the jal's delay slot
    // (401df480 / 401df4a0 `lw a1,4(v0)`).
    uint32_t rec;
    if (slowDown != 0) {
        rec = ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSlowDown"));  // 401df470/78
    } else {
        rec = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStop"));  // 401df490/98
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        charaObj, ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(rec))->statusBit);

    // 401df488 / 401df4a4 daddu v0,zero,zero
    return 0;
}

// Exact port of _initBaseMoveTmpWork (RETAIL GAMECORE 0x401FE8A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DF510 -- character class offsets; degrees scaled by 0x3C8EFA35 instead of pi/180 divides
// UPGRADED: mods -- _initBaseMoveTmpWork is hookable
inline void _initBaseMoveTmpWork(void* charaObj, uint32_t* tmpWorkWords, uint32_t* baseMoveWork, void* pathWork) {
    AOM_MOD_HOOK(_initBaseMoveTmpWork, charaObj, tmpWorkWords, baseMoveWork, pathWork);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(tmpWorkWords);
    // Store references
    tmp->object.addr = static_cast<int>(reinterpret_cast<std::uintptr_t>(charaObj));
    tmp->baseMoveWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(baseMoveWork));
    tmp->pathWork.addr = static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWork));

    tmp->passageWork[0].addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getPassageWork(pathWork, 0)));
    tmp->passageWork[1].addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getPassageWork(pathWork, 1)));

    // Get object data pointers
    void* objData = reinterpret_cast<void*>(
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)));  // jal 0x400419e0 at 0x401df564
    tmp->characterClass.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(objData));

    uint8_t* objWork = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj)));
    tmp->layoutClass.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objWork));  // 401df57c sw v0,24(s2)

    int objDataInt = static_cast<int>(reinterpret_cast<std::uintptr_t>(objData));
    ::manager::CharacterClass* const objDataIntObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(objDataInt));

    // Store motion data pointer
    tmp->animationClass.addr = objDataInt + offsetof(::manager::CharacterClass, animationClass);

    int motionData = static_cast<int>(objDataIntObj->animation.curAnimation.addr);

    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    int angleValue = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motionData))->rotationLimit);
    float angle1Rad = static_cast<float>(angleValue) * kDegToRad;
    tmp->motionRotationLimit = angle1Rad;

    float angle2 = objDataIntObj->rotationLimit;
    float angle2Rad = angle2 * kDegToRad;
    tmp->rotationLimit = angle2Rad;

    // 401df5e8/ec lwc1 f1,28(v1) / swc1 f1,172(s2) -- objData + 0x1DC, a pure 32-bit copy.
    tmp->motionSpeed = objDataIntObj->animation.motionSpeed;

    // 401df5f0-401df610: f3 = 1.0f (401df5a8/ac lui at,0x3f80 + mtc1 at,f3);
    // f0 = *(objData+0x364) * *(objData+0x1DC) * *(objData+0x514), left to right
    // (401df5fc then 401df600); 401df60c div.s f3,f3,f0; 401df610 swc1 f3,176(s2).
    float val364 = objDataIntObj->motionSpeedScale;
    float val1dc = objDataIntObj->animation.motionSpeed;
    float val514 = objDataIntObj->motionPlaySpeedRatio;
    float reciprocal = ::vu0::ps2_div(1.0f, (val364 * val1dc * val514));
    tmp->invMotionRate = reciprocal;

    // 401df614-401df620: objData + 0x560 and + 0x55C, pure 32-bit copies.
    tmp->rootTurnScaleRatio = objDataIntObj->rootTurnScaleRatio;
    tmp->rootScaleRatio = objDataIntObj->rootScaleRatio;

    float chkTime2;
    std::memcpy(&chkTime2, &chkTime2Int[0], sizeof(float));
    float animDt = gcGlobal()->animeDelta;

    float timeScale = animDt;
    if (chkTime2 < animDt) {
        timeScale = chkTime2;
    }
    tmp->deltaTime = timeScale;

    *baseMoveWork = 0;
}

// Exact port of analyzeMotionPropertyFromKey2 (PREVIEW GAMECORE 0x401DF658):
// UPGRADED: mods -- analyzeMotionPropertyFromKey2 is hookable
inline int analyzeMotionPropertyFromKey2(int tmpWorkAddr, void* maskBit, void* outMagnitude, void* outRatio,
                                         void* outAngle) {
    AOM_MOD_HOOK(analyzeMotionPropertyFromKey2, tmpWorkAddr, maskBit, outMagnitude, outRatio, outAngle);
    ::gamecore::BaseMoveTmpWork* const tmp =
        ::kernel::ps2mem::ps2ptr<::gamecore::BaseMoveTmpWork>(static_cast<std::uint32_t>(tmpWorkAddr));
    // 401df680 jal; 401df684 `lw a0,8(s0)` is the delay slot, so a0 = *(tmpWorkAddr+8).
    // a1 is untouched from the entry to the jal -> the incoming maskBit is forwarded as
    // maskBit (see (2b) above).
    int32_t motionPtr = ::manager::PredictMotionOrientByScriptCtrl(
        tmp->object.addr, static_cast<int32_t>(reinterpret_cast<uintptr_t>(maskBit)));

    if (motionPtr != 0) {  // 401df68c beq v0,zero
        static thread_local const std::uintptr_t s_predictWork = ::kernel::ps2mem::createPartition(0x30, 0x10);
        ::manager::MotionChangeState* const predictWork =
            reinterpret_cast<::manager::MotionChangeState*>(s_predictWork);
        predictWork->requestedMotion = 0;
        predictWork->controlMode = 0;
        predictWork->nextMotion = 0;
        predictWork->shiftKind = 0;

        // 401df6a4: a0 = the block (401df690 daddu a0,sp,zero), a1 = *(tmpWorkAddr+8) re-loaded at
        // 401df694, a2 = motionPtr (401df688 daddu a2,v0,zero).  Three arguments -- see the
        // callee's own disasm in the declaration block at the top of this file.
        ::manager::PredictMotionChangeState(reinterpret_cast<int32_t*>(predictWork),
                                            static_cast<int32_t>(tmp->object.addr), motionPtr);

        int motionData = static_cast<int>(predictWork->nextMotion);
        if (motionData != 0) {  // 401df6c0 beq v0,zero
            float propertyScale = tmp->invMotionRate;
            analyzeMotionProperty(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->object.addr)),                   // 401df6d0
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionData))),  // 401df6c4
                static_cast<float*>(outMagnitude), static_cast<float*>(outRatio), static_cast<float*>(outAngle),
                propertyScale, 0.0f);
            return static_cast<int>(predictWork->nextMotion);
        }
    }

    return 0;  // 401df6e0 daddu v0,zero,zero
}

// Exact port of estimateAttainPos2 (RETAIL GAMECORE 0x401FEA70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DF700 -- user path work offsets
// UPGRADED: mods -- estimateAttainPos2 is hookable
inline void estimateAttainPos2(std::uint8_t* structPtr, std::uint8_t* result, float time) {
    AOM_MOD_HOOK(estimateAttainPos2, structPtr, result, time);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(structPtr);
    using namespace vu0;

    // 401DF71C `lw v1,4(a2)`, 401DF74C `lw a0,308(v0)` and 401DF768 `lw v1,12(a2)` are all
    // 4-byte PS2 pointers; a host 8-byte read carries the neighbouring word in its upper half.
    ::gamecore::UserPathWork* entityData =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(tmp->pathWork.addr));  // 401DF71C
    std::int32_t objId = entityData->attainObj;

    if (objId != 0) {  // 401DF724
        ::manager::CharacterClass* obj =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));  // 401DF72C

        // 401DF734 `mfc1 a0,f20` + 401DF740 `qmtc2 a0,vf6` put the float BITS of `time` in
        // vf6.x, and 401DF744 `vmulbc.xyz.x` leaves .w alone.
        vec4f vel = load(obj->layout.velocity);  // 401DF738/3C
        vel.x *= time;
        vel.y *= time;
        vel.z *= time;
        store(result, vel);  // 401DF748

        std::uint8_t* posPtr =
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj->layout.posPtr.addr));  // 401DF74C
        store(result, vadd(load(result), load(posPtr)));  // 401DF750..5C
    } else {
        std::uint8_t* fallback = tmp->passageWork[0].get();  // 401DF768
        store(result, load(fallback));                       // 401DF76C/70
    }

    *reinterpret_cast<float*>(result + 12) = 1.0f;  // 401DF774..80
}

// Exact port of calcTurnTime2 (PREVIEW GAMECORE 0x401DF798)
// UPGRADED: mods -- calcTurnTime2 is hookable
// UNRECOVERABLE: the PS2 GPR and FP argument pools fill independently, so `f(obj, float)` and
// `f(float, obj)` compile to byte-identical code here and the source order is undecidable.
// CHOICE = object first, float second; tie-breaker = the five call sites
// (character/character_turn_angles_and_collision.h x3, character/character_motion_direction.h
// x2), all of which pass the object first.
// The twin at 0x401F1028 made the opposite choice on the same tie-breaker for ITS call sites.
inline float calcTurnTime2(std::uint8_t* obj, float angleDelta) {
    AOM_MOD_HOOK(calcTurnTime2, obj, angleDelta);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(obj);
    const std::uintptr_t motion =
        *::kernel::ps2mem::ps2ptr<const std::uint32_t>(static_cast<std::uint32_t>(tmp->animationClass.addr));
    return calcAngleTime(angleDelta, tmp->rotationLimit, tmp->motionRotationLimit,
                         reinterpret_cast<const ::manager::MotionKind*>(motion)->rotationInterpTime);
}

// Exact port of _compPassagePos (PREVIEW GAMECORE 0x401DF4C0):
// UPGRADED: mods -- _compPassagePos is hookable
inline uint32_t _compPassagePos(uint8_t* baseMoveWork) {
    AOM_MOD_HOOK(_compPassagePos, baseMoveWork);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(baseMoveWork);
    const int cmpTarget = reinterpret_cast<const std::int32_t&>(tmp->passageWork[0].addr);
    if (cmpTarget != 0) {
        const int cmpSource = reinterpret_cast<const std::int32_t&>(tmp->baseMoveWork.addr);
        if (std::memcmp(::kernel::ps2mem::ps2ptr<const BaseMoveWork>(static_cast<uint32_t>(cmpSource))->passagePos,
                        ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(cmpTarget)), 0xc) != 0) {
            return 1;
        }
    }
    return 0;
}

// Exact port of initStopKeyMoveWork (RETAIL GAMECORE 0x40204300)
// Name invented: not in the binary
// UPGRADED: mods -- initStopKeyMoveWork is hookable
inline void initStopKeyMoveWork(void* obj, void* workParam) {
    AOM_MOD_HOOK(initStopKeyMoveWork, obj, workParam);
    std::uint8_t* work = static_cast<std::uint8_t*>(workParam);
    ::gamecore::BirdCtrlWork* const w = static_cast<::gamecore::BirdCtrlWork*>(workParam);

    ::manager::CharacterClass* cc = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    std::memcpy(w->lastQuat, ::kernel::ps2mem::ps2ptr<const std::uint8_t>(cc->layout.quatPtr.addr), 16);

    w->hovering = 1;
    w->flapWing = 1;

    w->hoverAttack = 0;
    w->routeAttack = 0;
    w->routeAttackMode = 0;

    _resetBaseMoveWork(obj, work);
    ::clearBirdCtrlState(work);
    resetBirdCtrlParams(work);
}

// Exact port of initModeFieldsAndDispatch (RETAIL GAMECORE 0x4020B228)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBBE8 -- horse ctrl work offsets; stores 0 to the new +0x3C
// UPGRADED: mods -- initModeFieldsAndDispatch is hookable
inline void initModeFieldsAndDispatch(void* unread, void* baseMoveWork) {
    AOM_MOD_HOOK(initModeFieldsAndDispatch, unread, baseMoveWork);
    ::gamecore::HorseCtrlWork* const work = static_cast<::gamecore::HorseCtrlWork*>(baseMoveWork);

    _resetBaseMoveWork(nullptr, baseMoveWork);

    // 0x7FFFFFFF is PS2's "float max" sentinel (no NaN on PS2)
    // 0xFFFFFFFF is PS2's "float min" sentinel (no NaN on PS2)
    const std::uint32_t kFltMax = 0x7fffffffu;  // *(0x4020F808)
    const std::uint32_t kFltMin = 0xffffffffu;  // *(0x4020F810)

    work->finalAttainWalk = 1;
    reinterpret_cast<std::uint32_t&>(work->allowMaxSpeed) = kFltMax;
    work->interpSpeed = 0.0f;
    work->dash = 0;
    work->wallStop = 1;
    work->stopMotion = 0u;
    work->freeze = 0;

    std::memcpy(work->lastPassagePos, work->base.passagePos, 16);

    reinterpret_cast<std::uint32_t&>(work->peakInterpSpeed) = kFltMin;
    reinterpret_cast<std::uint32_t&>(work->timeSincePeak) = kFltMax;
    reinterpret_cast<std::uint32_t&>(work->prevSteerAngle) = kFltMax;

    work->peakMotionSpeed = 0.0f;
    work->approachLocked = 0;

    alignas(16) static const std::uint32_t kInitData[4] = {
        0x7fffffffu, 0x7fffffffu, 0x7fffffffu, 0x3f800000u  // (max,max,max,1.0)
    };
    std::memcpy(work->steerTargetPos, kInitData, 16);
}

}  // namespace gamecore
