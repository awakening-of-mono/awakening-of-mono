#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"     // kernel::ps2mem::ps2ptr
#include "../../kernel/isys/strhash_resolve.h"  // kernel::xff2sym::resolveExternal / MakeStrHashValue
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"

inline void updateMovementAccelerations(std::uintptr_t work);             // 0x401a41a8, ../ai/small_manager_update.h
inline int32_t compose_rotations(void* obj, float angle1, float angle2);  // 0x401a20a8, ../ai/small_manager_update.h
inline void
updateQuaternionMatrix(::gamecore::NamazuWork* namazu);  // 0x401a22c8, ../character/evaluate_character_action_state.h

namespace gamecore {

// Exact port of checkAngularAlignmentAndDispatch (PREVIEW GAMECORE 0x401A4928)
// Name invented: not in the binary
// UPGRADED: mods -- checkAngularAlignmentAndDispatch is hookable
//   Checks angular alignment via dot product between two vectors,
//   sets collision mode on the object, and calls dispatch functions.
//   a0=s0 = object ptr
inline void checkAngularAlignmentAndDispatch(void* obj) {
    AOM_MOD_HOOK(checkAngularAlignmentAndDispatch, obj);
    using namespace vu0;

    uint8_t* s0 = (uint8_t*)obj;
    ::gamecore::NamazuWork* const s0Obj = reinterpret_cast<::gamecore::NamazuWork*>(s0);

    float hitPlaneY = s0Obj->hitPlane[1];  // 500

    // Check if vector Y component exceeds ±0.7071 threshold (~cos 45°)
    const float THRESH_NEG = -0x1.6a09e20000000p-1;  // 0xBF3504F1
    const float THRESH_POS = 0x1.6a09e20000000p-1;   // 0x3F3504F1

    bool outOfRange;
    if (hitPlaneY < 0.0f) {
        outOfRange = (hitPlaneY < THRESH_NEG);
    } else {
        outOfRange = (hitPlaneY > THRESH_POS);
    }

    bool aligned;
    if (outOfRange) {
        aligned = false;
    } else {
        // Compute dot product between vectors at s0+0x1F0 and s0+0x130
        vec4f vf5 = load(s0Obj->hitPlane);       // 496
        vec4f vf6 = load(s0Obj->forwardDir);     // 304
        vf6 = vmove_xyz(vf6, vmul(vf5, vf6));    // component-wise multiply
        const vec4f one = vaddbc_w(VF00, VF00);  // vaddbc.x.w: .x = 1
        float dotResult = vmaddbc_z(vmaddabc_y(vaddabc_x(VF00, vf6), one, vf6), one, vf6)
                              .x;  // vaddabc.x.x ; vmaddabc.x.y ; vmaddbc.x.z

        if (dotResult < 0.0f) {
            aligned = dotResult < THRESH_NEG;
        } else {
            aligned = dotResult > THRESH_POS;
        }
    }

    // Set primary mode based on dot result and field at s0+0x1C8
    int32_t primaryMode;
    if (aligned) {
        float val_1c8 = s0Obj->localHitVec[2];  // 456
        if (0.0f <= val_1c8) {
            primaryMode = ::gamecore::kNamazuRequestFastR;
        } else {
            primaryMode = ::gamecore::kNamazuRequestFastL;
        }
    } else {
        float val_1c8 = s0Obj->localHitVec[2];  // 456
        if (0.0f <= val_1c8) {
            primaryMode = ::gamecore::kNamazuRequestGoR;
        } else {
            primaryMode = ::gamecore::kNamazuRequestGoL;
        }
    }

    s0Obj->nextMotion = primaryMode;  // 364

    // Set secondary mode based on primary
    int32_t secondaryMode;
    if (primaryMode == ::gamecore::kNamazuRequestGoL)
        secondaryMode = ::gamecore::kNamazuTurnGoL;
    else if (primaryMode == ::gamecore::kNamazuRequestGoR)
        secondaryMode = ::gamecore::kNamazuTurnGoR;
    else if (primaryMode == ::gamecore::kNamazuRequestFastL)
        secondaryMode = ::gamecore::kNamazuTurnFastL;
    else
        secondaryMode = ::gamecore::kNamazuTurnFastR;  // primaryMode == kNamazuRequestFastR

    s0Obj->turnState = secondaryMode;  // 368

    // Call dispatch then tail-call position setter
    ::updateMovementAccelerations(reinterpret_cast<std::uintptr_t>(s0));

    ::gamecore::NamazuEditWorkInitData* ptr_64 = s0Obj->editWorkInitData.get();  // 100
    float f13_val = ptr_64->planeRotAngleVelocity;                               // 92
    ::gamecore::AI_UpdateVelocity(0.0f, f13_val,
                                  &s0Obj->planeRotVel);  // tail call
}

// Exact port of initCollisionTransformData (RETAIL GAMECORE 0x401B8DA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A4CA0 -- no NAMAZU_FALL type; character class offsets
// UPGRADED: mods -- initCollisionTransformData is hookable
inline void initCollisionTransformData(void* obj) {
    AOM_MOD_HOOK(initCollisionTransformData, obj);
    using namespace vu0;

    ::gamecore::NamazuWork* const s3 = reinterpret_cast<::gamecore::NamazuWork*>((uint8_t*)obj);

    const int32_t thisThread = ::kernel::isysGetThisSubThread();

    const int32_t a0_ptr = s3->playerObj;  // 64
    ::manager::LayoutClass* playerLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(a0_ptr)));
    ::manager::LayoutClass* selfLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));
    ::manager::CharacterClass* selfChara =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));

    int32_t hit = AI_PlayerParentFlag(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(thisThread)),
                                      static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0_ptr)));

    if (hit != 0) {
        ::gamecore::NamazuEditWorkInitData* aiParam = s3->editWorkInitData.get();  // 100
        s3->playerParented = 1;                                                    // 756
        s3->motionSpeedBias = aiParam->parentMotAddRatio;                          // 764
        s3->speedFactor = aiParam->parentVelScale;                                 // 760
        s3->accelFactor = aiParam->parentAccelScale;                               // 768
    } else {
        s3->playerParented = 0;
        s3->accelFactor = 1.0f;
        s3->motionSpeedBias = 0.0f;
        s3->speedFactor = 1.0f;
    }

    // Determine collision type based on object field
    const int32_t v0_2 = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* cmpObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(v0_2)));
    uint32_t cmpControlMode = cmpObj->controlMode;

    int32_t collType;
    if (cmpControlMode ==
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_NAMAZU_DEFAULT"))) {
        collType = kNamazuCtrlDefault;
    } else if (cmpControlMode ==
               ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_NAMAZU_MOVE"))) {
        collType = kNamazuCtrlMove;
    } else if (cmpControlMode ==
               ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_NAMAZU_TURN"))) {
        collType = kNamazuCtrlTurn;
    } else {  // 401b8ea0..b4: a2 = 37, `movn a2,a0(33),v1` when the mode is not NAMAZU_DEATH
        collType = ((cmpControlMode ^
                     ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_NAMAZU_DEATH"))) != 0)
                       ? kNamazuCtrlDefault
                       : kNamazuCtrlDeath;
    }
    s3->controlMode = collType;  // 336

    uint8_t* quatSrc = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(selfLayout->quatPtr.addr));  // 316
    vec4f quat = load(quatSrc);
    vec4f axisVec = load(::XUnitVector);

    // 0x401A4DCC..0x401A4E38: the inlined quaternion-matrix rows times XUnitVector.
    vec4f rotResult = quat_matrix_mul(quat, axisVec);

    // Store rotation result at s3+0x130 (304)
    uint8_t* fwdDir = reinterpret_cast<uint8_t*>(&s3->forwardDir[0]);  // 304
    store(fwdDir, rotResult);

    // Copy to s3+0x140 (320)
    uint8_t* fwdDirXZ = reinterpret_cast<uint8_t*>(&s3->forwardDirXZ[0]);  // 320
    store(fwdDirXZ, rotResult);
    s3->forwardDirXZ[1] = 0.0f;  // 0x401A4E4C sw zero,324(s3): .y, not .w

    // Normalize direction at s3+0x140
    vec4f dirVec = load(fwdDirXZ);
    vec4f dirSq = vmul(dirVec, dirVec);  // vmul.xyz vf7,vf5,vf5: .w not read
    vec4f accW = vmulabc_x(VF00, dirSq);
    accW = vmaddabc_y(accW, VF00, dirSq);
    vec4f lenSqVec = vmaddbc_z(accW, VF00, dirSq);
    float invLen = vrsqrt(VF00.w, lenSqVec.w);          // 0x401A4E64 vrsqrt Q,vf0w,vf7w
    dirVec = vmove_xyz(dirVec, vmulq(dirVec, invLen));  // vmulq.xyz
    store(fwdDirXZ, dirVec);

    // s3+0x1B0 (432) = the quaternion with xyz negated
    const vec4f negMask = vsubbc_w(VF00, VF00);                     // 0x401A4E80 vsubbc.x.w: .x = 0 - 1
    vec4f quatNegX = vmulbc_xyz_x(quat, negMask);                   // 0x401A4E84 vmulbc.xyz.x
    uint8_t* s0_off = reinterpret_cast<uint8_t*>(&s3->invQuat[0]);  // 432
    store(s0_off, quatNegX);

    // Call collision helpers
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    const float* s6_134 = reinterpret_cast<const float*>(static_cast<uintptr_t>(playerLayout->posPtr.addr));  // 308
    const float* s4_134 = reinterpret_cast<const float*>(static_cast<uintptr_t>(selfLayout->posPtr.addr));    // 308

    AI_GetSmallAnimalAIParam(&s3->playerAIParam, s6_134, s4_134, reinterpret_cast<const float*>(s0_off),
                             reinterpret_cast<const float*>(fwdDir), reinterpret_cast<const float*>(fwdDirXZ));
    AI_GetSmallAnimalAIParam(&s3->areaAIParam, &s3->layout.pos[0], s4_134, reinterpret_cast<const float*>(s0_off),
                             reinterpret_cast<const float*>(fwdDir), reinterpret_cast<const float*>(fwdDirXZ));

    // Compute length of vector at s6+0x30 and store at s3+0x1A0 (416)
    vec4f s6_vec = load(playerLayout->velocity);
    vec4f s6_sq = vmove_xyz(s6_vec, vmul(s6_vec, s6_vec));
    vec4f acc2 = vmulabc_x(VF00, s6_sq);
    acc2 = vmaddabc_y(acc2, VF00, s6_sq);
    vec4f lenVec = vmaddbc_z(acc2, VF00, s6_sq);
    float len = vsqrt(lenVec.w);  // 0x401A4EE0 vsqrt Q,vf7w
    s3->playerSpeed = len;        // 416

    // Copy fields from s5
    s3->colHit = selfChara->keepColHit;           // 580
    s3->inWater = (int32_t)*&selfChara->waterIn;  // 584
    if (selfChara->waterIn != 0) {
        s3->waterSurfaceY = selfChara->waterSurfaceY;  // 588
    }

    // Tail call
    ::updateQuaternionMatrix(s3);
}

// Exact port of updateEntityPositionWithRotation (RETAIL GAMECORE 0x401B9038)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A4F40 -- character class offsets
// UPGRADED: mods -- updateEntityPositionWithRotation is hookable
//   Entity position update with quaternion rotation, distance-based
//   position containment, Y clamping, and direction alignment.
//   a0=s0 = entity ptr
inline void updateEntityPositionWithRotation(void* obj) {
    AOM_MOD_HOOK(updateEntityPositionWithRotation, obj);
    using namespace vu0;

    uint8_t* s0 = reinterpret_cast<uint8_t*>(obj);
    ::gamecore::NamazuWork* const s0Obj = reinterpret_cast<::gamecore::NamazuWork*>(s0);

    // ── s3 = entity ID ──
    const int32_t thisThread = ::kernel::isysGetThisSubThread();

    // ── Clamp field at 0x264 to min 0.1, call setup ──
    float speedRatio = s0Obj->motionSpeedRatio;
    if (speedRatio < 0.1f)
        speedRatio = 0.1f;
    SCRSetCharaMotionPlaySpeedRatioDirect(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(thisThread)),
                                          speedRatio);

    // ── Transform: f12=field0x23C, f13=field0x26C ──
    ::compose_rotations(s0, s0Obj->turnVel, s0Obj->planeRotVel);

    float meanScale = s0Obj->meanScale;

    // ── Get object from ID, get second object ──
    ::manager::LayoutClass* selfLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));
    uint8_t* charaClassBytes = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread))));
    ::manager::LayoutClass* v0Layout = reinterpret_cast<::manager::LayoutClass*>(charaClassBytes);
    ::manager::CharacterClass* v0Obj = reinterpret_cast<::manager::CharacterClass*>(charaClassBytes);

    speedRatio = s0Obj->motionSpeedRatio;
    ::gamecore::AI_GetMotionBasicVelocity(&s0Obj->motionBasicVelocity[0], &v0Obj->motionBasicVelocity[0], speedRatio);

    // ── Stack for VU0 intermediates ──
    alignas(16) float sp0[4];
    alignas(16) float posStep[4];
    alignas(16) float toHitDirXZ[4];

    // ── Quaternion rotation section ──
    int32_t stateFlag = s0Obj->moveRequest;
    uint8_t* quatSrc = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(selfLayout->quatPtr.addr));
    vec4f quat = load(quatSrc);

    if (static_cast<uint32_t>(stateFlag - ::gamecore::kNamazuMoveDamage) < 2u) {  // 0x401A4FCC addiu -14 ; sltiu 2
        // Path A: rotate s0+0x200 by the quaternion rows, then add s0+0x220 (0x401A4FE8..0x401A506C)
        vec4f vf8 = load(s0Obj->motionBasicVelocity);
        store(sp0, quat_matrix_mul(quat, vf8));
        vec4f vf5 = load(s0Obj->worldVelocity);
        vec4f vf6 = load(sp0);
        vf5 = vadd_xyz(vf5, vf6);
        store(sp0, vf5);
    } else {
        // Path B: s0+0x210 + s0+0x200, then rotate (0x401A5078..0x401A5104)
        vec4f vf5 = load(s0Obj->velocity);
        vec4f vf6 = load(s0Obj->motionBasicVelocity);
        vf5 = vadd_xyz(vf5, vf6);
        store(sp0, vf5);
        vec4f vf8 = load(sp0);
        store(sp0, quat_matrix_mul(quat, vf8));
        // 0x401A5108 lq/sq: only this path writes s0+0x220.
        std::memcpy(s0Obj->worldVelocity, sp0, 16);
    }

    // ── Apply f20 scale (halved if flag set), then add to object 1 position ──
    if (s0Obj->playerParented != 0) {
        meanScale = meanScale * 0.5f;
    }
    {
        vec4f vf5 = load(sp0);
        vf5 = vmulbc_x(vf5, qmtc2(meanScale));
        store(sp0, vf5);
    }

    charaClassBytes = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread))));
    v0Layout = reinterpret_cast<::manager::LayoutClass*>(charaClassBytes);
    v0Obj = reinterpret_cast<::manager::CharacterClass*>(charaClassBytes);
    {
        float gscale = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
        vec4f vf5 = load(sp0);
        vf5 = vmulbc_x(vf5, qmtc2(gscale));
        store(posStep, vf5);
    }
    {
        uint8_t* objPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v0Layout->posPtr.addr));
        vec4f pos = load(objPos);
        vec4f off = load(posStep);
        pos = vadd_xyz(pos, off);
        store(objPos, pos);
    }

    // ── Phase 2: Y clamp on a second object ──
    const int32_t s2b = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* s1b =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2b)));

    float val588 = s0Obj->waterSurfaceY;
    float val420 = s0Obj->swimDepth;
    ::gamecore::NamazuEditWorkInitData* ptr64 = s0Obj->editWorkInitData.get();
    float ptrOff8 = ptr64->waterSurfOfs;
    meanScale = val588 - val420 + ptrOff8;

    uint8_t* s1bPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1b->posPtr.addr));
    float s1bPosY = *reinterpret_cast<float*>(s1bPos + 4);

    if (meanScale < s1bPosY) {
        *reinterpret_cast<float*>(s1bPos + 4) = meanScale;

        ::manager::CharacterClass* v0b = reinterpret_cast<::manager::CharacterClass*>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2b))));
        if (v0b->keepColHit != 0) {
            uint8_t* srcRef = reinterpret_cast<uint8_t*>(&v0b->keepColHitPos);

            // diff = srcRef - s1bPos, zero Y (=XZ direction)
            vec4f srcV = load(srcRef);
            vec4f posV = load(s1bPos);
            vec4f diff = vsub(srcV, posV);
            diff.y = 0.0f;
            store(toHitDirXZ, diff);

            // normalize XZ
            vec4f normDir = normalize3(load(toHitDirXZ));  // 0x401a520c vrsqrt + vmulq.xyz
            store(toHitDirXZ, normDir);

            // 0x401a5230: vaddabc.x.x ACC,vf0,vf6 then vmaddabc by vf7.x = 1 -- the x->y->z dot.
            float dot = dot3(normDir, load(s0Obj->forwardDirXZ));

            // if dot > 0, replace sp vector with global constant
            if (dot > 0.0f) {
                std::memcpy(sp0, ::ZeroVector, 16);
            }
        }
    }

    // ── Phase 3: distance containment on third object ──
    const int32_t v02 = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* obj2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(v02)));

    uint8_t* obj2Pos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj2->posPtr.addr));
    vec4f s0Pos = load(s0Obj->layout.pos);
    vec4f o2Pos = load(obj2Pos);
    vec4f diff3d = vsub(o2Pos, s0Pos);

    // 3D distance squared (vmul.xyz → vaddbc.x.y → vaddbc.x.z → qmfc2)
    float distSq = dot3(diff3d, diff3d);

    float radius = s0Obj->layout.radius;
    float radiusSq = ::vu0::ps2_fmul(radius, radius);  // mul.s

    // f2 = obj2Pos.y - field0x24 (computed in delay slot, always runs)
    float heightDiff = o2Pos.y - s0Obj->layout.pos[1];

    // c.olt.s radiusSq,distSq → push if outside radius
    if (radiusSq < distSq) {
        // sp+48: vsub.xyz keeps o2Pos.w; 0x401a52e0 vrsqrt + vmulq.xyz (no COP1 sqrt, no zero test).
        store(sp0, normalize3(vmove_xyz(o2Pos, vsub(o2Pos, s0Pos))));
        vec4f nd = load(sp0);

        // scale by radius
        nd = vmulbc_x(nd, qmtc2(radius));
        store(sp0, nd);

        // obj2Pos = s0Pos + normalizedPushDir * radius
        vec4f newPos = vadd_xyz(load(s0Obj->layout.pos), load(sp0));
        store(obj2Pos, newPos);
    }

    // ── Phase 4: Y clamp on third object position ──
    float yThresh = s0Obj->layout.halfHeight;  // field 0x34

    if (heightDiff < 0.0f) {
        // f2 negative: if |f2| > yThresh, clamp down to field0x24 - yThresh
        if (yThresh < -heightDiff) {
            float newY = s0Obj->layout.pos[1] - yThresh;
            *reinterpret_cast<float*>(obj2Pos + 4) = newY;
        }
    } else {
        // f2 >= 0: if yThresh < f2, clamp up to field0x24 + yThresh
        if (yThresh < heightDiff) {
            float newY = s0Obj->layout.pos[1] + yThresh;
            *reinterpret_cast<float*>(obj2Pos + 4) = newY;
        }
    }
}

}  // namespace gamecore
