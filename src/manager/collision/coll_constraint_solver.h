#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "layout_collision_work_struct.h"

namespace manager {
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
inline int clipVectorPlaneVolume(float* outPoint, float* outPlane, const float* v0, const float* v1, const float* v2,
                                 const float* v3, const float* v4,
                                 const float* v5);                            // 0x402e56f4
void GetCollisionDBSurfBoundary(float* out, const std::int32_t* collResult);  // 0x40294620
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);                  // 0x402A04D0
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);  // 0x40291798
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300

inline std::uint32_t triEdgeNextVertex[4] = {1u, 2u, 0u, 0u};
inline std::uint32_t triEdgePrevVertex[4] = {2u, 0u, 1u, 0u};

// Exact port of collConstraintSolver (RETAIL MANAGER 0x402A21F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40297A78 -- layout class +0x17C -> +0x184
// UPGRADED: mods -- collConstraintSolver is hookable
inline std::uint32_t collConstraintSolver(float scale, std::uint32_t* out, std::uint32_t* outPlane,
                                          const float* segStart, std::uint32_t* state, std::uint64_t surface) {
    AOM_MOD_HOOK(collConstraintSolver, scale, out, outPlane, segStart, state, surface);
    using ::kernel::ps2mem::ps2ptr;
    using vu0::vec4f;

    std::uint32_t* geoHandle =
        reinterpret_cast<std::uint32_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(surface)));
    const std::uint8_t groupByte = reinterpret_cast<std::uint8_t*>(geoHandle)[7];  // *(t0+7)

    // ----- prologue: resolve layout class and read the per-edge "modified" flag -----
    ::manager::LayoutClass* lc0 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0])));
    ::manager::LayoutClass* lcp = lc0;
    std::uint8_t* p1 =
        ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(static_cast<const std::int32_t>(lcp->collisionData.addr)));
    ::manager::CollisionDbHeader* p2 = ps2ptr<::manager::CollisionDbHeader>(
        reinterpret_cast<const ::manager::LayoutCollisionData*>(p1)->header20.addr);
    const std::int8_t modFlag =
        static_cast<std::int8_t>(p2->groups.get()[groupByte & ::manager::kCollisionSurfGroupMask].compact);

    // ----- shared per-half state (Ghidra locals; both halves use the same arrays) -----
    bool hitFlag = false;           // uStack_90 / uStack_a4
    std::uint8_t scaledNormal[16];  // auStack_180 (state-quad boundary from GetCollisionDBSurfBoundary)
    std::uint8_t accPts[3][16];     // auStack_1e0[0..2] (= *seedSlot[i] + scaled constr. normal)
    // edgeRef, seedSlot and edgeOut live in the low-4GB arena: collGetVertexPoints3Full / collGetVertexPoints3Comp take
    // them as 4-byte words.  +0x00 edgeRef (24 B), +0x20 seedSlot, +0x30 edgeOut.
    static thread_local const std::uintptr_t s_fetch = ::kernel::ps2mem::createPartition(0x60, 0x10);
    std::uint32_t* const edgeRef =
        reinterpret_cast<std::uint32_t*>(s_fetch);  // uStack_1b0../uStack_1a0..: 3 {node,idx} pairs (8B each)
    std::uint8_t runState[16];                      // uStack_190../uStack_1b0..: running state quad
    std::uint8_t clipOut1[16];                      // uStack_120 (clipVectorPlaneVolume out1 -> out[0x10..])
    std::uint8_t clipOut2[16];                      // auStack_110 (clipVectorPlaneVolume out2 -> outPlane)

    // constraint-edge normal slot (pauStack_88 / pauStack_9c) + resolved layout
    // (iStack_84 / iStack_98) for the per-neighbour self-edge surface lookup.
    std::uint8_t* constraintSlot = nullptr;
    ::manager::LayoutClass* selfLayout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(0));

    std::uint32_t* const seedSlot = reinterpret_cast<std::uint32_t*>(s_fetch + 0x20);
    std::uint32_t* const edgeOut =
        reinterpret_cast<std::uint32_t*>(s_fetch + 0x30);  // uStack_170/uStack_16c/uStack_168 (dyn 2nd output)
    std::memset(seedSlot, 0, 0x20);
    {
        const std::int32_t node = static_cast<std::int32_t>(geoHandle[1]) & ::manager::kCollisionSurfIndexMask;
        const std::int32_t klass = (static_cast<std::int32_t>(geoHandle[1]) >> ::manager::kCollisionSurfGroupShift) &
                                   ::manager::kCollisionSurfGroupMask;
        ::manager::LayoutClass* layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0])));
        ::manager::LayoutClass* lc = layout;
        // also build the constraint plane (pauStack_88) BEFORE the seed fetch overwrites
        // the layout-tree scratch (matches the binary order: the constraint plane is the
        // slot from the very first inlined GetCollisionDBPlane at the top of each half).
        if (constraintSlot == nullptr)
            constraintSlot = GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(geoHandle));
        selfLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0]))))));  // iStack_84/98

        // state quad + boundary
        std::memcpy(runState, state, 16);  // uStack_190.. = *state
        GetCollisionDBSurfBoundary(reinterpret_cast<float*>(scaledNormal),
                                   ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(surface)));  // auStack_180

        // scale constraint normal by f21 (= scale, the f12->f21 prologue value)
        std::uint8_t constraintScaled[16];
        vu0::store(reinterpret_cast<float*>(constraintScaled),
                   vu0::vmulbc_xyz_x(vu0::load(constraintSlot), vu0::qmtc2(scale)));

        // seed vertex fetch + edge-ref population
        if (static_cast<std::int32_t>(geoHandle[1]) < 0) {
            collGetVertexPoints3Comp(seedSlot, edgeOut, layout, static_cast<unsigned int>(klass),
                                     static_cast<unsigned int>(node));
            edgeRef[0] = static_cast<std::uint32_t>(klass);
            edgeRef[1] = edgeOut[0];
            edgeRef[2] = static_cast<std::uint32_t>(klass);
            edgeRef[3] = edgeOut[1];
            edgeRef[4] = static_cast<std::uint32_t>(klass);
            edgeRef[5] = edgeOut[2];
        } else {
            const std::int32_t i9 = static_cast<const std::int32_t>(lc->collisionWork);
            std::uint8_t* collWork = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(i9));
            ::manager::CollisionDbHeader* collDbHeader = ps2ptr<::manager::CollisionDbHeader>(
                ps2ptr<::manager::LayoutCollisionData>(
                    static_cast<std::uint32_t>(static_cast<const std::int32_t>(lc->collisionData.addr)))
                    ->header20.addr);
            std::int32_t remap = *ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(
                static_cast<std::int32_t>(collDbHeader->groups.get()[klass].multiDepSurfaceSlots.addr) + node * 4));
            collGetVertexPoints3Full(
                seedSlot, edgeRef,
                i9 + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                reinterpret_cast<const ::manager::LayoutCollisionWork*>(collWork)->groups,
                static_cast<const std::int32_t>(lc->nodeMatrices4.addr),
                static_cast<const std::int32_t>(collDbHeader->groups.addr),
                static_cast<const std::int32_t>(collDbHeader->vertexGroupLists.addr),
                static_cast<const std::int32_t>(collDbHeader->cornerSurfaces.addr) + remap * 0x40);
        }

        for (int i = 0; i < 3; ++i) {
            vec4f a = vu0::load(ps2ptr<std::uint8_t>(seedSlot[i])), b = vu0::load(constraintScaled);
            vu0::store(reinterpret_cast<float*>(accPts[i]), vu0::vadd_xyz(a, b));
        }
    }

    std::uint8_t* edgeTbl = nullptr;          // iStack_94
    std::uint16_t* compactVertIdx = nullptr;  // puStack_a8
    {
        ::manager::LayoutClass* lc = reinterpret_cast<::manager::LayoutClass*>((reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0]))))));
        ::manager::CollisionDbHeader* l20 =
            ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                    static_cast<std::uint32_t>(static_cast<const std::int32_t>(lc->collisionData.addr)))
                    ->header20.addr)));
        std::uint32_t u15 = static_cast<std::uint32_t>(geoHandle[1]) & ::manager::kCollisionSurfIndexMask;
        std::uint32_t u14 = (static_cast<std::uint32_t>(geoHandle[1]) >> ::manager::kCollisionSurfGroupShift) &
                            ::manager::kCollisionSurfGroupMask;
        if (modFlag == 0) {
            if (static_cast<std::int32_t>(geoHandle[1]) < 0) {
                edgeTbl = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                    static_cast<std::int32_t>(l20->groups.get()[u14].surfaces.addr) + u15 * 0x34 + 0xc));
            } else {
                edgeTbl = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                    static_cast<const std::int32_t>(l20->cornerSurfaces.addr) +  // *(l20+0x18), not *(lc+0x18)
                    *ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(
                        u15 * 4 + static_cast<std::int32_t>(l20->groups.get()[u14].multiDepSurfaceSlots.addr))) *
                        0x40 +
                    0x18));
            }
        } else {
            compactVertIdx = reinterpret_cast<std::uint16_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                static_cast<std::int32_t>(l20->groups.get()[u14].surfaces.addr) + u15 * 0x14 + 8)));
        }
    }

    // ----- iterate the 3 neighbour constraints -----
    for (std::int32_t iEdge = 0; iEdge < 3; ++iEdge) {
        std::int32_t neighbourPacked = 0;
        bool active = false;
        if (modFlag == 0) {
            const ::manager::CollisionDbEdge* rec =
                reinterpret_cast<const ::manager::CollisionDbEdge*>(edgeTbl + iEdge * 0xc);
            std::uint32_t word4 = rec->nextSurface;
            if (word4 != 0xffffffffu) {
                std::int32_t word8 = rec->nextGroup;
                neighbourPacked = (word8 << ::manager::kCollisionSurfGroupShift) | static_cast<std::int32_t>(word4);
                if (word8 < 0)
                    neighbourPacked |= static_cast<std::int32_t>(::manager::kCollisionSurfInGroup);
                active = true;
            }
        } else {
            std::uint16_t* a = compactVertIdx + iEdge * 2;
            if ((a[0] & 0x8000) == 0) {
                neighbourPacked =
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(a[1]) | ::manager::kCollisionSurfInGroup);
                active = true;
            }
        }
        if (!active)
            continue;

        // rebuild neighbour plane
        std::uint32_t neighbourRef[2] = {geoHandle[0], static_cast<std::uint32_t>(neighbourPacked)};
        std::uint8_t* nslot = GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(neighbourRef));

        // half-space sign:  dot3(plane, scaledNormal) + plane.w  (lines 365-374); negative side only.
        vec4f pl = vu0::load(nslot);
        vec4f sn = vu0::load(scaledNormal);
        float s = vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fmul(pl.x, sn.x), vu0::ps2_fmul(pl.y, sn.y)),
                                              vu0::ps2_fmul(pl.z, sn.z)),
                                pl.w);
        if (!(s < 0.0f))
            continue;

        // ---- primary clip ----
        std::uint8_t* const seedPt = ps2ptr<std::uint8_t>(seedSlot[iEdge]);
        std::uint8_t sumPt[16];
        vu0::store(reinterpret_cast<float*>(sumPt),
                   vu0::vadd_xyz(vu0::load(seedPt), vu0::vmulbc_xyz_x(vu0::load(nslot), vu0::qmtc2(scale))));
        std::int32_t remap = triEdgeNextVertex[iEdge];
        std::uint8_t edge0[16];
        std::uint8_t edge1[16];
        {
            vec4f a = vu0::load(accPts[remap]), b = vu0::load(accPts[iEdge]);  // *pauStack_7c == acc[i]
            vu0::store(reinterpret_cast<float*>(edge0),
                       vu0::vmove_xyz(a, vu0::vsub(a, b)));  // auStack_140 = acc[DAT[i]]-acc[i]
            vec4f c = vu0::load(sumPt);
            vu0::store(reinterpret_cast<float*>(edge1), vu0::vmove_xyz(c, vu0::vsub(c, b)));
        }  // auStack_130 = sumPt - acc[i]
        const int hit =
            clipVectorPlaneVolume(reinterpret_cast<float*>(clipOut1), reinterpret_cast<float*>(clipOut2), segStart,
                                  reinterpret_cast<const float*>(runState),
                                  reinterpret_cast<const float*>(accPts[iEdge]), reinterpret_cast<const float*>(seedPt),
                                  reinterpret_cast<const float*>(edge0), reinterpret_cast<const float*>(edge1));
        if (hit != 0) {
            out[2] = 0;
            out[3] = 0;
            out[0x10] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 0);
            out[0x11] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 4);
            out[0x12] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 8);
            out[0x13] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 12);
            out[0] = geoHandle[0];
            out[1] = geoHandle[1];
            if ((geoHandle[1] & ::manager::kCollisionSurfInGroup) == 0) {
                out[0xc] = 3;
            } else {
                ::manager::LayoutClass* lcx =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0])));
                out[0xc] = 2;
                const ::kernel::Mat4* mat = &lcx->nodeMatrices10.get()[groupByte & ::manager::kCollisionSurfGroupMask];
                const vec4f v = vu0::load(clipOut1);
                vec4f acc = vu0::vmulabc_x(vu0::load(mat->m[0]), v);
                acc = vu0::vmaddabc_y(acc, vu0::load(mat->m[1]), v);
                acc = vu0::vmaddabc_z(acc, vu0::load(mat->m[2]), v);
                const vec4f r = vu0::vmaddbc_w(acc, vu0::load(mat->m[3]), v);
                // the scale is *(layoutClass+0xa0), not mat+0xa0
                vu0::store(reinterpret_cast<std::uint8_t*>(out) + 0x10,
                           vu0::vmove_xyz(r, vu0::vmul(r, vu0::load(lcx->invScale))));  // vmul.xyz
            }
            hitFlag = true;
            std::memcpy(runState, clipOut1, 16);  // uStack_190.. = uStack_120
            std::memcpy(outPlane, clipOut2, 16);  // *puStack_b0 = auStack_110
        }

        // ---- self-edge pass (puStack_80/puStack_70 = &edgeRef[2*i]) ----
        std::int32_t selfNode = static_cast<std::int32_t>(edgeRef[iEdge * 2 + 0]);  // *puStack_80
        std::int32_t selfIdx = static_cast<std::int32_t>(edgeRef[iEdge * 2 + 1]);   // puStack_80[1] = uStack_100
        std::int32_t selfBase;
        if (static_cast<std::uint32_t>(selfNode) == 0xffffffffu) {
            selfBase = static_cast<const std::int32_t>(selfLayout->collisionWork) +
                       static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexNormals));
        } else {
            selfBase = ps2ptr<::manager::LayoutCollisionWork>(
                           static_cast<std::uint32_t>(static_cast<const std::int32_t>(selfLayout->collisionWork)))
                           ->groups +
                       selfNode * static_cast<std::int32_t>(sizeof(::manager::CollisionWorkGroup)) +
                       static_cast<std::int32_t>(offsetof(::manager::CollisionWorkGroup, vertexNormals));
        }
        std::uint8_t* selfPtr = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(selfBase));  // iStack_fc
        std::uint8_t* selfQ = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
            selfIdx * 0x10 + reinterpret_cast<const ::manager::ModifiedManager*>(selfPtr)->elements));
        if (ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                reinterpret_cast<const ::manager::ModifiedManager*>(selfPtr)->modifiedFlags + selfIdx))[0] == 0) {
            // not-yet-modified: copy the constraint plane quad into the self slot, register.
            std::memcpy(selfQ, constraintSlot, 16);
            // a0/a1 are still selfBase and selfIdx from the mark-byte load: not (0,0).
            ::manager::EntryModifiedManager(
                ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(selfBase)), selfIdx);
        } else {
            std::uint8_t selfSum[16];
            vu0::store(reinterpret_cast<float*>(selfSum),
                       vu0::vadd_xyz(vu0::load(seedPt), vu0::vmulbc_x(vu0::load(selfQ), vu0::qmtc2(scale))));
            std::uint8_t se0[16];
            std::uint8_t se1[16];
            {
                vec4f a = vu0::load(accPts[iEdge]), b = vu0::load(selfSum);  // *pauStack_7c == acc[i]
                vu0::store(reinterpret_cast<float*>(se0),
                           vu0::vmove_xyz(a, vu0::vsub(a, b)));  // auStack_140 = acc[i]-selfSum
                vec4f c = vu0::load(sumPt);
                vu0::store(reinterpret_cast<float*>(se1), vu0::vmove_xyz(c, vu0::vsub(c, b)));
            }  // auStack_130 = sumPt-selfSum
            const int hit =
                clipVectorPlaneVolume(reinterpret_cast<float*>(clipOut1), reinterpret_cast<float*>(clipOut2), segStart,
                                      reinterpret_cast<const float*>(runState), reinterpret_cast<const float*>(selfSum),
                                      reinterpret_cast<const float*>(seedPt), reinterpret_cast<const float*>(se0),
                                      reinterpret_cast<const float*>(se1));
            if (hit != 0) {
                out[2] = 0;
                out[3] = 0;
                out[0x10] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 0);
                out[0x11] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 4);
                out[0x12] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 8);
                out[0x13] = *reinterpret_cast<const std::uint32_t*>(clipOut1 + 12);
                out[0] = geoHandle[0];
                out[1] = geoHandle[1];
                if ((geoHandle[1] & ::manager::kCollisionSurfInGroup) == 0) {
                    out[0xc] = 3;
                } else {
                    ::manager::LayoutClass* lcx = ::manager::GetLayoutClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0])));
                    out[0xc] = 2;
                    const ::kernel::Mat4* mat =
                        &lcx->nodeMatrices10.get()[groupByte & ::manager::kCollisionSurfGroupMask];
                    const vec4f v = vu0::load(clipOut1);
                    vec4f acc = vu0::vmulabc_x(vu0::load(mat->m[0]), v);
                    acc = vu0::vmaddabc_y(acc, vu0::load(mat->m[1]), v);
                    acc = vu0::vmaddabc_z(acc, vu0::load(mat->m[2]), v);
                    const vec4f r = vu0::vmaddbc_w(acc, vu0::load(mat->m[3]), v);
                    // the scale is *(layoutClass+0xa0), not mat+0xa0
                    vu0::store(reinterpret_cast<std::uint8_t*>(out) + 0x10,
                               vu0::vmove_xyz(r, vu0::vmul(r, vu0::load(lcx->invScale))));  // vmul.xyz
                }
                hitFlag = true;
                std::memcpy(runState, clipOut1, 16);  // uStack_190.. = uStack_120
                std::memcpy(outPlane, clipOut2, 16);  // *puStack_b0 = auStack_110
            }
        }
    }

    return hitFlag;
}

inline std::int32_t transformCollisionPoint(float* outPoint, const std::int32_t* entry, const float* refParam,
                                            std::int32_t useCurrent);  // RETAIL 0x4029E568

// Exact port of collConstraintSolver4D (RETAIL MANAGER 0x402A37A0)
// Name invented: not in the binary
// UPGRADED: mods -- collConstraintSolver4D is hookable
// UNRECOVERABLE: the source position of f12 among the six integer arguments (independent PS2
// argument pools). CHOICE: float first, as collConstraintSolver above.
inline std::uint32_t collConstraintSolver4D(float scale, std::uint32_t* out, std::uint32_t* outPlane,
                                            const float* point, const float* startPos, const std::uint32_t* state,
                                            const std::int32_t* entry) {
    AOM_MOD_HOOK(collConstraintSolver4D, scale, out, outPlane, point, startPos, state, entry);
    using ::kernel::ps2mem::ps2ptr;
    using vu0::ps2_fadd;
    using vu0::ps2_fmul;
    using vu0::vec4f;

    const auto at = [](std::int32_t addr) { return ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(addr)); };
    const auto word = [](const std::uint8_t* p, int off) { return *reinterpret_cast<const std::int32_t*>(p + off); };
    const auto scaleXyz = [](vec4f v, float s) {
        v.x = ps2_fmul(v.x, s);
        v.y = ps2_fmul(v.y, s);
        v.z = ps2_fmul(v.z, s);
        return v;
    };
    const auto mulMat = [](const std::uint8_t* m, vec4f v) {
        return vu0::mat4_mul_vec4(vu0::load(m), vu0::load(m + 0x10), vu0::load(m + 0x20), vu0::load(m + 0x30), v);
    };

    const std::int32_t klass = reinterpret_cast<const std::uint8_t*>(entry)[7] & ::manager::kCollisionSurfGroupMask;
    std::uint8_t* const lc0 = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(at(entry[0])));
    const std::int32_t info0 = static_cast<std::int32_t>(
        ps2ptr<::manager::LayoutCollisionData>(reinterpret_cast<const ::manager::LayoutClass*>(lc0)->collisionData.addr)
            ->header20.addr);
    const bool compact =
        ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
            ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info0))->groups.addr)))[klass]
            .compact != 0;

    const std::int32_t node = entry[1] & ::manager::kCollisionSurfIndexMask;
    const std::int32_t group = (entry[1] >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    std::int32_t neighbours;
    {
        std::uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(at(entry[0])));
        const std::int32_t info =
            static_cast<std::int32_t>(ps2ptr<::manager::LayoutCollisionData>(
                                          reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionData.addr)
                                          ->header20.addr);
        const ::manager::CollisionDbGroup* const row =
            &ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info))->groups.addr)))[group];
        if (compact)
            neighbours = static_cast<std::int32_t>(row->surfaces.addr) + node * 0x14 + 8;
        else if (entry[1] < 0)
            neighbours = static_cast<std::int32_t>(row->surfaces.addr) + node * 0x34 + 0x0C;
        else
            neighbours =
                static_cast<std::int32_t>(
                    ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info))->cornerSurfaces.addr) +
                (word(at(static_cast<std::int32_t>(row->multiDepSurfaceSlots.addr) + (node << 2)), 0) << 6) + 0x18;
    }

    bool hit = false;
    std::uint8_t* const selfPlane =
        GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(const_cast<std::int32_t*>(entry)));
    std::uint8_t* const selfLayout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(at(entry[0])));
    alignas(16) float boundary[4];
    alignas(16) std::uint8_t runState[16];
    std::memcpy(runState, state, 16);
    GetCollisionDBSurfBoundary(boundary, entry);
    const vec4f scaledSelf = scaleXyz(vu0::load(selfPlane), scale);

    static thread_local const std::uintptr_t s_fetch = ::kernel::ps2mem::createPartition(0x60, 0x10);
    std::uint32_t* const verts = reinterpret_cast<std::uint32_t*>(s_fetch);
    std::uint32_t* const edgeRef = reinterpret_cast<std::uint32_t*>(s_fetch + 0x10);
    std::uint32_t* const edgeAlt = reinterpret_cast<std::uint32_t*>(s_fetch + 0x30);
    {
        std::uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(at(entry[0])));
        ::manager::LayoutClass* const lcLayout = reinterpret_cast<::manager::LayoutClass*>(lc);
        if (entry[1] < 0) {
            collGetVertexPoints3Comp(verts, edgeAlt, lcLayout, static_cast<unsigned int>(group),
                                     static_cast<unsigned int>(node));
            for (int k = 0; k < 3; ++k) {
                edgeRef[k * 2] = static_cast<std::uint32_t>(group);
                edgeRef[k * 2 + 1] = edgeAlt[k];
            }
        } else {
            const std::int32_t info =
                static_cast<std::int32_t>(ps2ptr<::manager::LayoutCollisionData>(
                                              reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionData.addr)
                                              ->header20.addr);
            const std::int32_t rows = static_cast<std::int32_t>(
                ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info))->groups.addr);
            const std::int32_t vtx =
                static_cast<std::int32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionWork);
            const std::int32_t tri = word(at(static_cast<std::int32_t>(ps2ptr<::manager::CollisionDbGroup>(
                                                                           static_cast<std::uint32_t>(rows))[group]
                                                                           .multiDepSurfaceSlots.addr) +
                                             (node << 2)),
                                          0);
            collGetVertexPoints3Full(
                verts, edgeRef,
                vtx + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(vtx))->groups,
                static_cast<std::int32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices4.addr),
                rows,
                static_cast<std::int32_t>(
                    ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info))->vertexGroupLists.addr),
                static_cast<std::int32_t>(
                    ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(info))->cornerSurfaces.addr) +
                    (tri << 6));
        }
    }
    alignas(16) std::uint8_t acc[3][16];
    for (int k = 2; k >= 0; --k)
        vu0::store(acc[k], vu0::vadd_xyz(vu0::load(ps2ptr<std::uint8_t>(verts[k])), scaledSelf));

    alignas(16) float clipPoint[4];
    alignas(16) float clipPlane[4];
    const auto record = [&]() {
        out[2] = 0;
        std::memcpy(out + 0x10, clipPoint, 16);
        out[3] = 0;
        out[0] = static_cast<std::uint32_t>(entry[0]);
        out[1] = static_cast<std::uint32_t>(entry[1]);
        if ((static_cast<std::uint32_t>(entry[1]) & ::manager::kCollisionSurfInGroup) != 0) {
            ::manager::LayoutClass* const lcObj = ::manager::GetLayoutClass(at(entry[0]));
            std::uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
            out[0xC] = 2;
            const std::uint8_t* const mat =
                at(static_cast<std::int32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices10.addr) +
                   ((reinterpret_cast<const std::uint8_t*>(entry)[7] & ::manager::kCollisionSurfGroupMask) << 6));
            vec4f r = mulMat(mat, vu0::load(clipPoint));
            const vec4f s = vu0::load(lcObj->invScale);
            r.x = ps2_fmul(r.x, s.x);
            r.y = ps2_fmul(r.y, s.y);
            r.z = ps2_fmul(r.z, s.z);
            vu0::store(out + 4, r);
        } else {
            out[0xC] = 3;
        }
        hit = true;
        std::memcpy(runState, clipPoint, 16);
        std::memcpy(outPlane, clipPlane, 16);
    };

    for (std::int32_t i = 0; i < 3; ++i) {
        std::int32_t packed;
        if (compact) {
            const std::uint16_t* const pair = ps2ptr<std::uint16_t>(static_cast<std::uint32_t>(neighbours + i * 4));
            if ((pair[0] & 0x8000) != 0)
                continue;
            packed = static_cast<std::int32_t>(pair[1] | ::manager::kCollisionSurfInGroup);
        } else {
            const std::uint8_t* const rec = at(neighbours + i * 0x0C);
            const std::int32_t idx = word(rec, 4);
            if (idx == -1)
                continue;
            const std::int32_t grp = word(rec, 8);
            packed = (grp << ::manager::kCollisionSurfGroupShift) | idx;
            if (grp < 0)
                packed |= static_cast<std::int32_t>(::manager::kCollisionSurfInGroup);
        }
        std::int32_t ref[2] = {entry[0], packed};
        const vec4f nPlane = vu0::load(GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(ref)));
        const vec4f bnd = vu0::load(boundary);
        const float side = ps2_fadd(
            ps2_fadd(ps2_fadd(ps2_fmul(nPlane.x, bnd.x), ps2_fmul(nPlane.y, bnd.y)), ps2_fmul(nPlane.z, bnd.z)),
            nPlane.w);
        if (!(side < 0.0f))
            continue;

        const std::uint8_t* const base = ps2ptr<std::uint8_t>(verts[i]);
        alignas(16) float sumPt[4];
        vu0::store(sumPt, vu0::vadd_xyz(vu0::load(base), scaleXyz(nPlane, scale)));
        alignas(16) float moved[4];
        transformCollisionPoint(moved, ref, startPos, 1);
        alignas(16) float mid[4];
        {
            const vec4f half = {0.5f, 0.0f, 0.0f, 0.0f};
            vec4f w = half;
            w.w = vu0::vsubbc_x(vu0::VF00, half).w;
            vu0::store(mid, vu0::vmaddbc_xyz_w(vu0::vmulbc_xyz_x(vu0::load(point), half), vu0::load(moved), w));
        }
        const auto tryClip = [&](const float* origin, const float* e0, const float* e1) {
            const float* const segB = reinterpret_cast<const float*>(runState);
            const float* const sideRef = reinterpret_cast<const float*>(base);
            int r = clipVectorPlaneVolume(clipPoint, clipPlane, mid, segB, origin, sideRef, e0, e1);
            if (r == 0)
                r = clipVectorPlaneVolume(clipPoint, clipPlane, point, segB, origin, sideRef, e0, e1);
            if (r == 0)
                r = clipVectorPlaneVolume(clipPoint, clipPlane, moved, segB, origin, sideRef, e0, e1);
            if (r != 0)
                record();
        };

        alignas(16) float e0[4];
        alignas(16) float e1[4];
        {
            const vec4f a = vu0::load(acc[i]);
            vec4f d0 = vu0::vsub(vu0::load(acc[triEdgeNextVertex[i]]), a);
            d0.w = vu0::load(acc[triEdgeNextVertex[i]]).w;
            vec4f d1 = vu0::vsub(vu0::load(sumPt), a);
            d1.w = sumPt[3];
            vu0::store(e0, d0);
            vu0::store(e1, d1);
        }
        tryClip(reinterpret_cast<const float*>(acc[i]), e0, e1);

        const std::int32_t selfNode = static_cast<std::int32_t>(edgeRef[i * 2]);
        const std::int32_t selfIdx = static_cast<std::int32_t>(edgeRef[i * 2 + 1]);
        const std::int32_t selfBase =
            selfNode == -1
                ? static_cast<std::int32_t>(
                      reinterpret_cast<const ::manager::LayoutClass*>(selfLayout)->collisionWork) +
                      static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexNormals))
                : ps2ptr<::manager::LayoutCollisionWork>(
                      static_cast<std::uint32_t>(static_cast<std::int32_t>(
                          reinterpret_cast<const ::manager::LayoutClass*>(selfLayout)->collisionWork)))
                          ->groups +
                      selfNode * static_cast<std::int32_t>(sizeof(::manager::CollisionWorkGroup)) +
                      static_cast<std::int32_t>(offsetof(::manager::CollisionWorkGroup, vertexNormals));
        if (*at(ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(selfBase))->modifiedFlags + selfIdx) ==
            0) {
            std::memcpy(
                at(ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(selfBase))->elements + (selfIdx << 4)),
                selfPlane, 16);
            ::manager::EntryModifiedManager(ps2ptr<std::int32_t>(static_cast<std::uint32_t>(selfBase)), selfIdx);
            continue;
        }
        vec4f selfQ = vu0::load(
            at(ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(selfBase))->elements + (selfIdx << 4)));
        selfQ = scaleXyz(selfQ, scale);
        selfQ.w = ps2_fmul(selfQ.w, scale);
        alignas(16) float selfSum[4];
        vu0::store(selfSum, vu0::vadd_xyz(vu0::load(base), selfQ));
        {
            const vec4f s = vu0::load(selfSum);
            vec4f d0 = vu0::vsub(vu0::load(acc[i]), s);
            d0.w = vu0::load(acc[i]).w;
            vec4f d1 = vu0::vsub(vu0::load(sumPt), s);
            d1.w = sumPt[3];
            vu0::store(e0, d0);
            vu0::store(e1, d1);
        }
        tryClip(selfSum, e0, e1);
    }
    return hit;
}

}  // namespace manager
