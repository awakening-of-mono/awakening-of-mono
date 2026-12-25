#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

//   collGetVertexPoints3Comp — 0x40290300
//     a0=out, a1=outAlt, a2=layoutClass, a3=group, t0=surf.
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);

//   collGetVertexPoints3Full — 0x40291798
//     8-GPR ABI: a0=out, a1=outAlt, a2..t3 geometry tables.
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);

//   EntryModifiedManager — 0x402C1130
//     a0=collInfo group base, a1=surfIdx.
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

int32_t GetCollisionEdgePointerGlobalVerticalPlane(int32_t* out0, int32_t* out1, int32_t* out2,
                                                   const int32_t* edgeInfo);

// =============================================================================
// GetCollisionEdgePointerHVPlane (0x40295530) — faithful 5-arg int-returning.
// =============================================================================
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);  // 0x402A04D0, inlined by the binary

// Exact port of GetCollisionEdgePointerHVPlane (RETAIL MANAGER 0x4029FCB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40295530 -- layout class: collision data +0x17C -> +0x184 (in its callees)
// UPGRADED: mods -- GetCollisionEdgePointerHVPlane is hookable
inline int32_t GetCollisionEdgePointerHVPlane(int32_t* outA, int32_t* outB, int32_t* outC, int32_t* outD,
                                              const int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgePointerHVPlane, outA, outB, outC, outD, edgeInfo);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;

    static thread_local const std::uintptr_t s_vptr = ::kernel::ps2mem::createPartition(16, 0x10);
    std::int32_t* const fr_vptr = reinterpret_cast<std::int32_t*>(s_vptr);  // sp+0
    fr_vptr[0] = fr_vptr[1] = fr_vptr[2] = fr_vptr[3] = 0;
    alignas(16) std::uint8_t fr_vplane[16] = {0};   // sp+16
    alignas(16) std::uint8_t fr_edgedir[16] = {0};  // sp+32
    alignas(16) std::uint8_t fr_planeA[16] = {0};   // sp+48
    alignas(16) std::uint8_t fr_planeD[16] = {0};   // sp+64

    std::uint8_t* const surfPlane = GetCollisionDBPlane(
        reinterpret_cast<std::uint8_t*>(const_cast<std::int32_t*>(edgeInfo)));  // 0x400e5578..0x400e5794

    // ---- slope reject (0x400e5798..0x400e57ec) -----------------------------
    //   f1 = surfacePlane.y.  Reject when |y| > 0.95 (0xbf733333 / 0x3f733333).
    const float surfY = reinterpret_cast<const float*>(surfPlane)[1];
    if (surfY < 0.0f) {
        if (surfY < -0.95f)
            return 0;  // bc1t 0x5960, v0=0
    } else {
        if (0.95f < surfY)
            return 0;  // bc1t 0x5960, v0=0
    }

    // ---- vertical-plane / endpoint resolution (0x400e57f0..0x400e5808) -----
    //   GlobalVerticalPlane(out0=fr_vptr, out1=fr_vplane, out2=fr_edgedir, edgeInfo).
    //   Returns the endpoint count; 0 => reject.
    int32_t s2_count = 1;  // addiu s2,zero,1
    int32_t gvpRet = GetCollisionEdgePointerGlobalVerticalPlane(fr_vptr, reinterpret_cast<int32_t*>(fr_vplane),
                                                                reinterpret_cast<int32_t*>(fr_edgedir), edgeInfo);
    if (gvpRet == 0)
        return 0;  // beq v0,zero,0x5960

    // endpoint vertex pointers (loaded at 0x5810/0x5818)
    std::uint8_t* a0_v0 = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fr_vptr[0]));  // a0 = sp[0]
    std::uint8_t* a1_v1 = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fr_vptr[1]));  // a1 = sp[4]

    // outB <- edge-direction vector copy (0x5814..0x5820): only when non-null.
    if (outB)
        std::memcpy(outB, fr_edgedir, 16);  // sq sp+32 -> outB

    // ---- plane A = normalize(cross(vplane, edgedir)) (0x5824..0x5860) ------
    {
        const vec4f v5 = load(fr_vplane), v6 = load(fr_edgedir);
        vec4f n = {ps2_fsub(ps2_fmul(v5.y, v6.z), ps2_fmul(v6.y, v5.z)),  // vopmula/vopmsub
                   ps2_fsub(ps2_fmul(v5.z, v6.x), ps2_fmul(v6.z, v5.x)),
                   ps2_fsub(ps2_fmul(v5.x, v6.y), ps2_fmul(v6.x, v5.y)), 0.0f};  // vsub.w
        n = vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n))));
        store(fr_planeA, n);  // sqc2 -> sp+48
    }

    // 0x400E5870 is bc1tl: its delay slot `addiu s2,zero,-1` runs only when planeA.y < 0.
    if (reinterpret_cast<const float*>(fr_planeA)[1] < 0.0f)
        s2_count = -1;

    // ---- outA <- planeA, planeA.w = -dot(planeA, v0) (0x5878..0x58a0) ------
    if (outA) {
        std::memcpy(outA, fr_planeA, 16);  // sq sp+48 -> outA
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(outA))[3] =
            ps2_fsub(0.0f, dot3(load(reinterpret_cast<std::uint8_t*>(outA)), load(a0_v0)));
    }

    // ---- plane D = normalize(cross(globalSide, edgedir)) (0x58a4..0x58e8) --
    {
        const float* globalSide = ::YUnitVector;
        const vec4f v5 = load(globalSide), v6 = load(fr_edgedir);
        vec4f n = {ps2_fsub(ps2_fmul(v5.y, v6.z), ps2_fmul(v6.y, v5.z)),  // vopmula/vopmsub
                   ps2_fsub(ps2_fmul(v5.z, v6.x), ps2_fmul(v6.z, v5.x)),
                   ps2_fsub(ps2_fmul(v5.x, v6.y), ps2_fmul(v6.x, v5.y)), 0.0f};  // vsub.w
        n = vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n))));
        store(fr_planeD, n);  // sqc2 -> sp+64
    }

    // ---- outD <- planeD, planeD.w = -dot(planeD, v1) (0x58ec..0x5914) ------
    if (outD) {
        std::memcpy(outD, fr_planeD, 16);  // sq sp+64 -> outD
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(outD))[3] =
            ps2_fsub(0.0f, dot3(load(reinterpret_cast<std::uint8_t*>(outD)), load(a1_v1)));
    }

    // ---- outC <- -1.0 * planeD, outC.w = -dot(outC, v0) (0x5918..0x5958) ---
    if (outC) {
        vec4f d = load(fr_planeD);  // lqc2 vf5,0(v1)
        // vmulbc.xyz.x with -1.0 broadcast (qmtc2 0xbf800000 = -1.0f)
        vec4f neg = {-1.0f * d.x, -1.0f * d.y, -1.0f * d.z, d.w};
        store(reinterpret_cast<std::uint8_t*>(outC), neg);  // sqc2 -> s4
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(outC))[3] =
            ps2_fsub(0.0f, dot3(load(reinterpret_cast<std::uint8_t*>(outC)), load(a0_v0)));
    }

    return s2_count;  // v0 = s2
}

}  // namespace manager
