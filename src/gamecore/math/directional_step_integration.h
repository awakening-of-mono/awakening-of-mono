#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"  // kernel::Mat4, kernel::iosRotMatrixY (0x4000D018)
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"

// Forward declaration: birdCtrlInsertAvoidRoutePoint (0x401e2258)
// from src/gamecore/camera/camera_collision/collision_avoid_search.h
namespace gamecore {
void birdCtrlInsertAvoidRoutePoint(void* camObj, vu0::vec4f* dir, void* colGeom, void* outPos);
inline uintptr_t getPathColiGroup(uint32_t pathWork);
}

inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);

// Exact port of computeDirectionalStepIntegration (PREVIEW GAMECORE 0x401E1658)
// Name invented: not in the binary
// UPGRADED: mods -- computeDirectionalStepIntegration is hookable
inline int32_t computeDirectionalStepIntegration(uint8_t* outPos, uint8_t* obj) {
    AOM_MOD_HOOK(computeDirectionalStepIntegration, outPos, obj);
    using namespace vu0;

    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4];
    alignas(16) float sp50[4][4];
    alignas(16) float sp90[4];

    ::gamecore::BirdTmpWork* const tmp = reinterpret_cast<::gamecore::BirdTmpWork*>(obj);
    ::gamecore::BirdCtrlWork* bodyData = tmp->birdCtrlWork.get();

    float turnAngle = tmp->passageTurn;
    float pitchAngle = tmp->passagePitch;
    float turnStep = bodyData->maxTurnRate;
    float interpTime = bodyData->rotInterpTime;
    float pitchStep = bodyData->maxPitchRate;

    const float origAngleX = turnAngle;   // obj+0x140, ORIGINAL signed value (angle1's negate test, 0x401e1720)
    const float origAngleY = pitchAngle;  // obj+0x144, ORIGINAL signed value (angle2's negate test, 0x401e1758)

    turnAngle = std::fabs(turnAngle);
    pitchAngle = std::fabs(pitchAngle);

    float ratio1 = ::vu0::ps2_div(turnAngle, turnStep);
    float ratio2 = ::vu0::ps2_div(pitchAngle, pitchStep);

    float sum1 = ratio1 + interpTime;
    if (2.0f < sum1) {
        store(outPos, load(tmp->passagePosLocal));
        return 0;
    }

    float sum2 = ratio2 + interpTime;
    if (2.0f < sum2) {
        store(outPos, load(tmp->passagePosLocal));
        return 0;
    }

    float stepTime;
    if (ratio1 < ratio2) {
        stepTime = ratio2;
        turnStep *= (::vu0::ps2_div(ratio1, stepTime));
    } else {
        stepTime = ratio1;
        pitchStep = ::vu0::ps2_div(ratio2, stepTime);
    }

    float stepDt = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::chkTime2Int));

    turnStep *= stepDt;
    if (origAngleX >= 0.0f) {
        turnStep = -turnStep;
    }
    // Compute sin/cos of two angles, results stored as 4x4 rotation matrices.
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp0), turnStep);

    pitchStep *= stepDt;
    if (origAngleY < 0.0f) {
        pitchStep = -pitchStep;
    }
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(sp50), pitchStep);

    // VU0: Full 4x4 matrix multiply: result[4x4] = A[4x4] * B[4x4]
    vec4f vf14 = load(sp0[0]);
    vec4f vf15 = load(sp0[1]);
    vec4f vf16 = load(sp0[2]);
    vec4f vf17 = load(sp0[3]);

    vec4f vf24 = load(sp50[0]);
    vec4f vf25 = load(sp50[1]);
    vec4f vf26 = load(sp50[2]);
    vec4f vf27 = load(sp50[3]);

    // Column 0: result_col0 = A * B_col0
    store(sp0[0], mat4_mul_vec4(vf14, vf15, vf16, vf17, vf24));
    // Column 1
    store(sp0[1], mat4_mul_vec4(vf14, vf15, vf16, vf17, vf25));
    // Column 2
    store(sp0[2], mat4_mul_vec4(vf14, vf15, vf16, vf17, vf26));
    // Column 3
    store(sp0[3], mat4_mul_vec4(vf14, vf15, vf16, vf17, vf27));

    // ZeroVector = (0,0,0,0); reloc-trap fix (decoded 0x40033040 = wrong slot), see op1-camera-up-reloc-trap
    store(outPos, vec4f{0.0f, 0.0f, 0.0f, 0.0f});

    // Load position vector from obj+0xf0, scale by bodyData->field_0x224
    float* a0_vec = sp40;
    store(a0_vec, load(tmp->bisectDirLocal));

    float scaleF = bodyData->moveSpeed;
    vec4f vf5 = load(a0_vec);
    vf5 = vmulbc_xyz_x(vf5, qmtc2(scaleF));
    store(a0_vec, vf5);

    // Negate x, y, z components and set w=1.0
    float cx = -(sp40[0]);
    float cy = -(sp40[1]);
    float cz = -(sp40[2]);
    sp40[0] = cx;
    sp40[1] = cy;
    sp40[2] = cz;
    sp40[3] = 1.0f;

    vf5 = load(a0_vec);
    vf5 = vmulbc_xyz_x(vf5, qmtc2(stepDt));
    store(a0_vec, vf5);

    // 40200bb0 bc1fl: its delay slot (lw a0,204(s1)) is nullified when the loop is entered, so the
    // loop steps and rotates the step vector at sp+64, not the bird ctrl work.
    float elapsed = 0.0f;
    if (elapsed < stepTime) {
        do {
            store(outPos, vadd(load(outPos), load(a0_vec)));
            elapsed += stepDt;
            store(a0_vec, mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(a0_vec)));
        } while (elapsed < stepTime);
    }

    float* zOffset = sp90;
    vf5 = load(::ZUnitVector);
    // Retail reads the rotation interp time here too and scales Z by it as a distance (not a port slip).
    float negOffset = -(bodyData->rotInterpTime);
    vf5 = vmulbc_xyz_x(vf5, qmtc2(negOffset));  // 0x401e1900 vmulbc.xyz.x
    store(zOffset, vf5);

    // Add to output
    vf5 = load(outPos);
    vec4f vf6 = load(zOffset);
    vf5 = vadd(vf5, vf6);
    store(outPos, vf5);

    // Distance check: compute length of output vector (xyz only)
    vf5 = load(outPos);
    float dist = vsqrt(dot3(vf5, vf5));  // 0x401e192c vsqrt Q,vf7w

    float collisionRadius = tmp->base.movePathWork.reachRadius;
    if (collisionRadius < dist) {
        store(outPos, load(tmp->passagePosLocal));
        return 0;
    }

    // Final displacement
    vf5 = load(outPos);
    vf6 = load(tmp->passagePosLocal);
    vf5 = vadd(vf5, vf6);
    store(outPos, vf5);
    *reinterpret_cast<float*>(outPos + 12) = 1.0f;

    return 1;
}

// Exact port of collisionSteppingStateMachine (PREVIEW GAMECORE 0x401E19A8)
// Name invented: not in the binary
// UPGRADED: mods -- collisionSteppingStateMachine is hookable
inline int32_t collisionSteppingStateMachine(uint8_t* outPos, uint8_t* obj) {
    AOM_MOD_HOOK(collisionSteppingStateMachine, outPos, obj);
    using namespace vu0;

    alignas(16) float sp0[4];
    alignas(16) float forwardDir[4];  // sp+16 (s4)
    // Low-4GB arena: addPassageInsertPos reads sp+32 (birdCtrlInsertAvoidRoutePoint's a3) as a 4-byte address.
    static thread_local const std::uintptr_t s_sp20 = ::kernel::ps2mem::createPartition(4 * sizeof(float), 0x10);
    float* const sp20 = reinterpret_cast<float*>(s_sp20);
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    alignas(16) float sp50[4];
    alignas(16)::manager::CollisionPoint sp60;

    ::gamecore::BirdTmpWork* const tmp = reinterpret_cast<::gamecore::BirdTmpWork*>(obj);
    ::gamecore::BirdCtrlWork* bodyData = tmp->birdCtrlWork.get();
    uint8_t* posPtr = reinterpret_cast<std::uint8_t*>(tmp->passagePos);

    uint32_t* data24 = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(tmp->base.layoutClass.addr));
    uint8_t* refPtr1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (308 / 4))));  // +0x134

    // Step 1: Normalize direction from pos to reference position
    vec4f vf5 = load(posPtr);
    vec4f vf6 = load(refPtr1);
    vec4f diff = vsub(vf5, vf6);
    store(sp0, diff);
    sp0[1] = 0.0f;

    vf5 = normalize3(load(sp0));  // 0x401e1a10 vrsqrt + vmulq.xyz
    store(sp0, vf5);

    // Check if zero-length (try alternative reference)
    vec4f vf7 = load(sp0);
    float testSum = dot3(vf7, vf7);  // vmul.xyz, vaddbc.x.y, vaddbc.x.z

    if (testSum == 0.0f) {
        uint8_t* refPtr2 = ::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (312 / 4))));  // +0x138
        vf5 = load(posPtr);
        vf6 = load(refPtr2);
        diff = vsub(vf5, vf6);
        store(sp0, diff);
        sp0[1] = 0.0f;

        vf5 = normalize3(load(sp0));  // vrsqrt + vmulq.xyz
        store(sp0, vf5);
    }

    // Step 2: Extract Z-axis direction from quaternion at obj+0xd0
    {
        vec4f q = load(tmp->orientQuat);
        vec4f v5_sq = vmul(q, q);
        vec4f v6_r1 = vmr32(q);
        vec4f v7 = vmul(v6_r1, q);
        vec4f v6_r2 = vmr32(v6_r1);
        vec4f v8 = vmul(v6_r2, q);

        vec4f v6_out = VF00;
        v6_out.z = VF00.z - v5_sq.x - v5_sq.y;
        v6_out.y = v7.y + v7.w;
        v6_out.x = v8.x - v8.y;
        v6_out.w = VF00.w - VF00.w;  // = 0

        v5_sq.w = VF00.w + VF00.w;         // 401e1abc vadd.w vf5,vf0,vf0 -> 2
        v6_out = vmulbc_w(v6_out, v5_sq);  // 401e1ac0 vmulbc.xyz.w -- xyz *= 2
        v6_out.z = v6_out.z + VF00.w;

        store(forwardDir, v6_out);  // 401e1ac8 sqc2 vf6,0(s4)
        forwardDir[1] = 0.0f;

        // Normalize
        vf5 = normalize3(load(forwardDir));  // vrsqrt + vmulq.xyz
        store(forwardDir, vf5);
    }

    // Step 3: Switch on bodyData->field_0x154
    uint8_t* routeAttackPos = reinterpret_cast<std::uint8_t*>(bodyData->routeAttackPos);

    int32_t state = bodyData->routeAttackMode;

    if (state == 0) {
        // jal 0x401e2258 = birdCtrlInsertAvoidRoutePoint(a0=obj, a1=stack, a2=s4, a3=stack+32)
        ::gamecore::birdCtrlInsertAvoidRoutePoint(obj, reinterpret_cast<vu0::vec4f*>(sp0), forwardDir,
                                                  reinterpret_cast<void*>(sp20));
    } else {
        if (state == 1) {
            uint32_t subId = tmp->base.pathWork.addr;
            const ::manager::LayoutClass* data18 = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(
                static_cast<std::uint32_t>(tmp->base.layoutClass.addr));
            uint32_t data14 = tmp->base.characterClass.addr;

            // chkAttainExecLayout (GAMECORE 0x401DA980) -- see the Dependencies note above.
            int32_t result = chkAttainExecLayout(::kernel::ps2mem::ps2ptr<const uint8_t>(subId), routeAttackPos, data18,
                                                 ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(data14));

            if (result == ::gamecore::kAttainExecInside) {
                float radius = bodyData->routeAttackRadius;
                float negRadius = -radius;

                vf5 = load(sp0);
                vf5 = vmulbc_x(vf5, {negRadius, negRadius, negRadius, negRadius});
                store(sp50, vf5);

                sp50[1] += bodyData->routeAttackHeight;

                vf5 = load(posPtr);
                vf6 = load(sp50);
                vf5 = vadd_xyz(vf5, vf6);
                store(sp20, vf5);

                sp20[3] = 1.0f;
                bodyData->routeAttackMode = 2;

                store(routeAttackPos, load(sp20));
            }
        } else {
            if (state == 2) {
                uint32_t subId = tmp->base.pathWork.addr;
                const ::manager::LayoutClass* data18 = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(
                    static_cast<std::uint32_t>(tmp->base.layoutClass.addr));
                uint32_t data14 = tmp->base.characterClass.addr;

                // chkAttainExecLayout (GAMECORE 0x401DA980) -- see the Dependencies note above.
                int32_t result =
                    chkAttainExecLayout(::kernel::ps2mem::ps2ptr<const uint8_t>(subId), routeAttackPos, data18,
                                        ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(data14));

                if (result == ::gamecore::kAttainExecInside) {
                    bodyData->routeAttackMode = 3;
                    store(routeAttackPos, load(posPtr));

                    uint8_t* refV = ::kernel::ps2mem::ps2ptr<uint8_t>(
                        static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (308 / 4))));
                    store(bodyData->attackStartPos, load(refV));

                    uint8_t* refV2 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                        static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (316 / 4))));
                    store(bodyData->attackStartQuat, load(refV2));

                    bodyData->attackModeTime = 0.0f;
                } else {
                    // XZ distance check
                    uint8_t* ref1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                        static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (308 / 4))));
                    vf5 = load(posPtr);
                    vf6 = load(ref1);
                    vf7 = vsub(vf5, vf6);
                    vf7 = vmul(vf7, vf7);                        // vmul.xz, vaddbc.x.z
                    float xzDist = vsqrt(vaddbc_z(vf7, vf7).x);  // 0x401e1d08 vsqrt Q,vf7x

                    float threshold = bodyData->routeAttackRadius;

                    if (xzDist < threshold) {
                        // Same setup as case 0
                        // jal 0x401e2258 = birdCtrlInsertAvoidRoutePoint(a0=obj, a1=stack, a2=s4, a3=stack+32)
                        ::gamecore::birdCtrlInsertAvoidRoutePoint(obj, reinterpret_cast<vu0::vec4f*>(sp0), forwardDir,
                                                                  reinterpret_cast<void*>(sp20));
                    } else {
                        uint32_t subId2 = tmp->base.pathWork.addr;

                        uintptr_t colRes = ::gamecore::getPathColiGroup(subId2);

                        uint8_t* refPos = reinterpret_cast<uint8_t*>(
                            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (308 / 4))));

                        int32_t colResult = static_cast<int32_t>(::manager::ClipCollisionDirect(
                            reinterpret_cast<int32_t*>(&sp60), reinterpret_cast<float*>(refPos),
                            reinterpret_cast<float*>(posPtr), static_cast<int32_t>(colRes)));

                        if (colResult == 0) {
                            float radius2 = bodyData->routeAttackRadius;
                            float f0n = -radius2;

                            vf5 = load(sp0);
                            vf5 = vmulbc_x(vf5, {f0n, f0n, f0n, f0n});
                            store(sp50, vf5);

                            sp50[1] += bodyData->routeAttackHeight;

                            vf5 = load(posPtr);
                            vf6 = load(sp50);
                            vf5 = vadd_xyz(vf5, vf6);
                            store(sp20, vf5);
                            sp20[3] = 1.0f;

                            store(routeAttackPos, load(sp20));
                        } else {
                            // collision detected: same as case 0.
                            // jal 0x401e1d58 -> addend=0x000e2258 truetarget=0x401e2258 =
                            // birdCtrlInsertAvoidRoutePoint (the compiler shares this tail with the xzDist<threshold
                            // branch above, which already calls it directly -- same physical jal).
                            ::gamecore::birdCtrlInsertAvoidRoutePoint(obj, reinterpret_cast<vu0::vec4f*>(sp0),
                                                                      forwardDir, reinterpret_cast<void*>(sp20));
                        }
                    }
                }
            } else {
                if (state == 3) {
                    // Compute two vectors and their dot product
                    uint8_t* refV3 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                        static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(data24 + (308 / 4))));

                    vf5 = load(routeAttackPos);
                    vf6 = load(refV3);
                    diff = vsub(vf5, vf6);
                    store(sp30, diff);

                    vf5 = load(routeAttackPos);
                    vf6 = load(bodyData->attackStartPos);
                    diff = vsub(vf5, vf6);
                    store(sp40, diff);

                    sp40[1] = 0.0f;  // 40200e94 swc1 f20,68(sp)
                    sp30[1] = 0.0f;  // 40200e98 swc1 f20,52(sp)

                    // Normalize first vector
                    vf5 = normalize3(load(sp30));  // vrsqrt + vmulq.xyz
                    store(sp30, vf5);

                    // Normalize second vector
                    vf5 = normalize3(load(sp40));  // vrsqrt + vmulq.xyz
                    store(sp40, vf5);

                    // Dot product
                    // 0x401e1bc4: vaddabc.x.x ACC,vf0,vf6 then vmaddabc by vf7.x = 1 -- the x->y->z dot.
                    float dot = dot3(load(sp30), load(sp40));

                    if (dot < 0x1.999998p-5f) {  // 0x3D4CCCCC (0x401e1bd8), one ULP below 0.05f
                        // jal 0x401e1d58 -> addend=0x000e2258 truetarget=0x401e2258 =
                        // birdCtrlInsertAvoidRoutePoint (unconditional jump into the same shared tail block used
                        // by the collision-detected branch above -- same physical jal).
                        ::gamecore::birdCtrlInsertAvoidRoutePoint(obj, reinterpret_cast<vu0::vec4f*>(sp0), forwardDir,
                                                                  reinterpret_cast<void*>(sp20));
                    }
                    // Fall through to final
                }
            }
        }
    }
    // Step 4: Matrix * s1 position → output
    {
        vec4f vf8 = load(routeAttackPos);
        vec4f matCol0 = load(tmp->base.invRotMatrix[0]);
        vec4f matCol1 = load(tmp->base.invRotMatrix[1]);
        vec4f matCol2 = load(tmp->base.invRotMatrix[2]);
        vec4f matCol3 = load(tmp->base.invRotMatrix[3]);

        vec4f result = mat4_mul_vec4(matCol0, matCol1, matCol2, matCol3, vf8);
        store(outPos, result);
    }

    return 1;
}
