#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "character_class_struct.h"

namespace manager {

extern std::int32_t GetMotionVersion(std::uint32_t* refAddr);       // 0x40234d90
extern std::uint32_t GetMotionNbOptionNodes(std::uint32_t* chain);  // 0x40234aa8
extern int GetMotionOptionNodePhysicalId(std::uint32_t* chain,
                                         std::uint64_t key);  // 0x40234bf0
extern void GetMotionOptionNodeIntFrame(std::int32_t outQuat, std::int32_t outPos, std::int32_t outScale,
                                        std::int32_t chain, std::int32_t node, std::int32_t frame);  // 0x40235540
void GetMotionOptionNodeFloatFrame(void* posOut, void* quatOut, void* parentOut, std::int32_t chain, std::int32_t pid,
                                   float frame);  // 0x402377a0

// Null-object sentinel: contents at fixed address 0x40032f94 (link_globals.cpp).
extern std::int32_t DldSysUndefSymbol;

// Exact port of AddCharacterClassOptionNodeSubGeometry (RETAIL MANAGER 0x40248A48)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40244318 -- character class offsets
// UPGRADED: mods -- AddCharacterClassOptionNodeSubGeometry is hookable
void AddCharacterClassOptionNodeSubGeometry(void* outQuat, void* outDelta, ::manager::CharacterClass* cc,
                                            int nodeRefPtr, int idx) {
    AOM_MOD_HOOK(AddCharacterClassOptionNodeSubGeometry, outQuat, outDelta, cc, nodeRefPtr, idx);
    using namespace vu0;

    // s0 = *(a3) = node (nodeDef).  beq s0,zero -> bail (0x40094354).
    const std::int32_t a3 = nodeRefPtr;
    std::int32_t node = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(a3));
    if (node == 0)
        return;

    // s2 = *(cc+0x354) = motData.  *(motData) = node-count word.
    std::int32_t motData = cc->skeleton;

    const std::int32_t nodeOptChain = node + 0x50;  // s4 = s0 + 0x50

    // ---- resolve s8 (physNodeId): the primary physical-node id ----
    std::int64_t physNodeId = -1;
    {
        std::int32_t cnt = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(motData));
        bool byOrdinal = (cnt < 1);
        if (!byOrdinal) {
            // GetMotionVersion(nodeOptChain) < 5 -> ordinal path; else physical-id.
            if (static_cast<std::int32_t>(GetMotionVersion(reinterpret_cast<std::uint32_t*>(
                    static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeOptChain))))) < 5) {
                byOrdinal = true;
            }
        }
        if (byOrdinal) {
            std::int32_t nb = static_cast<std::int32_t>(GetMotionNbOptionNodes(reinterpret_cast<std::uint32_t*>(
                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeOptChain)))));
            if (idx < nb)
                physNodeId = idx;  // bnel -> s8 = idx; else stays -1
        } else {
            physNodeId = static_cast<std::int64_t>(GetMotionOptionNodePhysicalId(
                reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeOptChain))),
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(idx))));
        }
    }
    if (physNodeId < 0)
        return;  // bltz s8 -> bail

    std::int32_t nodeDef = 0;
    {
        using ::kernel::ps2mem::ps2ptr;
        const std::uint32_t ref = static_cast<std::uint32_t>(node) + 0x28u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            nodeDef = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }

    constexpr std::uint32_t SPR = 0x70000000u;                                       // EE scratchpad base
    const std::int32_t aBufA = static_cast<std::int32_t>(SPR + 0x00);                // sp+0
    const std::int32_t aBufIntQuat = static_cast<std::int32_t>(SPR + 0x10);          // sp+16
    const std::int32_t aBufPos = static_cast<std::int32_t>(SPR + 0x20);              // sp+32
    const std::int32_t aBufParent = static_cast<std::int32_t>(SPR + 0x30);           // sp+48
    const std::int32_t aBufC = static_cast<std::int32_t>(SPR + 0x40);                // sp+64
    void* bufA = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(aBufA));  // FloatFrame a0
    void* bufIntQuat = ::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(aBufIntQuat));  // IntFrame a0 (conjugated by the VU0 tail)
    void* bufPos =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(aBufPos));  // FloatFrame a1 (pos delta target)
    void* bufParent =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(aBufParent));  // IntFrame a1 (parent pos)
    // aBufC (IntFrame a2 / FloatFrame a2) is passed by its int address only.

    if (nodeDef == 0) {
        GetMotionOptionNodeIntFrame(aBufIntQuat, aBufParent, aBufC, nodeOptChain, static_cast<std::int32_t>(physNodeId),
                                    0);
    } else {
        // Re-resolve a SECONDARY pid (physicalId) using nodeDef+0x50 as the chain.
        const std::int32_t nodeChain = nodeDef + 0x50;  // s0 = a0 + 0x50
        std::int64_t physicalId = -1;
        std::int32_t cnt = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(motData));
        bool byOrdinal2 = (cnt < 1);
        if (!byOrdinal2) {
            if (static_cast<std::int32_t>(GetMotionVersion(reinterpret_cast<std::uint32_t*>(
                    static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeChain))))) < 5) {
                byOrdinal2 = true;
            }
        }
        if (byOrdinal2) {
            std::int32_t nb = static_cast<std::int32_t>(GetMotionNbOptionNodes(
                reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeChain)))));
            if (idx < nb)
                physicalId = idx;
        } else {
            physicalId = static_cast<std::int64_t>(GetMotionOptionNodePhysicalId(
                reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(nodeChain))),
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(idx))));
        }
        if (physicalId < 0)
            return;  // bltz physicalId -> return (NOT a bail to tail)
        GetMotionOptionNodeIntFrame(aBufIntQuat, aBufParent, aBufC, nodeChain, static_cast<std::int32_t>(physicalId),
                                    0);
    }

    // GetMotionOptionNodeFloatFrame(a0=sp+0, a1=sp+32, a2=sp+64, a3=nodeOptChain, t0=s8,
    //              f12 = the AdditionMotion's animation frame) -- always the ORIGINAL chain/pid.
    float frame = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(static_cast<std::uint32_t>(a3))->animationFrame;
    GetMotionOptionNodeFloatFrame(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(aBufA)),
                                  ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(aBufPos)),
                                  ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(aBufC)),
                                  nodeOptChain, static_cast<std::int32_t>(physNodeId), frame);

    // 1) bufPos.xyz -= bufParent.xyz   (vsub.xyz — bufPos.w preserved)
    {
        vec4f vf5 = load(bufPos);
        vec4f vf6 = load(bufParent);
        store(bufPos, vmove_xyz(vf5, vsub(vf5, vf6)));
    }
    // 2) bufIntQuat = conjugate(bufIntQuat): negate xyz, keep w.
    //    vsubbc.x.w vf5 -> vf5.x = 0 - 1 = -1; vmulbc.xyz.x vf11 *= vf5.x (xyz, w kept).
    {
        vec4f vf11 = load(bufIntQuat);
        const vec4f vf5 = vsubbc_w(VF00, VF00);  // .x = -1
        vf11 = vmulbc_xyz_x(vf11, vf5);          // xyz *= -1, w retained
        store(bufIntQuat, vf11);
    }
    // 3) outQuat = bufIntQuat (x) outQuat
    {
        vec4f q1 = load(outQuat);
        vec4f q2 = load(bufIntQuat);
        store(outQuat, quat_mul(q2, q1));
    }
    // 4) outDelta.xyz += bufPos.xyz   (vadd.xyz — outDelta.w preserved)
    {
        vec4f vf5 = load(outDelta);
        vec4f vf6 = load(bufPos);
        store(outDelta, vadd_xyz(vf5, vf6));
    }
    // 5) outQuat = bufA (x) outQuat
    {
        vec4f q1 = load(outQuat);
        vec4f q2 = load(bufA);
        store(outQuat, quat_mul(q2, q1));
    }
}

// Exact port of AddCharacterClassOptionNodeSubGeometries (RETAIL MANAGER 0x4024BB90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247428 -- character class offsets
// UPGRADED: mods -- AddCharacterClassOptionNodeSubGeometries is hookable
void AddCharacterClassOptionNodeSubGeometries(void* outQuat, void* outDelta, std::uint8_t* ccRaw, int idx) {
    AOM_MOD_HOOK(AddCharacterClassOptionNodeSubGeometries, outQuat, outDelta, ccRaw, idx);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    std::int32_t count = cc->additionMotionCount;
    if (count <= 0)
        return;  // blez v1 -> skip the loop

    std::int32_t slot = cc->additionMotions;
    std::int32_t i = 0;
    do {
        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->state !=
            ::manager::kAdditionMotionFree) {
            AddCharacterClassOptionNodeSubGeometry(outQuat, outDelta, cc, slot + 4, idx);
            count = cc->additionMotionCount;
        }
        ++i;
        slot += 0x80;
    } while (i < count);
}

}  // namespace manager
