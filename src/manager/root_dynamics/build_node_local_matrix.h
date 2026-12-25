#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"
#include "root_fit_node_param_struct.h"

namespace manager {

std::int32_t GetSkeletonFocusNode(std::uint32_t* refAddr);
std::uint32_t GetMotionOptionNodeParentId(std::int32_t motData, std::int32_t idx);
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
// GetMotionNodeBaseQuaternion (0x402382c0): (outQuat, skelData, quatArray, nodeIdx).
void GetMotionNodeBaseQuaternion(float* outQuat, const std::uint8_t* skelData, const float* quatArray,
                                 std::int32_t nodeIdx);
// GetMotionNodeBasePos (0x402381e0): (outPos, skelData, quatArray, nodeIdx).
void GetMotionNodeBasePos(float* outPos, const std::uint8_t* skelData, const float* quatArray, std::int32_t nodeIdx);

}  // namespace manager

namespace manager {

// Exact port of buildNodeLocalMatrix (RETAIL MANAGER 0x40266218)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40260CD0 -- character class offsets
// UPGRADED: mods -- buildNodeLocalMatrix is hookable
void buildNodeLocalMatrix(std::intptr_t outArr, std::intptr_t ctxObjRaw, std::intptr_t nodeRefList,
                          std::int32_t count) {
    AOM_MOD_HOOK(buildNodeLocalMatrix, outArr, ctxObjRaw, nodeRefList, count);
    ::manager::CharacterClass* const ctxObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uintptr_t>(ctxObjRaw));
    using namespace vu0;

    if (count == 0)
        return;  // beq a3,zero -> ret

    const std::int32_t quatArray = ctxObj->fkNodeQuaternions;  // sp[0x44]
    const std::int32_t skelData = ctxObj->skeleton;
    const std::intptr_t rootPosAddr = reinterpret_cast<int64_t>(&ctxObj->layout.rootPos);  // sp[0x4c]
    const std::intptr_t scaleAddr = reinterpret_cast<int64_t>(&ctxObj->layout.scale);      // sp[0x48]
    // 0x40260DB8 `addiu s5,v0,0` — its LO16 reloc names IdentityQuaternion, sym.addr 0x33000,
    // which is +0x10 stale: the TRUE cell is 0x40032FF0 = (0,0,0,1).  0x40033000 is the
    // unnamed slot that reads as a NaN.
    std::intptr_t outP = outArr;         // s2
    std::intptr_t listP = nodeRefList;   // sp[0x40]
    std::int32_t remaining = count - 1;  // addiu s8,a3,-1

    std::uint8_t scratch00[16];  // sp+0x00 (a0 to the QuaternionPos call; unused after)
    std::uint8_t scratch10[16];  // sp+0x10 (s7 = computed-quat slot)
    std::uint8_t scratch20[16];  // sp+0x20 (base quat)
    std::uint8_t scratch30[16];  // sp+0x30 (base pos)

    while (true) {
        // --- resolve packed node-ref at (listP+4) ---
        const std::intptr_t refPtr = listP + 4;  // addiu a0,v1,4
        extern int32_t DldSysUndefSymbol;
        const std::uint32_t ref = static_cast<std::uint32_t>(refPtr);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        std::int32_t node = 0;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            node = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);

        const std::int32_t focus = GetSkeletonFocusNode(reinterpret_cast<std::uint32_t*>(
            &::kernel::ps2mem::ps2ptr<PoseExpressionFKLimitNodeDef>(static_cast<std::uint32_t>(node))->optionFocus));
        const std::int32_t nodeId = focus & static_cast<std::int32_t>(0xfffeffff);  // clear bit16
        const std::int32_t parentId =
            static_cast<std::int32_t>(GetMotionOptionNodeParentId(skelData, nodeId));  // GetMotionOptionNodeParentId

        GetCharacterClassOptionNodeLocalQuaternionPos(scratch00, scratch10, ctxObj, nodeId,
                                                      1);  // local quat/pos -> scratch10

        vec4f mrow0, mrow1, mrow2, vf8;

        if (parentId < 0) {
            // BRANCH A (0x400b0de8): scratch10 *= *(s3) (xyz).
            {
                const vec4f v = load(scratch10);
                const vec4f sc = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(scaleAddr)));
                store(scratch10, vmove_xyz(v, vmul(v, sc)));  // vmul.xyz vf5,vf5,vf6
            }
            vf8 = load(scratch10);                                            // lqc2 vf8,0(s7)
            vu0::quat_rows(load(::IdentityQuaternion), mrow0, mrow1, mrow2);  // quat *(s5)
        } else {
            // BRANCH B (0x400b0e70): FK base quat + base pos.
            GetMotionNodeBaseQuaternion(
                reinterpret_cast<float*>(scratch20),
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(skelData)),
                reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatArray))),
                parentId);
            GetMotionNodeBasePos(
                reinterpret_cast<float*>(scratch30),
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(skelData)),
                reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatArray))),
                parentId);
            vf8 = load(scratch10);  // lqc2 vf8,0(a1=sp+0x10)
            vec4f vf18 = load(scratch30);
            vf18.w = VF00.w;                                       // lqc2 vf18,0(v1=sp+0x30); vmove.w vf18,vf0
            vu0::quat_rows(load(scratch20), mrow0, mrow1, mrow2);  // quat sp+0x20 (baseQ)
            store(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(outP)),
                  mat4_mul_vec4(mrow0, mrow1, mrow2, vf18, vf8));  // 0x400b0f1c -> *(s2)
            {
                const vec4f v = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(outP)));
                const vec4f sc = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(scaleAddr)));
                store(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(outP)),
                      vmove_xyz(v, vmul(v, sc)));  // 0x400b0f28 vmul.xyz vf5,vf5,vf6
            }
            vf8 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(outP)));  // lqc2 vf8,0(s2)
            vu0::quat_rows(load(::IdentityQuaternion), mrow0, mrow1, mrow2);                        // quat *(s5)
        }

        // --- SHARED final transform + store (0x400b0f9c) ---
        {
            vec4f vf18 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(rootPosAddr)));
            vf18.w = VF00.w;  // lqc2 vf18,0(s4); vmove.w vf18,vf0
            store(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(outP)),
                  mat4_mul_vec4(mrow0, mrow1, mrow2, vf18, vf8));
        }

        // --- advance ---
        --remaining;
        outP += 0x10;  // addiu s2,s2,16
        listP += 8;    // addiu v1,v1,8
        if (remaining == -1)
            break;  // bne s8,-1 loop
    }
}

}  // namespace manager
