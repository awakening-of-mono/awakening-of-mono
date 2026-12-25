#pragma once

#include <cstdint>
#include <cstring>                             // std::memcpy — the lq/sq 128-bit copy at 0x4012C0B0
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f + the COP2 quaternion multiply tail
#include "../../kernel/math/quaternion.h"      // kernel::DivQuaternion (KERNEL 0x4000FA40)
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "camera_obj_struct.h"
#include "camera_region_struct.h"
#include "../animation/object_animation_frame_struct.h"

namespace manager {

// Exact port of set_camera_direction (PREVIEW MANAGER 0x402DB9D8):
// UPGRADED: mods -- set_camera_direction is hookable
inline void set_camera_direction(uint8_t* camCtxRaw, const float* dir) {
    AOM_MOD_HOOK(set_camera_direction, camCtxRaw, dir);
    using namespace ::vu0;
    ::manager::CameraObj* const camCtx = reinterpret_cast<::manager::CameraObj*>(camCtxRaw);
    vec4f vf5 = load(dir);
    vec4f vf7 = vmul(vf5, vf5);
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(camCtx->direction, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
}

// Exact port of set_camera_up_direction (PREVIEW MANAGER 0x402DBA08):
// UPGRADED: mods -- set_camera_up_direction is hookable
inline void set_camera_up_direction(uint8_t* camCtxRaw, const float* up) {
    AOM_MOD_HOOK(set_camera_up_direction, camCtxRaw, up);
    using namespace ::vu0;
    ::manager::CameraObj* const camCtx = reinterpret_cast<::manager::CameraObj*>(camCtxRaw);
    vec4f vf5 = load(up);
    vec4f vf7 = vmul(vf5, vf5);
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(camCtx->upDirection, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
}

// Exact port of cameraRegionInitFields (PREVIEW MANAGER 0x402DC388)
// Name invented: not in the binary
// UPGRADED: mods -- cameraRegionInitFields is hookable
inline void cameraRegionInitFields(int32_t region, int32_t p1, int32_t p2, int64_t p3, int32_t p4, int32_t p5) {
    AOM_MOD_HOOK(cameraRegionInitFields, region, p1, p2, p3, p4, p5);
    ::manager::CameraRegion* const r = ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(region));
    r->resource = static_cast<uint32_t>(p5);
    r->status = p1;
    r->regionType = p2;
    r->unused_08 = p3;
    r->layoutObj = p4;
}

// Exact port of create_and_init_camera_region (PREVIEW MANAGER 0x402DBFB8)
// UPGRADED: mods -- create_and_init_camera_region is hookable
inline int32_t create_and_init_camera_region(int32_t p1, int32_t p2, int64_t p3, int32_t p4, int32_t p5,
                                             int32_t partition) {
    AOM_MOD_HOOK(create_and_init_camera_region, p1, p2, p3, p4, p5, partition);
    int32_t region = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x30, 0x10)));  // 4012bff4
    cameraRegionInitFields(region, p1, p2, p3, p4, p5);                                       // 4012c014
    return region;                                                                            // 4012c01c
}

// Exact port of get_hit_region_ofst_camera_region (RETAIL MANAGER 0x402EA750)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC2F8 -- tests the resource pointer too; the offset is at +0x14
// UPGRADED: mods -- get_hit_region_ofst_camera_region is hookable
inline float get_hit_region_ofst_camera_region(int32_t r) {
    AOM_MOD_HOOK(get_hit_region_ofst_camera_region, r);
    if (r == 0 || static_cast<int32_t>(
                      ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(r))->resource) == 0)
        return 0.0f;
    return ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(
               static_cast<std::uint32_t>(
                   ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(r))->resource))
        ->hitRegionOffset;
}

// Exact port of is_have_region_camera_region (PREVIEW MANAGER 0x402dc338):
int GAMEUTIL_is_nearly_equal_zero3D(float epsilon, const float* vec);  // MANAGER 0x402038A8, game_util/pitch.h:22
// Exact port of is_have_region_camera_region (RETAIL MANAGER 0x402EA7C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC338 -- a region needs its resource; negative scale lanes count as 0
// UPGRADED: mods -- is_have_region_camera_region is hookable
inline int32_t is_have_region_camera_region(int32_t region) {
    AOM_MOD_HOOK(is_have_region_camera_region, region);
    int32_t status = -1;
    if (region != 0 &&
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->resource) !=
            0) {
        status = ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->status;
    }
    if (status != 0)
        return 0;
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->layoutObj)));
    alignas(16) float scale[4];
    std::memcpy(scale, layout->scale, 16);
    for (int i = 0; i < 3; ++i) {
        if (scale[i] < 0.0f)
            scale[i] = 0.0f;
    }
    if (::manager::GAMEUTIL_is_nearly_equal_zero3D(0x1.0624dcp-10f, scale) != 0)
        return 0;
    return 1;
}

inline bool is_parent_obj_boss_camera_region(int region);

// DEBUG_disp_region_object (MANAGER 0x40201770) is defined in manager/debug/debug_camera_and_ray.h,
// which this TU reaches AFTER this file, so it needs a declaration here.  Matches the
// definition token for token -- scope (manager) and `inline` included.
inline void DEBUG_disp_region_object(int32_t kind, const float* pos, const float* quat, uint64_t color, uint64_t mode,
                                     float sizeX, float sizeY, float sizeZ);

// GS debug-draw imports, sect=0 runtime-linked, bodies in link/link_globals.cpp.
extern "C" void glDrawNull(const float* a0, const float* a1, uint64_t a2, float f12);
extern "C" void glDrawLineArrow(const float* a0, const float* a1, const float* a2, uint64_t a3, float f12, float f13);

// Exact port of disp_camera_region (RETAIL MANAGER 0x402EA078)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DBCB8 -- the resource's region offset is at +0x14
// UPGRADED: mods -- disp_camera_region is hookable
inline void disp_camera_region(int32_t region, int32_t drawMode, int32_t count, float opacity) {
    AOM_MOD_HOOK(disp_camera_region, region, drawMode, count, opacity);
    // 4012bcf4: a0 is never written between the prologue and this jal, so the argument is
    // the incoming region handle.
    if (is_have_region_camera_region(region) != 1)
        return;

    const uintptr_t quatAddr =
        static_cast<uintptr_t>(static_cast<uint32_t>(region + offsetof(::manager::CameraRegion, rotation)));
    const float* quatPtr = reinterpret_cast<const float*>(quatAddr);

    // 4012bd24..4012bd54.  Row 2 is stored out of order: +0x20 and +0x28 take f1 = 0.2f
    // while +0x24 takes f0 = 1.0f, so its lanes are NOT the same order as row 1.
    float row0[4] = {0.0f, 1.0f, 1.0f, opacity};
    float row1[4] = {1.0f, 0.2f, 0.2f, opacity};
    float row2[4] = {0.2f, 1.0f, 0.2f, opacity};

    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->layoutObj)));

    // 4012bd60..4012bd98: the quaternion at region+0x20 -> its forward(Z) axis.  The suffix
    // pair on each COP2 op is DEST.BROADCAST, and vf0 is (0,0,0,1), not zero.
    using namespace vu0;
    vec4f euler = load(reinterpret_cast<const uint8_t*>(quatAddr));
    vec4f sq = vmul(euler, euler);
    vec4f rot1 = vmr32(euler);
    vec4f cross1 = vmul(rot1, euler);
    vec4f rot2 = vmr32(rot1);
    vec4f cross2 = vmul(rot2, euler);
    vec4f quat = VF00;
    quat.z = VF00.z - sq.x;
    quat.z = quat.z - sq.y;
    quat.y = cross1.y + cross1.w;
    quat.x = cross2.x - cross2.y;
    quat.w = VF00.w - VF00.w;
    vec4f temp = VF00;
    temp.w = VF00.w + VF00.w;
    quat.x = quat.x * temp.w;
    quat.y = quat.y * temp.w;
    quat.z = quat.z * temp.w;
    quat.z = quat.z + VF00.w;
    float quatBuf[4];
    store(quatBuf, quat);

    // 4012bd9c/a0/a4  `addiu v0,zero,2` / `slti v1,s3,3` / `movz s3,v0,v1`.  movz moves when
    // v1 == 0, i.e. when count is NOT less than 3 -- an UPPER clamp, not a lower one.
    if (count >= 3)
        count = 2;
    if (count <= 0)
        return;

    const float* basePos = &layout->scale[0];

    for (int32_t i = 0; i < count; i++) {
        // 4012bdc0..4012bdd0: row 0 on the FIRST iteration, row 1 on every other.
        float colour[4];
        std::memcpy(colour, (i == 0) ? row0 : row1, 16);

        float pos[4];
        if (i == 0) {
            std::memcpy(pos, basePos, 16);  // 4012bdd4/dc
        } else {
            // 4012bde0..4012be0c build {s,s,s,0} at sp+0x60 ...
            const int32_t sizeObj = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->resource);
            const float s =
                ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<std::uint32_t>(sizeObj))
                    ->hitRegionOffset;
            // ... but 4012be18 `vadd.xyz vf5,vf5,vf6` writes ONLY xyz, so .w survives from
            // basePos and is NOT the 0 that was stored into the triple.
            pos[0] = basePos[0] + s;
            pos[1] = basePos[1] + s;
            pos[2] = basePos[2] + s;
            pos[3] = basePos[3];
        }

        const int32_t regionType =
            ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(region))->regionType;
        // 4012be40 / 5c / 88 / a8: ALL FOUR arms load the same a1, two of them from a
        // branch-likely delay slot that runs only when its branch is taken.
        const float* drawObj = reinterpret_cast<const float*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<const int32_t>(layout->posPtr.addr))));
        const uint64_t colourQuad = reinterpret_cast<uint64_t>(colour);
        const uint64_t mode = static_cast<uint64_t>(drawMode);

        switch (regionType) {
        case ::manager::kAnimTrackCameraRegionSphere:
            DEBUG_disp_region_object(0, drawObj, quatPtr, colourQuad, mode, pos[0], pos[1], pos[2]);
            break;
        case ::manager::kAnimTrackCameraRegionBox:
            DEBUG_disp_region_object(3, drawObj, quatPtr, colourQuad, mode, pos[0], pos[1], pos[2]);
            break;
        case ::manager::kAnimTrackCameraRegionCylinder:
            // 4012beb0/b4 put 2.0f in f12 and then f13/f14 take pos.x/pos.y -- the floats
            // SHIFT DOWN one slot, and this arm never passes pos.z.
            DEBUG_disp_region_object(2, drawObj, quatPtr, colourQuad, mode, 2.0f, pos[0], pos[1]);
            break;
        case ::manager::kAnimTrackCameraRegionEllipsoid:
            DEBUG_disp_region_object(1, drawObj, quatPtr, colourQuad, mode, pos[0], pos[1], pos[2]);
            break;
        default:
            break;
        }
    }

    // 4012bf10..4012bf54.  Both tails take row 2 (sp+0x20), which the loop never uses.
    const float* drawObj = reinterpret_cast<const float*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<const int32_t>(layout->posPtr.addr))));
    const uint64_t mode = static_cast<uint64_t>(drawMode);
    glDrawNull(drawObj, row2, mode, 0.3f);
    glDrawLineArrow(drawObj, quatBuf, row2, mode, 1.0f, 0.5f);
}

// body never reads.  UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from
// INDEPENDENT pools, so the float's position in the source order cannot be recovered from the
// binary; placed LAST as a choice, matching the sole call site's `mov.s f12,f20` delay slot.
// Zero call sites tree-wide today, so nothing can bind it wrongly yet.
// Exact port of doit_camera_region (RETAIL MANAGER 0x402EA440)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC080 -- the resource kind is at +0x8; the character class quaternion at +0x470
// UPGRADED: mods -- doit_camera_region is hookable
inline void doit_camera_region(int32_t camObj, int32_t other, float unusedByBinary) {
    AOM_MOD_HOOK(doit_camera_region, camObj, other, unusedByBinary);
    ::manager::LayoutClass* const layout = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(camObj))
                                  ->layoutObj)));  // 4012c09c/a0

    const int32_t src = static_cast<int32_t>(layout->quatPtr.addr);
    std::memcpy(::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(camObj))->rotation,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src)), 16);

    if (other == 0) {  // 4012c0b4
        return;
    }
    if (!is_parent_obj_boss_camera_region(camObj)) {  // 4012c0bc/c8
        return;
    }

    ::manager::LayoutClass* const otherLayout =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(other)));  // 4012c0d0
    layout->cameraCondMode =                                                              // 4012c0e4
        static_cast<int32_t>(otherLayout->cameraCondMode);                                // 4012c0e0

    const int32_t sub = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(camObj))->resource);  // 4012c0e8
    if (::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<std::uint32_t>(sub))->resourceKind != 2) {
        return;
    }

    // 4012c0f4 a0 = sp (the 16-byte stack quad) -- a plain `bne` delay slot, always runs.
    // 4012c0f8 a2 = *(otherLayout + 0x13C);  4012c0fc s0 = camObj + 0x20 (BEFORE the jal, so
    // the delay slot at 4012c104 hands over the ALREADY-advanced pointer as a1).
    alignas(16) float tmp[4];
    kernel::DivQuaternion(
        tmp, ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(camObj))->rotation,
        ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(otherLayout->quatPtr.addr))));

    ::manager::CharacterClass* const charClass =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(other)));  // 4012c108/0c
    const float* const q1src = &charClass->rootQuaternion[0];

    vu0::store(::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(camObj))->rotation,
               vu0::quat_mul(vu0::load(tmp), vu0::load(q1src)));  // 4012c114..c144
}

// Exact port of dynamic_cast_to_camera_obj (PREVIEW MANAGER 0x402db950)
// UPGRADED: mods -- dynamic_cast_to_camera_obj is hookable
inline ::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* obj) {
    AOM_MOD_HOOK(dynamic_cast_to_camera_obj, obj);
    ::manager::CameraObj* const o = ::kernel::ps2mem::ps2ptr<::manager::CameraObj>(reinterpret_cast<uintptr_t>(obj));
    if (o->isysKind != ::kernel::kSCameraObj)
        return nullptr;  // 402db964 break, then v0 = 0
    return o;
}

// Exact port of set_camera_position (PREVIEW MANAGER 0x402DB9C8):
// UPGRADED: mods -- set_camera_position is hookable
inline void set_camera_position(uint8_t* cameraCtx, const float* pos) {
    AOM_MOD_HOOK(set_camera_position, cameraCtx, pos);
    std::memcpy(reinterpret_cast<::manager::CameraObj*>(cameraCtx)->position, pos, 16);
}

// Exact port of get_change_grace_time_camera_region (RETAIL MANAGER 0x402EA710)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC2D0 -- tests the resource pointer too; the grace time is at +0x18
// UPGRADED: mods -- get_change_grace_time_camera_region is hookable
inline float get_change_grace_time_camera_region(int regionPtr) {
    AOM_MOD_HOOK(get_change_grace_time_camera_region, regionPtr);
    if (regionPtr == 0 ||
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(regionPtr))->resource) == 0)
        return 0.0f;
    return ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(
               static_cast<std::uint32_t>(
                   ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(regionPtr))->resource))
        ->changeGraceTime;
}

// Exact port of get_view_matrix (PREVIEW MANAGER 0x402dbb18):
// UPGRADED: mods -- get_view_matrix is hookable
inline float* get_view_matrix(uint8_t* cameraOrTransform) {
    AOM_MOD_HOOK(get_view_matrix, cameraOrTransform);
    return reinterpret_cast<::manager::CameraObj*>(cameraOrTransform)->viewMatrix;
}

// Exact port of check_free_camera_region (PREVIEW MANAGER 0x402DC048):
// UPGRADED: mods -- check_free_camera_region is hookable
inline void check_free_camera_region(int32_t* regionPtr) {
    AOM_MOD_HOOK(check_free_camera_region, regionPtr);
    if (*regionPtr != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(*regionPtr)));
        *regionPtr = 0;
    }
}

// Exact port of get_priority_camera_region (RETAIL MANAGER 0x402EA6D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC2B0 -- no region or resource returns 0; the priority is at +0x10
// UPGRADED: mods -- get_priority_camera_region is hookable
inline int32_t get_priority_camera_region(uint8_t* region) {
    AOM_MOD_HOOK(get_priority_camera_region, region);
    if (region == nullptr || reinterpret_cast<const ::manager::CameraRegion*>(region)->resource == 0) {
        return 0;
    }
    return ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(
               reinterpret_cast<const ::manager::CameraRegion*>(region)->resource)
        ->priority;
}

}  // namespace manager
