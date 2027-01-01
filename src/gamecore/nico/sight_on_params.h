#pragma once
#include "nico_script_funcs_decls.h"
#include "sight_on_work_struct.h"
#include "yaw_pitch_cntrl.h"
#include "../camera/camera_options_backend.h"

namespace gamecore {
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);  // horse/gameutil_get_riding_horse_object.h

// Exact port of set_parameter_nico_sight_on (RETAIL GAMECORE 0x4016E590)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401646F8 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: AOM_CAM_AIM_TURNS_PLAYER -- riding, +0x290 (the mounted sword's) keeps the base-yaw speeds, so the stick turns its aim and the aim camera as the mounted bow's do
// UPGRADED: coop -- a passenger's raised sword keeps them too
inline void set_parameter_nico_sight_on(
    float lookHeight,          // f12, stored unscaled -> offset 0x29c
    float centerYawOfsMinDeg,  // degrees -> radians, -> offset 0x2a0
    float centerYawOfsMaxDeg,  // degrees -> radians, -> offset 0x2a4
    float posSideYawOfsDeg,    // degrees -> radians, -> offset 0x2a8
    float negSideYawOfsDeg,    // degrees -> radians, -> offset 0x2ac
    float yawBandPosDeg,       // degrees -> radians, -> offset 0x2b0
    float yawBandNegDeg,       // degrees -> radians, -> offset 0x2b4
    float yawLimitCenterDeg,   // degrees -> radians, -> offset 0x2c4
    char* sightOnWork,         // base pointer (AIWork)
    int turnBodyToAim,         // -> offset 0x290
    int aimTurnMode,           // -> offset 0x294
    int invertYawComp,         // -> offset 0x298
    int yawLimitOn,            // -> offset 0x2b8
    int useAltPosLimit,        // -> offset 0x2bc (700 decimal)
    int useAltNegLimit,        // -> offset 0x2c0
    int enableBaseYawRot,      // t3 -> s2 (40164728) -> a1 of both set_base_yaw calls (401649d4 / 40164a00)
    float yawPosLimitAltDeg,   // degrees -> radians, combined with yawLimitCenterDeg -> offset 0x2c8
    float yawNegLimitAltDeg,   // degrees -> radians, -> offset 0x2cc
    float yawPosLimitDeg,      // degrees -> radians, -> offset 0x2d0
    float yawNegLimitDeg,      // degrees -> radians, -> offset 0x2d4
    // 40164994 `lwc1 f13,16(sp)` and 40164788 `lwc1 f27,312(sp)` -> 40164984 `mov.s f15,f27`:
    // both reach 0x4010C788 in the FP pool.
    float inputBorder1,  // passed to set_yaw_pitch_input_border_parameter
    float inputBorder3,  // passed to set_yaw_pitch_input_border_parameter
    // 4016499c..401649b8 load f12..f19 for 0x4010C7A0 from these (sp_in+0x30..+0x68), and
    // 401649c0 `swc1 f26,0(sp)` -- the jal's delay slot -- passes the ninth (sp_in+0x70).
    float offsetYawBaseDeg,             // passed to set_offset_yaw_parameter (f12)
    float offsetYawMaxDeltaDeg,         // f13
    float offsetYawMinDeltaDeg,         // f14
    float offsetYawInitVelocityDeg,     // f15
    float offsetYawAccelDeg,            // f16
    float offsetYawSlowDownAngleDeg,    // f17
    float offsetYawSlowDownPower,       // f18
    float offsetYawMaxVelocityDeg,      // f19
    float offsetYawSlowMaxVelocityDeg,  // the ninth, on the callee's stack
    // 401649d0..401649e8 load these with `lwc1` (44/48/52/56(sp)) and 401649dc/e4 take the last
    // two from f30/f29, themselves `lwc1`-loaded at 40164824/30.  Six floats, as at 0x4010C9F0.
    float baseYawParam0Deg,  // passed to set_base_yaw_parameter (conditional)
    float baseYawParam1Deg,  // passed to set_base_yaw_parameter (conditional)
    float baseYawParam2Deg,  // passed to set_base_yaw_parameter (conditional)
    float baseYawParam3Deg,  // passed to set_base_yaw_parameter (conditional)
    float baseYawParam4Deg,  // passed to set_base_yaw_parameter
    float baseYawParam5,     // passed to set_base_yaw_parameter
    // 40164a20..40164a40 load f13..f19 for 0x4010C8A8 from these (sp_in+0xA8..+0xD8); f12 is
    // zero (40164a44 `mtc1 zero,f12`) and 40164a4c `swc1 f0,0(sp)` passes the ninth (sp_in+0xE0).
    float offsetPitchMaxDeltaDeg,         // passed to set_offset_pitch_parameter (f13)
    float offsetPitchMinDeltaDeg,         // f14
    float offsetPitchInitVelocityDeg,     // f15
    float offsetPitchAccelDeg,            // f16
    float offsetPitchSlowDownAngleDeg,    // f17
    float offsetPitchSlowDownPower,       // f18
    float offsetPitchMaxVelocityDeg,      // f19
    float offsetPitchSlowMaxVelocityDeg,  // the ninth, on the callee's stack
    int enableBasePitchRot,               // 40164848 `lw s3,504(sp)` (sp_in+0xE8) -> a1 of set_base_pitch (40164a58)
    float basePitchParam0Deg,             // passed to set_base_pitch_parameter
    float basePitchParam1Deg,             // passed to set_base_pitch_parameter
    float basePitchParam2Deg,             // passed to set_base_pitch_parameter
    float basePitchParam3Deg,             // passed to set_base_pitch_parameter
    float basePitchParam4Deg,             // passed to set_base_pitch_parameter
    float basePitchParam5                 // passed to set_base_pitch_parameter
) {
    constexpr float DEG_TO_RAD = 0x1.1df46ap-6f;  // 0x3C8EFA35

    SightOnWork* const w = reinterpret_cast<SightOnWork*>(sightOnWork);
    float centerYawRad = yawLimitCenterDeg * DEG_TO_RAD;

    w->centerYawOfsMin = centerYawOfsMinDeg * DEG_TO_RAD;
    w->turnBodyToAim = turnBodyToAim;
    w->aimTurnMode = aimTurnMode;
    w->invertYawComp = invertYawComp;
    w->yawLimitOn = yawLimitOn;
    w->useAltPosLimit = useAltPosLimit;
    w->useAltNegLimit = useAltNegLimit;
    w->negSideYawOfs = negSideYawOfsDeg * DEG_TO_RAD;
    w->yawBandPos = yawBandPosDeg * DEG_TO_RAD;
    w->yawLimitCenter = centerYawRad;
    w->yawBandNeg = yawBandNegDeg * DEG_TO_RAD;
    w->centerYawOfsMax = centerYawOfsMaxDeg * DEG_TO_RAD;
    w->posSideYawOfs = posSideYawOfsDeg * DEG_TO_RAD;
    w->lookHeight = lookHeight;

    w->yawPosLimitAlt = ::manager::GAMEUTIL_increase_yaw(centerYawRad, yawPosLimitAltDeg * DEG_TO_RAD, nullptr);
    w->yawNegLimitAlt = ::manager::GAMEUTIL_increase_yaw(w->yawLimitCenter, yawNegLimitAltDeg * DEG_TO_RAD, nullptr);
    // 40164818 `mul.s f23,f23,f21` then 40164950 `div.s f13,f23,f20`: one conversion, like its
    // three neighbours (the previous spelling divided by 180 a second time).
    w->yawPosLimit = ::manager::GAMEUTIL_increase_yaw(w->yawLimitCenter, yawPosLimitDeg * DEG_TO_RAD, nullptr);
    w->yawNegLimit = ::manager::GAMEUTIL_increase_yaw(w->yawLimitCenter, yawNegLimitDeg * DEG_TO_RAD, nullptr);

    YawPitchCntrl* const yawPitchBase_i = &w->yawPitchCntrl;
    // 40164988/8c `mov.s f12,f31` / `mov.s f14,f31`, and f31 is 0.0f (40164868 `mtc1 zero,f31`).
    set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl(0.0f, inputBorder1, 0.0f, inputBorder3, yawPitchBase_i);
    set_offset_yaw_parameter_nico_yaw_pitch_cntrl(offsetYawBaseDeg, offsetYawMaxDeltaDeg, offsetYawMinDeltaDeg,
                                                  offsetYawInitVelocityDeg, offsetYawAccelDeg,
                                                  offsetYawSlowDownAngleDeg, offsetYawSlowDownPower,
                                                  offsetYawMaxVelocityDeg, yawPitchBase_i, offsetYawSlowMaxVelocityDeg);

    const std::int32_t horse = w->charaObj != 0 ? GAMEUTIL_get_riding_horse_object(w->charaObj) : 0;
    if (w->turnBodyToAim == 0 || (::gamecore::CameraOptionsBackend::aimTurnsPlayer() && horse != 0) ||
        ::aom_coopPillion(static_cast<std::int32_t>(w->charaObj), horse)) {
        set_base_yaw_parameter_nico_yaw_pitch_cntrl(baseYawParam0Deg, baseYawParam1Deg, baseYawParam2Deg,
                                                    baseYawParam3Deg, baseYawParam4Deg, baseYawParam5, yawPitchBase_i,
                                                    enableBaseYawRot);
    } else {
        // 40164a10/14/1c copy f12 into f13/f14/f15, and 401649cc set f12 = f31, which
        // 40164868 `mtc1 zero,f31` makes 0.0f -- so all four leading angles really are zero.
        set_base_yaw_parameter_nico_yaw_pitch_cntrl(0.0f, 0.0f, 0.0f, 0.0f, baseYawParam4Deg, baseYawParam5,
                                                    yawPitchBase_i, enableBaseYawRot);
    }

    set_offset_pitch_parameter_nico_yaw_pitch_cntrl(
        0.0f, offsetPitchMaxDeltaDeg, offsetPitchMinDeltaDeg, offsetPitchInitVelocityDeg, offsetPitchAccelDeg,
        offsetPitchSlowDownAngleDeg, offsetPitchSlowDownPower, offsetPitchMaxVelocityDeg, yawPitchBase_i,
        offsetPitchSlowMaxVelocityDeg);
    set_base_pitch_parameter_nico_yaw_pitch_cntrl(basePitchParam0Deg, basePitchParam1Deg, basePitchParam2Deg,
                                                  basePitchParam3Deg, basePitchParam4Deg, basePitchParam5,
                                                  yawPitchBase_i, enableBasePitchRot);
    set_max_min_pitch_parameter_nico_yaw_pitch_cntrl(80.0f, -80.0f, yawPitchBase_i);  // 0x42a00000, 0xc2a00000
}

// Exact port of set_option_parameter_nico_sight_on (PREVIEW GAMECORE 0x40164AD8)
// UPGRADED: mods -- set_option_parameter_nico_sight_on is hookable
inline void set_option_parameter_nico_sight_on(float effectiveRatio, int sightOnAddr, uint64_t reverseYaw,
                                               uint64_t reversePitch) {
    AOM_MOD_HOOK(set_option_parameter_nico_sight_on, effectiveRatio, sightOnAddr, reverseYaw, reversePitch);
    sightOnAddr = sightOnAddr + 0xc;
    YawPitchCntrl* const yp = ::kernel::ps2mem::ps2ptr<YawPitchCntrl>(static_cast<uint32_t>(sightOnAddr));
    set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl(
        yp,
        static_cast<uint32_t>(reverseYaw));  // a1, forwarded unchanged (0x40164AF8)
    set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl(yp, static_cast<uint32_t>(reversePitch));
    set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl(effectiveRatio, yp);
    set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl(effectiveRatio, yp);
}

// Exact port of get_ofst_yaw_nico_sight_on (RETAIL GAMECORE 0x4016EA88)
// UPGRADED: mods -- get_ofst_yaw_nico_sight_on is hookable
inline float get_ofst_yaw_nico_sight_on(const char* sightOnWork) {
    AOM_MOD_HOOK(get_ofst_yaw_nico_sight_on, sightOnWork);
    return reinterpret_cast<const SightOnWork*>(sightOnWork)->spring22C.value;
}

// Exact port of get_ofst_pitch_nico_sight_on (PREVIEW GAMECORE 0x40164C88):
// UPGRADED: mods -- get_ofst_pitch_nico_sight_on is hookable
inline float get_ofst_pitch_nico_sight_on() {
    AOM_MOD_HOOK(get_ofst_pitch_nico_sight_on);
    return 0.0f;
}

// Exact port of get_base_yaw_nico_sight_on (PREVIEW GAMECORE 0x40164C98):
// UPGRADED: mods -- get_base_yaw_nico_sight_on is hookable
inline float get_base_yaw_nico_sight_on(const char* basePtr) {
    AOM_MOD_HOOK(get_base_yaw_nico_sight_on, basePtr);
    return reinterpret_cast<const SightOnWork*>(basePtr)->spring250.value[0];
}

// Exact port of get_base_pitch_nico_sight_on (PREVIEW GAMECORE 0x40164CF8):
// UPGRADED: mods -- get_base_pitch_nico_sight_on is hookable
inline float get_base_pitch_nico_sight_on(const char* basePtr) {
    AOM_MOD_HOOK(get_base_pitch_nico_sight_on, basePtr);
    return reinterpret_cast<const SightOnWork*>(basePtr)->spring250.value[1];
}

// Exact port of get_snipe_position_nico_sight_on (PREVIEW GAMECORE 0x40164D68):
// UPGRADED: mods -- get_snipe_position_nico_sight_on is hookable
inline void get_snipe_position_nico_sight_on(float* outVec4, const char* basePtr) {
    AOM_MOD_HOOK(get_snipe_position_nico_sight_on, outVec4, basePtr);
    const float* src = reinterpret_cast<const SightOnWork*>(basePtr)->snipePosition;
    outVec4[0] = src[0];
    outVec4[1] = src[1];
    outVec4[2] = src[2];
    outVec4[3] = src[3];
}

// Exact port of get_predict_hit_position_nico_sight_on (PREVIEW GAMECORE 0x40164D78)
// UPGRADED: mods -- get_predict_hit_position_nico_sight_on is hookable
inline int32_t get_predict_hit_position_nico_sight_on(float* outVec4, const char* basePtr) {
    AOM_MOD_HOOK(get_predict_hit_position_nico_sight_on, outVec4, basePtr);
    const SightOnWork* const w = reinterpret_cast<const SightOnWork*>(basePtr);
    const float* src = w->predictHitPosition;
    outVec4[0] = src[0];
    outVec4[1] = src[1];
    outVec4[2] = src[2];
    outVec4[3] = src[3];
    return w->predictHitFound;
}
}  // namespace gamecore
