#pragma once
#include "camera_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/camera_target_params_struct.h"
#include "camera_control_block_struct.h"

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);  // 0x40108C28

namespace manager {
inline void iosRotMatrixAxis(float* outMat, const float* axis, int32_t selector, float angleRad);
}  // 0x402AD650

namespace gamecore {

// Exact port of computeCameraVectorRotation (RETAIL GAMECORE 0x401DFFD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C1518 -- common-param +0x70/+0x74/+0x78; deg->rad by 0x3C8EFA35; CAM target +0x23C
// UPGRADED: mods -- computeCameraVectorRotation is hookable
inline void computeCameraVectorRotation(uint8_t* out_vec, ::gamecore::CameraFollowRot* output_struct, uint8_t* matrix,
                                        ::gamecore::CameraControlBlock* camera_struct) {
    AOM_MOD_HOOK(computeCameraVectorRotation, out_vec, output_struct, matrix, camera_struct);
    using namespace vu0;

    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35

    const ::gamecore::SCameraModeCommonParam* camParam = camera_struct->commonParam.get();

    const float angHi = camParam->targetAngleMaxDeg * kDegToRad;
    const float angLo = camParam->targetAngleMinDeg * kDegToRad;

    // A full 128-bit copy of camera_struct+0xC0 with the Y lane zeroed: an XZ-plane measurement.
    vec4f baseVec = load(camera_struct->camData[1].direction);
    baseVec.y = 0.0f;
    // vmulq.xyz: .w is preserved.
    vec4f normalizedBase = normalize3(baseVec);

    uint32_t camTarget = camera_struct->camTarget.targetObj;
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget))));

    uint8_t* posSlot = layoutClass + 0x134u;
    uint32_t posAddr = *::kernel::ps2mem::ps2ptr<uint32_t>(reinterpret_cast<uintptr_t>(posSlot));
    const uint8_t* posQuad = ::kernel::ps2mem::ps2ptr<const uint8_t>(posAddr);
    vec4f playerPos = load(posQuad);

    // vsub.xyz keeps .w from playerPos, then the Y lane is zeroed.
    vec4f cameraOffset = load(camera_struct->camData[1].position);
    vec4f dirVec = vsub(playerPos, cameraOffset);
    dirVec.w = playerPos.w;
    dirVec.y = 0.0f;
    vec4f normalizedDir = normalize3(dirVec);

    float dotProduct = dot3(normalizedBase, normalizedDir);
    float angle = ::kernel::iosGetACosfExact(dotProduct);

    // +0x1B0 is written in the delay slot of a plain bc1f: on every path.
    output_struct->targetAngle = angle;

    if (angLo >= 0.0f && angHi >= 0.0f) {
        output_struct->targetAngleRatio = ::manager::GAMEUTIL_get_dist_ratio(angle, angLo, angHi);
    } else {
        reinterpret_cast<std::uint32_t&>(output_struct->targetAngleRatio) = 0;
    }

    // The test reads the Y lane of cross(base, dir).
    vec4f crossVec = cross3(normalizedBase, normalizedDir);
    if (crossVec.y < 0.0f) {
        float ratio1B4 = output_struct->targetAngleRatio;
        output_struct->targetAngleRatio = -ratio1B4;
    }

    const ::gamecore::SCameraModeCommonParam* camParam2 = camera_struct->commonParam.get();
    const float rotScale = camParam2->targetYawOffsetMaxDeg * kDegToRad;

    // +0x1B8 is written in the delay slot of a plain bc1t: on every path.
    float finalAngle = output_struct->targetAngleRatio * rotScale;
    output_struct->yawOffset = finalAngle;

    if (finalAngle != 0.0f) {
        alignas(16) uint8_t rotMatrix[64];
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMatrix), finalAngle);
        vec4f row0 = load(rotMatrix + 0);
        vec4f row1 = load(rotMatrix + 16);
        vec4f row2 = load(rotMatrix + 32);
        vec4f row3 = load(rotMatrix + 48);
        store(out_vec, mat4_mul_vec4(row0, row1, row2, row3, load(matrix)));
    } else {
        store(out_vec, load(matrix));
    }
}

// The retail twin of preview 0x401C60D8 is DebugGetCameraWithManual (RETAIL 0x401E47F8), ported in
// debug_manual_camera.h.
inline void DebugGetCameraWithManual(float* outPos, float* outTarget, const float* basePos, float* ioYaw,
                                     float* ioPitch);

// Exact port of debugCameraManualAtPosition (RETAIL GAMECORE 0x401E52E0)
// Name invented: not in the binary
inline void debugCameraManualAtPosition(float* eye, float* target, const float* position) {
    DebugGetCameraWithManual(
        eye, target, position,
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraYaw)),
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraPitch)));
}

// Exact port of updateCameraDebugTarget (RETAIL GAMECORE 0x401E4C18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C64E0 -- the eye distance starts from the cell 0x4022E3B8; no checkUser override
// UPGRADED: mods -- updateCameraDebugTarget is hookable
inline void updateCameraDebugTarget(uint8_t* out_target, uint8_t* movement_vec, uint8_t* camera_obj, float* yaw,
                                    float* pitch) {
    AOM_MOD_HOOK(updateCameraDebugTarget, out_target, movement_vec, camera_obj, yaw, pitch);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // camera_obj is a PS2 32-bit handle zero-extended into a host pointer by the sole call site.
    const int32_t obj = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(camera_obj)));
    ::manager::LayoutClass* const layout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

    alignas(16) uint8_t dir[16];      // sp+0
    alignas(16) uint8_t nodePos[16];  // sp+16
    float pitchInput = 0.0f;
    float dist = debugCameraDistToLookAt();  // f21

    // +0x134 is a 4-byte pointer to the position, not the position itself.
    const uint32_t attach = layout->cameraTargetParams.addr;
    vec4f target;
    if (attach == 0) {
        target = load(ps2ptr<uint8_t>(layout->posPtr.addr));
    } else {
        const int32_t nodeId =
            ::manager::GetSkeletonFocusNodeDirect(ps2ptr<::manager::CameraTargetParams>(attach)->focusSkeleton);
        if (::manager::GAMEUTIL_get_node_posi_by_id(reinterpret_cast<float*>(nodePos), obj, nodeId) == 1)
            target = load(nodePos);
        else
            target = load(ps2ptr<uint8_t>(layout->posPtr.addr));
    }
    store(movement_vec, target);

    const ::manager::PadManagerChannel* const pad =
        ::manager::padManagerData();  // reloc NAME padManagerData, sect=0 import
    if ((pad->state.held & ::kernel::kIosPadL2) == 0)
        pitchInput = ps2_div(static_cast<float>(pad->state.rightStickY), 127.5f) - 1.0f;
    const float stickXRaw = ps2_div(static_cast<float>(pad->state.rightStickX), 127.5f) - 1.0f;
    float yawInput = -stickXRaw;

    const float len2 = yawInput * yawInput + pitchInput * pitchInput;
    if (len2 < 0x1.47ae1p-3f) {  // 0x3E23D708
        pitchInput = 0.0f;
        yawInput = 0.0f;
    } else {
        const float len = ps2_sqrt(len2);
        const float inv = ps2_div(1.0f, len);
        const float normY = pitchInput * inv;
        const float normX = yawInput * inv;
        if (1.0f < len) {
            yawInput = normX;
            pitchInput = normY;
        } else {
            // The magnitudes and thresholds come from the normalised pair, the values they shape
            // from the raw pair.
            float absX = normX;
            if (absX < 0.0f)
                absX = -absX;
            float absY = normY;
            if (absY < 0.0f)
                absY = -absY;
            const float threshY = absY * 0x1.999998p-2f;  // 0x3ECCCCCC
            const float threshX = absX * 0x1.999998p-2f;

            float shapedX = 0.0f;
            if (!((yawInput < 0.0f) ? (stickXRaw < threshX) : (yawInput < threshX))) {
                const float r = ps2_div(absX, absX - threshX);
                if (yawInput < 0.0f)
                    shapedX = -1.0f * ((-yawInput - threshX) * r);
                else
                    shapedX = 1.0f * ((yawInput - threshX) * r);
            }
            float shapedY = 0.0f;
            if (!((pitchInput < 0.0f) ? (-pitchInput < threshY) : (pitchInput < threshY))) {
                const float r = ps2_div(absY, absY - threshY);
                if (pitchInput < 0.0f)
                    shapedY = -1.0f * ((-pitchInput - threshY) * r);
                else
                    shapedY = 1.0f * ((pitchInput - threshY) * r);
            }
            yawInput = shapedX;
            pitchInput = shapedY;
        }
    }

    yawInput = (yawInput < 0.0f) ? yawInput * -yawInput : yawInput * yawInput;
    const float pitchCurve = (pitchInput < 0.0f) ? pitchInput * -pitchInput : pitchInput * pitchInput;

    // gcGlobalVar (0x40209000) + 0x170: the frame step.
    const float* const step = &gcGlobal()->systemDelta;
    yawInput = yawInput * 1.5f;
    pitchInput = pitchCurve * 1.5f;
    *yaw = *yaw + yawInput * *step;
    const float p = *pitch + pitchInput * *step;
    *pitch = p;
    constexpr float kPitchLimit = 0x1.8e1a42p+0f;  // 0x3FC70D21
    if (p < 0.0f) {
        if (p <= -kPitchLimit)
            *pitch = -kPitchLimit;
    } else if (kPitchLimit <= p) {
        *pitch = kPitchLimit;
    }

    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vec4f*>(dir), *yaw, *pitch);

    // No null test on the attachment here: a 0 reads page 0.
    const uint32_t attach2 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                                 reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(
                                     ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))))
                                 ->cameraTargetParams.addr;
    if (0.0f < ps2ptr<::manager::CameraTargetParams>(attach2)->cameraEyeDistance) {
        const uint32_t attach3 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                                     reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(
                                         ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))))
                                     ->cameraTargetParams.addr;
        dist = ps2ptr<::manager::CameraTargetParams>(attach3)->cameraEyeDistance;
    }

    const float scale = -dist;

    vec4f d = load(dir);
    d = vmulbc_xyz_x(d, qmtc2(scale));
    store(dir, d);
    store(out_target, vadd_xyz(load(movement_vec), load(dir)));
}

// Exact port of CAM_get_new_look_at_posi_from_camera_posi_and_rotXY (PREVIEW GAMECORE 0x401C1DD8).
// UPGRADED: mods -- CAM_get_new_look_at_posi_from_camera_posi_and_rotXY is hookable
//   UNRECOVERABLE: PS2 EABI GPR/FPR pools are independent; the interleaving of
//   float vs int args is a choice. This order matches update_camera_interpolation.h:351.
//
//   Algorithm:
//   1. Check if rotX/rotY are nearly zero (threshold 0x38d1b717 ~0.0001f)
//   2. If both ~0 and flag=1: copy *copySrc to *outPos, return 0
//   3. Build direction from Z unit vector rotated by rotY then rotX
//   4. Build lookAt basis via create_original_view_matrix (iosSetCameraMatrix)
//   5. Transform direction through transposed basis
//   6. Scale by distance, add to inPos, store to outPos
//   7. Return 1
//
//   Callees (reloc-confirmed via dump_xff_reloc.py GAMECORE.XFF 0x40100000 0x401c1dd8 0x401c2000):
//     0x40003860 GAMEUTIL_is_nearly_equal_zero (MANAGER import, twice)
//     0x401283d0 memset
//     0x4000d018 iosRotMatrixY (KERNEL)
//     0x4000c940 iosApplyRotMatrix (KERNEL, vector form, 3 times)
//     0x400ad650 iosRotMatrixAxis (MANAGER)
//     0x400dba68 create_original_view_matrix (-> KERNEL iosSetCameraMatrix 0x4000cb18)
//     0x4000c9c0 iosTransposeMatrix (KERNEL)
//   Data:
//     0x40033060 YUnitVector = (0,1,0,0)
//     0x40033080 ZeroPoint = (0,0,0,1)
// ---------------------------------------------------------------------------
inline int CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(float* outPos,              // a0
                                                               float rotX,                 // f12
                                                               float rotY,                 // f13
                                                               float distance,             // f14
                                                               int flag,                   // a1
                                                               const float* copySrc,       // a2
                                                               const float* inPos,         // a3
                                                               const float* directionVec)  // t0
{
    AOM_MOD_HOOK(CAM_get_new_look_at_posi_from_camera_posi_and_rotXY, outPos, rotX, rotY, distance, flag, copySrc,
                 inPos, directionVec);
    using namespace vu0;

    // 0x38d1b717 = ~0.0001f threshold for nearly-zero checks
    constexpr float EPSILON = 0x1.a36e2e0000000p-14;  // bit-exact 0x38d1b717

    // 401c1e38: GAMEUTIL_is_nearly_equal_zero(rotX, EPSILON) -> s2 = (result == 0)
    int isRotXNearlyZero = ::manager::GAMEUTIL_is_nearly_equal_zero(rotX, EPSILON);
    bool rotXZero = isRotXNearlyZero != 0;  // s2 = 0 if NOT nearly zero

    // 401c1e48: GAMEUTIL_is_nearly_equal_zero(rotY, EPSILON) -> s1 = (result == 0)
    int isRotYNearlyZero = ::manager::GAMEUTIL_is_nearly_equal_zero(rotY, EPSILON);
    bool rotYZero = isRotYNearlyZero != 0;  // s1 = 0 if NOT nearly zero

    // 401c1e50-401c1e6c: branch logic for early exit
    // If rotX IS nearly zero (s2 == 1) AND rotY IS nearly zero (s1 == 1) AND flag != 0:
    //   copy *copySrc to *outPos, return 0
    if (rotXZero && rotYZero && flag != 0) {
        // 401c1e68/401c1f6c: lq/sq quadword copy
        std::memcpy(outPos, copySrc, 16);
        return 0;
    }

    // 401c1e6c-401c1e8c: initialize direction to Z unit vector (0,0,1,0)
    alignas(16) float direction[4];
    std::memset(direction, 0, 16);
    direction[2] = 1.0f;  // 401c1e80-401c1e8c: lui 0x3f80 / mtc1 / swc1 at sp+104 (=direction[2])

    // 401c1e88-401c1ea8: if rotY not nearly zero, rotate direction by Y
    if (!rotYZero) {
        alignas(16) float rotMatrixY[16];
        ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMatrixY), rotY);
        // 401c1ea4: iosApplyRotMatrix(direction, rotMatrixY, direction)
        ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(direction),
                                    *reinterpret_cast<const ::kernel::Mat4*>(rotMatrixY),
                                    *reinterpret_cast<const ::kernel::Mat4*>(direction));
    }

    // 401c1eac-401c1ef0: if rotX not nearly zero, rotate direction around local X axis
    if (!rotXZero) {
        // 401c1eb4-401c1ed0: cross product YUnitVector x direction -> axis
        alignas(16) float axis[4];
        vec4f vf5 = load(::YUnitVector);
        vec4f vf6 = load(direction);
        // vopmula.xyz / vopmsub.xyz / vsub.w (w=0)
        vec4f vf7 = cross3(vf5, vf6);
        vf7.w = 0.0f;
        store(axis, vf7);

        // 401c1ed4-401c1ee0: iosRotMatrixAxis(rotMatrixX, rotX, 0) - MANAGER 0x400AD650
        alignas(16) float rotMatrixX[16];
        ::manager::iosRotMatrixAxis(rotMatrixX, axis, 0, rotX);

        // 401c1ee4-401c1ef0: iosApplyRotMatrix(direction, rotMatrixX, direction)
        ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(direction),
                                    *reinterpret_cast<const ::kernel::Mat4*>(rotMatrixX),
                                    *reinterpret_cast<const ::kernel::Mat4*>(direction));
    }

    // 401c1ef4-401c1f14: create_original_view_matrix(basisMatrix, ZeroPoint, directionVec, YUnitVector)
    // This is a trampoline to KERNEL iosSetCameraMatrix (0x4000CB18).
    alignas(16) float basisMatrix[16];
    ::kernel::iosSetCameraMatrix(basisMatrix, ::ZeroPoint, directionVec, ::YUnitVector);

    // 401c1f18-401c1f20: iosTransposeMatrix(basisMatrix, basisMatrix)
    ::kernel::iosTransposeMatrix(*reinterpret_cast<::kernel::Mat4*>(basisMatrix),
                                 *reinterpret_cast<const ::kernel::Mat4*>(basisMatrix));

    // 401c1f24-401c1f30: iosApplyRotMatrix(direction, basisMatrix, direction)
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(direction),
                                *reinterpret_cast<const ::kernel::Mat4*>(basisMatrix),
                                *reinterpret_cast<const ::kernel::Mat4*>(direction));

    // 401c1f34-401c1f58: scale direction by distance and add to inPos
    // vmulbc.xyz.x: scaled = direction * distance
    alignas(16) float scaled[4];
    vec4f dirVec = load(direction);
    vec4f distVec = qmtc2(distance);
    vec4f scaledVec = vmulbc_x(dirVec, distVec);
    store(scaled, scaledVec);

    // vadd.xyz: outPos = inPos + scaled
    vec4f inVec = load(inPos);
    vec4f scVec = load(scaled);
    vec4f outVec;
    outVec.x = inVec.x + scVec.x;
    outVec.y = inVec.y + scVec.y;
    outVec.z = inVec.z + scVec.z;
    outVec.w = inVec.w;  // w preserved from inPos
    store(outPos, outVec);

    return 1;
}

// Exact port of update_by_cam_and_look_at_posi_mode_common_camera_data (PREVIEW GAMECORE 0x401CD908):
// UPGRADED: mods -- update_by_cam_and_look_at_posi_mode_common_camera_data is hookable
inline void update_by_cam_and_look_at_posi_mode_common_camera_data(::gamecore::CameraData* param) {
    AOM_MOD_HOOK(update_by_cam_and_look_at_posi_mode_common_camera_data, param);
    using namespace vu0;

    float* posA = param->position;
    float* posB = param->lookAt;
    float* dirOut = param->direction;
    float* yawOut = &param->yaw;
    float* pitchOut = &param->pitch;
    float* distOut = &param->distance;

    // vf5 = posB; vf6 = posA; vf5.xyz = posB - posA
    vec4f vf5 = load(reinterpret_cast<uint8_t*>(posB));
    vec4f vf6 = load(reinterpret_cast<uint8_t*>(posA));
    vf5 = vmove_xyz(vf5, vsub(vf5, vf6));  // vsub.xyz
    store(reinterpret_cast<uint8_t*>(dirOut), vf5);

    // Compute length = sqrt(dot(direction, direction))
    // vmul.xyz vf7,vf7,vf7 (squared components)
    // vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z (dot product into W)
    float lenSq = ::vu0::dot3(vf5, vf5);
    // vsqrt Q,vf7w; vwaitq; cfc2 v0,vc22
    float length = ::vu0::vsqrt(lenSq);

    // Store length at param+0x38
    *distOut = length;

    // Scale = 1.0f / length (0x3f80_0000)
    float scale = ::vu0::ps2_div(1.0f, length);

    // Normalize direction: vf5.xyz *= scale
    // qmtc2 v0,vf6; vmulbc.xyz.x vf5,vf5,vf6
    vec4f dirVec = load(reinterpret_cast<uint8_t*>(dirOut));
    dirVec = vmulbc_xyz_x(dirVec, qmtc2(scale));
    // Store normalized direction
    store(reinterpret_cast<uint8_t*>(dirOut), dirVec);

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(yawOut, pitchOut, dirOut);
}

std::int32_t applyOffsetAndCheckProximity(float* outEye, float* outTarget, std::int32_t objId, const float* inputVec);

inline std::int32_t applyOffsetAndCheckProximity(float* outEye, float* outTarget, std::int32_t objId,
                                                 const float* inputVec);
// Exact port of doit_debug_camera (RETAIL GAMECORE 0x401E4120)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C5A20 -- a mode-7 manual camera from the target position; pi/2 is 0x3FC90FDA
// UPGRADED: mods -- doit_debug_camera is hookable
inline void doit_debug_camera(void* camWorkPtr) {
    AOM_MOD_HOOK(doit_debug_camera, camWorkPtr);
    using namespace vu0;

    char* camWork = reinterpret_cast<char*>(camWorkPtr);
    // GAMECORE .data (sect 5, base 0x40208DF0) + 0x1B00..0x1B70.
    float* const debugYaw = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraYaw));
    float* const debugPitch =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::debugCameraPitch));
    std::int32_t* const debugCamTargetFlag = &::debugCamTargetFlag();
    float* const debugCamEyeScratch = ::debugCamEyeScratch();
    float* const debugCamTargetScratch = ::debugCamTargetScratch();
    ::manager::GeometryPointer* const debugCamGeomScratch = ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
        static_cast<std::uint32_t>(cell::gamecore::debugCamGeomScratch));

    // 401c5a48/4c/50: s5 = get_camera_obj(camWork) (uint32_t; used as a pointer below).
    uint8_t* camObj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(::get_camera_obj(camWorkPtr)));

    // 401c5a54-64: sp+32 = YUnitVector (0,1,0,0), stored unconditionally up front.
    // (Always overwritten by CAM_get_camera_space_axisXY's outAxisY before use in
    // every reachable path below -- kept for disasm fidelity, not load-bearing.)
    alignas(16) float eyePos[4];                            // sp+0
    alignas(16) float targetPos[4];                         // sp+16
    alignas(16) float upVec[4] = {0.0f, 1.0f, 0.0f, 0.0f};  // sp+32 (YUnitVector seed)
    float rollAngle = 0.0f;  // rollAngle for CAM_get_camera_space_axisXY; 0.0 default, pi/2 for mode 6.

    const int32_t locked = ::manager::DEBUG_is_locking_debug_camera();

    // s4 = manager::get_camera_obj_layout_class(camObj) -- needed by every non-locked path.
    ::manager::LayoutClass* camLayoutClass =
        ::manager::get_camera_obj_layout_class(reinterpret_cast<::manager::CameraObj*>(camObj));

    if (locked == 1) {
        // 401c5a78-aac: eye = camera's current position; target = eye + camera direction.
        const uint8_t* posPtr = ::manager::get_camera_position(camObj);
        std::memcpy(eyePos, posPtr, 16);
        const uint8_t* dirPtr = ::manager::get_camera_direction(camObj);
        vec4f eyeV = load(eyePos);
        vec4f dirV = load(dirPtr);
        store(targetPos, vadd(eyeV, dirV));
    } else {
        {
            // 401c5ac0-d8: mode = get_cur_camera_mode(camWork); target = get_cur_camera_target(camWork).
            const int32_t mode = ::get_cur_camera_mode(camWork);
            const int32_t targetId = ::get_cur_camera_target(camWork);

            if (mode == 2 || mode == 6) {
                // ---- shared block (0x401c5af0): mouse-look debug movement ----
                const uint8_t* camPosField =
                    reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(camLayoutClass->posPtr.addr));
                DebugGetCameraWithManual(eyePos, targetPos, reinterpret_cast<const float*>(camPosField), debugYaw,
                                         debugPitch);
                if (mode == 6) {
                    // ---- mode 6 extra (0x401c5b20-34): roll the up-axis by pi/2 ----
                    rollAngle = 0x1.921fb4p+0f;  // 0x3FC90FDA, pi/2
                }
            } else {
                if (mode == 3) {
                    // ---- case 3 (0x401c5b40): mouse-look target tracking ----
                    updateCameraDebugTarget(
                        reinterpret_cast<uint8_t*>(eyePos), reinterpret_cast<uint8_t*>(targetPos),
                        reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(targetId))),
                        debugYaw, debugPitch);
                } else {
                    if (mode == 4) {
                        // ---- case 4 (0x401c5b78): pursue-cam, plus optional parent-collision transform ----
                        DebugGetCameraWithPursue2(eyePos, targetPos, targetId, debugYaw, debugPitch);
                        if (targetId == 0) {
                            *debugCamTargetFlag = 0;  // 0x401c5d50/58
                        } else {
                            ::manager::LayoutClass* const targetLayout = ::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetId)));
                            ::manager::LayoutClass* targetLayoutPtr = targetLayout;
                            std::int32_t flag = targetLayoutPtr->hasGeometryPointer;
                            if (flag != 0) {
                                std::memcpy(debugCamGeomScratch, &targetLayoutPtr->geometryPointer, 64);

                                alignas(16) float quatPos[8];  // sp+0x40..0x60 (quat[0..4), pos[4..8))
                                ::manager::GetGeometryPointerQuatPos(quatPos, debugCamGeomScratch);

                                alignas(16) float rotMat[16];  // sp+0x60..0xA0
                                {
                                    vec4f r0, r1, r2;
                                    quat_matrix_rows(load(quatPos), r0, r1, r2);
                                    store(rotMat + 0, r0);
                                    store(rotMat + 4, r1);
                                    store(rotMat + 8, r2);
                                    store(rotMat + 12, vmove_w(load(quatPos + 4), VF00));
                                }
                                {  // 401c5c64..401c5cd4: inverted in place
                                    vec4f negTrans = vmulbc_xyz_x(load(rotMat + 12), vsubbc_w(VF00, VF00));  // .x = -1
                                    negTrans.w = 0.0f;                                                       // vsub.w
                                    const vec4f row0 = load(rotMat + 0), row1 = load(rotMat + 4),
                                                row2 = load(rotMat + 8);
                                    const vec4f inv0 = {row0.x, row1.x, row2.x, VF00.x};  // pextlw/pextuw/pcpyld/pcpyud
                                    const vec4f inv1 = {row0.y, row1.y, row2.y, VF00.y};
                                    const vec4f inv2 = {row0.z, row1.z, row2.z, VF00.z};
                                    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negTrans);
                                    inv3.w = VF00.w;  // vsub.w + vadd.w vf0
                                    store(rotMat + 0, inv0);
                                    store(rotMat + 4, inv1);
                                    store(rotMat + 8, inv2);
                                    store(rotMat + 12, inv3);
                                }
                                store(debugCamEyeScratch,
                                      mat4_mul_vec4(load(rotMat), load(rotMat + 4), load(rotMat + 8), load(rotMat + 12),
                                                    load(debugCamEyeScratch)));
                                store(debugCamTargetScratch,
                                      mat4_mul_vec4(load(rotMat), load(rotMat + 4), load(rotMat + 8), load(rotMat + 12),
                                                    load(debugCamTargetScratch)));
                            }
                            // 401c5d38-48: reload + store the (possibly still-original) flag.
                            flag = targetLayoutPtr->hasGeometryPointer;
                            *debugCamTargetFlag = flag;
                        }
                    } else if (mode == 5) {
                        // ---- case 5 (0x401c5d68) ----
                        if (targetId == 0)
                            *debugCamTargetFlag = 0;  // 0x401c5d6c-70
                        if (*debugCamTargetFlag != 0) {
                            // 401c5d7c-e0c: rebuild the rotation matrix from whatever quat+pos is
                            // CURRENTLY in debugCamGeomScratch (persisted from a prior mode-4 frame --
                            // genuinely stale cross-frame global state, faithfully reproduced).
                            alignas(16) float quatPos2[8];
                            ::manager::GetGeometryPointerQuatPos(quatPos2, debugCamGeomScratch);
                            alignas(16) float rotMat2[16];
                            {
                                vec4f r0, r1, r2;
                                quat_matrix_rows(load(quatPos2), r0, r1, r2);
                                store(rotMat2 + 0, r0);
                                store(rotMat2 + 4, r1);
                                store(rotMat2 + 8, r2);
                                store(rotMat2 + 12, vmove_w(load(quatPos2 + 4), VF00));
                            }

                            // 401c5e10-2fc: transform debugCamEyeScratch/TargetScratch through rotMat2
                            // directly (NOT its inverse this time) into local sp+0x40 / s2(=upVec-slot-
                            // shared stack cell, mirrored here into targetPos for the common tail read).
                            alignas(16) float localEye[4];
                            store(localEye, mat4_mul_vec4(load(rotMat2), load(rotMat2 + 4), load(rotMat2 + 8),
                                                          load(rotMat2 + 12), load(debugCamEyeScratch)));
                            std::memcpy(eyePos, localEye, 16);
                            store(targetPos, mat4_mul_vec4(load(rotMat2), load(rotMat2 + 4), load(rotMat2 + 8),
                                                           load(rotMat2 + 12), load(debugCamTargetScratch)));
                        } else {
                            // 401c5e88-9c: the quadword at *(camLayoutClass+0x134) is copied to the FOURTH
                            // argument buffer -- `sq v0,64(sp)` with a3 = sp+64 -- not to the eye slot.
                            alignas(16) float offsetInput[4];
                            {
                                const uint8_t* camPosField = reinterpret_cast<const uint8_t*>(
                                    static_cast<std::uintptr_t>(camLayoutClass->posPtr.addr));
                                std::memcpy(offsetInput, camPosField, 16);
                            }

                            // 401c5ea0-ac.  a3 is READ before it is written: 401c6988 `lq v1,0(a3)`.
                            if (applyOffsetAndCheckProximity(eyePos, targetPos, targetId, offsetInput) != 0) {
                                {
                                    alignas(16) float quatPos3[8];
                                    ::manager::GetGeometryPointerQuatPos(quatPos3, debugCamGeomScratch);
                                    alignas(16) float rotMat3[16];
                                    {
                                        vec4f r0, r1, r2;
                                        quat_matrix_rows(load(quatPos3), r0, r1, r2);
                                        store(rotMat3 + 0, r0);
                                        store(rotMat3 + 4, r1);
                                        store(rotMat3 + 8, r2);
                                        store(rotMat3 + 12, vmove_w(load(quatPos3 + 4), VF00));
                                    }

                                    alignas(16) float eyeCopy[4], targetCopy[4];
                                    std::memcpy(eyeCopy, eyePos, 16);
                                    std::memcpy(targetCopy, targetPos, 16);
                                    store(eyePos, mat4_mul_vec4(load(rotMat3), load(rotMat3 + 4), load(rotMat3 + 8),
                                                                load(rotMat3 + 12), load(eyeCopy)));
                                    store(targetPos, mat4_mul_vec4(load(rotMat3), load(rotMat3 + 4), load(rotMat3 + 8),
                                                                   load(rotMat3 + 12), load(targetCopy)));
                                }
                            }
                        }
                    } else {
                        if (mode == 7) {
                            const float* camPosField = reinterpret_cast<const float*>(
                                static_cast<std::uintptr_t>(camLayoutClass->posPtr.addr));
                            debugCameraManualAtPosition(eyePos, targetPos, camPosField);
                        } else {
                            // UNRECOVERABLE: the real OS break-handler's effect on control flow can't be recovered
                            // from this disassembly; falling through (rather than aborting the host process) is the
                            // documented, deliberate choice here, since this path is provably dead in normal play.
                        }
                    }
                }
            }
        }
    }
    {
        // 401c6040-70: direction = normalize(target - eye).
        vec4f dir = vsub(load(targetPos), load(eyePos));
        float lenSq = dot3(dir, dir);
        float Q = vrsqrt(VF00.w, lenSq);
        dir.x *= Q;
        dir.y *= Q;
        dir.z *= Q;
        alignas(16) float dirBuf[4];
        store(dirBuf, dir);

        // 401c6074-84: up = CAM_get_camera_space_axisXY(outAxisX=null, &up, &dir, rollAngle).
        // f20 is 0.0f by default (declared at function scope above); mode 6 rewrote it to
        // pi/2 before jumping here.
        (void)::gamecore::CAM_get_camera_space_axisXY(nullptr, upVec, dirBuf, rollAngle);

        // 401c6088-a8: commit eye/direction/up to the real camera object.
        ::manager::set_camera_position(camObj, eyePos);
        ::manager::set_camera_direction(camObj, dirBuf);
        ::manager::set_camera_up_direction(camObj, upVec);
    }
}

}  // namespace gamecore
