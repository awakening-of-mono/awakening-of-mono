#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../motion/motion_ik_struct.h"
#include <cstdint>
#include <cstring>

namespace manager {

// Forward declarations for callees
void get_temp_parameter_motion_ik_base(uint8_t* out, ::manager::MotionIkBase* motionResPtr);
void GetOffsetPositionQuaternion(float* out, const float* pos, const float* offset, const float* quat);
int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out, const float* dir);
float GAMEUTIL_get_interp_yaw(float a, float b, float t);
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
void convert_from_quater_to_rotXYZ_motion_ik_base(float* rotXYZ, const float* quat, ::manager::MotionIkBase* nodeRef);

// Exact port of motionIkDirectionConstraint (RETAIL MANAGER 0x4023EE78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023ADC8 -- the limit constant is 0x3FC6D3F1 (preview 0x3FC6D3F0)
// UPGRADED: mods -- motionIkDirectionConstraint is hookable
inline void motionIkDirectionConstraint(uint8_t* outRotation, ::manager::MotionIkInterest* constraintParams,
                                        ::manager::MotionIkBase* motionResPtr, uint8_t* targetDirection,
                                        uint8_t* refQuaternion) {
    AOM_MOD_HOOK(motionIkDirectionConstraint, outRotation, constraintParams, motionResPtr, targetDirection,
                 refQuaternion);
    using namespace vu0;

    alignas(16) float dir0[4];
    alignas(16) float offsetPosition[4];
    alignas(16) float dir20[4];
    alignas(16) float quat30[4];
    alignas(16) float baseQuatConj[4];
    alignas(16) float baseQuat[4];
    alignas(16) float quat60[4];
    alignas(16) float aimQuat[4];
    alignas(16) float curAimQuat[4];
    alignas(16) float quat90[4];
    alignas(16) float axisQuatConj[4];
    alignas(16)::manager::MotionIkTempParameter tempParameter;
    float* const ikLimits = tempParameter.angleLimits;
    alignas(16) float curYAxis[4];
    float yaw130;
    float pitch134;
    float yaw138;
    float pitch13C;

    // === Extract IK base parameters from motion resource ===
    get_temp_parameter_motion_ik_base(reinterpret_cast<std::uint8_t*>(&tempParameter), motionResPtr);

    // === Compute offset position with quaternion rotation ===
    GetOffsetPositionQuaternion(offsetPosition,          // out
                                tempParameter.position,  // pos (192)
                                tempParameter.offset,    // offset (208)
                                tempParameter.quat       // quat
    );

    // === Normalize direction vector (target - computed position) ===
    vec4f vf5 = load(targetDirection);
    vec4f vf6 = load(offsetPosition);
    vf5.x -= vf6.x;
    vf5.y -= vf6.y;
    vf5.z -= vf6.z;  // vsub.xyz
    store(dir20, vf5);

    vf5 = load(dir20);
    float lenSq = vf5.x * vf5.x + vf5.y * vf5.y + vf5.z * vf5.z;
    float invLen = vrsqrt(1.0f, lenSq);
    vf5.x *= invLen;
    vf5.y *= invLen;
    vf5.z *= invLen;
    store(dir20, vf5);

    // === Negate base quaternion (sp+176 -> sp+80 -> sp+64) ===
    std::memcpy(baseQuat, tempParameter.quat, 16);  // lq/sq quadword move
    vec4f vf11 = load(baseQuat);
    float negOne = -1.0f;
    vf11.x *= negOne;
    vf11.y *= negOne;
    vf11.z *= negOne;
    store(baseQuatConj, vf11);

    // === Compute quaternion from axis directions ===
    // canonical: GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir)
    ::kernel::GetQuaternionByAxisDirZY(quat60,
                                       tempParameter.zDir,  // 224
                                       tempParameter.yDir   // 240
    );

    // === Quaternion multiply #1: (sp+96) * (sp+80) -> (sp+128), 4008aec8 ===
    vf11 = load(baseQuat);
    vec4f vf12 = load(quat60);
    vec4f vf13 = vu0::quat_mul(vf12, vf11);
    store(curAimQuat, vf13);

    // === Convert quaternion to rotation vector (sp+128 -> sp+0) ===
    vec4f vf4 = load(curAimQuat);
    vec4f vf5sq = vmul(vf4, vf4);
    vec4f vf6r = vmr32(vf4);
    vec4f vf7r = vmul(vf6r, vf4);
    vf6r = vmr32(vf6r);
    vec4f vf8r = vmul(vf6r, vf4);

    vec4f vf6out;
    vf6out.z = -vf5sq.x - vf5sq.y;
    vf6out.y = vf7r.y + vf7r.w;
    vf6out.x = vf8r.x - vf8r.y;
    vf6out.w = 0.0f;
    vf6out.x *= 2.0f;
    vf6out.y *= 2.0f;
    vf6out.z *= 2.0f;
    vf6out.z += 1.0f;
    store(dir0, vf6out);

    // === Extract yaw/pitch from rotation vectors ===
    float f21 = 0.0f;
    GAMEUTIL_get_yaw_pitch_by_direction(&yaw130, &pitch134, dir0);

    GAMEUTIL_get_yaw_pitch_by_direction(&yaw138, &pitch13C, dir20);

    // === Absolute value of pitch ===
    float f12 = pitch13C;
    if (f12 < f21) {
        f12 = -f12;
    }

    // === Compute interpolation factor ===
    float f14 = 0x1.8da7e2p+0f;  // 0x3FC6D3F1 (4023effc/f000)
    float f13 = ikLimits[0];
    float distRatio = GAMEUTIL_get_dist_ratio(f12, f13, f14);

    // === Interpolate yaw angles ===
    f12 = yaw130;
    f14 = 1.0f - distRatio;
    f13 = yaw138;

    float interpYaw = GAMEUTIL_get_interp_yaw(f12, f13, f14);
    yaw138 = interpYaw;

    float moveRadi = GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(f12, interpYaw);

    // === Apply yaw constraints (0x4008AF88..0x4008B00C) ===
    // Every arm that reaches the clamp at 0x4008AFF4 loads f0 = sp[0x104] in a delay slot first.
    uint32_t constraintFlag = static_cast<uint32_t>(constraintParams->springResetPending);
    float clampedMove = moveRadi;
    bool clampYaw = true;
    if (constraintFlag == 0) {
        const float yawLimit = ikLimits[3];
        const bool over = (clampedMove < f21) ? (yawLimit < -clampedMove) : (yawLimit < clampedMove);
        if (over) {
            const float scale = constraintParams->lastMoveYaw;
            if (clampedMove * scale < 0.0f) {
                clampedMove = (0.0f <= scale) ? ikLimits[1] : ikLimits[2];
                clampYaw = false;
            }
        }
    }
    if (clampYaw) {
        const float maxYaw = ikLimits[1];
        if (maxYaw < clampedMove) {
            clampedMove = maxYaw;
        }
        const float minYaw = ikLimits[2];
        if (clampedMove < minYaw) {
            clampedMove = minYaw;
        }
    }

    f12 = yaw130;
    yaw138 = GAMEUTIL_increase_yaw(f12, clampedMove, nullptr);

    // === Apply pitch constraints (0x4008B020..0x4008B078) ===
    f13 = pitch13C;
    const float pitchLimit = ikLimits[4];
    const bool pitchOver = (f13 < 0.0f) ? (pitchLimit < -f13) : (pitchLimit < f13);
    if (pitchOver) {
        f13 = (0.0f <= f13) ? pitchLimit : -pitchLimit;
        pitch13C = f13;
    }

    // === Convert constrained yaw/pitch back to direction ===
    f12 = yaw138;
    GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(dir20), f12, f13);

    // === Store constraint parameter ===
    constraintParams->lastMoveYaw = clampedMove;

    ::kernel::GetQuaternionByAxisDirZY(quat90, dir20, ::YUnitVector);

    // === Quaternion multiply #2: (sp+144) * (sp+64) -> (sp+112), 4008b0cc ===
    vf11 = load(baseQuatConj);
    vf12 = load(quat90);
    vf13 = vu0::quat_mul(vf12, vf11);
    store(aimQuat, vf13);

    // === Negate sp+96, store to sp+160 ===
    vf11 = load(quat60);
    vf11.x *= negOne;
    vf11.y *= negOne;
    vf11.z *= negOne;
    store(axisQuatConj, vf11);

    // === Quaternion multiply #3: (sp+160) * (sp+112) -> (sp+48), 4008b118 ===
    vf11 = load(aimQuat);
    vf12 = load(axisQuatConj);
    vf13 = vu0::quat_mul(vf12, vf11);
    store(quat30, vf13);

    // === Convert final quaternion to rotation XYZ ===
    convert_from_quater_to_rotXYZ_motion_ik_base(reinterpret_cast<float*>(outRotation), quat30, motionResPtr);

    // === Optional blending based on angle threshold ===
    f14 = 0x1.8da7e2p+0f;  // 0x3FC6D3F1 (4023f1e8/f1ec)
    const float blendLimit = ikLimits[5];

    if (blendLimit < f14) {
        // Convert sp+128 quaternion to different rotation vector
        vf4 = load(curAimQuat);
        vf5sq = vmul(vf4, vf4);
        vf6r = vmr32(vf4);
        vf7r = vmul(vf6r, vf4);

        vec4f vf6alt;
        vf6alt.z = vf7r.y - vf7r.w;
        vf6alt.y = -vf5sq.x - vf5sq.z;
        vf6alt.x = vf7r.x + vf7r.z;
        vf6alt.w = 0.0f;
        vf6alt.x *= 2.0f;
        vf6alt.y *= 2.0f;
        vf6alt.z *= 2.0f;
        vf6alt.y += 1.0f;
        store(curYAxis, vf6alt);

        // Dot product with reference vector -- 0x4008b194 `lqc2 vf6,0(s1)`, the SECOND
        // consumer of the YUnitVector pointer staged at 0x4008b094 above.
        vec4f vf5vec = load(curYAxis);
        vec4f vf6ref = load(::YUnitVector);
        float dotProduct = vf5vec.x * vf6ref.x + vf5vec.y * vf6ref.y + vf5vec.z * vf6ref.z;

        // Get angle from dot product
        float angle = ::kernel::iosGetACosfExact(dotProduct);

        // Compute blend factor
        f13 = ikLimits[5];
        float blendFactor = GAMEUTIL_get_dist_ratio(angle, f13, f14);

        // Interpolate between output and reference quaternion
        float outWeight = 1.0f - blendFactor;
        float refWeight = blendFactor;

        vec4f outQuat = load(outRotation);
        vec4f refQuat = load(refQuaternion);

        vec4f blended;
        blended.x = outQuat.x * outWeight + refQuat.x * refWeight;
        blended.y = outQuat.y * outWeight + refQuat.y * refWeight;
        blended.z = outQuat.z * outWeight + refQuat.z * refWeight;
        // w unchanged
        store(outRotation, blended);
    }
}

}  // namespace manager
