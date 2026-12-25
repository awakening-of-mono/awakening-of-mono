#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/kernel.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../kernel/math/ios_math_constants.h"  // IdentityQuaternion and other unit vectors

namespace gamecore {

// Exact port of adjustAngleForLimit (PREVIEW GAMECORE 0x401EDED8):
// UPGRADED: mods -- adjustAngleForLimit is hookable
inline float adjustAngleForLimit(float angle, float limit) {
    AOM_MOD_HOOK(adjustAngleForLimit, angle, limit);
    if (angle <= limit && -limit <= angle) {
        return angle;
    }
    return (angle > limit) ? limit : -limit;
}

// Exact port of adjustAnglePI (PREVIEW GAMECORE 0x401EE5F0)
// a leaf; no prologue; ends 0x401ee680 jr ra
// UPGRADED: mods -- adjustAnglePI is hookable
inline float adjustAnglePI(float angle) {
    AOM_MOD_HOOK(adjustAnglePI, angle);
    constexpr float TWO_PI = 6.283185f;  // 2π from decompilation
    constexpr float PI = 3.1415925f;     // π from decompilation

    // First pass: wrap to [-2π, 2π]
    if (angle > TWO_PI) {
        angle -= TWO_PI;
    } else if (angle < -TWO_PI) {
        angle += TWO_PI;
    }

    // Second pass: wrap to [-π, π]
    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }

    return angle;
}

// Exact port of GetAdjustQuaternion (PREVIEW GAMECORE 0x401EE688):
// UPGRADED: mods -- GetAdjustQuaternion is hookable
inline void GetAdjustQuaternion(float newAngle, float* out, const float* q) {
    AOM_MOD_HOOK(GetAdjustQuaternion, newAngle, out, q);
    float fullAngle = kernel::iosGetACosfExact(q[3]) * 2.0f;
    if (fullAngle < 0.0f) {
        newAngle = -newAngle;
    }
    float sc[4];                                 // the callee's 16-byte scratch quadword
    kernel::iosGetSinCosf(sc, newAngle * 0.5f);  // { cos, sin, 0, 0 }
    const float sinH = sc[1];
    const float cosH = sc[0];
    // 0x401ee6ec..0x401ee730: vrsqrt normalise (vmulq.xyz), vmulbc.xyz.x by sin, w = cos. No guard.
    const ::vu0::vec4f a = ::vu0::load(q);
    ::vu0::store(out, ::vu0::vmove_xyz(a, ::vu0::vmulq(a, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot3(a, a)))));
    ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(sinH)));
    out[3] = cosH;
}

// Exact port of GetScaleQuaternion (PREVIEW GAMECORE 0x401EE748)
// UPGRADED: mods -- GetScaleQuaternion is hookable
inline void GetScaleQuaternion(float scale, float* out, const float* q) {
    AOM_MOD_HOOK(GetScaleQuaternion, scale, out, q);
    float fullAngle = kernel::iosGetACosfExact(q[3]) * 2.0f;
    float sc[4];                                          // 16-byte scratch quadword
    kernel::iosGetSinCosf(sc, scale * fullAngle * 0.5f);  // { cos, sin, 0, 0 }
    const float sinH = sc[1];
    const float cosH = sc[0];
    const ::vu0::vec4f a = ::vu0::load(q);
    // 401ee7a0 vrsqrt, 401ee7a8 vmulq.xyz
    ::vu0::store(out, ::vu0::vmove_xyz(a, ::vu0::vmulq(a, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot3(a, a)))));
    ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(sinH)));  // 401ee7c0 vmulbc.xyz.x
    out[3] = cosH;                                                                 // 401ee7d0 swc1 f1,12(s0)
}

// Exact port of analyzeMotionProperty2XZ (PREVIEW GAMECORE 0x401EDBF8):
// UPGRADED: mods -- analyzeMotionProperty2XZ is hookable
inline void analyzeMotionProperty2XZ(uint8_t* charaObj, uint8_t* motionKind,
                                     float* out_magnitude,  // s1 - output velocity magnitude
                                     float* out_ratio,      // s2 - output some ratio
                                     float* out_angle,      // s3 - output direction angle in XZ plane
                                     float playbackRate, float startFrame, float endFrame) {
    AOM_MOD_HOOK(analyzeMotionProperty2XZ, charaObj, motionKind, out_magnitude, out_ratio, out_angle, playbackRate,
                 startFrame, endFrame);
    using namespace vu0;

    // Stack frame: 128 bytes
    vec4f sp_vec;    // sp+0
    vec4f sp16_vec;  // sp+16
    vec4f sp32_vec;  // sp+32

    // Convert field at s0+0x5C from int to float and multiply
    float val_5c = static_cast<float>(reinterpret_cast<::manager::MotionKind*>(motionKind)->frameRate);
    float f22_scaled = val_5c * playbackRate;
    float f13_adjusted = endFrame;
    float f12_adjusted = startFrame;

    ::manager::PredictMotionGeometryPotentialWithScaleElem(reinterpret_cast<uint8_t*>(&sp32_vec),
                                                           reinterpret_cast<uint8_t*>(&sp_vec), charaObj, motionKind,
                                                           f12_adjusted,   // -> callee f12  (startFrame)
                                                           f13_adjusted);  // -> callee f13  (endFrame)

    // If out_magnitude requested: compute length of sp_vec
    if (out_magnitude != nullptr) {
        // (2) 401edc6c `sw zero,4(sp)` zeroes offset +4, i.e. the Y lane -- NOT +12/.w.
        sp_vec.y = 0.0f;

        vec4f vf7 = sp_vec;
        vf7 = vmul(vf7, vf7);
        float len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);
        float len = ::vu0::vsqrt(len_sq);

        *out_magnitude = len;
    }

    // If out_ratio requested: compute ratio
    if (out_ratio != nullptr) {
        float denom = ::manager::GetMotionStretchRatio(static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(motionKind + offsetof(::manager::MotionKind, resource50))));

        // Compute: (f20 - f21) / denom / f22
        float diff = endFrame - startFrame;
        float ratio = ::vu0::ps2_div(::vu0::ps2_div(diff, denom), f22_scaled);

        *out_ratio = ratio;
    }

    // If out_angle requested: compute angle in XZ plane
    if (out_angle != nullptr) {
        ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(&sp16_vec), reinterpret_cast<const float*>(&sp32_vec));

        // (2) 401edcdc `sw zero,20(sp)` = (sp+16) + 4, i.e. the Y lane of sp16 -- NOT .w.
        sp16_vec.y = 0.0f;

        // VU0: normalize sp16_vec
        vec4f vf5 = sp16_vec;
        vec4f vf7 = vmul(vf5, vf5);
        float len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);
        float inv_len = ::vu0::vrsqrt(1.0f, len_sq);
        vf5 = vmove_xyz(vf5, vmulq(vf5, inv_len));
        sp16_vec = vf5;

        float angle = kernel::iosGetATan2fExact(sp16_vec.x, sp16_vec.z);
        *out_angle = -angle;
    }
}

// Exact port of chkMoveAngle (RETAIL GAMECORE 0x4020CDE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED718 -- the epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- chkMoveAngle is hookable
inline int chkMoveAngle(float stepAngle, float remainAngle) {
    AOM_MOD_HOOK(chkMoveAngle, stepAngle, remainAngle);
    bool canMove = true;
    if (((0x1.1df46ap-6f < std::abs(::vu0::ps2_fadd(stepAngle, remainAngle))) &&
         (((0.0f <= remainAngle && (0.0f <= stepAngle)) ||
           ((canMove = false, remainAngle <= 0.0f && (stepAngle <= 0.0f)))))) &&
        (canMove = true, std::abs(stepAngle) < std::abs(remainAngle))) {
        canMove = false;
    }
    return canMove;
}

// Exact port of chkMoveAngle2 (RETAIL GAMECORE 0x4020CE60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED790 -- the epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- chkMoveAngle2 is hookable
inline bool chkMoveAngle2(float stepAngle, float remainAngle) {
    AOM_MOD_HOOK(chkMoveAngle2, stepAngle, remainAngle);
    return std::abs(::vu0::ps2_fadd(stepAngle, remainAngle)) <= 0x1.1df46ap-6f;
}

int chkLeftPointForLineXZ(const uint8_t* point, const uint8_t* lineStart, const uint8_t* lineEnd);

// Exact port of chkLeftPointForLineXZ (PREVIEW GAMECORE 0x401EDD48):
// UPGRADED: mods -- chkLeftPointForLineXZ is hookable
inline int chkLeftPointForLineXZ(const uint8_t* point, const uint8_t* lineStart, const uint8_t* lineEnd) {
    AOM_MOD_HOOK(chkLeftPointForLineXZ, point, lineStart, lineEnd);
    using namespace vu0;

    // Stack storage for intermediate vectors
    vec4f stackVecs[3];

    // Load input vectors and clear Y components (XZ plane operation)
    stackVecs[0] = load(point);
    stackVecs[1] = load(lineStart);
    stackVecs[2] = load(lineEnd);

    // Zero out Y components (force to XZ plane)
    // sw zero,4(sp); sw zero,20(sp); sw zero,36(sp)
    stackVecs[0].y = 0.0f;
    stackVecs[1].y = 0.0f;
    stackVecs[2].y = 0.0f;

    // Normalize lineDir (lineEnd - lineStart projected to XZ, normalized)
    vec4f lineDir = stackVecs[2];  // Start with lineEnd copy

    // vmul vf7,vf5,vf5; vmulabc.x+vmaddabc.y+vmaddbc.z (dot self)
    vec4f vf7 = vmul(lineDir, lineDir);
    float lenSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);

    float invLen = ::vu0::vrsqrt(::vu0::VF00.w, lenSq);
    lineDir = ::vu0::vmove_xyz(lineDir, ::vu0::vmulq(lineDir, invLen));
    // .w is NOT scaled: 0x401edd90 is vmulq.XYZ (dest mask xyz only).
    stackVecs[2] = lineDir;  // Store normalized

    // Compute difference: point - lineStart
    vec4f pointVec = stackVecs[0];
    vec4f startVec = stackVecs[1];
    vec4f diffVec = vsub(pointVec, startVec);

    // Normalize difference vector
    // vmul vf7,vf5,vf5; [dot product]; vrsqrt; vmulq
    vf7 = vmul(diffVec, diffVec);
    lenSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);
    invLen = ::vu0::vrsqrt(::vu0::VF00.w, lenSq);
    diffVec = ::vu0::vmove_xyz(diffVec, ::vu0::vmulq(diffVec, invLen));
    // .w is NOT scaled: 0x401eddcc is vmulq.XYZ (dest mask xyz only).

    // 2D cross product in XZ plane: (lineDir.x * diff.z) - (lineDir.z * diff.x)
    float lineDirX = stackVecs[2].x;
    float lineDirZ = stackVecs[2].z;
    float diffX = diffVec.x;
    float diffZ = diffVec.z;

    float cross = (lineDirX * diffZ) - (lineDirZ * diffX);

    return (0.0f <= cross) ? 1 : 0;
}

// Exact port of getTurnAndPitchFromDir (PREVIEW GAMECORE 0x401EDF00):
// UPGRADED: mods -- getTurnAndPitchFromDir is hookable
void getTurnAndPitchFromDir(const float* dir, float* outTurn, float* outPitch) {
    AOM_MOD_HOOK(getTurnAndPitchFromDir, dir, outTurn, outPitch);
    using namespace vu0;

    // Stack buffer for normalized direction
    float stackDir[4];

    // Step 1: Copy direction and zero Y component (line 401edf1c-401edf28)
    vec4f vf_dir = load(dir);  // 7a020000  lq v0,0(s0)
    store(stackDir, vf_dir);   // 7fa20000  sq v0,0(sp)
    stackDir[1] = 0.0f;        // afa00004  sw zero,4(sp)

    // Step 2: Normalize direction (lines 401edf2c-401edf4c)
    vec4f vf5 = load(stackDir);  // dba50000  lqc2 vf5,0(sp)
    vec4f vf7 = vmul(vf5, vf5);  // 4bc529ea  vmul vf7,vf5,vf5

    // Dot product via vmulabc/vmaddabc/vmaddbc chain
    vec4f acc = vmulabc_x(VF00, vf7);  // 4a2701bc  vmulabc.x ACC,vf0,vf7
    acc = vmaddabc_y(acc, VF00, vf7);  // 4a2700bd  vmaddabc.y ACC,vf0,vf7
    vf7 = vmaddbc_z(acc, VF00, vf7);   // 4a2701ca  vmaddbc.z vf7,vf0,vf7

    float Q = vrsqrt(VF00.w, vf7.w);  // 4be703be  vrsqrt Q,vf0w,vf7w
    // vwaitq (implicit in scalar C++)
    vf5 = vmulq(vf5, Q);   // 4bc0295c  vmulq vf5,vf5,Q
    store(stackDir, vf5);  // fba50000  sqc2 vf5,0(sp)

    // Step 3: Compute turn angle via atan2(x, z) (lines 401edf50-401edf5c)
    float f12_x = stackDir[0];  // c7ac0000  lwc1 f12,0(sp)
    float f13_z = stackDir[2];  // c7ad0008  lwc1 f13,8(sp)

    *outTurn = kernel::iosGetATan2fExact(f12_x, f13_z);  // 0c004520  jal 0x00011480

    // Step 4: Dot product between original and normalized (lines 401edf60-401edf7c)
    vec4f vf5_orig = load(dir);            // da050000  lqc2 vf5,0(s0)
    vec4f vf6_norm = load(stackDir);       // dba60000  lqc2 vf6,0(sp)
    vec4f vf7_one = vaddbc_w(VF00, VF00);  // 4b0001c3  vaddbc.w vf7,vf0,vf0

    vec4f vf6_prod = vmul(vf5_orig, vf6_norm);     // 4bc629aa  vmul vf6,vf5,vf6
    acc = vaddbc_x(VF00, vf6_prod);                // 4b06003c  vaddabc.x ACC,vf0,vf6
    acc = vmaddabc_y(acc, vf7_one, vf6_prod);      // 4b0638bd  vmaddabc.y ACC,vf7,vf6
    vf6_prod = vmaddbc_z(acc, vf7_one, vf6_prod);  // 4b06398a  vmaddbc.z vf6,vf7,vf6

    float dotResult = qmfc2_x(vf6_prod);  // 48223000  qmfc2 v0,vf6
                                          // 44826000  mtc1 v0,f12

    float f2_pitch = kernel::iosGetACosfExact(dotResult);

    *outPitch = f2_pitch;  // e6420000  swc1 f2,0(s2)

    // Step 6: Negate pitch when original dir.y >= 0 (lines 401edf98-401edfac).
    // 46000836 c.ole.s f1,f0 -> flag = (0.0f <= dir.y); 45000003 bc1f skips the negate
    // when the flag is FALSE (dir.y < 0), so the negate runs on 0.0f <= dir.y.
    float f0_dirY = dir[1];     // c6000004  lwc1 f0,4(s0)
    if (0.0f <= f0_dirY) {      // 46000836  c.ole.s f1,f0 / 45000003 bc1f
        *outPitch = -f2_pitch;  // 46001007  neg.s f0,f2,f0
    }
}

// Exact port of adjustQuaternionYXZForLimit (RETAIL GAMECORE 0x4020D860)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EE190 -- the result is built with GetQuaternionByEulerYXZExact
// UPGRADED: mods -- adjustQuaternionYXZForLimit is hookable
// UNRECOVERABLE: the interleaving of the 2 GPR and 2 FP arguments (independent EABI pools).
// CHOICE: pointers first, as the sibling adjustQuaternionYXZForLimit2 and the one call site
// (nico_attackIK_waist) spell it. Within the GPR pool it is not a choice: 0x401EE198
// `daddu s1,a0,zero` and 0x401EE1B8 `lqc2 vf4,0(a1)` make a0 the output and a1 the input.
inline void adjustQuaternionYXZForLimit(float* outQuat, const float* quat, float limitY, float limitX) {
    AOM_MOD_HOOK(adjustQuaternionYXZForLimit, outQuat, quat, limitY, limitX);
    // 0x401ee1b8..0x401ee1ec: the quaternion's Z axis (the vmr32 sequence), then a y-zeroed copy normalised.
    float dirZ[4];
    ::vu0::store(dirZ, ::vu0::quat_axis_z(::vu0::load(quat)));
    float dirXZ[4] = {dirZ[0], 0.0f, dirZ[2], dirZ[3]};  // sq copy + sw zero,20(sp)
    {
        const ::vu0::vec4f v = ::vu0::load(dirXZ);
        ::vu0::store(dirXZ, ::vu0::vmove_xyz(v, ::vu0::vmulq(v, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot3(v, v)))));
    }
    const float yaw = kernel::iosGetATan2fExact(dirXZ[0], dirXZ[2]);                             // f20
    float pitch = kernel::iosGetACosfExact(::vu0::dot3(::vu0::load(dirZ), ::vu0::load(dirXZ)));  // f2
    if (0.0f <= dirZ[1]) {
        pitch = -pitch;
    }  // c.ole.s / bc1f

    float yawC = limitY;    // f13 default (clamp high)
    if (!(limitY < yaw)) {  // c.olt.s f21,f20 / bc1t
        yawC = -limitY;
        if (!(yaw < -limitY)) {
            yawC = yaw;
        }  // bc1fl delay (taken-only)
    }
    float pitchC = limitX;  // f12 default
    if (!(limitX < pitch)) {
        pitchC = -limitX;
        if (!(pitch < -limitX)) {
            pitchC = pitch;
        }
    }
    kernel::GetQuaternionByEulerYXZExact(outQuat, pitchC, yawC, 0.0f);  // 4020d99c, f12/f13/f14
}

extern "C" {
// Exact port of adjustQuaternionYXZForLimit2 (RETAIL GAMECORE 0x4020DB28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EE458 -- the result is built with GetQuaternionByEulerYXZExact
// UPGRADED: mods -- adjustQuaternionYXZForLimit2 is hookable
void adjustQuaternionYXZForLimit2(float* outQuat, const float* inQuat, float limitY_neg, float limitY_pos,
                                  float limitX_neg, float limitX_pos) {
    AOM_MOD_HOOK(adjustQuaternionYXZForLimit2, outQuat, inQuat, limitY_neg, limitY_pos, limitX_neg, limitX_pos);
    using namespace vu0;

    // Step 1: Extract Y-axis direction from quaternion
    // Load quaternion and perform complex VU0 extraction
    vec4f vf4 = load(inQuat);
    vec4f vf5 = vmul(vf4, vf4);
    vec4f vf6 = vmr32(vf4);
    vec4f vf7 = vmul(vf6, vf4);
    vf6 = vmr32(vf6);
    vec4f vf8 = vmul(vf6, vf4);

    // Per-lane rotated Z-axis builder (dest lane first; vf0={0,0,0,1}):
    //   vf6 = (2(zx-wy), 2(zy+wx), 1-2x^2-2y^2, 0)
    vf6.z = VF00.z - vf5.x;   // 4a450184  vsubbc.z.x vf6,vf0,vf5
    vf6.z = vf6.z - vf5.y;    // 4a453185  vsubbc.z.y vf6,vf6,vf5
    vf6.y = vf7.y + vf7.w;    // 4a873983  vaddbc.y.w vf6,vf7,vf7
    vf6.x = vf8.x - vf8.y;    // 4b084185  vsubbc.x.y vf6,vf8,vf8
    vf6.w = VF00.w - VF00.w;  // 4a2001ac  vsub.w   vf6,vf0,vf0
    vf5.w = VF00.w + VF00.w;  // 4a200168  vadd.w   vf5,vf0,vf0
    vf6.x = vf6.x * vf5.w;    // 4bc5319b  vmulbc.xyz.w vf6,vf6,vf5 (xyz masked, w preserved)
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;  // 4a403183  vaddbc.z.w vf6,vf6,vf0

    // Store Y direction vector to stack
    float dirVec[4];
    store(dirVec, vf6);  // fba60000  sqc2 vf6,0(sp)

    // Step 2: Normalize the direction vector in XZ plane
    float normDir[4];
    std::memcpy(normDir, dirVec, 16);  // 7fa20010  sq v0,16(sp)
    normDir[1] = 0.0f;                 // afa00014  sw zero,20(sp): zero Y component

    vf5 = load(normDir);   // da050000  lqc2 vf5,0(s0)
    vf7 = vmul(vf5, vf5);  // 4bc529ea  vmul vf7,vf5,vf5

    // Dot product for length
    vec4f ACC = vmulabc_x(VF00, vf7);  // 4a2701bc  vmulabc.x ACC,vf0,vf7
    ACC = vmaddabc_y(ACC, VF00, vf7);  // 4a2700bd  vmaddabc.y ACC,vf0,vf7
    vf7 = vmaddbc_z(ACC, VF00, vf7);   // 4a2701ca  vmaddbc.z vf7,vf0,vf7

    // vrsqrt + vmulq = normalize
    float Q = vrsqrt(1.0f, vf7.w);  // 4be703be  vrsqrt Q,vf0w,vf7w
    vf5 = vmulq(vf5, Q);            // 4bc0295c  vmulq vf5,vf5,Q
    store(normDir, vf5);            // fa050000  sqc2 vf5,0(s0)

    // Step 3: Compute atan2 angle from normalized direction
    float angleY = kernel::iosGetATan2fExact(normDir[0], normDir[2]);  // f12 16(sp), f13 24(sp)

    // Step 4: Dot product for pitch angle
    vec4f vf5_orig = load(dirVec);          // dba50000  lqc2 vf5,0(sp)
    vec4f vf6_norm = load(normDir);         // da060000  lqc2 vf6,0(s0)
    vec4f vf7_ones = vaddbc_w(VF00, VF00);  // 4b0001c3  vaddbc.w vf7,vf0,vf0

    vf6 = vmul(vf5_orig, vf6_norm);        // 4bc629aa  vmul vf6,vf5,vf6
    ACC = vaddbc_x(VF00, vf6);             // 4b06003c  vaddabc.x ACC,vf0,vf6
    ACC = vmaddabc_y(ACC, vf7_ones, vf6);  // 4b0638bd  vmaddabc.y ACC,vf7,vf6
    vf6 = vmaddbc_z(ACC, vf7_ones, vf6);   // 4b06398a  vmaddbc.z vf6,vf7,vf6

    float dotForAcos = qmfc2_x(vf6);
    float angleX = kernel::iosGetACosfExact(dotForAcos);  // reloc-named

    if (0.0f <= dirVec[1]) {
        angleX = -angleX;  // neg.s f12,f12
    }

    // Complex clamping for angleY
    float finalY = angleY;
    float absLimitY_pos = std::abs(limitY_pos);
    float absLimitY_neg = std::abs(limitY_neg);

    if (0.0f <= angleY) {  // c.ole.s f1(=0),f20
        if (absLimitY_neg < angleY) {
            finalY = absLimitY_neg;
        }
    } else {
        // Check against positive limit (negated)
        float negAbsPos = -absLimitY_pos;
        if (angleY < negAbsPos) {
            finalY = negAbsPos;
        }
    }

    // Complex clamping for angleX
    float finalX = angleX;
    float absLimitX_pos = std::abs(limitX_pos);
    float absLimitX_neg = std::abs(limitX_neg);

    if (angleX >= 0.0f) {
        // Check against negative limit
        if (absLimitX_neg < angleX) {
            finalX = absLimitX_neg;
        }
    } else {
        // Check against positive limit (negated)
        float negAbsPos = -absLimitX_pos;
        if (angleX < negAbsPos) {
            finalX = negAbsPos;
        }
    }

    // Step 6: Build output quaternion with clamped angles
    float finalZ = 0.0f;  // mtc1 zero,f14
    // (delay) mov.s f13,f20: f12 = finalX, f13 = finalY, f14 = 0.
    kernel::GetQuaternionByEulerYXZExact(outQuat, finalX, finalY, finalZ);
}
}

// Exact port of calcMoveQuaternion (PREVIEW GAMECORE 0x401ECE20):
// UPGRADED: mods -- calcMoveQuaternion is hookable
void calcMoveQuaternion(float stepAngle, float* outAccum, float* targetDir, float* curQuat) {
    AOM_MOD_HOOK(calcMoveQuaternion, stepAngle, outAccum, targetDir, curQuat);
    using namespace vu0;
    using detail_vu0::vuMadd;
    using detail_vu0::vuMul;

    const float stepConst = 0.06666666f;  // 0x3D888888
    const float lerpVal = ::manager::getRatioFromInterp(stepAngle, stepConst);

    alignas(16) float quatBuf[4];  // sp+0x00
    std::memcpy(quatBuf, curQuat, 16);
    store(outAccum, VF00);

    if (!(stepConst <= stepAngle)) {
        return;
    }
    const float limit = 0.9993908f;  // 0x3F7FD813
    if (!(dot4(load(targetDir), load(quatBuf)) < limit)) {
        return;
    }
    do {
        // 401ecebc / 401ed050: the identity is re-read on every pass.
        const vec4f cur = load(quatBuf);
        // `lw` + `bgez` on the stored dot: the sign BIT decides, so -0.0 negates too.
        const vec4f ref = detail_vu0::signBit(dot4(cur, load(IdentityQuaternion)))
                              ? vmulbc_x(load(IdentityQuaternion), vec4f{-1.0f, 0.0f, 0.0f, 0.0f})
                              : load(IdentityQuaternion);
        // a*t + b*(1-t), the vmulabc.xyzw.x / vmaddbc.xyzw.w pair, then normalised with vrsqrt.
        const vec4f stepL = vmaddbc_w(vmulabc_x(cur, qmtc2(stepConst)), ref, vsubbc_x(VF00, qmtc2(stepConst)));
        const vec4f stepQ = vmulq(stepL, vrsqrt(VF00.w, dot4(stepL, stepL)));
        store(outAccum, quat_mul(stepQ, load(outAccum)));

        const vec4f target = load(targetDir);
        const vec4f closer = detail_vu0::signBit(dot4(target, load(quatBuf)))
                                 ? vmulbc_x(load(quatBuf), vec4f{-1.0f, 0.0f, 0.0f, 0.0f})
                                 : load(quatBuf);
        const vec4f lerpL = vmaddbc_w(vmulabc_x(target, qmtc2(lerpVal)), closer, vsubbc_x(VF00, qmtc2(lerpVal)));
        store(quatBuf, vmulq(lerpL, vrsqrt(VF00.w, dot4(lerpL, lerpL))));
    } while (dot4(load(targetDir), load(quatBuf)) < limit);
}

}  // namespace gamecore
