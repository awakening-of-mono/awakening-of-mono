#pragma once
#include "game_camera_struct.h"
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"

namespace gamecore {
int32_t GAMEUTIL_is_boss_booting();  // GAMECORE 0x40109C48
}

// Exact port of doit_game_camera (RETAIL GAMECORE 0x401EB9C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CD9A8 -- clears gameCam+0x3110 while no boss boots; pause rise at +0x3750
// UPGRADED: mods -- doit_game_camera is hookable
inline void doit_game_camera(float deltaTime, int32_t* gameCam, char* cameraman) {
    AOM_MOD_HOOK(doit_game_camera, deltaTime, gameCam, cameraman);
    char* const cam = reinterpret_cast<char*>(gameCam);
    cameraFrameDelta() = deltaTime;

    if (::gamecore::GAMEUTIL_is_boss_booting() == 0) {
        reinterpret_cast<::gamecore::GameCamera*>(gameCam)->ctrl2FF0.objectInterestTarget = 0;
    }

    const int32_t mode = *gameCam;
    if (mode == 1) {
        return;
    }
    if (mode == 0) {
        ::gamecore::followEyeSolverMain(gameCam, cameraman);
        return;
    }
    if (mode == 2) {
        int32_t* pauseRise = reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::GameCamera*>(gameCam)->pauseRise);
        doit_camera_pause_rise(pauseRise, cam, cameraman);
        if (is_end_camera_pause_rise(pauseRise)) {
            *gameCam = 0;
        }
    }
}

// Exact port of findAndReleaseObjectFromList (PREVIEW GAMECORE 0x401C5610)
// Name invented: not in the binary
// UPGRADED: mods -- findAndReleaseObjectFromList is hookable
//   Searches the list rooted at *(cameramanRaw + 8) for *(cameramanRaw + 0x1c).
//   If the object is found, releases it through isysGroupForExit and returns 1.
inline std::int32_t findAndReleaseObjectFromList(std::uint8_t* cameramanRaw) {
    AOM_MOD_HOOK(findAndReleaseObjectFromList, cameramanRaw);
    ::gamecore::Cameraman* const cameraman = reinterpret_cast<::gamecore::Cameraman*>(cameramanRaw);
    std::uintptr_t found = 0;
    bool released = false;

    std::uint32_t target = static_cast<std::uint32_t>(cameraman->curCameraTarget);
    if (target != 0) {
        std::uintptr_t node = ::kernel::isysGroupForFirst(static_cast<std::uint32_t>(cameraman->targetGroup));
        while (node != 0) {
            found = node;  // Host isysGroupForFirst returns objDataPtr, not the link node
            if (target == found) {
                released = true;
                break;
            }
            node = ::kernel::isysGroupForNext(node);
        }
        if (found != 0) {                       // 401c5678 beq s0,zero
            ::kernel::isysGroupForExit(found);  // 401c5680
        }
    }
    return released;
}

// Exact port of cameramanDoitNopPost (PREVIEW GAMECORE 0x401C56A8)
// Name invented: not in the binary
// UPGRADED: mods -- cameramanDoitNopPost is hookable
//   No-op function (2 instructions: jr ra + nop delay slot).
//   Called from doit_cameraman (0x401c5248) after target resolution.
inline void cameramanDoitNopPost() {
    AOM_MOD_HOOK(cameramanDoitNopPost);
    // Empty - this function does nothing in the binary
}

// Exact port of cameramanDoitNopPre (PREVIEW GAMECORE 0x401C56B0)
// Name invented: not in the binary
// UPGRADED: mods -- cameramanDoitNopPre is hookable
//   No-op function (2 instructions: jr ra + nop delay slot).
//   Called from doit_cameraman (0x401c5200) before target lookup.
inline void cameramanDoitNopPre() {
    AOM_MOD_HOOK(cameramanDoitNopPre);
    // Empty - this function does nothing in the binary
}

// Exact port of updateCameramanFromObject (PREVIEW GAMECORE 0x401C56B8)
// Name invented: not in the binary
// UPGRADED: mods -- updateCameramanFromObject is hookable
//   Updates a cameraman by sampling three vectors from its camera object, then
//   dispatching the game-camera update on cameraman + 0x20.
inline void updateCameramanFromObject(float frameTime, ::gamecore::Cameraman* cameraman) {
    AOM_MOD_HOOK(updateCameramanFromObject, frameTime, cameraman);
    std::uint32_t cameraObj = static_cast<std::uint32_t>(cameraman->cameraObj);

    std::uint32_t stackVec0[4];
    std::uint32_t stackVec1[4];
    std::uint32_t stackVec2[4];

    const std::uint32_t* src0 = reinterpret_cast<const std::uint32_t*>(
        ::manager::get_camera_position(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cameraObj))));
    stackVec0[0] = src0[0];
    stackVec0[1] = src0[1];
    stackVec0[2] = src0[2];
    stackVec0[3] = src0[3];

    const std::uint32_t* src1 = reinterpret_cast<const std::uint32_t*>(
        ::manager::get_camera_direction(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cameraObj))));
    stackVec1[0] = src1[0];
    stackVec1[1] = src1[1];
    stackVec1[2] = src1[2];
    stackVec1[3] = src1[3];

    const std::uint32_t* src2 = reinterpret_cast<const std::uint32_t*>(
        ::manager::get_camera_up_direction(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cameraObj))));
    stackVec2[0] = src2[0];
    stackVec2[1] = src2[1];
    stackVec2[2] = src2[2];
    stackVec2[3] = src2[3];

    doit_game_camera(frameTime, reinterpret_cast<std::int32_t*>(&cameraman->gameCamera),
                     reinterpret_cast<char*>(cameraman));
}

// Exact port of isCameraTimerPositive (RETAIL GAMECORE 0x401EC400)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE3A8 -- the control block timer is +0x1828
// UPGRADED: mods -- isCameraTimerPositive is hookable
inline std::int32_t isCameraTimerPositive(::gamecore::CameraControlBlock* obj) {
    AOM_MOD_HOOK(isCameraTimerPositive, obj);
    float timer = obj->timer;
    return (timer > 0.0f) ? 1 : 0;
}

// Exact port of getTargetRollAngle (RETAIL GAMECORE 0x401E75A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C8C90 -- common-param +0x168/+0x16C/+0x170; CAM target +0x23C
// UPGRADED: mods -- getTargetRollAngle is hookable
inline float getTargetRollAngle(::gamecore::CameraControlBlock* obj) {
    AOM_MOD_HOOK(getTargetRollAngle, obj);
    using namespace vu0;
    float rollAngle = 0.0f;

    // `lw a1,0(s1)` -- PS2 4-byte field; the 8-byte T** read absorbed obj+0x4 as
    // the pointer's high word.  No null test guards it (dereferenced unconditionally
    // next), so ps2ptr for faithful page-0-shadow behaviour if it is ever 0.
    ::gamecore::SCameraModeCommonParam* const state = obj->commonParam.get();
    if (state->targetRollEnable == 0) {
        // Early exit: state * scale = 0 * scale = 0
        return state->targetRollScale * rollAngle;
    }

    std::uint32_t sub = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&obj->camTarget));

    if (state->targetRollUseParent == 1) {
        sub = static_cast<std::uint32_t>(::manager::GAMEUTIL_get_parent_object(static_cast<std::int32_t>(sub)));
    }

    // `beql a2,zero` -- the gate tests the handle WORD, so `== 0`, not `== nullptr`.
    if (sub == 0) {
        // f20 = -f20 (still 0) and fall through to multiplier
        return state->targetRollScale * rollAngle;
    }

    ::manager::LayoutClass* substate =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sub)));
    if (substate == 0) {
        return state->targetRollScale * rollAngle;
    }

    // Load quaternion from substate+0x80 into scratch
    std::uint8_t scratch[160];
    std::memcpy(scratch + 0x20, substate->rootQuat, 16);

    // === VU0: quaternion → rotation-matrix column ===
    vec4f q = load(scratch + 0x20);

    // vmul.xyzw vf5,vf4,vf4    ; squares
    vec4f sq = {q.x * q.x, q.y * q.y, q.z * q.z, q.w * q.w};

    // vmr32.xyzw vf6,vf4  → (y,z,w,x)
    vec4f r1 = {q.y, q.z, q.w, q.x};
    // vmul.xyzw vf7,vf6,vf4    ; cross1 = (yx, zy, wz, xw)
    vec4f c1 = {r1.x * q.x, r1.y * q.y, r1.z * q.z, r1.w * q.w};

    vec4f col;
    col.x = 2.0f * (c1.x + c1.z);
    col.y = 1.0f + 2.0f * (-sq.x - sq.z);
    col.z = 2.0f * (c1.y - c1.w);
    col.w = 0.0f;
    store(scratch + 0x00, col);

    ::manager::create_original_view_matrix(scratch + 0x30, &obj->camData[2].position[0], &obj->camData[2].direction[0],
                                           ::YUnitVector);

    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(scratch + 0x10),
                                *reinterpret_cast<const ::kernel::Mat4*>(scratch + 0x30),
                                *reinterpret_cast<const ::kernel::Mat4*>(scratch + 0x00));

    // === Check basis.y vs 0.999 threshold ===
    constexpr float Y_THRESHOLD = 0x1.ff7cec0000000p-1f;  // 0x3F7FBE76
    float by = *reinterpret_cast<float*>(scratch + 0x18);
    if (by < Y_THRESHOLD) {
        // (Original sets f20 = -f20 here as a guard sentinel — still 0.)
        // Zero out Y, normalize XZ
        *reinterpret_cast<float*>(scratch + 0x18) = 0.0f;
        vec4f v = load(scratch + 0x10);
        float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
        float invLen = (lenSq > 0.0f) ? (::vu0::vrsqrt(1.0f, lenSq)) : 0.0f;
        v.x *= invLen;
        v.y *= invLen;
        v.z *= invLen;
        store(scratch + 0x10, v);

        // The YUnitVector cell loaded at entry (only .x survives).
        vec4f yAxis = load(::YUnitVector);
        float dot = v.x * yAxis.x + v.y * yAxis.y + v.z * yAxis.z;

        rollAngle = ::kernel::iosGetACosfExact(dot);

        if (!(v.x < 0.0f)) {
            rollAngle = -rollAngle;
        }
    }

    return state->targetRollScale * rollAngle;
}
