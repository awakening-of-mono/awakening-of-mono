#pragma once

#include "interp_ratio_cntrl_struct.h"

// --- Simple accessor wrappers ---

// Exact port of GAMEUTIL_get_hope_value_interp_value_cntrl (PREVIEW MANAGER 0x402091B0):
// UPGRADED: mods -- GAMEUTIL_get_hope_value_interp_value_cntrl is hookable
inline float GAMEUTIL_get_hope_value_interp_value_cntrl(const uint8_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_get_hope_value_interp_value_cntrl, ctrl);
    return reinterpret_cast<const ::manager::InterpValueCntrl*>(ctrl)->hopeValue;
}

// Exact port of GAMEUTIL_get_interp_value_interp_value_cntrl (PREVIEW MANAGER 0x402091A8):
// UPGRADED: mods -- GAMEUTIL_get_interp_value_interp_value_cntrl is hookable
inline float GAMEUTIL_get_interp_value_interp_value_cntrl(const uint8_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_value_interp_value_cntrl, ctrl);
    return reinterpret_cast<const ::manager::InterpValueCntrl*>(ctrl)->currentValue;
}

// Exact port of GAMEUTIL_doit_interp_value_cntrl (PREVIEW MANAGER 0x402090F8)
// UPGRADED: mods -- GAMEUTIL_doit_interp_value_cntrl is hookable
// UNRECOVERABLE: where f12 (target) sits relative to a0 (work) / a1 (ratioCtrl) in the C list -- the
//   EABI GPR and FP pools are independent.  CHOICE: pointers first, as GAMEUTIL_reset_interp_value_cntrl.
inline float GAMEUTIL_doit_interp_value_cntrl(uint8_t* work, const uint8_t* ratioCtrl, float target) {
    AOM_MOD_HOOK(GAMEUTIL_doit_interp_value_cntrl, work, ratioCtrl, target);
    float* const v = reinterpret_cast<float*>(work);
    const int32_t* const rc = reinterpret_cast<const int32_t*>(ratioCtrl);
    if (rc[0] != 1) {  // 0x4005910c
        v[2] = target;
        v[0] = target;
        v[1] = target;  // 0x4005918c
        return GAMEUTIL_get_interp_value_interp_value_cntrl(work);
    }
    if (rc[2] == 1)  // 0x40059118 bnel
        v[0] = v[1];
    v[2] = target;
    const float r = reinterpret_cast<const float*>(ratioCtrl)[4];
    const float prev = v[0];
    float out;
    if (r <= 0.0f) {  // 0x40059138
        out = prev;
    } else if (1.0f <= r) {  // 0x4005914c
        out = target;
    } else if (target == prev) {  // 0x40059158 bc1tl
        out = target;
    } else {
        out = ::vu0::ps2_fadd(::vu0::ps2_fmul(r, target),
                              ::vu0::ps2_fmul(::vu0::ps2_fsub(1.0f, r), prev));  // 0x40059164..70
    }
    v[1] = out;
    return GAMEUTIL_get_interp_value_interp_value_cntrl(work);  // 0x4005919c tail
}

// Exact port of GAMEUTIL_get_interp_ratio_interp_ratio_cntrl (PREVIEW MANAGER 0x40208F90).
// UPGRADED: mods -- GAMEUTIL_get_interp_ratio_interp_ratio_cntrl is hookable
// Same two-instruction body is also tracked as GAMEUTIL_get_interp_ratio_interp_ratio_cntrl (0x40208310):
//   Returns the interpolation ratio at +0x10.
inline float GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(const uint8_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_ratio_interp_ratio_cntrl, ctrl);
    return reinterpret_cast<const ::manager::InterpRatioCntrl*>(ctrl)->ratio;
}

// Exact port of GAMEUTIL_get_interp_timer_interp_ratio_cntrl (PREVIEW MANAGER 0x40208F98):
// UPGRADED: mods -- GAMEUTIL_get_interp_timer_interp_ratio_cntrl is hookable
inline float GAMEUTIL_get_interp_timer_interp_ratio_cntrl(const uint8_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_timer_interp_ratio_cntrl, ctrl);
    return reinterpret_cast<const ::manager::InterpRatioCntrl*>(ctrl)->timer;
}

// Exact port of GAMEUTIL_doit_interp_ratio_cntrl (PREVIEW MANAGER 0x40207F50)
// UPGRADED: mods -- GAMEUTIL_doit_interp_ratio_cntrl is hookable
inline float GAMEUTIL_doit_interp_ratio_cntrl(float deltaTime, int32_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_doit_interp_ratio_cntrl, deltaTime, ctrl);
    float* const f = reinterpret_cast<float*>(ctrl);
    if (ctrl[0] != 1) {  // 0x40207F58 bnel -> 0x40208030
        ctrl[2] = 1;
        f[4] = 1.0f;
        f[3] = 0.0f;
        return 1.0f;
    }
    float timer = f[3];
    if (0.0f < timer)
        ctrl[2] = 0;  // 0x40207F68 / 0x40207F70
    if (0.0f <= deltaTime) {
        timer = timer + deltaTime;  // 0x40207F84
    } else {
        timer = timer + deltaTime * f[7];  // 0x40207F88 / 0x40207F8C
    }
    f[3] = timer;
    const float start = f[5];
    const float end = start + f[6];
    if (ctrl[1] == 1) {  // 0x40207F9C
        if (timer < 0.0f) {
            timer = 0.0f;
            f[3] = timer;
        }
        if (end < timer) {
            timer = end;
            f[3] = timer;
        }
    }
    float ratio;
    if (timer <= start) {  // 0x40207FE8
        ratio = 0.0f;
    } else if (end <= timer) {  // 0x40207FFC
        ratio = 1.0f;
    } else {
        ratio = ::vu0::ps2_div(timer - start, end - start);  // 0x40208020
    }
    f[4] = ratio;
    return ratio;
}

// Exact port of GAMEUTIL_constructor_interp_ratio_cntrl (PREVIEW MANAGER 0x40208F08)
// UPGRADED: mods -- GAMEUTIL_constructor_interp_ratio_cntrl is hookable
inline void GAMEUTIL_constructor_interp_ratio_cntrl(uint8_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_interp_ratio_cntrl, ctrl);
    int32_t* const w = reinterpret_cast<int32_t*>(ctrl);
    w[3] = 0;  // 0x40058f18
    w[2] = 1;
    w[0] = 1;
    w[1] = 0;
    w[4] = 0;
    // f12 is `lwc1 f12,12(v0)` (0x40058f24): the timer word just zeroed, read back as the start.
    GAMEUTIL_set_param_interp_ratio_cntrl(ctrl, reinterpret_cast<const float*>(ctrl)[3], 1.0f);  // 0x40058f3c
}

// Exact port of GAMEUTIL_reset_interp_ratio_cntrl (PREVIEW MANAGER 0x40208F48):
// UPGRADED: mods -- GAMEUTIL_reset_interp_ratio_cntrl is hookable
inline void GAMEUTIL_reset_interp_ratio_cntrl(int32_t* ctrl) {
    AOM_MOD_HOOK(GAMEUTIL_reset_interp_ratio_cntrl, ctrl);
    ctrl[2] = 1;
    ctrl[3] = 0;
    ctrl[4] = (ctrl[0] == 1) ? 0 : 0x3F800000;  // 0 or 1.0f
}
