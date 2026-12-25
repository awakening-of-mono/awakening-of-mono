#pragma once
#include "../animation/ik_work_decls.h"
#include "../../manager/motion/motion_kind_struct.h"

namespace gamecore {

// UNRECOVERABLE: where the two FP arguments (f12, f13) sit in the C parameter list relative
//   to the five GPR ones (a0, a1, a2, a3, t0).  PS2 EABI draws GPR and FP arguments from
//   independent pools, so (float, float, ptr, ptr, ptr, ptr, ptr) and
//   (ptr, ptr, ptr, ptr, ptr, float, float) compile to byte-identical PS2 code.
//   CHOICE: the floats LAST, as spelled below.  Tie-breaker: the other declarations of this
//   name that carry a body-shaped signature already agree.
// Exact port of analyzeMotionProperty (PREVIEW GAMECORE 0x401ED7C0):
// UPGRADED: mods -- analyzeMotionProperty is hookable
//   Analyzes 3D motion properties (full 3D version of analyzeMotionProperty2XZ).
//   Computes velocity magnitude, motion ratio, and direction angle.
//   Uses VU0 for length calculation (vsqrt) and normalization (vrsqrt).
//   Parameters:
//     obj: motion reference object
//     motionKind: base motion data (+0x50 has some motion work)
//     out_magnitude: optional output pointer for velocity magnitude (can be nullptr)
//     out_ratio: optional output pointer for motion ratio (can be nullptr)
//     out_angle: optional output pointer for direction angle (can be nullptr)
//     playbackRate: scales the motion frame rate the ratio is divided by
//     startFrame: the prediction's frameA (frameB is -1.0)
inline void analyzeMotionProperty(uint8_t* obj, uint8_t* motionKind, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame) {
    AOM_MOD_HOOK(analyzeMotionProperty, obj, motionKind, out_magnitude, out_ratio, out_angle, playbackRate, startFrame);
    using namespace vu0;

    // Stack frame: 144 bytes
    vec4f potentialPos;   // sp+0
    vec4f zDir;           // sp+16
    vec4f potentialQuat;  // sp+32

    // s3 = motionKind + 80 (0x50)
    uint8_t* s3_motion_work = reinterpret_cast<::manager::MotionKind*>(motionKind)->resource50;

    // MANAGER 0x40237528 (int32_t arg — PS2 address, 1:1 window)
    int32_t motion_result =
        ::manager::GetMotionResourceFrames(static_cast<int32_t>(reinterpret_cast<uintptr_t>(s3_motion_work)));

    // Load motion field at motionKind+92 (0x5C), convert to float, multiply by f12
    int32_t val_5c = reinterpret_cast<::manager::MotionKind*>(motionKind)->frameRate;
    float f21_scaled = static_cast<float>(val_5c) * playbackRate;

    // Convert motion_result to float (line 840-844: mtc1 + cvt.s.w)
    float f20_result = static_cast<float>(motion_result);

    // Negate to -1.0 (line 828: lui + mtc1 of 0xbf800000 = -1.0)
    float f13_neg = -1.0f;

    // Call motion transform function
    // PredictMotionGeometryPotentialWithScaleElem(potentialQuat, potentialPos, obj, motionKind, f12=f22, f13=f13_neg)
    // Note: assembly shows f22->f12 and original f13 goes elsewhere
    ::manager::PredictMotionGeometryPotentialWithScaleElem(reinterpret_cast<uint8_t*>(&potentialQuat),
                                                           reinterpret_cast<uint8_t*>(&potentialPos), obj, motionKind,
                                                           startFrame, f13_neg);

    // If out_magnitude requested: compute 3D vector length
    if (out_magnitude != nullptr) {
        vec4f vf7 = potentialPos;
        vf7 = vmul(vf7, vf7);
        float len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);
        float len = ::vu0::vsqrt(len_sq);

        *out_magnitude = len;
    }

    // If out_ratio requested: compute motion ratio
    if (out_ratio != nullptr) {
        // 401ed888 'jal 0x00035020' (a0 = s3 = motionKind+0x50).  The R_MIPS_26 reloc at that word
        // names 'GetMotionStretchRatio' (sym.addr 0x00035020, sect=0 runtime-linked import), so
        // the callee is fixed by NAME, not by the baked target.
        float denom =
            ::manager::GetMotionStretchRatio(static_cast<int32_t>(reinterpret_cast<uintptr_t>(s3_motion_work)));

        float numerator = f20_result - startFrame;
        float ratio = ::vu0::ps2_div(::vu0::ps2_div(numerator, denom), f21_scaled);

        *out_ratio = ratio;
    }

    // If out_angle requested: compute direction angle
    if (out_angle != nullptr) {
        // Call vector operation GetZDirFromQuaternion(zDir, potentialQuat)
        ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(&zDir), reinterpret_cast<float*>(&potentialQuat));

        // 401ed8b4 'addiu s0,sp,16' -> the vector lives at sp+0x10, so
        // 401ed8c4 'afa00014 sw zero,20(sp)' zeroes sp+0x14 = the **Y** lane (an XZ-plane
        // projection performed before the vrsqrt normalize), NOT W.
        zDir.y = 0.0f;

        vec4f vf5 = zDir;
        vec4f vf7 = vmul(vf5, vf5);
        float len_sq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7.x, vf7.y), vf7.z);
        float inv_len = ::vu0::vrsqrt(1.0f, len_sq);
        const float vf5_w = vf5.w;
        vf5 = vmulq(vf5, inv_len);
        vf5.w = vf5_w;  // 401ed8e4 is 0x4bc0295c = vmulq.**xyz** (dest mask bits 24..21 = 1110):
                        // W is masked out, so the sqc2 at 401ed8e8 writes back the UNSCALED W.
        zDir = vf5;

        float angle = ::kernel::iosGetATan2fExact(zDir.x, zDir.z);
        *out_angle = -angle;
    }
}
}  // namespace gamecore
