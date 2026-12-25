#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

// ClipCollisionDirectCallBackOneObj / GetGeometryPointerCollisionDB / resolveTriangleId:
// collision/test_triangle_collision.h.
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
namespace dynclose_repro_testtri_detail {
inline int32_t resolveTriangleId(const std::uint8_t* entry);
}

// Exact port of checkCollisionBoundsProximity (RETAIL MANAGER 0x4029DD20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40293938 -- records the triangle only above the probe and, when the
// surface under its centroid validates, only when that depth reaches block+0x24
// UPGRADED: mods -- checkCollisionBoundsProximity is hookable
inline int32_t checkCollisionBoundsProximity(int32_t obj, uint8_t* bounds, uint8_t* ioRecord) {
    AOM_MOD_HOOK(checkCollisionBoundsProximity, obj, bounds, ioRecord);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const auto xform = [](const float* m, vec4f v) {
        vec4f acc = vmulabc_x(load(m), v);
        acc = vmaddabc_y(acc, load(m + 4), v);
        acc = vmaddabc_z(acc, load(m + 8), v);
        return vmaddbc_w(acc, load(m + 12), v);
    };
    const float* const toWorld =
        ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(layoutClass->nodeMatrices2.addr)));

    float height;
    std::memcpy(&height, bounds + 0x30, sizeof(float));
    const vec4f planePoint = xform(toWorld, vec4f{0.0f, height, 0.0f, 1.0f});
    const float planeY = planePoint.y;  // f21
    float recordedY;
    std::memcpy(&recordedY, ioRecord + 4, sizeof(float));
    if (!(planeY < recordedY))
        return 0;

    float centroidBuf[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    centroidBuf[3] = 1.0f;
    float f1_maxDistSq = 0.0f;

    vec4f v0_origin = load(bounds);
    float stackVertex0[4];
    store(stackVertex0, v0_origin);
    vec4f vf5 = load(bounds);
    vec4f vf6 = load(bounds + 0x10);
    vf5 = {vf5.x + vf6.x, vf5.y + vf6.y, vf5.z + vf6.z, vf5.w};
    float stackVertex1[4];
    store(stackVertex1, vf5);
    vf5 = load(bounds);
    vf6 = load(bounds + 0x20);
    vf5 = {vf5.x + vf6.x, vf5.y + vf6.y, vf5.z + vf6.z, vf5.w};
    float stackVertex2[4];
    store(stackVertex2, vf5);

    vec4f centroid = load(centroidBuf);
    vec4f temp = load(stackVertex0);
    centroid = {centroid.x + temp.x, centroid.y + temp.y, centroid.z + temp.z, centroid.w};
    temp = load(stackVertex1);
    centroid = {centroid.x + temp.x, centroid.y + temp.y, centroid.z + temp.z, centroid.w};
    temp = load(stackVertex2);
    centroid = {centroid.x + temp.x, centroid.y + temp.y, centroid.z + temp.z, centroid.w};
    store(centroidBuf, centroid);

    constexpr uint32_t oneThirdBits = 0x3eaaaaaa;
    float oneThird;
    std::memcpy(&oneThird, &oneThirdBits, sizeof(float));
    vf5 = load(centroidBuf);
    vf5 = {vf5.x * oneThird, vf5.y * oneThird, vf5.z * oneThird, vf5.w};
    store(centroidBuf, vf5);

    centroid = load(centroidBuf);
    for (const float* vtx : {stackVertex0, stackVertex1, stackVertex2}) {
        temp = load(vtx);
        const vec4f diff = {centroid.x - temp.x, centroid.y - temp.y, centroid.z - temp.z, centroid.w - temp.w};
        const float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        if (f1_maxDistSq < distSq)
            f1_maxDistSq = distSq;
    }

    const float sqrtMaxDist = ::vu0::ps2_sqrt(f1_maxDistSq);
    float radiusField;
    std::memcpy(&radiusField, ioRecord + 0x20, sizeof(float));
    const float threshold = radiusField + sqrtMaxDist;
    const float thresholdSq = threshold * threshold;

    const float* const toLocal =
        ps2ptr<float>(static_cast<uint32_t>(static_cast<int32_t>(layoutClass->nodeMatrices10.addr)));
    const vec4f transformedPt = xform(toLocal, load(ioRecord + 0x10));
    centroid = load(centroidBuf);
    const float dx = transformedPt.x - centroid.x;
    const float dz = transformedPt.z - centroid.z;
    const float xzDistSq = dx * dx + dz * dz;
    if (!(xzDistSq <= thresholdSq))
        return 0;

    // The centroid at the triangle's height, in world space; the surface probe looks 1000 below it.
    alignas(16) float worldCentroid[4];
    store(worldCentroid, xform(toWorld, vec4f{centroid.x, height, centroid.z, centroid.w}));
    ::manager::LayoutClass* const lc2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::CollisionDbHeader* const meshBlk =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)->header20.addr));
    const uint32_t tri = meshBlk->polygons.addr;
    alignas(16) float probeEnd[4];
    std::memcpy(probeEnd, worldCentroid, 16);
    probeEnd[1] = probeEnd[1] + -1000.0f;
    constexpr uint32_t kNoDepthBits = 0x7f7fffffu;  // FLT_MAX, RETAIL .rodata 0x40328E44
    float depth;
    std::memcpy(&depth, &kNoDepthBits, sizeof(float));
    const int CB3_JUDGE_PTR = static_cast<int>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionJudgeAttrCheck));
    alignas(16) std::uint8_t clipOut[576] = {};
    bool validated = false;
    if (ClipCollisionDirectCallBackOneObj(clipOut, worldCentroid, probeEnd,
                                          static_cast<unsigned long long>(static_cast<std::uint32_t>(obj)), 0, 0,
                                          CB3_JUDGE_PTR, 0) != 0) {
        uint8_t* const geo = GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(clipOut));
        const int32_t triId = dynclose_repro_testtri_detail::resolveTriangleId(geo);
        if (meshBlk->version < 4) {
            validated = triId == ps2ptr<::manager::CollisionDbPolygon>(tri)->triangleId;
        } else {
            const uint32_t idTab = meshBlk->polygonIdTable.addr;
            validated = static_cast<int32_t>(*ps2ptr<std::int16_t>(static_cast<uint32_t>(triId << 1) + idTab)) ==
                        static_cast<int32_t>(ps2ptr<::manager::CollisionDbPolygon>(tri)->mappedId);
        }
        if (validated) {
            float downY;
            std::memcpy(&downY, clipOut + 0x44, sizeof(float));
            depth = worldCentroid[1] - downY;
        }
    }
    if (validated) {
        float minDepth;
        std::memcpy(&minDepth, ioRecord + 0x24, sizeof(float));
        if (!(minDepth <= depth))
            return 0;
    }
    std::memcpy(ioRecord + 4, &planeY, sizeof(float));
    const int32_t successFlag = 1;
    std::memcpy(ioRecord, &successFlag, sizeof(int32_t));
    return 0;
}

}  // namespace manager
