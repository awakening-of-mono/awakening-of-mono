#pragma once
#include "../../../manager/collision/collision_point_struct.h"
#include "../../gamecore_cells_scalar.h"
#include "bird_decls.h"
#include "bird_route_attack.h"
#include "bird_ctrl_state_clear.h"                         // 0x401e5110
#include "../../boot/gamecore_data.h"                      // fltMaxVector
#include "../../character/character_update_by_guard_id.h"  // 0x401e4838
#include "../../math/transform_vector_with_negation.h"     // 0x401e5058
#include "entity_orientation_and_position.h"               // 0x401e3388
#include "../../../manager/character/character_class_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../../motion/move_ctrl_work_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/scr_mode_status_struct.h"

namespace gamecore {

void birdCtrlComputePassageDirs(void* camObj);                                                  // GAMECORE 0x401e1390
inline void getTurnAndPitchFromQuaternion(const float* quat, float* outTurn, float* outPitch);  // 0x401EDFC8
inline void CalcFootVec(float* outVec, const float* point, const float* refPoint, const float* dir);  // 0x40162CA0

// Exact port of updateBirdCtrlWork (RETAIL GAMECORE 0x401FF990)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E0660 -- character class, script control and path work offsets
// UPGRADED: mods -- updateBirdCtrlWork is hookable
inline int32_t updateBirdCtrlWork(void* charaObj, uint8_t* birdCtrlRaw, void* pathWork) {
    AOM_MOD_HOOK(updateBirdCtrlWork, charaObj, birdCtrlRaw, pathWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) BirdTmpWork birdTmpWork;
    std::memset(&birdTmpWork, 0, sizeof(birdTmpWork));
    alignas(16) float sp1B0[4] = {};
    alignas(16) float sp1C0[4] = {};
    alignas(16) float sp1D0[4] = {};
    alignas(16) float sp1E0[4] = {};
    alignas(16) float sp1F0[4] = {};
    alignas(16) float sp200[4] = {};
    alignas(16) float rayTo[4] = {};
    alignas(16) uint8_t clipRecord[0x50] = {};
    float turn = {};
    float pitch = {};
    int32_t stepped = {};

    BirdCtrlWork* const bw = reinterpret_cast<BirdCtrlWork*>(birdCtrlRaw);
    BirdTmpWork* const tmp = &birdTmpWork;

    uint8_t* const tmpBytes = reinterpret_cast<uint8_t*>(&birdTmpWork);
    uint8_t* const p3 = static_cast<uint8_t*>(pathWork);  // sp+0x278
    ::gamecore::UserPathWork* const p3Obj = reinterpret_cast<::gamecore::UserPathWork*>(p3);
    uint8_t* const orientQuat = reinterpret_cast<std::uint8_t*>(tmp->orientQuat);
    uint8_t* const s4 = reinterpret_cast<uint8_t*>(sp1B0);
    uint8_t* const s8 = reinterpret_cast<uint8_t*>(sp1C0);
    uint8_t* s0 = reinterpret_cast<std::uint8_t*>(tmp->orientQuat);
    uint8_t* s3 = reinterpret_cast<std::uint8_t*>(tmp->base.invRotMatrix[0]);
    ::manager::CharacterClass* charaClass;
    float f20 = 0.0f;
    bool t0Flag = false;

    _initBaseMoveTmpWork(charaObj, reinterpret_cast<uint32_t*>(&birdTmpWork), reinterpret_cast<uint32_t*>(birdCtrlRaw),
                         pathWork);

    tmp->rollInterpRatio = ::manager::getRatioFromInterp(bw->rotInterpTime, gcGlobal()->animeDelta);
    tmp->birdCtrlWork.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(birdCtrlRaw));
    GetQuaternionByEulerYXZ(reinterpret_cast<float*>(s4), f20, f20, bw->roll);

    {
        uint8_t* const obj18 = ps2ptr<uint8_t>(tmp->base.layoutClass.addr);
        const vec4f vf11 = load(ps2ptr<uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(obj18)->quatPtr.addr));
        store(orientQuat, quat_mul(load(s4), vf11));
    }
    store(s8, quat_axis_z(load(orientQuat)));

    {
        const vec4f vf6 = vmul(load(s8), load(::YUnitVector));
        const vec4f vf7 = vaddbc_w(VF00, VF00);
        vec4f acc = vaddabc_x(VF00, vf6);
        acc = vmaddabc_y(acc, vf7, vf6);
        const float dot = vmaddbc_z(acc, vf7, vf6).x;
        float threshold;
        const uint32_t thresholdBits = 0x3f7ae147u;
        std::memcpy(&threshold, &thresholdBits, 4);

        if (threshold < std::fabs(dot)) {
            GetEulerYXZFromQuaternion(sp1D0, reinterpret_cast<const float*>(orientQuat));
            const float z = ::getValueInterp(sp1D0[2], f20, bw->rotInterpTime, gcGlobal()->animeDelta);
            sp1D0[2] = z;
            GetQuaternionByEulerYXZ(reinterpret_cast<float*>(orientQuat), sp1D0[0], sp1D0[1], z);
        } else {
            f20 = ::manager::getRatioFromInterp(bw->rotInterpTime, gcGlobal()->animeDelta);
            uint8_t* const step = reinterpret_cast<uint8_t*>(sp1E0);
            kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(step), reinterpret_cast<const float*>(s8),
                                             ::YUnitVector);

            // 401e0814..820: the current quaternion is copied to sp+0x1f0; the hemisphere flip and the
            // blend read the copy.
            uint8_t* const curCopy = reinterpret_cast<uint8_t*>(sp1F0);
            store(curCopy, load(orientQuat));
            vec4f dp = vmul(load(step), load(curCopy));
            dp = vaddbc_w(vaddbc_z(vaddbc_y(dp, dp), dp), dp);
            if (detail_vu0::signBit(dp.x) != 0) {  // 401e084c bgez on the stored word
                store(curCopy, vmulbc_x(load(curCopy), qmtc2(-1.0f)));
            }

            const vec4f t = qmtc2(f20);
            store(orientQuat, vmaddbc_w(vmulbc_x(load(step), t), load(curCopy), vsubbc_w(VF00, t)));

            const vec4f n = load(orientQuat);
            vec4f nn = vmul(n, n);
            nn = vaddbc_w(vaddbc_z(vaddbc_y(nn, nn), nn), nn);
            store(orientQuat, vmulq(n, vrsqrt(VF00.w, nn.x)));
        }
    }

    s0 = reinterpret_cast<std::uint8_t*>(tmp->orientQuat);
    {
        const vec4f n = load(s0);
        vec4f nn = vmul(n, n);
        nn = vaddbc_w(vaddbc_z(vaddbc_y(nn, nn), nn), nn);
        store(s0, vmulq(n, vrsqrt(VF00.w, nn.x)));
    }

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(s0), r0, r1, r2);
        store(tmp->base.rotMatrix[0], r0);
        store(tmp->base.rotMatrix[1], r1);
        store(tmp->base.rotMatrix[2], r2);
        store(tmp->base.rotMatrix[3], VF00);
    }

    // 401e0954..9cc: inverse of the rigid matrix at sp+0x60 into sp+0x20 (transpose by pextlw/pextuw/
    // pcpyld/pcpyud, translation -R^T t).
    s3 = reinterpret_cast<std::uint8_t*>(tmp->base.invRotMatrix[0]);
    {
        const vec4f vf24 = load(tmp->base.rotMatrix[3]);
        const vec4f vf25 = vsubbc_w(VF00, VF00);
        vec4f vf28 = vmulbc_xyz_x(vf24, vf25);
        vf28.w = 0.0f;  // vsub.w vf28,vf28,vf28: x - x, +0 for every finite VU0 value
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        const vec4i t4 = pextlw(load_i(tmp->base.rotMatrix[1]), load_i(tmp->base.rotMatrix[0]));
        const vec4i t5 = pextuw(load_i(tmp->base.rotMatrix[1]), load_i(tmp->base.rotMatrix[0]));
        const vec4i t6 = pextlw(t3, load_i(tmp->base.rotMatrix[2]));
        const vec4i t7 = pextuw(t3, load_i(tmp->base.rotMatrix[2]));
        vec4f c0, c1, c2;
        const vec4i i0 = pcpyld(t6, t4);
        const vec4i i1 = pcpyud(t4, t6);
        const vec4i i2 = pcpyld(t7, t5);
        std::memcpy(&c0, &i0, 16);
        std::memcpy(&c1, &i1, 16);
        std::memcpy(&c2, &i2, 16);
        vec4f acc = vmulabc_x(c0, vf28);
        acc = vmaddabc_y(acc, c1, vf28);
        acc = vmaddabc_z(acc, c2, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vsub(vf29, vf29).w;
        vf29.w = vadd(vf29, VF00).w;
        store(s3 + 0x00, c0);
        store(s3 + 0x10, c1);
        store(s3 + 0x20, c2);
        store(s3 + 0x30, vf29);
    }

    store(tmp->forwardDir,
          mat4_mul_vec4(load(tmp->base.rotMatrix[0]), load(tmp->base.rotMatrix[1]), load(tmp->base.rotMatrix[2]),
                        load(tmp->base.rotMatrix[3]), load(::ZUnitVector)));
    getTurnAndPitchFromDir(tmp->forwardDir, &tmp->forwardTurn, &tmp->forwardPitch);

    {
        const float k = (birdCtrlIsFlapMotionPlaying(tmpBytes) != 0) ? bw->flapDragCoff : bw->dragCoff;
        const float v = bw->moveSpeed;
        tmp->dragAccel = ps2_fmul(ps2_fmul(v, v), k);
    }
    bw->prevMoveAccel = bw->moveAccel;
    bw->moveAccel = -tmp->dragAccel;
    getTurnAndPitchFromQuaternion(bw->rotQuat, &tmp->rotQuatTurn, &tmp->rotQuatPitch);

    store(sp1F0, quat_axis_z(load(s0)));
    getTurnAndPitchFromDir(sp1F0, &turn, &pitch);
    if (birdCtrlIsFlapMotionPlaying(tmpBytes) == 0) {
        const float slopeAccel = ps2_fmul(-kernel::iosGetSinf(pitch), bw->gravityAccel);
        const float v = bw->moveSpeed;
        const float brakeDrag = ps2_fmul(ps2_fmul(v, v), ps2_fadd(bw->brakeDragCoff, bw->dragCoff));
        tmp->slopeAccel = slopeAccel;
        tmp->thrustNetAccel = ps2_fsub(ps2_fadd(bw->thrustAccel, slopeAccel), tmp->dragAccel);
        tmp->brakeNetAccel = ps2_fsub(slopeAccel, brakeDrag);
    } else {
        const float dragAccel = tmp->dragAccel;
        tmp->slopeAccel = 0.0f;
        tmp->brakeNetAccel = -dragAccel;
        tmp->thrustNetAccel = ps2_fsub(bw->flapThrustAccel, dragAccel);
    }

    tmp->groundClearance = 0.0f;
    {
        const float drop = bw->groundCheckDist;
        if (0.0f < drop) {
            uint8_t* const obj18 = ps2ptr<uint8_t>(tmp->base.layoutClass.addr);
            store(sp200, load(ps2ptr<uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(obj18)->posPtr.addr)));
            store(rayTo, vmulbc_xyz_x(load(::YUnitVector), qmtc2(-drop)));
            store(rayTo, vadd_xyz(load(rayTo), load(sp200)));
            rayTo[3] = 1.0f;
            if (::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(clipRecord), sp200, rayTo,
                                               static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                                   &gcGlobal()->bossColiGroup))) != 0) {  // gcGlobalVar+0x238
                tmp->groundClearance =
                    ps2_fsub(sp200[1], reinterpret_cast<::manager::CollisionPoint*>(clipRecord)->hitPoint[1]);
            }
        }
    }

    birdCtrlComputePassageDirs(tmpBytes);
    _initMovePathWork(tmpBytes, &tmp->base.movePathWork, bw->pathReachRadius);
    if (_compPassagePos(tmpBytes) != 0) {
        store(bw->base.passagePos, load(ps2ptr<uint8_t>(tmp->base.passageWork[0].addr)));
        resetBirdCtrlParams(birdCtrlRaw);
    }
    if (bw->hoverAttack == 1 &&
        static_cast<uint32_t>(ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->lastMotion) ==
            bw->hoverAttackMotion.addr) {
        bw->hoverAttack = 2;
    }

    // L121c, reached from two arms.
    const auto setFlapWing = [&]() {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ps2ptr<void>(tmp->base.object.addr),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRFlapWing",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    };
    bool landing = false;  // true goes straight to L1348, past L1328's own landing test
    if (bw->base.exec == 0) {
        std::memcpy(bw->base.passagePos, ::fltMaxVector, 16);
    } else {
        landing = [&]() {
            charaClass = ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
            if (static_cast<int32_t>(charaClass->controlMode) == static_cast<int32_t>(bw->landingCtrlMode))
                return true;
            if (*ps2ptr<uint32_t>(tmp->base.animationClass.addr) != bw->lookBackMotion) {
                if (bw->hoverAttack != 2) {
                    if (tmp->base.passageWork[0].addr != 0) {
                        if (tmp->base.passageWork[1].addr != 0) {
                            if (static_cast<int32_t>(charaClass->controlMode) ==
                                static_cast<int32_t>(bw->base.stopCtrlMode)) {
                                setFlapWing();
                                return false;
                            }
                            if (::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE != charaClass->curMotionRootDyn)
                                return false;

                            stepped = computeDirectionalStepIntegration(s4, tmpBytes);
                            t0Flag = false;
                            store(s8,
                                  mat4_mul_vec4(load(tmp->base.rotMatrix[0]), load(tmp->base.rotMatrix[1]),
                                                load(tmp->base.rotMatrix[2]), load(tmp->base.rotMatrix[3]), load(s4)));
                            if (bw->approachLocked != 0) {
                                std::memcpy(s8, bw->steerTargetPos, 16);
                                store(s4, mat4_mul_vec4(load(s3), load(s3 + 0x10), load(s3 + 0x20), load(s3 + 0x30),
                                                        load(s8)));
                                s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                s0 = reinterpret_cast<std::uint8_t*>(tmp->passageDirLocal);
                            } else {
                                s0 = reinterpret_cast<std::uint8_t*>(tmp->passageDirLocal);
                                f20 = CalcDistancePointAndLine(reinterpret_cast<const float*>(s4), tmp->passagePosLocal,
                                                               reinterpret_cast<const float*>(s0));
                                if (f20 <= tmp->base.movePathWork.reachRadius && stepped != 0) {
                                    const float cur = bw->steerTargetSpeed;
                                    const float top = bw->moveSpeed;
                                    if (cur <= top) {
                                        s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                        bw->steerTargetSpeed = top;
                                        std::memcpy(bw->steerTargetPos, s8, 16);
                                    } else if (*reinterpret_cast<const uint32_t*>(&bw->steerTargetPos[0]) ==
                                               reinterpret_cast<uint32_t&>(birdCtrlUnsetBits())) {
                                        // 401e0d50 c.eq.s against the .rodata 0x7FFFFFFF at 0x4020F6C0: max-finite on the
                                        // R5900, a NaN on the host, so the compare is on the bits.
                                        s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                    } else {
                                        std::memcpy(s8, bw->steerTargetPos, 16);
                                        store(s4, mat4_mul_vec4(load(s3), load(s3 + 0x10), load(s3 + 0x20),
                                                                load(s3 + 0x30), load(s8)));
                                        s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                    }
                                } else if (bw->steerTargetSpeed == 0.0f) {
                                    s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                    if (stepped != 0) {
                                        CalcFootVec(reinterpret_cast<float*>(s3), reinterpret_cast<const float*>(s4),
                                                    tmp->passagePosLocal, reinterpret_cast<const float*>(s0));
                                        const float r = ps2_div(ps2_fsub(f20, tmp->base.movePathWork.reachRadius), f20);
                                        store(s3, vmulbc_xyz_x(load(s3), qmtc2(r)));
                                        store(s4, vadd(load(s4), load(s3)));
                                        sp1B0[3] = 1.0f;
                                    }
                                    store(s8, mat4_mul_vec4(load(tmp->base.rotMatrix[0]), load(tmp->base.rotMatrix[1]),
                                                            load(tmp->base.rotMatrix[2]), load(tmp->base.rotMatrix[3]),
                                                            load(s4)));
                                    t0Flag = true;
                                    std::memcpy(bw->steerTargetPos, s8, 16);
                                } else {
                                    std::memcpy(s8, bw->steerTargetPos, 16);
                                    store(s4, mat4_mul_vec4(load(s3), load(s3 + 0x10), load(s3 + 0x20), load(s3 + 0x30),
                                                            load(s8)));
                                    s3 = reinterpret_cast<uint8_t*>(sp1D0);
                                    {
                                        const float top = bw->moveSpeed;
                                        const float cur = bw->steerTargetSpeed;
                                        if (cur < top) {
                                            const float a = tmp->brakeNetAccel;
                                            const float t = ps2_div(ps2_fsub(top, cur), a);
                                            const float reach =
                                                ps2_fadd(ps2_fmul(top, t), ps2_fmul(ps2_fmul(ps2_fmul(a, 0.5f), t), t));
                                            uint8_t* const obj18 = ps2ptr<uint8_t>(tmp->base.layoutClass.addr);
                                            vec4f d = vsub(load(s8),
                                                           load(ps2ptr<uint8_t>(
                                                               reinterpret_cast<const ::manager::LayoutClass*>(obj18)
                                                                   ->posPtr.addr)));
                                            d = vmul(d, d);
                                            vec4f acc = vmulabc_x(VF00, d);
                                            acc = vmaddabc_y(acc, VF00, d);
                                            const float dist = vsqrt(vmaddbc_z(acc, VF00, d).w);
                                            float k;
                                            const uint32_t kBits = 0x3f866666u;
                                            std::memcpy(&k, &kBits, 4);
                                            if (dist < ps2_fmul(reach, k))
                                                t0Flag = true;
                                        }
                                    }
                                }
                            }
                            {
                                store(s3, vsub(load(s4), load(tmp->ownerPosLocal)));
                                vec4f sq = vmul(load(s3), load(s3));
                                vec4f acc = vmulabc_x(VF00, sq);
                                acc = vmaddabc_y(acc, VF00, sq);
                                const float dist = vsqrt(vmaddbc_z(acc, VF00, sq).w);
                                const float inv = ps2_div(1.0f, dist);
                                store(s3, vmulbc_xyz_x(load(s3), qmtc2(inv)));

                                const vec4f one = vaddbc_w(VF00, VF00);
                                vec4f p = vmul(load(s3), load(s0));
                                acc = vaddabc_x(VF00, p);
                                acc = vmaddabc_y(acc, one, p);
                                const float facing = vmaddbc_z(acc, one, p).x;

                                bool attack = true;
                                if (bw->approachLocked == 0 && !(dist < p3Obj->passageRange) && !(facing <= 0.0f)) {
                                    const float top = bw->moveSpeed;
                                    attack = dist < ps2_fadd(top, top);
                                }
                                if (attack) {
                                    bw->approachLocked = 1;
                                    uint8_t* const side = (tmp->base.movePathWork.passage1HasRadius == 0)
                                                              ? reinterpret_cast<std::uint8_t*>(tmp->bisectDirLocal)
                                                              : reinterpret_cast<std::uint8_t*>(tmp->nextLegDirLocal);
                                    const bool flag = t0Flag;
                                    t0Flag = false;
                                    routeAttackHelper(reinterpret_cast<std::uint8_t*>(tmp->passagePosLocal), side, flag,
                                                      1, t0Flag, tmpBytes);
                                    return false;
                                }

                                store(sp1F0, vsub(load(tmp->passagePosLocal), load(s4)));
                                {
                                    const vec4f v = load(sp1F0);
                                    vec4f d = vmul(v, v);
                                    vec4f a = vmulabc_x(VF00, d);
                                    a = vmaddabc_y(a, VF00, d);
                                    store(sp1F0, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, vmaddbc_z(a, VF00, d).w))));
                                }
                                store(sp200, vsub(load(s4), load(tmp->ownerPosLocal)));
                                {
                                    const vec4f v = load(sp200);
                                    vec4f d = vmul(v, v);
                                    vec4f a = vmulabc_x(VF00, d);
                                    a = vmaddabc_y(a, VF00, d);
                                    store(sp200, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, vmaddbc_z(a, VF00, d).w))));
                                }
                                p = vmul(load(sp1F0), load(s0));
                                acc = vaddabc_x(VF00, p);
                                acc = vmaddabc_y(acc, one, p);
                                const float toPath = vmaddbc_z(acc, one, p).x;
                                p = vmul(load(sp200), load(s0));
                                acc = vaddabc_x(VF00, p);
                                acc = vmaddabc_y(acc, one, p);
                                const float fromRef = vmaddbc_z(acc, one, p).x;
                                std::memcpy(sp1E0, (toPath < fromRef) ? reinterpret_cast<uint8_t*>(sp200) : s0, 16);
                                const bool flag = t0Flag;
                                t0Flag = false;
                                routeAttackHelper(s4, reinterpret_cast<uint8_t*>(sp1E0), flag, 0, t0Flag, tmpBytes);
                                return false;
                            }
                        }
                        if (p3Obj->attainMode != 1)
                            setLockPassageWork(static_cast<int>(reinterpret_cast<uintptr_t>(p3)), 1);
                        s0 = reinterpret_cast<std::uint8_t*>(tmp->passagePos);
                        if (::chkAttainExecLayout(
                                p3, s0, ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                                ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr)) ==
                            ::gamecore::kAttainExecInside) {
                            bw->attainReached = 1;
                        }
                        charaClass = ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
                        if (static_cast<int32_t>(charaClass->controlMode) ==
                            static_cast<int32_t>(bw->base.stopCtrlMode)) {
                            if (p3Obj->attainMode == 0 && bw->attainReached != 0) {
                                setLockPassageWork(static_cast<int>(reinterpret_cast<uintptr_t>(p3)), 0);
                                ::clearBirdCtrlState(birdCtrlRaw);
                                forceSetWayFinish(static_cast<int>(reinterpret_cast<uintptr_t>(p3)));
                                return false;
                            }
                            if (bw->attainReached == 0) {
                                setFlapWing();
                                return false;
                            }
                        }

                        // L1240
                        charaClass = ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
                        if (::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE == charaClass->curMotionRootDyn) {
                            if (p3Obj->attainDirOn != 0) {
                                store(s4, mat4_mul_vec4(load(s3), load(s3 + 0x10), load(s3 + 0x20), load(s3 + 0x30),
                                                        load(p3Obj->attainDir)));
                            } else {
                                store(s4, vsub(load(s0), load(p3Obj->passageStartPos)));
                                sp1B0[3] = 1.0f;
                                store(s4, mat4_mul_vec4(load(s3), load(s3 + 0x10), load(s3 + 0x20), load(s3 + 0x30),
                                                        load(s4)));
                            }
                            sp1B0[1] = 0.0f;
                            {
                                const vec4f v = load(s4);
                                vec4f d = vmul(v, v);
                                vec4f a = vmulabc_x(VF00, d);
                                a = vmaddabc_y(a, VF00, d);
                                store(s4, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, vmaddbc_z(a, VF00, d).w))));
                            }
                            routeAttackHelper(reinterpret_cast<std::uint8_t*>(tmp->passagePosLocal), s4, 0, 0, 1,
                                              tmpBytes);
                        }
                    }
                }
            }
            return false;
        }();
    }
    if (!landing) {
        // L1328
        charaClass = ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr);
        if (static_cast<int32_t>(charaClass->controlMode) != static_cast<int32_t>(bw->landingCtrlMode)) {
            updateEntityOrientationAndPosition(tmpBytes);
            bw->landingActive = 0;
            bw->unused_1AC = 0;
            return 1;
        }
    }
    // L1348
    characterUpdateByGuardId(tmpBytes);
    bw->landingActive = 1;
    return 1;
}
}  // namespace gamecore
