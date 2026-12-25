#pragma once

#include <cstdint>
#include <cstring>
#include "camera_obj_struct.h"
#include "../geometry/script_obj_def_struct.h"

namespace manager {

// In-TU callees defined later in manager_active.h's include order — namespace-scope decls
// (manager_decls.h idiom, matching each survivor's exact signature):
int InitLayoutObj(int32_t obj, int32_t params);                  // 0x4026e3f0
inline int32_t GetLayoutObjWorkSize(int32_t params);             // 0x4026f428 geometry/layout_obj_work_size.h
void set_camera_position(uint8_t* cameraCtx, const float* pos);  // 0x402db9c8
void set_camera_direction(uint8_t* camCtx, const float* dir);    // 0x402db9d8
void set_camera_up_direction(uint8_t* camCtx, const float* up);  // 0x402dba08
int32_t create_clip_screen(int32_t partition, int32_t width, int32_t height,
                           float viewAngle);             // 0x402dcc10
int32_t create_transform_matrix_set(int32_t partition);  // 0x402dd588

inline void update_camera_obj(uint8_t* camObj);

// Exact port of buildCameraLayoutSetup (RETAIL MANAGER 0x402E9E40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DBA80 -- the 0x7C-byte retail setup block, flags at +0x3C
// UPGRADED: mods -- buildCameraLayoutSetup is hookable
inline int32_t buildCameraLayoutSetup(uint8_t* buf) {
    AOM_MOD_HOOK(buildCameraLayoutSetup, buf);
    std::memset(buf, 0, 0x7C);
    ::manager::LayoutObjCreateParam* const param = reinterpret_cast<::manager::LayoutObjCreateParam*>(buf);
    param->nodeCount = 1;
    param->matrixFlags = -1;
    return GetLayoutObjWorkSize(static_cast<int32_t>(reinterpret_cast<uintptr_t>(buf)));
}

// Exact port of create_camera_obj (PREVIEW MANAGER 0x402DB5D0)
// UPGRADED: mods -- create_camera_obj is hookable
// UNRECOVERABLE: GPR(a0,a1,a2)-vs-FPR(f12) argument ORDER (PS2 EABI independent pools).
//   Float placed LAST — tie-breaker: forwards (a0,a1,a2,f12) positionally to
//   create_clip_screen, whose ported shape is (partition, width, height, viewAngle).
inline int32_t create_camera_obj(int32_t partition, int32_t width, int32_t height, float viewAngle) {
    AOM_MOD_HOOK(create_camera_obj, partition, width, height, viewAngle);
    float vecs[12];                  // sp+0x00 pos, sp+0x10 dir, sp+0x20 up
    std::memset(&vecs[0], 0, 0x10);  // 4012b614 jal memset(sp,0,0x10)
    vecs[3] = 1.0f;                  // 4012b638 (delay) swc1 f20,0xc(sp)  pos.w
    std::memset(&vecs[4], 0, 0x10);  // 4012b634 jal memset(sp+0x10,0,0x10)
    vecs[6] = 1.0f;                  // 4012b650 (delay) swc1 f20,0x18(sp) dir.z
    std::memset(&vecs[8], 0, 0x10);  // 4012b64c jal memset(sp+0x20,0,0x10)
    vecs[9] = 1.0f;                  // 4012b658 swc1 f20,0x24(sp)         up.y

    // HOST EQUIVALENT (32-bit-handle boundary): InitLayoutObj forwards sp+0x30 to initLayoutCollisionWork
    // as a 32-bit address, so the 0x80-byte buffer is backed by the low-4GB arena, as in
    // computeQuaternionCollisionTransform (gamecore/collision/chk_curve_collision.h).
    static thread_local std::uintptr_t s_setup = ::kernel::ps2mem::createPartition(0x80, 0x40);
    uint8_t* const setupBuf = reinterpret_cast<uint8_t*>(s_setup);  // sp+0x30 (s1)
    int32_t workSize = buildCameraLayoutSetup(setupBuf);            // 4012b65c jal 0x402dba80

    int32_t obj = ::kernel::_isysCreateObj(partition, ::kernel::kSCameraObj, 0x260, workSize,
                                           static_cast<int32_t>(::kernel::name_registry::handleOf(
                                               ::kernel::name_registry::fn::manager::sheetSegmentTeardown)),
                                           0x10);
    uint8_t* o = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)));
    ::manager::CameraObj* const camObj = reinterpret_cast<::manager::CameraObj*>(o);

    ::kernel::isysInitISYSLetterObj(obj);                                      // 4012b688
    InitLayoutObj(obj, static_cast<int32_t>(static_cast<uint32_t>(s_setup)));  // 4012b694 jal InitLayoutObj
    set_camera_position(o, &vecs[0]);                                          // 4012b6a0 jal 0x402db9c8
    set_camera_direction(o, &vecs[4]);                                         // 4012b6ac jal 0x402db9d8
    set_camera_up_direction(o, &vecs[8]);                                      // 4012b6b8 jal 0x402dba08

    camObj->clipScreen = static_cast<std::uint32_t>(create_clip_screen(partition, width, height, viewAngle));
    camObj->transformMatrixSet = static_cast<std::uint32_t>(create_transform_matrix_set(partition));
    update_camera_obj(o);  // 4012b6e4 jal 0x402db978

    return obj;  // 4012b6ec v0 = s0
}

}  // namespace manager
