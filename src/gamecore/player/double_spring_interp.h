#ifndef AOM_PLAYER_DOUBLESPRING_RE_H
#define AOM_PLAYER_DOUBLESPRING_RE_H

#include <cstdint>
#include <cstddef>  // offsetof

namespace manager {
struct DoubleSpringInterpCntrl;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl,
                                               float val);  // game_util/interp_cntrl.h, 0x40209238
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl,
                                                 const float* src);  // game_util/interp_cntrl.h, 0x40209350
}  // namespace manager

namespace manager {
inline void GAMEUTIL_get_spring_interpolate_value3D_extend(float* out, float* current, const float* target,
                                                           const int* modeArr, float springK, float springRange,
                                                           float threshold, float K);  // 0x40207C98
}  // namespace manager

// Exact port of doit_double_spring_interp_cntrl (PREVIEW MANAGER 0x40208048)
// UPGRADED: mods -- doit_double_spring_interp_cntrl is hookable
extern "C" inline void doit_double_spring_interp_cntrl(std::uint8_t* ctxRaw, float in, float springK, int reset) {
    AOM_MOD_HOOK(doit_double_spring_interp_cntrl, ctxRaw, in, springK, reset);
    auto* ctx = reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(ctxRaw);
    // Entry: bne a1,1 -> spring ; a1==1 -> reset (0x4005807c)
    if (reset == 1) {
        ctx->value = in;     // [ctx+0x1c] = in   (swc1 f12,0(v0); v0=s0+28)
        ctx->midValue = in;  // [ctx+0x18] = in   (swc1 f12,24(s0))
        return;              // (no f0 return value; result written to ctx)
    }

    int mode = ctx->valueMode;  // s1 = [ctx+0x14] (lw, integer)

    // --- stage 1: valueA chases the input target (consts +0x00 / +0x04) ------
    float newA;
    {
        // f0 = diff = get_difference_value(mode, ctx->midValue, in)  (== in-ctx->midValue)
        float diff = ::manager::GAMEUTIL_get_difference_value(ctx->midValue, in, mode);

        // --- |diff| / negated-error block (0x400580c4..0x400580f4) ---------------
        // The EE code builds f20 = -diff (a consistently-negated error) and f21 = 0.
        // (For the tolerance check only |f20| matters; the sign is unwound below.)
        float negErr = -diff;  // f20 = 0 - diff   (then sign-massaged)
        float accum = 0.0f;    // f21 starts at 0

        // is_nearly_equal_zero(f20, ctx->epsilon): if within tolerance, skip the spring
        // (the value has effectively reached the in) — accum stays 0.
        if (::manager::GAMEUTIL_is_nearly_equal_zero(negErr, ctx->epsilon) == 0) {
            // Not within tolerance: run the spring step.
            // f12 = -f20 = diff   (the signed error toward the in)
            float step = diff;
            float savedErr = step;  // f2 = signed error (saved for overshoot test)

            // c.ole.s 0, ctx->springRate1 : if ctx->springRate1 >= 0, scale by ctx->springRate1*springK.
            // (ctx->springRate1 < 0 => unscaled "snap" step.)
            if (ctx->springRate1 >= 0.0f) {
                step = step * (ctx->springRate1 * springK);
            }

            // f0 = |step|
            float absStep = (step < 0.0f) ? -step : step;

            // --- overshoot clamp (0x40058138..0x40058194) ------------------------
            // Decide whether the spring step overshoots the remaining error.
            bool applyStepDirect;
            if (negErr < 0.0f) {
                // diff > 0 branch (0x40058144): overshoot if savedErr < |step|.
                applyStepDirect = !(savedErr < absStep);
            } else {
                // diff <= 0 branch (0x40058158): overshoot if negErr < |step|.
                applyStepDirect = !(negErr < absStep);
            }

            if (applyStepDirect) {
                // No overshoot: apply the full spring step.
                accum = accum + step;  // f21 += f12
            } else {
                // Overshoot path (0x40058164): if step==0 just add it, else
                // rescale so the step lands exactly on the in.
                if (step == 0.0f) {
                    accum = accum + step;
                } else {
                    // f0 = negErr / step ; if (f0 < 0) f0 = -f0 ; f0 = step * f0
                    float ratio = ::vu0::ps2_div(negErr, step);
                    if (ratio < 0.0f)
                        ratio = -ratio;
                    step = step * ratio;
                    accum = accum + step;
                }
            }
        }

        // --- velocity / range clamp (0x40058198..0x400581dc) ---------------------
        // Only when ctx->maxStep1 > 0.  Clamp |accum| to ctx->maxStep1*springK, preserving sign.
        if (ctx->maxStep1 > 0.0f) {
            float limit = ctx->maxStep1 * springK;
            if (accum >= 0.0f) {
                if (limit < accum)
                    accum = limit;  // clamp positive
            } else {
                float mag = -accum;  // f0 = -accum
                if (limit < mag)
                    accum = -limit;  // clamp negative
            }
        }

        // new value = get_increase_value(mode, ctx->midValue, accum)  (== ctx->midValue+accum)
        newA = ::manager::GAMEUTIL_get_increase_value(ctx->midValue, accum, mode);
    }
    ctx->midValue = newA;  // swc1 f0,24(s0) at 0x400581f8

    // --- stage 2: valueB chases the NEW valueA (consts +0x08 / +0x0c) --------
    float newB;
    {
        float diff = ::manager::GAMEUTIL_get_difference_value(ctx->value, newA, mode);

        float negErr = -diff;
        float accum = 0.0f;

        if (::manager::GAMEUTIL_is_nearly_equal_zero(negErr, ctx->epsilon) == 0) {
            float step = diff;
            float savedErr = step;

            if (ctx->springRate2 >= 0.0f) {
                step = step * (ctx->springRate2 * springK);
            }

            float absStep = (step < 0.0f) ? -step : step;

            bool applyStepDirect;
            if (negErr < 0.0f) {
                applyStepDirect = !(savedErr < absStep);
            } else {
                applyStepDirect = !(negErr < absStep);
            }

            if (applyStepDirect) {
                accum = accum + step;
            } else {
                if (step == 0.0f) {
                    accum = accum + step;
                } else {
                    float ratio = ::vu0::ps2_div(negErr, step);
                    if (ratio < 0.0f)
                        ratio = -ratio;
                    step = step * ratio;
                    accum = accum + step;
                }
            }
        }

        if (ctx->maxStep2 > 0.0f) {
            float limit = ctx->maxStep2 * springK;
            if (accum >= 0.0f) {
                if (limit < accum)
                    accum = limit;
            } else {
                float mag = -accum;
                if (limit < mag)
                    accum = -limit;
            }
        }

        newB = ::manager::GAMEUTIL_get_increase_value(ctx->value, accum, mode);
    }
    ctx->value = newB;  // swc1 f0,28(s0) at 0x40058330
    // (no f0 return value; result is written to ctx->value)
}

// Exact port of doit_double_spring_interp_cntrl3D (PREVIEW MANAGER 0x40209390)
// UPGRADED: mods -- doit_double_spring_interp_cntrl3D is hookable
extern "C" inline void doit_double_spring_interp_cntrl3D(std::uint8_t* ctxRawRaw, std::uint8_t* valVecRaw, int mode,
                                                         float springK) {
    AOM_MOD_HOOK(doit_double_spring_interp_cntrl3D, ctxRawRaw, valVecRaw, mode, springK);
    ::manager::DoubleSpringInterpCntrl3D* const ctxRaw =
        reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctxRawRaw);
    auto* ctx = ctxRaw;
    const float* valVec = reinterpret_cast<const float*>(valVecRaw);
    // Entry: bne a2,1 -> spring ; a2==1 -> reset (0x400593b4)
    if (mode == 1) {
        for (int k = 0; k < 3; ++k) {  // inline copy 0x400593c8..0x400593ec
            float v = valVec[k];       // lwc1 f0,0(v1) ; v1 = k*4 + a1
            ctx->value[k] = v;         // swc1 f0,0(v0) ; v0 = k*4 + (ctx+0x30)
            ctx->midValue[k] = v;      // swc1 f0,0(a0) ; a0 = k*4 + (ctx+0x20)
        }
        return;  // (EE v0 = ctx+0x30 (a3) at 0x400593f4; void ABI)
    }

    ::manager::GAMEUTIL_get_spring_interpolate_value3D_extend(ctx->midValue, ctx->midValue, valVec, ctx->valueModes,
                                                              ctx->springParams[0], ctx->springParams[1],
                                                              ctx->threshold, springK);

    ::manager::GAMEUTIL_get_spring_interpolate_value3D_extend(ctx->value, ctx->value, ctx->midValue, ctx->valueModes,
                                                              ctx->springParams[2], ctx->springParams[3],
                                                              ctx->threshold, springK);
    // (EE v0 = ctx+0x30 (s1) at 0x4005944c; discarded by callers — void ABI.)
}

static_assert(offsetof(::manager::DoubleSpringInterpCntrl, valueMode) == 0x14, "mode must be at +0x14");
static_assert(offsetof(::manager::DoubleSpringInterpCntrl, midValue) == 0x18, "valueA must be at +0x18");
static_assert(offsetof(::manager::DoubleSpringInterpCntrl, value) == 0x1c, "valueB must be at +0x1c");
static_assert(offsetof(::manager::DoubleSpringInterpCntrl3D, valueModes) == 0x14, "mode[] must be at +0x14");
static_assert(offsetof(::manager::DoubleSpringInterpCntrl3D, midValue) == 0x20, "valueA must be at +0x20");
static_assert(offsetof(::manager::DoubleSpringInterpCntrl3D, value) == 0x30, "valueB must be at +0x30");

#endif  // AOM_PLAYER_DOUBLESPRING_RE_H
