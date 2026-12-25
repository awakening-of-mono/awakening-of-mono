#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

// ----------------------------------------------------------------------------
// Top-level deliverable.
// ----------------------------------------------------------------------------
// Exact port of collGetVertexPoints3Comp (RETAIL MANAGER 0x4029A650)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40290300 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collGetVertexPoints3Comp is hookable
inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf) {
    AOM_MOD_HOOK(collGetVertexPoints3Comp, out, outAlt, layoutClass, group, surf);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // 'movz a1,sp,a1' (0x400e031c): a null outAlt is redirected to a frame slot.
    std::int32_t altScratch[4] = {0, 0, 0, 0};
    std::int32_t* outAltP = outAlt ? static_cast<std::int32_t*>(outAlt) : altScratch;
    std::int32_t* outP = static_cast<std::int32_t*>(out);

    const ::manager::CollisionDbGroup* const collGroup =
        &ps2ptr<::manager::CollisionDbHeader>(
             ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.addr)
             ->groups.get()[group];  // collInfo
    ::manager::CollisionWorkGroup* const workGrp = ps2ptr<::manager::CollisionWorkGroup>(
        ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups + group * 0x60);  // workGroup
    const ::kernel::Mat4* const groupMats = &layoutClass->nodeMatrices4.get()[group];                // matBase

    if (collGroup->shortVertices != 0) {
        if (collGroup->compact != 0) {
            // ---- 0x400e0390: 16-bit indices (+2, stride 0x14), short verts ----
            const std::uint16_t* const idxTable =
                ps2ptr<::manager::CollisionDbCompactSurface>(collGroup->surfaces.addr)[surf].vertexIndices;
            for (int i = 0; i < 3; ++i) {
                const std::uint32_t vertIdx = idxTable[i];
                outAltP[i] = static_cast<std::int32_t>(vertIdx);
                const std::uint32_t vertSlot =
                    static_cast<std::uint32_t>(workGrp->vertexPoints.elements) + vertIdx * 0x10;
                if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workGrp->vertexPoints.modifiedFlags) + vertIdx) ==
                    0) {
                    const std::int16_t* const src = ps2ptr<std::int16_t>(collGroup->vertices.addr + vertIdx * 6);
                    const ::manager::CollisionDbCompressInfo* const comp = collGroup->compressInfo.get();
                    vec4i iv;
                    iv.x = src[0];
                    iv.y = src[1];
                    iv.z = src[2];
                    iv.w = 0;
                    vec4f lv = vadd_xyz(vmul(vitof15(iv), load(comp->vertexScale)), load(comp->vertexOffset));
                    lv.w = 1.0f;  // 0x400e0464 swc1 1.0,28(sp)
                    vec4f acc = vmulabc_x(load(groupMats->m[0]), lv);
                    acc = vmaddabc_y(acc, load(groupMats->m[1]), lv);
                    acc = vmaddabc_z(acc, load(groupMats->m[2]), lv);
                    store(ps2ptr<std::uint8_t>(vertSlot), vmaddbc_w(acc, load(groupMats->m[3]), lv));
                    EntryModifiedManager(&workGrp->vertexPoints.entryCount, static_cast<std::int32_t>(vertIdx));
                }
                outP[i] = static_cast<std::int32_t>(vertSlot);
            }
        } else {
            // ---- 0x400e04c8: 32-bit indices (stride 0x34), short verts ----
            const std::uint32_t* const idxTable =
                ps2ptr<::manager::CollisionDbSurface>(collGroup->surfaces.addr)[surf].vertexIndices;
            for (int i = 0; i < 3; ++i) {
                const std::uint32_t vertIdx = idxTable[i];
                outAltP[i] = static_cast<std::int32_t>(vertIdx);
                const std::uint32_t vertSlot =
                    static_cast<std::uint32_t>(workGrp->vertexPoints.elements) + vertIdx * 0x10;
                if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workGrp->vertexPoints.modifiedFlags) + vertIdx) ==
                    0) {
                    const std::int16_t* const src = ps2ptr<std::int16_t>(collGroup->vertices.addr + vertIdx * 6);
                    const ::manager::CollisionDbCompressInfo* const comp = collGroup->compressInfo.get();
                    vec4i iv;
                    iv.x = src[0];
                    iv.y = src[1];
                    iv.z = src[2];
                    iv.w = 0;
                    vec4f lv = vadd_xyz(vmul(vitof15(iv), load(comp->vertexScale)), load(comp->vertexOffset));
                    lv.w = 1.0f;
                    vec4f acc = vmulabc_x(load(groupMats->m[0]), lv);
                    acc = vmaddabc_y(acc, load(groupMats->m[1]), lv);
                    acc = vmaddabc_z(acc, load(groupMats->m[2]), lv);
                    store(ps2ptr<std::uint8_t>(vertSlot), vmaddbc_w(acc, load(groupMats->m[3]), lv));
                    EntryModifiedManager(&workGrp->vertexPoints.entryCount, static_cast<std::int32_t>(vertIdx));
                }
                outP[i] = static_cast<std::int32_t>(vertSlot);
            }
        }
    } else {
        if (collGroup->compact != 0) {
            // ---- 0x400e0610: 16-bit indices (+2, stride 0x14), float verts ----
            const std::uint16_t* const idxTable =
                ps2ptr<::manager::CollisionDbCompactSurface>(collGroup->surfaces.addr)[surf].vertexIndices;
            for (int i = 0; i < 3; ++i) {
                const std::uint32_t vertIdx = idxTable[i];
                outAltP[i] = static_cast<std::int32_t>(vertIdx);
                const std::uint32_t vertSlot =
                    static_cast<std::uint32_t>(workGrp->vertexPoints.elements) + vertIdx * 0x10;
                if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workGrp->vertexPoints.modifiedFlags) + vertIdx) ==
                    0) {
                    const float* const src = ps2ptr<float>(collGroup->vertices.addr + vertIdx * 0xC);
                    vec4f lv;
                    lv.x = src[0];
                    lv.y = src[1];
                    lv.z = src[2];
                    lv.w = 1.0f;
                    vec4f acc = vmulabc_x(load(groupMats->m[0]), lv);
                    acc = vmaddabc_y(acc, load(groupMats->m[1]), lv);
                    acc = vmaddabc_z(acc, load(groupMats->m[2]), lv);
                    store(ps2ptr<std::uint8_t>(vertSlot), vmaddbc_w(acc, load(groupMats->m[3]), lv));
                    EntryModifiedManager(&workGrp->vertexPoints.entryCount, static_cast<std::int32_t>(vertIdx));
                }
                outP[i] = static_cast<std::int32_t>(vertSlot);
            }
        } else {
            // ---- 0x400e0710: 32-bit indices (stride 0x34), vec4 verts ----
            const std::uint32_t* const idxTable =
                ps2ptr<::manager::CollisionDbSurface>(collGroup->surfaces.addr)[surf].vertexIndices;
            for (int i = 0; i < 3; ++i) {
                const std::uint32_t vertIdx = idxTable[i];
                outAltP[i] = static_cast<std::int32_t>(vertIdx);
                const std::uint32_t vertSlot =
                    static_cast<std::uint32_t>(workGrp->vertexPoints.elements) + vertIdx * 0x10;
                if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workGrp->vertexPoints.modifiedFlags) + vertIdx) ==
                    0) {
                    const vec4f lv = load(ps2ptr<std::uint8_t>(collGroup->vertices.addr + vertIdx * 0x10));
                    vec4f acc = vmulabc_x(load(groupMats->m[0]), lv);
                    acc = vmaddabc_y(acc, load(groupMats->m[1]), lv);
                    acc = vmaddabc_z(acc, load(groupMats->m[2]), lv);
                    store(ps2ptr<std::uint8_t>(vertSlot), vmaddbc_w(acc, load(groupMats->m[3]), lv));
                    EntryModifiedManager(&workGrp->vertexPoints.entryCount, static_cast<std::int32_t>(vertIdx));
                }
                outP[i] = static_cast<std::int32_t>(vertSlot);
            }
        }
    }
}

}  // namespace manager

namespace manager {

// ---------------------------------------------------------------------------
// Exact port of collGetVertexPoints3Full (PREVIEW MANAGER 0x40291798)
// Name invented: not in the binary
// UPGRADED: mods -- collGetVertexPoints3Full is hookable
// ---------------------------------------------------------------------------
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3) {
    AOM_MOD_HOOK(collGetVertexPoints3Full, out, outAlt, a2, a3, t0, t1, t2, t3);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // out / outAlt are only stored through (callers pass host frames), so they stay pointers.
    std::uint8_t* outSlot = static_cast<std::uint8_t*>(out);     // s4
    std::uint8_t* outAltP = static_cast<std::uint8_t*>(outAlt);  // s8
    ::manager::ModifiedManager* const skeletonBase =
        ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(a2));  // sp+0
    ::manager::CollisionWorkGroup* const boneArray =
        ps2ptr<::manager::CollisionWorkGroup>(static_cast<std::uint32_t>(a3));                               // sp+4
    const ::kernel::Mat4* const matrixArray = ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(t0));  // s7
    const ::manager::CollisionDbGroup* const localPosArray =
        ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(t1));  // s6
    const std::uint32_t parentInfoArray = static_cast<std::uint32_t>(t2);     // sp+8
    const ::manager::CollisionDbVertexRef* vertList =
        ps2ptr<::manager::CollisionDbVertexRef>(static_cast<std::uint32_t>(t3));  // s5

    const bool writeAlt = (outAltP != nullptr);  // beq s8,zero,0x400e1a80

    // A direct vertex (group g, index v): bone = g*0x60 + boneArray, matrix = g*0x40 +
    // matrixArray, local position = v*0x10 + localPosArray[g].vertices; transformed
    // into the bone's cache slot and registered when its flag byte is clear
    // (0x400e1810, 0x400e18ec, 0x400e1998).
    for (int counter = 2; counter != -1; --counter) {
        if (writeAlt) {
            // 0x400e17f0 ldl/ldr + sdl/sdr: the id pair, before the vertex is resolved
            std::memcpy(outAltP, vertList, sizeof(std::uint64_t));
        }
        const std::int32_t groupIdx = vertList->group;   // lw a0,0(s5)
        const std::uint32_t vertIdx = vertList->vertex;  // lw s3,4(s5)

        if (groupIdx == -1) {
            // ---- 0x400e18a0: multi-parent weighted vertex ----
            const std::uint32_t cachedVert = static_cast<std::uint32_t>(skeletonBase->elements) + vertIdx * 0x10;
            *reinterpret_cast<std::int32_t*>(outSlot) = static_cast<std::int32_t>(cachedVert);  // sw v1,0(s4)

            if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(skeletonBase->modifiedFlags) + vertIdx) == 0) {
                const std::uint32_t redirect = *ps2ptr<std::uint32_t>(vertIdx * 4 + parentInfoArray);  // s2
                const ::manager::CollisionDbVertexRef* listPtr =
                    &ps2ptr<::manager::CollisionDbWeightedVertex>(redirect)->parents[0];  // s1

                vec4f accum;
                {
                    const std::uint32_t g = static_cast<std::uint32_t>(listPtr->group);
                    const std::uint32_t v = listPtr->vertex;
                    ::manager::CollisionWorkGroup* const bone = &boneArray[g];
                    const ::kernel::Mat4* const mat = &matrixArray[g];
                    const std::uint32_t slot = static_cast<std::uint32_t>(bone->vertexPoints.elements) + v * 0x10;
                    if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(bone->vertexPoints.modifiedFlags) + v) == 0) {
                        const vec4f lp = load(ps2ptr<std::uint8_t>(v * 0x10 + localPosArray[g].vertices.addr));
                        vec4f acc = vmulabc_x(load(mat->m[0]), lp);
                        acc = vmaddabc_y(acc, load(mat->m[1]), lp);
                        acc = vmaddabc_z(acc, load(mat->m[2]), lp);
                        store(ps2ptr<std::uint8_t>(slot), vmaddbc_w(acc, load(mat->m[3]), lp));
                        EntryModifiedManager(&bone->vertexPoints.entryCount, static_cast<std::int32_t>(v));
                    }
                    accum = load(ps2ptr<std::uint8_t>(slot));  // lqc2 vf31,0(v1)
                }

                std::int32_t remaining =
                    ps2ptr<::manager::CollisionDbWeightedVertex>(redirect)->parentCount - 2;  // s2 = *(s2)-2
                ++listPtr;
                while (remaining != -1) {
                    const std::uint32_t g = static_cast<std::uint32_t>(listPtr->group);
                    const std::uint32_t v = listPtr->vertex;
                    const vec4f prev = vmove(accum);  // vmove vf29,vf31
                    ::manager::CollisionWorkGroup* const bone = &boneArray[g];
                    const ::kernel::Mat4* const mat = &matrixArray[g];
                    const std::uint32_t slot = static_cast<std::uint32_t>(bone->vertexPoints.elements) + v * 0x10;
                    if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(bone->vertexPoints.modifiedFlags) + v) == 0) {
                        const vec4f lp = load(ps2ptr<std::uint8_t>(v * 0x10 + localPosArray[g].vertices.addr));
                        vec4f acc = vmulabc_x(load(mat->m[0]), lp);
                        acc = vmaddabc_y(acc, load(mat->m[1]), lp);
                        acc = vmaddabc_z(acc, load(mat->m[2]), lp);
                        store(ps2ptr<std::uint8_t>(slot), vmaddbc_w(acc, load(mat->m[3]), lp));
                        EntryModifiedManager(&bone->vertexPoints.entryCount, static_cast<std::int32_t>(v));
                    }
                    accum = vadd(prev, load(ps2ptr<std::uint8_t>(slot)));  // vadd vf31,vf29,vf30
                    --remaining;
                    ++listPtr;
                }
                store(ps2ptr<std::uint8_t>(*reinterpret_cast<const std::uint32_t*>(outSlot)),
                      accum);  // sqc2 vf31,0(*(s4))
                EntryModifiedManager(&skeletonBase->entryCount, static_cast<std::int32_t>(vertIdx));
            }
        } else {
            // ---- 0x400e1810: direct single vertex ----
            const std::uint32_t g = static_cast<std::uint32_t>(groupIdx);
            ::manager::CollisionWorkGroup* const bone = &boneArray[g];
            const ::kernel::Mat4* const mat = &matrixArray[g];
            const std::uint32_t slot = static_cast<std::uint32_t>(bone->vertexPoints.elements) + vertIdx * 0x10;  // s0
            if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(bone->vertexPoints.modifiedFlags) + vertIdx) == 0) {
                const vec4f lp = load(ps2ptr<std::uint8_t>(vertIdx * 0x10 + localPosArray[g].vertices.addr));
                vec4f acc = vmulabc_x(load(mat->m[0]), lp);
                acc = vmaddabc_y(acc, load(mat->m[1]), lp);
                acc = vmaddabc_z(acc, load(mat->m[2]), lp);
                store(ps2ptr<std::uint8_t>(slot), vmaddbc_w(acc, load(mat->m[3]), lp));
                EntryModifiedManager(&bone->vertexPoints.entryCount, static_cast<std::int32_t>(vertIdx));
            }
            *reinterpret_cast<std::int32_t*>(outSlot) = static_cast<std::int32_t>(slot);  // sw s0,0(s4)
        }

        if (writeAlt)
            outAltP += 8;  // addiu s8,s8,8
        ++vertList;        // addiu s5,s5,8
        outSlot += 4;      // addiu s4,s4,4
    }
}

}  // namespace manager
