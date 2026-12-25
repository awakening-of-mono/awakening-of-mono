#pragma once

#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

#ifndef AOM_RAYPOLYGONINTERSECT_IN_VU0PORTS_H  // C2084 guard (dedup playbook)
namespace manager {
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
namespace dynclose_repro_testtri_detail {
inline int32_t resolveTriangleId(const std::uint8_t* entry);  // test_triangle_collision.h
}

// Exact port of rayPolygonIntersect (RETAIL MANAGER 0x4029D538)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402931A8 -- the plane crossing is found first and the inside test uses it; a 1000-unit downward probe of the object follows the hit
// UPGRADED: mods -- rayPolygonIntersect is hookable
int rayPolygonIntersect(uint8_t* outHit, const float* point0, const float* point1, int objId) {
    AOM_MOD_HOOK(rayPolygonIntersect, outHit, point0, point1, objId);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(objId)))));  // no null guard
    // RETAIL .bss 0x403203C0.. scratch quads; only their x/z lanes are written here.
    std::uint8_t* base = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::rayPolygonScratch));
    std::uint8_t* e1q = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::rayPolygonEdge1));
    std::uint8_t* e2q = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::rayPolygonEdge2));
    std::uint8_t* dq = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::rayPolygonDelta));
    ::manager::CollisionDbHeader* const mesh =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
    std::uint32_t poly = mesh->polygons.addr;
    auto xform = [](const ::kernel::Mat4& m, vec4f v) -> vec4f {
        vec4f acc = vmulabc_x(load(m.m[0]), v);
        acc = vmaddabc_y(acc, load(m.m[1]), v);
        acc = vmaddabc_z(acc, load(m.m[2]), v);
        return vmaddbc_w(acc, load(m.m[3]), v);
    };
    const ::kernel::Mat4& toLocal = *lc->nodeMatrices10.get();
    const vec4f lp0 = xform(toLocal, load(point0));  // sp+0
    const vec4f lp1 = xform(toLocal, load(point1));  // sp+16
    const std::int32_t polyCount = static_cast<std::int32_t>(mesh->polygonCount);
    if (polyCount <= 0)
        return 0;
    const float negEps = __builtin_bit_cast(float, 0xb7a7c5acu);
    const float posEps = __builtin_bit_cast(float, 0x37a7c5acu);
    for (std::int32_t i = 0; i < polyCount; ++i, poly += 32u) {
        const ::manager::CollisionDbPolygon* const pg = ps2ptr<::manager::CollisionDbPolygon>(poly);
        const float bx = pg->cornerXZ[0][0];
        const float bz = pg->cornerXZ[0][1];
        *reinterpret_cast<float*>(e1q + 0) = ps2_fsub(pg->cornerXZ[1][0], bx);
        *reinterpret_cast<float*>(e1q + 8) = ps2_fsub(pg->cornerXZ[1][1], bz);
        *reinterpret_cast<float*>(e2q + 0) = ps2_fsub(pg->cornerXZ[2][0], bx);
        *reinterpret_cast<float*>(base + 0) = bx;
        *reinterpret_cast<float*>(base + 8) = bz;
        *reinterpret_cast<float*>(e2q + 8) = ps2_fsub(pg->cornerXZ[2][1], bz);
        *reinterpret_cast<float*>(base + 0x30) = pg->planeY;
        const float polyY = pg->planeY;
        if (!(lp1.y < polyY))
            continue;
        if (!(polyY < lp0.y))
            continue;
        // sp+32: the crossing, lp1 * t + lp0 * (1 - t) on xyz, w from lp1.
        const vec4f t = qmtc2(ps2_div(ps2_fsub(polyY, lp0.y), ps2_fsub(lp1.y, lp0.y)));
        vec4f hit = vmove_xyz(lp1, vmaddbc_w(vmulabc_x(lp1, t), lp0, vsubbc_x(VF00, t)));
        *reinterpret_cast<float*>(dq + 0) = ps2_fsub(hit.x, bx);
        *reinterpret_cast<float*>(dq + 8) = ps2_fsub(hit.z, bz);
        const vec4f e1 = load(e1q), e2 = load(e2q), d = load(dq);
        const vec4f n0 = vopmsub(vopmula(e1, e2), e2, e1);  // vf8 = e1 x e2
        vec4f n = vopmsub(vopmula(n0, e2), e2, n0);         // vf9 = vf8 x e2
        const float u = ps2_div(dot3(n, d), dot3(n, e1));
        n = vopmsub(vopmula(n0, e1), e1, n0);  // vf9 = vf8 x e1
        const float v = ps2_div(dot3(n, d), dot3(n, e2));
        if (u < negEps)
            continue;
        if (v < negEps)
            continue;
        if (posEps < ps2_fsub(ps2_fadd(u, v), 1.0f))
            continue;
        hit.w = 1.0f;
        hit = xform(*lc->nodeMatrices2.get(), hit);
        alignas(16) float hitW[4];  // sp+32
        store(hitW, hit);
        alignas(16) float probe[4];  // sp+128: 1000 units below the hit
        store(probe, hit);
        probe[1] = probe[1] + -1000.0f;
        alignas(16) std::uint8_t clipOut[80] = {};  // sp+48
        const int judge = static_cast<int>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::collisionJudgeAttrCheck));  // RETAIL 0x402B0448
        if (ClipCollisionDirectCallBackOneObj(clipOut, hitW, probe,
                                              static_cast<unsigned long long>(static_cast<std::uint32_t>(objId)), 0, 0,
                                              judge, 0) != 0)
            dynclose_repro_testtri_detail::resolveTriangleId(
                GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(clipOut)));
        store(outHit, hit);
        return 1;
    }
    return 0;
}
}  // namespace manager
#endif  // AOM_RAYPOLYGONINTERSECT_IN_VU0PORTS_H
