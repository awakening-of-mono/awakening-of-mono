#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

// --- Forward-declared callees, EXACT in-TU canonical signatures --------------
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);                             // 0x40291798
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

// =============================================================================
// GetCollisionDBPlane (0x402A04D0) — faithful 1-arg, returns cached plane ptr.
// =============================================================================
// Exact port of GetCollisionDBPlane (RETAIL MANAGER 0x402AC938)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A04D0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBPlane is hookable
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr) {
    AOM_MOD_HOOK(GetCollisionDBPlane, collResultPtr);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const std::int32_t* collResult = reinterpret_cast<const std::int32_t*>(collResultPtr);
    const std::int32_t packed = collResult[1];                                 // lw a1,4(s0)
    const std::int32_t objHandle = collResult[0];                              // lw a0,0(s0)
    const std::int32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // and s3,a1,0xffffff
    const std::int32_t groupIdx =
        (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;  // andi s1,(a1>>24),0x7f
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // jal 0x0026f1a0 -> a3

    std::int32_t s0_plane;  // cache slot (returned)
    std::int32_t regBase;   // EntryModifiedManager a0
    std::int32_t regIdx;    // EntryModifiedManager a1
    bool alreadyMarked;
    alignas(16) std::int32_t fr_vptr[4] = {0, 0, 0, 0};
    alignas(16) std::int32_t fr_alt[6] = {0, 0, 0, 0, 0, 0};  // sp+16 (compact) / sp+48 (full)

    if (packed >= 0) {
        // ---- full-geometry path (0x400f0600) -------------------------------
        const std::int32_t collDataAddr = static_cast<std::int32_t>(layoutClass->collisionData.addr);
        const std::int32_t collWork = static_cast<std::int32_t>(layoutClass->collisionWork);
        ::manager::CollisionDbHeader* const collDb =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(collDataAddr))
                    ->header20.addr)));                                                // collData
        const std::int32_t dbGroups = static_cast<std::int32_t>(collDb->groups.addr);  // collData[8] -> t1 arg
        const std::int32_t planeMgr =
            collWork + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepSurfacePlanes));
        const std::int32_t surfTable =
            static_cast<std::int32_t>(collDb->groups.get()[groupIdx].multiDepSurfaceSlots.addr);
        const std::int32_t remap = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(surfTable + surfIdx * 4));
        s0_plane = ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(planeMgr))->elements + remap * 0x10;
        alreadyMarked =
            (ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                 ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(planeMgr))->modifiedFlags + remap))[0] !=
             0);
        regBase = planeMgr;
        regIdx = remap;

        if (!alreadyMarked) {
            const std::int32_t a2sk = static_cast<std::int32_t>(layoutClass->collisionWork);
            const std::int32_t a3bon = ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(a2sk))->groups;
            const std::int32_t a2grp =
                a2sk + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints));
            const std::int32_t t0mat = static_cast<std::int32_t>(layoutClass->nodeMatrices4.addr);
            const std::int32_t t2par = static_cast<std::int32_t>(collDb->vertexGroupLists.addr);
            const std::int32_t t3blk = static_cast<std::int32_t>(collDb->cornerSurfaces.addr) + remap * 0x40;
            collGetVertexPoints3Full(fr_vptr, fr_alt, a2grp, a3bon, t0mat, dbGroups, t2par, t3blk);
        }
    } else {
        // ---- compact-geometry path (0x400f0518) ----------------------------
        const std::int32_t collWork = static_cast<std::int32_t>(layoutClass->collisionWork);
        const std::int32_t workGroup =
            ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(collWork))->groups +
            groupIdx * static_cast<std::int32_t>(sizeof(::manager::CollisionWorkGroup));
        const std::int32_t planeMgr =
            workGroup + static_cast<std::int32_t>(offsetof(::manager::CollisionWorkGroup, surfacePlanes));
        s0_plane = ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(planeMgr))->elements + surfIdx * 0x10;
        alreadyMarked = (ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                             ps2ptr<::manager::ModifiedManager>(static_cast<std::uint32_t>(planeMgr))->modifiedFlags +
                             surfIdx))[0] != 0);
        regBase = planeMgr;
        regIdx = surfIdx;

        if (!alreadyMarked) {
            collGetVertexPoints3Comp(fr_vptr, fr_alt, layoutClass, static_cast<unsigned int>(groupIdx),
                                     static_cast<unsigned int>(surfIdx));
        }
    }

    if (!alreadyMarked) {
        // build normalised plane into s0 (cross(v0-v1, v1-v2), normalise,
        // w = -dot(n,v0)), then mark via EntryModifiedManager.
        const float* vp0 = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fr_vptr[0])));
        const float* vp1 = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fr_vptr[1])));
        const float* vp2 = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fr_vptr[2])));
        vec4f a = load(vp0), b = load(vp1), c = load(vp2);
        // VU0-rounded lane by lane, as every other writer of this plane cache (vopmula at 0x400f0598 / 0x400f06b0).
        const vec4f e0 = {ps2_fsub(a.x, b.x), ps2_fsub(a.y, b.y), ps2_fsub(a.z, b.z), 0.0f};
        const vec4f e1 = {ps2_fsub(b.x, c.x), ps2_fsub(b.y, c.y), ps2_fsub(b.z, c.z), 0.0f};
        vec4f n = {ps2_fsub(ps2_fmul(e0.y, e1.z), ps2_fmul(e1.y, e0.z)),  // vopmula/vopmsub
                   ps2_fsub(ps2_fmul(e0.z, e1.x), ps2_fmul(e1.z, e0.x)),
                   ps2_fsub(ps2_fmul(e0.x, e1.y), ps2_fmul(e1.x, e0.y)), 0.0f};
        const float d3 = ps2_fadd(ps2_fadd(ps2_fmul(n.x, n.x), ps2_fmul(n.y, n.y)), ps2_fmul(n.z, n.z));
        const float q = vrsqrt(1.0f, d3);
        n.x = ps2_fmul(n.x, q);
        n.y = ps2_fmul(n.y, q);
        n.z = ps2_fmul(n.z, q);
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s0_plane)), n);  // sqc2 vf31,0(s0)
        // w = 0 - ((x + y) + z) with the rounding of vaddbc.x.y / vaddbc.x.z / vsubbc.w.x at
        // 0x400f05dc.., matching GetPointDistanceFromPlane (0x402AE0A0).
        const float* np = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s0_plane)));
        const float dot = ps2_fadd(ps2_fadd(ps2_fmul(np[0], vp0[0]), ps2_fmul(np[1], vp0[1])), ps2_fmul(np[2], vp0[2]));
        reinterpret_cast<float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s0_plane)))[3] = ps2_fsub(0.0f, dot);
        EntryModifiedManager(::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(regBase)), regIdx);
    }

    return ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s0_plane));  // v0 = s0
}

}  // namespace manager
