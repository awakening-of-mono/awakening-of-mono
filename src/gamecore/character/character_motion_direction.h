#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../player/player_start.h"  // importedRecordField
#include "../../manager/character/character_class_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
inline void estimateAttainPos2(uint8_t* structPtr, uint8_t* result, float time);
}  // namespace gamecore
namespace manager {
std::int32_t GetCollisionDBAttributeAdr(const std::uint8_t* collResult);
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

// Exact port of analyzeCharacterMotionDirection (RETAIL GAMECORE 0x40209B68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EA750 -- the reference object's flag word is +0xA8 (preview +0xA0)
// UPGRADED: mods -- analyzeCharacterMotionDirection is hookable
inline void analyzeCharacterMotionDirection(::gamecore::HorseTmpWork* tmp) {
    AOM_MOD_HOOK(analyzeCharacterMotionDirection, tmp);
    using namespace vu0;

    // Phase 1: zero flag and identity output
    tmp->hasAttainDir = 0;
    store(tmp->attainDir, VF00);

    // Phase 2: transform lookup vector and compute length
    const ::manager::LayoutClass* const lookupBase = tmp->base.layoutClass.get();

    vec4f lookupVec = load(lookupBase->velocity);
    vec4f matRow0 = load(tmp->base.invRotMatrix[0]);
    vec4f matRow1 = load(tmp->base.invRotMatrix[1]);
    vec4f matRow2 = load(tmp->base.invRotMatrix[2]);
    vec4f matRow3 = load(tmp->base.invRotMatrix[3]);

    vec4f transformed = mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, lookupVec);
    // original: sqc2 vf10 to sp+48, sw zero at sp+52 (clears y), lqc2 vf7, vmul.xyz,
    //           vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z = dot3 (vf7.w = x²+0+z²),
    //           vsqrt Q, vf7w; cfc2 v0,vc22; mtc1 v0,f0 (at 0x401ea7d4-0x401ea7e0)
    vec4f flat = transformed;  // sw zero,52(sp) clears y; the sum is the vmulabc.w chain over xyz
    flat.y = 0.0f;
    float initialLen = vsqrt(dot3(flat, flat));

    uint8_t* passage0 = tmp->base.passageWork[0].get();
    tmp->speedXZ = initialLen;

    if (tmp->base.passageWork[0].addr == 0) {
        return;
    }

    // Phase 3: compute direction vectors
    vec4f vec1;  // sp+0
    vec4f vec2;  // sp+0x10
    uint8_t* v0_10 = tmp->base.passageWork[1].get();

    if (tmp->base.passageWork[1].addr != 0) {
        // Path A: both +0x0c and +0x10 are non-null
        vec4f targetPos = load(passage0);
        store(tmp->attainPos, targetPos);

        const ::gamecore::UserPathWork* const refBase = tmp->base.pathWork.get();
        vec4f refVec = load(refBase->passageStartPos);

        vec1 = vsub(load(tmp->attainPos), refVec);
        vec2 = vsub(load(v0_10), load(passage0));
    } else {
        // Path B: +0x10 is null, try calcAttainPosForAttainRange
        uint8_t buf1[16];  // a1 = sp+0x60
        uint8_t buf2[16];  // a2 = sp+0x40
        uint8_t buf3[16];  // a3 = sp+0x50

        int32_t result = static_cast<int32_t>(
            ::calcAttainPosForAttainRange(reinterpret_cast<int32_t*>(tmp), buf1, buf2, buf3, passage0, 0, 0));

        if (result != 0) {
            tmp->hasAttainDir = 1;
            store(tmp->attainDir, load(buf3));
            store(tmp->attainPos, load(buf2));
        } else {
            store(tmp->attainPos, load(passage0));

            const ::gamecore::UserPathWork* const refBase2 = tmp->base.pathWork.get();
            store(tmp->attainDir, load(refBase2->attainDir));
            tmp->hasAttainDir = static_cast<uint32_t>(refBase2->attainDirOn);
        }

        const float* targetPtr = tmp->base.layoutClass->posPtr.get();
        vec4f inputVec = load(tmp->attainPos);
        vec4f targetVec = load(targetPtr);

        vec1 = vsub(inputVec, targetVec);
        vec2 = vec1;
    }

    // Phase 4: normalize both vectors, add, and normalize sum
    vec1.w = 1.0f;
    vec2.w = 1.0f;

    vec4f norm1 = normalize3(vec1);
    vec4f norm2 = normalize3(vec2);

    vec4f sumVec = vadd(norm1, norm2);
    sumVec.w = 1.0f;
    vec4f normSum = normalize3(sumVec);

    // Phase 5: transform all vectors through the matrix
    float* v1_out = tmp->localBisectDir;
    float* s0_out = tmp->localTargetDir;
    float* s1_out = tmp->localPathDir;
    float* s3_out = tmp->localAttainPos;
    float* s2_out = tmp->localSelfPos;

    // mat4 * normalized_sum → s4+0xe0
    store(v1_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, normSum));

    // mat4 * normalized_vec1 → s4+0xd0
    store(s0_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm1));

    // mat4 * normalized_vec2 → s4+0xf0
    store(s1_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm2));

    // mat4 * input_vector (from s4+0x120) → s4+0x100
    vec4f inputVec120 = load(tmp->attainPos);
    store(s3_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, inputVec120));

    // mat4 * target_vector (from *(*(s4+0x18)+0x134)) → s4+0x110
    const float* targetPtr2 = tmp->base.layoutClass->posPtr.get();
    vec4f targetVec2 = load(targetPtr2);
    store(s2_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, targetVec2));

    // Zero y components: sw zero at offsets +0xe4, +0xd4, +0xf4 (offset 4 within each vec)
    tmp->localBisectDir[1] = 0.0f;
    tmp->localTargetDir[1] = 0.0f;
    tmp->localPathDir[1] = 0.0f;

    // Phase 6: normalize the three transformed direction vectors in XZ plane (y=0)
    vec4f matSum = normalize3(load(v1_out));
    store(v1_out, matSum);

    vec4f matFirst = normalize3(load(s0_out));
    store(s0_out, matFirst);

    vec4f matSecond = normalize3(load(s1_out));
    store(s1_out, matSecond);

    // Phase 7.  f12 (the FIRST argument) is the X lane and f13 the Z lane at every call,
    // so the heading is atan2(x, z), not the math-convention atan2(z, x).
    float angleSum = ::kernel::iosGetATan2fExact(matSum.x, matSum.z);
    float angleFirst = ::kernel::iosGetATan2fExact(matFirst.x, matFirst.z);
    float angleSecond = ::kernel::iosGetATan2fExact(matSecond.x, matSecond.z);

    tmp->targetDirAngle = angleFirst;
    tmp->pathDirAngle = angleSecond;
    tmp->bisectTurnAngle = angleSum - angleFirst;

    // Phase 8: compute XZ-plane distance between mat*target and mat*input
    vec4f matTarget = load(s2_out);
    vec4f matInput = load(s3_out);
    vec4f diff = vsub(matTarget, matInput);
    diff = vmul(diff, diff);  // vmul.xz, then vaddbc.x.z
    float xzDist = vsqrt(vaddbc_z(diff, diff).x);
    tmp->attainDist = xzDist;
}

// Exact port of characterMotionDirectionDuplicate (RETAIL GAMECORE 0x4020B978)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EC2E8 -- the reference object's flag word is +0xA8 (preview +0xA0)
// UPGRADED: mods -- characterMotionDirectionDuplicate is hookable
//   Byte-identical duplicate of analyzeCharacterMotionDirection at a different address.
//   Same algorithm: mat4*vec4 x5, normalize3 x6, atan2 x3, XZ distance.
//   ~40 COP2 ops, 1 external call (calcAttainPosForAttainRange), 3 atan2 calls.
inline void characterMotionDirectionDuplicate(::gamecore::HumanTmpWork* tmp) {
    AOM_MOD_HOOK(characterMotionDirectionDuplicate, tmp);
    using namespace vu0;

    tmp->hasAttainDir = 0;
    store(tmp->attainDir, VF00);

    const ::manager::LayoutClass* const lookupBase = tmp->base.layoutClass.get();

    vec4f lookupVec = load(lookupBase->velocity);
    vec4f matRow0 = load(tmp->base.invRotMatrix[0]);
    vec4f matRow1 = load(tmp->base.invRotMatrix[1]);
    vec4f matRow2 = load(tmp->base.invRotMatrix[2]);
    vec4f matRow3 = load(tmp->base.invRotMatrix[3]);

    vec4f transformed = mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, lookupVec);
    vec4f flat = transformed;  // sw zero,52(sp) clears y; the sum is the vmulabc.w chain over xyz
    flat.y = 0.0f;
    float initialLen = vsqrt(dot3(flat, flat));

    uint8_t* passage0 = tmp->base.passageWork[0].get();
    tmp->speedXZ = initialLen;

    if (tmp->base.passageWork[0].addr == 0) {
        return;
    }

    vec4f vec1;
    vec4f vec2;
    uint8_t* v0_10 = tmp->base.passageWork[1].get();

    if (tmp->base.passageWork[1].addr != 0) {
        vec4f targetPos = load(passage0);
        store(tmp->attainPos, targetPos);

        const ::gamecore::UserPathWork* const refBase = tmp->base.pathWork.get();
        vec4f refVec = load(refBase->passageStartPos);

        vec1 = vsub(load(tmp->attainPos), refVec);
        vec2 = vsub(load(v0_10), load(passage0));
    } else {
        uint8_t buf1[16];
        uint8_t buf2[16];
        uint8_t buf3[16];

        int32_t result = static_cast<int32_t>(
            ::calcAttainPosForAttainRange(reinterpret_cast<int32_t*>(tmp), buf1, buf2, buf3, passage0, 0, 0));

        if (result != 0) {
            tmp->hasAttainDir = 1;
            store(tmp->attainDir, load(buf3));
            store(tmp->attainPos, load(buf2));
        } else {
            store(tmp->attainPos, load(passage0));

            const ::gamecore::UserPathWork* const refBase2 = tmp->base.pathWork.get();
            store(tmp->attainDir, load(refBase2->attainDir));
            tmp->hasAttainDir = static_cast<uint32_t>(refBase2->attainDirOn);
        }

        const float* targetPtr = tmp->base.layoutClass->posPtr.get();
        vec4f inputVec = load(tmp->attainPos);
        vec4f targetVec = load(targetPtr);

        vec1 = vsub(inputVec, targetVec);
        vec2 = vec1;
    }

    vec1.w = 1.0f;
    vec2.w = 1.0f;

    vec4f norm1 = normalize3(vec1);
    vec4f norm2 = normalize3(vec2);

    vec4f sumVec = vadd(norm1, norm2);
    sumVec.w = 1.0f;
    vec4f normSum = normalize3(sumVec);

    float* v1_out = tmp->localBisectDir;
    float* s0_out = tmp->localTargetDir;
    float* s1_out = tmp->localPathDir;
    float* s3_out = tmp->localAttainPos;
    float* s2_out = tmp->localSelfPos;

    store(v1_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, normSum));
    store(s0_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm1));
    store(s1_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, norm2));
    store(s3_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, load(tmp->attainPos)));

    const float* targetPtr2 = tmp->base.layoutClass->posPtr.get();
    store(s2_out, mat4_mul_vec4(matRow0, matRow1, matRow2, matRow3, load(targetPtr2)));

    tmp->localBisectDir[1] = 0.0f;
    tmp->localTargetDir[1] = 0.0f;
    tmp->localPathDir[1] = 0.0f;

    vec4f matSum = normalize3(load(v1_out));
    store(v1_out, matSum);

    vec4f matFirst = normalize3(load(s0_out));
    store(s0_out, matFirst);

    vec4f matSecond = normalize3(load(s1_out));
    store(s1_out, matSecond);

    float angleSum = ::kernel::iosGetATan2fExact(matSum.x, matSum.z);
    float angleFirst = ::kernel::iosGetATan2fExact(matFirst.x, matFirst.z);
    float angleSecond = ::kernel::iosGetATan2fExact(matSecond.x, matSecond.z);

    tmp->targetDirAngle = angleFirst;
    tmp->pathDirAngle = angleSecond;
    tmp->bisectTurnAngle = angleSum - angleFirst;

    vec4f matTarget = load(s2_out);
    vec4f matInput = load(s3_out);
    vec4f diff = vsub(matTarget, matInput);
    diff = vmul(diff, diff);  // vmul.xz, then vaddbc.x.z
    tmp->attainDist = vsqrt(vaddbc_z(diff, diff).x);
}

// Exact port of isJumpEdgeAttr (RETAIL GAMECORE 0x4020B510)
// Name invented: not in the binary
// UPGRADED: mods -- isJumpEdgeAttr is hookable
// The collision filter updateMovementSteering hands ClipCollisionDirectCallBack.
extern "C" inline std::int64_t isJumpEdgeAttr(std::int32_t* entry, std::int32_t a1) {
    AOM_MOD_HOOK(isJumpEdgeAttr, entry, a1);
    const std::uint64_t attr = *::kernel::ps2mem::ps2ptr<const std::uint64_t>(static_cast<std::uint32_t>(
        ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry))));
    return (attr & (::manager::kCollisionAttrPath | ::manager::kCollisionAttrActionMask)) ==
                   (::manager::kCollisionAttrPath | ::manager::kCollisionActHorseJump)
               ? 1
               : 0;
}

// Exact port of updateMovementSteering (RETAIL GAMECORE 0x40209F60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EAB48 -- chkAttainExecLayout joins the stop test; the jump probe is ClipCollisionDirectCallBack with isJumpEdgeAttr and raises SCRDash under 60 degrees within 5 units, then SCRJump, and latches the surface normal (+0xC0/+0xD0) that steers while the motion stays; horse ctrl work and character class offsets
// UPGRADED: mods -- updateMovementSteering is hookable
inline void updateMovementSteering(uint32_t attainFlag, uint32_t horseTmpAddr, uint8_t* targetPos, uint8_t* targetDir,
                                   uint32_t a2, uint32_t lockedFlag) {
    AOM_MOD_HOOK(updateMovementSteering, attainFlag, horseTmpAddr, targetPos, targetDir, a2, lockedFlag);
    using namespace vu0;
    using ::gamecore::player_start_re::importedRecordField;

    // The frame is in the low-4GB arena: sp+112 (the collision result) is handed on as a 32-bit word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(352, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_stack);
    float* const goalPos = reinterpret_cast<float*>(sp + 0x10);
    std::uint8_t* const goalDir = sp + 0x20;
    float* const toGoalDir = reinterpret_cast<float*>(sp + 0x30);
    float* const probeStep = reinterpret_cast<float*>(sp + 0x40);
    float* const bisectDir = reinterpret_cast<float*>(sp + 0x50);
    std::uint8_t* const estimatedPos = sp + 0x60;
    std::uint8_t* const clipRecord = sp + 0x70;
    float* const hitPos = reinterpret_cast<float*>(sp + 0xb0);
    float& stopMagnitude = *reinterpret_cast<float*>(sp + 0xc0);
    float& stopRatio = *reinterpret_cast<float*>(sp + 0xc4);
    float& wallStopMagnitude = *reinterpret_cast<float*>(sp + 0xc8);
    int32_t& spCC = *reinterpret_cast<int32_t*>(sp + 0xcc);
    int32_t& spD0 = *reinterpret_cast<int32_t*>(sp + 0xd0);
    int32_t& spD4 = *reinterpret_cast<int32_t*>(sp + 0xd4);

    using ::kernel::ps2mem::ps2ptr;
    using ::gamecore::HorseLimitModeDef;
    ::gamecore::HorseTmpWork* const tmp = ps2ptr<::gamecore::HorseTmpWork>(horseTmpAddr);
    uint8_t* const tmpBytes = reinterpret_cast<uint8_t*>(tmp);
    const uint32_t isAttain = attainFlag;
    bool stopped = false;
    const auto dot3s = [](const vec4f& a,
                          const vec4f& b) {  // vaddbc.x.w vf7 = 1; vaddabc.x.x; vmaddabc.x.y; vmaddbc.x.z
        const vec4f p = vmul(a, b);
        return detail_vu0::vuAdd(detail_vu0::vuAdd(detail_vu0::vuAdd(VF00.x, p.x), p.y), p.z);
    };
    const auto obj = [tmp]() { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(tmp->base.object.addr)); };
    const auto setCtrl = [&](const char* def) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            obj(), importedRecordField(def, offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    };

    spD0 = static_cast<int32_t>(lockedFlag);
    spCC = static_cast<int32_t>(a2);
    uint8_t* const pos = reinterpret_cast<uint8_t*>(tmp->localSelfPos);
    uint8_t* const pathWork = ps2ptr<uint8_t>(tmp->base.pathWork.addr);
    spD4 = 0;
    ::gamecore::HorseCtrlWork* const horseCtrl = tmp->horseCtrlWork.get();

    float f20, speedToThreshold, speedGradient, goalAngle, turnTime;
    {
        store(toGoalDir, vsub(load(targetPos), load(pos)));
        *reinterpret_cast<int32_t*>(&toGoalDir[1]) = 0;
        const float len = vsqrt(dot3(load(toGoalDir), load(toGoalDir)));
        store(toGoalDir, normalize3(load(toGoalDir)));
        const float d1 = dot3s(load(toGoalDir), load(targetDir));
        store(bisectDir, vadd(load(toGoalDir), load(targetDir)));
        *reinterpret_cast<int32_t*>(&bisectDir[1]) = 0;
        store(bisectDir, normalize3(load(bisectDir)));
        const float d2 = dot3s(load(bisectDir), load(targetDir));
        const float k = -::vu0::ps2_div(::vu0::ps2_fmul(len, d1), d2);
        store(probeStep, vmulbc_xyz_x(load(bisectDir), qmtc2(k)));
    }
    uint8_t* const s4 = goalDir;
    {
        std::memcpy(goalPos, targetPos, 16);
        store(s4, vsub(load(goalPos), load(pos)));
        *reinterpret_cast<int32_t*>(goalDir + 0x4) = 0;
        f20 = vsqrt(dot3(load(s4), load(s4)));
        store(s4, normalize3(load(s4)));
        const float ang =
            ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(goalDir), *reinterpret_cast<float*>(goalDir + 0x8));
        goalAngle =
            ::gamecore::adjustCurveAngleForCollision(tmpBytes, ang, __builtin_bit_cast(float, 0x3FC90FDAu), 2.0f);
    }
    store(horseCtrl->lastPassagePos,
          mat4_mul_vec4(load(tmp->base.rotMatrix[0]), load(tmp->base.rotMatrix[1]), load(tmp->base.rotMatrix[2]),
                        load(tmp->base.rotMatrix[3]), load(goalPos)));
    f20 = ::vu0::ps2_div(f20, horseCtrl->interpSpeed);
    horseCtrl->prevSteerAngle = goalAngle;

    if (isAttain == 0 && horseCtrl->approachLocked == 0) {
        spD4 = 1;
    } else {
        const float tt = ::gamecore::calcTurnTime2(tmpBytes, goalAngle);
        if (tt <= f20 &&
            std::fabs(goalAngle) <= ::vu0::ps2_fmul(::vu0::ps2_fmul(tmp->base.motionRotationLimit, 0.5f), f20))
            spD4 = 1;
    }

    if (isAttain != 0 && tmp->base.pathWork->attainMode == 0) {
        stopRatio = 0.0f;
        stopMagnitude = 0.0f;
        const uint32_t stopKey =
            importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit));
        const int32_t stopMotionId = ::gamecore::analyzeMotionPropertyFromKey2(
            static_cast<int>(horseTmpAddr), reinterpret_cast<void*>(static_cast<uintptr_t>(stopKey)), &stopMagnitude,
            &stopRatio, nullptr);
        if (stopMotionId != 0) {
            ::gamecore::estimateAttainPos2(tmpBytes, estimatedPos, stopRatio);
            const int32_t rad =
                ::chkAttainExecOffsetRadius(::vu0::ps2_fmul(stopMagnitude, 0.75f), pathWork, estimatedPos,
                                            reinterpret_cast<const ::manager::CharacterClass*>(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.layoutClass.addr)),
                                            reinterpret_cast<const ::manager::CharacterClass*>(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.characterClass.addr)));
            const int32_t lay =
                ::chkAttainExecLayout(pathWork, tmp->base.passageWork[0].get(),
                                      reinterpret_cast<const ::manager::LayoutClass*>(
                                          ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.layoutClass.addr)),
                                      reinterpret_cast<const ::manager::CharacterClass*>(
                                          ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.characterClass.addr)));
            if (rad == ::gamecore::kAttainExecInside || rad == ::gamecore::kAttainExecFacingAway ||
                lay == ::gamecore::kAttainExecInside || lay == ::gamecore::kAttainExecFacingAway)
                stopped = true;
            if (stopped) {
                horseCtrl->stopMotion = static_cast<uint32_t>(stopMotionId);
                ::manager::CharaCtrlSetScriptCtrlStatus(obj(), stopKey);
            } else if (static_cast<int32_t>(horseCtrl->stopMotion) == stopMotionId) {
                stopped = true;
                setCtrl("ScriptCtrlDef_SCRStop");
            }
        } else if (static_cast<int32_t>(*tmp->base.animationClass.get()) ==
                   static_cast<int32_t>(horseCtrl->stopMotion)) {
            stopped = true;
            setCtrl("ScriptCtrlDef_SCRStop");
        }
    }

    {
        uint8_t* const hitBuf = clipRecord;
        const int32_t clip = static_cast<int32_t>(::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(hitBuf), tmp->base.layoutClass->posPtr.get(), tmp->attainPos,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseColiGroup)), nullptr, nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&isJumpEdgeAttr), nullptr));
        if (clip != 0) {
            // fptodp / dpcmp against the .data double 0x3FF0C15236000000 (60 degrees).
            if (static_cast<double>(std::fabs(goalAngle)) < __builtin_bit_cast(double, 0x3FF0C15236000000ULL)) {
                const vec4f d = vsub(load(tmp->base.layoutClass->posPtr.get()), load(hitPos));
                const float xz = vsqrt(detail_vu0::vuAdd(detail_vu0::vuMul(d.x, d.x), detail_vu0::vuMul(d.z, d.z)));
                if (xz < 5.0f)
                    setCtrl("ScriptCtrlDef_SCRDash");
            }
            setCtrl("ScriptCtrlDef_SCRJump");
            const float* const plane =
                ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(hitBuf));
            std::memcpy(horseCtrl->latchedSurfaceNormal, plane, 16);
            store(horseCtrl->latchedSurfaceNormal, vmulbc_xyz_x(load(horseCtrl->latchedSurfaceNormal), qmtc2(-1.0f)));
            horseCtrl->surfaceNormalLatched = 1;
        } else {
            wallStopMagnitude = 0.0f;
            const int32_t wallStopMotion = ::gamecore::analyzeMotionPropertyFromKey2(
                static_cast<int>(horseTmpAddr),
                reinterpret_cast<void*>(static_cast<uintptr_t>(
                    importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)))),
                &wallStopMagnitude, nullptr, nullptr);
            bool viaTail = true;
            if (horseCtrl->wallStop != 0 && wallStopMotion != 0) {
                const uint32_t mode = tmp->base.characterClass->controlMode;
                if (horseCtrl->wallStopMode0 == mode || horseCtrl->wallStopMode1 == mode) {
                    viaTail = false;
                    const uint64_t r1 = ::callCollisionEstimation(
                        tmpBytes, isAttain, nullptr, nullptr,
                        ::vu0::ps2_fmul(wallStopMagnitude, __builtin_bit_cast(float, 0x3FA66666u)),
                        horseCtrl->stopEstimateAngle);
                    const int64_t r = static_cast<int64_t>(r1);
                    bool stop = (r == 1);
                    if (!stop && r > 0 && r < 4)
                        stop = ::callCollisionEstimation(tmpBytes, isAttain, nullptr, nullptr,
                                                         ::vu0::ps2_fmul(wallStopMagnitude, 0.5f),
                                                         horseCtrl->stopEstimateAngle) != 0;
                    if (stop) {
                        stopped = true;
                        setCtrl("ScriptCtrlDef_SCRStop");
                    }
                }
            }
            if (viaTail &&
                ::callCollisionEstimation(tmpBytes, isAttain, nullptr, nullptr,
                                          ::vu0::ps2_fmul(horseCtrl->moveEstimateTime, horseCtrl->interpSpeed),
                                          horseCtrl->moveEstimateAngle) != 0)
                spD4 = 0;
        }
    }

    // The latched surface normal steers while the motion it was latched for (+0xB0) plays.
    if (horseCtrl->surfaceNormalMotion != *tmp->base.animationClass.get()) {
        horseCtrl->surfaceNormalLatched = 0;
    } else if (horseCtrl->surfaceNormalLatched == 0) {
        horseCtrl->surfaceNormalLatched = 0;
    } else {
        store(s4, mat4_mul_vec4(load(tmp->base.invRotMatrix[0]), load(tmp->base.invRotMatrix[1]),
                                load(tmp->base.invRotMatrix[2]), load(tmp->base.invRotMatrix[3]),
                                load(horseCtrl->latchedSurfaceNormal)));
        *reinterpret_cast<int32_t*>(goalDir + 0x4) = 0;
        store(s4, normalize3(load(s4)));
        goalAngle =
            ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(goalDir), *reinterpret_cast<float*>(goalDir + 0x8));
    }

    if (!stopped) {
        turnTime = ::gamecore::calcTurnTime2(tmpBytes, goalAngle);
        {
            const ::manager::CharacterClass* const cc = tmp->base.characterClass.get();
            if (horseCtrl->limitMode == 2 &&
                cc->motionMaximumSpeed < ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode2Def)->motionMaxSpeed) {
                spCC = 0;
                spD4 = 1;
                setCtrl("ScriptCtrlDef_SCRHorseShiftUp");
            }
        }
        if (!(spCC == 0 && spD4 != 0)) {
            {
                const ::manager::CharacterClass* const cc = tmp->base.characterClass.get();
                const int32_t body = horseCtrl->limitMode;
                const float maxSpeed = cc->motionMaximumSpeed;
                speedGradient =
                    ::vu0::ps2_div(::vu0::ps2_fsub(cc->motionMinimumSpeed, maxSpeed), cc->variablePlaybackGradient);
                f20 = 1.0f;
                float f12 = 0.0f, downGradient = 0.0f, deltaTime = 0.0f;
                // The three ends of the decision: L_down's ratio, L_zero, or f20 as it stands (L_slow).
                enum class Slow { down, zero, keep };
                const Slow how = [&]() {
                    if (body != 0) {
                        const HorseLimitModeDef* sel = ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode1Def.addr);
                        if (body == 2)
                            sel = ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode2Def);
                        else if (body == 3)
                            sel = ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode3Def.addr);
                        f12 = sel->speedLimit;
                        const float curSpeed = tmp->base.motionSpeed;
                        if (!(f12 < curSpeed))
                            return Slow::zero;
                        deltaTime = tmp->base.deltaTime;
                        f12 = ::vu0::ps2_fsub(curSpeed, f12);
                        if (!(-::vu0::ps2_fmul(speedGradient, deltaTime) <= f12))
                            return Slow::zero;
                        downGradient = speedGradient;
                    } else {
                        deltaTime = tmp->base.deltaTime;
                        if (ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode3Def.addr)->motionMaxSpeed == maxSpeed &&
                            cc->speedAtMinThreshold < tmp->base.motionSpeed &&
                            ::vu0::ps2_fsub(tmp->base.motionSpeed, cc->speedAtMinThreshold) <=
                                -::vu0::ps2_fmul(speedGradient, deltaTime)) {
                            if (::gamecore::horseCtrlIsNearTarget(tmpBytes, isAttain) != 0) {
                                downGradient = speedGradient;
                                f12 = ::vu0::ps2_fsub(tmp->base.motionSpeed,
                                                      tmp->base.characterClass->speedAtMinThreshold);
                                deltaTime = tmp->base.deltaTime;
                                return Slow::down;
                            }
                            deltaTime = tmp->base.deltaTime;
                        }
                        {
                            const ::manager::AnimationClass* const a1r =
                                ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                            const float speedDrop = ::vu0::ps2_fmul(speedGradient, deltaTime);
                            const float animSpeed = a1r->motionSpeed;
                            const float cur = ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode1Def.addr)->speedLimit;
                            if (!(cur < ::vu0::ps2_fadd(animSpeed, speedDrop)))
                                return Slow::keep;
                            if (ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode3Def.addr)->motionMaxSpeed ==
                                cc->motionMaximumSpeed) {
                                speedToThreshold = ::vu0::ps2_fsub(cc->speedAtMinThreshold, animSpeed);
                                const float q = ::vu0::ps2_div(speedToThreshold, speedGradient);
                                if (!(speedToThreshold < 0.0f))
                                    return Slow::keep;
                                if (!(::vu0::ps2_fadd(q, 0.25f) < turnTime))
                                    return Slow::keep;
                                f20 = a1r->animationFrame;
                                float r = static_cast<float>(::manager::GetMotionResourceFrames(
                                    static_cast<int32_t>(a1r->curAnimation.addr) + 0x50));
                                const ::manager::AnimationClass* const anim2 =
                                    ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                                r = ::vu0::ps2_div(
                                    ::vu0::ps2_fmul(::vu0::ps2_fsub(r, f20), anim2->invMotionStretchRatio),
                                    static_cast<float>(anim2->curAnimation->frameRate));
                                f20 = ::vu0::ps2_div(::vu0::ps2_div(speedToThreshold, r), speedGradient);
                                if (f20 < 1.0f)
                                    f20 = 1.0f;
                                return Slow::keep;
                            }
                            f12 = cc->motionMinimumSpeed;
                            if (cur != f12)
                                return Slow::keep;
                            const float curSpeed = tmp->base.motionSpeed;
                            if (!(f12 < curSpeed))
                                return Slow::zero;
                            f12 = ::vu0::ps2_fsub(curSpeed, f12);
                            if (!(f12 <= -speedDrop))
                                return Slow::zero;
                            downGradient = speedGradient;
                        }
                    }
                    return Slow::down;
                }();
                if (how == Slow::down)
                    f20 = ::gamecore::calcDownSpeedRatio(f12, downGradient, deltaTime);
                else if (how == Slow::zero)
                    f20 = 0.0f;
            }
            if (0.0f < f20) {
                tmp->base.characterClass->variablePlaybackRate = f20;
                setCtrl("ScriptCtrlDef_SCRSlowDown");
            }

        } else {
            if (spD0 == 0) {
                if (!(!(tmp->base.motionSpeed <= horseCtrl->allowMaxSpeed))) {
                    {
                        const ::manager::CharacterClass* const cc = tmp->base.characterClass.get();
                        const float f1a = cc->motionMaximumSpeed;
                        if (ps2ptr<HorseLimitModeDef>(horseCtrl->limitMode3Def.addr)->motionMaxSpeed != f1a) {
                            const ::manager::AnimationClass* const anim =
                                ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                            speedGradient = ::vu0::ps2_div(::vu0::ps2_fsub(f1a, cc->motionMinimumSpeed),
                                                           cc->variablePlaybackAccelGradient);
                            speedToThreshold = ::vu0::ps2_fsub(cc->speedAtMaxThreshold, anim->motionSpeed);
                            if (0.0f < speedToThreshold &&
                                ::vu0::ps2_fadd(::vu0::ps2_div(speedToThreshold, speedGradient), 2.0f) <
                                    ::vu0::ps2_fsub(f20, turnTime)) {
                                f20 = anim->animationFrame;
                                float r = static_cast<float>(::manager::GetMotionResourceFrames(
                                    static_cast<int32_t>(anim->curAnimation.addr) + 0x50));
                                const ::manager::AnimationClass* const anim2 =
                                    ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                                r = ::vu0::ps2_div(
                                    ::vu0::ps2_fmul(::vu0::ps2_fsub(r, f20), anim2->invMotionStretchRatio),
                                    static_cast<float>(anim2->curAnimation->frameRate));
                                r = ::vu0::ps2_div(::vu0::ps2_div(speedToThreshold, r), speedGradient);
                                if (1.0f < r)
                                    tmp->base.characterClass->variablePlaybackRate = r;
                            }
                        }
                    }
                    ::checkArcAngleAccel(tmpBytes, static_cast<int32_t>(isAttain));
                    {
                        // .data 0x40233D44 holds 0x7FFFFFFF, max-finite on the R5900 (a NaN on the host).
                        const float f2a = horseCtrl->timeSincePeak;
                        if (detail_vu0::flushIn(f2a) != detail_vu0::flushIn(movementSteeringNoHeading()))
                            horseCtrl->timeSincePeak =
                                ::vu0::ps2_fadd(f2a, ::vu0::ps2_fmul(tmp->base.characterClass->variablePlaybackGradient,
                                                                     gcGlobal()->animeDelta));
                    }
                }
            }
        }
    }
    // UNRECOVERABLE: calcProgRotRatioForMove2 takes its object in a0 and its angle in f12. PS2 EABI
    // draws GPR and FP argument registers from independent pools, so `(uint8_t*, float)` and
    // `(float, void*)` compile to byte-identical PS2 code and the binary cannot order them. CHOICE: the
    // canonical body's `(float angle, void* moveObj)` (locomotion/calc_prog_rot_ratio.h) --
    // tie-breaker, it is the only spelling in this tree that HAS a definition.
    f20 = ::gamecore::calcProgRotRatioForMove2(goalAngle, tmpBytes);
    if (f20 == 0.0f)
        return;
    {
        const float small = __builtin_bit_cast(float, 0x3D56774Fu);
        if (small < goalAngle) {
            setCtrl("ScriptCtrlDef_SCRGoR");
            ::gamecore::SCRCharaTurnDirectInput(static_cast<uint8_t*>(obj()), f20);
        } else if (goalAngle < -small) {
            setCtrl("ScriptCtrlDef_SCRGoL");
            ::gamecore::SCRCharaTurnDirectInput(static_cast<uint8_t*>(obj()), -f20);
        }
    }
    if (tmp->base.characterClass->controlMode != horseCtrl->fastTurnMode)
        return;
    {
        const float large = __builtin_bit_cast(float, 0x3F060A91u);
        if (large < goalAngle)
            setCtrl("ScriptCtrlDef_SCRFastR");
        else if (goalAngle < -large)
            setCtrl("ScriptCtrlDef_SCRFastL");
    }
}

// Exact port of characterAnglePursuit (RETAIL GAMECORE 0x4020BD70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EC6E0 -- character class +0x72C, angle limits 0x4032B8C2 (1 ulp higher)
// UPGRADED: mods -- characterAnglePursuit is hookable
inline void characterAnglePursuit(uint8_t* targetPos, uint8_t* targetDir, int32_t skipCtrlFlags, int32_t attainFlag,
                                  ::gamecore::HumanTmpWork* tmp) {
    AOM_MOD_HOOK(characterAnglePursuit, targetPos, targetDir, skipCtrlFlags, attainFlag, tmp);
    using namespace vu0;

    uint8_t* tmpBytes = reinterpret_cast<uint8_t*>(tmp);
    int32_t isAttain = attainFlag;
    int32_t skipFlags = skipCtrlFlags;
    bool stopped = false;
    uint8_t* pathWork = ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.pathWork.addr);

    // === VU0 Block 1: diff1 = a0 - s0+272, length, normalize ===
    vec4f targetPosVec = load(targetPos);
    vec4f posVec = load(tmp->localSelfPos);
    vec4f diff1 = vsub(targetPosVec, posVec);
    diff1.w = 0.0f;
    float len1 = ::vu0::ps2_sqrt(dot3(diff1, diff1));

    vec4f normDiff1 = normalize3(diff1);

    // === VU0 Block 2: dot1 = dot3(normDiff1, a1Vec) ===
    vec4f targetDirVec = load(targetDir);
    float dot1 = dot3(normDiff1, targetDirVec);

    // === VU0 Block 3: sum = normDiff1 + a1Vec, normalize, dot2 ===
    vec4f sumVec = vadd(normDiff1, targetDirVec);
    vec4f normSum = normalize3(sumVec);
    float dot2 = dot3(normSum, targetDirVec);

    // === Scalar: projection correction (0x401ec7fc-0x401ec810) ===
    float probeScale = len1 * dot1;
    probeScale = ::vu0::ps2_div(probeScale, dot2);
    probeScale = -probeScale;

    // === VU0 Block 4: scale normSum by projection scalar (stored to sp+48, unused) ===
    vec4f scaled = normSum;
    scaled.x *= probeScale;
    scaled.y *= probeScale;
    scaled.z *= probeScale;

    // === VU0 Block 5: diff2 = a0 - s0+272, length, normalize, atan2 ===
    vec4f diff2 = vsub(targetPosVec, posVec);
    diff2.w = 0.0f;
    vec4f normDiff2 = normalize3(diff2);
    float goalAngle = ::kernel::iosGetATan2fExact(normDiff2.x, normDiff2.z);

    // === Combo/collision check (0x401ec89c-0x401ec8e0) ===
    if (isAttain != 0) {
        if (tmp->base.pathWork->attainMode == 0) {
            int32_t result = chkAttainExecLayout(
                pathWork, tmp->base.passageWork[0].get(),
                ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr));
            if (result == ::gamecore::kAttainExecInside) {
                stopped = true;
                // 401ec8c8/d0 R_MIPS_HI16/LO16 sym#151 'ScriptCtrlDef_SCRStop'
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
                    ::gamecore::player_start_re::importedRecordField(
                        "ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 401ec8d8
            }
        }
    }

    if (!stopped && skipFlags == 0) {
        ::gamecore::setHumanCtrlScriptFlags(tmpBytes);  // 401ec8f0
    }

    // === Angle clamping (0x401ec8f8-0x401ec97c) ===
    float turnAngle = goalAngle;
    // 0x4032b8c1 ≈ 2.792, 0xc032b8c1 ≈ -2.792
    // 0xc0490fda ≈ -3.1416, 0x40490fda ≈ 3.1416
    union {
        uint32_t u;
        float f;
    } angle_max = {0x4032b8c2u};
    union {
        uint32_t u;
        float f;
    } angle_min = {0xc032b8c2u};
    union {
        uint32_t u;
        float f;
    } neg_pi = {0xc0490fdau};
    union {
        uint32_t u;
        float f;
    } pos_pi = {0x40490fdau};

    if (goalAngle > angle_max.f) {
        ::manager::CharacterClass* charDef =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
        float charFlag = charDef->rotationLimit;
        if (charFlag > 0.0f) {
            turnAngle = neg_pi.f;
        }
    } else if (goalAngle < angle_min.f) {
        ::manager::CharacterClass* charDef =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
        float charFlag = charDef->rotationLimit;
        if (charFlag < 0.0f) {
            turnAngle = pos_pi.f;
        }
    }

    // === Apply angle and handle turn callbacks (0x401ec97c-0x401eca10) ===
    float f21_result = ::gamecore::calcProgRotRatioForMove2(turnAngle, tmpBytes);  // 401ec97c

    if (f21_result == 0.0f) {
        return;
    }

    union {
        uint32_t u;
        float f;
    } turn_thresh_pos = {0x3e0efa34u};  // ~0.139
    union {
        uint32_t u;
        float f;
    } turn_thresh_neg = {0xbe0efa34u};  // ~-0.139

    if (turnAngle > turn_thresh_pos.f) {
        // 401ec9ac R_MIPS_HI16/LO16 'ScriptCtrlDef_SCRGoR'
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            ::gamecore::player_start_re::importedRecordField(
                "ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 401ec9b8
        ::gamecore::SCRCharaTurnDirectInput(::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.object.addr), f21_result);
    } else if (turnAngle < turn_thresh_neg.f) {
        // 401ec9f0 R_MIPS_HI16/LO16 'ScriptCtrlDef_SCRGoL'
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            ::gamecore::player_start_re::importedRecordField(
                "ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 401ec9fc
        ::gamecore::SCRCharaTurnDirectInput(::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.object.addr), -f21_result);
    }
}
