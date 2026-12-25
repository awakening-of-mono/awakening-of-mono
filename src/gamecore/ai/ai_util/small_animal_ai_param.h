#pragma once
#include "ai_util_vector_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../player/player_movement.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "animal_work_struct.h"

extern "C" const float YUnitVector[4];
extern "C" const float ZUnitVector[4];

// UNRECOVERABLE: ControlMode_BAT_DEFAULT / _FLY / _DEATH (GAMECORE.XFF reloc sym_idx
// 364/1420/1862, referenced by updateSmallAnimalRecord at preview 0x4018E650/E664/E674 -- HI16+LO16 pairs
// naming these exact symbols, addend 0 both halves) are sect=0 "runtime-linked" imports with NO
// defining module among GAMECORE/MANAGER/KERNEL: a direct symbol-table dump of all three XFFs
// shows every `ControlMode_*` entry (there are hundreds, one per named control mode across the
// whole game) at addr=0 sect=0 in ALL of them, including GAMECORE's own table. Their true
// per-mode integer identity is therefore not recoverable from any binary this project has --
// same class as the NICO.DAT-sheet ScriptCtrlDef_/SH_/PHMotionKind_ imports already handled this
// way (link_globals.cpp:1854+, "supposed to be undefined, runtime-linked"). Definitions (=0,
// matching that established convention) live in link_globals.cpp. Choice, not a derived fact:
// with all three equal, the sequential curMode==DEFAULT / ==FLY / ==DEATH chain below always
// takes the first (DEFAULT, mode=12) arm -- the same degenerate-but-faithful behaviour this
// convention already produces for every other zero-filled import cell in the tree.

// Exact port of AI_GetSmallAnimalAIParam (PREVIEW GAMECORE 0x4018ACC0):
// UPGRADED: mods -- AI_GetSmallAnimalAIParam is hookable
inline void AI_GetSmallAnimalAIParam(::gamecore::SmallAnimalAIParam* out,  // Output struct (84 bytes)
                                     const float* sourcePos, const float* targetPos, const float* quat,
                                     const float* refVec1,  // Reference vector for dot product 1
                                     const float* refVec2   // Reference vector for dot product 2
) {
    AOM_MOD_HOOK(AI_GetSmallAnimalAIParam, out, sourcePos, targetPos, quat, refVec1, refVec2);
    using namespace vu0;

    // Lines acc0-acc4: Copy source position to output+0x00
    vec4f srcPos = load(sourcePos);
    store(out->pos, srcPos);

    // Lines acc8-acf4: Compute 3D distance
    vec4f vf5 = load(out->pos);
    vec4f vf6 = load(targetPos);
    vec4f vf7 = vsub(vf5, vf6);
    vf7 = vmul(vf7, vf7);
    // Dot product: sum x, y, z components
    vec4f ACC = vmulabc_x(VF00, vf7);
    ACC = vmaddabc_y(ACC, VF00, vf7);
    vf7 = vmaddbc_z(ACC, VF00, vf7);
    float dist3D = vsqrt(vf7.w);
    out->dist = dist3D;

    // Lines acf8-ad1c: Compute 2D XZ distance (skip Y component)
    vf5 = load(out->pos);
    vf6 = load(targetPos);
    vf7 = vsub(vf5, vf6);
    vf7 = vmul(vf7, vf7);
    // Only add x and z (skip y)
    vf7 = vaddbc_z(vf7, vf7);  // vf7 = vf7 + vf7.z broadcast = {x+z, ...}
    float distXZ = vsqrt(vf7.x);
    out->distXZ = distXZ;

    // Lines ad20-ad30: Y difference
    float srcY = out->pos[1];
    float tgtY = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(targetPos) + 0x04);
    float yDiff = tgtY - srcY;
    out->dY = yDiff;

    // Lines ad34-ad40: Compute direction vector (target - source)
    vf5 = load(out->pos);
    vf6 = load(targetPos);
    vf5 = vsub(vf5, vf6);
    store(out->dir, vf5);  // Direction at +0x20

    // Lines ad44-ad4c: Copy direction to +0x30, zero out Y component
    vec4f dirCopy = load(out->dir);
    store(out->dirXZ, dirCopy);
    reinterpret_cast<uint32_t&>(out->dirXZ[1]) = 0;  // Zero Y component

    // Lines ad50-ad70: Normalize direction at +0x20
    vf5 = load(out->dir);
    vf7 = vmul(vf5, vf5);
    ACC = vmulabc_x(VF00, vf7);
    ACC = vmaddabc_y(ACC, VF00, vf7);
    vf7 = vmaddbc_z(ACC, VF00, vf7);
    float Q = vrsqrt(VF00.w, vf7.w);
    vf5 = vmulq(vf5, Q);
    store(out->dir, vf5);

    // Lines ad74-ad98: Normalize XZ direction at +0x30
    vec4f vf5_xz = load(out->dirXZ);
    vec4f vf7_xz = vmul(vf5_xz, vf5_xz);
    ACC = vmulabc_x(VF00, vf7_xz);
    ACC = vmaddabc_y(ACC, VF00, vf7_xz);
    vf7_xz = vmaddbc_z(ACC, VF00, vf7_xz);
    float Q_xz = vrsqrt(VF00.w, vf7_xz.w);  // 0x4018ad8c vrsqrt Q,vf0w,vf7w — .w lane
    vf5_xz = vmulq(vf5_xz, Q_xz);
    store(out->dirXZ, vf5_xz);

    // Lines ad9c-adc0: Dot product with refVec1
    vec4f ref1 = load(refVec1);
    vec4f dir1 = load(out->dir);
    vec4f vf7_w1 = vaddbc_w(VF00, VF00);  // {0,0,0,1}
    vec4f vf6_dot1 = vmul(ref1, dir1);
    ACC = vaddbc_x(VF00, vf6_dot1);
    ACC = vmaddabc_y(ACC, vf7_w1, vf6_dot1);
    vf6_dot1 = vmaddbc_z(ACC, vf7_w1, vf6_dot1);
    float dot1 = qmfc2_x(vf6_dot1);
    out->dirDot = dot1;

    // Lines adc4-ade8: Dot product with refVec2
    vec4f ref2 = load(refVec2);
    vec4f dir2 = load(out->dirXZ);
    vec4f vf7_w2 = vaddbc_w(VF00, VF00);
    vec4f vf6_dot2 = vmul(ref2, dir2);
    ACC = vaddbc_x(VF00, vf6_dot2);  // 0x4018add4 vaddabc.x.x ACC,vf0,vf6 (see note above)
    ACC = vmaddabc_y(ACC, vf7_w2, vf6_dot2);
    vf6_dot2 = vmaddbc_z(ACC, vf7_w2, vf6_dot2);
    float dot2 = qmfc2_x(vf6_dot2);
    out->dirXZDot = dot2;

    // Lines adec-ae64: Convert direction to quaternion (output+0x10)
    vec4f vf8 = load(out->dir);

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

    vec4f vf11 = load(quat);

    // 4018adfc/ae00/ae04 vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w written (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x + VF00.x * VF00.x;
    vf11.y = ACC.y + VF00.y * VF00.y;
    vf11.z = ACC.z + VF00.z * VF00.z;

    vec4f vf10;
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vf10.w = 0.0f;

    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;

    ACC = vopmula(vf13, vf12);
    vec4f vf17;
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    vf17.w = 0.0f;

    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x + VF00.x * VF00.x;
    vf15.y = ACC.y + VF00.y * VF00.y;
    vf15.z = ACC.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // 4018ae38-4018ae50: lane shuffle
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Matrix multiply with direction vector
    ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vf10 = vmaddbc_w(ACC, VF00, vf8);

    store(out->quat, vf10);
}

// Exact port of getSmallAnimalTargetPos (RETAIL GAMECORE 0x4019C530)
// Name invented: not in the binary
// UPGRADED: mods -- getSmallAnimalTargetPos is hookable
inline void getSmallAnimalTargetPos(::gamecore::BatWork* rec, float* outPos) {
    AOM_MOD_HOOK(getSmallAnimalTargetPos, rec, outPos);
    using namespace vu0;

    const std::int32_t mode = rec->mode - 1;
    if (static_cast<std::uint32_t>(mode) >= 6u) {
        store(outPos, load(rec->goalPos));
        return;
    }
    if (mode == ::gamecore::kBatModeRest - 1 ||
        mode == ::gamecore::kBatModeWaitAmbush - 1) {  // idx0/idx1, 0x4018E4D8/DC/E0
        store(outPos, load(rec->curPathPoint.pos));
        return;
    }
    if (mode == ::gamecore::kBatModeFlyEvent - 1 ||
        mode == ::gamecore::kBatModeFlyAmbush - 1) {  // idx3/idx4 -- == DEFAULT
        store(outPos, load(rec->goalPos));
        return;
    }

    const std::uint32_t aiParamPtr = rec->editWorkInitData.addr;
    const ::gamecore::BatEditWorkInitData* aiParam =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::BatEditWorkInitData>(static_cast<std::uint32_t>(aiParamPtr));
    const float radius = aiParam->attackEventDist;  // lwc1 f0,44(a1)
    const float* p1 = &rec->playerAIParam.pos[0];
    const float* p2 = &rec->curPathPoint.pos[0];

    vec4f vf5 = load(p1);                            // lqc2 vf5,0(a0)
    vec4f vf6 = load(p2);                            // lqc2 vf6,0(v1)
    vec4f vf7 = vsub(vf5, vf6);                      // vsub.xyzw
    vf7 = vmul(vf7, vf7);                            // vmul.xyz
    vf7.x = vaddbc_y(vf7, vf7).x;                    // vaddbc.x.y
    vf7.x = vaddbc_z(vf7, vf7).x;                    // vaddbc.x.z
    const float distSq = vf7.x;                      // qmfc2/mtc1
    const bool inRange = distSq <= radius * radius;  // mul.s/c.ole.s

    if (mode == ::gamecore::kBatModeWaitAttack - 1) {
        if (inRange) {
            rec->playerNearPoint = 1;
            rec->playerNearPointLatch = 1;
            store(outPos, load(p1));
            outPos[1] += 0.5f;
        } else {
            rec->playerNearPoint = 0;
            store(outPos, load(rec->curPathPoint.pos));
        }
        return;
    }

    if (inRange) {
        rec->playerNearPointLatch = 1;
        store(outPos, load(p1));
        outPos[1] += 1.0f;
    } else {
        store(outPos, load(rec->goalPos));  // falls straight to DEFAULT
    }
}

// Exact port of updateSmallAnimalRecord (RETAIL GAMECORE 0x4019C668)
// Name invented: not in the binary
// UPGRADED: mods -- updateSmallAnimalRecord is hookable
inline void updateSmallAnimalRecord(std::uint8_t* record) {
    AOM_MOD_HOOK(updateSmallAnimalRecord, record);
    ::gamecore::BatWork* const recordObj = reinterpret_cast<::gamecore::BatWork*>(record);
    using namespace vu0;

    // replicated exactly as the compiler emitted them; these are pure getters).
    const std::int32_t subThread1 = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const layoutClassFromField24 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(recordObj->playerObj)));
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread1)));
    ::manager::CharacterClass* const charClass1 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread1)));
    const std::int32_t subThread2 = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* const charClass2 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread2)));

    ::manager::LayoutClass* const layoutClassPtr = layoutClass;
    ::manager::CharacterClass* const charClass2Ptr = charClass2;

    const std::int32_t curMode = static_cast<std::int32_t>(charClass2Ptr->controlMode);
    std::int32_t controlMode;
    if (curMode == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_BAT_DEFAULT")))
        controlMode = ::gamecore::kBatCtrlDefault;
    else if (curMode == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_BAT_FLY")))
        controlMode = ::gamecore::kBatCtrlFly;
    else if (curMode == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_BAT_DEATH")))
        controlMode = ::gamecore::kBatCtrlDeath;
    else
        controlMode = ::gamecore::kBatCtrlDefault;
    recordObj->controlMode = controlMode;

    const std::int32_t quatPtrVal = static_cast<std::int32_t>(layoutClassPtr->quatPtr.addr);
    const float* quatPtr = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(quatPtrVal));
    store(recordObj->forwardAxis, quat_matrix_mul(load(quatPtr), load(ZUnitVector)));
    store(recordObj->upAxis, quat_matrix_mul(load(quatPtr), load(YUnitVector)));

    store(recordObj->forwardFlat, load(recordObj->forwardAxis));
    reinterpret_cast<std::uint32_t&>(recordObj->forwardFlat[1]) = 0;
    {
        vec4f v5 = load(recordObj->forwardFlat);
        vec4f v7 = vmul(v5, v5);
        vec4f ACC = vmulabc_x(VF00, v7);
        ACC = vmaddabc_y(ACC, VF00, v7);
        v7 = vmaddbc_z(ACC, VF00, v7);
        float Q = vrsqrt(VF00.w, v7.w);
        v5 = vmulq(v5, Q);
        store(recordObj->forwardFlat, v5);
    }

    //   vsubbc.x.w vf5,vf0,vf0 -> dest=.x, broadcast=.w: vf5.x = vf0.x - vf0.w = -1.
    {
        vec4f q = load(quatPtr);
        vec4f negOne = vsubbc_w(VF00, VF00);  // .x = -1 (only lane the next op reads)
        q = vmulbc_xyz_x(q, negOne);          // dest=.xyz, bc=.x -> negate xyz, keep w
        store(recordObj->invQuat, q);
    }

    updatePlayerTargetAndDirection(record);

    store(recordObj->goalPos, vadd_xyz(load(recordObj->curPathPoint.pos), load(recordObj->wanderOffset)));
    store(recordObj->goalFromPos, vadd_xyz(load(recordObj->prevPathPoint.pos), load(recordObj->wanderOffset)));
    store(recordObj->goalNextPos, vadd_xyz(load(recordObj->nextPathPoint.pos), load(recordObj->wanderOffset)));

    alignas(16) float modeOutPos[4];
    getSmallAnimalTargetPos(recordObj, modeOutPos);

    const std::int32_t targetPosVal = static_cast<std::int32_t>(layoutClassPtr->posPtr.addr);
    const float* targetPos =
        reinterpret_cast<const float*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(targetPosVal)));
    AI_GetSmallAnimalAIParam(&recordObj->aiParamA0, modeOutPos, targetPos, &recordObj->invQuat[0],
                             &recordObj->forwardAxis[0], &recordObj->forwardFlat[0]);

    // record+0x230 != 0 but *(charClass1+0xF20) != 0.
    const std::int32_t targetValid = recordObj->wanderTargetActive;
    bool computeWander = true;
    if (targetValid != 0) {
        ::manager::CharacterClass* charClass1Ptr = charClass1;
        const std::int32_t gate = charClass1Ptr->keepColHit;
        if (gate == 0)
            computeWander = false;
    }

    if (computeWander) {
        store(recordObj->prevWanderTarget, load(recordObj->wanderTarget));

        // YUnitVector); sp+0x10 in the binary, local scratch here.
        const std::int32_t subThread3 = ::kernel::isysGetThisSubThread();
        ::manager::LayoutClass* const layoutClass3 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread3)));

        alignas(16) float diffQuat[4];
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, ZUnitVector, &recordObj->aiParamA0.dir[0],
                                                            YUnitVector);

        alignas(16) float diffQuatConj[4];
        {
            vec4f q = load(diffQuat);
            vec4f negOne = vsubbc_w(VF00, VF00);
            q = vmulbc_xyz_x(q, negOne);
            store(diffQuatConj, q);
        }

        const std::int32_t aiParamPtrVal = static_cast<std::int32_t>(recordObj->editWorkInitData.addr);
        ::gamecore::BatEditWorkInitData* aiParam =
            ::kernel::ps2mem::ps2ptr<::gamecore::BatEditWorkInitData>(static_cast<std::uint32_t>(aiParamPtrVal));
        const float rand1 = ::kernel::iosGetRandom();
        const float paramSpread = aiParam->flySubPointRadius;
        const float rand2 = ::kernel::iosGetRandom();
        const float radius = rand1 * paramSpread;  // f21
        // 0x40490fda (verified via .hex() round-trip, NOT eyeballed) = 0x1.921fb4p+1f.
        const float halfAngle = rand2 * 0x1.921fb4p+1f;
        const float angle = halfAngle + halfAngle;
        const float sinA = ::kernel::iosGetSinf(angle);
        const float x = radius * sinA;
        const float cosA = ::kernel::iosGetCosf(angle);
        const float z = radius * cosA;

        const float paramClamp = aiParam->flySubPointDist;
        const float dist3D = recordObj->aiParamA0.dist;
        const float wanderZ = (dist3D < paramClamp) ? dist3D : paramClamp;

        std::uint8_t* wanderTarget = reinterpret_cast<std::uint8_t*>(&recordObj->wanderTarget[0]);  // s2 == s0
        store(wanderTarget, vec4f{x, z, wanderZ, 1.0f});

        store(wanderTarget, quat_matrix_mul(load(diffQuatConj), load(wanderTarget)));

        ::manager::LayoutClass* layoutClass3Ptr = layoutClass3;
        const std::int32_t basePosVal = static_cast<std::int32_t>(layoutClass3Ptr->posPtr.addr);
        const float* basePos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(basePosVal));
        store(wanderTarget, vadd_xyz(load(basePos), load(wanderTarget)));

        reinterpret_cast<std::int32_t&>(recordObj->wanderTargetTime) = 0;
        recordObj->wanderTargetActive = 1;
    }

    // 0x3dcccccc (verified via .hex() round-trip) = 0x1.999998p-4f (~0.1f).
    const float speedField = recordObj->aiParam100.dist;
    if (speedField <= 0x1.999998p-4f) {
        recordObj->wanderTargetActive = 0;
    } else {
        const std::int32_t aiParamPtrVal2 = static_cast<std::int32_t>(recordObj->editWorkInitData.addr);
        ::gamecore::BatEditWorkInitData* aiParam2 =
            ::kernel::ps2mem::ps2ptr<::gamecore::BatEditWorkInitData>(static_cast<std::uint32_t>(aiParamPtrVal2));
        const float distGate = recordObj->wanderTargetTime;
        const float aiParamField12 = aiParam2->flySubPointTime;
        recordObj->wanderTargetActive = (aiParamField12 < distGate) ? 0 : 1;
    }

    ::manager::LayoutClass* layoutClassFromField24Ptr = layoutClassFromField24;
    const std::int32_t sourcePos2Val = static_cast<std::int32_t>(layoutClassFromField24Ptr->posPtr.addr);
    const float* sourcePos2 =
        reinterpret_cast<const float*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sourcePos2Val)));
    AI_GetSmallAnimalAIParam(&recordObj->playerAIParam, sourcePos2, targetPos, &recordObj->invQuat[0],
                             &recordObj->forwardAxis[0], &recordObj->forwardFlat[0]);

    AI_GetSmallAnimalAIParam(&recordObj->aiParam100, &recordObj->wanderTarget[0], targetPos, &recordObj->invQuat[0],
                             &recordObj->forwardAxis[0], &recordObj->forwardFlat[0]);

    {
        const std::int32_t aiParamPtrVal3 = static_cast<std::int32_t>(recordObj->editWorkInitData.addr);
        ::gamecore::BatEditWorkInitData* aiParam3 =
            ::kernel::ps2mem::ps2ptr<::gamecore::BatEditWorkInitData>(static_cast<std::uint32_t>(aiParamPtrVal3));
        const float scale = aiParam3->flyVelocity;
        store(recordObj->targetVelocity, vmulbc_xyz_x(load(recordObj->aiParam100.dir), qmtc2(scale)));
    }
}

namespace gamecore {

uint64_t chkNearStickArrow(float radius, uint32_t* outPos, uint8_t* checkPos);

// Exact port of AI_CheckNearArrow (RETAIL GAMECORE 0x40198738)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018AC10 -- a tail call with the radius at work +4; no +0.5 slack, no latch at +0
// UPGRADED: mods -- AI_CheckNearArrow is hookable
inline int32_t AI_CheckNearArrow(uint32_t* outPos, uint8_t* checkPos, uint8_t* work) {
    AOM_MOD_HOOK(AI_CheckNearArrow, outPos, checkPos, work);
    return static_cast<int32_t>(
        chkNearStickArrow(reinterpret_cast<const AnimalSurpriseArrow*>(work)->surprisedArea, outPos, checkPos));
}

}  // namespace gamecore
