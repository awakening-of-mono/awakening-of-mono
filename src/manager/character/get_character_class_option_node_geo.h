#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "character_class_struct.h"
#include "../motion/motion_ik_struct.h"

namespace manager {
// Exact port of GetCharacterClassOptionNodeGeo (RETAIL MANAGER 0x402426C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023E4C0 -- character class offsets; the sync mode is read as a byte
// UPGRADED: mods -- GetCharacterClassOptionNodeGeo is hookable
void GetCharacterClassOptionNodeGeo(float* outQuat, float* outPos, float* outOptional, std::uint8_t* cc,
                                    std::int32_t nodeIdx, std::int32_t flag) {
    AOM_MOD_HOOK(GetCharacterClassOptionNodeGeo, outQuat, outPos, outOptional, cc, nodeIdx, flag);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const std::uint32_t idx16 = static_cast<std::uint32_t>(nodeIdx) * 16u;
    // jal 0x237510 GetMotionOptionNodeParentId(*(cc+0x354), nodeIdx) -> s3
    const std::int32_t parentId = static_cast<std::int32_t>(GetMotionOptionNodeParentId(ccObj->skeleton, nodeIdx));
    float localQuat[4], localPos[4], sp32[4], sp48[4];  // local quads
    if (parentId < 0) {                                 // bgezl not taken
        if (flag != 0) {
            // ---- block 1 (0x4008e524..0x4008e5c8) ----
            const float* p =
                reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                    static_cast<std::uint32_t>(ccObj->motionInterpNodePositions) + idx16)));  // vf8
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(ccObj->layout.rootQuat), r0, r1, r2);
                ::vu0::store(outPos, ::vu0::mat4_mul_vec4(
                                         r0, r1, r2, ::vu0::vmove_w(::vu0::load(ccObj->layout.rootPos), ::vu0::VF00),
                                         ::vu0::load(  // vf18 (w:=1)
                                             p)));
            }  // sqc2 -> s4
            std::memcpy(outQuat,
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                            static_cast<std::uint32_t>(ccObj->optionNodeQuaternions) + idx16)),
                        16);  // sq -> s5
        } else {
            // ---- block 2 (0x4008e5d0..0x4008e6b4) ----
            std::memcpy(localPos,
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                            static_cast<std::uint32_t>(ccObj->optionNodeLocalPositions) + idx16)),
                        16);
            std::memcpy(localQuat,
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                            static_cast<std::uint32_t>(ccObj->optionNodeLocalQuaternions) + idx16)),
                        16);
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(ccObj->layout.rootQuat), r0, r1, r2);
                ::vu0::store(outPos, ::vu0::mat4_mul_vec4(
                                         r0, r1, r2, ::vu0::vmove_w(::vu0::load(ccObj->layout.rootPos), ::vu0::VF00),
                                         ::vu0::load(localPos)));
            }
            ::vu0::store(outQuat,
                         ::vu0::quat_mul(::vu0::load(  // vf12
                                             localQuat),
                                         ::vu0::load(ccObj->layout.rootQuat)));  // vf11
        }
    } else {
        // ---- option-node arm (0x4008e6c0..) ----
        std::memcpy(localPos,
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                        static_cast<std::uint32_t>(ccObj->optionNodeLocalPositions) + idx16)),
                    16);
        std::memcpy(localQuat,
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                        static_cast<std::uint32_t>(ccObj->optionNodeLocalQuaternions) + idx16)),
                    16);  // [blez delay]
        if (parentId > 0 && (parentId & ::manager::kMotionOptionNode) != 0) {
            // ---- block 3: recursion (0x4008e6f4..0x4008e7d4) ----
            GetCharacterClassOptionNodeGeo(sp32, sp48, outOptional, cc,
                                           parentId & static_cast<std::int32_t>(~::manager::kMotionOptionNode), flag);
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(sp32 /*vf11*/), r0, r1, r2);
                ::vu0::store(outPos, ::vu0::mat4_mul_vec4(r0, r1, r2,
                                                          ::vu0::vmove_w(::vu0::load(sp48 /*vf18 w:=1*/), ::vu0::VF00),
                                                          ::vu0::load(localPos)));
            }
            ::vu0::store(outQuat, ::vu0::quat_mul(::vu0::load(localQuat), ::vu0::load(sp32)));
        } else {
            // ---- block 4 (0x4008e7e0..0x4008e8ac) ----
            std::uint32_t quatBase;
            if (flag != 0) {
                quatBase = ccObj->layout.nodeQuats.addr;  // lw v1,340(s2)
            } else {
                if (ccObj->motionMatrixValid == 0) {
                    // jal 0x2333e8 GetMotionMatrix(*(cc+0x340), *(cc+0x344),
                    //   *(cc+0x354), *(cc+0x33c), t0=cc+0x40, t1=cc+0x90)
                    GetMotionMatrix(ccObj->motionNodeMatrices, ccObj->motionNodeQuaternions, ccObj->skeleton,
                                    ccObj->curNodeQuaternions,
                                    reinterpret_cast<std::uint8_t*>(&ccObj->layout.rootPos[0]),
                                    reinterpret_cast<std::uint8_t*>(&ccObj->layout.scale[0]));
                    ccObj->motionMatrixValid = 1;
                }
                quatBase = static_cast<std::uint32_t>(ccObj->motionNodeQuaternions);
            }
            const std::uint32_t parentIdU = static_cast<std::uint32_t>(parentId);
            const std::uint32_t quatSlot = quatBase + parentIdU * 16u;  // addu a0,v1,v0
            const std::uint32_t mtxBase =
                (flag != 0) ? ccObj->layout.nodeMatrices2.addr : static_cast<std::uint32_t>(ccObj->motionNodeMatrices);
            const std::uint32_t mtx = mtxBase + parentIdU * 64u;  // + s3*64
            // full 4x4 transform (vf14..vf17 rows; all four lanes):
            const float* m =
                reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mtx)));
            ::vu0::store(outPos, ::vu0::mat4_mul_vec4(::vu0::load(m), ::vu0::load(m + 4), ::vu0::load(m + 8),
                                                      ::vu0::load(m + 12), ::vu0::load(localPos)));
            ::vu0::store(outQuat, ::vu0::quat_mul(
                                      ::vu0::load(  // vf12
                                          localQuat),
                                      ::vu0::load(reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                          static_cast<std::uint32_t>(quatSlot))))));  // vf11
        }
    }
    // ---- tail (0x4008e8b0..0x4008e9c0): optional output ----
    if (outOptional == nullptr)
        return;                                                        // beq s8,zero
    const std::uint32_t curAnim = ccObj->animation.curAnimation.addr;  // lw s0,0(s3')
    const std::uint32_t ikNode =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(ccObj->skeleton))->ikNodes +
        static_cast<std::uint32_t>(nodeIdx) * 64u;  // addu s1,v0,v1
    std::int32_t physNodeId = -1;                   // addiu t0,zero,-1
    if (curAnim != 0) {
        // the `beq a1,zero` guard on s0+0x50 is statically dead — kept.
        if (curAnim + 0x50u != 0u) {
            // jal 0x2473a0 GetOptionNodePhysicalNodeId(*(cc+0x354), s0+0x50, idx)
            physNodeId =
                GetOptionNodePhysicalNodeId(ccObj->skeleton, static_cast<std::int32_t>(curAnim + 0x50u), nodeIdx);
        }
    }
    if (physNodeId >= 0) {  // bltz t0 skip
        // jal 0x2377a0 (a0=sp+32, a1=sp+48, a2=outOptional, a3=s0+0x50,
        //   t0=physId, f12=*(cc+0x1c8))
        GetMotionOptionNodeFloatFrame(sp32, sp48, outOptional, static_cast<std::int32_t>(curAnim + 0x50u), physNodeId,
                                      ccObj->animation.animationFrame);
    } else {
        std::memcpy(sp32, ::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(ikNode)->baseQuat,
                    16);  // lq a0,32(s1)
        std::memcpy(outOptional, ::All1Vector, 16);
        std::memcpy(sp48, ::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(ikNode)->localOffset,
                    16);  // lq a0,16(s1)
    }
    if (ccObj->additionMotionEnable != 0) {
        // jal 0x247428 AddCharacterClassOptionNodeSubGeometries(sp+32, sp+48, cc, nodeIdx)
        AddCharacterClassOptionNodeSubGeometries(sp32, sp48, cc, nodeIdx);
        if (ccObj->syncMode == ::manager::kSyncModeAdd) {
            bool callIt;
            if (ccObj->syncAddAnimation.curAnimation.addr != 0) {
                callIt = true;
            } else {
                // c.olt.s *(f32)(cc+0x724) < 1.0f; bc1f skip
                callIt = (ccObj->syncCrossfadeRatio < 1.0f);
            }
            if (callIt) {
                // jal 0x244318 AddCharacterClassOptionNodeSubGeometry(sp+32, sp+48, cc, cc+0xc60, idx)
                AddCharacterClassOptionNodeSubGeometry(
                    sp32, sp48, ccObj,
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(
                        reinterpret_cast<std::uint8_t*>(&ccObj->syncAddAnimation.curAnimation))),
                    nodeIdx);
            }
        }
    }
    // scale block (0x4008e9a4..0x4008e9c0): both sp+48 (local residue — the
    // binary scales it; preserved) and outOptional get .xyz *= *(cc+0x90).
    const float* sc = &ccObj->layout.scale[0];
    sp48[0] *= sc[0];
    sp48[1] *= sc[1];
    sp48[2] *= sc[2];  // vmul.xyz
    outOptional[0] *= sc[0];
    outOptional[1] *= sc[1];
    outOptional[2] *= sc[2];
}
}  // namespace manager
