#pragma once
#include "camera_collision_decls.h"
#include <cstdint>
#include "../../../manager/collision/clip_collision_direct_dispatch.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../motion/move_ctrl_work_struct.h"

namespace kernel {
struct Mat4;
void iosRotMatrixY(Mat4& out, float angle);
}  // KERNEL 0x4000D018

namespace gamecore {

// Exact port of birdCtrlInsertAvoidRoutePoint (RETAIL GAMECORE 0x40201588)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E2258 -- the sweep table degrees take one multiply by the pi/180 word
// UPGRADED: mods -- birdCtrlInsertAvoidRoutePoint is hookable
inline void birdCtrlInsertAvoidRoutePoint(void* camObj, vec4f* dir, void* colGeom, void* outPos) {
    AOM_MOD_HOOK(birdCtrlInsertAvoidRoutePoint, camObj, dir, colGeom, outPos);
    using namespace vu0;

    uint8_t* const cam = reinterpret_cast<uint8_t*>(camObj);
    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(camObj);
    BirdCtrlWork* const camState = tmp->birdCtrlWork.get();
    uint8_t* const out = reinterpret_cast<uint8_t*>(outPos);
    uint8_t* const camBase = reinterpret_cast<std::uint8_t*>(tmp->passagePos);

    // UNRECOVERABLE: what sp+0 holds when the state-2 arm runs the sweep. 40201670 branches to
    // 402016f8, past the only store to sp+0 (402016f0), so the sweep rotates a stale stack slot whose
    // content depends on earlier calls at this stack depth. CHOICE: the value this function last
    // stored there (zero before the first call). Tie-breaker: it is the only write to that slot the
    // binary itself makes.
    alignas(16) static uint8_t avoidOffset[16] = {};

    const vec4f one = vaddbc_w(VF00, VF00);
    const vec4f prod = vmul(load(dir), load(colGeom));
    vec4f acc = vaddabc_x(VF00, prod);
    acc = vmaddabc_y(acc, one, prod);
    const float approach = vmaddbc_z(acc, one, prod).x;

    const auto distXZ = [tmp, camState]() {
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(tmp->base.layoutClass.addr));
        uint8_t* const pos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layout->posPtr.addr));
        const vec4f d = vsub(load(camState->routeAttackPos), load(pos));
        return vsqrt(ps2_fadd(ps2_fmul(d.x, d.x), ps2_fmul(d.z, d.z)));
    };
    const float radius = ps2_fadd(camState->routeAttackRadius, camState->routeAttackRadiusMargin);

    if (0.0f <= approach) {
        if (radius <= distXZ() && __builtin_bit_cast(float, 0x3F5DB3D7u) <= approach) {
            camState->routeAttackMode = 2;
            transformVectorWithNegation(cam, reinterpret_cast<uint8_t*>(dir), out);
        } else {
            store(avoidOffset, vmulbc_xyz_x(load(dir), qmtc2(radius)));
        }
    } else {
        const float scalar = (radius <= distXZ()) ? -radius : radius;
        store(avoidOffset, vmulbc_xyz_x(load(dir), qmtc2(scalar)));
    }

    const auto heightOffset = [camState]() {
        const float inner = camState->routeAttackRadius;
        return ps2_fmul(ps2_div(camState->routeAttackHeight, inner),
                        ps2_fadd(inner, camState->routeAttackRadiusMargin));
    };
    const float* const sweepDeg = &cameraAvoidSweepDeg();

    // A sweep whose point is blocked from the player or from the anchor tries the next angle; the
    // first clear one is kept.
    int32_t sweep = 0;
    do {
        alignas(16) uint8_t rot[64];
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rot), sweepDeg[sweep] * 0x1.1df46ap-6f);
        vec4f t = mat4_mul_vec4(load(rot), load(rot + 16), load(rot + 32), load(rot + 48), load(avoidOffset));
        t.y = ps2_fadd(t.y, heightOffset());
        store(out, vadd_xyz(load(camBase), t));
        *reinterpret_cast<float*>(out + 12) = 1.0f;

        alignas(16) uint8_t hit[80];
        ::manager::LayoutClass* const layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(tmp->base.layoutClass.addr));
        uintptr_t group = getPathColiGroup(tmp->base.pathWork.addr);
        if (::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(hit),
                                           reinterpret_cast<float*>(static_cast<uintptr_t>(layout->posPtr.addr)),
                                           reinterpret_cast<float*>(out), static_cast<int32_t>(group)) == 0) {
            group = getPathColiGroup(tmp->base.pathWork.addr);
            if (::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(hit), reinterpret_cast<float*>(out),
                                               reinterpret_cast<float*>(camBase), static_cast<int32_t>(group)) == 0)
                break;
        }
        ++sweep;
    } while (sweep < 8);

    if (sweep == 8) {
        *reinterpret_cast<float*>(avoidOffset + 4) =
            ps2_fadd(*reinterpret_cast<float*>(avoidOffset + 4), heightOffset());
        store(out, vadd_xyz(load(camBase), load(avoidOffset)));
        *reinterpret_cast<float*>(out + 12) = 1.0f;
    }

    camState->routeAttackMode = 1;
    store(camState->routeAttackPos, load(out));

    if (addPassageInsertPos(static_cast<uint64_t>(tmp->base.pathWork.addr),
                            static_cast<uint64_t>(reinterpret_cast<uintptr_t>(outPos))) != 0) {
        setRayCutPassageWork(static_cast<int>(tmp->base.pathWork.addr), 0, 0);
    }
}

// Exact port of birdCtrlComputePassageDirs (PREVIEW GAMECORE 0x401E1390)
// Name invented: not in the binary
// UPGRADED: mods -- birdCtrlComputePassageDirs is hookable
inline void birdCtrlComputePassageDirs(void* camObj) {
    AOM_MOD_HOOK(birdCtrlComputePassageDirs, camObj);
    using namespace vu0;

    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(camObj);

    // Load target positions (0x401e139c-0x401e13b8)
    void* target1 = reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.passageWork[0].addr));  // Primary target
    void* target2 = reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.passageWork[1].addr));  // Secondary target

    // Early exit if no primary target (0x401e13a0-0x401e13b0)
    if (target1 == nullptr) {
        BirdCtrlWork* camState = tmp->birdCtrlWork.get();
        camState->routeAttackMode = 0;
        return;
    }

    vec4f dir1, dir2;

    // Compute direction vectors (0x401e13b8-0x401e1450)
    if (target2 != nullptr) {
        // Two-target mode: compute both directions (0x401e13c0-0x401e1400)
        // 402006f0 lw v0,4(t1): the path work pointer, then +0x30.
        uint8_t* pathWork = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->base.pathWork.addr));
        vec4f camPos = load(pathWork + 0x30);

        vec4f tgt1Pos = load(target1);
        dir1 = vsub(tgt1Pos, camPos);

        vec4f tgt2Pos = load(target2);
        dir2 = vsub(tgt2Pos, tgt1Pos);

        // Store primary target position to camObj+0x130
        vec4f tgt1 = load(target1);
        store(tmp->passagePos, tgt1);
    } else {
        // Single-target mode: compute direction from player (0x401e1408-0x401e1450)
        void* playerObj = reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.layoutClass.addr));
        void* playerPosPtr = reinterpret_cast<void*>(
            static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(playerObj)->posPtr.addr));

        vec4f tgt1Pos = load(target1);
        vec4f playerPos = load(playerPosPtr);
        dir1 = vsub(tgt1Pos, playerPos);

        // Copy to dir2 as well
        dir2 = dir1;

        // Store primary target position
        vec4f tgt1 = load(target1);
        store(tmp->passagePos, tgt1);

        // Optional height adjustment (0x401e1434-0x401e1450)
        // 4020075c lw a1,4(t1); lw v1,224(a1)
        uint8_t* pathWork = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->base.pathWork.addr));
        int32_t heightMode = reinterpret_cast<::gamecore::UserPathWork*>(pathWork)->attainMode;
        if (heightMode == 0) {
            BirdCtrlWork* camState = tmp->birdCtrlWork.get();
            float currentHeight = tmp->passagePos[1];
            float heightOffset = camState->stopMotionRoot[1];
            currentHeight += heightOffset;
            tmp->passagePos[1] = currentHeight;
        }
    }

    // Normalize dir1 (0x401e1454-0x401e1484)
    dir1.w = 1.0f;
    vec4f dir1_sq = vmul(dir1, dir1);
    float len1_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(dir1_sq.x, dir1_sq.y), dir1_sq.z);
    float inv_len1 = ::vu0::vrsqrt(::vu0::VF00.w, len1_sq);
    dir1 = ::vu0::vmove_xyz(dir1, ::vu0::vmulq(dir1, inv_len1));

    // Normalize dir2 (0x401e1488-0x401e14a8)
    dir2.w = 1.0f;
    vec4f dir2_sq = vmul(dir2, dir2);
    float len2_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(dir2_sq.x, dir2_sq.y), dir2_sq.z);
    float inv_len2 = ::vu0::vrsqrt(::vu0::VF00.w, len2_sq);
    dir2 = ::vu0::vmove_xyz(dir2, ::vu0::vmulq(dir2, inv_len2));

    // Compute combined direction: (dir1 + dir2) / 2 and normalize (0x401e14ac-0x401e14e4)
    vec4f dirCombined = vadd(dir1, dir2);
    dirCombined.w = 1.0f;
    vec4f dirComb_sq = vmul(dirCombined, dirCombined);
    float lenComb_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(dirComb_sq.x, dirComb_sq.y), dirComb_sq.z);
    float inv_lenComb = ::vu0::vrsqrt(::vu0::VF00.w, lenComb_sq);
    dirCombined = ::vu0::vmove_xyz(dirCombined, ::vu0::vmulq(dirCombined, inv_lenComb));

    // Transform all three directions through camera rotation matrix (0x401e14e8-0x401e156c)
    vec4f* rotMat = reinterpret_cast<vec4f*>(tmp->base.invRotMatrix);  // 4x4 matrix at camObj+0x20
    vec4f row0 = rotMat[0];
    vec4f row1 = rotMat[1];
    vec4f row2 = rotMat[2];
    vec4f row3 = rotMat[3];

    // Transform combined direction → camObj+0xf0
    vec4f acc = vmulabc_x(row0, dirCombined);
    acc = vmaddabc_y(acc, row1, dirCombined);
    acc = vmaddabc_z(acc, row2, dirCombined);
    vec4f transformed_comb = vmaddbc_w(acc, row3, dirCombined);
    store(tmp->bisectDirLocal, transformed_comb);

    // Transform dir1 → camObj+0xe0
    acc = vmulabc_x(row0, dir1);
    acc = vmaddabc_y(acc, row1, dir1);
    acc = vmaddabc_z(acc, row2, dir1);
    vec4f transformed_dir1 = vmaddbc_w(acc, row3, dir1);
    store(tmp->passageDirLocal, transformed_dir1);

    // Transform dir2 → camObj+0x100
    acc = vmulabc_x(row0, dir2);
    acc = vmaddabc_y(acc, row1, dir2);
    acc = vmaddabc_z(acc, row2, dir2);
    vec4f transformed_dir2 = vmaddbc_w(acc, row3, dir2);
    store(tmp->nextLegDirLocal, transformed_dir2);

    // Transform stored target position → camObj+0x110
    vec4f storedTarget = load(tmp->passagePos);
    acc = vmulabc_x(row0, storedTarget);
    acc = vmaddabc_y(acc, row1, storedTarget);
    acc = vmaddabc_z(acc, row2, storedTarget);
    vec4f transformed_target = vmaddbc_w(acc, row3, storedTarget);
    store(tmp->passagePosLocal, transformed_target);

    // Transform player position → camObj+0x120
    void* playerObj = reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.layoutClass.addr));
    void* playerPosPtr = reinterpret_cast<void*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(playerObj)->posPtr.addr));
    vec4f playerPos = load(playerPosPtr);
    acc = vmulabc_x(row0, playerPos);
    acc = vmaddabc_y(acc, row1, playerPos);
    acc = vmaddabc_z(acc, row2, playerPos);
    vec4f transformed_player = vmaddbc_w(acc, row3, playerPos);
    store(tmp->ownerPosLocal, transformed_player);

    // Normalize all transformed vectors (0x401e15d4-0x401e163c)
    // Normalize transformed_comb
    vec4f trans_comb = load(tmp->bisectDirLocal);
    vec4f tcomb_sq = vmul(trans_comb, trans_comb);
    float tcomb_len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(tcomb_sq.x, tcomb_sq.y), tcomb_sq.z);
    float inv_tcomb = ::vu0::vrsqrt(::vu0::VF00.w, tcomb_len_sq);
    trans_comb = ::vu0::vmove_xyz(trans_comb, ::vu0::vmulq(trans_comb, inv_tcomb));
    store(tmp->bisectDirLocal, trans_comb);

    // Normalize transformed_dir1
    vec4f trans_d1 = load(tmp->passageDirLocal);
    vec4f td1_sq = vmul(trans_d1, trans_d1);
    float td1_len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(td1_sq.x, td1_sq.y), td1_sq.z);
    float inv_td1 = ::vu0::vrsqrt(::vu0::VF00.w, td1_len_sq);
    trans_d1 = ::vu0::vmove_xyz(trans_d1, ::vu0::vmulq(trans_d1, inv_td1));
    store(tmp->passageDirLocal, trans_d1);

    // Normalize transformed_dir2
    vec4f trans_d2 = load(tmp->nextLegDirLocal);
    vec4f td2_sq = vmul(trans_d2, trans_d2);
    float td2_len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(td2_sq.x, td2_sq.y), td2_sq.z);
    float inv_td2 = ::vu0::vrsqrt(::vu0::VF00.w, td2_len_sq);
    trans_d2 = ::vu0::vmove_xyz(trans_d2, ::vu0::vmulq(trans_d2, inv_td2));
    store(tmp->nextLegDirLocal, trans_d2);

    getTurnAndPitchFromDir(tmp->passageDirLocal,  // in   (a0, 0x401e1518)
                           &tmp->passageTurn,     // out1 (a1, 0x401e1648)
                           &tmp->passagePitch     // out2 (a2, 0x401e1640)
    );
}

inline float calcAngleTime(float, float, float, float);
// Exact port of cameraIterativeAdjust (PREVIEW GAMECORE 0x401E25A8)
// Name invented: not in the binary
// UPGRADED: mods -- cameraIterativeAdjust is hookable
inline void cameraIterativeAdjust(void* outPos, void* startPos, void* dirVec, void* camObj) {
    AOM_MOD_HOOK(cameraIterativeAdjust, outPos, startPos, dirVec, camObj);
    using namespace vu0;

    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(camObj);
    BirdCtrlWork* camState = tmp->birdCtrlWork.get();

    // Initial distance computation (0x401e2604-0x401e2644)
    vec4f vStart = load(startPos);
    vec4f vTarget = load(tmp->ownerPosLocal);
    vec4f vDist = vsub(vStart, vTarget);
    float distSq = ::vu0::dot3(vDist, vDist);
    float dist = ::vu0::vsqrt(distSq);
    float maxDist = camState->moveSpeed;
    float distRatio = ::vu0::ps2_div(dist, maxDist);

    // Normalize direction vector (0x401e2648-0x401e2668)
    vec4f vDir = load(reinterpret_cast<uint8_t*>(&vDist));
    vec4f vDir_sq = vmul(vDir, vDir);
    float len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vDir_sq.x, vDir_sq.y), vDir_sq.z);
    float inv_len = ::vu0::vrsqrt(::vu0::VF00.w, len_sq);
    vDir = ::vu0::vmove_xyz(vDir, ::vu0::vmulq(vDir, inv_len));

    // Dot product with input direction (0x401e266c-0x401e268c)
    vec4f vInput = load(dirVec);
    vec4f vProd = vmul(vDir, vInput);
    float dot1 = ::vu0::ps2_fadd(::vu0::ps2_fadd(vProd.x, vProd.y), vProd.z);

    // Compute combined direction and normalize (0x401e2690-0x401e26c4)
    vec4f vCombined = vadd(vDir, vInput);
    vec4f vComb_sq = vmul(vCombined, vCombined);
    float comb_len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vComb_sq.x, vComb_sq.y), vComb_sq.z);
    float inv_comb_len = ::vu0::vrsqrt(::vu0::VF00.w, comb_len_sq);
    vCombined = ::vu0::vmove_xyz(vCombined, ::vu0::vmulq(vCombined, inv_comb_len));

    // Dot product of combined with input (0x401e26c8-0x401e26e8)
    vec4f vProd2 = vmul(vCombined, vInput);
    float dot2 = ::vu0::ps2_fadd(::vu0::ps2_fadd(vProd2.x, vProd2.y), vProd2.z);

    // Compute adjustment ratio (0x401e26ec-0x401e2704)
    float adjustRatio = ::vu0::ps2_div((dist * dot1), dot2);
    float negAdjust = -adjustRatio;

    // Scale combined direction by negative adjustment (0x401e2708-0x401e2714)
    vec4f vScaleVec = {negAdjust, 0, 0, 0};
    vec4f vAdjusted = vmulbc_x(vCombined, vScaleVec);

    // Store initial position (0x401e2718-0x401e2730)
    vec4f vInitial = load(startPos);
    store(outPos, vInitial);
    float absAdjustRatio = std::fabs(adjustRatio);  // 0x401e271c abs.s f23,f23,f0

    float refAngle1 = 0.0f;  // sp+176
    float refAngle2 = 0.0f;  // sp+180
    getTurnAndPitchFromDir(reinterpret_cast<const float*>(dirVec), &refAngle1, &refAngle2);

    const float stepInit = 0.19999999f;  // 0x3E4CCCCC @ 0x401e2734
    const float stepInc = 0.099999994f;  // 0x3DCCCCCC @ 0x401e28b8
    const float stepMax = 0.79999995f;   // 0x3F4CCCCC @ 0x401e28c4
    const float minThreshold = 2.0f;     // 0x40000000 @ 0x401e2748 (exact)
    float step = stepInit;

    // Iterative loop (0x401e2758-0x401e28dc)
    while (true) {
        // Compute test ratio (0x401e2758-0x401e276c)
        float testRatio = ::vu0::ps2_div(absAdjustRatio * step, maxDist);

        if (testRatio < minThreshold) {
            step += stepInc;
            if (step > stepMax)
                break;
            continue;
        }
        if ((distRatio - testRatio) < minThreshold) {
            step += stepInc;
            if (step > stepMax)
                break;
            continue;
        }

        // Scale adjustment by step (0x401e278c-0x401e27ac)
        vec4f vStepVec = {step, 0, 0, 0};
        vec4f vStepAdjust = vmulbc_x(vAdjusted, vStepVec);
        vec4f vTestPos = vadd(vStepAdjust, vStart);

        // Compute direction to target and normalize (0x401e27b0-0x401e27e0)
        vec4f vTestDir = vsub(vTestPos, vTarget);
        vec4f vTestDir_sq = vmul(vTestDir, vTestDir);
        float testDir_len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vTestDir_sq.x, vTestDir_sq.y), vTestDir_sq.z);
        float inv_testDir_len = ::vu0::vrsqrt(::vu0::VF00.w, testDir_len_sq);
        vTestDir = ::vu0::vmove_xyz(vTestDir, ::vu0::vmulq(vTestDir, inv_testDir_len));

        // 0x401e27e4-0x401e27f0: a0 = s2 = sp+64, the NORMALIZED TEST DIRECTION just written at
        // 0x401e27e0; a1 = sp+184; a2 = sp+188.  The shape is (dirIn, out1, out2) — the old call
        // passed (out1, out2, dirIn).
        float angle1 = 0.0f;  // sp+184
        float angle2 = 0.0f;  // sp+188
        getTurnAndPitchFromDir(reinterpret_cast<const float*>(&vTestDir), &angle1, &angle2);

        float rangeCheck1 =
            calcAngleTime(angle1 - refAngle1, tmp->rotQuatTurn, camState->maxTurnRate, camState->rotInterpTime);
        float rangeCheck2 =
            calcAngleTime(angle2 - refAngle2, tmp->rotQuatPitch, camState->maxPitchRate, camState->rotInterpTime);

        // 0x401e2838 `c.olt.s f20,f21` + `bc1f 0x401e28b8` and 0x401e2844 `c.olt.s f0,f21` +
        // `bc1f 0x401e28b8`: the body runs only when BOTH results are LESS THAN testRatio.
        // The old test was `>=` on both.
        if (rangeCheck1 < testRatio && rangeCheck2 < testRatio) {
            // Transform test position and check collision (0x401e2850-0x401e28a0).
            // 0x401e2858 `swc1 f0,60(sp)` writes the 1.0f into the STORED test position at
            // sp+48+12, i.e. vTestPos.w — 0x401e285c then reloads all four lanes from sp+48.
            vTestPos.w = 1.0f;
            vec4f* rotMat = reinterpret_cast<vec4f*>(tmp->base.rotMatrix);
            vec4f vTestFinal = load(reinterpret_cast<uint8_t*>(&vTestPos));

            vec4f acc = vmulabc_x(rotMat[0], vTestFinal);
            acc = vmaddabc_y(acc, rotMat[1], vTestFinal);
            acc = vmaddabc_z(acc, rotMat[2], vTestFinal);
            vec4f vTransformed = vmaddbc_w(acc, rotMat[3], vTestFinal);

            uint8_t collisionBuf[80];
            void* playerObj = reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.layoutClass.addr));
            void* colGeomPtr = reinterpret_cast<void*>(
                static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(playerObj)->posPtr.addr));
            // reloc 0x401e289c R_MIPS_LO16 gcGlobalVar symBase=0x40209000 truetarget=0x402092b4
            int32_t globalTable = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));

            std::int32_t collision = static_cast<std::int32_t>(::manager::ClipCollisionDirect(
                reinterpret_cast<int32_t*>(collisionBuf), reinterpret_cast<float*>(colGeomPtr),
                reinterpret_cast<float*>(&vTransformed), globalTable));

            // If no collision, use this position and exit (0x401e28a0-0x401e28b0)
            if (collision == 0) {
                store(outPos, vTestPos);
                return;
            }
        }

        // Increment step and continue (0x401e28b8-0x401e28dc)
        step += stepInc;
        if (step > stepMax) {
            break;
        }
    }

    // If loop exits without finding valid position, output remains as initial start position
}
}  // namespace gamecore
