#pragma once
#include "../manager_cells_scalar.h"
#include "../character/character_class_struct.h"
#include "camera_obj_struct.h"
#include "clip_screen_struct.h"

#include <cstdint>
#include <cstring>
#include "../math/perspective_projection_aspect_matrix.h"  // manager::calcFocalLengthFromFOV
#include "../../kernel/memory/ps2_memory.h"                // kernel::ps2mem::mallocAlign (create_camera_obj host-equiv)
#include "../../kernel/math/ios_math.h"                    // ::kernel::iosGetTanf (0x40011160)
#include "../../kernel/render/gs_vram_backend.h"           // ::kernel::GsVramBackend::autoFit

namespace manager {

// Exact port of set_screen_size (RETAIL MANAGER 0x402EB270)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCCF8 -- also derives the screen size ratio cell 0x40323190 from the display/draw sizes
// UPGRADED: mods -- set_screen_size is hookable
inline void set_screen_size(uint8_t* obj, int32_t width, int32_t height) {
    AOM_MOD_HOOK(set_screen_size, obj, width, height);
    ClipScreen* const cs = reinterpret_cast<ClipScreen*>(obj);
    const float h = static_cast<float>(height);
    cs->width = width;
    cs->height = height;
    cs->aspectRatio = ::vu0::ps2_div(::vu0::ps2_div(static_cast<float>(width), h), 0x1.d1743ep-1f);  // 0x3F68BA1F

    const int32_t dispW = ::kernel::getDispScreenWidth();
    const int32_t dispH = ::kernel::getDispScreenHeight();
    const int32_t drawH = ::kernel::getDrawScreenHeight();
    const int32_t dispH2 = ::kernel::getDispScreenHeight();
    float ratio = ::vu0::ps2_div(static_cast<float>(cs->width), static_cast<float>(dispW));
    const float hRatio = ::vu0::ps2_div(h, static_cast<float>(dispH));
    ratio = ::vu0::ps2_div(ratio, hRatio);
    ratio = ::vu0::ps2_div(ratio * static_cast<float>(drawH), static_cast<float>(dispH2));
    screenSizeRatio() = ratio;
}

// Exact port of set_camera_obj_screen_size (RETAIL MANAGER 0x402E9CF8)
// UPGRADED: mods -- set_camera_obj_screen_size is hookable
inline void set_camera_obj_screen_size(uint8_t* camObj, int32_t width, int32_t height) {
    AOM_MOD_HOOK(set_camera_obj_screen_size, camObj, width, height);
    uint8_t* screen =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(reinterpret_cast<::manager::CameraObj*>(camObj)->clipScreen));
    set_screen_size(screen, width, height);
}

// Exact port of set_view_angle (PREVIEW MANAGER 0x402DCDA0):
// UPGRADED: mods -- set_view_angle is hookable
inline void set_view_angle(uint8_t* obj, float angle) {
    AOM_MOD_HOOK(set_view_angle, obj, angle);
    reinterpret_cast<ClipScreen*>(obj)->viewAngle = angle;
}

// Exact port of get_view_angle (PREVIEW MANAGER 0x402DCDF0):
// UPGRADED: mods -- get_view_angle is hookable
inline float get_view_angle(const uint8_t* obj) {
    AOM_MOD_HOOK(get_view_angle, obj);
    return reinterpret_cast<const ClipScreen*>(obj)->viewAngle;
}

inline float calcFocalLengthFromFOV(float fovDegrees, int width);
inline void calculate_clip_matrix(float screenWidth, float screenHeight, float projDist, float nearZ, float farZ,
                                  float* outMatrix);

// Exact port of buildScreenSpaceMatrix (PREVIEW MANAGER 0x402DD458), unnamed FUN_402dd458:
// Name invented: not in the binary
// UPGRADED: mods -- buildScreenSpaceMatrix is hookable
inline void buildScreenSpaceMatrix(float* outMatrix, int widthInt, int heightInt) {
    AOM_MOD_HOOK(buildScreenSpaceMatrix, outMatrix, widthInt, heightInt);
    const float scale = screenSizeScale();  // lwc1 14784(v0)
    const float halfHeight = ::vu0::ps2_fmul(::vu0::ps2_fmul(static_cast<float>(heightInt), 0.5f), scale);
    const float halfWidth = ::vu0::ps2_fmul(::vu0::ps2_fmul(static_cast<float>(widthInt), 0.5f), scale);
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(outMatrix));  // jal 0x4000c970
    outMatrix[0] = halfWidth;
    outMatrix[15] = 1.0f;
    outMatrix[5] = -halfHeight;   // neg.s
    outMatrix[10] = -8349872.5f;  // 0xCAFED161
    outMatrix[14] = 8350127.5f;   // 0x4AFED35F
    outMatrix[13] = 2048.0f;
    outMatrix[12] = 2048.0f;
}

// Exact port of buildMultiResProjections (RETAIL MANAGER 0x402EB8E0), unnamed FUN_402dd1b0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD1B0 -- calculate_clip_matrix into +0x20/+0x60/+0xA0, plus a wide 500-focal matrix at +0xE0
// UPGRADED: mods -- buildMultiResProjections is hookable
inline void buildMultiResProjections(float focalLength, int* subObj) {
    AOM_MOD_HOOK(buildMultiResProjections, focalLength, subObj);
    constexpr float nearZ = 0x1.999998p-5f;  // 0x3D4CCCCC, one ulp below 0.05f
    constexpr float farZ = 65535.0f;         // 0x477FFF00
    ClipScreen* const cs = reinterpret_cast<ClipScreen*>(subObj);
    const float w = static_cast<float>(cs->width);
    const float h = static_cast<float>(cs->height);
    calculate_clip_matrix(w, h, focalLength, nearZ, farZ, cs->clipMatrix);
    calculate_clip_matrix(128.0f, 128.0f, focalLength, nearZ, farZ, cs->clipMatrix128);
    calculate_clip_matrix(256.0f, 256.0f, focalLength, nearZ, farZ, cs->clipMatrix256);
    const float wideRatio = ::wideRatio();
    calculate_clip_matrix(w * wideRatio, h, 500.0f, nearZ, farZ, cs->clipMatrixWide);
}

// Exact port of buildMultiResScreenSpace (RETAIL MANAGER 0x402EB9D8), unnamed FUN_402dd268
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD268 -- the retail screen matrices are at +0x120/+0x160/+0x1A0
// UPGRADED: autofit -- on a widened clip screen the 256 screen matrix (the water reflection's) grows with the display's
// UPGRADED: mods -- buildMultiResScreenSpace is hookable
inline void buildMultiResScreenSpace(int* subObj) {
    AOM_MOD_HOOK(buildMultiResScreenSpace, subObj);
    ClipScreen* const cs = reinterpret_cast<ClipScreen*>(subObj);
    buildScreenSpaceMatrix(cs->screenMatrix, cs->width, cs->height);
    buildScreenSpaceMatrix(cs->screenMatrix128, 0x80, 0x80);
    buildScreenSpaceMatrix(cs->screenMatrix256, 0x100, 0x100);
    if (::kernel::GsVramBackend::autoFit())
        cs->screenMatrix256[0] *= static_cast<float>(cs->width) / static_cast<float>(::kernel::getDrawScreenWidth());
}

// Exact port of buildIndexedProjections (RETAIL MANAGER 0x402EBA28), unnamed FUN_402dd2b8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD2B8 -- scissor sizes at +0x1E0, matrices from +0x1F0, via calculate_clip_matrix
// UPGRADED: mods -- buildIndexedProjections is hookable
// The two scissor pairs set_scissor_screen_size writes: widths at +0x1E0/+0x1E4, heights 8 bytes on.
inline void buildIndexedProjections(float focalLength, int* subObj) {
    AOM_MOD_HOOK(buildIndexedProjections, focalLength, subObj);
    ClipScreen* const cs = reinterpret_cast<ClipScreen*>(subObj);
    float* out = cs->scissorClipMatrix[0];
    for (int32_t i = 0, n = 1; n >= 0; --n, ++i, out += 16) {
        calculate_clip_matrix(static_cast<float>(cs->scissorWidth[i]), static_cast<float>(cs->scissorHeight[i]),
                              focalLength, 0x1.999998p-5f, 65535.0f, out);
    }
}

// Exact port of update_clip_screen (RETAIL MANAGER 0x402EB740)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCFC8 -- the focal length is kept at +0x10 and re-read for the scissor pass
// UPGRADED: mods -- update_clip_screen is hookable
inline void update_clip_screen(void* clipObj) {
    AOM_MOD_HOOK(update_clip_screen, clipObj);
    int* o = reinterpret_cast<int*>(clipObj);
    ClipScreen* const cs = reinterpret_cast<ClipScreen*>(clipObj);
    float viewAngle = cs->viewAngle;
    int height = cs->height;
    const float focal = calcFocalLengthFromFOV(viewAngle, height);
    cs->focalLength = focal;
    buildMultiResProjections(focal, o);
    buildMultiResScreenSpace(o);
    buildIndexedProjections(cs->focalLength, o);
}

// Exact port of calculate_clip_matrix (RETAIL MANAGER 0x402EB4D8)
// UPGRADED: mods -- calculate_clip_matrix is hookable
// UNRECOVERABLE: the GPR-vs-FPR argument ORDER.  PS2 EABI draws a0.. and f12.. from independent
// pools, so `(float*out, float,float,float,float,float)` and `(float,...,float, float* out)`
// compile to byte-identical PS2 code and the disassembly cannot separate them.
// CHOICE: the out-pointer LAST -- tie-breaker: the preview port of this function (0x402DD368)
// fixed that order, and every call site in the tree (buildMultiResProjections /
// buildIndexedProjections above, reflection_refraction.h) already follows it.
inline void calculate_clip_matrix(float screenWidth, float screenHeight, float projDist, float nearZ, float farZ,
                                  float* outMatrix) {
    AOM_MOD_HOOK(calculate_clip_matrix, screenWidth, screenHeight, projDist, nearZ, farZ, outMatrix);
    // Both loaded before the call, out of callee-saved-safe FPRs.
    const float wideRatio = ::wideRatio();
    const float ratio2 = screenSizeRatio();  // set_screen_size

    float m11 = ::vu0::ps2_div(::vu0::ps2_div(projDist, ::vu0::ps2_fmul(screenHeight, 0.5f)),
                               0x1.d1743ep-1f);  // 0x3F68BA1F
    float m00 = ::vu0::ps2_div(::vu0::ps2_div(projDist, ::vu0::ps2_fmul(screenWidth, 0.5f)), wideRatio);
    m11 = ::vu0::ps2_div(m11, ratio2);

    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(outMatrix));

    // 402eb570 f0 = farZ*nearZ ; 402eb57c f3 = farZ-nearZ ; 402eb588 f20 = farZ+nearZ
    // 402eb594 f0 *= -2.0 (0xC0000000) ; 402eb5a8 / 402eb5c4 the two divides by f3.
    outMatrix[0] = m00;
    outMatrix[0xb] = 1.0f;
    outMatrix[0xf] = 0.0f;
    outMatrix[5] = m11;
    outMatrix[10] = ::vu0::ps2_div(::vu0::ps2_fadd(farZ, nearZ), ::vu0::ps2_fsub(farZ, nearZ));  // 402eb5c8
    outMatrix[0xe] =
        ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fmul(farZ, nearZ), -2.0f), ::vu0::ps2_fsub(farZ, nearZ));  // 402eb5d0
}

// Forward declarations for polymorphic class accessors used by GetDamageClass
// (defined in collision/collision.h, game_util.h, and geometry/script_layout.h)
::manager::CharacterClass* GetCharacterClass(uint8_t* objPtr);
inline ::manager::ScriptAnimationClass* GetScriptAnimationClass(uint8_t* objPtr);

// Exact port of get_scissor_VC_matrix (PREVIEW MANAGER 0x402dd578):
// UPGRADED: mods -- get_scissor_VC_matrix is hookable
inline uint8_t* get_scissor_VC_matrix(uint8_t* scissor) {
    AOM_MOD_HOOK(get_scissor_VC_matrix, scissor);
    return scissor + 0x200;
}

// Exact port of get_scissor_WVC_matrix (PREVIEW MANAGER 0x402dd580):
// UPGRADED: mods -- get_scissor_WVC_matrix is hookable
inline uint8_t* get_scissor_WVC_matrix(uint8_t* scissor) {
    AOM_MOD_HOOK(get_scissor_WVC_matrix, scissor);
    return scissor + 0x240;
}

// set_scissor_screen_size (0x402DCDA8) is defined later in this file — forward-declare.
inline void set_scissor_screen_size(int base, int index, int width, int height);

// Exact port of create_clip_screen (RETAIL MANAGER 0x402EB188)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCC10 -- the retail clip screen is 0x270 bytes
// UPGRADED: mods -- create_clip_screen is hookable
// UNRECOVERABLE: GPR(a0..a2)-vs-FPR(f12) argument ORDER (PS2 EABI independent pools). Float
//   placed LAST — tie-breaker: create_camera_obj (0x402DB5D0) forwards its own (a0,a1,a2,f12)
//   positionally, and the existing RE comments write the call as (group, w, h, fov).
inline int32_t create_clip_screen(int32_t partition, int32_t width, int32_t height, float viewAngle) {
    AOM_MOD_HOOK(create_clip_screen, partition, width, height, viewAngle);
    int32_t clip = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x270, 0x10)));
    uint8_t* c = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(clip)));
    set_screen_size(c, width, height);                    // 4012cc54
    set_view_angle(c, viewAngle);                         // 4012cc60
    for (int32_t i = 0; i < 2; i++)                       // 4012cc70..8c
        set_scissor_screen_size(clip, i, width, height);  // 4012cc7c
    update_clip_screen(c);                                // 4012cc90
    return clip;                                          // 4012cc98
}

// Exact port of create_transform_matrix_set (PREVIEW MANAGER 0x402DD588)
// UPGRADED: mods -- create_transform_matrix_set is hookable
inline int32_t create_transform_matrix_set(int32_t partition) {
    AOM_MOD_HOOK(create_transform_matrix_set, partition);
    void* buf = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x280, 0x10);  // 4012d598
    std::memset(buf, 0, 0x280);                                                                      // 4012d5ac memset
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(buf));                                   // 4012d5b4
}

// set_camera_direction/up are real ports in camera/camera_region.h (in-TU); forward-declared
// so create_camera_obj below can orient the fresh object regardless of include order.
void set_camera_direction(uint8_t* camCtx, const float* dir);
void set_camera_up_direction(uint8_t* camCtx, const float* up);

// Exact port of check_free_clip_screen (PREVIEW MANAGER 0x402DCCC0):
// UPGRADED: mods -- check_free_clip_screen is hookable
inline void check_free_clip_screen(int* clipPtr) {
    AOM_MOD_HOOK(check_free_clip_screen, clipPtr);
    if (*clipPtr != 0) {
        *clipPtr = 0;
    }
}

// Exact port of set_screen_wide_and_progressive (PREVIEW MANAGER 0x402DCD40)
// UPGRADED: mods -- set_screen_wide_and_progressive is hookable
inline void set_screen_wide_and_progressive(int isWide, int isProgressive) {
    AOM_MOD_HOOK(set_screen_wide_and_progressive, isWide, isProgressive);
    float* const wideRatio = &::wideRatio();
    if (isWide == 0) {
        *wideRatio = (isProgressive == 0) ? 1.0f : 0.75f;  // 0x3f800000 : 0x3f400000
    } else {
        *wideRatio = (isProgressive == 0) ? 1.3333333f : 1.0f;  // 0x3faaaaaa : 0x3f800000
    }
}

// Exact port of set_scissor_screen_size (RETAIL MANAGER 0x402EB3F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCDA8 -- the retail scissor sizes are at +0x1E0
// UPGRADED: mods -- set_scissor_screen_size is hookable
inline void set_scissor_screen_size(int base, int index, int width, int height) {
    AOM_MOD_HOOK(set_scissor_screen_size, base, index, width, height);
    int* ptr = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(base + index * 4 + 0x1e0));
    ptr[0] = width;   // +0
    ptr[2] = height;  // +8
}

// Exact port of create_original_clip_matrix (RETAIL MANAGER 0x402EB5E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DCE70 -- pi/180 multiply; y scale divides by 0x3F68BA1F and the screen size ratio cell
// UPGRADED: mods -- create_original_clip_matrix is hookable
inline void create_original_clip_matrix(float fov, float screenRatio, float nearZ, float farZ, float* mtx) {
    AOM_MOD_HOOK(create_original_clip_matrix, fov, screenRatio, nearZ, farZ, mtx);
    const int32_t screenW = static_cast<int32_t>(screenRatio * 1000.0f);
    // iosGetTanf (R_MIPS_26 names it), not std::tan.
    const float tanHalf = ::kernel::iosGetTanf((fov * 0.5f) * 0x1.1df46ap-6f);  // 0x3C8EFA35
    float xScale = ::vu0::ps2_div(500.0f, tanHalf);
    float yScale = ::vu0::ps2_div(xScale, 500.0f);
    xScale = ::vu0::ps2_div(xScale, static_cast<float>(screenW) * 0.5f);
    yScale = ::vu0::ps2_div(yScale, 0x1.d1743ep-1f);  // 0x3F68BA1F
    xScale = ::vu0::ps2_div(xScale, ::wideRatio());
    yScale = ::vu0::ps2_div(yScale, screenSizeRatio());
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(mtx));
    const float span = farZ - nearZ;
    mtx[0] = xScale;
    mtx[11] = 1.0f;
    *reinterpret_cast<uint32_t*>(&mtx[15]) = 0;
    mtx[5] = yScale;
    mtx[10] = ::vu0::ps2_div(farZ + nearZ, span);
    mtx[14] = ::vu0::ps2_div(farZ * nearZ * -2.0f, span);
}

// Exact port of create_directX_projection_matrix (RETAIL MANAGER 0x402EB790)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD020 -- pi/180 multiply; starts from iosUnitMatrix
// UPGRADED: mods -- create_directX_projection_matrix is hookable
inline void create_directX_projection_matrix(float fov, float aspect, float nearZ, float farZ, float* mtx) {
    AOM_MOD_HOOK(create_directX_projection_matrix, fov, aspect, nearZ, farZ, mtx);
    const float halfFov = fov * 0.5f;
    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const float cotH = ::vu0::ps2_div(1.0f, ::kernel::iosGetTanf((halfFov * aspect) * kDegToRad));
    const float cotV = ::vu0::ps2_div(1.0f, ::kernel::iosGetTanf(halfFov * kDegToRad));
    const float q = ::vu0::ps2_div(farZ, farZ - nearZ);
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(mtx));
    mtx[0] = cotH;
    mtx[5] = cotV;
    mtx[11] = 1.0f;
    *reinterpret_cast<uint32_t*>(&mtx[15]) = 0;
    mtx[10] = q;
    mtx[14] = -q * nearZ;
}

// Exact port of check_free_transform_matrix_set (PREVIEW MANAGER 0x402DD5C8):
// UPGRADED: mods -- check_free_transform_matrix_set is hookable
inline void check_free_transform_matrix_set(int* matrixSetPtr) {
    AOM_MOD_HOOK(check_free_transform_matrix_set, matrixSetPtr);
    if (*matrixSetPtr != 0) {
        *matrixSetPtr = 0;
    }
}

// Exact port of get_screen_width (PREVIEW MANAGER 0x402dcdc8):
// UPGRADED: mods -- get_screen_width is hookable
inline int32_t get_screen_width(const int32_t* screenParams) {
    AOM_MOD_HOOK(get_screen_width, screenParams);
    return screenParams[0];
}

// Exact port of get_screen_height (PREVIEW MANAGER 0x402dcdd0):
// UPGRADED: mods -- get_screen_height is hookable
inline int32_t get_screen_height(const int32_t* screenParams) {
    AOM_MOD_HOOK(get_screen_height, screenParams);
    return screenParams[1];
}
float get_aspect_ratio(
    uint8_t* param);  // re-emit collapsed -> canonical in game_util/region.h (disasm-RE PICK_FAITHFUL)

// === Concept-split: damage / letter subsystem body fragment (bodies land in-namespace) ===
#include "../collision/damage_letter.h"
}

namespace manager {

// Exact port of get_near_clip_z_clip_screen (PREVIEW MANAGER 0x402DCE18)
// UPGRADED: mods -- get_near_clip_z_clip_screen is hookable
inline float get_near_clip_z_clip_screen() {  // 0x402DCE18
    AOM_MOD_HOOK(get_near_clip_z_clip_screen);
    const uint32_t bits = 0x3d4cccccu;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// Exact port of get_far_clip_z_clip_screen (PREVIEW MANAGER 0x402DCE30)
// UPGRADED: mods -- get_far_clip_z_clip_screen is hookable
inline float get_far_clip_z_clip_screen() {  // 0x402DCE30
    AOM_MOD_HOOK(get_far_clip_z_clip_screen);
    const uint32_t bits = 0x477fff00u;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// Exact port of get_z_buf_min_clip_screen (PREVIEW MANAGER 0x402DCE48)
// UPGRADED: mods -- get_z_buf_min_clip_screen is hookable
inline float get_z_buf_min_clip_screen() {  // 0x402DCE48
    AOM_MOD_HOOK(get_z_buf_min_clip_screen);
    const uint32_t bits = 0x437f0000u;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// Exact port of get_z_buf_max_clip_screen (PREVIEW MANAGER 0x402DCE58)
// UPGRADED: mods -- get_z_buf_max_clip_screen is hookable
inline float get_z_buf_max_clip_screen() {  // 0x402DCE58
    AOM_MOD_HOOK(get_z_buf_max_clip_screen);
    const uint32_t bits = 0x4b7ed260u;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

}  // namespace manager (clip-Z leaves only -- see SCOPE FIX above)

// Exact port of get_screen_size_scale_screen_matrix (PREVIEW MANAGER 0x402DD128):
// UPGRADED: mods -- get_screen_size_scale_screen_matrix is hookable
inline int* get_screen_size_scale_screen_matrix() {
    AOM_MOD_HOOK(get_screen_size_scale_screen_matrix);
    return reinterpret_cast<int*>(&screenSizeScale());
}

#include "../asset/sheet_fs_init.h"
// === end transitional wrapper ===
