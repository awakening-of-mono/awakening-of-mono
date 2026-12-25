#pragma once
#include "nico_script_funcs_decls.h"
#include "yaw_pitch_cntrl_struct.h"

namespace manager {
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);
inline float GAMEUTIL_increase_pitch(float current, float delta, float upperLimit, float lowerLimit,
                                     int32_t* changeFlag, int32_t applyLimits);
inline int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);
inline float GAMEUTIL_get_dist_ratio(float val, float near, float far);
}
extern "C" void GAMEUTIL_set_parameter_move_angle(float p0, float p1, float p2, float p3, float p4, float p5,
                                                  ::gamecore::MoveAngleWork* outStruct);

namespace gamecore {
// Exact port of set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010C788)
// UPGRADED: mods -- set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl is hookable
inline void set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl(float inputBorder0, float inputBorder1,
                                                                      float inputBorder2, float inputBorder3,
                                                                      YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl, inputBorder0, inputBorder1, inputBorder2,
                 inputBorder3, cntrl);
    cntrl->inputBorderParam3 = inputBorder3;
    cntrl->inputBorderParam0 = inputBorder0;
    cntrl->inputBorderParam1 = inputBorder1;
    cntrl->inputBorderParam2 = inputBorder2;
}

// Exact port of set_offset_yaw_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D070)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C7A0 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- set_offset_yaw_parameter_nico_yaw_pitch_cntrl is hookable
// UNRECOVERABLE: where the one GPR argument (a0, the work pointer) sits among the nine FP
//   arguments (f12..f19, and a tenth slot at the caller's sp+0: 4010d0d8 `lwc1 f26,80(sp)`) --
//   PS2 EABI draws GPR and FP arguments from independent pools, so every ordering compiles to
//   the same code.  CHOICE: the eight register floats, then the pointer, then the stack float.
//   Tie-breaker: both call sites and every sibling setter in this file already put the work
//   pointer after the register floats.
inline void set_offset_yaw_parameter_nico_yaw_pitch_cntrl(float baseDeg, float maxDeltaDeg, float minDeltaDeg,
                                                          float initVelocityDeg, float accelDeg, float slowDownAngleDeg,
                                                          float slowDownPower, float maxVelocityDeg,
                                                          YawPitchCntrl* cntrl, float slowMaxVelocityDeg) {
    AOM_MOD_HOOK(set_offset_yaw_parameter_nico_yaw_pitch_cntrl, baseDeg, maxDeltaDeg, minDeltaDeg, initVelocityDeg,
                 accelDeg, slowDownAngleDeg, slowDownPower, maxVelocityDeg, cntrl, slowMaxVelocityDeg);
    const float d2r = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const float rad1 = baseDeg * d2r;
    cntrl->offsetYawBase = rad1;
    cntrl->offsetYawMax = ::manager::GAMEUTIL_increase_yaw(rad1, maxDeltaDeg * d2r, nullptr);
    cntrl->offsetYawMin = ::manager::GAMEUTIL_increase_yaw(cntrl->offsetYawBase, minDeltaDeg * d2r, nullptr);
    ::GAMEUTIL_set_parameter_move_angle(initVelocityDeg, accelDeg, slowDownAngleDeg, slowDownPower, maxVelocityDeg,
                                        slowMaxVelocityDeg, &cntrl->yawMoveAngle);
}

// Exact port of set_offset_pitch_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D140)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C8A8 -- one multiply by 0x3C8EFA35, and the pitch limits are +-0x3FBDE44E
// UPGRADED: mods -- set_offset_pitch_parameter_nico_yaw_pitch_cntrl is hookable
// UNRECOVERABLE: same GPR-vs-FP ordering as the yaw twin above (a0 and f12..f19 plus the stack
//   float at 4010d1d4 `lwc1 f28,96(sp)`); same choice, same tie-breaker.
inline void set_offset_pitch_parameter_nico_yaw_pitch_cntrl(float baseDeg, float maxDeltaDeg, float minDeltaDeg,
                                                            float initVelocityDeg, float accelDeg,
                                                            float slowDownAngleDeg, float slowDownPower,
                                                            float maxVelocityDeg, YawPitchCntrl* cntrl,
                                                            float slowMaxVelocityDeg) {
    AOM_MOD_HOOK(set_offset_pitch_parameter_nico_yaw_pitch_cntrl, baseDeg, maxDeltaDeg, minDeltaDeg, initVelocityDeg,
                 accelDeg, slowDownAngleDeg, slowDownPower, maxVelocityDeg, cntrl, slowMaxVelocityDeg);
    const float d2r = 0x1.1df46ap-6f;        // 0x3C8EFA35
    const float pitchMax = 0x1.7bc89cp+0f;   // 0x3FBDE44E
    const float pitchMin = -0x1.7bc89cp+0f;  // 0xBFBDE44E
    const float rad1 = baseDeg * d2r;
    cntrl->offsetPitchBase = rad1;
    cntrl->offsetPitchMax = ::manager::GAMEUTIL_increase_pitch(rad1, maxDeltaDeg * d2r, pitchMax, pitchMin, nullptr, 0);
    cntrl->offsetPitchMin =
        ::manager::GAMEUTIL_increase_pitch(cntrl->offsetPitchBase, minDeltaDeg * d2r, pitchMax, pitchMin, nullptr, 0);
    ::GAMEUTIL_set_parameter_move_angle(initVelocityDeg, accelDeg, slowDownAngleDeg, slowDownPower, maxVelocityDeg,
                                        slowMaxVelocityDeg, &cntrl->pitchMoveAngle);
}

// Exact port of set_base_yaw_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D250)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010C9F0 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- set_base_yaw_parameter_nico_yaw_pitch_cntrl is hookable
inline void set_base_yaw_parameter_nico_yaw_pitch_cntrl(float baseYawParam0Deg, float baseYawParam1Deg,
                                                        float baseYawParam2Deg, float baseYawParam3Deg,
                                                        float baseYawParam4Deg, float baseYawParam5,
                                                        YawPitchCntrl* cntrl, uint32_t enableBaseYawRot) {
    AOM_MOD_HOOK(set_base_yaw_parameter_nico_yaw_pitch_cntrl, baseYawParam0Deg, baseYawParam1Deg, baseYawParam2Deg,
                 baseYawParam3Deg, baseYawParam4Deg, baseYawParam5, cntrl, enableBaseYawRot);
    const float d2r = 0x1.1df46ap-6f;  // 0x3C8EFA35
    cntrl->baseYawParam5 = baseYawParam5;
    cntrl->enableBaseYawRot = static_cast<int32_t>(enableBaseYawRot);
    cntrl->baseYawParam4 = baseYawParam4Deg * d2r;
    cntrl->baseYawParam0 = baseYawParam0Deg * d2r;
    cntrl->baseYawParam1 = baseYawParam1Deg * d2r;
    cntrl->baseYawParam2 = baseYawParam2Deg * d2r;
    cntrl->baseYawParam3 = baseYawParam3Deg * d2r;
}

// Exact port of set_base_pitch_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D290)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010CA78 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- set_base_pitch_parameter_nico_yaw_pitch_cntrl is hookable
inline void set_base_pitch_parameter_nico_yaw_pitch_cntrl(float basePitchParam0Deg, float basePitchParam1Deg,
                                                          float basePitchParam2Deg, float basePitchParam3Deg,
                                                          float basePitchParam4Deg, float basePitchParam5,
                                                          YawPitchCntrl* cntrl, uint32_t enableBasePitchRot) {
    AOM_MOD_HOOK(set_base_pitch_parameter_nico_yaw_pitch_cntrl, basePitchParam0Deg, basePitchParam1Deg,
                 basePitchParam2Deg, basePitchParam3Deg, basePitchParam4Deg, basePitchParam5, cntrl,
                 enableBasePitchRot);
    const float d2r = 0x1.1df46ap-6f;  // 0x3C8EFA35
    cntrl->basePitchParam5 = basePitchParam5;
    cntrl->enableBasePitchRot = static_cast<int32_t>(enableBasePitchRot);
    cntrl->basePitchParam4 = basePitchParam4Deg * d2r;
    cntrl->basePitchParam0 = basePitchParam0Deg * d2r;
    cntrl->basePitchParam1 = basePitchParam1Deg * d2r;
    cntrl->basePitchParam2 = basePitchParam2Deg * d2r;
    cntrl->basePitchParam3 = basePitchParam3Deg * d2r;
}

// Exact port of set_max_min_yaw_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D2D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010CB00 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- set_max_min_yaw_parameter_nico_yaw_pitch_cntrl is hookable
inline void set_max_min_yaw_parameter_nico_yaw_pitch_cntrl(float baseDeg, float maxDeltaDeg, float minDeltaDeg,
                                                           YawPitchCntrl* cntrl, uint32_t flag0, uint32_t flag1,
                                                           uint32_t flag2) {
    AOM_MOD_HOOK(set_max_min_yaw_parameter_nico_yaw_pitch_cntrl, baseDeg, maxDeltaDeg, minDeltaDeg, cntrl, flag0, flag1,
                 flag2);
    constexpr float DEG_TO_RAD = 0.017453292f;  // 0x3C8EFA35
    float baseRad = baseDeg * DEG_TO_RAD;
    cntrl->maxMinYawFlag0 = static_cast<int32_t>(flag0);
    cntrl->maxMinYawFlag1 = static_cast<int32_t>(flag1);
    cntrl->maxMinYawFlag2 = static_cast<int32_t>(flag2);
    cntrl->maxMinYawBase = baseRad;

    // Clamp maxDeltaDeg to max 89 degrees
    float maxDeltaClamped = (89.0f < maxDeltaDeg) ? 89.0f : maxDeltaDeg;

    // Clamp minDeltaDeg to min -89 degrees
    if (minDeltaDeg < -89.0f) {
        minDeltaDeg = -89.0f;
    }

    float yawMax = ::manager::GAMEUTIL_increase_yaw(baseRad, maxDeltaClamped * DEG_TO_RAD, nullptr);
    cntrl->maxMinYawMax = yawMax;

    float base = cntrl->maxMinYawBase;
    float yawMin = ::manager::GAMEUTIL_increase_yaw(base, minDeltaDeg * DEG_TO_RAD, nullptr);
    cntrl->maxMinYawMin = yawMin;
}

// Exact port of set_max_min_yaw_parameter_extend_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D378)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010CBE0 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- set_max_min_yaw_parameter_extend_nico_yaw_pitch_cntrl is hookable
inline void set_max_min_yaw_parameter_extend_nico_yaw_pitch_cntrl(float baseDeg, float maxDeltaDeg, float minDeltaDeg,
                                                                  float extendMaxDeg, float extendMinDeg,
                                                                  YawPitchCntrl* cntrl, uint32_t flag0, uint32_t flag1,
                                                                  uint32_t flag2) {
    AOM_MOD_HOOK(set_max_min_yaw_parameter_extend_nico_yaw_pitch_cntrl, baseDeg, maxDeltaDeg, minDeltaDeg, extendMaxDeg,
                 extendMinDeg, cntrl, flag0, flag1, flag2);
    constexpr float DEG_TO_RAD = 0.017453292f;  // 0x3C8EFA35
    float baseRad = baseDeg * DEG_TO_RAD;
    cntrl->maxMinYawFlag0 = static_cast<int32_t>(flag0);
    cntrl->maxMinYawFlag1 = static_cast<int32_t>(flag1);
    cntrl->maxMinYawFlag2 = static_cast<int32_t>(flag2);
    cntrl->maxMinYawBase = baseRad;

    // Clamp maxDeltaDeg to max 89 degrees
    float maxDeltaClamped = (89.0f < maxDeltaDeg) ? 89.0f : maxDeltaDeg;

    // Clamp minDeltaDeg to min -89 degrees
    if (minDeltaDeg < -89.0f) {
        minDeltaDeg = -89.0f;
    }

    float yawMax = ::manager::GAMEUTIL_increase_yaw(baseRad, maxDeltaClamped * DEG_TO_RAD, nullptr);
    cntrl->maxMinYawMax = yawMax;

    float base = cntrl->maxMinYawBase;
    float yawMin = ::manager::GAMEUTIL_increase_yaw(base, minDeltaDeg * DEG_TO_RAD, nullptr);
    cntrl->maxMinYawMin = yawMin;

    // Extended parameters
    float extendMaxClamped = (89.0f < extendMaxDeg) ? 89.0f : extendMaxDeg;
    if (extendMinDeg < -89.0f) {
        extendMinDeg = -89.0f;
    }

    cntrl->maxMinYawExtendMin = extendMinDeg * DEG_TO_RAD;  // 0x12c
    cntrl->maxMinYawExtendMax = extendMaxClamped * DEG_TO_RAD;
}

// Exact port of set_max_min_pitch_parameter_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D470)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010CD28 -- one multiply by 0x3C8EFA35, and the pitch limits are +-0x3FBDE44E
// UPGRADED: mods -- set_max_min_pitch_parameter_nico_yaw_pitch_cntrl is hookable
inline void set_max_min_pitch_parameter_nico_yaw_pitch_cntrl(float maxDeltaDeg, float minDeltaDeg,
                                                             YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_max_min_pitch_parameter_nico_yaw_pitch_cntrl, maxDeltaDeg, minDeltaDeg, cntrl);
    constexpr float DEG_TO_RAD = 0.017453292f;    // 0x3C8EFA35
    constexpr float PITCH_MAX = 0x1.7bc89cp+0f;   // 0x3FBDE44E
    constexpr float PITCH_MIN = -0x1.7bc89cp+0f;  // 0xBFBDE44E

    cntrl->maxMinPitchBase = 0.0f;

    float pitchMax = ::manager::GAMEUTIL_increase_pitch_limit_clip(cntrl->maxMinPitchBase, maxDeltaDeg * DEG_TO_RAD,
                                                                   PITCH_MAX, PITCH_MIN, nullptr, 0);
    cntrl->maxMinPitchMax = pitchMax;

    float pitchMin = ::manager::GAMEUTIL_increase_pitch_limit_clip(cntrl->maxMinPitchBase, minDeltaDeg * DEG_TO_RAD,
                                                                   PITCH_MAX, PITCH_MIN, nullptr, 0);
    cntrl->maxMinPitchMin = pitchMin;
}

// Exact port of set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010CE00):
// UPGRADED: mods -- set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl is hookable
inline void set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, uint32_t reverse) {
    AOM_MOD_HOOK(set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl, cntrl, reverse);
    if (static_cast<uint32_t>(cntrl->reverseInputYawFlag) != reverse) {
        cntrl->inputHistoryCount = 0;
        std::memset(cntrl->inputHistory, 0, 0x28);
        cntrl->reverseInputYawFlag = static_cast<int32_t>(reverse);
    }
}

// Exact port of set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010CE50):
// UPGRADED: mods -- set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl is hookable
inline void set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, uint32_t reverse) {
    AOM_MOD_HOOK(set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl, cntrl, reverse);
    if (static_cast<uint32_t>(cntrl->reverseInputPitchFlag) != reverse) {
        cntrl->inputHistoryCount = 0;
        std::memset(cntrl->inputHistory, 0, 0x28);
        cntrl->reverseInputPitchFlag = static_cast<int32_t>(reverse);
    }
}

// Exact port of set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010CEA0):
// UPGRADED: mods -- set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl is hookable
inline void set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl(float ratio, YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl, ratio, cntrl);
    cntrl->effectiveRatioYaw = ratio;
}

// Exact port of set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010CEA8):
// UPGRADED: mods -- set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl is hookable
inline void set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl(float ratio, YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl, ratio, cntrl);
    cntrl->effectiveRatioPitch = ratio;
}

// Exact port of set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D070)
// UPGRADED: mods -- set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl is hookable
inline void set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, uint32_t stop) {
    AOM_MOD_HOOK(set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl, cntrl, stop);
    cntrl->tempStopBaseRotFlag = static_cast<int32_t>(stop);
}

// Exact port of update_offset_yaw_pitch_another_factor_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D078).
// UPGRADED: mods -- update_offset_yaw_pitch_another_factor_nico_yaw_pitch_cntrl is hookable
inline void update_offset_yaw_pitch_another_factor_nico_yaw_pitch_cntrl(uint32_t targetYawBits,
                                                                        uint32_t targetPitchBits,
                                                                        YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(update_offset_yaw_pitch_another_factor_nico_yaw_pitch_cntrl, targetYawBits, targetPitchBits, cntrl);
    float yawMove =
        ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(cntrl->baseYaw, *reinterpret_cast<float*>(&targetYawBits));
    cntrl->offsetYaw = yawMove;

    float pitchMove = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(
        cntrl->basePitch, *reinterpret_cast<float*>(&targetPitchBits));
    cntrl->offsetPitch = pitchMove;
}

// Exact port of is_enable_base_yaw_rot_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D310):
// UPGRADED: mods -- is_enable_base_yaw_rot_nico_yaw_pitch_cntrl is hookable
inline uint32_t is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(is_enable_base_yaw_rot_nico_yaw_pitch_cntrl, cntrl);
    return static_cast<uint32_t>(cntrl->enableBaseYawRot);
}

// Exact port of is_enable_base_pitch_rot_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D318):
// UPGRADED: mods -- is_enable_base_pitch_rot_nico_yaw_pitch_cntrl is hookable
inline uint32_t is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(is_enable_base_pitch_rot_nico_yaw_pitch_cntrl, cntrl);
    return static_cast<uint32_t>(cntrl->enableBasePitchRot);
}

// Exact port of set_base_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D330):
// UPGRADED: mods -- set_base_yaw_nico_yaw_pitch_cntrl is hookable
inline void set_base_yaw_nico_yaw_pitch_cntrl(float baseYaw, YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_base_yaw_nico_yaw_pitch_cntrl, baseYaw, cntrl);
    cntrl->baseYaw = baseYaw;
}

// Exact port of set_base_pitch_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D338):
// UPGRADED: mods -- set_base_pitch_nico_yaw_pitch_cntrl is hookable
inline void set_base_pitch_nico_yaw_pitch_cntrl(float basePitch, YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(set_base_pitch_nico_yaw_pitch_cntrl, basePitch, cntrl);
    cntrl->basePitch = basePitch;
}
}  // namespace gamecore
