#pragma once
#include "col_2bone_ik_param_struct.h"
#include "anim_control_entities_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector
#include "../../manager/collision/collision_point_struct.h"

// startLwsMode4 (0x40130A98): body in src/gamecore/script/lws_mode_start.h

// clearObjectWorkAndCleanup (0x401316D0): body in src/gamecore/script/lws_mode_start.h

// startLwsMode3 (0x40131710): body in src/gamecore/script/lws_mode_start.h

namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);                     // 0x4000DC80
inline void DivQuaternion(float* out, const float* a, const float* b);                                    // 0x4000FA40
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);  // 0x4000F9D8
inline void GetQuaternionByDegEulerYXZ(float* q, float xDeg, float yDeg, float zDeg);                     // 0x40010A98
}
namespace manager {
inline std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);  // 0x402ACBD0
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);  // 0x402ACB68
inline int32_t ExecEff(uint64_t animeNode, int64_t obj, uint32_t parentObj, uint32_t linkGroup,
                       uint64_t geoPtr);  // 0x402E1AE0
}
// Exact port of computeCompositeTransform (RETAIL GAMECORE 0x40136870)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40131740 -- the leg parameter block (t0) fields +4
// UPGRADED: mods -- computeCompositeTransform is hookable
inline void computeCompositeTransform(uintptr_t objHandle, uintptr_t geoPtrAddr, uintptr_t nodeQuatAddr,
                                      uint32_t planeAddr, uintptr_t ikParamAddr) {
    AOM_MOD_HOOK(computeCompositeTransform, objHandle, geoPtrAddr, nodeQuatAddr, planeAddr, ikParamAddr);
    using namespace vu0;
    uintptr_t obj = objHandle;
    uintptr_t geo = geoPtrAddr;
    uintptr_t nodeQuat = nodeQuatAddr;
    uint32_t plane = planeAddr;
    uintptr_t ikParam = ikParamAddr;

    uint32_t* s3_raw = ::kernel::ps2mem::ps2ptr<uint32_t>(reinterpret_cast<uintptr_t>(
        ::manager::GetGeometryPointerCollisionDB(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geo))));
    int32_t count = static_cast<int32_t>(s3_raw[1]);
    if (count >= 0)
        return;

    uint32_t s4_instances = (count >> 24) & 0x7F;
    uintptr_t s3_data = static_cast<uintptr_t>(s3_raw[0]);

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4][4];
    // Low-4GB arena: ExecEff keeps &sp60 in the 4-byte animeTableExecGeometryPointer, and its walk reads it back.
    static thread_local const std::uintptr_t s_sp60 =
        ::kernel::ps2mem::createPartition(sizeof(::manager::GeometryPointer), 0x10);
    ::manager::GeometryPointer& sp60 = *reinterpret_cast<::manager::GeometryPointer*>(s_sp60);
    alignas(16) float spA0[4];
    alignas(16) float spB0[4];
    alignas(16) float spC0[4];
    alignas(16) float spD0[4];
    alignas(16) float spE0[4];
    alignas(16) float spF0[4];
    alignas(16) float sp100[4];
    alignas(16) float sp110[4];
    ::manager::GetMotionNodeQuaternionPosToolCoord(sp0, sp10, static_cast<int>(s3_data),
                                                   static_cast<int32_t>(s4_instances), 0);

    // Rows of the node quaternion, row 3 = the node position with w = 1; then
    // inverts it in place -- 3x3 transposed (pextlw/pcpyld, vf0 as the 4th row),
    // translation -row3 through it, w forced to 1.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(sp0), r0, r1, r2);
        const vec4f p = vmove_w(load(sp10), VF00);
        vec4f negT = vmulbc_xyz_x(p, vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
        inv3.w = vsub(inv3, inv3).w;
        inv3.w = vadd(inv3, VF00).w;
        store(sp20[0], inv0);
        store(sp20[1], inv1);
        store(sp20[2], inv2);
        store(sp20[3], inv3);
    }

    store(spB0, quat_axis_z(load(reinterpret_cast<void*>(nodeQuat))));

    ::kernel::GetQuaternionByAxisDirZY(spA0, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(plane)),
                                       spB0);

    // The axis reloc NAMES XUnitVector; its baked address is the stale DATA-import decode.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(spC0, -16384, ::XUnitVector);

    // The cross term is vopmula vf12,vf11 / vopmsub vf11,vf12 -- (sp+192) x (sp+160).
    store(spA0, quat_mul(load(spC0), load(spA0)));

    {
        const float negOffsetX = -reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleOffsetX;
        const float negOffsetZ = -reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleOffsetZ;
        const float negRotYDeg = -reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleRotYDeg;
        const float offsetY = reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleOffsetY;
        const float rotXDeg = reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleRotXDeg;
        const float rotZDeg = reinterpret_cast<const ::gamecore::Col2BoneIKParam*>(ikParam)->settleRotZDeg;
        store(spE0, vec4f{negOffsetX, offsetY, negOffsetZ, 1.0f});
        ::kernel::GetQuaternionByDegEulerYXZ(spD0, rotXDeg, negRotYDeg, rotZDeg);
    }

    store(spA0, quat_mul(load(spD0), load(spA0)));

    // Offset times the rows of sp+160, row 3 = the s6+64 position with w = 1.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(spA0), r0, r1, r2);
        const vec4f pos = vmove_w(load(reinterpret_cast<const ::manager::CollisionPoint*>(geo)->hitPoint), VF00);
        store(spF0, mat4_mul_vec4(r0, r1, r2, pos, load(spE0)));
    }

    store(sp100, mat4_mul_vec4(load(sp20[0]), load(sp20[1]), load(sp20[2]), load(sp20[3]), load(spF0)));

    ::kernel::DivQuaternion(sp110, sp0, spA0);
    ::manager::SetGeometryPointerNodePosState(&sp60, static_cast<std::int32_t>(s3_data),
                                              static_cast<std::int32_t>(s4_instances), sp110, sp100);
    ::manager::ExecEff(static_cast<uint64_t>(ikParam + offsetof(::gamecore::Col2BoneIKParam, effectRef)),
                       static_cast<int64_t>(obj), static_cast<uint32_t>(obj), 0u,
                       static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(&sp60)));
}
