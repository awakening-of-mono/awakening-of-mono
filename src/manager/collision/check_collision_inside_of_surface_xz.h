#pragma once

#include <cstdint>
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj, uint32_t layoutIdx,
                                                         uint32_t surfIdx);      // 0x402944A0
inline void GetCollisionDBVertexPoint(int32_t* out, const int32_t* collResult);  // 0x4029FEC0

// Exact port of CheckCollisionInsideOfSurfaceXZ (RETAIL MANAGER 0x402B3928)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A7080 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- CheckCollisionInsideOfSurfaceXZ is hookable
inline int32_t CheckCollisionInsideOfSurfaceXZ(uint64_t* out, int32_t obj, const float* point) {
    AOM_MOD_HOOK(CheckCollisionInsideOfSurfaceXZ, out, obj, point);
    using namespace vu0;

    ::manager::LayoutClass* const lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400f70c4
    // 400f70d0/dc: signed BYTE loads (`lb`), each its own early-out with v0 already zeroed.
    if (lc->collisionEnable == 0)
        return 0;
    if (static_cast<int8_t>(lc->collisionActive) == 0)
        return 0;

    // 400f70e8..f4: lc->[0x184]->[0x20]->[0x08] = the surface header (s6), whose +0x10 is the
    // independent-surface COUNT.
    ::manager::CollisionDbHeader* const collInfo = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(lc->collisionData.addr))
            ->header20.addr);
    const ::manager::CollisionDbGroup* const surfHdr = collInfo->groups.get();
    if (surfHdr->surfaceCount <= 0) {
        return 0;  // 400f70f8 blez
    }

    const float kEps = 0x1.4f8b58p-16f;      // 0x37A7C5AC (f21)
    const float kNegEps = -0x1.4f8b58p-16f;  // 0xB7A7C5AC (f2 at 400f727c)
    const float kOne = 1.0f;                 // 0x3F800000 (f22)

    // sp+0: the collision record; sp+16: its vertex pointers.
    alignas(16) int32_t collRec[2] = {};
    alignas(16) int32_t verts[4] = {};

    for (int32_t i = 0;; ++i) {
        // 400f7128..38: (layoutClass, partIdx = 0, surfIdx = i) -> the 16-byte bounding sphere.
        const float* bnd =
            reinterpret_cast<const float*>(getLayoutClassCollisionIndepSurfBoundary(lc, 0, static_cast<uint32_t>(i)));
        const float radius = bnd[3];  // lwc1 f0,12(v1)

        // 400f7144..70: vsub.xyzw, vmul.xz, vaddbc.x.z -- the XZ-plane squared distance
        // between the sphere centre and the query point, compared against r*r.
        const vec4f d = vsub(load(bnd), load(point));
        const float distXZ2 = d.x * d.x + d.z * d.z;
        if (distXZ2 < radius * radius) {  // c.olt.s f1,f0
            // 400f7164/78/80: the collision record the next two callees both take.
            collRec[0] = obj;
            collRec[1] = static_cast<int32_t>(static_cast<uint32_t>(i) | ::manager::kCollisionSurfInGroup);
            GetCollisionDBVertexPoint(verts, collRec);  // 400f717c

            const vec4f vA = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(verts[0])));
            const vec4f vB = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(verts[1])));
            const vec4f vC = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(verts[2])));
            const vec4f vP = load(point);

            // 400f7184..d0: three vsub.xyz, each stored and then given a ZERO Y lane.
            const vec4f e1 = {vB.x - vA.x, 0.0f, vB.z - vA.z, vB.w};
            const vec4f e2 = {vC.x - vA.x, 0.0f, vC.z - vA.z, vC.w};
            const vec4f ep = {vP.x - vA.x, 0.0f, vP.z - vA.z, vP.w};

            // 400f71e0..ec: n = e1 x e2 (pure Y, since both edges are Y-flat), w forced to 0.
            const vec4f n = vopmsub(vopmula(e1, e2), e2, e1);

            // 400f71ec..7230: u = dot3(n x e2, ep) / dot3(n x e2, e1)
            const vec4f p2 = vopmsub(vopmula(n, e2), e2, n);
            const float uNum = p2.x * ep.x + p2.y * ep.y + p2.z * ep.z;
            const float uDen = p2.x * e1.x + p2.y * e1.y + p2.z * e1.z;
            const float u = ::vu0::ps2_div(uNum, uDen);  // div.s f0,f2,f3

            // 400f7234..78: v = dot3(n x e1, ep) / dot3(n x e1, e2)
            const vec4f p1 = vopmsub(vopmula(n, e1), e1, n);
            const float vNum = p1.x * ep.x + p1.y * ep.y + p1.z * ep.z;
            const float vDen = p1.x * e2.x + p1.y * e2.y + p1.z * e2.z;
            const float v = ::vu0::ps2_div(vNum, vDen);  // div.s f1,f2,f3

            // 400f728c/98/ac: three ordered compares, each falling through to the next surface.
            if (kNegEps < u && kNegEps < v && (u + v - kOne) < kEps) {
                // 400f72b8..d0: the attribute address, then its first DOUBLEWORD to *out.
                const int32_t attr = GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(collRec));
                *out = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attr));  // ld / sd
                return 1;
            }
        }

        // 400f72d8/dc/e0/e4: the COUNT is re-loaded from surfHdr+0x10 every iteration.
        if (i + 1 >= surfHdr->surfaceCount) {
            return 0;  // 400f72ec
        }
    }
}

}  // namespace manager
