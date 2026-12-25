#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "wall_judge_ctx_struct.h"

// Canonical spellings of the leaves called below, copied verbatim from their defining
// headers.  Each is `inline` at its definition; none has C linkage.
namespace kernel {
struct Mat4;
inline void iosApplyRotMatrix(Mat4& out, const Mat4& mat, const Mat4& vec);  // 0x4000C940
inline void GetZDirFromQuaternion(float* dir, const float* q);               // 0x400109F8
}  // namespace kernel

namespace manager {
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);  // 0x402A04D0
inline float GetPlaneSlopeDegree(const float* plane);         // 0x402AE3C8
inline float GetMotionStretchRatio(int32_t motionPtr);        // 0x40235020
inline void PredictMotionGeometryPotentialWithScaleElem(      // 0x40243180
    uint8_t* outQuat, uint8_t* outPos, uint8_t* obj, uint8_t* motionData, float frameA, float frameB);
}  // namespace manager

namespace gamecore {

extern void analyzeMotionProperty(uint8_t* obj, uint8_t* motionData, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);
extern float calcAngleTime(float angleDelta, float startRate, float targetRate, float interpTime);

// Exact port of moveCtrlWallJudgeFunc (PREVIEW GAMECORE 0x401DFDB0):
// UPGRADED: mods -- moveCtrlWallJudgeFunc is hookable
// Transforms the current collision vector by wallJudgeCtx and accepts the wall when
// the absolute angle/magnitude exceeds the threshold.
inline bool moveCtrlWallJudgeFunc(void* collisionRec, const void* wallJudgeCtx) {
    AOM_MOD_HOOK(moveCtrlWallJudgeFunc, collisionRec, wallJudgeCtx);
    uint8_t stack[0x10];
    uint8_t* vec = ::manager::GetCollisionDBPlane(static_cast<uint8_t*>(collisionRec));
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(stack),
                                *reinterpret_cast<const ::kernel::Mat4*>(wallJudgeCtx),
                                *reinterpret_cast<const ::kernel::Mat4*>(vec));
    float value = ::manager::GetPlaneSlopeDegree(reinterpret_cast<const float*>(stack));
    return static_cast<const ::gamecore::WallJudgeCtx*>(wallJudgeCtx)->slopeLimitDeg < std::fabs(value);
}

// Exact port of analyzeMotionProperty2 (PREVIEW GAMECORE 0x401EDAB0):
// UPGRADED: mods -- analyzeMotionProperty2 is hookable
//   Analyzes motion properties with VU0 vector operations.
//   Optional outputs: velocity magnitude, speed ratio, angle.
inline void analyzeMotionProperty2(uint8_t* stack_in, uint8_t* motionData, float param1, float param2, float scale,
                                   float* outVelocity, float* outRatio, float* outAngle) {
    AOM_MOD_HOOK(analyzeMotionProperty2, stack_in, motionData, param1, param2, scale, outVelocity, outRatio, outAngle);
    using namespace vu0;

    uint8_t stack[32];
    uint8_t stackBuf[32];

    // Get frame count from motion data
    uint32_t frameCount = static_cast<uint32_t>(reinterpret_cast<::manager::MotionKind*>(motionData)->frameRate);
    float frameFloat = static_cast<float>(frameCount);
    float scaledFrames = frameFloat * scale;

    // Call motion property analyzer
    ::manager::PredictMotionGeometryPotentialWithScaleElem(stackBuf, stack, stack_in, motionData, param1, param2);

    // Optional: compute velocity magnitude (vector length)
    if (outVelocity != nullptr) {
        vec4f vel = load(stack);
        vec4f velSq = vmul(vel, vel);
        vec4f acc = vmulabc_x(VF00, velSq);
        acc = vmaddabc_y(acc, VF00, velSq);
        velSq = vmaddbc_z(acc, VF00, velSq);
        float length = vsqrt(velSq.w);
        *outVelocity = length;
    }

    // Optional: compute speed ratio
    if (outRatio != nullptr) {
        float motionLength = ::manager::GetMotionStretchRatio(static_cast<int32_t>(
            reinterpret_cast<std::uintptr_t>(reinterpret_cast<::manager::MotionKind*>(motionData)->resource50)));
        float delta = param2 - param1;
        float ratio = ::vu0::ps2_div(delta, motionLength);
        ratio = ::vu0::ps2_div(ratio, scaledFrames);
        *outRatio = ratio;
    }

    // Optional: compute angle from perpendicular vector
    if (outAngle != nullptr) {
        // Get perpendicular vector
        uint8_t perpVec[16];
        ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(perpVec), reinterpret_cast<const float*>(stackBuf));

        // Zero Y component
        *reinterpret_cast<float*>(perpVec + 4) = 0.0f;

        // Normalize
        vec4f vf5 = load(perpVec);
        vec4f normSq = vmul(vf5, vf5);
        // 0x401edb9c-0x401edba8: same ACC-chain idiom as above, then vrsqrt Q,vf0w,vf7w
        // (fs=vf0.w=1.0, ft=vf7.w) -- reciprocal sqrt, not sqrt.
        vec4f acc2 = vmulabc_x(VF00, normSq);
        acc2 = vmaddabc_y(acc2, VF00, normSq);
        normSq = vmaddbc_z(acc2, VF00, normSq);
        float invLen = vrsqrt(VF00.w, normSq.w);
        vf5 = vmulq(vf5, invLen);
        store(perpVec, vf5);

        // Get angle and negate
        float angle =
            ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(perpVec + 0), *reinterpret_cast<float*>(perpVec + 8));
        *outAngle = -angle;
    }
}

// Exact port of _setExecBaseMoveWork (PREVIEW GAMECORE 0x401DF3E0):
// UPGRADED: mods -- _setExecBaseMoveWork is hookable
//   Stores a1 (second param) to obj+4. Single-instruction leaf setter.
inline void _setExecBaseMoveWork(void* obj, uint32_t value) {
    AOM_MOD_HOOK(_setExecBaseMoveWork, obj, value);
    static_cast<::gamecore::BaseMoveWork*>(obj)->exec = static_cast<std::int32_t>(value);
}

}  // namespace gamecore

#include "base_move_work.h"
#include "../collision/adjust_curve_angle_for_collision.h"
#include "../path/path_work_accessors.h"
// === end transitional wrapper ===
