#pragma once
#include "../../manager/geometry/layout_class_struct.h"
#include "../ios/isys_accessors.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "arrow_water_work_struct.h"
#include "fallen_leaf_data_struct.h"

namespace gamecore {

// Exact port of getArrowWaterSize (RETAIL GAMECORE 0x40154090):
// UPGRADED: mods -- getArrowWaterSize is hookable
// Returns arrow water size offset based on parent object linkage.
// Traverses parent chain, extracts type bits, calculates size offset.
inline int32_t getArrowWaterSize(uint8_t* obj) {
    AOM_MOD_HOOK(getArrowWaterSize, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(&reinterpret_cast<const ::gamecore::SpecialEffectDef*>(obj)->groupRef));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const uint32_t entry = (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                               : 0u;
    return (ps2ptr<FallenLeafData>(entry)->blockCount << 6) + 0xdf0;
}

// Exact port of transformGridAndClampOffsets (RETAIL GAMECORE 0x4015CC10), unnamed FUN_40155b00
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155B00 -- the translate is z -0.6 (preview -0.43) and the clamp factor 0x3E23D708 (preview 0.25)
// UPGRADED: mods -- transformGridAndClampOffsets is hookable
// nico_execHorseCloth's constraint callback for chains 2+.  Reads a0 and a1 only (a2 is rewritten
// in the prologue): the matrix source is *(objData+0x158) itself, loaded in the jal delay slot.
inline void transformGridAndClampOffsets(std::uintptr_t clothNode, std::uintptr_t objData) {
    AOM_MOD_HOOK(transformGridAndClampOffsets, clothNode, objData);
    using namespace vu0;

    uint8_t* const obj = reinterpret_cast<uint8_t*>(clothNode);
    uint8_t* const ref = reinterpret_cast<uint8_t*>(objData);

    alignas(16) float mat[4 * 4];   // sp+0
    alignas(16) float matT[4 * 4];  // sp+64, the rigid inverse of mat

    const auto* src = ::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(ref)->nodeMatrices2.addr));
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(mat), *src, 0.0f, 0.0f,
                              __builtin_bit_cast(float, 0xBF19999Au));
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(mat),
                                    *reinterpret_cast<const ::kernel::Mat4*>(mat), -18432);

    // Transposed rotation (w lanes from vf0) and -R^T t.
    {
        vec4f r0 = load(mat + 0);
        vec4f r1 = load(mat + 4);
        vec4f r2 = load(mat + 8);
        vec4f t = load(mat + 12);

        vec4f vf28 = {-t.x, -t.y, -t.z, 0.0f};

        vec4f vf24 = {r0.x, r1.x, r2.x, VF00.x};
        vec4f vf25 = {r0.y, r1.y, r2.y, VF00.y};
        vec4f vf26 = {r0.z, r1.z, r2.z, VF00.z};

        vec4f vf29 = mat4_mul_vec4(vf24, vf25, vf26, VF00, vf28);
        vf29.w = 1.0f;

        store(matT + 0, vf24);
        store(matT + 4, vf25);
        store(matT + 8, vf26);
        store(matT + 12, vf29);
    }

    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(obj);
    const ::manager::ClothChainDef* const grid =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<std::uint32_t>(chain->clothDef));
    int32_t strandsLeft = grid->strandCount - 1;
    const int32_t lastNodeIndex = grid->nodeCount - 2;
    uint8_t* strand = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<std::uint32_t>(chain->strands)));
    const ::manager::ClothStrandAnchorDef* const cfg = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(
        static_cast<std::uint32_t>(grid->strandAnchorTable));

    const float invSegLen = cfg->invSegmentLength;
    const float segLen = cfg->segmentLength;
    const float radiusSq = __builtin_bit_cast(float, 0x3E23D708u);

    for (; strandsLeft != -1; --strandsLeft, strand += sizeof(::manager::ClothStrand)) {
        uint8_t* prevNode = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
            static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ClothStrand*>(strand)->curPositions)));

        for (int32_t nodesLeft = lastNodeIndex; nodesLeft != -1; --nodesLeft) {
            uint8_t* node = prevNode + 16;
            vec4f q = mat4_mul_vec4(load(matT + 0), load(matT + 4), load(matT + 8), load(matT + 12), load(node));

            const vec4f q2 = vmul(q, q);
            const float len2 = vaddbc_y(q2, q2).x;
            if (len2 < radiusSq) {
                const float scale = ::vu0::ps2_sqrt(::vu0::ps2_div(radiusSq, len2));
                q.x *= scale;
                q.y *= scale;
                store(node, mat4_mul_vec4(load(mat + 0), load(mat + 4), load(mat + 8), load(mat + 12), q));
            }

            // Length pull toward the previous node; Q is 1/len (vrsqrt vf0w,vf7x).
            const vec4f anchor = load(prevNode);
            const vec4f d = vsub(load(node), anchor);
            const float q_inv = vrsqrt(1.0f, dot3(d, d));
            if (q_inv < invSegLen) {
                store(node, vadd_xyz(anchor, vmulbc_xyz_x(d, qmtc2(segLen * q_inv))));
            }

            prevNode = node;
        }
    }
}

// Exact port of EnableArrowWater (RETAIL GAMECORE 0x40153FF8)
// UPGRADED: mods -- EnableArrowWater is hookable
inline void EnableArrowWater(int32_t id) {
    AOM_MOD_HOOK(EnableArrowWater, id);
    // sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x7250.
    ArrowWaterSlot* slot = ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(
        static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));  // 40154000

    for (int32_t index = 0; index < 25; ++index) {  // 40154028 slti a1,25
        if (slot->enabled == 0) {                   // 40154008 / 4015400c
            slot->onWater = 1;                      // 40154014
            slot->handle = id;                      // 40154018
            slot->enabled = 1;                      // 4015401c
            slot->timer = 0;                        // 40154024 (jr ra delay slot)
            return;                                 // 40154020
        }
        ++slot;  // 40154030
    }
}

// Exact port of EndArrowWater (RETAIL GAMECORE 0x40154040)
// UPGRADED: mods -- EndArrowWater is hookable
inline void EndArrowWater(int32_t id) {
    AOM_MOD_HOOK(EndArrowWater, id);
    // sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x7250.
    ArrowWaterSlot* slot = ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(
        static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));  // 40154048

    for (int32_t index = 0; index < 25; ++index) {  // 40154078 slti a1,25
        if (slot->handle == id) {                   // 40154058 / 4015405c
            slot->onWater = 1;                      // 40154064
            slot->enabled = 0;                      // 40154068
            slot->handle = 0;                       // 4015406c
            slot->timer = 0;                        // 40154074 (jr ra delay slot)
            return;                                 // 40154070
        }
        ++slot;  // 40154080
    }
}

}  // namespace gamecore

#include "../nico/nico_common.h"

#include "../horse/horse_common.h"
// === end transitional wrapper ===
