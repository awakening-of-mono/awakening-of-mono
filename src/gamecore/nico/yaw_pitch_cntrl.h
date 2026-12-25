#pragma once

#include "move_angle.h"
#include "yaw_pitch_cntrl_struct.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);  // MANAGER 0x40204FB0
inline float GAMEUTIL_increase_yaw_limit_clip_extend(int p1, uint32_t p2, uint32_t p3, int p4, float baseYaw,
                                                     float offsetYaw, float maxYaw,
                                                     float minYaw);  // MANAGER 0x402051C8
inline float GAMEUTIL_increase_yaw_limit_clip(int p1, int p4, float yaw, float increment, float limitA,
                                              float limitB);  // MANAGER 0x402051A8
}

namespace gamecore {

// Exact port of constructor_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010C728)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BE70 -- the degree constants are 1-2 ulp higher (0x3FB2B8C2, 0x3F5F66F2, 0x3FBDE44E, 0x3FC6D3F1)
// UPGRADED: mods -- constructYawPitchCntrl is hookable
//   The float constants are the binary's lui/ori bit patterns (0x3FB2B8C2 etc.), a few ulp from
//   the nearest decimal literal, so they are spelled as exact hex floats.
//   The memset stands for the reset_nico_yaw_pitch_cntrl call.
inline void constructYawPitchCntrl(YawPitchCntrl& ypc) {
    AOM_MOD_HOOK(constructYawPitchCntrl, ypc);
    std::memset(&ypc, 0, sizeof(ypc));
    ypc.inputBorderParam1 = 1.0f;                         // +0x70
    ypc.inputBorderParam3 = 1.0f;                         // +0x78
    ypc.offsetYawMax = 0x1.657184p+0f;                    // +0x80  = 80°
    ypc.offsetYawMin = -0x1.657184p+0f;                   // +0x84  = -80°
    GAMEUTIL_constructor_move_angle(ypc.yawMoveAngle);    // +0x88
    ypc.offsetPitchMax = 0x1.657184p+0f;                  // +0xa8  = 80°
    ypc.offsetPitchMin = -0x1.657184p+0f;                 // +0xac  = -80°
    GAMEUTIL_constructor_move_angle(ypc.pitchMoveAngle);  // +0xb0
    ypc.effectiveRatioYaw = 1.0f;                         // +0x138
    ypc.effectiveRatioPitch = 1.0f;                       // +0x13c
    ypc.baseYawParam2 = 0x1.becde4p-1f;                   // +0xd8  = 50°
    ypc.basePitchParam0 = 0x1.657184p-4f;                 // +0xec  = 5°
    ypc.basePitchParam1 = 0x1.657184p-3f;                 // +0xf0  = 10°
    ypc.basePitchParam2 = 0x1.0c1522p-1f;                 // +0xf4  = 30°
    ypc.basePitchParam3 = 0x1.657184p-1f;                 // +0xf8  = 40°
    ypc.basePitchParam4 = 0x1.657184p-2f;                 // +0xfc  = 20°
    ypc.basePitchParam5 = 0x1.999998p-1f;                 // +0x100 = 0.8
    ypc.maxMinPitchMax = 0x1.7bc89cp+0f;                  // +0x120 = 85°
    ypc.maxMinPitchMin = -0x1.7bc89cp+0f;                 // +0x124 = -85°
    ypc.maxMinYawExtendMax = 0x1.8da7e2p+0f;              // +0x128 = 89°
    ypc.maxMinYawExtendMin = -0x1.8da7e2p+0f;             // +0x12c = -89°
    ypc.baseYawParam0 = 0x1.657184p-4f;                   // +0xd0  = 5°
    ypc.baseYawParam1 = 0x1.657184p-3f;                   // +0xd4  = 10°
    ypc.baseYawParam3 = 0x1.657184p-1f;                   // +0xdc  = 40°
    ypc.baseYawParam4 = 0x1.657184p-2f;                   // +0xe0  = 20°
    ypc.baseYawParam5 = 0x1.999998p-1f;                   // +0xe4  = 0.8
}

// Exact port of begin_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010CEC0)
// UPGRADED: mods -- begin_nico_yaw_pitch_cntrl is hookable
inline void begin_nico_yaw_pitch_cntrl(YawPitchCntrl& ypc, float yaw, float pitch) {
    AOM_MOD_HOOK(begin_nico_yaw_pitch_cntrl, ypc, yaw, pitch);
    std::memset(&ypc.inputHistoryCount, 0, sizeof(ypc.inputHistoryCount) + sizeof(ypc.inputHistory));
    ypc.doing = 1;
    ypc.offsetYaw = ypc.offsetYawBase;
    ypc.offsetPitch = ypc.offsetPitchBase;
    ypc.baseYaw = yaw;
    ypc.basePitch = pitch;
    ypc.tempStopBaseRotFlag = 0;
    ypc.yawAtMax = 0;
    ypc.yawAtMin = 0;
    ypc.yawMergeDir = 0;
    ypc.pitchAtMax = 0;
    ypc.pitchAtMin = 0;
    ypc.pitchMergeDir = 0;
    ypc.baseYawVel = 0;
    ypc.baseYawMove = 0;
    ypc.basePitchVel = 0;
    ypc.basePitchMove = 0;
    GAMEUTIL_begin_move_angle(ypc.yawMoveAngle);
    GAMEUTIL_begin_move_angle(ypc.pitchMoveAngle);
}

// Exact port of get_base_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D340)
// UPGRADED: mods -- get_base_yaw_nico_yaw_pitch_cntrl is hookable
inline float get_base_yaw_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_base_yaw_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->baseYaw;
}

// Exact port of get_base_pitch_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D348)
// UPGRADED: mods -- get_base_pitch_nico_yaw_pitch_cntrl is hookable
inline float get_base_pitch_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_base_pitch_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->basePitch;
}

// Exact port of get_merge_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D350):
// UPGRADED: mods -- get_merge_yaw_nico_yaw_pitch_cntrl is hookable
// If either max/min yaw flag at +0x108/+0x10c is enabled, tail-calls
// GAMEUTIL_increase_yaw_limit_clip_extend(0, flag108, flag10c, 0, baseYaw, offsetYaw, maxYaw, minYaw).
// Otherwise tail-calls GAMEUTIL_increase_yaw(outChanged = 0, baseYaw, offsetYaw) (0x4010D3B0..BC).
inline float get_merge_yaw_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_merge_yaw_nico_yaw_pitch_cntrl, cntrl);
    uint32_t flag108 = static_cast<uint32_t>(cntrl->maxMinYawFlag1);
    bool useClamp = false;

    if (flag108 == 1) {
        useClamp = true;
    } else if (static_cast<uint32_t>(cntrl->maxMinYawFlag2) == 1) {
        useClamp = true;
    }

    float baseYaw = cntrl->baseYaw;
    float offsetYaw = cntrl->offsetYaw;  // 0x4010D388, delay slot of both paths

    if (useClamp) {
        uint32_t flag10c = static_cast<uint32_t>(cntrl->maxMinYawFlag2);
        float maxYaw = cntrl->maxMinYawMax;
        float minYaw = cntrl->maxMinYawMin;
        return ::manager::GAMEUTIL_increase_yaw_limit_clip_extend(0, flag108, flag10c, 0, baseYaw, offsetYaw, maxYaw,
                                                                  minYaw);
    }

    return ::manager::GAMEUTIL_increase_yaw(baseYaw, offsetYaw, nullptr);
}

// Exact port of get_merge_pitch_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D3C8):
// UPGRADED: mods -- get_merge_pitch_nico_yaw_pitch_cntrl is hookable
// Loads pitch values and tail-calls GAMEUTIL_increase_pitch with args 0,0 + four floats.
inline float get_merge_pitch_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_merge_pitch_nico_yaw_pitch_cntrl, cntrl);
    float basePitch = cntrl->basePitch;
    float offsetPitch = cntrl->offsetPitch;
    float pitchMax = cntrl->maxMinPitchMax;
    float pitchMin = cntrl->maxMinPitchMin;

    return ::manager::GAMEUTIL_increase_pitch(basePitch, offsetPitch, pitchMax, pitchMin, nullptr, 0);
}

// Exact port of get_offset_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D300)
// UPGRADED: mods -- get_offset_yaw_nico_yaw_pitch_cntrl is hookable
inline float get_offset_yaw_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_offset_yaw_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->offsetYaw;
}

// Exact port of get_offset_pitch_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D308)
// UPGRADED: mods -- get_offset_pitch_nico_yaw_pitch_cntrl is hookable
inline float get_offset_pitch_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_offset_pitch_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->offsetPitch;
}

// Exact port of get_base_yaw_move_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D320)
// UPGRADED: mods -- get_base_yaw_move_nico_yaw_pitch_cntrl is hookable
inline float get_base_yaw_move_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_base_yaw_move_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->baseYawMove;
}

// Exact port of get_base_pitch_move_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D328)
// UPGRADED: mods -- get_base_pitch_move_nico_yaw_pitch_cntrl is hookable
inline float get_base_pitch_move_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(get_base_pitch_move_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->basePitchMove;
}

// Exact port of is_doing_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D7F8)
// UPGRADED: mods -- is_doing_nico_yaw_pitch_cntrl is hookable
inline int32_t is_doing_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl) {
    AOM_MOD_HOOK(is_doing_nico_yaw_pitch_cntrl, cntrl);
    return cntrl->doing;
}

// --- Setters (exact ports) ---

// Exact port of set_base_vel_nico_yaw_pitch_cntrl (RETAIL GAMECORE 0x4010D5D0)
// UPGRADED: mods -- set_base_vel_nico_yaw_pitch_cntrl is hookable
inline void set_base_vel_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, float yawVel, float pitchVel) {
    AOM_MOD_HOOK(set_base_vel_nico_yaw_pitch_cntrl, cntrl, yawVel, pitchVel);
    cntrl->basePitchVel = pitchVel;
    cntrl->baseYawVel = yawVel;
}

void initializeStructWithZeroBuffer(uint32_t* yawPitchCntrl);  // GAMECORE 0x4010D3F8, see above
// Exact port of reset_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010C720).
// UPGRADED: mods -- reset_nico_yaw_pitch_cntrl is hookable
inline void reset_nico_yaw_pitch_cntrl(YawPitchCntrl* p) {
    AOM_MOD_HOOK(reset_nico_yaw_pitch_cntrl, p);
    initializeStructWithZeroBuffer(reinterpret_cast<uint32_t*>(p));  // 4010c72c
    reinterpret_cast<int32_t&>(p->basePitch) = 0;
    p->doing = 0;
    p->tempStopBaseRotFlag = 0;
    p->yawAtMin = 0;
    p->yawAtMax = 0;
    p->yawMergeDir = 0;
    reinterpret_cast<int32_t&>(p->offsetYaw) = 0;
    p->pitchAtMin = 0;
    p->pitchAtMax = 0;
    p->pitchMergeDir = 0;
    reinterpret_cast<int32_t&>(p->offsetPitch) = 0;
    reinterpret_cast<int32_t&>(p->baseYawVel) = 0;
    reinterpret_cast<int32_t&>(p->baseYawMove) = 0;
    reinterpret_cast<int32_t&>(p->baseYaw) = 0;
    reinterpret_cast<int32_t&>(p->basePitchVel) = 0;
    reinterpret_cast<int32_t&>(p->basePitchMove) = 0;
}

// Exact port of end_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D000).
// UPGRADED: mods -- end_nico_yaw_pitch_cntrl is hookable
inline void end_nico_yaw_pitch_cntrl(YawPitchCntrl* p) {
    AOM_MOD_HOOK(end_nico_yaw_pitch_cntrl, p);
    initializeStructWithZeroBuffer(reinterpret_cast<uint32_t*>(p));  // 4010d00c
    reinterpret_cast<int32_t&>(p->basePitch) = 0;
    p->doing = 0;
    p->tempStopBaseRotFlag = 0;
    p->yawAtMin = 0;
    p->yawAtMax = 0;
    p->yawMergeDir = 0;
    reinterpret_cast<int32_t&>(p->offsetYaw) = 0;
    p->pitchAtMin = 0;
    p->pitchAtMax = 0;
    p->pitchMergeDir = 0;
    reinterpret_cast<int32_t&>(p->offsetPitch) = 0;
    reinterpret_cast<int32_t&>(p->baseYawVel) = 0;
    reinterpret_cast<int32_t&>(p->baseYawMove) = 0;
    reinterpret_cast<int32_t&>(p->baseYaw) = 0;
    reinterpret_cast<int32_t&>(p->basePitchVel) = 0;
    reinterpret_cast<int32_t&>(p->basePitchMove) = 0;
}

}  // namespace gamecore

#include <cstdint>
#include "nico_script_funcs.h"
#include "yaw_pitch_cntrl_getters.h"

#include "nico_script_funcs.h"
// === end transitional wrapper ===
