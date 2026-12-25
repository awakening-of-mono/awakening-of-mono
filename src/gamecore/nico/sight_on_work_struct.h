#pragma once

#include <cstddef>
#include <cstdint>
#include "yaw_pitch_cntrl_struct.h"
#include "../../manager/game_util/double_spring_interp_cntrl_struct.h"

namespace gamecore {

// constructor_nico_sight_on's work; PlayerWork holds it at +0x190 with the next member at +0x470.
struct SightOnWork {
    std::int32_t doing;
    std::uint32_t charaObj;   // guess
    std::uint32_t buttonCtx;  // guess
    YawPitchCntrl yawPitchCntrl;
    std::int32_t yawLimitExceeded;  // guess
    float aimYawPitch[4];           // guess
    ::manager::DoubleSpringInterpCntrl3D spring160;
    std::int32_t unused_1A0;        // written, never read
    std::int32_t prevLookDirValid;  // guess
    std::uint8_t pad1A8[0x8];
    float prevLookDir[4];  // guess
    float snipePosition[4];
    float predictHitPosition[4];
    std::int32_t predictHitFound;  // guess
    std::uint8_t pad1E4[0xC];
    float predictDir[4];  // guess
    float predictYaw;     // guess
    float hopePitch;
    float hopeYaw;
    ::manager::DoubleSpringInterpCntrl spring20C;
    ::manager::DoubleSpringInterpCntrl spring22C;
    std::uint8_t pad24C[0x4];
    ::manager::DoubleSpringInterpCntrl3D spring250;
    std::int32_t turnBodyToAim;   // non-zero: base yaw zeroed, the aim requests body turns  // guess
    std::int32_t aimTurnMode;     // guess
    std::int32_t invertYawComp;   // guess
    float lookHeight;             // guess
    float centerYawOfsMin;        // guess
    float centerYawOfsMax;        // guess
    float posSideYawOfs;          // guess
    float negSideYawOfs;          // guess
    float yawBandPos;             // guess
    float yawBandNeg;             // guess
    std::int32_t yawLimitOn;      // guess
    std::int32_t useAltPosLimit;  // guess
    std::int32_t useAltNegLimit;  // guess
    float yawLimitCenter;         // guess
    float yawPosLimitAlt;         // guess
    float yawNegLimitAlt;         // guess
    float yawPosLimit;            // guess
    float yawNegLimit;            // guess
    std::uint8_t pad2D8[0x8];
};
static_assert(offsetof(SightOnWork, doing) == 0x0);
static_assert(offsetof(SightOnWork, charaObj) == 0x4);
static_assert(offsetof(SightOnWork, buttonCtx) == 0x8);
static_assert(offsetof(SightOnWork, yawPitchCntrl) == 0xC);
static_assert(offsetof(SightOnWork, yawLimitExceeded) == 0x14C);
static_assert(offsetof(SightOnWork, aimYawPitch) == 0x150);
static_assert(offsetof(SightOnWork, spring160) == 0x160);
static_assert(offsetof(SightOnWork, unused_1A0) == 0x1A0);
static_assert(offsetof(SightOnWork, prevLookDirValid) == 0x1A4);
static_assert(offsetof(SightOnWork, prevLookDir) == 0x1B0);
static_assert(offsetof(SightOnWork, snipePosition) == 0x1C0);
static_assert(offsetof(SightOnWork, predictHitPosition) == 0x1D0);
static_assert(offsetof(SightOnWork, predictHitFound) == 0x1E0);
static_assert(offsetof(SightOnWork, predictDir) == 0x1F0);
static_assert(offsetof(SightOnWork, predictYaw) == 0x200);
static_assert(offsetof(SightOnWork, hopePitch) == 0x204);
static_assert(offsetof(SightOnWork, hopeYaw) == 0x208);
static_assert(offsetof(SightOnWork, spring20C) == 0x20C);
static_assert(offsetof(SightOnWork, spring22C) == 0x22C);
static_assert(offsetof(SightOnWork, spring250) == 0x250);
static_assert(offsetof(SightOnWork, turnBodyToAim) == 0x290);
static_assert(offsetof(SightOnWork, aimTurnMode) == 0x294);
static_assert(offsetof(SightOnWork, invertYawComp) == 0x298);
static_assert(offsetof(SightOnWork, lookHeight) == 0x29C);
static_assert(offsetof(SightOnWork, centerYawOfsMin) == 0x2A0);
static_assert(offsetof(SightOnWork, centerYawOfsMax) == 0x2A4);
static_assert(offsetof(SightOnWork, posSideYawOfs) == 0x2A8);
static_assert(offsetof(SightOnWork, negSideYawOfs) == 0x2AC);
static_assert(offsetof(SightOnWork, yawBandPos) == 0x2B0);
static_assert(offsetof(SightOnWork, yawBandNeg) == 0x2B4);
static_assert(offsetof(SightOnWork, yawLimitOn) == 0x2B8);
static_assert(offsetof(SightOnWork, useAltPosLimit) == 0x2BC);
static_assert(offsetof(SightOnWork, useAltNegLimit) == 0x2C0);
static_assert(offsetof(SightOnWork, yawLimitCenter) == 0x2C4);
static_assert(offsetof(SightOnWork, yawPosLimitAlt) == 0x2C8);
static_assert(offsetof(SightOnWork, yawNegLimitAlt) == 0x2CC);
static_assert(offsetof(SightOnWork, yawPosLimit) == 0x2D0);
static_assert(offsetof(SightOnWork, yawNegLimit) == 0x2D4);
static_assert(sizeof(SightOnWork) == 0x2E0);
// SightOnWork::aimTurnMode (a sight-on script parameter, 0 on reset): only 2 is told apart. With 2 the body follows the
// aim (aimTurnsBody, doit_nico_sight_on's base-yaw move); any other value sets the root's Y rotation to the aim yaw.
inline constexpr std::int32_t kSightOnAimTurnFollow = 2;  // guess

}  // namespace gamecore
