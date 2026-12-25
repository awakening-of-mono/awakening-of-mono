#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../../link/name_registry_backend.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"

namespace manager {

::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
namespace dynclose_repro_testtri_detail {
inline int32_t resolveTriangleId(const std::uint8_t* entry);  // test_triangle_collision.h
}

// Exact port of Check_InVariableXZSurfJudgeFunc_LowerSurface (RETAIL MANAGER 0x402AB6D0)
// UPGRADED: mods -- Check_InVariableXZSurfJudgeFunc_LowerSurface is hookable
// a0 = height out (may be null), a1 = layout object, a2 = position.
inline int Check_InVariableXZSurfJudgeFunc_LowerSurface(float* heightOut, int32_t obj, const float* position) {
    AOM_MOD_HOOK(Check_InVariableXZSurfJudgeFunc_LowerSurface, heightOut, obj, position);
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::CollisionDbHeader* const surf =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));  // s0
    const uint32_t ids = surf->polygons.addr;                                            // s4

    alignas(16) float ray[4];  // sp+80
    std::memcpy(ray, position, 16);
    ray[1] = ray[1] + -1000.0f;
    if (heightOut != nullptr)
        *heightOut = surfJudgeNoHeight();  // sect 10 +0x56C0

    alignas(16) std::uint8_t hit[80];  // sp+0
    if (ClipCollisionDirectCallBackOneObj(hit, position, ray, static_cast<std::uint32_t>(obj), 0, 0,
                                          static_cast<int>(::kernel::name_registry::handleOf(  // 0x402B0448
                                              ::kernel::name_registry::fn::manager::collisionJudgeAttrCheck)),
                                          0) == 0)
        return 0;
    const int32_t tri = dynclose_repro_testtri_detail::resolveTriangleId(
        GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(hit)));
    if (surf->version < 4) {
        if (tri != static_cast<int32_t>(ps2ptr<::manager::CollisionDbPolygon>(ids)->triangleId))
            return 0;
    } else {
        const int16_t mapped = *ps2ptr<int16_t>(surf->polygonIdTable.addr + static_cast<uint32_t>(tri) * 2u);
        if (static_cast<int32_t>(mapped) != static_cast<int32_t>(ps2ptr<::manager::CollisionDbPolygon>(ids)->mappedId))
            return 0;
    }
    if (heightOut != nullptr)
        *heightOut = position[1] - reinterpret_cast<const ::manager::CollisionPoint*>(hit)->hitPoint[1];
    return 1;
}

}  // namespace manager
