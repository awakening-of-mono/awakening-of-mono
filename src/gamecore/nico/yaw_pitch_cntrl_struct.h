#pragma once

#include <cstddef>
#include <cstdint>
#include "move_angle_work_struct.h"

namespace gamecore {

// Yaw/pitch controller struct
// All angles stored in radians.
struct YawPitchCntrl {
    // --- Runtime state (cleared by reset/end) ---
    int32_t inputHistoryCount;  // +0x00: count of the input history below (max 5)  // guess
    float inputHistory[10];     // +0x04: yaw/pitch input history, 5 pairs  // guess

    int32_t doing;                // +0x2c: 1 when active (is_doing)
    int32_t tempStopBaseRotFlag;  // +0x30
    int32_t yawAtMax;             // +0x34  // guess
    int32_t yawAtMin;             // +0x38  // guess
    int32_t yawMergeDir;          // +0x3c  // guess
    float offsetYaw;              // +0x40: current offset yaw (get_offset_yaw)
    int32_t pitchAtMax;           // +0x44  // guess
    int32_t pitchAtMin;           // +0x48  // guess
    int32_t pitchMergeDir;        // +0x4c  // guess
    float offsetPitch;            // +0x50: current offset pitch (get_offset_pitch)
    float baseYawVel;             // +0x54
    float baseYawMove;            // +0x58: base yaw movement delta (get_base_yaw_move)
    float baseYaw;                // +0x5c: current base yaw (get/set_base_yaw)
    float basePitchVel;           // +0x60
    float basePitchMove;          // +0x64: base pitch movement delta (get_base_pitch_move)
    float basePitch;              // +0x68: current base pitch (get/set_base_pitch)

    // --- Configuration ---
    float inputBorderParam0;  // +0x6c: set_yaw_pitch_input_border_parameter inputBorder0
    float inputBorderParam1;  // +0x70: inputBorder1 (default 1.0)  // guess
    float inputBorderParam2;  // +0x74: inputBorder2  // guess
    float inputBorderParam3;  // +0x78: inputBorder3 (default 1.0)  // guess

    float offsetYawBase;         // +0x7c: offset yaw base angle (radians)
    float offsetYawMax;          // +0x80: max offset yaw (default +80° = 1.396263)
    float offsetYawMin;          // +0x84: min offset yaw (default -80° = -1.396263)
    MoveAngleWork yawMoveAngle;  // +0x88..+0xa3: move angle work for yaw

    float offsetPitchBase;         // +0xa4: offset pitch base angle
    float offsetPitchMax;          // +0xa8: max offset pitch (default +80°)
    float offsetPitchMin;          // +0xac: min offset pitch (default -80°)
    MoveAngleWork pitchMoveAngle;  // +0xb0..+0xcb: move angle work for pitch

    // --- Base rotation parameters ---
    int32_t enableBaseYawRot;  // +0xcc: is_enable_base_yaw_rot
    float baseYawParam0;       // +0xd0: 5° default  // guess
    float baseYawParam1;       // +0xd4: 10° default  // guess
    float baseYawParam2;       // +0xd8: 50° default
    float baseYawParam3;       // +0xdc: 40° default  // guess
    float baseYawParam4;       // +0xe0: 20° default  // guess
    float baseYawParam5;       // +0xe4: 0.8 default

    int32_t enableBasePitchRot;  // +0xe8: is_enable_base_pitch_rot
    float basePitchParam0;       // +0xec: 5° default  // guess
    float basePitchParam1;       // +0xf0: 10° default  // guess
    float basePitchParam2;       // +0xf4: 30° default
    float basePitchParam3;       // +0xf8: 40° default  // guess
    float basePitchParam4;       // +0xfc: 20° default  // guess
    float basePitchParam5;       // +0x100: 0.8 default

    // --- Max/min yaw parameters ---
    int32_t maxMinYawFlag0;  // +0x104
    int32_t maxMinYawFlag1;  // +0x108
    int32_t maxMinYawFlag2;  // +0x10c
    float maxMinYawBase;     // +0x110
    float maxMinYawMax;      // +0x114
    float maxMinYawMin;      // +0x118

    // --- Max/min pitch parameters ---
    float maxMinPitchBase;  // +0x11c (set to 0 in set_max_min_pitch)
    float maxMinPitchMax;   // +0x120: default +85°
    float maxMinPitchMin;   // +0x124: default -85°
    float maxMinYawExtendMax;  // +0x128: written by set_max_min_yaw_parameter_extend, default +89°  // guess
    float maxMinYawExtendMin;  // +0x12c: written by set_max_min_yaw_parameter_extend, default -89°  // guess

    int32_t reverseInputYawFlag;    // +0x130
    int32_t reverseInputPitchFlag;  // +0x134

    float effectiveRatioYaw;  // +0x138: default 1.0
    float effectiveRatioPitch;  // +0x13c: default 1.0
};
static_assert(sizeof(YawPitchCntrl) == 0x140, "YawPitchCntrl must be 0x140 bytes");
static_assert(offsetof(YawPitchCntrl, inputHistoryCount) == 0x0);
static_assert(offsetof(YawPitchCntrl, inputHistory) == 0x4);
static_assert(offsetof(YawPitchCntrl, doing) == 0x2C);
static_assert(offsetof(YawPitchCntrl, tempStopBaseRotFlag) == 0x30);
static_assert(offsetof(YawPitchCntrl, yawAtMax) == 0x34);
static_assert(offsetof(YawPitchCntrl, yawAtMin) == 0x38);
static_assert(offsetof(YawPitchCntrl, yawMergeDir) == 0x3C);
static_assert(offsetof(YawPitchCntrl, offsetYaw) == 0x40);
static_assert(offsetof(YawPitchCntrl, pitchAtMax) == 0x44);
static_assert(offsetof(YawPitchCntrl, pitchAtMin) == 0x48);
static_assert(offsetof(YawPitchCntrl, pitchMergeDir) == 0x4C);
static_assert(offsetof(YawPitchCntrl, offsetPitch) == 0x50);
static_assert(offsetof(YawPitchCntrl, baseYawVel) == 0x54);
static_assert(offsetof(YawPitchCntrl, baseYawMove) == 0x58);
static_assert(offsetof(YawPitchCntrl, baseYaw) == 0x5C);
static_assert(offsetof(YawPitchCntrl, basePitchVel) == 0x60);
static_assert(offsetof(YawPitchCntrl, basePitchMove) == 0x64);
static_assert(offsetof(YawPitchCntrl, basePitch) == 0x68);
static_assert(offsetof(YawPitchCntrl, inputBorderParam0) == 0x6C);
static_assert(offsetof(YawPitchCntrl, inputBorderParam1) == 0x70);
static_assert(offsetof(YawPitchCntrl, inputBorderParam2) == 0x74);
static_assert(offsetof(YawPitchCntrl, inputBorderParam3) == 0x78);
static_assert(offsetof(YawPitchCntrl, offsetYawBase) == 0x7C);
static_assert(offsetof(YawPitchCntrl, offsetYawMax) == 0x80);
static_assert(offsetof(YawPitchCntrl, offsetYawMin) == 0x84);
static_assert(offsetof(YawPitchCntrl, yawMoveAngle) == 0x88);
static_assert(offsetof(YawPitchCntrl, offsetPitchBase) == 0xA4);
static_assert(offsetof(YawPitchCntrl, offsetPitchMax) == 0xA8);
static_assert(offsetof(YawPitchCntrl, offsetPitchMin) == 0xAC);
static_assert(offsetof(YawPitchCntrl, pitchMoveAngle) == 0xB0);
static_assert(offsetof(YawPitchCntrl, enableBaseYawRot) == 0xCC);
static_assert(offsetof(YawPitchCntrl, baseYawParam0) == 0xD0);
static_assert(offsetof(YawPitchCntrl, baseYawParam1) == 0xD4);
static_assert(offsetof(YawPitchCntrl, baseYawParam2) == 0xD8);
static_assert(offsetof(YawPitchCntrl, baseYawParam3) == 0xDC);
static_assert(offsetof(YawPitchCntrl, baseYawParam4) == 0xE0);
static_assert(offsetof(YawPitchCntrl, baseYawParam5) == 0xE4);
static_assert(offsetof(YawPitchCntrl, enableBasePitchRot) == 0xE8);
static_assert(offsetof(YawPitchCntrl, basePitchParam0) == 0xEC);
static_assert(offsetof(YawPitchCntrl, basePitchParam1) == 0xF0);
static_assert(offsetof(YawPitchCntrl, basePitchParam2) == 0xF4);
static_assert(offsetof(YawPitchCntrl, basePitchParam3) == 0xF8);
static_assert(offsetof(YawPitchCntrl, basePitchParam4) == 0xFC);
static_assert(offsetof(YawPitchCntrl, basePitchParam5) == 0x100);
static_assert(offsetof(YawPitchCntrl, maxMinYawFlag0) == 0x104);
static_assert(offsetof(YawPitchCntrl, maxMinYawFlag1) == 0x108);
static_assert(offsetof(YawPitchCntrl, maxMinYawFlag2) == 0x10C);
static_assert(offsetof(YawPitchCntrl, maxMinYawBase) == 0x110);
static_assert(offsetof(YawPitchCntrl, maxMinYawMax) == 0x114);
static_assert(offsetof(YawPitchCntrl, maxMinYawMin) == 0x118);
static_assert(offsetof(YawPitchCntrl, maxMinPitchBase) == 0x11C);
static_assert(offsetof(YawPitchCntrl, maxMinPitchMax) == 0x120);
static_assert(offsetof(YawPitchCntrl, maxMinPitchMin) == 0x124);
static_assert(offsetof(YawPitchCntrl, maxMinYawExtendMax) == 0x128);
static_assert(offsetof(YawPitchCntrl, maxMinYawExtendMin) == 0x12C);
static_assert(offsetof(YawPitchCntrl, reverseInputYawFlag) == 0x130);
static_assert(offsetof(YawPitchCntrl, reverseInputPitchFlag) == 0x134);
static_assert(offsetof(YawPitchCntrl, effectiveRatioYaw) == 0x138);
static_assert(offsetof(YawPitchCntrl, effectiveRatioPitch) == 0x13C);

}  // namespace gamecore
