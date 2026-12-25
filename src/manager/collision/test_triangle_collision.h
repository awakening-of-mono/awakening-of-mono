#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

// rule 4(b) seam for the per-triangle callback word (t0); defined in link/link_bridges.h.
extern "C" int aomcc_clip_execTriCallback(std::uint32_t ps2CodeWord, std::int32_t obj, std::uintptr_t block,
                                          std::uintptr_t arg);
// The hit callback word (t2): the world hit, the object, the block, the argument and f12 = the depth.
extern "C" int aomcc_clip_execTriHitCallback(std::uint32_t ps2CodeWord, const float* hit, std::int32_t obj,
                                             std::uintptr_t block, std::uintptr_t arg, float depth);

// ClipCollisionDirectCallBackOneObj (0x402A7330)
// __int64 (outResult, dirVec, rayStruct, layoutHandle, cb1, cb2, cb3, cbParam)
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);

// GetGeometryPointerCollisionDB (0x402ACBD0)
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);

namespace dynclose_repro_testtri_detail {

// Exact port of resolveTriangleId (RETAIL MANAGER 0x402B0488)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3AF8 -- layout class: collision data +0x17C -> +0x184
// the MIPS at reloc 0x400F3AF8.
// UPGRADED: mods -- resolveTriangleId is hookable
inline int32_t resolveTriangleId(const std::uint8_t* entry) {
    AOM_MOD_HOOK(resolveTriangleId, entry);
    using ::kernel::ps2mem::ps2ptr;

    const ::manager::GeometryPointer* const geo = reinterpret_cast<const ::manager::GeometryPointer*>(entry);
    int32_t packedId = geo->parentNodeId;  // lw v1,4(s1)
    int32_t objHandle = geo->object;       // lw a0,0(s1)  -> object handle
    int32_t groupIndex = (packedId >> ::manager::kCollisionSurfGroupShift) &
                         ::manager::kCollisionSurfGroupMask;               // srl s0,v1,24 ; andi s0,s0,0x7F
    int32_t surfaceIndex = packedId & ::manager::kCollisionSurfIndexMask;  // and s2,v1,0x00FFFFFF

    ::manager::LayoutClass* lc = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // jal 0x4026F1A0

    int32_t surfaceIndexX4 = surfaceIndex << 2;  // sll a2,s2,2
    int32_t blk = static_cast<int32_t>(lc->collisionData.addr);
    int32_t v0re = geo->parentNodeId;  // lw v0,4(s1)  (re-load for sign test)
    ::manager::CollisionDbHeader* cls = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
        ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(blk))
            ->header20.addr);  // lw a0,32(a0) (delay slot; runs both paths)

    if (v0re < 0) {  // bgez v0 NOT taken -> indexed form
        const ::manager::CollisionDbGroup* const node = &cls->groups.get()[groupIndex];
        std::uint8_t flag = node->compact;
        if (flag != 0) {
            int32_t base = static_cast<int32_t>(node->surfaces.addr);
            int32_t idx = ((surfaceIndexX4 + surfaceIndex) << 2) + base;                 // v0=a6; +s2; <<2; +base
            return ps2ptr<const ::manager::CollisionDbCompactSurface>(static_cast<std::uint32_t>(idx))
                ->attribute;
        } else {
            int32_t base = static_cast<int32_t>(node->surfaces.addr);
            int32_t idx = (surfaceIndex << 1);
            idx = (idx + surfaceIndex) << 2;
            idx = (idx + surfaceIndex) << 2;
            idx += base;
            return ps2ptr<const ::manager::CollisionDbSurface>(static_cast<std::uint32_t>(idx))
                ->attribute;  // lw v0,48(v0)
        }
    } else {                                                            // v0re >= 0 -> packed-handle form
        int32_t surf = static_cast<int32_t>(cls->cornerSurfaces.addr);  // lw a0,24(a0)
        int32_t off = static_cast<int32_t>(
            cls->groups.get()[groupIndex].multiDepSurfaceSlots.addr);  // lw v1,8(a0) ; addu v1,a1,v1 ; lw v0,84(v1)
        int32_t e =
            *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(surfaceIndexX4 + off));
        int32_t node = (e << 6) + surf;
        return ps2ptr<const ::manager::CollisionDbCornerSurface>(static_cast<std::uint32_t>(node))
            ->attribute;  // lw v0,60(v1)
    }
}

}  // namespace dynclose_repro_testtri_detail

// Exact port of testTriangleCollisionWithBottom (RETAIL MANAGER 0x4029D178)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40292DC0 -- tests the y-plane crossing point, and probes the surface below that point (not below the start)
// UPGRADED: mods -- testTriangleCollisionWithBottom is hookable
inline int32_t testTriangleCollisionWithBottom(int outPoint, int startPos, int endPos, int collObj, int unused4,
                                               int unused5) {
    AOM_MOD_HOOK(testTriangleCollisionWithBottom, outPoint, startPos, endPos, collObj, unused4, unused5);
    using namespace vu0;
    using P = std::uintptr_t;
    using ::kernel::ps2mem::ps2ptr;

    // s7 = base, s5 = +0x10, s4 = +0x20, s6 = +0x40 (.data 0x403203C0 / 0x40320400).
    const P kScratch = static_cast<P>(cell::manager::rayPolygonScratch);
    float* const blkV0 = reinterpret_cast<float*>(kScratch + 0x00);
    float* const blkE1 = reinterpret_cast<float*>(kScratch + 0x10);
    float* const blkE2 = reinterpret_cast<float*>(kScratch + 0x20);
    float* const blkTriY = reinterpret_cast<float*>(kScratch + 0x30);
    float* const blkRay = reinterpret_cast<float*>(kScratch + 0x40);

    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(collObj)));
    const int32_t blk = static_cast<int32_t>(lc->collisionData.addr);
    ::manager::CollisionDbHeader* const collDb = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
        ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(blk))->header20.addr);
    int32_t polygon = static_cast<int32_t>(collDb->polygons.addr);
    const auto xform = [](const float* m, vec4f v) {
        vec4f acc = vmulabc_x(load(m + 0), v);
        acc = vmaddabc_y(acc, load(m + 4), v);
        acc = vmaddabc_z(acc, load(m + 8), v);
        return vmaddbc_w(acc, load(m + 12), v);
    };
    const vec4f localFrom =
        xform(ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices10.addr))),
              load(ps2ptr<float>(static_cast<std::uint32_t>(startPos))));  // sp+0x00
    const vec4f localTo =
        xform(ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices10.addr))),
              load(ps2ptr<float>(static_cast<std::uint32_t>(endPos))));  // sp+0x10

    const float EPSILON_NEG = -1.9999999494757503e-05f;  // 0xB7A7C5AC
    const float EPSILON_POS = 1.9999999494757503e-05f;   // 0x37A7C5AC

    for (int32_t i = 0; i < static_cast<int32_t>(collDb->polygonCount); ++i, polygon += 0x20) {
        const float* T = ps2ptr<float>(static_cast<std::uint32_t>(polygon));
        const float v0x = T[2];
        const float v0z = T[3];
        blkE1[0] = T[4] - v0x;
        blkE1[2] = T[5] - v0z;
        blkE2[0] = T[6] - v0x;
        blkV0[0] = v0x;
        blkV0[2] = v0z;
        blkE2[2] = T[7] - v0z;
        *blkTriY = T[1];
        const float triY = T[1];

        if (!(localTo.y < triY))
            continue;
        if (!(triY < localFrom.y))
            continue;

        const float t = ::vu0::ps2_div(triY - localFrom.y, localTo.y - localFrom.y);
        const vec4f vf7t = qmtc2(t);
        const vec4f vf8w = vsubbc_x(VF00, vf7t);  // vsubbc.w.x: w = 1 - t
        vec4f hit = vmaddbc_w(vmulabc_x(localTo, vf7t), localFrom, vf8w);
        hit.w = localTo.w;  // vmaddbc.xyz keeps vf5.w

        blkRay[0] = hit.x - v0x;
        blkRay[2] = hit.z - v0z;
        const vec4f vf5 = load(blkE1);
        const vec4f vf6 = load(blkE2);
        const vec4f vf7 = load(blkRay);

        // vf8 = (vf5 x vf6).xyz; vopmsub already returns w = 0.
        vec4f acc_c = vopmula(vf5, vf6);
        const vec4f vf8c = vopmsub(acc_c, vf6, vf5);
        acc_c = vopmula(vf8c, vf6);
        vec4f vf9 = vopmsub(acc_c, vf6, vf8c);
        vec4f vf11 = vmul(vf9, vf7);
        const float num_u = vf11.x + vf11.y + vf11.z;
        vf11 = vmul(vf9, vf5);
        const float den_u = vf11.x + vf11.y + vf11.z;
        const float bary_u = ::vu0::ps2_div(num_u, den_u);
        acc_c = vopmula(vf8c, vf5);
        vf9 = vopmsub(acc_c, vf5, vf8c);
        vf11 = vmul(vf9, vf7);
        const float num_v = vf11.x + vf11.y + vf11.z;
        vf11 = vmul(vf9, vf6);
        const float den_v = vf11.x + vf11.y + vf11.z;
        const float bary_v = ::vu0::ps2_div(num_v, den_v);

        if (bary_u < EPSILON_NEG)
            continue;
        if (bary_v < EPSILON_NEG)
            continue;
        if ((bary_u + bary_v - 1.0f) > EPSILON_POS)
            continue;

        hit.w = 1.0f;
        alignas(16) float worldHit[4];  // sp+0x20
        store(worldHit,
              xform(ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr))), hit));

        alignas(16) float probeEnd[4];  // sp+0x80
        std::memcpy(probeEnd, worldHit, 16);
        probeEnd[1] = probeEnd[1] + -1000.0f;  // 0xC47A0000

        alignas(16) std::uint8_t clipOut[576] = {};  // sp+0x30
        const int CB3_JUDGE_PTR = static_cast<int>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionJudgeAttrCheck));
        bool accept = false;
        if (ClipCollisionDirectCallBackOneObj(clipOut, worldHit, probeEnd,
                                              static_cast<unsigned long long>(static_cast<std::uint32_t>(collObj)), 0,
                                              0, CB3_JUDGE_PTR, 0) != 0) {
            uint8_t* const geo = GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(clipOut));
            const int32_t triId = dynclose_repro_testtri_detail::resolveTriangleId(geo);
            if (collDb->version < 4) {
                accept = triId ==
                         ps2ptr<const ::manager::CollisionDbPolygon>(static_cast<std::uint32_t>(polygon))->triangleId;
            } else {
                const std::uint32_t idTab = collDb->polygonIdTable.addr;
                accept =
                    static_cast<int32_t>(*ps2ptr<std::int16_t>(static_cast<std::uint32_t>(triId << 1) + idTab)) ==
                    static_cast<int32_t>(
                        ps2ptr<const ::manager::CollisionDbPolygon>(static_cast<std::uint32_t>(polygon))->mappedId);
            }
        }
        if (!accept)
            continue;

        std::memcpy(ps2ptr<float>(static_cast<std::uint32_t>(outPoint)), worldHit, 16);
        return 1;
    }
    return 0;
}

// Exact port of isTriangleHitDeepEnough (RETAIL MANAGER 0x402B0578), unnamed FUN_402b0578 -- retail-only
// Name invented: not in the binary
// The hit callback GetWaterSurfacePositionYExtend hands testTriangleCollisionWithCallback; reads only a3 and f12.
inline int32_t isTriangleHitDeepEnough(const float* minDepth, float depth) {
    return *minDepth <= depth ? 1 : 0;
}

// Exact port of testTriangleCollisionWithCallback (RETAIL MANAGER 0x4029CD20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402929B0 -- tests the y-plane crossing point, requires the surface below
// it only when `mode` is set, and hands the hit and its depth to a second callback
// UPGRADED: mods -- testTriangleCollisionWithCallback is hookable
inline int testTriangleCollisionWithCallback(float* outPoint, const float* p0, const float* p1,
                                             std::uintptr_t collisionObj, int32_t mode, std::uint32_t triCallbackWord,
                                             std::uint32_t hitCallbackWord, std::uintptr_t callbackArg) {
    AOM_MOD_HOOK(testTriangleCollisionWithCallback, outPoint, p0, p1, collisionObj, mode, triCallbackWord,
                 hitCallbackWord, callbackArg);
    using namespace vu0;
    using P = std::uintptr_t;
    using ::kernel::ps2mem::ps2ptr;

    // s5 = base, s7 = +0x10, s6 = +0x20, s8 = +0x40.
    const P kScratch = static_cast<P>(cell::manager::rayPolygonScratch);
    float* const blkV0 = reinterpret_cast<float*>(kScratch + 0x00);
    float* const blkE1 = reinterpret_cast<float*>(kScratch + 0x10);
    float* const blkE2 = reinterpret_cast<float*>(kScratch + 0x20);
    float* const blkTriY = reinterpret_cast<float*>(kScratch + 0x30);
    float* const blkRay = reinterpret_cast<float*>(kScratch + 0x40);

    const int32_t collObj = static_cast<int32_t>(static_cast<std::uint32_t>(collisionObj));

    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(collObj)));
    const int32_t blk = static_cast<int32_t>(lc->collisionData.addr);
    ::manager::CollisionDbHeader* const collDb = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
        ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(blk))->header20.addr);
    int32_t polygon = static_cast<int32_t>(collDb->polygons.addr);
    const float* const toLocal =
        ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices10.addr)));
    const auto xform = [](const float* m, vec4f v) {
        vec4f acc = vmulabc_x(load(m + 0), v);
        acc = vmaddabc_y(acc, load(m + 4), v);
        acc = vmaddabc_z(acc, load(m + 8), v);
        return vmaddbc_w(acc, load(m + 12), v);
    };
    const vec4f localP0 = xform(toLocal, load(p0));  // sp+0x00
    const vec4f localP1 = xform(toLocal, load(p1));  // sp+0x10

    const float EPSILON_NEG = -1.9999999494757503e-05f;  // 0xB7A7C5AC
    const float EPSILON_POS = 1.9999999494757503e-05f;   // 0x37A7C5AC

    for (int32_t polyIndex = 0; polyIndex < static_cast<int32_t>(collDb->polygonCount); ++polyIndex, polygon += 0x20) {
        const float* T = ps2ptr<float>(static_cast<std::uint32_t>(polygon));
        const float v0x = T[2];
        const float v0z = T[3];
        blkE1[0] = T[4] - v0x;
        blkE1[2] = T[5] - v0z;
        blkE2[0] = T[6] - v0x;
        blkV0[0] = v0x;
        blkV0[2] = v0z;
        blkE2[2] = T[7] - v0z;
        const float triY = T[1];
        *blkTriY = triY;

        if (triCallbackWord != 0) {
            if (aomcc_clip_execTriCallback(triCallbackWord, collObj, kScratch, callbackArg) == 0)
                continue;
        }
        if (!(localP1.y < triY))
            continue;
        if (!(triY < localP0.y))
            continue;

        const float t = ::vu0::ps2_div(triY - localP0.y, localP1.y - localP0.y);
        const vec4f vf7t = qmtc2(t);
        const vec4f vf8w = vsubbc_x(VF00, vf7t);  // vsubbc.w.x: w = 1 - t
        vec4f hit = vmaddbc_w(vmulabc_x(localP1, vf7t), localP0, vf8w);
        hit.w = localP1.w;  // vmaddbc.xyz keeps vf5.w

        blkRay[0] = hit.x - v0x;
        blkRay[2] = hit.z - v0z;
        const vec4f vf5 = load(blkE1);
        const vec4f vf6 = load(blkE2);
        const vec4f vf7 = load(blkRay);

        // vf8 = (vf5 x vf6).xyz; vopmsub already returns w = 0.
        vec4f acc_c = vopmula(vf5, vf6);
        const vec4f vf8c = vopmsub(acc_c, vf6, vf5);
        acc_c = vopmula(vf8c, vf6);
        vec4f vf9 = vopmsub(acc_c, vf6, vf8c);
        vec4f vf11 = vmul(vf9, vf7);
        const float num_u = vf11.x + vf11.y + vf11.z;
        vf11 = vmul(vf9, vf5);
        const float den_u = vf11.x + vf11.y + vf11.z;
        const float bary_u = ::vu0::ps2_div(num_u, den_u);
        acc_c = vopmula(vf8c, vf5);
        vf9 = vopmsub(acc_c, vf5, vf8c);
        vf11 = vmul(vf9, vf7);
        const float num_v = vf11.x + vf11.y + vf11.z;
        vf11 = vmul(vf9, vf6);
        const float den_v = vf11.x + vf11.y + vf11.z;
        const float bary_v = ::vu0::ps2_div(num_v, den_v);

        if (bary_u < EPSILON_NEG)
            continue;
        if (bary_v < EPSILON_NEG)
            continue;
        if ((bary_u + bary_v - 1.0f) > EPSILON_POS)
            continue;

        hit.w = 1.0f;
        alignas(16) float worldHit[4];  // sp+0x20
        store(worldHit,
              xform(ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr))), hit));

        alignas(16) float probeEnd[4];  // sp+0x80
        std::memcpy(probeEnd, worldHit, 16);
        probeEnd[1] = probeEnd[1] + -1000.0f;
        constexpr std::uint32_t kNoDepthBits = 0x7f7fffffu;  // FLT_MAX, RETAIL .rodata 0x40328E40
        float depth;
        std::memcpy(&depth, &kNoDepthBits, sizeof(float));

        alignas(16) std::uint8_t clipOut[576] = {};  // sp+0x30
        const int CB3_JUDGE_PTR = static_cast<int>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionJudgeAttrCheck));
        bool validated = false;
        if (ClipCollisionDirectCallBackOneObj(clipOut, worldHit, probeEnd,
                                              static_cast<unsigned long long>(static_cast<std::uint32_t>(collObj)), 0,
                                              0, CB3_JUDGE_PTR, 0) != 0) {
            uint8_t* const geo = GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(clipOut));
            const int32_t triId = dynclose_repro_testtri_detail::resolveTriangleId(geo);
            if (collDb->version < 4) {
                validated =
                    triId ==
                    ps2ptr<const ::manager::CollisionDbPolygon>(static_cast<std::uint32_t>(polygon))->triangleId;
            } else {
                const std::uint32_t idTab = collDb->polygonIdTable.addr;
                validated =
                    static_cast<int32_t>(*ps2ptr<std::int16_t>(static_cast<std::uint32_t>(triId << 1) + idTab)) ==
                    static_cast<int32_t>(
                        ps2ptr<const ::manager::CollisionDbPolygon>(static_cast<std::uint32_t>(polygon))->mappedId);
            }
            if (validated) {
                float downY;
                std::memcpy(&downY, clipOut + 0x44, sizeof(float));
                depth = worldHit[1] - downY;
            }
        }
        if (!validated && mode != 0)
            continue;
        if (hitCallbackWord != 0) {
            if (aomcc_clip_execTriHitCallback(hitCallbackWord, worldHit, collObj, kScratch, callbackArg, depth) == 0)
                continue;
        }
        std::memcpy(outPoint, worldHit, 16);
        return 1;
    }
    return 0;
}

}  // namespace manager
