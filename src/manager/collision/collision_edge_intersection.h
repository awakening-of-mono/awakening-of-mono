#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
}
namespace gamecore {
extern int DldSysUndefSymbol;
}
namespace manager {

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
inline void CompletePlaneD(float* plane, const float* point);
inline int clipVectorPlaneVolume(float* outPoint, float* outPlane, const float* segA, const float* segB,
                                 const float* triOrigin, const float* sideRef, const float* edge1, const float* edge2);
extern uint32_t triEdgeNextVertex[4];

// Exact port of collisionEdgeIntersectionTest (RETAIL MANAGER 0x402A65D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029A3B0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collisionEdgeIntersectionTest is hookable
inline int64_t collisionEdgeIntersectionTest(float* workPt, const float* p2, const float* startBlk, int32_t edge,
                                             const float* ctl) {
    AOM_MOD_HOOK(collisionEdgeIntersectionTest, workPt, p2, startBlk, edge, ctl);
    using namespace vu0;

    // ---- frame (sp layout) --------------------------------------------------
    alignas(16) float seg[4];       // sp+0x10: startBlk copy -> segB + hit point
    alignas(16) float hitPlane[4];  // sp+0x20: hit-plane copy
    // sp+0x30: vertex-pointer slots (s3).
    alignas(16) int32_t vptr[4] = {};
    vptr[0] = vptr[1] = vptr[2] = vptr[3] = 0;
    alignas(16) float edgeVec[4];  // sp+0x40 (s0)
    alignas(16) float plane[4];    // sp+0x50 (s1)
    alignas(16) float sweep[4];    // sp+0x60 (s4)

    bool hit = false;  // s6 = 0 @0x400ea3e0

    // ---- resolve the surface's vertex pointers into sp+0x30 -----------------
    const int32_t packed =
        ::kernel::ps2mem::ps2ptr<const ::manager::CollisionEdgeLinkEntry>(static_cast<uint32_t>(edge))
            ->packedSurface;  // lw a3,4(s0)
    const int32_t objHandle =
        ::kernel::ps2mem::ps2ptr<const ::manager::CollisionEdgeLinkEntry>(static_cast<uint32_t>(edge))
            ->layoutObj;                                                  // lw a0,0(s0)
    const int32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // and s2 @0x400ea40c
    const int32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) &
                             ::manager::kCollisionSurfGroupMask;  // srl/andi s1 @0x400ea410
    const int32_t idx0 = ::kernel::ps2mem::ps2ptr<const ::manager::CollisionEdgeLinkEntry>(static_cast<uint32_t>(edge))
                             ->edgeIndex;  // lw s4,8(s0) (jal delay)
    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // jal 0x4026f1a0 (reloc name)

    if (packed < 0) {  // bgez @0x400ea424 (>=0 -> full)
        // compact path @0x400ea42c: a0=sp+0x30, a1=0, a2=layout, a3=group, t0=surf
        collGetVertexPoints3Comp(vptr, nullptr, layoutClass, static_cast<unsigned int>(groupIdx),
                                 static_cast<unsigned int>(surfIdx));
    } else {
        // full path @0x400ea448 (same 8-GPR derivation as 0x40295038 / 0x402a27e0):
        const int32_t collDataAddr = static_cast<int32_t>(layoutClass->collisionData.addr);
        ::manager::CollisionDbHeader* const collD =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(collDataAddr))
                    ->header20.addr));                                      // lw t4,32(v1)
        const int32_t dbGroups = static_cast<int32_t>(collD->groups.addr);  // lw t1,8(t4)
        const int32_t surfTable =
            static_cast<int32_t>(collD->groups.get()[groupIdx].multiDepSurfaceSlots.addr);  // lw v1,84(v0)
        const int32_t remap =
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(surfTable + surfIdx * 4));  // lw t3,0(t2)
        // addiu t3,a2,340 forms &layoutClass->nodeQuats; the two loads below are 32 and 8 past it.
        const int32_t a2sk = static_cast<int32_t>(layoutClass->collisionWork);  // lw a2,32(t3)
        const int32_t a3bon = ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(a2sk))
                                  ->groups;                                           // lw a3,36(a2)
        const int32_t t0mat = static_cast<int32_t>(layoutClass->nodeMatrices4.addr);  // lw t0,8(t3)
        const int32_t t2par = static_cast<int32_t>(collD->vertexGroupLists.addr);     // lw t2,20(t4)
        const int32_t t3blk =
            static_cast<int32_t>(collD->cornerSurfaces.addr) + remap * 0x40;  // lw t5,24(t4); sll+addu
        collGetVertexPoints3Full(
            vptr, nullptr, a2sk + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
            a3bon, t0mat, dbGroups, t2par, t3blk);
    }

    // ---- endpoint pick @0x400ea4a8-4dc --------------------------------------
    const int32_t ptr0 = vptr[idx0];                                     // lw a1,0(a0) @0x400ea4bc
    const int32_t idx1 = static_cast<int32_t>(triEdgeNextVertex[idx0]);  // lw v0 (0x403191c0[idx0])
    const int32_t ptr1 = vptr[idx1];                                     // lw v1,0(v0) @0x400ea4d4
    // 0x402A66F0/0x402A6704: the binary also stores ptr0/ptr1 to sp+0/sp+4; nothing reads them.
    store(seg, load(startBlk));  // lq a2,0(s7); sq a2,16(sp)

    // ---- edge vector @0x400ea4e0-4ec: *ptr1 - *ptr0 (xyz; w = ptr1->w) ------
    {
        vec4f p1q = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptr1)));  // lqc2 vf5,0(v1)
        vec4f p0q = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptr0)));  // lqc2 vf6,0(s2)
        vec4f e = vsub(p1q, p0q);                                                          // vsub.xyz vf5,vf5,vf6
        e.w = p1q.w;
        store(edgeVec, e);  // sqc2 vf5,0(s0)
    }

    // ---- plane = normalize(cross(edge, YUnitVector)) @0x400ea4fc-534 --------
    {
        vec4f e = load(edgeVec);                                   // lqc2 vf5,0(s0)
        vec4f g = load(::YUnitVector);                             // lqc2 vf6,0(v0)
        vec4f n = vopmsub(vopmula(e, g), g, e);                    // = cross(e, g)
        n.w = n.w - n.w;                                           // vsub.w vf7,vf7,vf7
        store(plane, n);                                           // sqc2 vf7,0(s1)
        vec4f v5 = load(plane);                                    // lqc2 vf5,0(s1)
        const float d3 = v5.x * v5.x + v5.y * v5.y + v5.z * v5.z;  // vmul.xyz + .w bc-adds
        const float q = vrsqrt(1.0f, d3);                          // vrsqrt Q,vf0w,vf7w
        v5.x *= q;
        v5.y *= q;
        v5.z *= q;         // vmulq.xyz (w stays 0)
        store(plane, v5);  // sqc2 vf5,0(s1)
    }

    // @0x400ea538: only a0 is set for the jal; a1 = ptr0 (live since 0x400ea4bc).
    CompletePlaneD(plane, reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                              static_cast<uint32_t>(ptr0))));  // plane.w = 0 - dot3(n,*ptr0)

    // ---- sweep = edge + ctl @0x400ea544-550 (vadd.xyz; w = edge.w) ----------
    {
        vec4f e = load(edgeVec);  // lqc2 vf5,0(s0)
        vec4f c = load(ctl);      // lqc2 vf6,0(s5)
        vec4f s = vadd(e, c);     // vadd.xyz vf5,vf5,vf6
        s.w = e.w;
        store(sweep, s);  // sqc2 vf5,0(s4)
    }

    // ---- the two triangle tests @0x400ea574 / @0x400ea5a0 -------------------
    const float* pt0f = reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptr0)));
    int hitResult = clipVectorPlaneVolume(seg, plane, p2, seg, pt0f, pt0f, sweep, edgeVec);
    if (hitResult == 0) {  // bnel @0x400ea57c
        hitResult = clipVectorPlaneVolume(seg, plane, p2, seg, pt0f, pt0f, ctl, sweep);
    }
    if (hitResult != 0) {              // taken bnel / beq @0x400ea5a8
        hit = true;                    // addiu s6,zero,1
        store(hitPlane, load(plane));  // lq v0,80(sp); sq v0,32(sp)
    }

    if (hit) {
        store(workPt, load(seg));
        store(workPt + 4, load(hitPlane));
    }
    return hit;  // daddu v0,s6,zero
}
