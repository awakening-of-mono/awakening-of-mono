#pragma once
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "../nico/nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"

namespace gamecore {

// The constraint argument nico_execPlayerMantle builds on its frame for each of the first two chains and
// nico_playerMantleOverBodyConstraint reads through clothParams.
struct MantleClothParams {   // guess
    float boneAOffsetZ;      // TransLocal z for bone[10]  // guess
    float boneBOffsetZ;      // TransLocal z for bone[0]  // guess
    float pushA;             // guess
    float pushB;             // guess
    std::int16_t side;       // guess
    std::int16_t boneARotX;  // guess
    std::int16_t boneBRotX;  // guess
};
static_assert(offsetof(MantleClothParams, boneAOffsetZ) == 0x0);
static_assert(offsetof(MantleClothParams, boneBOffsetZ) == 0x4);
static_assert(offsetof(MantleClothParams, pushA) == 0x8);
static_assert(offsetof(MantleClothParams, pushB) == 0xC);
static_assert(offsetof(MantleClothParams, side) == 0x10);
static_assert(offsetof(MantleClothParams, boneARotX) == 0x12);
static_assert(offsetof(MantleClothParams, boneBRotX) == 0x14);

// Exact port of nico_execPlayerMantle (RETAIL GAMECORE 0x4017E920)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40174EA0 -- clears the cloth collision cells unless the layout's +0x194 object is in state 1, and the first segment's second flag is 0xF800
// UPGRADED: mods -- nico_execPlayerMantle is hookable
inline void nico_execPlayerMantle(int32_t objHandle, float dt, float param2, int32_t targetParam, int32_t unusedFlag) {
    AOM_MOD_HOOK(nico_execPlayerMantle, objHandle, dt, param2, targetParam, unusedFlag);

    // Cloth physics constants from binary
    constexpr float CLOTH_VAL_A = -0.03f;                 // 0xbcf5c28f (f25)
    constexpr float CLOTH_VAL_B = -0x1.9999980000000p-5;  // 0xbd4ccccc (f22)
    constexpr float CLOTH_VAL_C = -0.08f;                 // 0xbda3d70a (f27)
    constexpr float CLOTH_VAL_D = -0x1.9999980000000p-4;  // 0xbdcccccc (f26)
    constexpr float CLOTH_VAL_E = 0.12f;                  // 0x3df5c28f (f23)
    constexpr float CLOTH_VAL_F = 0x1.1eb8500000000p-3;   // 0x3e0f5c28 (f24)
    constexpr uint32_t MANTLE_CONSTRAINT_CB = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::
            nico_playerMantleOverBodyConstraint);  // s5(0x40180000)-0x29F8 = nico_playerMantleOverBodyConstraint

    std::int32_t clothSegment = 0;
    ::manager::LayoutClass* const mantleLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    uint8_t* mantleLayoutBytes = reinterpret_cast<uint8_t*>(mantleLayout);
    ::manager::ClothWork* const clothWorkPtr = mantleLayout->clothWork.get();  // lw v0,376(s2)
    const uint32_t linked = mantleLayout->aliasTarget.addr;
    std::int32_t chainsLeft = static_cast<std::int32_t>(clothWorkPtr->chainCount);  // Node count
    int chainAddr = static_cast<int>(clothWorkPtr->chains.addr);                    // First cloth node
    uint8_t* const lc = mantleLayoutBytes;
    if (linked != 0) {
        ::manager::CharacterClass* const rc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(linked));
        if (rc != nullptr && rc->demoMotionMode != 1) {
            mantleDemoCollisionNeg() = 0;
            mantleDemoCollisionPos() = 0;
        }
    }

    if (0 < chainsLeft) {
        do {
            if (clothSegment == 0) {
                // First cloth segment parameters
                MantleClothParams paramsA;
                paramsA.boneAOffsetZ = CLOTH_VAL_A;  // 0xbcf5c28f
                paramsA.boneBOffsetZ = CLOTH_VAL_B;  // 0xbd4ccccc
                paramsA.pushA = CLOTH_VAL_C;         // 0xbda3d70a
                paramsA.pushB = CLOTH_VAL_D;         // 0xbdcccccc
                paramsA.side = -1;
                paramsA.boneARotX = -0x800;
                paramsA.boneBRotX = -0x1000;

                manager::getClothDynamics(dt, param2,
                                          ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chainAddr)), lc,
                                          targetParam, MANTLE_CONSTRAINT_CB, &paramsA);
                clothSegment = 1;
            } else if (clothSegment == 1) {
                // Second cloth segment parameters
                MantleClothParams paramsB;
                paramsB.boneAOffsetZ = 0.0f;
                paramsB.boneBOffsetZ = CLOTH_VAL_B;  // 0xbd4ccccc
                paramsB.pushA = CLOTH_VAL_F;         // 0x3e0f5c28
                paramsB.pushB = CLOTH_VAL_E;         // 0x3df5c28f
                paramsB.side = 1;
                paramsB.boneARotX = -0x800;
                paramsB.boneBRotX = 0x0c00;

                manager::getClothDynamics(dt, param2,
                                          ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chainAddr)), lc,
                                          targetParam, MANTLE_CONSTRAINT_CB, &paramsB);
                clothSegment = 2;
            } else {
                clothSegment = clothSegment + 1;
            }
            chainAddr = chainAddr + 0x90;  // Next cloth node (stride 0x90)
        } while (clothSegment < chainsLeft);
    }
}

extern "C" int aomcc_cloth_demoCollision(uint32_t fnAddr, uint8_t* pos, uint32_t arg,
                                         uint8_t* anchor);  // link_bridges.h

// Exact port of nico_playerMantleOverBodyConstraint (RETAIL GAMECORE 0x4017D608)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40174268 -- the scratch vector is 0x4022D890, and each relaxed node goes to the demo-addition collision picked by the sign of params+0x10
// UPGRADED: mods -- nico_playerMantleOverBodyConstraint is hookable
inline void nico_playerMantleOverBodyConstraint(uint8_t* clothNode, uint8_t* objData, const void* clothParams) {
    AOM_MOD_HOOK(nico_playerMantleOverBodyConstraint, clothNode, objData, clothParams);
    using vu0::vec4f;
    using vu0::vec4i;

    using ::kernel::ps2mem::ps2ptr;

    // clothParams is a HOST pointer (do NOT truncate).
    const MantleClothParams* const CP = static_cast<const MantleClothParams*>(clothParams);

    // 608-byte sp-relative scratch frame (host equivalent of the PS2 stack).
    // Zero-init: the s8/invS8 slots written only in the vBt.z>=0 arm are provably
    // never read in the skip arm, so zeroing is behaviorally faithful (avoids UB).
    alignas(16) uint8_t fr[608] = {0};
    // RETAIL GAMECORE .data scratch 0x4022D890 = (0,0,0,1); the binary writes .y, then reads the vector.
    constexpr uint32_t GS = cell::gamecore::mantleConstraintScratch;

    int32_t def = *reinterpret_cast<int32_t*>(clothNode);                            // s1
    int32_t P = reinterpret_cast<const ::manager::ClothChain*>(clothNode)->strands;  // a0 (strand records, stride 0x18)
    int32_t rows =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->strandCount;  // N1
    int32_t cols =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->nodeCount;  // N2

    // ===================== STAGE 1: shear / structural relax ================
    if (rows > 1) {                                            // 0x4017d668
        int32_t backRowOffset = rows * 36 - 72;                // rowTable index (back), down
        int32_t backRecBase = P + rows * 24 - 32;              // back-pair rec base (pC/pD)
        int32_t frontRecBase = P + 40;                         // front-pair rec base (pB)
        int32_t s2idx = 0;                                     // rowTable index (front), up
        for (int32_t outer = rows - 1; outer != 0; --outer) {  // 0x4017d6b0
            int32_t rowTable =
                ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->strandAnchorTable;
            int32_t innerCnt = (cols - 1) - 1;  // t3 = cols-2
            int32_t pA = *ps2ptr<int32_t>(static_cast<uint32_t>(frontRecBase - 24));
            int32_t recBack =
                ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(rowTable + backRowOffset))
                    ->nextStrandLimits.addr;
            int32_t recFwd = ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(rowTable + s2idx))
                                 ->nextStrandLimits.addr;
            int32_t nodeA = pA + 16;
            int32_t pB = *ps2ptr<int32_t>(static_cast<uint32_t>(frontRecBase));
            int32_t pC = *ps2ptr<int32_t>(static_cast<uint32_t>(backRecBase + 24));
            int32_t pD = *ps2ptr<int32_t>(static_cast<uint32_t>(backRecBase));
            int32_t nodeB = pB + 16;
            int32_t nodeC = pC + 16;
            float fwdInvLen = ps2ptr<const ::manager::ClothSegmentLimit>(static_cast<uint32_t>(recFwd))->invLength,
                  fwdLen = ps2ptr<const ::manager::ClothSegmentLimit>(static_cast<uint32_t>(recFwd))->length;
            float backInvLen = ps2ptr<const ::manager::ClothSegmentLimit>(static_cast<uint32_t>(recBack))->invLength,
                  backLen = ps2ptr<const ::manager::ClothSegmentLimit>(static_cast<uint32_t>(recBack))->length;
            if (innerCnt != -1) {  // 0x4017d6f4
                int32_t pd = pD + 16;
                for (int32_t nodesLeft = innerCnt;;) {  // 0x4017d708
                    // front pair: pull pB toward pA
                    vec4f b1 = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeA))),
                          posB = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeB)));
                    const vec4f d1 = vu0::vsub(posB, b1);
                    const float inv1 = vu0::vrsqrt(vu0::VF00.w, vu0::dot3(d1, d1));  // 0x4017d728
                    if (inv1 < fwdInvLen) {
                        const float k = vu0::ps2_fmul(fwdLen, inv1);
                        vu0::store(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeB)),
                                   vu0::vadd_xyz(b1, vu0::vmulbc_xyz_x(d1, vu0::qmtc2(k))));
                    }
                    // back pair: pull pD toward pC
                    vec4f cC = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(nodeC))),
                          dD = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(pd)));
                    const vec4f d2 = vu0::vsub(dD, cC);
                    const float inv2 = vu0::vrsqrt(vu0::VF00.w, vu0::dot3(d2, d2));  // 0x4017d780
                    if (inv2 < backInvLen) {
                        const float k = vu0::ps2_fmul(backLen, inv2);
                        vu0::store(ps2ptr<uint8_t>(static_cast<uint32_t>(pd)),
                                   vu0::vadd_xyz(cC, vu0::vmulbc_xyz_x(d2, vu0::qmtc2(k))));
                    }
                    nodeA += 16;
                    nodeB += 16;
                    nodeC += 16;
                    pd += 16;
                    if (--nodesLeft == -1)
                        break;
                }
            }
            backRowOffset -= 36;
            backRecBase -= 24;
            frontRecBase += 24;
            s2idx += 36;
        }
    }

    // ===================== STAGE 2: over-body push-out frame ================
    int32_t palette = static_cast<int32_t>(
        reinterpret_cast<const ::manager::LayoutClass*>(objData)->nodeMatrices2.addr);  // 0x4017d814 bone-world palette
    float sideOffset = static_cast<float>(CP->side) * 0x1.999998p-3f;                   // side * 0x3E4CCCCC
    float pushA = CP->pushA;
    float pushB = CP->pushB;
    float boneDist = 0.0f;  // dist (0x4017d804)

    // mA = rotX(boneARotX) . TransLocal(0,0,boneAOffsetZ) . bone[10];  mB likewise / bone[0]
    ::kernel::iosTransMatrixF(
        *reinterpret_cast<::kernel::Mat4*>(fr + 0xa0),
        *reinterpret_cast<const ::kernel::Mat4*>(ps2ptr<uint8_t>(static_cast<uint32_t>(palette + 0x280))), 0.0f, 0.0f,
        CP->boneAOffsetZ);  // 0x4017d83c
    ::kernel::iosTransMatrixF(
        *reinterpret_cast<::kernel::Mat4*>(fr + 0xe0),
        *reinterpret_cast<const ::kernel::Mat4*>(ps2ptr<uint8_t>(static_cast<uint32_t>(palette + 0x000))), 0.0f, 0.0f,
        CP->boneBOffsetZ);  // 0x4017d85c
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(fr + 0xa0),
                                    *reinterpret_cast<const ::kernel::Mat4*>(fr + 0xa0),
                                    CP->boneARotX);  // 0x4017d86c
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(fr + 0xe0),
                                    *reinterpret_cast<const ::kernel::Mat4*>(fr + 0xe0),
                                    CP->boneBRotX);  // 0x4017d87c

    *ps2ptr<float>(GS + 4u) = pushA;
    vec4f vA = vu0::mat4_mul_vec4(vu0::load(fr + 0xa0), vu0::load(fr + 0xa0 + 16), vu0::load(fr + 0xa0 + 32),
                                  vu0::load(fr + 0xa0 + 48), vu0::load(ps2ptr<uint8_t>(GS)));
    vu0::store(fr + 0x10, vA);  // 0x4017d888
    *ps2ptr<float>(GS + 4u) = pushB;
    vec4f vB = vu0::mat4_mul_vec4(vu0::load(fr + 0xe0), vu0::load(fr + 0xe0 + 16), vu0::load(fr + 0xe0 + 32),
                                  vu0::load(fr + 0xe0 + 48), vu0::load(ps2ptr<uint8_t>(GS)));
    vu0::store(fr + 0x00, vB);  // 0x4017d8b4

    {  // rigid inverse of 0xa0 into 0x120 via the MMI 4x4 transpose, invMA (transient) 0x4017d8e4
        const uint8_t* const src = fr + 0xa0;
        uint8_t* const dst = fr + 0x120;
        vec4i t0 = vu0::load_i(src), t1 = vu0::load_i(src + 16), t2 = vu0::load_i(src + 32);
        vec4f t = vu0::load(src + 48);                           // row3 (translation)
        vec4i t3 = {0, 0, 0, static_cast<int32_t>(0x3f800000)};  // qmfc2(vf0)=(0,0,0,1)
        vec4i q4 = vu0::pextlw(t1, t0), q5 = vu0::pextuw(t1, t0);
        vec4i q6 = vu0::pextlw(t3, t2), q7 = vu0::pextuw(t3, t2);
        vec4f c0 = __builtin_bit_cast(vec4f, vu0::pcpyld(q6, q4));  // (r0.x,r1.x,r2.x,0)
        vec4f c1 = __builtin_bit_cast(vec4f, vu0::pcpyud(q4, q6));  // (r0.y,r1.y,r2.y,0)
        vec4f c2 = __builtin_bit_cast(vec4f, vu0::pcpyld(q7, q5));  // (r0.z,r1.z,r2.z,0)
        vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        vec4f itr = {nt.x * c0.x + nt.y * c1.x + nt.z * c2.x, nt.x * c0.y + nt.y * c1.y + nt.z * c2.y,
                     nt.x * c0.z + nt.y * c1.z + nt.z * c2.z, 1.0f};
        vu0::store(dst, c0);
        vu0::store(dst + 16, c1);
        vu0::store(dst + 32, c2);
        vu0::store(dst + 48, itr);
    }
    vec4f vBt = vu0::mat4_mul_vec4(vu0::load(fr + 0x120), vu0::load(fr + 0x120 + 16), vu0::load(fr + 0x120 + 32),
                                   vu0::load(fr + 0x120 + 48), vB);
    vu0::store(fr + 0x160, vBt);  // 0x4017d958

    // ---- AOM_DIAG_MANTLE verify probe (b): per-call vBt.z sign gate ----
    static const bool s_diagMantle = AOM_DBG_ON(DiagMantle);
    if (s_diagMantle) {
        AOM_DBG_ERR("[mantle-q] node=0x%08x vBt.z=%.5f -> %s\n",
                    static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(clothNode)), static_cast<double>(vBt.z),
                    (vBt.z < 0.0f) ? "FRONT(skip s8)" : "BACK(build s8)");
    }

    if (!(vBt.z < 0.0f)) {  // 0x4017d988 (tests vBt.z, +8!)
        vec4f mBnegX = vu0::mat4_mul_vec4(vu0::load(fr + 0xe0), vu0::load(fr + 0xe0 + 16), vu0::load(fr + 0xe0 + 32),
                                          vu0::load(fr + 0xe0 + 48), {-1.0f, 0.0f, 0.0f, 0.0f});
        vu0::store(fr + 0x190, mBnegX);
        vec4f mAposX = vu0::mat4_mul_vec4(vu0::load(fr + 0xa0), vu0::load(fr + 0xa0 + 16), vu0::load(fr + 0xa0 + 32),
                                          vu0::load(fr + 0xa0 + 48), {1.0f, 0.0f, 0.0f, 0.0f});
        vu0::store(fr + 0x1a0, mAposX);
        vec4f sumV = vu0::vadd_xyz(mBnegX, mAposX);  // 0x4017da04 vadd.xyz
        vu0::store(fr + 0x190, sumV);
        vec4f diffV = vu0::vmove_xyz(vA, vu0::vsub(vA, vB));  // 0x4017da18 vsub.xyz
        vu0::store(fr + 0x170, diffV);
        vec4f basisRef = vu0::cross3(sumV, diffV);
        vu0::store(fr + 0x180, basisRef);              // 0x4017da38
        vec4f basisDir = vu0::cross3(sumV, basisRef);  // 0x4017da3c
        basisDir = vu0::normalize3(basisDir);          // 0x4017da68 vrsqrt + vmulq.xyz
        vu0::store(fr + 0x170, basisDir);
        basisRef = vu0::normalize3(basisRef);  // 0x4017da8c
        vu0::store(fr + 0x180, basisRef);
        const vec4f dBA = vu0::vsub(vB, vA);
        boneDist = vu0::vsqrt(vu0::dot3(dBA, dBA));  // 0x4017dab8 dist
        // quat = GetQuaternionByAxisDirZY(dir=basisDir, ref=basisRef); then s8 frame.
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(fr + 0x1b0),
                                           reinterpret_cast<const float*>(fr + 0x170),
                                           reinterpret_cast<const float*>(fr + 0x180));  // 0x4017dad4
        // ---- AOM_DIAG_MANTLE verify probe (b): degeneracy + resulting s8 quat ----
        if (s_diagMantle) {
            vec4f brPre = vu0::cross3(sumV, diffV);  // |basisRef| BEFORE normalize
            float brLen = vu0::vsqrt(brPre.x * brPre.x + brPre.y * brPre.y + brPre.z * brPre.z);
            const float qS = vu0::vrsqrt(1.0f, sumV.x * sumV.x + sumV.y * sumV.y + sumV.z * sumV.z);
            const float qD = vu0::vrsqrt(1.0f, diffV.x * diffV.x + diffV.y * diffV.y + diffV.z * diffV.z);
            vec4f sN = {sumV.x * qS, sumV.y * qS, sumV.z * qS, sumV.w},
                  dN = {diffV.x * qD, diffV.y * qD, diffV.z * qD, diffV.w};
            float dotSD = sN.x * dN.x + sN.y * dN.y + sN.z * dN.z;  // ->+-1 at degeneracy
            vec4f q1b0 = vu0::load(fr + 0x1b0);
            float qn = ::vu0::ps2_sqrt(q1b0.x * q1b0.x + q1b0.y * q1b0.y + q1b0.z * q1b0.z + q1b0.w * q1b0.w);
            AOM_DBG_ERR("[mantle-q] node=0x%08x |basisRef|=%.6f dotSD=%.6f "
                        "quat=(%.5f,%.5f,%.5f,%.5f) |q|=%.6f\n",
                        static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(clothNode)), static_cast<double>(brLen),
                        static_cast<double>(dotSD), static_cast<double>(q1b0.x), static_cast<double>(q1b0.y),
                        static_cast<double>(q1b0.z), static_cast<double>(q1b0.w), static_cast<double>(qn));
        }
        {
            vec4f r0, r1, r2;
            vu0::quat_matrix_rows(vu0::load(fr + 0x1b0), r0, r1, r2);  // 0x4017dae4..a8
            vu0::store(fr + 0x20, r0);
            vu0::store(fr + 0x30, r1);
            vu0::store(fr + 0x40, r2);
        }
        vu0::store(fr + 0x50, {vA.x, vA.y, vA.z, 1.0f});  // s8.row3 (clobbered next)
        *ps2ptr<float>(GS + 4u) = -sideOffset;
        vu0::store(fr + 0x50, vu0::mat4_mul_vec4(vu0::load(fr + 0x20), vu0::load(fr + 0x20 + 16),
                                                 vu0::load(fr + 0x20 + 32), vu0::load(fr + 0x20 + 48),
                                                 vu0::load(ps2ptr<uint8_t>(GS))));  // pushTargetA -> s8.row3 0x4017db60
    }
    // ---- join 0x4017db9c (both arms) ----
    vu0::store(fr + 0xd0, vu0::mat4_mul_vec4(vu0::load(fr + 0xa0), vu0::load(fr + 0xa0 + 16), vu0::load(fr + 0xa0 + 32),
                                             vu0::load(fr + 0xa0 + 48),
                                             {0.0f, pushA - sideOffset, 0.0f, 1.0f}));  // ptA -> mA.row3 0x4017db9c
    vu0::store(fr + 0x110, vu0::mat4_mul_vec4(vu0::load(fr + 0xe0), vu0::load(fr + 0xe0 + 16),
                                              vu0::load(fr + 0xe0 + 32), vu0::load(fr + 0xe0 + 48),
                                              {0.0f, pushB - sideOffset, 0.0f, 1.0f}));  // ptB -> mB.row3 0x4017dbe8
    {  // rigid inverse of 0xa0 into 0x140 via the MMI 4x4 transpose, invMA (shifted) 0x4017dc30
        const uint8_t* const src = fr + 0xa0;
        uint8_t* const dst = fr + 0x140;
        vec4i t0 = vu0::load_i(src), t1 = vu0::load_i(src + 16), t2 = vu0::load_i(src + 32);
        vec4f t = vu0::load(src + 48);                           // row3 (translation)
        vec4i t3 = {0, 0, 0, static_cast<int32_t>(0x3f800000)};  // qmfc2(vf0)=(0,0,0,1)
        vec4i q4 = vu0::pextlw(t1, t0), q5 = vu0::pextuw(t1, t0);
        vec4i q6 = vu0::pextlw(t3, t2), q7 = vu0::pextuw(t3, t2);
        vec4f c0 = __builtin_bit_cast(vec4f, vu0::pcpyld(q6, q4));  // (r0.x,r1.x,r2.x,0)
        vec4f c1 = __builtin_bit_cast(vec4f, vu0::pcpyud(q4, q6));  // (r0.y,r1.y,r2.y,0)
        vec4f c2 = __builtin_bit_cast(vec4f, vu0::pcpyld(q7, q5));  // (r0.z,r1.z,r2.z,0)
        vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        vec4f itr = {nt.x * c0.x + nt.y * c1.x + nt.z * c2.x, nt.x * c0.y + nt.y * c1.y + nt.z * c2.y,
                     nt.x * c0.z + nt.y * c1.z + nt.z * c2.z, 1.0f};
        vu0::store(dst, c0);
        vu0::store(dst + 16, c1);
        vu0::store(dst + 32, c2);
        vu0::store(dst + 48, itr);
    }
    {  // rigid inverse of 0xe0 into 0x180 via the MMI 4x4 transpose, invMB (shifted) 0x4017dca8
        const uint8_t* const src = fr + 0xe0;
        uint8_t* const dst = fr + 0x180;
        vec4i t0 = vu0::load_i(src), t1 = vu0::load_i(src + 16), t2 = vu0::load_i(src + 32);
        vec4f t = vu0::load(src + 48);                           // row3 (translation)
        vec4i t3 = {0, 0, 0, static_cast<int32_t>(0x3f800000)};  // qmfc2(vf0)=(0,0,0,1)
        vec4i q4 = vu0::pextlw(t1, t0), q5 = vu0::pextuw(t1, t0);
        vec4i q6 = vu0::pextlw(t3, t2), q7 = vu0::pextuw(t3, t2);
        vec4f c0 = __builtin_bit_cast(vec4f, vu0::pcpyld(q6, q4));  // (r0.x,r1.x,r2.x,0)
        vec4f c1 = __builtin_bit_cast(vec4f, vu0::pcpyud(q4, q6));  // (r0.y,r1.y,r2.y,0)
        vec4f c2 = __builtin_bit_cast(vec4f, vu0::pcpyld(q7, q5));  // (r0.z,r1.z,r2.z,0)
        vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        vec4f itr = {nt.x * c0.x + nt.y * c1.x + nt.z * c2.x, nt.x * c0.y + nt.y * c1.y + nt.z * c2.y,
                     nt.x * c0.z + nt.y * c1.z + nt.z * c2.z, 1.0f};
        vu0::store(dst, c0);
        vu0::store(dst + 16, c1);
        vu0::store(dst + 32, c2);
        vu0::store(dst + 48, itr);
    }
    {  // rigid inverse of 0x20 into 0x60 via the MMI 4x4 transpose, invS8 (shifted) 0x4017dd1c
        const uint8_t* const src = fr + 0x20;
        uint8_t* const dst = fr + 0x60;
        vec4i t0 = vu0::load_i(src), t1 = vu0::load_i(src + 16), t2 = vu0::load_i(src + 32);
        vec4f t = vu0::load(src + 48);                           // row3 (translation)
        vec4i t3 = {0, 0, 0, static_cast<int32_t>(0x3f800000)};  // qmfc2(vf0)=(0,0,0,1)
        vec4i q4 = vu0::pextlw(t1, t0), q5 = vu0::pextuw(t1, t0);
        vec4i q6 = vu0::pextlw(t3, t2), q7 = vu0::pextuw(t3, t2);
        vec4f c0 = __builtin_bit_cast(vec4f, vu0::pcpyld(q6, q4));  // (r0.x,r1.x,r2.x,0)
        vec4f c1 = __builtin_bit_cast(vec4f, vu0::pcpyud(q4, q6));  // (r0.y,r1.y,r2.y,0)
        vec4f c2 = __builtin_bit_cast(vec4f, vu0::pcpyld(q7, q5));  // (r0.z,r1.z,r2.z,0)
        vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        vec4f itr = {nt.x * c0.x + nt.y * c1.x + nt.z * c2.x, nt.x * c0.y + nt.y * c1.y + nt.z * c2.y,
                     nt.x * c0.z + nt.y * c1.z + nt.z * c2.z, 1.0f};
        vu0::store(dst, c0);
        vu0::store(dst + 16, c1);
        vu0::store(dst + 32, c2);
        vu0::store(dst + 48, itr);
    }
    // 0x4017dd98: params+0x10 > 0 takes *0x4022D880 / *0x4022D884, < 0 *0x4022D888 / *0x4022D88C.
    uint32_t demoCollision = 0, demoCollisionArg = 0;
    const int16_t side = CP->side;
    if (mantleDemoCollisionPos() != 0 && side > 0) {
        demoCollision = mantleDemoCollisionPos();
        demoCollisionArg = mantleDemoCollisionPosArg();
    }
    if (mantleDemoCollisionNeg() != 0 && side < 0) {
        demoCollision = mantleDemoCollisionNeg();
        demoCollisionArg = mantleDemoCollisionNegArg();
    }

    // ===================== inner constraint loop ============================
    def = *reinterpret_cast<int32_t*>(clothNode);                                     // 0x4017ddfc
    int32_t P2 = reinterpret_cast<const ::manager::ClothChain*>(clothNode)->strands;  // s2 strand recs
    int32_t rowTable0 =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->strandAnchorTable;
    float segThr = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(rowTable0))
                       ->invSegmentLength;  // f3 invRestLen
    float segScale = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(rowTable0))
                         ->segmentLength;  // f2 restLen
    int32_t N1 = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->strandCount;
    int32_t N2 = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(def))->nodeCount;
    const float R2 = 0x1.47ae100000000p-5;  // 0x3d23d708
    const float R = 0x1.9999980000000p-3;   // 0x3e4ccccc
    bool distZero = (boneDist == 0.0f);

    // The segment relax (pull node1 toward node) and the cylinder push-out (R=0.2: a local-space point
    // INSIDE, r2<R2, is pushed onto the surface and mapped back through fwd) are inlined at each site.
    for (int32_t r = N1 - 1; r != -1; --r) {  // 0x4017e2a0
        int32_t node = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(static_cast<uint32_t>(P2))
                           ->curPositions;                                // curArray
        for (int32_t nodesLeft = N2 - 2; nodesLeft != -1; --nodesLeft) {  // 0x4017e2f8
            int32_t node1 = node + 16;
            uint8_t* const pNode = ps2ptr<uint8_t>(static_cast<uint32_t>(node));
            uint8_t* const pNode1 = ps2ptr<uint8_t>(static_cast<uint32_t>(node1));
            {  // (a) 0x4017e2fc
                vec4f a = vu0::load(pNode1), b = vu0::load(pNode);
                const vec4f d = vu0::vsub(a, b);
                const float inv = vu0::vrsqrt(vu0::VF00.w, vu0::dot3(d, d));  // 0x4017e314
                if (inv < segThr) {
                    const float k = vu0::ps2_fmul(segScale, inv);
                    vu0::store(pNode1, vu0::vadd_xyz(b, vu0::vmulbc_xyz_x(d, vu0::qmtc2(k))));
                }
            }
            const uint8_t* fwd = nullptr;  // the frame whose cylinder clamps node1 (0x4017e6d0 when none)
            vec4f lp{};
            vec4f lpA =
                vu0::mat4_mul_vec4(vu0::load(fr + 0x140), vu0::load(fr + 0x140 + 16), vu0::load(fr + 0x140 + 32),
                                   vu0::load(fr + 0x140 + 48), vu0::load(pNode1));  // invMA local 0x4017e358
            if (lpA.z < 0.0f || distZero) {                                         // 0x4017e38c / b10
                const vec4f sqA = vu0::vmul(lpA, lpA);                              // vmul.xy, vaddbc.x.y
                const float r2 = vu0::vaddbc_y(sqA, sqA).x;
                if (r2 < R2) {                                         // matrixA cyl 0x4017e3a0
                    float k = ::vu0::ps2_div(R, ::vu0::ps2_sqrt(r2));  // COP1 sqrt.s / div.s
                    lpA.x = vu0::ps2_fmul(lpA.x, k);                   // vmulbc.xy.x
                    lpA.y = vu0::ps2_fmul(lpA.y, k);
                    vu0::store(pNode1, vu0::mat4_mul_vec4(vu0::load(fr + 0xa0), vu0::load(fr + 0xa0 + 16),
                                                          vu0::load(fr + 0xa0 + 32), vu0::load(fr + 0xa0 + 48), lpA));
                    // (b2) 0x4017e410
                    vec4f a = vu0::load(pNode1), b = vu0::load(pNode);
                    const vec4f d = vu0::vsub(a, b);
                    const float inv = vu0::vrsqrt(vu0::VF00.w, vu0::dot3(d, d));  // 0x4017e42c / 0x4017e68c
                    if (inv < segThr) {
                        const float kk = vu0::ps2_fmul(segScale, inv);
                        vu0::store(pNode1, vu0::vadd_xyz(b, vu0::vmulbc_xyz_x(d, vu0::qmtc2(kk))));
                    }
                }
                vec4f lpB = vu0::mat4_mul_vec4(vu0::load(fr + 0x180), vu0::load(fr + 0x180 + 16),
                                               vu0::load(fr + 0x180 + 32), vu0::load(fr + 0x180 + 48),
                                               vu0::load(pNode1));  // invMB local 0x4017e46c
                if (lpB.z < 0.0f || distZero) {                     // 0x4017e4a0 / c24
                    fwd = fr + 0xe0;                                // 0x4017e4b4
                    lp = lpB;
                }
            } else {  // 0x4017e528
                vec4f lpB =
                    vu0::mat4_mul_vec4(vu0::load(fr + 0x180), vu0::load(fr + 0x180 + 16), vu0::load(fr + 0x180 + 32),
                                       vu0::load(fr + 0x180 + 48), vu0::load(pNode1));
                if (lpB.z < 0.0f) {   // 0x4017e558
                    fwd = fr + 0xe0;  // 0x4017e560
                    lp = lpB;
                } else {  // 0x4017e5d8 s8 frame
                    fwd = fr + 0x20;
                    lp = vu0::mat4_mul_vec4(vu0::load(fr + 0x60), vu0::load(fr + 0x60 + 16), vu0::load(fr + 0x60 + 32),
                                            vu0::load(fr + 0x60 + 48), vu0::load(pNode1));  // invS8 local
                }
            }
            if (fwd != nullptr) {
                const vec4f sq = vu0::vmul(lp, lp);  // vmul.xy, vaddbc.x.y
                const float r2 = vu0::vaddbc_y(sq, sq).x;
                if (r2 < R2) {
                    float k = ::vu0::ps2_div(R, ::vu0::ps2_sqrt(r2));  // COP1 sqrt.s / div.s
                    lp.x = vu0::ps2_fmul(lp.x, k);                     // vmulbc.xy.x
                    lp.y = vu0::ps2_fmul(lp.y, k);
                    vu0::store(pNode1, vu0::mat4_mul_vec4(vu0::load(fwd), vu0::load(fwd + 16), vu0::load(fwd + 32),
                                                          vu0::load(fwd + 48), lp));
                    // TAIL 0x4017e670
                    vec4f a = vu0::load(pNode1), b = vu0::load(pNode);
                    const vec4f d = vu0::vsub(a, b);
                    const float inv = vu0::vrsqrt(vu0::VF00.w, vu0::dot3(d, d));  // 0x4017e42c / 0x4017e68c
                    if (inv < segThr) {
                        const float kk = vu0::ps2_fmul(segScale, inv);
                        vu0::store(pNode1, vu0::vadd_xyz(b, vu0::vmulbc_xyz_x(d, vu0::qmtc2(kk))));
                    }
                }
            }
            // 0x4017e23c: the collided copy of this loop ends each node with (node1, arg, node); v0 is dead.
            if (demoCollision != 0)
                aomcc_cloth_demoCollision(demoCollision, pNode1, demoCollisionArg, pNode);
            node = node1;
        }
        P2 += sizeof(::manager::ClothStrand);  // 0x4017e6e0
    }

    if (s_diagMantle && N1 > 0 && N2 > 1) {
        int32_t base = reinterpret_cast<const ::manager::ClothChain*>(clothNode)->strands;
        int32_t s0n0 = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(static_cast<uint32_t>(base))
                           ->curPositions;     // strand0 node0 (anchor)
        int32_t s0tip = s0n0 + 16 * (N2 - 1);  // strand0 free tip
        int32_t sLn0 = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(static_cast<uint32_t>(base))[N1 - 1]
                           .curPositions;      // last strand node0
        int32_t sLtip = sLn0 + 16 * (N2 - 1);  // last strand free tip
        vec4f a = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(s0n0))),
              b = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(s0tip))),
              c = vu0::load(ps2ptr<uint8_t>(static_cast<uint32_t>(sLtip)));
        AOM_DBG_ERR("[mantle-n] node=0x%08x %dx%d anchor=(%.4f,%.4f,%.4f) "
                    "tip0=(%.4f,%.4f,%.4f) tipL=(%.4f,%.4f,%.4f)\n",
                    static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(clothNode)), N1, N2,
                    static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(a.z),
                    static_cast<double>(b.x), static_cast<double>(b.y), static_cast<double>(b.z),
                    static_cast<double>(c.x), static_cast<double>(c.y), static_cast<double>(c.z));
    }
}
}  // namespace gamecore
