#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "layout_collision_work_struct.h"

namespace kernel {
void iosGetStabXZVector(float* out, const float* in);
}  // namespace kernel

namespace manager {

//   collGetVertexPoints3Comp — 0x40290300
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);

//   collGetVertexPoints3Full — 0x40291798
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);

//   EntryModifiedManager — 0x402C1130
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

void CompletePlaneD(float* plane, const float* point);

inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);

void GetPlaneFittingPointForUnnormalizedPlane(float* output, const float* plane, const float* point);

inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);  // 0x402A04D0, inlined by the binary

// Exact port of GetCollisionEdgePointerGlobalVerticalPlane (RETAIL MANAGER 0x4029F7C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40295038 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionEdgePointerGlobalVerticalPlane is hookable
inline int32_t GetCollisionEdgePointerGlobalVerticalPlane(int32_t* out0, int32_t* out1, int32_t* out2,
                                                          const int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgePointerGlobalVerticalPlane, out0, out1, out2, edgeInfo);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;

    static thread_local const std::uintptr_t s_fr = ::kernel::ps2mem::createPartition(0x70, 0x10);
    std::memset(reinterpret_cast<void*>(s_fr), 0, 0x70);
    std::int32_t* const fr_vptr = reinterpret_cast<std::int32_t*>(s_fr);        // sp+0
    alignas(16) std::uint8_t fr_scratch16[16] = {0};                            // sp+16 (s3)
    alignas(16) std::uint8_t fr_scratch32[16] = {0};                            // sp+32 (s1)
    std::int32_t* const fr_vptr2 = reinterpret_cast<std::int32_t*>(s_fr + 48);  // sp+48

    // Normalise is vmul.xyz / vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z / vrsqrt / vmulq.xyz; plane.w is
    // 0 - ((x + y) + z) of vmul.xyz (vaddbc.x.y / vaddbc.x.z / vsubbc.w.x at 0x400e524c.., 0x400e5364..,
    // 0x400e5470.., 0x400e54ec..), so a point at the anchor vertex reads exactly 0 in GetPointDistanceFromPlane.

    {
        const std::int32_t packed = edgeInfo[1];                                   // lw a3,4(s3)
        const std::int32_t objHandle = edgeInfo[0];                                // lw a0,0(s3)
        const std::int32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // and s1,a3,0x00ffffff
        const std::int32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) &
                                      ::manager::kCollisionSurfGroupMask;  // andi s0,(a3>>24),0x7f
        ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // jal 0x0026f1a0 -> a2

        if (packed < 0) {  // 0x400e5098 bgez -> full
            // compact path (0x400e50a4): out=sp+0, outAlt=0.
            collGetVertexPoints3Comp(fr_vptr, /*outAlt*/ nullptr, layoutClass, static_cast<unsigned int>(groupIdx),
                                     static_cast<unsigned int>(surfIdx));
        } else {
            // full path (0x400e50b8): same 8-GPR setup as HVPlane, out=sp+0.
            const std::int32_t collDataAddr = static_cast<std::int32_t>(layoutClass->collisionData.addr);
            ::manager::CollisionDbHeader* const collDb = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(collDataAddr))
                    ->header20.addr);                                                      // collData
            const std::int32_t dbGroups = static_cast<std::int32_t>(collDb->groups.addr);  // collData[8]
            const std::int32_t surfTable =
                static_cast<std::int32_t>(collDb->groups.get()[groupIdx].multiDepSurfaceSlots.addr);
            const std::int32_t remap = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(surfTable + surfIdx * 4));
            const std::int32_t a2sk = static_cast<std::int32_t>(layoutClass->collisionWork);
            const std::int32_t a3bon = static_cast<std::int32_t>(
                ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(a2sk))->groups);
            const std::int32_t a2grp =
                a2sk + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints));
            const std::int32_t t0mat = static_cast<std::int32_t>(layoutClass->nodeMatrices4.addr);
            const std::int32_t t2par = static_cast<std::int32_t>(collDb->vertexGroupLists.addr);
            const std::int32_t t3blk = static_cast<std::int32_t>(collDb->cornerSurfaces.addr) + remap * 0x40;
            collGetVertexPoints3Full(fr_vptr, /*outAlt*/ nullptr, a2grp, a3bon, t0mat, dbGroups, t2par, t3blk);
        }
    }

    std::int32_t s7thirdV;
    {
        const std::int32_t* table = &triNextVertexIndex();
        const std::int32_t idx0 = edgeInfo[2];
        const std::int32_t v0_first = fr_vptr[idx0];
        const std::int32_t idx1 = table[idx0];
        const std::int32_t v0_second = fr_vptr[idx1];
        const std::int32_t idx2 = table[idx1];
        out0[1] = v0_second;
        out0[0] = v0_first;
        s7thirdV = fr_vptr[idx2];
    }

    std::uint8_t* const surfPlane = GetCollisionDBPlane(
        reinterpret_cast<std::uint8_t*>(const_cast<std::int32_t*>(edgeInfo)));  // 0x400e5150..0x400e5388

    ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(fr_scratch32), reinterpret_cast<const float*>(surfPlane));
    //   CompletePlaneD(sp+32, out0[0])               (0x400e539c)
    CompletePlaneD(reinterpret_cast<float*>(fr_scratch32),
                   reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(out0[0]))));
    //   GetPlaneFittingPoint(sp+16, sp+32, out0[1])  (0x400e53b0)
    GetPlaneFittingPoint(
        reinterpret_cast<::vu0::vec4f*>(fr_scratch16), *reinterpret_cast<const ::vu0::vec4f*>(fr_scratch32),
        *reinterpret_cast<const ::vu0::vec4f*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(out0[1]))));

    {
        const float* v0v = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(out0[0])));
        const float* fit = reinterpret_cast<const float*>(fr_scratch16);
        float* seg = reinterpret_cast<float*>(fr_vptr2);  // sp+48
        seg[0] = ps2_fsub(v0v[0], fit[0]);                // vsub.xyz 0x400e53c8
        seg[1] = ps2_fsub(v0v[1], fit[1]);
        seg[2] = ps2_fsub(v0v[2], fit[2]);

        const float dx2_dz2 = ps2_fadd(ps2_fmul(seg[0], seg[0]), ps2_fmul(seg[2], seg[2]));  // add.s f3,f1,f0
        // 0x3c23d708 = 0.00999999046f.  if (dx2_dz2 < that) reject (v0=0).
        if (dx2_dz2 < 0.00999999046f)
            return 0;  // bc1t 0x5504

        const float dy2 = ps2_fmul(seg[1], seg[1]);
        const float ratio = ::vu0::ps2_div(dy2, dx2_dz2);  // div.s f0,f0,f3
        // 0x41fae147 = 31.36f.  if (31.36 < ratio) reject (v0=0, set at 0x53f8).
        if (31.36f < ratio)
            return 0;  // !bc1f -> 0x5508 v0=0
    }

    // =====================================================================
    // BLOCK 6 (0x400e5430..0x400e5500): success — edge dir (out1) + plane (out2).
    // =====================================================================
    std::uint8_t* v0v = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(out0[0]));  // s0
    {
        // edge vector = out0[1]_vertex - out0[0]_vertex (xyz); .w from v1.
        vec4f v1q = load(reinterpret_cast<const float*>(
            ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(out0[1]))));  // lqc2 vf5,0(v1)
        vec4f v0q = load(reinterpret_cast<const float*>(v0v));            // lqc2 vf6,0(s0)
        const vec4f edge = {ps2_fsub(v1q.x, v0q.x), ps2_fsub(v1q.y, v0q.y), ps2_fsub(v1q.z, v0q.z),
                            v1q.w};                   // vsub.xyz; .w from v1
        store(reinterpret_cast<float*>(out1), edge);  // sqc2 vf5,0(s6)
    }

    // out2 = cross(edge(out1), globalRef 0x40033060), .w = -dot(out2, v0).
    {
        const float* globalRef = ::YUnitVector;
        vec4f e = load(reinterpret_cast<const float*>(out1));  // lqc2 vf5,0(s6)
        vec4f g = load(globalRef);                             // lqc2 vf6,0(v0)
        vec4f n = cross3(e, g);                                // vopmula/vopmsub/vsub.w
        store(reinterpret_cast<float*>(out2), n);              // sqc2 vf7,0(s2)
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out2))[3] =
            ps2_fsub(0.0f, dot3(load(reinterpret_cast<std::uint8_t*>(out2)), load(v0v)));  // out2.w = -dot(out2,v0)
    }

    //   GetPlaneFittingPointForUnnormalizedPlane(sp+16, out2, s7) (0x400e548c)
    GetPlaneFittingPointForUnnormalizedPlane(
        reinterpret_cast<float*>(fr_scratch16), reinterpret_cast<const float*>(out2),
        reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s7thirdV))));

    // refit = fittingPoint(sp+16) - v0; store to sp+32.
    {
        const float* fit = reinterpret_cast<const float*>(fr_scratch16);
        const float* v0f = reinterpret_cast<const float*>(v0v);
        float* refit = reinterpret_cast<float*>(fr_scratch32);
        refit[0] = ps2_fsub(fit[0], v0f[0]);  // vsub.xyz 0x400e549c
        refit[1] = ps2_fsub(fit[1], v0f[1]);
        refit[2] = ps2_fsub(fit[2], v0f[2]);
    }

    // out2 = normalize(cross(edge(out1), refit(sp+32))), .w = -dot(out2, v0).
    {
        vec4f e = load(reinterpret_cast<const float*>(out1));          // lqc2 vf5,0(s6)
        vec4f r = load(reinterpret_cast<const float*>(fr_scratch32));  // lqc2 vf6,0(s1)
        vec4f n = cross3(e, r);                                        // cross(out1,sp+32)
        n = vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n))));        // rsqrt-normalise
        store(reinterpret_cast<float*>(out2), n);                      // sqc2 vf5,0(s2)
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out2))[3] =
            ps2_fsub(0.0f, dot3(load(reinterpret_cast<std::uint8_t*>(out2)), load(v0v)));  // out2.w = -dot(out2,v0)
    }

    return 1;  // addiu v0,zero,1
}

}  // namespace manager
