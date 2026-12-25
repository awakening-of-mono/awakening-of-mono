#pragma once

#include <cstdint>
#include <cmath>
#include "move_angle.h"
#include "yaw_pitch_cntrl_struct.h"

namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
float GAMEUTIL_get_dist_ratio(float val, float near, float far);
}

namespace gamecore {

inline float GAMEUTIL_update_and_get_move_angle(MoveAngleWork* ctx, float deltaAngle, float timeScale);

// Exact port of getClampedMaxYaw (PREVIEW GAMECORE 0x4010D918)
// Name invented: not in the binary
// UPGRADED: mods -- getClampedMaxYaw is hookable
inline float getClampedMaxYaw(YawPitchCntrl* yp, float value) {
    AOM_MOD_HOOK(getClampedMaxYaw, yp, value);
    const float field114 = yp->maxMinYawMax;
    const float negField80 = -yp->offsetYawMax;

    if (yp->maxMinYawFlag1 == 1) {                                                                   // 0x4010d938
        float move = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(yp->maxMinYawBase, value);  // 0x4010d940
        if (0.0f <= move) {                                                                          // 0x4010d95c..d96c
            return ::manager::GAMEUTIL_increase_yaw_limit_clip(0, 0, field114, negField80, field114,
                                                               value);  // 0x4010d98c
        }
    }
    return ::manager::GAMEUTIL_increase_yaw(field114, negField80, nullptr);  // 0x4010d9b4
}

// Exact port of getClampedMinYaw (PREVIEW GAMECORE 0x4010D9C0)
// Name invented: not in the binary
// UPGRADED: mods -- getClampedMinYaw is hookable
inline float getClampedMinYaw(YawPitchCntrl* yp, float value) {
    AOM_MOD_HOOK(getClampedMinYaw, yp, value);
    const float field118 = yp->maxMinYawMin;
    const float negField84 = -yp->offsetYawMin;

    if (yp->maxMinYawFlag2 == 1) {                                                                   // 0x4010d9e0
        float move = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(yp->maxMinYawBase, value);  // 0x4010d9e8
        if (move < 0.0f) {                                                                           // 0x4010da00..da10
            return ::manager::GAMEUTIL_increase_yaw_limit_clip(0, 0, field118, negField84, field118,
                                                               value);  // 0x4010da30
        }
    }
    return ::manager::GAMEUTIL_increase_yaw(field118, negField84, nullptr);  // 0x4010da54
}

// Exact port of getClampedPitchMax (RETAIL GAMECORE 0x4010E1F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010DA60 -- the pitch limit is 0x3FBDE44E (preview 0x3FBDE44C)
// UPGRADED: mods -- getClampedPitchMax is hookable
inline float getClampedPitchMax(YawPitchCntrl* yp, float value) {
    AOM_MOD_HOOK(getClampedPitchMax, yp, value);
    return ::manager::GAMEUTIL_increase_pitch_limit_clip(yp->maxMinPitchMax,   // f12 pitch
                                                         -yp->offsetPitchMax,  // f13 -delta
                                                         0x1.7bc89cp+0f,       // f14 maxUp, 1.4835298
                                                         value,                // f15 maxDown
                                                         nullptr, 0);
}

// Exact port of getClampedPitchMin (RETAIL GAMECORE 0x4010E230)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010DAA0 -- the pitch limit is 0xBFBDE44E (preview 0xBFBDE44C)
// UPGRADED: mods -- getClampedPitchMin is hookable
inline float getClampedPitchMin(YawPitchCntrl* yp, float value) {
    AOM_MOD_HOOK(getClampedPitchMin, yp, value);
    return ::manager::GAMEUTIL_increase_pitch_limit_clip(yp->maxMinPitchMin,   // f12 pitch
                                                         -yp->offsetPitchMin,  // f13 -delta
                                                         value,                // f14 maxUp
                                                         -0x1.7bc89cp+0f,      // f15 maxDown, -1.4835298
                                                         nullptr, 0);
}

// UNRECOVERABLE: the host parameter ORDER.  a0 and f12 come from INDEPENDENT PS2 EABI register
//   pools, so (yp, value) and (value, yp) compile to byte-identical PS2 code.  CHOICE:
//   (YawPitchCntrl* yp, float value), the order the two leaves above already publish, so every
//   call site in this file agrees.
// ===========================================================================
inline float get_max_min_clip_base_pitch_nico_yaw_pitch_cntrl(YawPitchCntrl* yp, float value) {
    const float maxClamp = getClampedPitchMax(yp, 0.0f);            // 0x4010d2b4
    const float minClamp = getClampedPitchMin(yp, 0.0f);            // 0x4010d2c4
    return ::manager::GAMEUTIL_increase_pitch_limit_clip(value,     // f12 = the incoming value          0x4010d2a0/d2d4
                                                         0.0f,      // f13 = 0.0                         0x4010d2d0
                                                         maxClamp,  // f14 = MAX leaf result             0x4010d2c8/d2d8
                                                         minClamp,  // f15 = MIN leaf result             0x4010d2dc
                                                         nullptr, 0);  // a0 = 0 (0x4010d2cc), a1 = 0 (0x4010d2e4)
}

// Exact port of yawPitchCntrlMergeInterp (RETAIL GAMECORE 0x4010DF58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010D7C8 -- the dead-band is 0x3AE4C387 (preview 0x3AE4C385)
// UPGRADED: mods -- yawPitchCntrlMergeInterp is hookable
inline float yawPitchCntrlMergeInterp(std::int32_t* outDirFlag, MoveAngleWork* moveAngleCtx, float nearBorder,
                                      float farBorder, float value, float baseAngle, float loLimit, float hiTarget,
                                      float loTarget) {
    AOM_MOD_HOOK(yawPitchCntrlMergeInterp, outDirFlag, moveAngleCtx, nearBorder, farBorder, value, baseAngle, loLimit,
                 hiTarget, loTarget);
    // ratio = get_dist_ratio(|value|, nearBorder, farBorder)  (0x4010d81c..d828)
    float absVal = (value < 0.0f) ? -value : value;
    float ratio = ::manager::GAMEUTIL_get_dist_ratio(absVal, nearBorder, farBorder);

    // Target selection / interpolation (0x4010d830..d864).
    float target;
    if (0.0f <= value) {            // c.ole.s f24(0),f22
        if (hiTarget <= loLimit) {  // c.ole.s f23,f20
            target = hiTarget;      // 0x4010d844
        } else {
            target = loLimit + ratio * (hiTarget - loLimit);  // 0x4010d84c..d864
        }
    } else {
        if (loLimit <= loTarget) {  // c.ole.s f20,f21
            target = loTarget;      // 0x4010d858
        } else {
            target = loLimit + ratio * (loTarget - loLimit);  // 0x4010d85c..d864
        }
    }

    // delta = target - baseAngle  (0x4010d868)
    float delta = target - baseAngle;

    // Direction flag (0x4010d870..d8d4).
    if (delta < 0.0f) {
        if (-0x1.c9870ep-10f < delta) {  // 0xBAE4C387
            *outDirFlag = 0;             // 0x4010d890
        } else {
            *outDirFlag = (0.0f < delta) ? 1 : -1;  // 0x4010d8c0..d8d4
        }
    } else {
        if (delta < 0x1.c9870ep-10f) {  // 0x3AE4C387
            *outDirFlag = 0;            // 0x4010d8bc
        } else {
            *outDirFlag = (0.0f < delta) ? 1 : -1;  // 0x4010d8c0..d8d4
        }
    }

    // gcGlobalVar+0x180: the game-time scale.
    float timeScale = gcGlobal()->gameDelta;

    // return baseAngle + update_and_get_move_angle(ctx, delta, timeScale).
    float move = GAMEUTIL_update_and_get_move_angle(moveAngleCtx, delta, timeScale);  // 0x4010d8e0
    return baseAngle + move;                                                          // 0x4010d8e8
}

}  // namespace gamecore

#include <cstdint>

namespace manager {
float GAMEUTIL_get_interp_value_ratio_pow(float a, float b, float t, float power);                         // 0x402085C0
float GAMEUTIL_get_new_velocity(float target, float current, float accel, float maxVel, float timeScale);  // 0x40204700
float GAMEUTIL_get_velocity_by_diff_move(float defaultVel, float pos, float target, float timeScale,
                                         bool absMode);                                                   // 0x40204800
float GAMEUTIL_get_new_velocity_by_brake_abs(float current, float brake, float minVel, float timeScale);  // 0x402047D0
float GAMEUTIL_get_dist_ratio(float val, float near, float far);                                          // 0x40208368
}

namespace gamecore {

// Exact port of GAMEUTIL_update_and_get_move_angle (PREVIEW GAMECORE 0x401093A0)
// UPGRADED: mods -- GAMEUTIL_update_and_get_move_angle is hookable
inline float GAMEUTIL_update_and_get_move_angle(MoveAngleWork* ctx, float deltaAngle, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_update_and_get_move_angle, ctx, deltaAngle, timeScale);
    // f20 = |deltaAngle|   (0x401093a8..d3d8: c.olt.s f21,0 ; neg.s on f21<0).
    float absDelta = (deltaAngle < 0.0f) ? -deltaAngle : deltaAngle;

    // maxVel default = ctx[+0x14] (outerAngle).   (0x401093e0 lwc1 f0,20(s0))
    float maxVel = ctx->maxVelocity;

    // Inside the inner band?  absDelta < ctx[+0x0c]   (0x401093e4 c.olt.s f20,f1).
    if (absDelta < ctx->slowDownAngle) {                             // 0x401093f0 fall-through
        float ratio = ::vu0::ps2_div(absDelta, ctx->slowDownAngle);  // 0x401093f8 div.s f14,f20,f1
        // get_interp_value_ratio_pow(a=ctx[+0x14], b=ctx[+0x18], t=ratio,
        //                            power=ctx[+0x10]).        (0x40109400 jal 0x85c0)
        maxVel = manager::GAMEUTIL_get_interp_value_ratio_pow(ctx->maxVelocity, ctx->slowMaxVelocity, ratio,
                                                              ctx->slowDownPower);
    }

    // newVel = get_new_velocity(target=ctx[+0x00], current=ctx[+0x04],
    //                           accel=ctx[+0x08], maxVel, timeScale).
    // (0x40109408..d418: f12=ctx0, f13=ctx4, f14=ctx8, f15=maxVel, f16=timeScale.)
    float newVel = manager::GAMEUTIL_get_new_velocity(ctx->velocity, ctx->initVelocity, ctx->accel, maxVel, timeScale);

    ctx->velocity = newVel;  // 0x4010942c swc1 f0,0(s0)

    float step = newVel * timeScale;  // 0x40109424 mul.s f1,f0,f22

    // absDelta <= step ?  (0x4010943c c.ole.s f20,f1 ; bc1f 0x40109460).
    if (absDelta <= step) {
        // Land exactly on the requested delta this frame.  (0x40109448 jal 0x4800)
        // get_velocity_by_diff_move(defaultVel=newVel, pos=0.0, target=absDelta,
        //                           timeScale, absMode=1[a0=1]).
        newVel = manager::GAMEUTIL_get_velocity_by_diff_move(newVel, 0.0f, absDelta, timeScale, /*absMode*/ true);
        ctx->velocity = newVel;  // 0x40109450 swc1 f0,0(s0)
        return deltaAngle;       // 0x40109458 mov.s f0,f21
    }

    // Else: advance by sign(deltaAngle) * step.  (0x40109460 c.ole.s f23,f21).
    //   if (0.0 <= deltaAngle) f0 = +step ; else f0 = -step.   (0x40109468 neg.s).
    return (deltaAngle < 0.0f) ? -step : step;
}

// Exact port of conditionalScaledRangeMap (PREVIEW GAMECORE 0x4010DC78)
// Name invented: not in the binary
// UPGRADED: mods -- conditionalScaledRangeMap is hookable
inline float conditionalScaledRangeMap(int enableRot, int tempStopRot, int atMax, int atMin, float near, float input,
                                       float maxVel) {
    AOM_MOD_HOOK(conditionalScaledRangeMap, enableRot, tempStopRot, atMax, atMin, near, input, maxVel);
    float scale = maxVel;  // f20 = f14                       (0x4010dc84)
    float orig12 = near;   // f1  = f12                       (0x4010dc88)
    float val = input;     // f12 = f13                       (0x4010dc8c)

    // Gate: a0==1 && a1==0 && (a2==1 || a3==1).   (0x4010dc90..dcac)
    bool proceed = (enableRot == 1) && (tempStopRot == 0) && (atMax == 1 || atMin == 1);
    if (!proceed) {
        return 0.0f;  // 0x4010dcd8 mtc1 zero,f0
    }

    float absVal = (val < 0.0f) ? -val : val;  // 0x4010dcb4..dcbc
    // get_dist_ratio(val=|f13|, near=orig_f12, far=1.0).      (0x4010dcc8 jal 0x8368)
    float r = manager::GAMEUTIL_get_dist_ratio(absVal, orig12, 1.0f);
    return r * scale;  // 0x4010dcd4 mul.s f0,f0,f20
}

// Exact port of yawPitchCntrlComputeMergeAngle (PREVIEW GAMECORE 0x4010DAE0)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlComputeMergeAngle is hookable
inline float yawPitchCntrlComputeMergeAngle(float* state, int enableRot, int tempStopRot, int atMax, int atMin,
                                            int mergeDir /*t1 (dead)*/, float near, float input, float stateVal,
                                            float initVel, float accel, float brake, float maxVel, float stk0,
                                            float stk8) {
    AOM_MOD_HOOK(yawPitchCntrlComputeMergeAngle, state, enableRot, tempStopRot, atMax, atMin, mergeDir, near, input,
                 stateVal, initVel, accel, brake, maxVel, stk0, stk8);
    // f22 = |stateVal| ; f23 = stateVal (sign retained for the later select).
    float absState = (stateVal < 0.0f) ? -stateVal : stateVal;  // 0x4010daf0..db54

    // dcVal = sub_4010DC78(a1,a2,a3,t0, f12=near, f13=input, f14=f18).  (0x4010db58)
    float dcVal = conditionalScaledRangeMap(enableRot, tempStopRot, atMax, atMin, near, input, maxVel);

    const float ts = gcGlobal()->gameDelta;  // gcGlobalVar+0x180

    // Velocity step into `accum` (f21).  (0x4010db64 c.ole.s f22,f20 ; bc1f db98.)
    float accum;
    if (absState <= dcVal) {
        // get_new_velocity(target=|stateVal|, current=f15, accel=f16,
        //                  maxVel=dcVal, timeScale=ts).         (0x4010db84)
        accum = manager::GAMEUTIL_get_new_velocity(absState, initVel, accel, dcVal, ts);
    } else {
        // get_new_velocity_by_brake_abs(current=|stateVal|, brake=f17,
        //                               minVel=dcVal, timeScale=ts).  (0x4010dba8)
        accum = manager::GAMEUTIL_get_new_velocity_by_brake_abs(absState, brake, dcVal, ts);
    }

    // Sign-selector built in f20 — operates on dcVal (still in f20), NOT accum.
    //   (0x4010dbb4..dbd0; plain bc1f/bc1t so the mov delay slots ALWAYS run.)
    //   dcVal>0 => input ; else |stateVal|>0 => stateVal ; else input.
    float sel;
    if (0.0f < dcVal) {            // c.ole.s f20,0 ; bc1f dbd4
        sel = input;               // f20 = f27
    } else if (0.0f < absState) {  // c.olt.s 0,f22 ; bc1t dbd4
        sel = stateVal;            // f20 = f23
    } else {
        sel = input;  // f20 = f27
    }

    // Range clamp (0x4010dbd4..dc18): only when stk0 is NOT nearly zero.
    // is_nearly_equal_zero(stk0, 0.0001f[0x38d1b717]) -> v0; bne v0,0 -> skip.
    if (manager::GAMEUTIL_is_nearly_equal_zero(stk0, 9.99999975e-05f) == 0) {  // 0x4010dbe0 f12=stk0
        if (0.0f <= sel * stk0) {                                              // f1=f20*f28 ; c.ole.s f0,f1
            float bounded = stk8 * maxVel;                                     // 0x4010dc08 stk8*f26
            if (bounded < accum)
                accum = bounded;  // c.olt.s f0,f21 ; bc1t dc18
        }
    }

    // Store accum carrying the SIGN of the selector (0x4010dc1c c.olt.s f20,0):
    //   if (sel < 0) state[0] = -accum ; else state[0] = accum.
    state[0] = (sel < 0.0f) ? -accum : accum;

    // return state[0] * gcGlobalVar[+0x180]  (0x4010dc38..dc44).
    return state[0] * gcGlobal()->gameDelta;
}

}  // namespace gamecore

#include <cstdint>
#include "../../kernel/math/libm.h"  // kernel::powf (KERNEL 0x4002FE38) -- the callee
                                     // both PS2 sites name (R_MIPS_26 at 0x4010c2e4/0x4010c428).

// ---------------------------------------------------------------------------
// In-TU callee forward-decls (exact EE-derived signatures).
// ---------------------------------------------------------------------------
extern "C" {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
// 0x40205838: f12=pitch1, f13=pitch2 ; f0 = signed shortest move pitch1->pitch2.
}

namespace manager {
int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);  // 0x40204BA8
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);                   // 0x402057D0
float GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(float pitch1, float pitch2);           // 0x40205838
float GAMEUTIL_get_dist_ratio(float val, float near, float far);                          // 0x40208368
}
namespace gamecore {
inline float yawPitchCntrlComputeMergeAngle(float* state, int enableRot, int tempStopRot, int atMax, int atMin,
                                            int mergeDir, float near, float input, float stateVal, float initVel,
                                            float accel, float brake, float maxVel, float stk0, float stk8);
}

namespace gamecore {

// LANE-YP core integrators this ring tail-calls.
// Forward-declared here (used by sub_4010C1C8 / sub_4010C378 below).  EE-true:
// (float value, int32_t* yp) -> float.  The orchestrator wires the real bodies.
float update_base_yaw_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);
float update_base_pitch_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);

// Exact port of yawPitchCntrlInputToYawPitch (PREVIEW GAMECORE 0x4010D420)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlInputToYawPitch is hookable
inline void yawPitchCntrlInputToYawPitch(float inX, float inZ, float* outYaw, float* outPitch) {
    AOM_MOD_HOOK(yawPitchCntrlInputToYawPitch, inX, inZ, outYaw, outPitch);
    // sp[0..1] = (inX,inZ); sp[2..3] = 0 ; normalize in place.   (0x4010d454..d460)
    float buf[4];
    buf[0] = inX;  // f21
    buf[1] = inZ;  // f20
    buf[2] = 0.0f;
    buf[3] = 0.0f;

    std::int64_t ok =
        ::manager::GAMEUTIL_check_and_get_normalize_vector(buf, nullptr, buf);  // 0x4010d460 (a1=0 -> outLen null)
    if (ok != 1) {                                                              // 0x4010d46c bnel
        *outYaw = inX;                                                          // 0x4010d470 delay slot: swc1 f21,0(s0)
        *outPitch = inZ;                                                        // 0x4010d5e0:            swc1 f20,0(s1)
        return;
    }

    // f3 = |buf[0]|  (0x4010d474..d484)
    float maxAbs = (buf[0] < 0.0f) ? -buf[0] : buf[0];
    // f1 = |buf[1]|  (0x4010d488..d498) and pick the larger as f3 (0x4010d49c..d4d0)
    float absY = (buf[1] < 0.0f) ? -buf[1] : buf[1];
    if (maxAbs < absY) {
        // max is |buf[1]| ; re-abs buf[1] into f3 (0x4010d4bc..d4cc)
        maxAbs = (buf[1] < 0.0f) ? -buf[1] : buf[1];
    }

    // f3 = 1.0 / f3 ; scale RAW input (f20=inZ, f21=inX).  (0x4010d4d0..d4f4)
    float inv = ::vu0::ps2_div(1.0f, maxAbs);
    *outYaw = inv * inX;    // swc1 f0,0(s0)  (f0 = f3*f21)
    *outPitch = inv * inZ;  // swc1 f1,0(s1)  (f1 = f3*f20)

    // Clamp *outYaw to [-1,+1]  (0x4010d4f8..d564).
    float ry = *outYaw;
    if (ry < 0.0f) {
        if (ry < -1.0f)
            *outYaw = -1.0f;  // 0x4010d558
    } else if (1.0f < ry) {
        *outYaw = 1.0f;  // 0x4010d544
    }

    // Clamp *outPitch to [-1,+1]  (0x4010d564..d5e0).
    float rp = *outPitch;
    if (rp < 0.0f) {
        if (rp < -1.0f)
            *outPitch = -1.0f;  // 0x4010d5d0
    } else if (1.0f < rp) {
        *outPitch = 1.0f;  // 0x4010d5d8
    }
}

// Exact port of yawPitchCntrlPushInputHistory (PREVIEW GAMECORE 0x4010D600)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlPushInputHistory is hookable
inline void yawPitchCntrlPushInputHistory(YawPitchCntrl* yp, float yaw, float pitch) {
    AOM_MOD_HOOK(yawPitchCntrlPushInputHistory, yp, yaw, pitch);
    std::int32_t count = yp->inputHistoryCount;  // 0x4010d600 lw v1,0(a0)
    std::int32_t idx;
    if (count < 5) {                    // 0x4010d604 slti 5
        count = count + 1;              // 0x4010d610
        yp->inputHistoryCount = count;  // 0x4010d614 sw v0,0(a0)
        idx = count - 1;                // 0x4010d61c addiu a1,v1,-1 (v1=count)
    } else {
        idx = count - 1;  // 0x4010d60c addiu a1,v1,-1 (count==5)
    }

    // Entries are 8-byte (yaw,pitch) pairs starting at base+4.
    // ptr to entry[idx] : base + 4 + idx*8  (EE: v0 = (idx<<3) + (a0+4)).
    float* entry = yp->inputHistory;  // entry[k] = entry + 2*k

    // blezl a1(idx),0x4010d65c with delay swc1 f13,8(a0): when idx<=0, the shift
    // loop is skipped (delay store of pitch executes), then fall to the tail.
    for (std::int32_t e = idx; e > 0; --e) {  // 0x4010d638 loop
        // entry[e] = entry[e-1]  (lwc1 -8(v0)/-4(v0) -> 0(v0)/4(v0))
        entry[2 * e + 0] = entry[2 * e - 2];
        entry[2 * e + 1] = entry[2 * e - 1];
    }
    entry[1] = pitch;  // 0x4010d654 swc1 f13,8(a0) -> entry[0].pitch
    entry[0] = yaw;    // 0x4010d65c swc1 f12,4(a0) -> entry[0].yaw
}

// Exact port of yawPitchCntrlGetMeanInputHistory (PREVIEW GAMECORE 0x4010D660)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlGetMeanInputHistory is hookable
inline void yawPitchCntrlGetMeanInputHistory(float* meanYaw, float* meanPitch, YawPitchCntrl* yp) {
    AOM_MOD_HOOK(yawPitchCntrlGetMeanInputHistory, meanYaw, meanPitch, yp);
    std::int32_t n = yp->inputHistoryCount;  // 0x4010d664 lw a3,0(a2)
    float sumYaw = 0.0f;                     // f2
    float sumPitch = 0.0f;                   // f3
    if (n > 0) {                             // 0x4010d668 blez
        const float* entry = yp->inputHistory;
        for (std::int32_t k = 0; k < n; ++k) {  // 0x4010d678 loop
            sumYaw += entry[2 * k + 0];         // add.s f2,f2,f1 (f1 = 0(v0))
            sumPitch += entry[2 * k + 1];       // add.s f3,f3,f0 (f0 = 4(v0))
        }
    }
    *meanYaw = ::vu0::ps2_div(sumYaw, static_cast<float>(n));  // div.s f0,f2,f0 ; 0x4010d6a8
    *meanPitch =
        ::vu0::ps2_div(sumPitch, static_cast<float>(yp->inputHistoryCount));  // re-reads yp[0] (cvt.s.w); 0x4010d6bc
}

// Exact port of yawPitchCntrlUpdateMergeYaw (RETAIL GAMECORE 0x4010C8B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C000 -- the limit epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- yawPitchCntrlUpdateMergeYaw is hookable
inline void yawPitchCntrlUpdateMergeYaw(YawPitchCntrl* yp, float input) {
    AOM_MOD_HOOK(yawPitchCntrlUpdateMergeYaw, yp, input);
    float baseYaw = yp->baseYaw;       // f20
    float maxClip = yp->offsetYawMax;  // f21 (default)
    float minClip = yp->offsetYawMin;  // f22 (default)

    // Run the clip recompute only when a yaw-limit flag is enabled. (0x4010c028..c050)
    bool yawLimitOn = false;
    if (yp->maxMinYawFlag1 == 1)
        yawLimitOn = true;  // beq v0,1 -> c048
    else if (yp->maxMinYawFlag2 == 1)
        yawLimitOn = true;  // bne v0,1 -> c04c
    if (yawLimitOn) {       // bnel v1,1 -> c134 (skip)
        // f0 = get_move_radi_from_yaw1_to_yaw2(yp+0x110, baseYaw)  (0x4010c05c)
        float d = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(yp->maxMinYawBase, baseYaw);
        if (0.0f <= d) {
            // --- MAX branch (0x4010c084..c0d8) -----------------------------
            if (yp->maxMinYawFlag1 == 1) {  // bnel v0,1 -> c134
                float inc = ::manager::GAMEUTIL_increase_yaw(baseYaw, yp->offsetYawMax,
                                                             nullptr);  // 0x4010c098 (a0=0,f12=base,f13=+0x80)
                std::int64_t between =
                    ::manager::GAMEUTIL_is_between_yaw_and_yaw(inc, yp->maxMinYawBase, yp->maxMinYawMax);  // 0x4010c0a8
                if (between == 0) {  // bnel v0,0 -> c134
                    float m = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(baseYaw, yp->maxMinYawMax);  // c0bc
                    maxClip = (m < 0.0f) ? 0.0f : m;  // c.olt.s f21,0 -> f21=0 ; c0c8..c0d4
                }
            }
        } else {
            // --- MIN branch (0x4010c0e0..c130) -----------------------------
            if (yp->maxMinYawFlag2 == 1) {  // bnel v0,v1 -> c134
                float inc = ::manager::GAMEUTIL_increase_yaw(baseYaw, yp->offsetYawMin,
                                                             nullptr);  // 0x4010c0f0 (a0=0,f12=base,f13=+0x84)
                std::int64_t between =
                    ::manager::GAMEUTIL_is_between_yaw_and_yaw(inc, yp->maxMinYawBase, yp->maxMinYawMin);  // 0x4010c100
                if (between == 0) {  // bnel v0,0 -> c134
                    float m = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(baseYaw, yp->maxMinYawMin);  // c114
                    minClip = (0.0f < m) ? 0.0f : m;  // c.olt.s 0,f22 -> f22=0 ; c120..c12c
                }
            }
        }
    }

    // Merge via the LANE-L interp leaf (0x4010c134..c150).
    float merged =
        yawPitchCntrlMergeInterp(&yp->yawMergeDir, &yp->yawMoveAngle,
                                 /*cur*/ yp->inputBorderParam0, /*near*/ yp->inputBorderParam1, /*input*/ input,
                                 /*prevMerged*/ yp->offsetYaw, /*far*/ yp->offsetYawBase,
                                 /*maxClip*/ maxClip, /*minClip*/ minClip);

    yp->offsetYaw = merged;  // 0x4010c16c swc1 f1,64(s0)
    yp->yawAtMin = 0;        // 0x4010c158 sw zero,56(s0)

    const float eps = 0x1.1df46ap-6f;  // 0x3C8EFA35
    // yp[+0x34]: at-max flag.  (maxClip - eps) <= merged ?  (0x4010c170..c188)
    if ((maxClip - eps) <= merged) {
        yp->yawAtMax = 1;
    } else {
        yp->yawAtMax = 0;
        // yp[+0x38]: at-min flag, tested only when the max test failed (0x4010ca48..ca5c).
        if (merged <= (minClip + eps))
            yp->yawAtMin = 1;
    }
}

// Exact port of yawPitchCntrlUpdateMergePitch (RETAIL GAMECORE 0x4010DE58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010D6C8 -- the limit epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- yawPitchCntrlUpdateMergePitch is hookable
inline void yawPitchCntrlUpdateMergePitch(YawPitchCntrl* yp, float input) {
    AOM_MOD_HOOK(yawPitchCntrlUpdateMergePitch, yp, input);
    float cur = yp->basePitch;           // f2
    float maxClip = yp->offsetPitchMax;  // f20
    float minClip = yp->offsetPitchMin;  // f21

    // 0x4010d6f0..d710: if (yp+0x120 < cur+maxClip) maxClip = yp+0x120 - cur, clamp >=0
    if (yp->maxMinPitchMax < (cur + maxClip)) {
        maxClip = yp->maxMinPitchMax - cur;
        if (maxClip < 0.0f)
            maxClip = 0.0f;  // c.olt.s f20,0 -> f20=0
    }
    // 0x4010d714..d738: if (cur+minClip < yp+0x124) minClip = yp+0x124 - cur, clamp <=0
    if ((cur + minClip) < yp->maxMinPitchMin) {
        minClip = yp->maxMinPitchMin - cur;
        if (0.0f < minClip)
            minClip = 0.0f;  // c.olt.s 0,f21 -> f21=0
    }

    // Merge via the LANE-L interp leaf (0x4010d73c..d758).
    float merged =
        yawPitchCntrlMergeInterp(&yp->pitchMergeDir, &yp->pitchMoveAngle,
                                 /*cur*/ yp->inputBorderParam2, /*near*/ yp->inputBorderParam3, /*input*/ input,
                                 /*prevMerged*/ yp->offsetPitch, /*far*/ yp->offsetPitchBase,
                                 /*maxClip*/ maxClip, /*minClip*/ minClip);

    yp->offsetPitch = merged;  // 0x4010d774 swc1 f1,80(s0)
    yp->pitchAtMin = 0;        // 0x4010d760 sw zero,72(s0)

    const float eps = 0x1.1df46ap-6f;  // 0x3C8EFA35
    if ((maxClip - eps) <= merged) {   // 0x4010d778..d790
        yp->pitchAtMax = 1;
    } else {
        yp->pitchAtMax = 0;
        if (merged <= (minClip + eps))  // 0x4010df28..df3c, only after the max test fails
            yp->pitchAtMin = 1;
    }
}

// Exact port of yawPitchCntrlUpdateOffsetYaw (RETAIL GAMECORE 0x4010CA80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C1C8 -- the four merge weights come scaled from the caller (a1) instead of yp+0xD0..0xDC
// UPGRADED: mods -- yawPitchCntrlUpdateOffsetYaw is hookable
// UNRECOVERABLE: a1 (scaled) and f12 (input) come from independent EABI register pools, so their C order
// is not in the code. CHOICE: (yp, scaled, input), pointer arguments first as in this file's other leaves.
inline void yawPitchCntrlUpdateOffsetYaw(YawPitchCntrl* yp, const float* scaled, float input) {
    AOM_MOD_HOOK(yawPitchCntrlUpdateOffsetYaw, yp, scaled, input);
    float limitRoom = 0.0f;       // 0x4010c1f0 mtc1 zero,f21
    float limitWeight = 1.0f;     // 0x4010c1fc lui 0x3f80
    float baseYaw = yp->baseYaw;  // f20

    bool yawLimitOn = false;  // 0x4010c1f4..c218
    if (yp->maxMinYawFlag1 == 1)
        yawLimitOn = true;
    else if (yp->maxMinYawFlag2 == 1)
        yawLimitOn = true;

    if (yawLimitOn) {  // bne v1,1 -> c2f0 (skip)
        float d = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(yp->maxMinYawBase, baseYaw);  // c228
        bool dge0 = (0.0f <= d);                          // c.ole.s f1(0),f0 ; c230..c244
        if (dge0) {                                       // bnel v0,1 -> c288 (min side)
            if (yp->maxMinYawFlag1 == 1) {                // bne v0,v1 -> c2b8
                float c = getClampedMaxYaw(yp, baseYaw);  // c25c
                limitRoom = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(baseYaw, c);  // c268
                if (limitRoom < 0.0f)                                                         // c278 / c2b0 bc1tl
                    limitRoom = 0.0f;
            }
        } else {
            if (yp->maxMinYawFlag2 == 1) {                                                    // bne v0,v1 -> c2b8
                float c = getClampedMinYaw(yp, baseYaw);                                      // c290
                limitRoom = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(baseYaw, c);  // c29c
                if (0.0f < limitRoom)                                                         // c2ac / c2b0 bc1tl
                    limitRoom = 0.0f;
            }
        }

        if (limitRoom != 0.0f) {                                                       // c2bc
            float a = (limitRoom < 0.0f) ? -limitRoom : limitRoom;                     // c2c8..c2d4
            float r = ::manager::GAMEUTIL_get_dist_ratio(a, 0.0f, yp->baseYawParam4);  // c2d8: f13 = 0 from c2b8
            limitWeight = ::kernel::powf(r, yp->baseYawParam5);                        // c2e0/c2e4
        }
    }

    // Velocity-driven move-angle accumulator over yp+0x88 state (c2f0).
    //   0x40109490 getter: result (f19) is set up but DEAD inside the DAE0 call.
    (void)::gamecore::GAMEUTIL_get_cur_velocity_move_angle(yp->yawMoveAngle);

    // Merge offset via the generic merge-yaw helper (c2f8..c338).
    float merged = yawPitchCntrlComputeMergeAngle(
        &yp->baseYawVel, yp->enableBaseYawRot, yp->tempStopBaseRotFlag, yp->yawAtMax, yp->yawAtMin, yp->yawMergeDir,
        /*near*/ yp->inputBorderParam1, /*input*/ input, /*stateVal*/ yp->baseYawVel, scaled[0], scaled[1], scaled[2],
        scaled[3],
        /*stk0*/ limitRoom, /*stk8*/ limitWeight);

    yp->baseYawMove = merged;  // 0x4010c340 swc1 f0,88(s0)
    // Tail: update_base_yaw (0x4010d0c8) re-stores +0x58.
    yp->baseYawMove = update_base_yaw_nico_yaw_pitch_cntrl(merged, yp);  // c348 ; 0x4010c350 swc1 f0,88
}

// Exact port of yawPitchCntrlUpdateOffsetPitch (RETAIL GAMECORE 0x4010CC38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C378 -- the four merge weights come scaled from the caller (a1 + 0x10) instead of yp+0xEC..0xF8
// UPGRADED: mods -- yawPitchCntrlUpdateOffsetPitch is hookable
// UNRECOVERABLE: a1 (scaled) and f12 (input) come from independent EABI register pools, so their C order
// is not in the code. CHOICE: (yp, scaled, input), pointer arguments first as in this file's other leaves.
inline void yawPitchCntrlUpdateOffsetPitch(YawPitchCntrl* yp, const float* scaled, float input) {
    AOM_MOD_HOOK(yawPitchCntrlUpdateOffsetPitch, yp, scaled, input);
    float basePitch = yp->basePitch;  // f20

    float maxc = getClampedPitchMax(yp, basePitch);                                              // c3a4
    float roomToMax = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(basePitch, maxc);  // c3b0
    float minc = getClampedPitchMin(yp, basePitch);                                              // c3c0
    float roomToMin = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(basePitch, minc);  // c3cc

    if (roomToMax < 0.0f)
        roomToMax = 0.0f;  // c3d8..c3e8
    if (0.0f < roomToMin)
        roomToMin = 0.0f;  // c3ec..c3f4
    // c400 c.ole.s f22,-f1 / c404 bc1fl: the delay slot (f22 = f1) runs only when NOT (f21 <= -f1).
    float nearestRoom = roomToMax;
    if (!(nearestRoom <= -roomToMin))
        nearestRoom = roomToMin;
    float sel = (nearestRoom < 0.0f) ? -nearestRoom : nearestRoom;  // c40c..c418

    float r =
        ::manager::GAMEUTIL_get_dist_ratio(sel, 0.0f, yp->basePitchParam4);  // c41c: f13 = 0 from the c3e4 delay slot
    float v = ::kernel::powf(r, yp->basePitchParam5);                        // c424/c428

    // Velocity-driven move-angle accumulator over yp+0xb0 state (c434).
    //   0x40109490 getter: result (f19) is set up but DEAD inside the DAE0 call.
    (void)::gamecore::GAMEUTIL_get_cur_velocity_move_angle(yp->pitchMoveAngle);

    // Merge offset via the generic merge helper (c43c..c47c).
    float merged =
        yawPitchCntrlComputeMergeAngle(&yp->basePitchVel, yp->enableBasePitchRot, yp->tempStopBaseRotFlag,
                                       yp->pitchAtMax, yp->pitchAtMin, yp->pitchMergeDir,
                                       /*near*/ yp->inputBorderParam3, /*input*/ input, /*stateVal*/ yp->basePitchVel,
                                       scaled[4], scaled[5], scaled[6], scaled[7],
                                       /*stk0*/ nearestRoom, /*stk8*/ v);

    yp->basePitchMove = merged;  // 0x4010c484 swc1 f0,100(s0)
    // Tail: update_base_pitch (0x4010d140) re-stores +0x64.
    yp->basePitchMove = update_base_pitch_nico_yaw_pitch_cntrl(merged, yp);  // c48c ; 0x4010c494 swc1 f0,100
}

// Exact port of yawPitchCntrlIntegrateBaseYaw (PREVIEW GAMECORE 0x4010DD70)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlIntegrateBaseYaw is hookable
inline float yawPitchCntrlIntegrateBaseYaw(YawPitchCntrl* yp, float curBaseYaw, float inputYaw, float curBaseYaw2) {
    AOM_MOD_HOOK(yawPitchCntrlIntegrateBaseYaw, yp, curBaseYaw, inputYaw, curBaseYaw2);
    if (yp->maxMinYawFlag0 != 1) {                                               // 0x4010dda0 bne v1,1 -> de48
        return ::manager::GAMEUTIL_increase_yaw(curBaseYaw, inputYaw, nullptr);  // tail j 0x4fb0 (a0=0,f12=cur,f13=in)
    }

    // A: first intermediate.  (0x4010dda8..ddd8)
    float A;
    if (yp->maxMinYawFlag1 == 1) {              // bnel v0,1 -> ddc8
        A = getClampedMaxYaw(yp, curBaseYaw2);  // ddb4 (f12=curBaseYaw2)
    } else {
        A = ::manager::GAMEUTIL_increase_yaw(yp->maxMinYawBase, yp->maxMinYawExtendMax,
                                             nullptr);  // ddc8 (a0=0,f12=yp+0x110,f13=yp+0x128)
    }

    // B: second intermediate.  (0x4010ddd8..de10)
    float B;
    if (yp->maxMinYawFlag2 == 1) {              // bnel v1,1 -> de00
        B = getClampedMinYaw(yp, curBaseYaw2);  // dde8 (f12=curBaseYaw2)
    } else {
        B = ::manager::GAMEUTIL_increase_yaw(yp->maxMinYawBase, yp->maxMinYawExtendMin,
                                             nullptr);  // de00 (a0=0,f12=yp+0x110,f13=yp+0x12c)
    }

    // Tail (0x4010de10..de40): increase_yaw_limit_clip(0,0,curBaseYaw,inputYaw,A,B).
    return ::manager::GAMEUTIL_increase_yaw_limit_clip(0, 0, curBaseYaw, inputYaw, A, B);
}

// Exact port of yawPitchCntrlIntegrateBasePitch (PREVIEW GAMECORE 0x4010DCF0)
// Name invented: not in the binary
// UPGRADED: mods -- yawPitchCntrlIntegrateBasePitch is hookable
inline float yawPitchCntrlIntegrateBasePitch(YawPitchCntrl* yp, float curBasePitch, float inputPitch,
                                             float curBasePitch2) {
    AOM_MOD_HOOK(yawPitchCntrlIntegrateBasePitch, yp, curBasePitch, inputPitch, curBasePitch2);
    float A = getClampedPitchMax(yp, curBasePitch2);  // 0x4010dd1c (f12=curBasePitch2)
    float B = getClampedPitchMin(yp, curBasePitch2);  // 0x4010dd2c (f12=curBasePitch2)
    // Tail (0x4010dd34..dd64): a0 = a1 = 0, f12 = curBasePitch, f13 = inputPitch, f14 = A, f15 = B.
    // gamecore's forwarder takes the four floats first.
    return ::manager::GAMEUTIL_increase_pitch_limit_clip(curBasePitch, inputPitch, A, B, nullptr, 0);
}

}  // namespace gamecore

#include <cstdint>

// ---------------------------------------------------------------------------
// In-TU callee forward-decls (exact EE-derived signatures).
// ---------------------------------------------------------------------------
extern "C" {

// f12=yaw1, f13=yaw2 ; ret f0 = signed shortest angular move yaw1->yaw2.
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);  // 0x402057D0
// f12=pitch1, f13=pitch2 ; ret f0 = signed shortest angular move pitch1->pitch2.

// ---- NEXT RING (deeper unnamed siblings — report to orchestrator; LANE DS) ----
// 0x4010DD70: per-frame base-YAW double-spring integrator.
//   (a0=yp, f12=curBaseYaw, f13=inputYaw, f14=curBaseYaw) -> f0 = new base yaw.
float yawPitchCntrlIntegrateBaseYaw(::gamecore::YawPitchCntrl* yp, float curBaseYaw, float inputYaw, float curBaseYaw2);
// 0x4010DCF0: per-frame base-PITCH double-spring integrator.
//   (a0=yp, f12=curBasePitch, f13=inputPitch, f14=curBasePitch) -> f0 = new base pitch.
float yawPitchCntrlIntegrateBasePitch(::gamecore::YawPitchCntrl* yp, float curBasePitch, float inputPitch,
                                      float curBasePitch2);
// 0x4010D420: convert raw (inX,inZ) input to (yaw,pitch) components.
//   (f12=inX, f13=inZ, a0=&outYaw, a1=&outPitch) -> writes 2 floats.
void yawPitchCntrlInputToYawPitch(float inX, float inZ, float* outYaw, float* outPitch);
// 0x4010D600: push (yaw,pitch) pair into the yp input-history ring (cap 5).
//   (a0=yp, f12=yaw, f13=pitch).
void yawPitchCntrlPushInputHistory(::gamecore::YawPitchCntrl* yp, float yaw, float pitch);
// 0x4010D660: average the yp input-history ring.
//   (a0=&meanYaw, a1=&meanPitch, a2=yp) -> writes 2 floats.
void yawPitchCntrlGetMeanInputHistory(float* meanYaw, float* meanPitch, ::gamecore::YawPitchCntrl* yp);
// 0x4010C000: apply merge/averaged YAW to the controller spring (a0=yp, f12=yaw).
void yawPitchCntrlUpdateMergeYaw(::gamecore::YawPitchCntrl* yp, float yaw);
// 0x4010D6C8: apply merge/averaged PITCH (clamped to yp +0x120/+0x124) (a0=yp, f12=pitch).
void yawPitchCntrlUpdateMergePitch(::gamecore::YawPitchCntrl* yp, float pitch);
// 0x4010CA80: apply raw offset YAW (a0=yp, a1=scaled weights, f12=yaw).
void yawPitchCntrlUpdateOffsetYaw(::gamecore::YawPitchCntrl* yp, const float* scaled, float yaw);
// 0x4010CC38: apply raw offset PITCH (a0=yp, a1=scaled weights, f12=pitch).
void yawPitchCntrlUpdateOffsetPitch(::gamecore::YawPitchCntrl* yp, const float* scaled, float pitch);
}

// Adapters to the canonical enable-accessor + normalize-vector bodies.  In the
// gate TU they forward to the C++ nico_extras / ::manager:: bodies; in the
// standalone probe they return 0.
namespace gamecore {
std::uint32_t is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* p);
std::uint32_t is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* p);
}
namespace manager {
int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);  // 0x40204BA8
float GAMEUTIL_get_dist_ratio(float val, float near, float far);                          // 0x40208368
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);                   // 0x402057D0
float GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(float pitch1, float pitch2);           // 0x40205838
}

namespace gamecore {

// Exact port of is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010C4B8)
// UPGRADED: mods -- is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl is hookable
inline std::int64_t is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(float inX, float inZ, YawPitchCntrl* yp) {
    AOM_MOD_HOOK(is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl, inX, inZ, yp);
    // sp+0 is a 16-byte vector (inX, inZ, 0, 0), normalized in place (a0 == a2 == sp).
    alignas(16) float norm[4] = {inX, inZ, 0.0f, 0.0f};

    // s1/s2 stack slots: result_x, result_y. Default = the raw input.
    float result_x = inX;  // 0x4010c680 fall-through path: result_x = inX (f21)
    float result_y = inZ;  // result_y = inZ (f20)

    std::int64_t ok =
        ::manager::GAMEUTIL_check_and_get_normalize_vector(norm, nullptr, norm);  // 0x4010c500 (a1=0 -> outLen null)
    if (ok == 1) {                                                                // 0x4010c50c
        // |norm.x|, |norm.y|  (0x4010c514 .. 0x4010c534)
        float abs_x = (norm[0] < 0.0f) ? -norm[0] : norm[0];
        float abs_y = (norm[1] < 0.0f) ? -norm[1] : norm[1];

        // max_comp = max(|norm.x|, |norm.y|), taken as the abs of the winning
        // RAW component (0x4010c538 .. 0x4010c56c).
        float max_comp = abs_x;
        if (abs_x < abs_y) {
            max_comp = norm[1];
            if (max_comp < 0.0f)
                max_comp = -max_comp;
        }

        float inv = ::vu0::ps2_div(1.0f, max_comp);
        result_x = inv * inX;
        result_y = inv * inZ;

        // Clamp result_x to [-1,+1] (0x4010c598 .. 0x4010c604).
        if (result_x < 0.0f) {
            if (result_x < -1.0f)
                result_x = -1.0f;
        } else if (1.0f < result_x) {
            result_x = 1.0f;
        }

        // Clamp result_y to [-1,+1] (0x4010c608 .. 0x4010c684).
        if (result_y < 0.0f) {
            if (result_y < -1.0f)
                result_y = -1.0f;
        } else if (1.0f < result_y) {
            result_y = 1.0f;
        }
    }

    // Gate check (0x4010c684 .. 0x4010c6b8).  v1 = yp->+0xCC.
    float fres;
    std::int32_t flag_cc = yp->enableBaseYawRot;
    std::int32_t flag_30 = yp->tempStopBaseRotFlag;
    std::int32_t flag_34 = yp->yawAtMax;
    std::int32_t flag_38 = yp->yawAtMin;
    if (flag_cc == 1 && flag_30 == 0 && (flag_34 == 1 || flag_38 == 1)) {
        // f12 = |result_x| (s1 slot, 0x4010c6a0 reloaded from stack 16(sp)).
        float abs_rx = (result_x < 0.0f) ? -result_x : result_x;        // 0x4010c6bc .. c6c8
        float near = yp->inputBorderParam1;                             // f13
        fres = ::manager::GAMEUTIL_get_dist_ratio(abs_rx, near, 1.0f);  // f14 = 1.0 ; 0x4010c6d4
    } else {
        fres = 0.0f;  // 0x4010c6e8
    }

    return (0.0f < fres) ? 1 : 0;  // 0x4010c6f0 .. c6fc
}

inline float update_base_yaw_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp) {
    if (static_cast<std::int32_t>(::gamecore::is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(yp)) != 1) {  // 0x4010d0f0
        return 0.0f;  // f0 = 0.0 (0x4010d0ec)
    }
    float* p = &yp->baseYaw;
    float curBaseYaw = *p;  // 0x4010d0f8: f20 = yp->+0x5C
    // 0x4010d100: f0 = DD70(yp, f12=curBaseYaw, f13=value, f14=curBaseYaw).
    float newBaseYaw = yawPitchCntrlIntegrateBaseYaw(yp, curBaseYaw, value, curBaseYaw);
    *p = newBaseYaw;  // 0x4010d10c: yp->+0x5C = new
    // 0x4010d120 tail: get_move_radi_from_yaw1_to_yaw2(f12=curBaseYaw, f13=newBaseYaw).
    return ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(curBaseYaw, newBaseYaw);
}

inline float update_base_pitch_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp) {
    if (static_cast<std::int32_t>(::gamecore::is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(yp)) != 1) {  // 0x4010d168
        return 0.0f;
    }
    float* p = &yp->basePitch;
    float curBasePitch = *p;  // 0x4010d170: f20 = yp->+0x68
    // 0x4010d178: f0 = DCF0(yp, f12=curBasePitch, f13=value, f14=curBasePitch).
    float newBasePitch = yawPitchCntrlIntegrateBasePitch(yp, curBasePitch, value, curBasePitch);
    *p = newBasePitch;  // 0x4010d184: yp->+0x68 = new
    // 0x4010d198 tail: get_move_radi_from_pitch1_to_pitch2(f12=curBasePitch, f13=newBasePitch).
    return ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(curBasePitch, newBasePitch);
}

// Exact port of doit_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D678)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010CF58 -- the offset merge weights are scaled by yp+0x138 / +0x13C
// UPGRADED: mods -- doit_nico_yaw_pitch_cntrl is hookable
inline void doit_nico_yaw_pitch_cntrl(float inX, float inZ, YawPitchCntrl* yp) {
    AOM_MOD_HOOK(doit_nico_yaw_pitch_cntrl, inX, inZ, yp);
    if (yp->doing != 1)
        return;

    inZ = -inZ;  // always
    const float yawRatio = yp->effectiveRatioYaw, pitchRatio = yp->effectiveRatioPitch;
    const float* const yawWeights = &yp->baseYawParam0;
    const float* const pitchWeights = &yp->basePitchParam0;
    float scaled[8];  // sp+0: the yaw weights yp+0xD0..0xDC, then the pitch weights yp+0xEC..0xF8
    for (int i = 0; i < 4; ++i) {
        scaled[i] = yawRatio * yawWeights[i];
        scaled[4 + i] = pitchRatio * pitchWeights[i];
    }
    if (yp->reverseInputYawFlag == 1)
        inX = -inX;  // 0x4010cf7c/cf84
    if (yp->reverseInputPitchFlag == 1)
        inZ = -inZ;  // 0x4010cf88/cf90 (beql)

    float yaw, pitch;
    yawPitchCntrlInputToYawPitch(inX, inZ, &yaw, &pitch);  // 0x4010cf94 -> slot0,slot1
    yawPitchCntrlPushInputHistory(yp, yaw, pitch);         // 0x4010cfa4

    float meanYaw, meanPitch;
    yawPitchCntrlGetMeanInputHistory(&meanYaw, &meanPitch, yp);  // 0x4010cfb4 -> slot2,slot3

    yawPitchCntrlUpdateMergeYaw(yp, meanYaw);      // 0x4010cfc0 (f12=slot2)
    yawPitchCntrlUpdateMergePitch(yp, meanPitch);  // 0x4010cfcc (f12=slot3)
    yawPitchCntrlUpdateOffsetYaw(yp, scaled, yaw);
    yawPitchCntrlUpdateOffsetPitch(yp, scaled, pitch);
}

}  // namespace gamecore

#include <cstdint>

namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
float GAMEUTIL_get_dist_ratio(float val, float near, float far);
float GAMEUTIL_get_difference_value(float a, float b, int mode);
float GAMEUTIL_get_increase_value(float value, float increment, int mode);
}

namespace manager {
inline void GAMEUTIL_get_spring_interpolate_value3D_extend(float* out, float* current, const float* target,
                                                           const int* modeArr, float springK, float springRange,
                                                           float threshold, float K);  // game_util/local.h, 0x40207C98
}

namespace gamecore {
// ---- LANE-L clamp/merge leaves (gamecore::) ----
//   The ring forward-declares these as extern-C
//   under SHORTER names; the (4) block forwards those C names to these bodies.
float getClampedMaxYaw(YawPitchCntrl* yp, float value);    // 0x4010D918
float getClampedMinYaw(YawPitchCntrl* yp, float value);    // 0x4010D9C0
float getClampedPitchMax(YawPitchCntrl* yp, float value);  // 0x4010DA60
float getClampedPitchMin(YawPitchCntrl* yp, float value);  // 0x4010DAA0
float yawPitchCntrlMergeInterp(std::int32_t* outDirFlag, MoveAngleWork* moveAngleCtx, float nearBorder, float farBorder,
                               float value, float baseAngle, float loLimit, float hiTarget,
                               float loTarget);  // 0x4010D7C8

void doit_nico_yaw_pitch_cntrl(float inX, float inZ, YawPitchCntrl* yp);       // 0x4010CF58
float update_base_yaw_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);    // 0x4010D0C8
float update_base_pitch_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);  // 0x4010D140
std::int64_t is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(float inX, float inZ,
                                                                    YawPitchCntrl* yp);  // 0x4010C4B8
}
