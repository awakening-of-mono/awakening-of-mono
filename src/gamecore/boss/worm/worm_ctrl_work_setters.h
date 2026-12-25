#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include "worm_decls.h"
#include "worm_ik_work_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/scr_data_ctrl_work_struct.h"
#include "../../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of setRotParamWormCtrlWork (RETAIL GAMECORE 0x40213AB8)
// UPGRADED: mods -- setRotParamWormCtrlWork is hookable
// UNRECOVERABLE: parameter ORDER. a0 (GPR pool) carries the work pointer and f12/f13
// (FP pool) the floats; the PS2 EABI draws the pools independently, so work-first and
// work-last compile to byte-identical PS2 code. CHOICE: work last, matching the rest of
// this file. Tie-breaker only - no call sites in this tree constrain it.
// SOLE BODY since 2026-09-11; the global-scope copy in gamecore/boss/worm/worm_reset_velocity.h made
// the OPPOSITE choice on the order above and is collapsed.
inline void setRotParamWormCtrlWork(float param1, float param2Deg, intptr_t work) {
    AOM_MOD_HOOK(setRotParamWormCtrlWork, param1, param2Deg, work);
    constexpr float DEG_TO_RAD = 0.017453292f;  // π/180
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(work);
    workObj->rotParam6C = param1;
    workObj->rotParam70 = param2Deg * DEG_TO_RAD;
}

// Exact port of setChkKeepHitWormCtrlWork (RETAIL GAMECORE 0x40213AD8)
// UPGRADED: mods -- setChkKeepHitWormCtrlWork is hookable
inline void setChkKeepHitWormCtrlWork(uint8_t* wormWork, int value) {
    AOM_MOD_HOOK(setChkKeepHitWormCtrlWork, wormWork, value);
    reinterpret_cast<::gamecore::WormCtrlWork*>(wormWork)->chkKeepHit = value;
}

// Exact port of setRotColCheckWormCtrlWork (RETAIL GAMECORE 0x40213AE0)
// UPGRADED: mods -- setRotColCheckWormCtrlWork is hookable
inline void setRotColCheckWormCtrlWork(intptr_t work, int32_t flag) {
    AOM_MOD_HOOK(setRotColCheckWormCtrlWork, work, flag);
    reinterpret_cast<::gamecore::WormCtrlWork*>(work)->rotColCheck = flag;
}

// Exact port of setMiddleTargetWormCtrlWork (RETAIL GAMECORE 0x40213AE8)
// UPGRADED: mods -- setMiddleTargetWormCtrlWork is hookable
inline void setMiddleTargetWormCtrlWork(uint8_t* wormWork, int value) {
    AOM_MOD_HOOK(setMiddleTargetWormCtrlWork, wormWork, value);
    reinterpret_cast<::gamecore::WormCtrlWork*>(wormWork)->middleTarget = value;
}

// Exact port of setObstacleWormCtrlWork (RETAIL GAMECORE 0x40213AF0)
// UPGRADED: mods -- setObstacleWormCtrlWork is hookable
inline void setObstacleWormCtrlWork(uint8_t* wormWork, int value) {
    AOM_MOD_HOOK(setObstacleWormCtrlWork, wormWork, value);
    reinterpret_cast<::gamecore::WormCtrlWork*>(wormWork)->obstacle = value;
}

// Exact port of setSelfEvasionUpWormCtrlWork (RETAIL GAMECORE 0x40213AF8)
// UPGRADED: mods -- setSelfEvasionUpWormCtrlWork is hookable
inline void setSelfEvasionUpWormCtrlWork(intptr_t work, int32_t flag) {
    AOM_MOD_HOOK(setSelfEvasionUpWormCtrlWork, work, flag);
    reinterpret_cast<::gamecore::WormCtrlWork*>(work)->selfEvasionUp = flag;
}

// Exact port of setTypeWormCtrlWork (RETAIL GAMECORE 0x40213B00)
// UPGRADED: mods -- setTypeWormCtrlWork is hookable
inline void setTypeWormCtrlWork(uint8_t* wormWork, int value) {
    AOM_MOD_HOOK(setTypeWormCtrlWork, wormWork, value);
    reinterpret_cast<::gamecore::WormCtrlWork*>(wormWork)->type = value;
}

// Exact port of setAcceleParamWormCtrlWork (RETAIL GAMECORE 0x40213B78)
// UPGRADED: mods -- setAcceleParamWormCtrlWork is hookable
// UNRECOVERABLE: parameter ORDER. a0 (GPR pool) carries the work pointer while
// f12/f13 (FP pool) carry the two floats, and the PS2 EABI draws the two pools
// independently, so `(uint8_t* work, float, float)` and `(float, float, work)`
// compile to byte-identical PS2 code. CHOICE: work last, matching the sibling
// setRotParamWormCtrlWork above and the rest of this file. Tie-breaker only —
// there are no call sites in this tree to constrain it. A second body with the
// opposite order lived at global scope in gamecore/collision/col_offset_judge_func.h
// and was removed as the duplicate.
// SOLE BODY since 2026-09-11; the global-scope copy in gamecore/boss/worm/worm_reset_velocity.h made
// the OPPOSITE choice on the order above and is collapsed.
inline void setAcceleParamWormCtrlWork(float accel1, float accel2, intptr_t work) {
    AOM_MOD_HOOK(setAcceleParamWormCtrlWork, accel1, accel2, work);
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(work);
    workObj->acceleParam5C = accel1;
    workObj->acceleParam60 = accel2;
}

// Exact port of getBuryingWormCtrlWork (RETAIL GAMECORE 0x40213B90)
// UPGRADED: mods -- getBuryingWormCtrlWork is hookable
inline int32_t getBuryingWormCtrlWork(const uint8_t* wormWork) {
    AOM_MOD_HOOK(getBuryingWormCtrlWork, wormWork);
    return reinterpret_cast<const ::gamecore::WormCtrlWork*>(wormWork)->burying;
}

// Exact port of SCRFuncSetObstacleWormCtrl (RETAIL GAMECORE 0x40219490)
// UPGRADED: mods -- SCRFuncSetObstacleWormCtrl is hookable
inline void SCRFuncSetObstacleWormCtrl(void* scriptCtx, int32_t param) {
    AOM_MOD_HOOK(SCRFuncSetObstacleWormCtrl, scriptCtx, param);
    // Get work structure
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptCtx);

    // Check state at offset 0x4090 (16528)
    int32_t state = work->ctrlType;

    if (state == 3) {
        uint8_t* ctrlData = work->moveCtrlWork;

        // Tail call to set worm control
        setObstacleWormCtrlWork(ctrlData, param);
    }
}

// Exact port of SCRFuncSetRotColCheckWormCtrlParam (RETAIL GAMECORE 0x402191A0)
// UPGRADED: mods -- SCRFuncSetRotColCheckWormCtrlParam is hookable
inline void SCRFuncSetRotColCheckWormCtrlParam(void* scriptCtx, int32_t param) {
    AOM_MOD_HOOK(SCRFuncSetRotColCheckWormCtrlParam, scriptCtx, param);
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptCtx);  // 402191ac

    int32_t state = work->ctrlType;

    if (state == 3) {                                    // 402191c0
        intptr_t ctrlData = reinterpret_cast<intptr_t>(  // 402191b8
            work->moveCtrlWork);
        setRotColCheckWormCtrlWork(ctrlData, param);  // 402191d0
    }
}

// Exact port of SCRFuncSetMiddleTargetWormCtrlParam (RETAIL GAMECORE 0x402191E8)
// UPGRADED: mods -- SCRFuncSetMiddleTargetWormCtrlParam is hookable
inline void SCRFuncSetMiddleTargetWormCtrlParam(void* scriptCtx, int param) {
    AOM_MOD_HOOK(SCRFuncSetMiddleTargetWormCtrlParam, scriptCtx, param);
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(scriptCtx);  // 402191f4

    int32_t state = work->ctrlType;

    if (state == 3) {                                  // 40219208
        uint8_t* ctrlData = work->moveCtrlWork;        // 40219200
        setMiddleTargetWormCtrlWork(ctrlData, param);  // 40219218
    }
}

// Exact port of setWormIKAttainXVector (RETAIL GAMECORE 0x4022B690):
// UPGRADED: mods -- setWormIKAttainXVector is hookable
inline void setWormIKAttainXVector(uint8_t* wormWork, const float* vec4) {
    AOM_MOD_HOOK(setWormIKAttainXVector, wormWork, vec4);
    using namespace vu0;

    WormIKWork* const work = reinterpret_cast<WormIKWork*>(wormWork);
    work->attainXVectorFlag = 1;
    vec4f v = load(vec4);
    store(work->attainXVector, v);
}

inline ::gamecore::PassageWork* getPassageWork(void* pathWork, uint32_t index);

// Exact port of SCRFuncSetWorkIKAttainVector (RETAIL GAMECORE 0x402194D8)
// UPGRADED: mods -- SCRFuncSetWorkIKAttainVector is hookable
inline void SCRFuncSetWorkIKAttainVector(void* obj) {
    AOM_MOD_HOOK(SCRFuncSetWorkIKAttainVector, obj);
    using namespace ::vu0;

    void* const selfObj = obj;

    void* const scrWork = getSCRDataCtrlWork(selfObj);
    ::gamecore::SCRDataCtrlWork* const scrWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);
    ::gamecore::PassageWork* const passage = getPassageWork(scrWork, 0);

    // 40219504/0c/10 -- BRANCH LIKELY: state != 3 returns straight away.
    if (static_cast<uint32_t>(scrWorkObj->ctrlType) != ::gamecore::kMoveCtrlWorm) {
        return;
    }
    // 40219518 -- BRANCH LIKELY: no passage work, return.
    if (passage == nullptr) {
        return;
    }

    // The PS2 frame (`addiu sp,sp,-64`): sp+0 is the working quad (first the direction, then
    // the extracted X axis), sp+16 the quaternion, sp+32 upward the saved GPRs.
    alignas(16) float dirQuad[4];
    alignas(16) float quat[4];

    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
            reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(selfObj)))));
    const void* const selfPos =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layoutClass->posPtr.addr));

    // VU0 register file.  ONE declaration each, at function scope: the blocks below carry lanes
    // across masked writes, so a per-block redeclaration would silently resurrect vf0 in place
    // of a live lane.
    vec4f vf4, vf5, vf6, vf7, vf8;
    vec4f ACC;
    float Q;

    // ---- 0x4021952C .. 0x4021955C: normalise (targetPos - selfPos) ----------------
    vf5 = load(passage->pos);  // 4021952c
    vf6 = load(selfPos);       // 40219530
    vf7 = vsub(vf5, vf6);      // 40219534
    store(dirQuad, vf7);       // 40219538
    vf5 = load(dirQuad);       // 4021953c
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    ACC.w = VF00.w * vf7.x;
    ACC.w = ACC.w + VF00.w * vf7.y;
    vf7.w = ACC.w + VF00.w * vf7.z;
    Q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * Q;
    vf5.y = vf5.y * Q;
    vf5.z = vf5.z * Q;
    store(dirQuad, vf5);  // 4021955c

    // 40219580 (the jal's delay slot, so it runs BEFORE the callee): w lane = 1.0f.
    dirQuad[3] = 1.0f;  // 40219560/64/80

    ::kernel::GetQuaternionByAxisDirZY(quat, dirQuad, ::YUnitVector);

    // ---- 0x40219584 .. 0x402195C4: extract the quaternion's local X axis ----------
    vf4 = load(quat);         // 40219584
    vf5 = vmul(vf4, vf4);     // (x^2, y^2, z^2, w^2)
    vf6 = vmr32(vf4);         // (y, z, w, x)
    vf7 = vmul(vf6, vf4);     // (yx, zy, wz, xw)
    vf6 = vmr32(vf6);         // (z, w, x, y)
    vf8 = vmul(vf6, vf4);     // (zx, wy, xz, yw)
    vf6.x = vf7.x - vf7.z;    // xy - wz
    vf6.y = VF00.y + vf6.x;   // vf0.y is 0, so = xy - wz
    vf6.x = VF00.x - vf5.y;   // -y^2
    vf6.x = vf6.x - vf5.z;    // -(y^2 + z^2)
    vf6.z = vf8.z + vf8.w;    // xz + yw
    vf6.w = vf6.w - vf6.w;    // 0
    vf6.w = VF00.w - VF00.w;  // 1 - 1 = 0
    vf5.w = VF00.w + VF00.w;  // 2.0f
    vf6.x = vf6.x * vf5.w;
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.x = vf6.x + VF00.w;
    // vf6 is now ( 1 - 2(y^2 + z^2), 2(xy - wz), 2(xz + yw), 0 ).
    store(dirQuad, vf6);  // 402195c4

    const uint32_t ikWork = getWormIKWork(selfObj);
    // 402195d4/d8 jal setWormIKAttainXVector(ikWork, sp+0)
    setWormIKAttainXVector(::kernel::ps2mem::ps2ptr<uint8_t>(ikWork), dirQuad);
}

}  // namespace gamecore
