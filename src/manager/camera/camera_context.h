#pragma once
#include "../manager_cells_scalar.h"

#include "camera_context_struct.h"
#include "s_camera_lws_animation_param_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstddef>
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../geometry/layout_class_struct.h"
#include "camera_obj_struct.h"
#include "camera_region_struct.h"
#include "clip_screen_struct.h"
#include "transform_matrix_set_struct.h"

namespace manager {

#ifndef CAMERA_CONTEXT_DEFINED
#define CAMERA_CONTEXT_DEFINED
inline int32_t* g_currentCameraContextIndex =
    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::currentCameraContextIndex));
inline uint32_t* g_cameraContextArray =
    ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::manager::cameraContextArray));
#endif  // CAMERA_CONTEXT_DEFINED

// Exact port of is_sub_type_camera_lws_animation (RETAIL MANAGER 0x402E8EA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DACA8 -- the type is bits 3..5 of the word at +0x10
// UPGRADED: mods -- is_sub_type_camera_lws_animation is hookable
inline int32_t is_sub_type_camera_lws_animation(const uint8_t* lws_anim) {
    AOM_MOD_HOOK(is_sub_type_camera_lws_animation, lws_anim);
    const uint32_t type = (reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws_anim)->flags >> 3) & 7u;
    return (type == 1) ? 1 : 0;
}

inline int32_t is_have_region_camera_region(int32_t region);
inline int32_t IsInsideOfRegion(int32_t regionType, const float* testPos, const float* center, const float* quat,
                                float radius, float extentY, float extentZ);

// Exact port of adjustPositionByType (RETAIL MANAGER 0x402E9EE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DBB20 -- the region offset float is at +0x14 of its resource
// UPGRADED: mods -- adjustPositionByType is hookable

inline uint64_t adjustPositionByType(uint8_t* testPos, ::manager::LayoutClass* layout, uint8_t* regionRaw,
                                     uint8_t* otherRegionRaw) {
    AOM_MOD_HOOK(adjustPositionByType, testPos, layout, regionRaw, otherRegionRaw);
    using namespace vu0;
    const ::manager::CameraRegion* const region = reinterpret_cast<const ::manager::CameraRegion*>(regionRaw);
    const ::manager::CameraRegion* const otherRegion = reinterpret_cast<const ::manager::CameraRegion*>(otherRegionRaw);

    intptr_t hasRegion =
        ::manager::is_have_region_camera_region(static_cast<int32_t>(reinterpret_cast<uintptr_t>(regionRaw)));
    if (hasRegion != 1) {
        return 0;
    }

    int regionResource = static_cast<int>(region->resource);

    vec4f regionScale;
    int shapeType;
    if (otherRegionRaw == nullptr) {
        regionScale = *reinterpret_cast<vec4f*>(layout->scale);
        shapeType = region->regionType;
    } else {
        if (region->layoutObj != otherRegion->layoutObj) {
            regionScale = *reinterpret_cast<vec4f*>(layout->scale);
            shapeType = region->regionType;
        } else {
            // VU0: load position, broadcast offset, add
            vec4f pos = *reinterpret_cast<vec4f*>(layout->scale);
            float offset = ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegionResource>(
                               static_cast<std::uint32_t>(regionResource))
                               ->hitRegionOffset;
            vec4f offsetVec = {offset, offset, offset, 0.0f};
            regionScale = vadd_xyz(pos, offsetVec);
            shapeType = region->regionType;
        }
    }

    uint32_t regionCenter;  // a2 — region centre pointer, *(layout+0x134)
    int32_t regionType;     // a0
    float f12, f13;         // radius and the first extent

    if (shapeType == 0x28) {
        regionCenter = layout->posPtr.addr;
        regionType = 3;
        f13 = regionScale.y;
        f12 = regionScale.x;
    } else if (shapeType < 0x29) {
        if (shapeType != 0x27) {
            return 0;
        }
        regionCenter = layout->posPtr.addr;
        regionType = 0;
        f13 = regionScale.y;
        f12 = regionScale.x;
    } else {
        if (shapeType == 0x29) {
            regionCenter = layout->posPtr.addr;
            regionType = 2;
            f13 = regionScale.x;
            regionScale.z = regionScale.y;  // 4012bc68 f14 = sp[4], read back below as .z
            f12 = 2.0f;                     // 4012bc50 lui at,0x4000 -> mtc1 at,f12
        } else if (shapeType == 0x2a) {
            regionCenter = layout->posPtr.addr;
            regionType = 1;
            f13 = regionScale.y;
            f12 = regionScale.x;
        } else {
            return 0;
        }
    }

    return static_cast<uint64_t>(static_cast<uint32_t>(
        ::manager::IsInsideOfRegion(regionType, reinterpret_cast<const float*>(testPos),
                                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(regionCenter)),
                                    region->rotation, f12, f13, regionScale.z)));
}

// Forward declaration for common camera LWS animation getter (called by wrappers below)
void* get_camera_lws_animation_by_type(int32_t type);

// MANAGER .data 0x403139B4; get_col_attr_cam_region_select_flag hands its address to scripts.
static int32_t& g_colAttrCamRegionSelectFlag =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::colAttrCamRegionSelectFlag));

// Exact port of get_clip_matrix128 (RETAIL MANAGER 0x402EBB90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD510 -- the retail clip screen's 128 clip matrix is at +0x60
// UPGRADED: mods -- get_clip_matrix128 is hookable
inline uint8_t* get_clip_matrix128(uint8_t* obj) {
    AOM_MOD_HOOK(get_clip_matrix128, obj);
    return obj + offsetof(ClipScreen, clipMatrix128);
}

// Exact port of get_clip_matrix256 (RETAIL MANAGER 0x402EBB98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD518 -- the retail clip screen's 256 clip matrix is at +0xA0
// UPGRADED: mods -- get_clip_matrix256 is hookable
inline uint8_t* get_clip_matrix256(uint8_t* obj) {
    AOM_MOD_HOOK(get_clip_matrix256, obj);
    return obj + offsetof(ClipScreen, clipMatrix256);
}

// Exact port of get_VC_matrix (PREVIEW MANAGER 0x402dd550):
// UPGRADED: mods -- get_VC_matrix is hookable
//   Returns pointer to View-Clip matrix at offset 0x40 (64) within structure.
inline uint8_t* get_VC_matrix(uint8_t* obj) {
    AOM_MOD_HOOK(get_VC_matrix, obj);
    return obj + offsetof(TransformMatrixSet, vcMatrix);
}

// Exact port of get_CS_matrix (PREVIEW MANAGER 0x402dd558):
// UPGRADED: mods -- get_CS_matrix is hookable
//   Returns pointer to Clip-Screen matrix at offset 0x80 (128) within structure.
inline uint8_t* get_CS_matrix(uint8_t* obj) {
    AOM_MOD_HOOK(get_CS_matrix, obj);
    return obj + offsetof(TransformMatrixSet, csMatrix);
}

// Exact port of get_WVC_matrix (PREVIEW MANAGER 0x402dd560):
// UPGRADED: mods -- get_WVC_matrix is hookable
//   Returns pointer to World-View-Clip matrix at offset 0xC0 (192) within structure.
inline uint8_t* get_WVC_matrix(uint8_t* obj) {
    AOM_MOD_HOOK(get_WVC_matrix, obj);
    return obj + offsetof(TransformMatrixSet, wvcMatrix);
}

// Exact port of get_VCS_matrix (PREVIEW MANAGER 0x402dd568):
// UPGRADED: mods -- get_VCS_matrix is hookable
//   Returns pointer to View-Clip-Screen matrix at offset 0x100 (256) within structure.
inline uint8_t* get_VCS_matrix(uint8_t* obj) {
    AOM_MOD_HOOK(get_VCS_matrix, obj);
    return obj + offsetof(TransformMatrixSet, vcsMatrix);
}

// Exact port of get_WVCS_matrix (PREVIEW MANAGER 0x402dd570):
// UPGRADED: mods -- get_WVCS_matrix is hookable
//   Returns pointer to World-View-Clip-Screen matrix at offset 0x1C0 (448) within structure.
inline uint8_t* get_WVCS_matrix(uint8_t* obj) {
    AOM_MOD_HOOK(get_WVCS_matrix, obj);
    return obj + offsetof(TransformMatrixSet, wvcsMatrix);
}

// Exact port of get_camera_obj_layout_class (PREVIEW MANAGER 0x402dba50):
// UPGRADED: mods -- get_camera_obj_layout_class is hookable
//   Returns pointer to layout class field at offset 0x20 (32) within camera object.
inline ::manager::LayoutClass* get_camera_obj_layout_class(::manager::CameraObj* cameraObj) {
    AOM_MOD_HOOK(get_camera_obj_layout_class, cameraObj);
    return &cameraObj->layoutClass;
}

// Exact port of get_camera_position (PREVIEW MANAGER 0x402dba38):
// UPGRADED: mods -- get_camera_position is hookable
//   Returns pointer to camera position vector at offset 0x1E0 (480).
inline uint8_t* get_camera_position(uint8_t* cameraObj) {
    AOM_MOD_HOOK(get_camera_position, cameraObj);
    return reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CameraObj*>(cameraObj)->position);
}

// Exact port of get_camera_direction (PREVIEW MANAGER 0x402dba40):
// UPGRADED: mods -- get_camera_direction is hookable
//   Returns pointer to camera direction vector at offset 0x1F0 (496).
inline uint8_t* get_camera_direction(uint8_t* cameraObj) {
    AOM_MOD_HOOK(get_camera_direction, cameraObj);
    return reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CameraObj*>(cameraObj)->direction);
}

// Exact port of get_camera_up_direction (PREVIEW MANAGER 0x402dba48):
// UPGRADED: mods -- get_camera_up_direction is hookable
//   Returns pointer to camera up direction vector at offset 0x200 (512).
inline uint8_t* get_camera_up_direction(uint8_t* cameraObj) {
    AOM_MOD_HOOK(get_camera_up_direction, cameraObj);
    return reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CameraObj*>(cameraObj)->upDirection);
}

// Exact port of get_max_object_animation_camera_region (PREVIEW MANAGER 0x402dcb10):
// UPGRADED: mods -- get_max_object_animation_camera_region is hookable
//   Returns maximum number of object animation camera regions (constant 50).
inline int32_t get_max_object_animation_camera_region() {
    AOM_MOD_HOOK(get_max_object_animation_camera_region);
    return 50;
}

// Exact port of get_cur_total_object_animation_camera_region (PREVIEW MANAGER 0x402dcb18):
// UPGRADED: mods -- get_cur_total_object_animation_camera_region is hookable
//   Counts non-zero entries in g_objectAnimCameraRegions array (50 elements).
//   Loops through array, incrementing counter for each non-zero value.
// The table is kCameraRegionTable: sect13 0x4031B200 + 0x16E80.
inline int32_t get_cur_total_object_animation_camera_region() {
    AOM_MOD_HOOK(get_cur_total_object_animation_camera_region);
    const int32_t* const regions = reinterpret_cast<const int32_t*>(&cameraRegionTable());
    int32_t count = 0;
    for (int32_t i = 0; i < 50; i++) {
        if (regions[i] != 0) {
            count++;
        }
    }
    return count;
}

// Helper: multiply two 4x4 matrices using VU0
// Matrix layout: 4 vec4f row vectors (64 bytes total)
inline void mat4_mul_mat4_vu0(uint8_t* out, const uint8_t* mat_a, const uint8_t* mat_b) {
    using namespace vu0;

    // Load matrix A (left operand)
    vec4f a0 = load(mat_a + 0);
    vec4f a1 = load(mat_a + 16);
    vec4f a2 = load(mat_a + 32);
    vec4f a3 = load(mat_a + 48);

    // Load matrix B (right operand, columns as vectors)
    vec4f b0 = load(mat_b + 0);
    vec4f b1 = load(mat_b + 16);
    vec4f b2 = load(mat_b + 32);
    vec4f b3 = load(mat_b + 48);

    // Multiply: each row of result = mat_a * column of mat_b
    vec4f r0 = mat4_mul_vec4(a0, a1, a2, a3, b0);
    vec4f r1 = mat4_mul_vec4(a0, a1, a2, a3, b1);
    vec4f r2 = mat4_mul_vec4(a0, a1, a2, a3, b2);
    vec4f r3 = mat4_mul_vec4(a0, a1, a2, a3, b3);

    store(out + 0, r0);
    store(out + 16, r1);
    store(out + 32, r2);
    store(out + 48, r3);
}

// Forward declaration for KERNEL free function

inline float* g_proj_param_318c = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::wideRatio));
inline float* g_proj_param_3190 =
    ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::screenSizeRatio));

// Exact port of create_clip_matrix (RETAIL MANAGER 0x402EBBD0)
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- five float arguments f12..f16; the view scale is f14, near/far f15/f16
// UPGRADED: mods -- create_clip_matrix is hookable
inline void create_clip_matrix(float* outMatrix, float width, float height, float viewScale, float nearZ, float farZ) {
    AOM_MOD_HOOK(create_clip_matrix, outMatrix, width, height, viewScale, nearZ, farZ);
    const float halfHeight = height * 0.5f;
    const float halfWidth = width * 0.5f;
    float scaleY = ::vu0::ps2_div(viewScale, halfHeight);
    float scaleX = ::vu0::ps2_div(viewScale, halfWidth);
    scaleY = ::vu0::ps2_div(scaleY, 0x1.d1743ep-1f);  // 0x3F68BA1F
    scaleX = ::vu0::ps2_div(scaleX, *g_proj_param_318c);
    scaleY = ::vu0::ps2_div(scaleY, *g_proj_param_3190);

    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(outMatrix));

    const float product = farZ * nearZ;
    const float span = farZ - nearZ;
    outMatrix[0] = scaleX;
    outMatrix[11] = 1.0f;
    *reinterpret_cast<uint32_t*>(&outMatrix[15]) = 0;
    outMatrix[5] = scaleY;
    outMatrix[10] = ::vu0::ps2_div(farZ + nearZ, span);
    outMatrix[14] = ::vu0::ps2_div(product * -2.0f, span);
}

// Exact port of getCameraContextIfValid (PREVIEW MANAGER 0x402DCBF0)
// Name invented: not in the binary
// UPGRADED: mods -- getCameraContextIfValid is hookable
inline int32_t getCameraContextIfValid(int32_t contextPtr) {
    AOM_MOD_HOOK(getCameraContextIfValid, contextPtr);
    if (contextPtr == 0) {
        return 0;  // 4012cbf0 beq a0,zero
    }
    if (::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(contextPtr))->resource != 0) {
        return contextPtr;  // 4012cbfc bne v1,zero, v0 = a0
    }
    return 0;  // 4012cc04 daddu v0,zero,zero
}

// Exact port of searchCameraContextByID (PREVIEW MANAGER 0x402DCB70)
// Name invented: not in the binary
// UPGRADED: mods -- searchCameraContextByID is hookable
inline uint64_t searchCameraContextByID(int planeExists, uint64_t packedID) {
    AOM_MOD_HOOK(searchCameraContextByID, planeExists, packedID);
    if (planeExists != 1) {
        return 0;
    }

    // Mask packedID to bits 36-41
    uint64_t searchID = packedID & ::manager::kCollisionAttrCamPlaceMask;

    // Iterate through camera context array.  Both cells are read at their reloc-proven addresses
    // (see the block above): 0x403139AC = the count (`lw v1,14764(a3)` at 0x4012cb8c),
    // 0x403139B0 = the array base (`lw v0,14768(t0)` at 0x4012cba0).
    int count = colAttrCamRegionCount();
    int32_t arrayBase = reinterpret_cast<int32_t&>(colAttrCamRegionTable());
    for (int i = 0; i < count; i++) {
        int32_t contextHandle = *::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(arrayBase)) + i * 4));
        int32_t* contextPtr = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(contextHandle));

        // Check if context ID at +0x08 matches
        uint64_t contextID = *reinterpret_cast<uint64_t*>(contextPtr + 2);  // +8 bytes
        if (searchID == contextID) {
            return static_cast<uint64_t>(static_cast<uint32_t>(getCameraContextIfValid(contextHandle)));
        }
    }

    return 0;
}

inline bool is_parent_obj_boss_camera_region(int region);

// Exact port of is_clear_camera_region_condition (RETAIL MANAGER 0x402EA520)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC160 -- the region kind is at +0xC of its resource
//   Checks if camera region visibility condition is met based on region type and normal direction.
//   Returns 1 if clear, 0 if blocked. For type 10001 (0x2711), performs dot product check
//   against normal direction to determine if region is facing the correct direction.

int32_t GetLayoutParentObj(uint8_t*);

inline int32_t GetLayoutParentObj(uint8_t*);
inline int is_clear_camera_region_condition(float* testPos, int region, int currentRegion, uint64_t cameraObj,
                                            uint64_t bossBooting) {
    uint8_t* regionLayout =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(region))->layoutObj))));
    uint64_t bossParent = ::manager::is_parent_obj_boss_camera_region(region) ? 1u : 0u;

    // If condition flag is set and bossBooting != 1, return blocked
    if (bossParent != 0 && bossBooting != 1) {
        return 0;
    }

    // Check basic visibility condition
    bossParent = ::manager::adjustPositionByType(
        reinterpret_cast<uint8_t*>(testPos), reinterpret_cast<::manager::LayoutClass*>(regionLayout),
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(region)),
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(currentRegion))));  // a3: beq s1,zero
    if (bossParent != 1) {
        return 0;
    }

    // Check region type
    int regionKind = ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(
                         ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(region))->resource)
                         ->conditionKind;
    if (regionKind != 10000) {
        if (regionKind != 0x2711) {  // 10001
            return 0;
        }

        // Type 10001: perform normal direction check
        bossParent = GetLayoutParentObj(regionLayout);
        if (bossParent == 0) {
            return 0;
        }

        ::manager::LayoutClass* parentLayout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossParent)));
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        float* camPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(parentLayout->posPtr.addr));

        // Compute direction vector: camPos - testPos
        float dir[4];
        dir[0] = camPos[0] - testPos[0];
        dir[1] = camPos[1] - testPos[1];
        dir[2] = camPos[2] - testPos[2];
        dir[3] = camPos[3] - testPos[3];

        float* normal = reinterpret_cast<float*>(
            ::manager::get_camera_direction(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cameraObj))));

        // Compute dot product: dir · normal
        float dot = dir[0] * normal[0] + dir[1] * normal[1] + dir[2] * normal[2];

        // If dot > 0, facing wrong direction, return blocked
        if (dot > 0.0f) {
            return 0;
        }
    }

    return 1;
}

void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);

// Exact port of release_camera_context (PREVIEW MANAGER 0x402D9BA0)
// UPGRADED: mods -- release_camera_context is hookable
inline void release_camera_context(void* ctx) {
    AOM_MOD_HOOK(release_camera_context, ctx);
    if (ctx != nullptr) {        // 40129BA4 beq a0,zero
        ::kernel::iosFree(ctx);  // 40129BB0 j 0x40003b38
    }
}

}  // namespace manager

// TU-restructure dumped these moved camera funcs after the namespace close.
// They use manager-scoped CameraContext/get_cur_camera_context — reopen manager.
namespace manager {
// get_cur_camera_context is defined in asset/sheet_fs.h (post-TU-split).
CameraContext* get_cur_camera_context();

inline CameraContext* get_cur_camera_context();
// Exact port of gluGetCameraSpaceXYZ (PREVIEW MANAGER 0x40213770):
// UPGRADED: mods -- gluGetCameraSpaceXYZ is hookable
inline void gluGetCameraSpaceXYZ(float* outX, float* outY, float* outZ) {
    AOM_MOD_HOOK(gluGetCameraSpaceXYZ, outX, outY, outZ);
    using namespace vu0;
    CameraContext* ctx = get_cur_camera_context();

    // Load camera direction from context offset 0x150 (Z-axis)
    vec4f cameraDir = load(ctx->direction);
    store(outZ, cameraDir);

    vec4f yUp = {0.0f, 1.0f, 0.0f, 0.0f};  // reloc symbol YUnitVector (see header note)
    vec4f xAxis;
    xAxis.x = yUp.y * cameraDir.z - yUp.z * cameraDir.y;
    xAxis.y = yUp.z * cameraDir.x - yUp.x * cameraDir.z;
    xAxis.z = yUp.x * cameraDir.y - yUp.y * cameraDir.x;
    xAxis.w = 0.0f;

    float lenSq = xAxis.x * xAxis.x + xAxis.y * xAxis.y + xAxis.z * xAxis.z;
    float q = vrsqrt(1.0f, lenSq);
    xAxis.x *= q;
    xAxis.y *= q;
    xAxis.z *= q;
    store(outX, xAxis);

    // Cross product: cameraDir × X-axis = Y-axis (up in camera space)
    vec4f yAxis;
    yAxis.x = cameraDir.y * xAxis.z - cameraDir.z * xAxis.y;
    yAxis.y = cameraDir.z * xAxis.x - cameraDir.x * xAxis.z;
    yAxis.z = cameraDir.x * xAxis.y - cameraDir.y * xAxis.x;
    yAxis.w = 0.0f;
    store(outY, yAxis);
}

}  // namespace manager (moved TU-restructure functions)

#include "../asset/sheet_fs.h"
#include "clip_screen.h"
#include "../render/gl_state.h"
#include "camera_region.h"
#include "camera_region_manager.h"
#include "update_geo_cam_vib_light_trigger.h"
// === end transitional wrapper ===
