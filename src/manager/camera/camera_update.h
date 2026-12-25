#pragma once

#include "camera_context_struct.h"
#include "../../kernel/kernel.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../manager_decls.h"  // shared MANAGER fwd-decl surface (get_screen_width/get_screen_height)
#include <cstddef>
#include <cstdint>
#include <cstring>  // std::memcpy (update_camera_context scalar-constant bit patterns)
#include "../geometry/layout_class_struct.h"
#include "camera_obj_struct.h"
#include "clip_screen_struct.h"
#include "transform_matrix_set_struct.h"

namespace manager {

// Helper accessors for camera sub-object fields:

// Exact port of get_clip_matrix (RETAIL MANAGER 0x402EBB88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD508 -- the retail clip screen's clip matrix is at +0x20
// UPGRADED: mods -- get_clip_matrix is hookable
inline uint8_t* get_clip_matrix(uint8_t* subObj) {
    AOM_MOD_HOOK(get_clip_matrix, subObj);
    return subObj + offsetof(ClipScreen, clipMatrix);
}

// Exact port of get_screen_matrix (RETAIL MANAGER 0x402EBBA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD520 -- the retail screen matrix is at +0x120
// UPGRADED: mods -- get_screen_matrix is hookable
inline uint8_t* get_screen_matrix(uint8_t* subObj) {
    AOM_MOD_HOOK(get_screen_matrix, subObj);
    return subObj + offsetof(ClipScreen, screenMatrix);
}

// Exact port of get_screen_matrix128 (RETAIL MANAGER 0x402EBBB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD528 -- the retail 128 screen matrix is at +0x160
// UPGRADED: mods -- get_screen_matrix128 is hookable
inline uint8_t* get_screen_matrix128(uint8_t* subObj) {
    AOM_MOD_HOOK(get_screen_matrix128, subObj);
    return subObj + offsetof(ClipScreen, screenMatrix128);
}

// Exact port of get_screen_matrix256 (RETAIL MANAGER 0x402EBBB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD530 -- the retail 256 screen matrix is at +0x1A0
// UPGRADED: mods -- get_screen_matrix256 is hookable
inline uint8_t* get_screen_matrix256(uint8_t* subObj) {
    AOM_MOD_HOOK(get_screen_matrix256, subObj);
    return subObj + offsetof(ClipScreen, screenMatrix256);
}

// Exact port of get_scissor_clip_matrix (RETAIL MANAGER 0x402EBBC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD538 -- the retail scissor clip matrices start at +0x1F0
// UPGRADED: mods -- get_scissor_clip_matrix is hookable
//   Returns subObj + (index << 6) + 0x1F0.
inline uint8_t* get_scissor_clip_matrix(uint8_t* subObj, int index) {
    AOM_MOD_HOOK(get_scissor_clip_matrix, subObj, index);
    return subObj + ((index << 6) + offsetof(ClipScreen, scissorClipMatrix));
}

// Helper accessors for updateCameraFrustum:

// Exact port of get_transform_matrix_set (PREVIEW MANAGER 0x402dba60):
// UPGRADED: mods -- get_transform_matrix_set is hookable
//   Disasm @0x4012ba60: `jr ra` / `lw v0,596(a0)` -- returns *(uint32_t*)(camObj+0x254),
//   the camera object's transform-matrix set.
inline uint8_t* get_transform_matrix_set(uint8_t* camObj) {
    AOM_MOD_HOOK(get_transform_matrix_set, camObj);
    return reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(reinterpret_cast<::manager::CameraObj*>(camObj)->transformMatrixSet));
}

// Exact port of get_WV_matrix (PREVIEW MANAGER 0x402dd548):
// UPGRADED: mods -- get_WV_matrix is hookable
//   Disasm @0x4012d548: `jr ra` / `daddu v0,a0,zero` -- the world*view matrix lives at
//   transformSet+0x00, so the accessor returns its argument unchanged.
inline uint8_t* get_WV_matrix(uint8_t* subObj) {
    AOM_MOD_HOOK(get_WV_matrix, subObj);
    return subObj;
}

// Forward declarations for external functions (canonical signatures from link_bridges.h)

// Exact port of updateCameraFrustum (PREVIEW MANAGER 0x402DB720)
// Name invented: not in the binary
// UPGRADED: mods -- updateCameraFrustum is hookable
inline void updateCameraFrustum(uint8_t* camObj) {
    AOM_MOD_HOOK(updateCameraFrustum, camObj);
    using namespace vu0;

    // Get context base pointer from camObj+0x20
    // (0x402dba50 survivor = manager::get_camera_obj_layout_class, camera/camera_context.h)
    ::manager::LayoutClass* ctx =
        ::manager::get_camera_obj_layout_class(reinterpret_cast<::manager::CameraObj*>(camObj));

    // Get sub-object pointer from camObj+0x254
    uint8_t* subObj = get_transform_matrix_set(camObj);

    // Get eye vector pointer (camObj+0x1e0)
    // (0x402dba38 survivor = manager::get_camera_position, camera/camera_context.h)
    uint8_t* eyePtr = ::manager::get_camera_position(camObj);
    vec4f eye = load(eyePtr);

    // Store eye to ctx+0x134
    uint8_t* dest134 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ctx->posPtr.addr));
    store(dest134, eye);

    // iosUnitMatrix(a0=sp0); a1=dest134 is set but the leaf reads only a0
    alignas(16) float sp0[4][4];
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(sp0));

    // Get forward vector (camObj+0x1f0)
    // (0x402dba40 survivor = manager::get_camera_direction, camera/camera_context.h)
    uint8_t* fwdPtr = ::manager::get_camera_direction(camObj);
    vec4f forward = load(fwdPtr);

    // Get up vector (camObj+0x200)
    // (0x402dba48 survivor = manager::get_camera_up_direction, camera/camera_context.h)
    uint8_t* upPtr = ::manager::get_camera_up_direction(camObj);
    vec4f up = load(upPtr);

    store(sp0[2], forward);

    vec4f negUp;
    negUp.x = -up.x;
    negUp.y = -up.y;
    negUp.z = -up.z;
    negUp.w = -up.w;
    store(sp0[1], negUp);  // 4012b79c sqc2 vf5,0(v1), v1 = sp+0x10

    vec4f right = cross3(negUp, forward);
    right.w = 0.0f;
    store(sp0[0], right);  // 4012b7b8 sqc2 vf7,0(sp)

    float lenSq = right.x * right.x + right.y * right.y + right.z * right.z;
    float q = vrsqrt(VF00.w, lenSq);
    right.x *= q;
    right.y *= q;
    right.z *= q;
    store(sp0[0], right);  // 4012b7dc sqc2 vf5,0(sp)

    vec4f correctedUp = cross3(forward, right);
    correctedUp.w = 0.0f;
    store(sp0[1], correctedUp);  // 4012b7f4 sqc2 vf7,0(v1)

    // 4012b7fc jal 0x4000ffe0 = GetQuaternionFromMatrix(a0 = *(ctx+0x13c), a1 = sp).
    // sp0 now holds [right, up', forward, {0,0,0,1} left by iosUnitMatrix] -- storing
    // those three rows is what makes the quat track the camera instead of staying identity.
    uint8_t* dest13c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ctx->quatPtr.addr));
    ::kernel::GetQuaternionFromMatrix(reinterpret_cast<float*>(dest13c), sp0[0]);

    // Copy from ctx+0x13c to ctx+0x154
    uint8_t* dest154 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ctx->nodeQuats.addr));
    vec4f temp13c = load(dest13c);
    store(dest154, temp13c);

    uint32_t ptr164 = ctx->nodeMatrices10.addr;
    uint32_t ptr168 = ctx->nodeMatrices20.addr;
    uint8_t* dest168 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ptr168));
    uint8_t* src164 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ptr164));
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(dest168),
                            *reinterpret_cast<const ::kernel::Mat4*>(src164));

    uint8_t* subMatrix = get_WV_matrix(subObj);
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(src164),
                            *reinterpret_cast<const ::kernel::Mat4*>(subMatrix));

    // Load matrix from ctx+0x164, extract row3 translation, compute vsubbc.x.w
    // then build transposed matrix via pextlw/pcpyud/pcpyld (4012b834..4012b8b0).
    vec4f mat_r0 = load(src164 + 0x00);
    vec4f mat_r1 = load(src164 + 0x10);
    vec4f mat_r2 = load(src164 + 0x20);
    vec4f mat_r3 = load(src164 + 0x30);

    // 4012b840 `vsubbc.x.w vf25,vf0,vf0` -> vf25.x = vf0.x - vf0.w = 0 - 1 = -1, because
    // vf0 is the VU0 constant {0,0,0,1}.  4012b844 vmulbc.xyz.x vf28,vf24,vf25 then scales
    // row3 (the translation) by -1, and 4012b848 vsub.w zeroes w: vf28 = (-t.xyz, 0).
    vec4f negT;
    negT.x = mat_r3.x * -1.0f;
    negT.y = mat_r3.y * -1.0f;
    negT.z = mat_r3.z * -1.0f;
    negT.w = 0.0f;

    // 4012b85c..4012b878 pextlw/pextuw/pcpyld/pcpyud transpose [row0,row1,row2,vf0]; only
    // columns 0-2 come back (qmtc2 vf24/vf25/vf26 @4012b87c..88), each with w = 0.
    uint32_t ptr158 = ctx->nodeMatrices2.addr;
    uint8_t* dest158 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ptr158));

    vec4f trans_r0 = {mat_r0.x, mat_r1.x, mat_r2.x, 0.0f};
    vec4f trans_r1 = {mat_r0.y, mat_r1.y, mat_r2.y, 0.0f};
    vec4f trans_r2 = {mat_r0.z, mat_r1.z, mat_r2.z, 0.0f};

    // 4012b888..94 vmulabc.x/vmaddabc.y/vmaddabc.z/vmaddbc.w -> vf29 = R^T * (-t); the .w
    // term is vf0 * vf28.w = 0.  4012b898 vsub.w then 4012b89c vadd.w vf0 -> vf29.w = 1.
    // This is the rigid inverse of +0x164; dropping it left the view matrix untranslated.
    vec4f trans_r3 = mat4_mul_vec4(trans_r0, trans_r1, trans_r2, VF00, negT);
    trans_r3.w = 1.0f;

    store(dest158 + 0x00, trans_r0);
    store(dest158 + 0x10, trans_r1);
    store(dest158 + 0x20, trans_r2);
    store(dest158 + 0x30, trans_r3);

    // Copy ctx+0x158 to ctx+0x15c (4012b8b0 lw a0,348(s0) / 4012b8b4 jal iosCopyMatrix)
    uint32_t ptr15c = ctx->nodeMatrices4.addr;
    uint8_t* dest15c = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ptr15c));
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(dest15c),
                            *reinterpret_cast<const ::kernel::Mat4*>(dest158));

    // 4012b8e8..4012b924: each row of *(ctx+0x168) is run through *(ctx+0x158), i.e.
    // *(ctx+0x16c) = *(ctx+0x168) x *(ctx+0x158) in row-vector order.
    uint32_t ptr16c = ctx->nodeMatrices40.addr;
    uint8_t* dest16c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptr16c));

    vec4f mat158_r0 = load(dest158 + 0x00);
    vec4f mat158_r1 = load(dest158 + 0x10);
    vec4f mat158_r2 = load(dest158 + 0x20);
    vec4f mat158_r3 = load(dest158 + 0x30);

    vec4f mat168_r0 = load(dest168 + 0x00);
    vec4f mat168_r1 = load(dest168 + 0x10);
    vec4f mat168_r2 = load(dest168 + 0x20);
    vec4f mat168_r3 = load(dest168 + 0x30);

    vec4f res_r0 = mat4_mul_vec4(mat158_r0, mat158_r1, mat158_r2, mat158_r3, mat168_r0);
    vec4f res_r1 = mat4_mul_vec4(mat158_r0, mat158_r1, mat158_r2, mat158_r3, mat168_r1);
    vec4f res_r2 = mat4_mul_vec4(mat158_r0, mat158_r1, mat158_r2, mat158_r3, mat168_r2);
    vec4f res_r3 = mat4_mul_vec4(mat158_r0, mat158_r1, mat158_r2, mat158_r3, mat168_r3);

    store(dest16c + 0x00, res_r0);
    store(dest16c + 0x10, res_r1);
    store(dest16c + 0x20, res_r2);
    store(dest16c + 0x30, res_r3);
}

// Exact port of update_transform_matrix_set (PREVIEW MANAGER 0x402dd600):
// UPGRADED: mods -- update_transform_matrix_set is hookable
inline void update_transform_matrix_set(uint8_t* ctxPtr, uint8_t* camObj, uint8_t* subObj) {
    AOM_MOD_HOOK(update_transform_matrix_set, ctxPtr, camObj, subObj);
    using namespace vu0;
    TransformMatrixSet* const set = reinterpret_cast<TransformMatrixSet*>(ctxPtr);

    // Copy camera matrix into ctx+0x00
    // (0x402dbb18 survivor = manager::get_view_matrix, camera/camera_region.h; it returns
    //  float* — same camObj+0x210 address, re-typed for the byte-copy leaf below)
    uint8_t* camMatrix = reinterpret_cast<uint8_t*>(::manager::get_view_matrix(camObj));
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(set->wvMatrix),
                            *reinterpret_cast<const ::kernel::Mat4*>(camMatrix));

    // Copy subObj matrices into ctx+0x40 and ctx+0x80
    uint8_t* subMatrix1 = get_clip_matrix(subObj);
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(set->vcMatrix),
                            *reinterpret_cast<const ::kernel::Mat4*>(subMatrix1));

    uint8_t* subMatrix2 = get_screen_matrix(subObj);
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(set->csMatrix),
                            *reinterpret_cast<const ::kernel::Mat4*>(subMatrix2));

    // VU0 matrix multiply: ctx+0xc0 = ctx+0x40 * ctx+0x00
    // Load ctx+0x40 into vf14-vf17, ctx+0x00 into vf24-vf27
    vec4f mat1_r0 = load(&set->vcMatrix[0]);
    vec4f mat1_r1 = load(&set->vcMatrix[4]);
    vec4f mat1_r2 = load(&set->vcMatrix[8]);
    vec4f mat1_r3 = load(&set->vcMatrix[12]);

    vec4f mat0_r0 = load(&set->wvMatrix[0]);
    vec4f mat0_r1 = load(&set->wvMatrix[4]);
    vec4f mat0_r2 = load(&set->wvMatrix[8]);
    vec4f mat0_r3 = load(&set->wvMatrix[12]);

    // Result matrix: res[i] = mat1[0]*mat0[i].x + mat1[1]*mat0[i].y + mat1[2]*mat0[i].z + mat1[3]*mat0[i].w
    vec4f res_r0 = mat4_mul_vec4(mat1_r0, mat1_r1, mat1_r2, mat1_r3, mat0_r0);
    vec4f res_r1 = mat4_mul_vec4(mat1_r0, mat1_r1, mat1_r2, mat1_r3, mat0_r1);
    vec4f res_r2 = mat4_mul_vec4(mat1_r0, mat1_r1, mat1_r2, mat1_r3, mat0_r2);
    vec4f res_r3 = mat4_mul_vec4(mat1_r0, mat1_r1, mat1_r2, mat1_r3, mat0_r3);

    store(&set->wvcMatrix[0], res_r0);
    store(&set->wvcMatrix[4], res_r1);
    store(&set->wvcMatrix[8], res_r2);
    store(&set->wvcMatrix[12], res_r3);

    // VU0 matrix multiply: ctx+0x100 = ctx+0x80 * ctx+0x40
    vec4f mat2_r0 = load(&set->csMatrix[0]);
    vec4f mat2_r1 = load(&set->csMatrix[4]);
    vec4f mat2_r2 = load(&set->csMatrix[8]);
    vec4f mat2_r3 = load(&set->csMatrix[12]);

    res_r0 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, mat1_r0);
    res_r1 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, mat1_r1);
    res_r2 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, mat1_r2);
    res_r3 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, mat1_r3);

    store(&set->vcsMatrix[0], res_r0);
    store(&set->vcsMatrix[4], res_r1);
    store(&set->vcsMatrix[8], res_r2);
    store(&set->vcsMatrix[12], res_r3);

    // ctx+0x140 = get_screen_matrix128 * ctx+0x40
    uint8_t* subMatrix3 = get_screen_matrix128(subObj);
    vec4f mat3_r0 = load(subMatrix3 + 0x00);
    vec4f mat3_r1 = load(subMatrix3 + 0x10);
    vec4f mat3_r2 = load(subMatrix3 + 0x20);
    vec4f mat3_r3 = load(subMatrix3 + 0x30);

    res_r0 = mat4_mul_vec4(mat3_r0, mat3_r1, mat3_r2, mat3_r3, mat1_r0);
    res_r1 = mat4_mul_vec4(mat3_r0, mat3_r1, mat3_r2, mat3_r3, mat1_r1);
    res_r2 = mat4_mul_vec4(mat3_r0, mat3_r1, mat3_r2, mat3_r3, mat1_r2);
    res_r3 = mat4_mul_vec4(mat3_r0, mat3_r1, mat3_r2, mat3_r3, mat1_r3);

    store(&set->vcs128Matrix[0], res_r0);
    store(&set->vcs128Matrix[4], res_r1);
    store(&set->vcs128Matrix[8], res_r2);
    store(&set->vcs128Matrix[12], res_r3);

    // ctx+0x180 = get_screen_matrix256 * ctx+0x40
    uint8_t* subMatrix4 = get_screen_matrix256(subObj);
    vec4f mat4_r0 = load(subMatrix4 + 0x00);
    vec4f mat4_r1 = load(subMatrix4 + 0x10);
    vec4f mat4_r2 = load(subMatrix4 + 0x20);
    vec4f mat4_r3 = load(subMatrix4 + 0x30);

    res_r0 = mat4_mul_vec4(mat4_r0, mat4_r1, mat4_r2, mat4_r3, mat1_r0);
    res_r1 = mat4_mul_vec4(mat4_r0, mat4_r1, mat4_r2, mat4_r3, mat1_r1);
    res_r2 = mat4_mul_vec4(mat4_r0, mat4_r1, mat4_r2, mat4_r3, mat1_r2);
    res_r3 = mat4_mul_vec4(mat4_r0, mat4_r1, mat4_r2, mat4_r3, mat1_r3);

    store(&set->vcs256Matrix[0], res_r0);
    store(&set->vcs256Matrix[4], res_r1);
    store(&set->vcs256Matrix[8], res_r2);
    store(&set->vcs256Matrix[12], res_r3);

    // ctx+0x1c0 = ctx+0x80 * ctx+0xc0
    vec4f matc_r0 = load(&set->wvcMatrix[0]);
    vec4f matc_r1 = load(&set->wvcMatrix[4]);
    vec4f matc_r2 = load(&set->wvcMatrix[8]);
    vec4f matc_r3 = load(&set->wvcMatrix[12]);

    res_r0 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, matc_r0);
    res_r1 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, matc_r1);
    res_r2 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, matc_r2);
    res_r3 = mat4_mul_vec4(mat2_r0, mat2_r1, mat2_r2, mat2_r3, matc_r3);

    store(&set->wvcsMatrix[0], res_r0);
    store(&set->wvcsMatrix[4], res_r1);
    store(&set->wvcsMatrix[8], res_r2);
    store(&set->wvcsMatrix[12], res_r3);

    // ctx+0x200: copy get_scissor_clip_matrix(0) first, then multiply by ctx+0x00
    uint8_t* indexedMatrix = get_scissor_clip_matrix(subObj, 0);
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(set->scissorClipMatrix),
                            *reinterpret_cast<const ::kernel::Mat4*>(indexedMatrix));

    // Reload for multiply
    vec4f matp_r0 = load(&set->scissorClipMatrix[0]);
    vec4f matp_r1 = load(&set->scissorClipMatrix[4]);
    vec4f matp_r2 = load(&set->scissorClipMatrix[8]);
    vec4f matp_r3 = load(&set->scissorClipMatrix[12]);

    // Reload ctx+0x00 (mat0 was already loaded)
    res_r0 = mat4_mul_vec4(matp_r0, matp_r1, matp_r2, matp_r3, mat0_r0);
    res_r1 = mat4_mul_vec4(matp_r0, matp_r1, matp_r2, matp_r3, mat0_r1);
    res_r2 = mat4_mul_vec4(matp_r0, matp_r1, matp_r2, matp_r3, mat0_r2);
    res_r3 = mat4_mul_vec4(matp_r0, matp_r1, matp_r2, matp_r3, mat0_r3);

    store(&set->wvScissorClipMatrix[0], res_r0);
    store(&set->wvScissorClipMatrix[4], res_r1);
    store(&set->wvScissorClipMatrix[8], res_r2);
    store(&set->wvScissorClipMatrix[12], res_r3);
}

// Exact port of get_dist_from_eye_to_screen (PREVIEW MANAGER 0x402DCDF8):
// UPGRADED: mods -- get_dist_from_eye_to_screen is hookable
inline float get_dist_from_eye_to_screen(uint8_t* clipScreen) {
    AOM_MOD_HOOK(get_dist_from_eye_to_screen, clipScreen);
    // (0x402dd138 survivor = manager::calcFocalLengthFromFOV, math/perspective_projection_aspect_matrix.h)
    return ::manager::calcFocalLengthFromFOV(reinterpret_cast<ClipScreen*>(clipScreen)->viewAngle,
                                             reinterpret_cast<ClipScreen*>(clipScreen)->height);
}

int32_t get_clip_screen(uint8_t* base);
uint8_t* get_clip_matrix128(uint8_t* obj);
uint8_t* get_clip_matrix256(uint8_t* obj);
float get_near_clip_z_clip_screen();
float get_far_clip_z_clip_screen();
float get_z_buf_min_clip_screen();
float get_z_buf_max_clip_screen();

inline int32_t get_clip_matrix_fovignore(int32_t basePtr);

// Exact port of update_camera_context (RETAIL MANAGER 0x402E7478)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9468 -- the 0x6A0-byte context: a FOV-ignoring clip matrix at +0x420 and its products
// UPGRADED: mods -- update_camera_context is hookable
inline void update_camera_context(uint8_t* ctx, uint8_t* camObj) {
    AOM_MOD_HOOK(update_camera_context, ctx, camObj);
    using namespace vu0;
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);
    auto bytes = [](float* m) { return reinterpret_cast<uint8_t*>(m); };

    uint8_t* cs = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(get_clip_screen(camObj))));

    {
        vec4f prev = load(c->position);
        store(c->prevPosition, prev);
        vec4f eye = load(::manager::get_camera_position(camObj));
        store(c->position, eye);
        prev = load(c->direction);
        store(c->prevDirection, prev);
        vec4f dir = load(::manager::get_camera_direction(camObj));
        store(c->direction, dir);
        prev = load(c->upDirection);
        store(c->prevUpDirection, prev);
        vec4f up = load(::manager::get_camera_up_direction(camObj));
        store(c->upDirection, up);
    }

    auto copyTo = [](uint8_t* out, const uint8_t* src) {
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(out), *reinterpret_cast<const ::kernel::Mat4*>(src));
    };
    // Row-broadcast 4x4 compose: out_row_i = m0*b_i.x + m1*b_i.y + m2*b_i.z + m3*b_i.w with m = right's rows
    // (vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w) and b = left's rows.
    auto composeTo = [](uint8_t* out, const uint8_t* left, const uint8_t* right) {
        vec4f m0 = load(right + 0x00), m1 = load(right + 0x10), m2 = load(right + 0x20), m3 = load(right + 0x30);
        vec4f r0 = mat4_mul_vec4(m0, m1, m2, m3, load(left + 0x00));
        vec4f r1 = mat4_mul_vec4(m0, m1, m2, m3, load(left + 0x10));
        vec4f r2 = mat4_mul_vec4(m0, m1, m2, m3, load(left + 0x20));
        vec4f r3 = mat4_mul_vec4(m0, m1, m2, m3, load(left + 0x30));
        store(out + 0x00, r0);
        store(out + 0x10, r1);
        store(out + 0x20, r2);
        store(out + 0x30, r3);
    };
    const int32_t csWord = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cs)));

    copyTo(bytes(c->viewMatrix), reinterpret_cast<uint8_t*>(::manager::get_view_matrix(camObj)));
    copyTo(bytes(c->clipMatrix), get_clip_matrix(cs));
    copyTo(bytes(c->clipMatrix128), get_clip_matrix128(cs));
    copyTo(bytes(c->clipMatrix256), get_clip_matrix256(cs));
    copyTo(bytes(c->clipMatrixFovIgnore), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                              static_cast<uint32_t>(get_clip_matrix_fovignore(csWord)))));
    copyTo(bytes(c->screenMatrix), get_screen_matrix(cs));

    composeTo(bytes(c->matrix4A0), bytes(c->clipMatrix), bytes(c->screenMatrix));
    composeTo(bytes(c->matrix4E0), bytes(c->clipMatrix), get_screen_matrix128(cs));
    composeTo(bytes(c->matrix520), bytes(c->clipMatrix), get_screen_matrix256(cs));
    composeTo(bytes(c->matrix560), bytes(c->clipMatrixFovIgnore), get_screen_matrix(cs));
    composeTo(bytes(c->matrix5A0), bytes(c->viewMatrix), bytes(c->clipMatrix));
    composeTo(bytes(c->matrix660), bytes(c->matrix5A0), bytes(c->screenMatrix));

    copyTo(bytes(c->scissorClipMatrix[0]), get_scissor_clip_matrix(cs, 0));
    copyTo(bytes(c->scissorClipMatrix[1]), get_scissor_clip_matrix(cs, 1));
    composeTo(bytes(c->matrix5E0), bytes(c->viewMatrix), bytes(c->scissorClipMatrix[0]));

    copyTo(bytes(c->matrix40), bytes(c->clipMatrix));
    copyTo(bytes(c->matrix100), bytes(c->scissorClipMatrix[0]));
    copyTo(bytes(c->matrix80), bytes(c->screenMatrix));
    copyTo(bytes(c->matrixC0), bytes(c->matrix4A0));

    const int32_t w = get_screen_width(reinterpret_cast<const int32_t*>(cs));
    const int32_t h = get_screen_height(reinterpret_cast<const int32_t*>(cs));
    const float focal = get_dist_from_eye_to_screen(cs);
    const float zbufMin = get_z_buf_min_clip_screen();
    const float zbufMax = get_z_buf_max_clip_screen();
    const float nearZ = get_near_clip_z_clip_screen();
    const float farZ = get_far_clip_z_clip_screen();
    c->screenWidth = w;
    c->farClipZ = farZ;
    c->distFromEyeToScreen = focal;
    c->zBufMin = zbufMin;
    c->zBufMax = zbufMax;
    c->nearClipZ = nearZ;
    c->screenHeight = h;
    c->aspectRatio = ::vu0::ps2_div(static_cast<float>(w), static_cast<float>(h));
}

// Exact port of update_camera_obj (PREVIEW MANAGER 0x402db978):
// UPGRADED: mods -- update_camera_obj is hookable
inline void update_camera_obj(uint8_t* camObjRaw) {
    AOM_MOD_HOOK(update_camera_obj, camObjRaw);
    ::manager::CameraObj* const camObj = reinterpret_cast<::manager::CameraObj*>(camObjRaw);
    // 1. Build camera lookAt matrix at cam+0x210 from eye/fwd/up vectors
    create_original_view_matrix(reinterpret_cast<uint8_t*>(camObj->viewMatrix),  // out   (uint8_t*, per the survivor)
                                camObj->position,                                // eye
                                camObj->direction,                               // forward
                                camObj->upDirection                              // up
    );

    uint8_t* subObj250 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(camObj->clipScreen));
    ::manager::update_clip_screen(subObj250);

    // 3. Compose global camera context
    uint8_t* ctx254 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(camObj->transformMatrixSet));
    update_transform_matrix_set(ctx254, camObjRaw, subObj250);

    // 4. Update camera frustum
    updateCameraFrustum(camObjRaw);
}

}  // namespace manager
