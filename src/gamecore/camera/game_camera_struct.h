#pragma once

#include <cstddef>
#include <cstdint>
#include "camera_control_block_struct.h"
#include "lws_anime_mode_base_struct.h"
#include "../nico/yaw_pitch_cntrl_struct.h"
#include "camera_etc_condition_struct.h"

// RETAIL game camera: cameraman +0x20 (get_game_camera). Members are the addresses constructor_game_camera forms;
// each block's size is the distance to the next.
namespace gamecore {

// The block updateCameraYawPitchTracking takes as a1 (InterestCameraModeCtrl +0x4, BossInterestCameraModeCtrl +0x90):
// two aim rotations CAM_init_aim_angle_rot sets up, then accumulateAimRegionHoldTimer's latch and timer.
struct CameraAimTrackWork {  // guess
    std::uint8_t aimRot00[0x44];
    std::uint8_t aimRot44[0x44];
    std::int32_t
        aimRegionHeld;  // latched by accumulateAimRegionHoldTimer; nonzero picks driveAimRotationInterp's second rate set  // guess
    float regionHoldTime;  // guess
};
static_assert(offsetof(CameraAimTrackWork, aimRot00) == 0x0);
static_assert(offsetof(CameraAimTrackWork, aimRot44) == 0x44);
static_assert(offsetof(CameraAimTrackWork, aimRegionHeld) == 0x88);
static_assert(offsetof(CameraAimTrackWork, regionHoldTime) == 0x8C);
static_assert(sizeof(CameraAimTrackWork) == 0x90);

struct NormalCameraModeCtrl {  // guess
    std::uint32_t modeParam;   // guess
    std::uint8_t aimRot04[0x44];
    std::uint8_t aimRot48[0x44];
    std::uint8_t aimRot8C[0x44];
    std::int32_t avoidRotState;  // guess
    std::uint8_t padD4[0x8];
};
static_assert(offsetof(NormalCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(NormalCameraModeCtrl, aimRot04) == 0x4);
static_assert(offsetof(NormalCameraModeCtrl, aimRot48) == 0x48);
static_assert(offsetof(NormalCameraModeCtrl, aimRot8C) == 0x8C);
static_assert(offsetof(NormalCameraModeCtrl, avoidRotState) == 0xD0);
static_assert(sizeof(NormalCameraModeCtrl) == 0xDC);

struct InterestCameraModeCtrl {  // guess
    std::uint32_t modeParam;     // guess
    std::uint8_t rec04[0x88];
    std::int32_t regionReached;  // guess
    float regionHoldTime;        // guess
    std::int32_t resetState;     // guess
    std::int32_t resetAxes;      // guess
    std::uint8_t pad9C[0x4];
    float targetDir[4];  // guess
    float targetYaw;     // guess
    float targetPitch;   // guess
    std::uint8_t padB8[0x8];
};
static_assert(offsetof(InterestCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(InterestCameraModeCtrl, rec04) == 0x4);
static_assert(offsetof(InterestCameraModeCtrl, regionReached) == 0x8C);
static_assert(offsetof(InterestCameraModeCtrl, regionHoldTime) == 0x90);
static_assert(offsetof(InterestCameraModeCtrl, resetState) == 0x94);
static_assert(offsetof(InterestCameraModeCtrl, resetAxes) == 0x98);
static_assert(offsetof(InterestCameraModeCtrl, targetDir) == 0xA0);
static_assert(offsetof(InterestCameraModeCtrl, targetYaw) == 0xB0);
static_assert(offsetof(InterestCameraModeCtrl, targetPitch) == 0xB4);
static_assert(sizeof(InterestCameraModeCtrl) == 0xC0);
// InterestCameraModeCtrl::resetState: followEyeModeDetect requests a reset (1) while the interest button or the
// motion's interest-dir-reset attribute holds and releases it (2) after; advanceCameraYawPitchTrackingState recomputes
// the target on 1 and returns to 0 once the camera has settled on 2.
enum InterestDirResetState : std::int32_t {
    kInterestDirResetIdle = 0,
    kInterestDirResetRequested = 1,
    kInterestDirResetReleasing = 2,
};
// InterestCameraModeCtrl::resetAxes: the button writes 3, the motion attribute (MotionKind::cameraFlags bits 6..7)
// 1..3; the tracking block starts yaw unless 2 and pitch unless 1.
enum InterestDirResetAxes : std::int32_t {
    kInterestDirResetYaw = 1,
    kInterestDirResetPitch = 2,
    kInterestDirResetYawPitch = 3,
};

struct LookAroundCameraModeCtrl {  // guess
    std::uint32_t modeParam;       // guess
    std::uint8_t rec04[0x88];
    std::int32_t regionReached;  // guess
    float regionHoldTime;        // guess
    std::uint8_t pad94[0xC];
    ::manager::DoubleSpringInterpCntrl3D springA0;
    float lookAroundTarget[4];  // guess
};
static_assert(offsetof(LookAroundCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(LookAroundCameraModeCtrl, regionReached) == 0x8C);
static_assert(offsetof(LookAroundCameraModeCtrl, regionHoldTime) == 0x90);
static_assert(offsetof(LookAroundCameraModeCtrl, rec04) == 0x4);
static_assert(offsetof(LookAroundCameraModeCtrl, springA0) == 0xA0);
static_assert(offsetof(LookAroundCameraModeCtrl, lookAroundTarget) == 0xE0);
static_assert(sizeof(LookAroundCameraModeCtrl) == 0xF0);

// The +0x10 block of Boss/ObjectInterestCameraModeCtrl that reset_and_doit_aim_double_spring_interp3D steps.
struct AimSpringTargetWork {      // guess
    std::int32_t targetAcquired;  // guess
    std::uint8_t pad04[0xC];
    std::uint64_t targetPos[2];                   // guess
    ::manager::DoubleSpringInterpCntrl3D spring;  // guess
};
static_assert(offsetof(AimSpringTargetWork, targetAcquired) == 0x0);
static_assert(offsetof(AimSpringTargetWork, targetPos) == 0x10);
static_assert(offsetof(AimSpringTargetWork, spring) == 0x20);
static_assert(sizeof(AimSpringTargetWork) == 0x60);

// The block computeDirectionAndTestCollision takes: the aim spring plus the direction it derives.
struct AimSpringDirWork {  // guess
    AimSpringTargetWork aim;
    std::uint32_t aimDirValid;  // guess
    std::uint8_t pad64[0xC];
    float aimDir[4];  // guess
};
static_assert(offsetof(AimSpringDirWork, aim) == 0x0);
static_assert(offsetof(AimSpringDirWork, aimDirValid) == 0x60);
static_assert(offsetof(AimSpringDirWork, aimDir) == 0x70);
static_assert(sizeof(AimSpringDirWork) == 0x80);

struct BossInterestCameraModeCtrl {  // guess
    std::uint32_t modeParam;         // guess
    std::uint8_t pad04[0x0C];
    std::int32_t targetAcquired;  // guess
    std::uint8_t pad14[0xC];
    std::uint32_t targetPosX;           // guess
    std::uint32_t targetPosY;           // guess
    std::uint32_t targetPosZ;           // guess
    std::uint32_t targetPosW;           // guess
    std::uint8_t interestSpring[0x30];  // DoubleSpringInterpCntrl3D; its last quad is interestPos  // guess
    float interestPos[4];               // guess
    std::int32_t aimDirValid;           // guess
    std::uint8_t pad74[0xC];
    float aimDir[4];  // guess
    std::uint8_t rec90[0x90];
};
static_assert(offsetof(BossInterestCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(BossInterestCameraModeCtrl, targetAcquired) == 0x10);
static_assert(offsetof(BossInterestCameraModeCtrl, targetPosX) == 0x20);
static_assert(offsetof(BossInterestCameraModeCtrl, targetPosY) == 0x24);
static_assert(offsetof(BossInterestCameraModeCtrl, targetPosZ) == 0x28);
static_assert(offsetof(BossInterestCameraModeCtrl, targetPosW) == 0x2C);
static_assert(offsetof(BossInterestCameraModeCtrl, interestSpring) == 0x30);
static_assert(offsetof(BossInterestCameraModeCtrl, interestPos) == 0x60);
static_assert(offsetof(BossInterestCameraModeCtrl, aimDirValid) == 0x70);
static_assert(offsetof(BossInterestCameraModeCtrl, aimDir) == 0x80);
static_assert(offsetof(BossInterestCameraModeCtrl, rec90) == 0x90);
static_assert(sizeof(BossInterestCameraModeCtrl) == 0x120);

struct ObjectInterestCameraModeCtrl {  // guess
    std::uint32_t modeParam;           // guess
    std::uint8_t pad04[0x0C];
    std::int32_t targetAcquired;  // guess
    std::uint8_t pad14[0xC];
    std::uint32_t targetPosX;           // guess
    std::uint32_t targetPosY;           // guess
    std::uint32_t targetPosZ;           // guess
    std::uint32_t targetPosW;           // guess
    std::uint8_t interestSpring[0x30];  // DoubleSpringInterpCntrl3D; its last quad is interestPos  // guess
    float interestPos[4];               // guess
    std::int32_t aimDirValid;           // guess
    std::uint8_t pad74[0xC];
    std::uint32_t aimDirX;  // guess
    std::uint32_t aimDirY;  // guess
    std::uint32_t aimDirZ;  // guess
    std::uint32_t aimDirW;  // guess
    std::uint8_t rec90[0x88];
    std::int32_t regionReached;         // guess
    float regionHoldTime;               // guess
    std::int32_t objectInterestTarget;  // set_/get_object_interest_mode_target_game_camera
    std::int32_t objectInterestBegun;   // guess
    std::int32_t interestObject;        // guess
    std::uint8_t pad12C[0x04];
};
static_assert(offsetof(ObjectInterestCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(ObjectInterestCameraModeCtrl, targetAcquired) == 0x10);
static_assert(offsetof(ObjectInterestCameraModeCtrl, targetPosX) == 0x20);
static_assert(offsetof(ObjectInterestCameraModeCtrl, targetPosY) == 0x24);
static_assert(offsetof(ObjectInterestCameraModeCtrl, targetPosZ) == 0x28);
static_assert(offsetof(ObjectInterestCameraModeCtrl, targetPosW) == 0x2C);
static_assert(offsetof(ObjectInterestCameraModeCtrl, interestSpring) == 0x30);
static_assert(offsetof(ObjectInterestCameraModeCtrl, interestPos) == 0x60);
static_assert(offsetof(ObjectInterestCameraModeCtrl, aimDirValid) == 0x70);
static_assert(offsetof(ObjectInterestCameraModeCtrl, aimDirX) == 0x80);
static_assert(offsetof(ObjectInterestCameraModeCtrl, aimDirY) == 0x84);
static_assert(offsetof(ObjectInterestCameraModeCtrl, aimDirZ) == 0x88);
static_assert(offsetof(ObjectInterestCameraModeCtrl, aimDirW) == 0x8C);
static_assert(offsetof(ObjectInterestCameraModeCtrl, rec90) == 0x90);
static_assert(offsetof(ObjectInterestCameraModeCtrl, regionReached) == 0x118);
static_assert(offsetof(ObjectInterestCameraModeCtrl, regionHoldTime) == 0x11C);
static_assert(offsetof(ObjectInterestCameraModeCtrl, objectInterestTarget) == 0x120);
static_assert(offsetof(ObjectInterestCameraModeCtrl, objectInterestBegun) == 0x124);
static_assert(offsetof(ObjectInterestCameraModeCtrl, interestObject) == 0x128);
static_assert(sizeof(ObjectInterestCameraModeCtrl) == 0x130);

struct FreeCameraModeCtrl {   // guess
    std::uint32_t modeParam;  // guess
    YawPitchCntrl yawPitch04;
    std::uint8_t pad144[0xC];
};
static_assert(offsetof(FreeCameraModeCtrl, modeParam) == 0x0);
static_assert(offsetof(FreeCameraModeCtrl, yawPitch04) == 0x4);
static_assert(sizeof(FreeCameraModeCtrl) == 0x150);

// add_camera_mode_manager_segment: 0x48-byte records, self-references at +0x14..+0x44 step 8.
struct SCameraModeManagerParam {
    std::uint8_t pad00[0x4];
    float interpCurvePower;        // guess
    float interpTime;              // guess
    float interpTimeOverride;      // guess
    std::uint32_t recordRefs[14];  // guess
};
static_assert(offsetof(SCameraModeManagerParam, interpCurvePower) == 0x4);
static_assert(offsetof(SCameraModeManagerParam, interpTime) == 0x8);
static_assert(offsetof(SCameraModeManagerParam, interpTimeOverride) == 0xC);
static_assert(offsetof(SCameraModeManagerParam, recordRefs) == 0x10);
static_assert(sizeof(SCameraModeManagerParam) == 0x48);

// NICO type _SCameraModeConditionParam (camera_mode_condition_def, 0x48, refs +0x3C/+0x40).
// 1000000 in place / layoutMode / motionKind is a wildcard.
struct SCameraModeConditionParam {
    std::uint8_t pad00[0x4];
    std::int32_t priority;         // guess
    std::int32_t manageObjStatus;  // guess
    std::uint8_t padC[0x4];
    std::int32_t layoutMode;  // guess
    std::uint8_t pad14[0x4];
    std::int64_t
        placeKey;  // ld; a place-status key: cameraman matches it against the record key & 0x1F8000 (0x1F8000 matches any), the boss gate takes only 0x1F0000 / 0x1F8000 // guess
    std::uint8_t pad20[0x4];
    std::int32_t characterType;  // guess
    std::uint8_t pad28[0x4];
    std::int32_t motionKind;  // guess
    std::uint8_t pad30[0x4];
    std::uint32_t etcCondition;  // guess
    std::uint8_t pad38[0x4];
    std::uint32_t modeManagerRefs[2];  // packed sheet references to SCameraModeManagerParam  // guess
    std::uint8_t pad44[0x4];
};
static_assert(offsetof(SCameraModeConditionParam, priority) == 0x4);
static_assert(offsetof(SCameraModeConditionParam, manageObjStatus) == 0x8);
static_assert(offsetof(SCameraModeConditionParam, layoutMode) == 0x10);
static_assert(offsetof(SCameraModeConditionParam, placeKey) == 0x18);
static_assert(offsetof(SCameraModeConditionParam, characterType) == 0x24);
static_assert(offsetof(SCameraModeConditionParam, motionKind) == 0x2C);
static_assert(offsetof(SCameraModeConditionParam, etcCondition) == 0x34);
static_assert(offsetof(SCameraModeConditionParam, modeManagerRefs) == 0x3C);
static_assert(sizeof(SCameraModeConditionParam) == 0x48);

// The mode-1 record at GameCameraParam +0x1E0, read through NormalCameraModeCtrl::modeParam.
// GameCameraParam still holds the bytes, its copies and blends take a byte range.
struct SCameraNormalModeParam {
    std::uint8_t pad00[0x4];
    std::int32_t returnVisibilityCheck;  // checkDefaultAngleVisibility tests the return position only at 1  // guess
    std::int32_t visibleNowCheck;  // checkDefaultAngleVisibility tests visibility again at the tail only at 1  // guess
    float modeLocalParam0;         // guess
    std::int32_t warpAngleMode;    // guess
    float warpDistThresh;          // guess
    float warpAngleThresh;         // guess
    float warpNearDistRatio;       // guess
    std::int32_t yawAutoRotMode;   // guess
    std::int32_t yawAutoRotAccept;        // guess
    float yawAimStartTime;                // guess
    float yawAimDuration;                 // guess
    float yawAimWidthOuterDeg;            // guess
    float yawAimWidthInnerDeg;            // guess
    float yawAimRateFarDeg;               // guess
    float yawAimRateNearDeg;              // guess
    float yawAimBlendRangeDeg;            // guess
    float yawAimBlendExponent;            // guess
    std::int32_t pitchAutoRotAccept;      // guess
    float pitchAimStartTime;              // guess
    float pitchAimDuration;               // guess
    float pitchAimWidthOuterDeg;          // guess
    float pitchAimWidthInnerDeg;          // guess
    float pitchAimRateFarDeg;             // guess
    float pitchAimRateNearDeg;            // guess
    float pitchAimBlendRangeDeg;          // guess
    float pitchAimBlendExponent;          // guess
    std::int32_t viewCutMode;             // guess
    float viewCutYawInterpStart;          // guess
    float viewCutYawInterpDuration;       // guess
    float viewCutYawInterpNegScale;       // guess
    float viewCutYawRateFarDeg;           // guess
    float viewCutYawRateNearDeg;          // guess
    float viewCutYawBlendRangeDeg;        // guess
    float viewCutYawBlendExponent;        // guess
    float viewCutPitchInterpStart;        // guess
    float viewCutPitchInterpDuration;     // guess
    float viewCutPitchInterpNegScale;     // guess
    float viewCutPitchRateFarDeg;         // guess
    float viewCutPitchRateNearDeg;        // guess
    float viewCutPitchBlendRangeDeg;      // guess
    float viewCutPitchBlendExponent;      // guess
    std::int32_t obstacleAvoidRotEnable;  // guess
    float obstacleAvoidOfstScale;         // guess
    float obstacleAvoidPitchDeg;          // guess
    float avoidAimWidthOuterDeg;          // guess
    float avoidAimWidthInnerDeg;          // guess
    float avoidAimRateFarDeg;             // guess
    float avoidAimRateNearDeg;            // guess
    float avoidAimBlendRangeDeg;          // guess
    float avoidAimBlendExponent;          // guess
};
static_assert(offsetof(SCameraNormalModeParam, returnVisibilityCheck) == 0x4);
static_assert(offsetof(SCameraNormalModeParam, visibleNowCheck) == 0x8);
static_assert(offsetof(SCameraNormalModeParam, modeLocalParam0) == 0xC);
static_assert(offsetof(SCameraNormalModeParam, warpAngleMode) == 0x10);
static_assert(offsetof(SCameraNormalModeParam, warpDistThresh) == 0x14);
static_assert(offsetof(SCameraNormalModeParam, warpAngleThresh) == 0x18);
static_assert(offsetof(SCameraNormalModeParam, warpNearDistRatio) == 0x1C);
static_assert(offsetof(SCameraNormalModeParam, yawAutoRotMode) == 0x20);
static_assert(offsetof(SCameraNormalModeParam, yawAutoRotAccept) == 0x24);
static_assert(offsetof(SCameraNormalModeParam, yawAimStartTime) == 0x28);
static_assert(offsetof(SCameraNormalModeParam, yawAimBlendExponent) == 0x44);
static_assert(offsetof(SCameraNormalModeParam, pitchAutoRotAccept) == 0x48);
static_assert(offsetof(SCameraNormalModeParam, pitchAimStartTime) == 0x4C);
static_assert(offsetof(SCameraNormalModeParam, pitchAimBlendExponent) == 0x68);
static_assert(offsetof(SCameraNormalModeParam, viewCutMode) == 0x6C);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawInterpStart) == 0x70);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawInterpDuration) == 0x74);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawInterpNegScale) == 0x78);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawRateFarDeg) == 0x7C);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawRateNearDeg) == 0x80);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawBlendRangeDeg) == 0x84);
static_assert(offsetof(SCameraNormalModeParam, viewCutYawBlendExponent) == 0x88);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchInterpStart) == 0x8C);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchInterpDuration) == 0x90);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchInterpNegScale) == 0x94);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchRateFarDeg) == 0x98);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchRateNearDeg) == 0x9C);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchBlendRangeDeg) == 0xA0);
static_assert(offsetof(SCameraNormalModeParam, viewCutPitchBlendExponent) == 0xA4);
static_assert(offsetof(SCameraNormalModeParam, obstacleAvoidRotEnable) == 0xA8);
static_assert(offsetof(SCameraNormalModeParam, obstacleAvoidOfstScale) == 0xAC);
static_assert(offsetof(SCameraNormalModeParam, obstacleAvoidPitchDeg) == 0xB0);
static_assert(offsetof(SCameraNormalModeParam, avoidAimWidthOuterDeg) == 0xB4);
static_assert(offsetof(SCameraNormalModeParam, avoidAimBlendExponent) == 0xC8);
static_assert(sizeof(SCameraNormalModeParam) == 0xCC);
static_assert(sizeof(SCameraNormalModeParam) == 0xCC);

// SCameraNormalModeParam::viewCutMode: the view-cut avoid control holds its first state for holdTime only for this
// value; every other value moves on at once.
inline constexpr std::int32_t kCameraViewCutDelayed = 0x65;  // guess

struct SCameraInterestModeParam {
    std::uint8_t pad00[0x04];
    float modeLocalParam0;     // guess
    float modeRatioStart;      // guess
    float modeRatioTime;       // guess
    float regionHoldTime;      // guess
    float yawOuterWidthDeg;    // guess
    float yawInnerWidthDeg;    // guess
    float yawRegionWidthDeg;   // guess
    float yawRateFar0;         // guess
    float yawRateNear0;        // guess
    float yawBlendRange0;      // guess
    float yawBlendExp0;        // guess
    float yawRateFar1;         // guess
    float yawRateNear1;        // guess
    float yawBlendRange1;      // guess
    float yawBlendExp1;        // guess
    float yawOffsetDeg;        // guess
    float pitchOuterWidthDeg;  // guess
    float pitchInnerWidthDeg;  // guess
    float pitchRegionSizeDeg;  // guess
    float pitchRateFar0;       // guess
    float pitchRateNear0;      // guess
    float pitchBlendRange0;    // guess
    float pitchBlendExp0;      // guess
    float pitchRateFar1;       // guess
    float pitchRateNear1;      // guess
    float pitchBlendRange1;    // guess
    float pitchBlendExp1;      // guess
    float pitchMaxUpDeg;       // guess
    float pitchMaxDownDeg;     // guess
    float pitchOffsetDeg;      // guess
    float warpDistThresh;      // guess
    float warpAngleThresh;     // guess
};
static_assert(offsetof(SCameraInterestModeParam, modeLocalParam0) == 0x04);
static_assert(offsetof(SCameraInterestModeParam, modeRatioStart) == 0x08);
static_assert(offsetof(SCameraInterestModeParam, modeRatioTime) == 0x0C);
static_assert(offsetof(SCameraInterestModeParam, regionHoldTime) == 0x10);
static_assert(offsetof(SCameraInterestModeParam, yawOuterWidthDeg) == 0x14);
static_assert(offsetof(SCameraInterestModeParam, yawInnerWidthDeg) == 0x18);
static_assert(offsetof(SCameraInterestModeParam, yawRegionWidthDeg) == 0x1C);
static_assert(offsetof(SCameraInterestModeParam, yawRateFar0) == 0x20);
static_assert(offsetof(SCameraInterestModeParam, yawRateNear0) == 0x24);
static_assert(offsetof(SCameraInterestModeParam, yawBlendRange0) == 0x28);
static_assert(offsetof(SCameraInterestModeParam, yawBlendExp0) == 0x2C);
static_assert(offsetof(SCameraInterestModeParam, yawRateFar1) == 0x30);
static_assert(offsetof(SCameraInterestModeParam, yawRateNear1) == 0x34);
static_assert(offsetof(SCameraInterestModeParam, yawBlendRange1) == 0x38);
static_assert(offsetof(SCameraInterestModeParam, yawBlendExp1) == 0x3C);
static_assert(offsetof(SCameraInterestModeParam, yawOffsetDeg) == 0x40);
static_assert(offsetof(SCameraInterestModeParam, pitchOuterWidthDeg) == 0x44);
static_assert(offsetof(SCameraInterestModeParam, pitchInnerWidthDeg) == 0x48);
static_assert(offsetof(SCameraInterestModeParam, pitchRegionSizeDeg) == 0x4C);
static_assert(offsetof(SCameraInterestModeParam, pitchRateFar0) == 0x50);
static_assert(offsetof(SCameraInterestModeParam, pitchRateNear0) == 0x54);
static_assert(offsetof(SCameraInterestModeParam, pitchBlendRange0) == 0x58);
static_assert(offsetof(SCameraInterestModeParam, pitchBlendExp0) == 0x5C);
static_assert(offsetof(SCameraInterestModeParam, pitchRateFar1) == 0x60);
static_assert(offsetof(SCameraInterestModeParam, pitchRateNear1) == 0x64);
static_assert(offsetof(SCameraInterestModeParam, pitchBlendRange1) == 0x68);
static_assert(offsetof(SCameraInterestModeParam, pitchBlendExp1) == 0x6C);
static_assert(offsetof(SCameraInterestModeParam, pitchMaxUpDeg) == 0x70);
static_assert(offsetof(SCameraInterestModeParam, pitchMaxDownDeg) == 0x74);
static_assert(offsetof(SCameraInterestModeParam, pitchOffsetDeg) == 0x78);
static_assert(offsetof(SCameraInterestModeParam, warpDistThresh) == 0x7C);
static_assert(offsetof(SCameraInterestModeParam, warpAngleThresh) == 0x80);
static_assert(sizeof(SCameraInterestModeParam) == 0x84);

struct SCameraLookAroundModeParam {
    std::uint8_t pad00[0x04];
    float modeLocalParam0;          // guess
    float modeRatioStart;           // guess
    float modeRatioTime;            // guess
    float springKA;                 // guess
    float springKB;                 // guess
    float springMaxSpeedADeg;       // guess
    float regionHoldTime;           // guess
    float yawOuterWidthDeg;         // guess
    float yawInnerWidthDeg;         // guess
    float yawRegionWidthDeg;        // guess
    float yawRateFar0;              // guess
    float yawRateNear0;             // guess
    float yawBlendRange0;           // guess
    float yawBlendExp0;             // guess
    float yawRateFar1;              // guess
    float yawRateNear1;             // guess
    float yawBlendRange1;           // guess
    float yawBlendExp1;             // guess
    float lookAroundYawSpeedDeg;    // guess
    float pitchOuterWidthDeg;       // guess
    float pitchInnerWidthDeg;       // guess
    float pitchRegionSizeDeg;       // guess
    float pitchRateFar0;            // guess
    float pitchRateNear0;           // guess
    float pitchBlendRange0;         // guess
    float pitchBlendExp0;           // guess
    float pitchRateFar1;            // guess
    float pitchRateNear1;           // guess
    float pitchBlendRange1;         // guess
    float pitchBlendExp1;           // guess
    float lookAroundPitchMaxDeg;    // guess
    float lookAroundPitchMinDeg;    // guess
    float lookAroundPitchSpeedDeg;  // guess
    float warpDistThresh;           // guess
    float warpAngleThresh;          // guess
    std::int32_t localParamMode;    // guess
    float vsSideOfst;               // guess
    float vsSideOfstScaled;         // guess
    float sideOfst;                 // guess
    float sideOfstScaled;           // guess
    float upOfst;                   // guess
    float upOfstScaled;             // guess
    float baseDistToLookAt;         // guess
    float warpRiseMinX;             // guess
    float warpRiseMinY;             // guess
    float warpRiseMinZ;             // guess
    float warpRiseDivisorX;         // guess
    float warpRiseDivisorY;         // guess
    float warpRiseDivisorZ;         // guess
    float viewAngle;                // guess
    float zoomScale;                // guess
};
static_assert(offsetof(SCameraLookAroundModeParam, modeLocalParam0) == 0x04);
static_assert(offsetof(SCameraLookAroundModeParam, modeRatioStart) == 0x08);
static_assert(offsetof(SCameraLookAroundModeParam, modeRatioTime) == 0x0C);
static_assert(offsetof(SCameraLookAroundModeParam, springKA) == 0x10);
static_assert(offsetof(SCameraLookAroundModeParam, springKB) == 0x14);
static_assert(offsetof(SCameraLookAroundModeParam, springMaxSpeedADeg) == 0x18);
static_assert(offsetof(SCameraLookAroundModeParam, regionHoldTime) == 0x1C);
static_assert(offsetof(SCameraLookAroundModeParam, yawOuterWidthDeg) == 0x20);
static_assert(offsetof(SCameraLookAroundModeParam, yawInnerWidthDeg) == 0x24);
static_assert(offsetof(SCameraLookAroundModeParam, yawRegionWidthDeg) == 0x28);
static_assert(offsetof(SCameraLookAroundModeParam, yawRateFar0) == 0x2C);
static_assert(offsetof(SCameraLookAroundModeParam, yawRateNear0) == 0x30);
static_assert(offsetof(SCameraLookAroundModeParam, yawBlendRange0) == 0x34);
static_assert(offsetof(SCameraLookAroundModeParam, yawBlendExp0) == 0x38);
static_assert(offsetof(SCameraLookAroundModeParam, yawRateFar1) == 0x3C);
static_assert(offsetof(SCameraLookAroundModeParam, yawRateNear1) == 0x40);
static_assert(offsetof(SCameraLookAroundModeParam, yawBlendRange1) == 0x44);
static_assert(offsetof(SCameraLookAroundModeParam, yawBlendExp1) == 0x48);
static_assert(offsetof(SCameraLookAroundModeParam, lookAroundYawSpeedDeg) == 0x4C);
static_assert(offsetof(SCameraLookAroundModeParam, pitchOuterWidthDeg) == 0x50);
static_assert(offsetof(SCameraLookAroundModeParam, pitchInnerWidthDeg) == 0x54);
static_assert(offsetof(SCameraLookAroundModeParam, pitchRegionSizeDeg) == 0x58);
static_assert(offsetof(SCameraLookAroundModeParam, pitchRateFar0) == 0x5C);
static_assert(offsetof(SCameraLookAroundModeParam, pitchRateNear0) == 0x60);
static_assert(offsetof(SCameraLookAroundModeParam, pitchBlendRange0) == 0x64);
static_assert(offsetof(SCameraLookAroundModeParam, pitchBlendExp0) == 0x68);
static_assert(offsetof(SCameraLookAroundModeParam, pitchRateFar1) == 0x6C);
static_assert(offsetof(SCameraLookAroundModeParam, pitchRateNear1) == 0x70);
static_assert(offsetof(SCameraLookAroundModeParam, pitchBlendRange1) == 0x74);
static_assert(offsetof(SCameraLookAroundModeParam, pitchBlendExp1) == 0x78);
static_assert(offsetof(SCameraLookAroundModeParam, lookAroundPitchMaxDeg) == 0x7C);
static_assert(offsetof(SCameraLookAroundModeParam, lookAroundPitchMinDeg) == 0x80);
static_assert(offsetof(SCameraLookAroundModeParam, lookAroundPitchSpeedDeg) == 0x84);
static_assert(offsetof(SCameraLookAroundModeParam, warpDistThresh) == 0x88);
static_assert(offsetof(SCameraLookAroundModeParam, warpAngleThresh) == 0x8C);
static_assert(offsetof(SCameraLookAroundModeParam, localParamMode) == 0x90);
static_assert(offsetof(SCameraLookAroundModeParam, vsSideOfst) == 0x94);
static_assert(offsetof(SCameraLookAroundModeParam, vsSideOfstScaled) == 0x98);
static_assert(offsetof(SCameraLookAroundModeParam, sideOfst) == 0x9C);
static_assert(offsetof(SCameraLookAroundModeParam, sideOfstScaled) == 0xA0);
static_assert(offsetof(SCameraLookAroundModeParam, upOfst) == 0xA4);
static_assert(offsetof(SCameraLookAroundModeParam, upOfstScaled) == 0xA8);
static_assert(offsetof(SCameraLookAroundModeParam, baseDistToLookAt) == 0xAC);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseMinX) == 0xB0);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseMinY) == 0xB4);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseMinZ) == 0xB8);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseDivisorX) == 0xBC);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseDivisorY) == 0xC0);
static_assert(offsetof(SCameraLookAroundModeParam, warpRiseDivisorZ) == 0xC4);
static_assert(offsetof(SCameraLookAroundModeParam, viewAngle) == 0xC8);
static_assert(offsetof(SCameraLookAroundModeParam, zoomScale) == 0xCC);
static_assert(sizeof(SCameraLookAroundModeParam) == 0xD0);

// The +0x400 and +0x4E4 records: the boss- and object-interest blends and aim springs read one layout.
struct SCameraBossInterestModeParam {
    std::uint8_t pad00[0x04];
    float modeLocalParam0;        // guess
    float modeRatioStart;         // guess
    float modeRatioTime;          // guess
    float aimSpringK1;            // guess
    float aimSpringK2;            // guess
    float aimSpringMaxSpeed1;     // guess
    float aimDirRadius;           // guess
    float regionHoldTime;         // guess
    float yawOuterWidthDeg;       // guess
    float yawInnerWidthDeg;       // guess
    float yawRegionWidthDeg;      // guess
    float yawRateFar0;            // guess
    float yawRateNear0;           // guess
    float yawBlendRange0;         // guess
    float yawBlendExp0;           // guess
    float yawRateFar1;            // guess
    float yawRateNear1;           // guess
    float yawBlendRange1;         // guess
    float yawBlendExp1;           // guess
    float yawOffsetDeg;           // guess
    float pitchOuterWidthDeg;     // guess
    float pitchInnerWidthDeg;     // guess
    float pitchRegionSizeDeg;     // guess
    float pitchRateFar0;          // guess
    float pitchRateNear0;         // guess
    float pitchBlendRange0;       // guess
    float pitchBlendExp0;         // guess
    float pitchRateFar1;          // guess
    float pitchRateNear1;         // guess
    float pitchBlendRange1;       // guess
    float pitchBlendExp1;         // guess
    float pitchMaxUpDeg;          // guess
    float pitchMaxDownDeg;        // guess
    float pitchOffsetDeg;         // guess
    float warpDistThresh;         // guess
    float warpAngleThresh;        // guess
    float vsOfstMinAngleDeg;      // guess
    float vsOfstBlendStartDeg;    // guess
    float vsOfstBlendRangeDeg;    // guess
    float vsOfstNearRatio;        // guess
    std::int32_t localParamMode;  // guess
    float vsSideOfst;             // guess
    float vsSideOfstScaled;       // guess
    float sideOfst;               // guess
    float sideOfstScaled;         // guess
    float upOfst;                 // guess
    float upOfstScaled;           // guess
    float baseDistToLookAt;       // guess
    float warpRiseMinX;           // guess
    float warpRiseMinY;           // guess
    float warpRiseMinZ;           // guess
    float warpRiseDivisorX;       // guess
    float warpRiseDivisorY;       // guess
    float warpRiseDivisorZ;       // guess
    float viewAngle;              // guess
    float zoomScale;              // guess
};
static_assert(offsetof(SCameraBossInterestModeParam, modeLocalParam0) == 0x04);
static_assert(offsetof(SCameraBossInterestModeParam, modeRatioStart) == 0x08);
static_assert(offsetof(SCameraBossInterestModeParam, modeRatioTime) == 0x0C);
static_assert(offsetof(SCameraBossInterestModeParam, aimSpringK1) == 0x10);
static_assert(offsetof(SCameraBossInterestModeParam, aimSpringK2) == 0x14);
static_assert(offsetof(SCameraBossInterestModeParam, aimSpringMaxSpeed1) == 0x18);
static_assert(offsetof(SCameraBossInterestModeParam, aimDirRadius) == 0x1C);
static_assert(offsetof(SCameraBossInterestModeParam, regionHoldTime) == 0x20);
static_assert(offsetof(SCameraBossInterestModeParam, yawOuterWidthDeg) == 0x24);
static_assert(offsetof(SCameraBossInterestModeParam, yawInnerWidthDeg) == 0x28);
static_assert(offsetof(SCameraBossInterestModeParam, yawRegionWidthDeg) == 0x2C);
static_assert(offsetof(SCameraBossInterestModeParam, yawRateFar0) == 0x30);
static_assert(offsetof(SCameraBossInterestModeParam, yawRateNear0) == 0x34);
static_assert(offsetof(SCameraBossInterestModeParam, yawBlendRange0) == 0x38);
static_assert(offsetof(SCameraBossInterestModeParam, yawBlendExp0) == 0x3C);
static_assert(offsetof(SCameraBossInterestModeParam, yawRateFar1) == 0x40);
static_assert(offsetof(SCameraBossInterestModeParam, yawRateNear1) == 0x44);
static_assert(offsetof(SCameraBossInterestModeParam, yawBlendRange1) == 0x48);
static_assert(offsetof(SCameraBossInterestModeParam, yawBlendExp1) == 0x4C);
static_assert(offsetof(SCameraBossInterestModeParam, yawOffsetDeg) == 0x50);
static_assert(offsetof(SCameraBossInterestModeParam, pitchOuterWidthDeg) == 0x54);
static_assert(offsetof(SCameraBossInterestModeParam, pitchInnerWidthDeg) == 0x58);
static_assert(offsetof(SCameraBossInterestModeParam, pitchRegionSizeDeg) == 0x5C);
static_assert(offsetof(SCameraBossInterestModeParam, pitchRateFar0) == 0x60);
static_assert(offsetof(SCameraBossInterestModeParam, pitchRateNear0) == 0x64);
static_assert(offsetof(SCameraBossInterestModeParam, pitchBlendRange0) == 0x68);
static_assert(offsetof(SCameraBossInterestModeParam, pitchBlendExp0) == 0x6C);
static_assert(offsetof(SCameraBossInterestModeParam, pitchRateFar1) == 0x70);
static_assert(offsetof(SCameraBossInterestModeParam, pitchRateNear1) == 0x74);
static_assert(offsetof(SCameraBossInterestModeParam, pitchBlendRange1) == 0x78);
static_assert(offsetof(SCameraBossInterestModeParam, pitchBlendExp1) == 0x7C);
static_assert(offsetof(SCameraBossInterestModeParam, pitchMaxUpDeg) == 0x80);
static_assert(offsetof(SCameraBossInterestModeParam, pitchMaxDownDeg) == 0x84);
static_assert(offsetof(SCameraBossInterestModeParam, pitchOffsetDeg) == 0x88);
static_assert(offsetof(SCameraBossInterestModeParam, warpDistThresh) == 0x8C);
static_assert(offsetof(SCameraBossInterestModeParam, warpAngleThresh) == 0x90);
static_assert(offsetof(SCameraBossInterestModeParam, vsOfstMinAngleDeg) == 0x94);
static_assert(offsetof(SCameraBossInterestModeParam, vsOfstBlendStartDeg) == 0x98);
static_assert(offsetof(SCameraBossInterestModeParam, vsOfstBlendRangeDeg) == 0x9C);
static_assert(offsetof(SCameraBossInterestModeParam, vsOfstNearRatio) == 0xA0);
static_assert(offsetof(SCameraBossInterestModeParam, localParamMode) == 0xA4);
static_assert(offsetof(SCameraBossInterestModeParam, vsSideOfst) == 0xA8);
static_assert(offsetof(SCameraBossInterestModeParam, vsSideOfstScaled) == 0xAC);
static_assert(offsetof(SCameraBossInterestModeParam, sideOfst) == 0xB0);
static_assert(offsetof(SCameraBossInterestModeParam, sideOfstScaled) == 0xB4);
static_assert(offsetof(SCameraBossInterestModeParam, upOfst) == 0xB8);
static_assert(offsetof(SCameraBossInterestModeParam, upOfstScaled) == 0xBC);
static_assert(offsetof(SCameraBossInterestModeParam, baseDistToLookAt) == 0xC0);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseMinX) == 0xC4);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseMinY) == 0xC8);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseMinZ) == 0xCC);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseDivisorX) == 0xD0);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseDivisorY) == 0xD4);
static_assert(offsetof(SCameraBossInterestModeParam, warpRiseDivisorZ) == 0xD8);
static_assert(offsetof(SCameraBossInterestModeParam, viewAngle) == 0xDC);
static_assert(offsetof(SCameraBossInterestModeParam, zoomScale) == 0xE0);
static_assert(sizeof(SCameraBossInterestModeParam) == 0xE4);
using SCameraObjectInterestModeParam = SCameraBossInterestModeParam;

struct SCameraFreeModeParam {
    std::uint8_t pad00[0x04];
    float modeLocalParam0;                    // guess
    float modeRatioStart;                     // guess
    float modeRatioTime;                      // guess
    float inputBorderYaw;                     // guess
    float inputBorderPitch;                   // guess
    float offsetYawMaxDeg;                    // guess
    float offsetYawMinDeg;                    // guess
    float offsetYawMoveInitVelocityDeg;       // guess
    float offsetYawMoveAccelDeg;              // guess
    float offsetYawMoveSlowDownAngleDeg;      // guess
    float offsetYawMoveSlowDownPower;         // guess
    float offsetYawMoveMaxVelocityDeg;        // guess
    float offsetYawMoveSlowMaxVelocityDeg;    // guess
    float offsetPitchMaxDeg;                  // guess
    float offsetPitchMinDeg;                  // guess
    float offsetPitchMoveInitVelocityDeg;     // guess
    float offsetPitchMoveAccelDeg;            // guess
    float offsetPitchMoveSlowDownAngleDeg;    // guess
    float offsetPitchMoveSlowDownPower;       // guess
    float offsetPitchMoveMaxVelocityDeg;      // guess
    float offsetPitchMoveSlowMaxVelocityDeg;  // guess
    float baseYawWeight0Deg;                  // guess
    float baseYawWeight1Deg;                  // guess
    float baseYawWeight2Deg;                  // guess
    float baseYawWeight3Deg;                  // guess
    float basePitchWeight0Deg;                // guess
    float basePitchWeight1Deg;                // guess
    float basePitchWeight2Deg;                // guess
    float basePitchWeight3Deg;                // guess
    float basePitchLimitRangeDeg;             // guess
    float basePitchLimitExp;                  // guess
    float maxPitchDeg;                        // guess
    float minPitchDeg;                        // guess
    float warpDistThresh;                     // guess
};
static_assert(offsetof(SCameraFreeModeParam, modeLocalParam0) == 0x04);
static_assert(offsetof(SCameraFreeModeParam, modeRatioStart) == 0x08);
static_assert(offsetof(SCameraFreeModeParam, modeRatioTime) == 0x0C);
static_assert(offsetof(SCameraFreeModeParam, inputBorderYaw) == 0x10);
static_assert(offsetof(SCameraFreeModeParam, inputBorderPitch) == 0x14);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMaxDeg) == 0x18);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMinDeg) == 0x1C);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveInitVelocityDeg) == 0x20);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveAccelDeg) == 0x24);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveSlowDownAngleDeg) == 0x28);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveSlowDownPower) == 0x2C);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveMaxVelocityDeg) == 0x30);
static_assert(offsetof(SCameraFreeModeParam, offsetYawMoveSlowMaxVelocityDeg) == 0x34);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMaxDeg) == 0x38);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMinDeg) == 0x3C);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveInitVelocityDeg) == 0x40);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveAccelDeg) == 0x44);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveSlowDownAngleDeg) == 0x48);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveSlowDownPower) == 0x4C);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveMaxVelocityDeg) == 0x50);
static_assert(offsetof(SCameraFreeModeParam, offsetPitchMoveSlowMaxVelocityDeg) == 0x54);
static_assert(offsetof(SCameraFreeModeParam, baseYawWeight0Deg) == 0x58);
static_assert(offsetof(SCameraFreeModeParam, baseYawWeight1Deg) == 0x5C);
static_assert(offsetof(SCameraFreeModeParam, baseYawWeight2Deg) == 0x60);
static_assert(offsetof(SCameraFreeModeParam, baseYawWeight3Deg) == 0x64);
static_assert(offsetof(SCameraFreeModeParam, basePitchWeight0Deg) == 0x68);
static_assert(offsetof(SCameraFreeModeParam, basePitchWeight1Deg) == 0x6C);
static_assert(offsetof(SCameraFreeModeParam, basePitchWeight2Deg) == 0x70);
static_assert(offsetof(SCameraFreeModeParam, basePitchWeight3Deg) == 0x74);
static_assert(offsetof(SCameraFreeModeParam, basePitchLimitRangeDeg) == 0x78);
static_assert(offsetof(SCameraFreeModeParam, basePitchLimitExp) == 0x7C);
static_assert(offsetof(SCameraFreeModeParam, maxPitchDeg) == 0x80);
static_assert(offsetof(SCameraFreeModeParam, minPitchDeg) == 0x84);
static_assert(offsetof(SCameraFreeModeParam, warpDistThresh) == 0x88);
static_assert(sizeof(SCameraFreeModeParam) == 0x8C);

// init_camera_work_struct clears each member by its size.
struct GameCameraParam {
    std::int32_t baseModeManager;  // get_cur_base_mode_manager_game_camera_param_manager
    SCameraModeManagerParam modeManager04;
    SCameraModeCommonParam commonParam;
    std::uint8_t rec1E0[0xCC];
    SCameraInterestModeParam rec2AC;
    SCameraLookAroundModeParam rec330;
    SCameraBossInterestModeParam rec400;
    SCameraObjectInterestModeParam rec4E4;
    SCameraFreeModeParam rec5C8;
};
static_assert(offsetof(GameCameraParam, baseModeManager) == 0x0);
static_assert(offsetof(GameCameraParam, modeManager04) == 0x4);
static_assert(offsetof(GameCameraParam, commonParam) == 0x4C);
static_assert(offsetof(GameCameraParam, rec1E0) == 0x1E0);
static_assert(offsetof(GameCameraParam, rec2AC) == 0x2AC);
static_assert(offsetof(GameCameraParam, rec330) == 0x330);
static_assert(offsetof(GameCameraParam, rec400) == 0x400);
static_assert(offsetof(GameCameraParam, rec4E4) == 0x4E4);
static_assert(offsetof(GameCameraParam, rec5C8) == 0x5C8);
static_assert(sizeof(GameCameraParam) == 0x654);

// reset_game_camera_param_update_data_manager allocates count * 0x65C.
struct GameCameraParamUpdateData {
    float weight;  // guess
    std::int32_t alreadySet;
    GameCameraParam param;
};
static_assert(offsetof(GameCameraParamUpdateData, weight) == 0x0);
static_assert(offsetof(GameCameraParamUpdateData, alreadySet) == 0x4);
static_assert(offsetof(GameCameraParamUpdateData, param) == 0x8);
static_assert(sizeof(GameCameraParamUpdateData) == 0x65C);

// reset_game_camera_param_update_data_manager: +0x0 the entry count, +0x4 the iosMallocAlign'd entries.
struct GameCameraParamUpdateDataManager {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t count;                        // guess
    Ptr32<GameCameraParamUpdateData> entries;  // guess
};
static_assert(offsetof(GameCameraParamUpdateDataManager, count) == 0x0);
static_assert(offsetof(GameCameraParamUpdateDataManager, entries) == 0x4);

struct GameCameraParamManager {
    std::int32_t baseModeManagerUpdate;  // is_base_mode_manager_update_game_camera_param_manager
    float interpElapsed;                 // guess
    std::int32_t cameraCutoutFlag;       // act_ / drop_camera_cutout_flag_game_camera_param_manager
    float cutoutTimer;                   // guess
    GameCameraParam interpFromParam;     // interpParam captured at a mode change; the blend source  // guess
    GameCameraParam curParam;            // get_cur_base_mode_manager_game_camera_param_manager
    GameCameraParam interpParam;         // get_interp_game_camera_param_game_camera_param_manager
    std::int32_t curBaseModeCondition;   // get_cur_base_mode_condition_game_camera_param_manager
};
static_assert(offsetof(GameCameraParamManager, baseModeManagerUpdate) == 0x0);
static_assert(offsetof(GameCameraParamManager, interpElapsed) == 0x4);
static_assert(offsetof(GameCameraParamManager, cameraCutoutFlag) == 0x8);
static_assert(offsetof(GameCameraParamManager, cutoutTimer) == 0xC);
static_assert(offsetof(GameCameraParamManager, interpFromParam) == 0x10);
static_assert(offsetof(GameCameraParamManager, curParam) == 0x664);
static_assert(offsetof(GameCameraParamManager, interpParam) == 0xCB8);
static_assert(offsetof(GameCameraParamManager, curBaseModeCondition) == 0x130C);
static_assert(sizeof(GameCameraParamManager) == 0x1310);

enum GameCameraMode : std::int32_t {      // guess
    kGameCameraModeReset = 0,             // guess
    kGameCameraModeNormal = 1,            // guess
    kGameCameraModeInterestDirReset = 2,  // guess
    kGameCameraModeLookAround = 3,        // guess
    kGameCameraModeBossInterest = 4,      // guess
    kGameCameraModeObjectInterest = 5,    // guess
    kGameCameraModeManual = 6,            // guess
    kGameCameraModeLwsFixedPoint = 7,     // guess
    kGameCameraModeLwsMovie = 8,          // guess
};

enum GameCameraJackState : std::int32_t {  // guess
    kGameCameraJackNone = 0,               // guess
    kGameCameraJacked = 1,                 // guess
    kGameCameraJackPauseRise = 2,          // guess
};

struct GameCamera {
    std::int32_t jackState;  // guess
    std::int32_t standbyOk;  // is_game_camera_standby_ok
    std::uint8_t pad08[0x08];
    CameraEtcCondition etcCondition;
    GameCameraParamManager paramManager;
    std::int32_t curMode;
    std::int32_t prevMode;  // guess
    std::uint8_t pad1368[0x08];
    CameraControlBlock controlBlock;
    std::int32_t resetCountdown;  // guess
    NormalCameraModeCtrl ctrl2C44;
    InterestCameraModeCtrl ctrl2D20;
    LookAroundCameraModeCtrl ctrl2DE0;
    BossInterestCameraModeCtrl ctrl2ED0;
    ObjectInterestCameraModeCtrl ctrl2FF0;
    FreeCameraModeCtrl ctrl3120;
    LwsAnimeModeBase lwsFixedPoint;
    LwsAnimeModeBase lwsMovie;
    std::uint8_t pauseRise[0x50];
};
static_assert(offsetof(GameCamera, jackState) == 0x0);
static_assert(offsetof(GameCamera, standbyOk) == 0x4);
static_assert(offsetof(GameCamera, etcCondition) == 0x10);
static_assert(offsetof(GameCamera, paramManager) == 0x50);
static_assert(offsetof(GameCamera, curMode) == 0x1360);
static_assert(offsetof(GameCamera, prevMode) == 0x1364);
static_assert(offsetof(GameCamera, controlBlock) == 0x1370);
static_assert(offsetof(GameCamera, resetCountdown) == 0x2C40);
static_assert(offsetof(GameCamera, ctrl2C44) == 0x2C44);
static_assert(offsetof(GameCamera, ctrl2D20) == 0x2D20);
static_assert(offsetof(GameCamera, ctrl2DE0) == 0x2DE0);
static_assert(offsetof(GameCamera, ctrl2ED0) == 0x2ED0);
static_assert(offsetof(GameCamera, ctrl2FF0) == 0x2FF0);
static_assert(offsetof(GameCamera, ctrl3120) == 0x3120);
static_assert(offsetof(GameCamera, lwsFixedPoint) == 0x3270);
static_assert(offsetof(GameCamera, lwsMovie) == 0x34E0);
static_assert(offsetof(GameCamera, pauseRise) == 0x3750);
static_assert(sizeof(GameCamera) == 0x37A0);  // create_cameraman: game camera +0x20, next member +0x37C0

}  // namespace gamecore
