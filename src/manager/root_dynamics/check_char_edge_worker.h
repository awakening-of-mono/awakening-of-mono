#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"

namespace manager {

std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);  // 0x402A04D0
void GetCollisionEdgePointerVertexPoint(std::int32_t* out,
                                        const std::int32_t* edgeInfo);  // 0x402A24A0
std::int32_t GetCollisionEdgePointerOtherSideCollisionEdge(std::int32_t* out,
                                                           const std::int32_t* edgeInfo);  // 0x402A26F8
void CompletePlaneD(float* plane, const float* point);                                     // 0x402AE130
float GetPointDistanceFromPlane(const float* v1, const float* v2);                         // 0x402AE0A0
float GetPointDistanceSquareFromUnnormalizedPlane(const float* a,
                                                  const float* b);  // 0x402AE048
void GetPlaneFittingPointForUnnormalizedPlane(float* output, const float* plane,
                                              const float* point);  // 0x402AE348
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos,
                                         std::int32_t* finder);  // 0x402A0AF8
void GetGeometryPointerWithCollisionEdgeGlobalPoint(::manager::GeometryPointer* out, const std::int32_t* edgeInfo,
                                                    const float* targetPoint, std::int32_t param4);  // 0x40296940

// Exact port of checkCharEdgeWorker (PREVIEW MANAGER 0x402559E8)
// Name invented: not in the binary
// UPGRADED: mods -- checkCharEdgeWorker is hookable
inline std::uint32_t checkCharEdgeWorker(std::int32_t edgeWork,        // a0 -> s8
                                         const std::uint8_t* edgeRec,  // a1 -> s7
                                         std::int32_t unusedGeoDb,     // a2
                                         std::uint8_t* posVec,         // a3 -> s2
                                         std::int32_t finder,          // t0 -> sp+272
                                         std::int32_t unusedZero,      // t1
                                         std::uint8_t* invMatrix) {    // t2 -> s6
    AOM_MOD_HOOK(checkCharEdgeWorker, edgeWork, edgeRec, unusedGeoDb, posVec, finder, unusedZero, invMatrix);
    using namespace vu0;

    ::manager::EdgeSearchResult* const edgeWorkBase =
        ::kernel::ps2mem::ps2ptr<::manager::EdgeSearchResult>(static_cast<std::uint32_t>(edgeWork));
    std::uint8_t* s2 = posVec;     // probe position vec4
    std::uint8_t* s6 = invMatrix;  // rigid-inverse 4x4 (or 0)

    // ---- frame buffers (binary stack offsets in comments) -------------------
    alignas(16) std::uint8_t closestPoint[16];  // sp+0   closest point on edge
    alignas(16) std::uint8_t backPlane[16];     // sp+16  (-dir) plane
    alignas(16) std::uint8_t dirPlane[16];      // sp+32  (dir) plane (s4)
    alignas(16) std::uint8_t sp64[16];          // sp+64  cross buf / char-local point
    alignas(16) std::uint8_t relPos[16];        // sp+80  rel = pos - v0 (first life)
    alignas(16) std::uint8_t edgeDir[16];       // sp+96  normalized edge direction
    alignas(16) std::uint8_t topPoint[16] = {};
    alignas(16) std::uint8_t pointA[16] = {};
    alignas(16) std::uint8_t pointB[16];     // sp+144 probeB
    alignas(16) std::uint8_t planeAOfs[16];  // sp+160 nA*0.1 scratch
    alignas(16) std::uint8_t planeBOfs[16];  // sp+176 nB*0.1 scratch
    alignas(16) std::uint8_t clipRecord[80] = {};

    // ---- 0x400a59fc/0x400a5a2c: planeA = GetCollisionDBPlane(edgeRec) -------
    //   (return v0 captured into s5 in the NEXT call's delay slot, 0x400a5a40)
    std::uint8_t* s5_planeA = GetCollisionDBPlane(const_cast<std::uint8_t*>(edgeRec));

    std::int32_t vertexPoint[4];
    GetCollisionEdgePointerVertexPoint(vertexPoint, reinterpret_cast<const std::int32_t*>(edgeRec));
    std::uint8_t* s1_v0 =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vertexPoint[0]));  // lw s1,48(sp)
    std::uint8_t* s0_v1 =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vertexPoint[1]));  // lw s0,52(sp)

    // dir plane = v1 - v0 (w keeps v1's, overwritten by CompletePlaneD next)
    {
        vec4f a = load(s0_v1);
        vec4f b = load(s1_v0);
        vec4f dir = vmove_xyz(a, vsub(a, b));
        store(dirPlane, dir);
    }
    // 0x400a5a68: CompletePlaneD(sp+32, v1) -> dirPlane.w = -dot3(dir, v1)
    CompletePlaneD(reinterpret_cast<float*>(dirPlane), reinterpret_cast<const float*>(s0_v1));

    float closestDistSq = 0.0f;  // mtc1 zero,f20 (0x400a5a70)

    // 0x400a5a78: d1 = GetPointDistanceFromPlane(sp+32, pos)
    float d1 = GetPointDistanceFromPlane(reinterpret_cast<const float*>(dirPlane), reinterpret_cast<const float*>(s2));

    if (0.0f < d1) {  // c.olt.s f20,f0 ; bc1f 0x400a5ab8 (0x400a5a80-84)
        // ---- 0x400a5a8c-0x400a5ab4: pos beyond the v1 end --------------------
        //   vf7 = [v1] - [pos] (vsub.xyzw); f20 = vf7.x^2+y^2+z^2; closestPoint = [v1]
        vec4f d = vsub(load(s0_v1), load(s2));
        closestDistSq = dot3(d, d);            // vmul.xyz + vaddbc.x.y/.x.z
        std::memcpy(closestPoint, s0_v1, 16);  // lq v1,0(s0); sq v1,0(sp)
    } else {
        // ---- 0x400a5ab8-0x400a5ad0: (-dir) plane through v0 ------------------
        //   vf6.x = 0xbf800000; vf5 = [sp+32]; vmulbc.xyz.x vf5,vf5,vf6
        //   (xyz mask: w keeps dirPlane.w; CompletePlaneD recompletes it anyway)
        const float kNegOne = -1.0f;  // 0xbf800000
        store(backPlane, vmulbc_xyz_x(load(dirPlane), qmtc2(kNegOne)));
        // 0x400a5ad8: CompletePlaneD(sp+16, v0)
        CompletePlaneD(reinterpret_cast<float*>(backPlane), reinterpret_cast<const float*>(s1_v0));
        // 0x400a5ae4: d2 = GetPointDistanceFromPlane(sp+16, pos)
        float d2 =
            GetPointDistanceFromPlane(reinterpret_cast<const float*>(backPlane), reinterpret_cast<const float*>(s2));

        if (0.0f < d2) {  // c.olt.s f20,f0 (f20 still 0.0) ; bc1f 0x400a5b28
            // ---- 0x400a5af8-0x400a5b20: pos beyond the v0 end ----------------
            vec4f d = vsub(load(s1_v0), load(s2));
            closestDistSq = dot3(d, d);
            std::memcpy(closestPoint, s1_v0, 16);  // lq v1,0(s1); sq v1,0(sp)
        } else {
            // ---- 0x400a5b28-0x400a5bd0: between the endpoints ----------------
            // (v1 = sp+80 was set in the non-likely delay slot at 0x400a5af4)
            // rel = [pos] - [v0] (vsub.xyzw); sqc2 -> sp+80
            vec4f rel = vsub(load(s2), load(s1_v0));
            store(relPos, rel);
            // c1 = dir x rel (vopmula ACC,vf5,vf6 ; vopmsub vf7,vf6,vf5),
            // then vsub.w vf7,vf7,vf7 -> w = 0; sqc2 -> sp+64
            {
                vec4f dirv = load(dirPlane);
                vec4f c1 = vopmsub(vopmula(dirv, rel), rel, dirv);
                store(sp64, c1);  // w = 0
            }
            // |c1|^2 (vmul.xyz + vaddbc.x.y/.x.z; qmfc2 -> f1)
            vec4f c1v = load(sp64);
            float c1sq = dot3(c1v, c1v);
            const float kEps = 0x1.0624dcp-10f;  // one ULP below 0.001f
            if (c1sq < kEps) {                   // c.olt.s f1,f0 ; bc1f 0x400a5b90
                // 0x400a5b84-8c: degenerate — pos is on the edge line.
                //   closestPoint = [pos]; f20 stays 0.0
                std::memcpy(closestPoint, s2, 16);  // lq v0,0(s2); sq v0,0(sp)
            } else {
                // 0x400a5b90-0x400a5ba4: c2 = c1 x dir; vsub.w -> w=0; -> sp+64
                {
                    vec4f cc = load(sp64);
                    vec4f dv = load(dirPlane);
                    vec4f c2 = vopmsub(vopmula(cc, dv), dv, cc);
                    store(sp64, c2);  // w = 0
                }
                // 0x400a5bac: CompletePlaneD(sp+64, v0) — plane through v0
                CompletePlaneD(reinterpret_cast<float*>(sp64), reinterpret_cast<const float*>(s1_v0));
                // 0x400a5bb8: f0 = GetPointDistanceSquareFromUnnormalizedPlane
                //             (sp+64, pos)
                float dsq = GetPointDistanceSquareFromUnnormalizedPlane(reinterpret_cast<const float*>(sp64),
                                                                        reinterpret_cast<const float*>(s2));
                GetPlaneFittingPointForUnnormalizedPlane(reinterpret_cast<float*>(closestPoint),
                                                         reinterpret_cast<const float*>(sp64),
                                                         reinterpret_cast<const float*>(s2));
                closestDistSq = dsq;
            }
        }
    }

    if (s6 != nullptr) {
        vec4f cp = load(closestPoint);
        vec4f r0 = load(s6);
        vec4f r1 = load(s6 + 16);
        vec4f r2 = load(s6 + 32);
        vec4f r3 = load(s6 + 48);
        vec4f acc = vmulabc_x(r0, cp);  // 0x400a5bf4..c00
        acc = vmaddabc_y(acc, r1, cp);
        acc = vmaddabc_z(acc, r2, cp);
        vec4f local = vmaddbc_w(acc, r3, cp);
        store(sp64, local);
        // 0x400a5c08: f1 = *(sp+72) = local.z ; 0x400a5c18: c.ole.s f1,f0
        float lz = *reinterpret_cast<float*>(sp64 + 8);
        const float kZMin = 0x1.999998p-4f;  // one ULP below 0.1f
        if (lz <= kZMin) {                   // bc1t 0x400a5df8, v0=0
            return 0;
        }
    }
    // 0x400a5c24 (or the beql delay slot): f0 = *(s8+0x98) = bestDistSq
    float best = edgeWorkBase->edgeEffectiveHeight;
    if (!(closestDistSq < best)) {
        return 0;
    }

    // ---- 0x400a5c34-0x400a5c44: other-side edge record into sp+80 (s3) ------
    alignas(16) std::int32_t otherEdge[4];  // s3 = sp+80 (buffer reuse)
    if (GetCollisionEdgePointerOtherSideCollisionEdge(otherEdge, reinterpret_cast<const std::int32_t*>(edgeRec)) == 0) {
        return 0;  // beql v0,zero,0x400a5df8
    }
    // 0x400a5c4c: planeB = GetCollisionDBPlane(sp+80) (return v0 used directly)
    std::uint8_t* v0_planeB = GetCollisionDBPlane(reinterpret_cast<std::uint8_t*>(otherEdge));

    {
        vec4f dirv = load(dirPlane);
        float Q = vrsqrt(VF00.w, dot3(dirv, dirv));
        vec4f ndir = vmove_xyz(dirv, vmulq(dirv, Q));
        store(edgeDir, ndir);
    }

    const float kTenth = 0x1.999998p-4f;  // a0 = lui/ori 0x3dcccccc
    vec4f tenth = qmtc2(kTenth);          // qmtc2 a0,vf6 (only .x is read)

    // ---- 0x400a5c94-0x400a5ce4: probeTop = cp + normalize(nA+nB)*kTenth -----
    {
        // vf5=[s5]; vf6=[v0]; vadd.xyz (w = planeA.w); sqc2 -> sp+112
        vec4f nA = load(s5_planeA);
        vec4f nB = load(v0_planeB);
        vec4f navg = vadd_xyz(nA, nB);
        store(topPoint, navg);
        // reload + normalize xyz (same vrsqrt pattern; w preserved)
        navg = load(topPoint);
        float Q = vrsqrt(VF00.w, dot3(navg, navg));
        navg = vmove_xyz(navg, vmulq(navg, Q));
        store(topPoint, navg);
        // vmulbc.xyzw.x by kTenth (ALL FOUR components)
        store(topPoint, vmulbc_x(load(topPoint), tenth));
        // vf5=[closestPoint]; vf6=[sp+112]; vadd.xyz (w = cp.w); sqc2 -> sp+112
        vec4f cp = load(closestPoint);
        vec4f t = load(topPoint);
        vec4f probeTop = vadd_xyz(cp, t);
        store(topPoint, probeTop);
    }

    // ---- 0x400a5ce8-0x400a5d40: probeA = cp + (nA x ndir)*0.1 + nA*0.1 ------
    {
        // vf5=[s5]; vf6=[sp+96]; vopmula/vopmsub -> nA x ndir; vsub.w -> w=0
        vec4f nA = load(s5_planeA);
        vec4f nd = load(edgeDir);
        vec4f e1 = vopmsub(vopmula(nA, nd), nd, nA);
        store(pointA, e1);
        // vmulbc.xyzw.x by kTenth
        store(pointA, vmulbc_x(load(pointA), tenth));
        // sp+160 = nA * kTenth (vmulbc.xyzw.x)
        store(planeAOfs, vmulbc_x(load(s5_planeA), tenth));
        // vadd.xyz sp+128 += sp+160 (w = pointA.w)
        vec4f a = load(pointA);
        vec4f b = load(planeAOfs);
        vec4f sum = vadd_xyz(a, b);
        store(pointA, sum);
        // vadd.xyz: probeA = cp + sp+128 (w = cp.w)
        vec4f cp = load(closestPoint);
        vec4f pr = load(pointA);
        vec4f probeA = vadd_xyz(cp, pr);
        store(pointA, probeA);
    }

    // ---- 0x400a5d44-0x400a5d9c: probeB = cp + (ndir x nB)*0.1 + nB*0.1 ------
    {
        // vf5=[sp+96]; vf6=[v0]; vopmula/vopmsub -> ndir x nB; vsub.w -> w=0
        vec4f nd = load(edgeDir);
        vec4f nB = load(v0_planeB);
        vec4f e2 = vopmsub(vopmula(nd, nB), nB, nd);
        store(pointB, e2);
        // vmulbc.xyzw.x by kTenth
        store(pointB, vmulbc_x(load(pointB), tenth));
        // sp+176 = nB * kTenth (vmulbc.xyzw.x)
        store(planeBOfs, vmulbc_x(load(v0_planeB), tenth));
        // vadd.xyz sp+144 += sp+176
        vec4f a = load(pointB);
        vec4f b = load(planeBOfs);
        vec4f sum = vadd_xyz(a, b);
        store(pointB, sum);
        // vadd.xyz: probeB = cp + sp+144
        vec4f cp = load(closestPoint);
        vec4f pr = load(pointB);
        vec4f probeB = vadd_xyz(cp, pr);
        store(pointB, probeB);
    }

    if (ClipCollisionFinder(clipRecord, pointA, reinterpret_cast<const std::int32_t*>(topPoint),
                            reinterpret_cast<std::int32_t*>(reinterpret_cast<std::uint8_t*>(
                                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finder))))) != nullptr) {
        return 0;
    }
    // ---- 0x400a5dbc-0x400a5dd4: ray 2: probeTop <-> probeB -------------------
    //   a0=sp+192, a1=sp+112 (probeTop), a2=sp+144 (probeB), a3=finder.
    if (ClipCollisionFinder(clipRecord, topPoint, reinterpret_cast<const std::int32_t*>(pointB),
                            reinterpret_cast<std::int32_t*>(reinterpret_cast<std::uint8_t*>(
                                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(finder))))) != nullptr) {
        return 0;
    }

    // ---- 0x400a5dd8-0x400a5df4: exposed edge accepted -------------------------
    edgeWorkBase->edgeEffectiveHeight = closestDistSq;  // swc1 f20,152(s8) — new bestDistSq
    // GetGeometryPointerWithCollisionEdgeGlobalPoint(s8+0x40, otherEdge(sp+80),
    //                                                cp(closestPoint), 0)
    GetGeometryPointerWithCollisionEdgeGlobalPoint(&edgeWorkBase->geometryPointer, otherEdge,
                                                   reinterpret_cast<const float*>(closestPoint), 0);
    edgeWorkBase->found = 1;  // sw v0(=1),32(s8)
    return 1;                 // v0 = 1
}

}  // namespace manager
