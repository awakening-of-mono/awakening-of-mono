#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../manager/game_util/double_spring_interp_cntrl_struct.h"
#include "../game_util/status_manager.h"
#include "../game_util/look_at_vs_offset_struct.h"
#include "../game_util/dynamics_collision_info_struct.h"
#include "camera_follow_rot_struct.h"
#include "camera_slope_cntrl_struct.h"
#include "../../manager/game_util/aim_angle_interp_cntrl_struct.h"
#include "../../manager/game_util/interp_ratio_cntrl_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "camera_target_approach_struct.h"

// The game camera's control block (RETAIL): game camera +0x1370..+0x2C40, built by
// constructor_game_camera_cntrl_block.
namespace gamecore {

struct CameraData {
    float position[4];
    float lookAt[4];
    float direction[4];
    float yaw;
    float pitch;
    float distance;
    std::uint8_t pad3C[0x4];
};
static_assert(offsetof(CameraData, position) == 0x0);
static_assert(offsetof(CameraData, lookAt) == 0x10);
static_assert(offsetof(CameraData, direction) == 0x20);
static_assert(offsetof(CameraData, yaw) == 0x30);
static_assert(offsetof(CameraData, pitch) == 0x34);
static_assert(offsetof(CameraData, distance) == 0x38);
static_assert(sizeof(CameraData) == 0x40);

struct CameraLookAtSpring {
    ::manager::DoubleSpringInterpCntrl3D spring[2];
};
static_assert(offsetof(CameraLookAtSpring, spring) == 0x0);
static_assert(sizeof(CameraLookAtSpring) == 0x80);

struct CameraTarget {
    std::uint32_t targetObj;
    std::int32_t motionKindChange;
    std::uint8_t interpRatioCntrl08[0x1C];
    std::uint8_t pad24[0x4];
    std::int32_t prevBlendValid;              // guess
    ::manager::MotionKind prevMotionKind;     // CAM_doit_target copies blendedMotionKind here on a change; guess
    std::int32_t blendValid;                  // guess
    ::manager::MotionKind blendedMotionKind;  // blendCameraTargetBlock's output; guess
    std::int32_t motionKind;                  // guess
    ::manager::MotionKind motionKindCopy;     // CAM_doit_target copies the new motionKind record here; guess
    std::uint32_t ridingObj;
    std::uint32_t recordInfo[4];
    std::uint8_t pad2DC[0x8];
};
static_assert(offsetof(CameraTarget, targetObj) == 0x0);
static_assert(offsetof(CameraTarget, motionKindChange) == 0x4);
static_assert(offsetof(CameraTarget, interpRatioCntrl08) == 0x8);
static_assert(offsetof(CameraTarget, prevBlendValid) == 0x28);
static_assert(offsetof(CameraTarget, prevMotionKind) == 0x2C);
static_assert(offsetof(CameraTarget, blendValid) == 0x108);
static_assert(offsetof(CameraTarget, blendedMotionKind) == 0x10C);
static_assert(offsetof(CameraTarget, blendedMotionKind.motionFlags) == 0x174);
static_assert(offsetof(CameraTarget, blendedMotionKind.cameraFlags) == 0x178);
static_assert(offsetof(CameraTarget, motionKind) == 0x1E8);
static_assert(offsetof(CameraTarget, motionKindCopy) == 0x1EC);
static_assert(offsetof(CameraTarget, ridingObj) == 0x2C8);
static_assert(offsetof(CameraTarget, recordInfo) == 0x2CC);
static_assert(sizeof(CameraTarget) == 0x2E4);

struct CameraTargetVisibility {
    float visibilityPos[4];
    float filterPos[4];
    std::uint8_t pad20[0x10];
    std::int32_t returnFilterActive;  // guess
    StatusManager status;
    std::int32_t visibleWord;
    std::uint8_t pad48[0x8];
    DynamicsCollisionInfo collisionInfo;
    DynamicsCollisionInfo collisionInfoB0;
    std::uint8_t ratio110[0x20];
    std::int32_t returnCamPosi;
};
static_assert(offsetof(CameraTargetVisibility, visibilityPos) == 0x0);
static_assert(offsetof(CameraTargetVisibility, filterPos) == 0x10);
static_assert(offsetof(CameraTargetVisibility, returnFilterActive) == 0x30);
static_assert(offsetof(CameraTargetVisibility, status) == 0x34);
static_assert(offsetof(CameraTargetVisibility, visibleWord) == 0x44);
static_assert(offsetof(CameraTargetVisibility, collisionInfo) == 0x50);
static_assert(offsetof(CameraTargetVisibility, collisionInfoB0) == 0xB0);
static_assert(offsetof(CameraTargetVisibility, ratio110) == 0x110);
static_assert(offsetof(CameraTargetVisibility, returnCamPosi) == 0x130);
static_assert(sizeof(CameraTargetVisibility) == 0x134);

struct CameraDefaultAngle {
    StatusManager status00;
    ::manager::AimAngleInterpCntrl yawCntrl;    // guess
    ::manager::AimAngleInterpCntrl pitchCntrl;  // guess
    float aimYaw;                               // guess
    float aimPitch;                             // guess
    float interpStartYaw;                       // guess
    float interpStartPitch;                     // guess
    float interpYaw;                            // guess
    float interpPitch;                          // guess
    std::uint8_t pad48[0x8];
    float prevBaseDefaultDir[4];             // guess
    ::manager::InterpRatioCntrl ratioCntrl;  // guess
    std::int32_t unused_80;                  // only zeroed
    std::uint8_t pad84[0xC];
    CameraSlopeCntrl slopeCntrl;                       // guess
    float aimTargetYaw;                                // guess
    float aimTargetPitch;                              // guess
    ::manager::AimAngleInterpCntrl visibleYawCntrl;    // guess
    ::manager::AimAngleInterpCntrl visiblePitchCntrl;  // guess
    std::int32_t visibleRayStatus;                     // guess
    StatusManager visibleStatus;                       // resetDefaultAngleStatus resets it to 1  // guess
    std::uint8_t pad38C[0x4];
    CameraTargetVisibleAngleManager visibleAngleMgr;  // updateCameraTargetVisibleAngle hands +0x390 to it
    std::uint8_t pad77C[0x4];
    std::int32_t unused_780;  // only zeroed
    std::uint8_t pad784[0xC];
    float unused_790[4];      // written, never read
    float unused_7A0[4];      // only zeroed
    std::int32_t unused_7B0;  // only zeroed
    std::uint8_t pad7B4[0xC];
    float unused_7C0[4];          // only zeroed
    float unused_7D0[4];          // only zeroed
    float visibleCheckCamPos[4];  // guess
};
static_assert(offsetof(CameraDefaultAngle, status00) == 0x0);
static_assert(offsetof(CameraDefaultAngle, yawCntrl) == 0x10);
static_assert(offsetof(CameraDefaultAngle, pitchCntrl) == 0x20);
static_assert(offsetof(CameraDefaultAngle, aimYaw) == 0x30);
static_assert(offsetof(CameraDefaultAngle, aimPitch) == 0x34);
static_assert(offsetof(CameraDefaultAngle, interpStartYaw) == 0x38);
static_assert(offsetof(CameraDefaultAngle, interpStartPitch) == 0x3C);
static_assert(offsetof(CameraDefaultAngle, interpYaw) == 0x40);
static_assert(offsetof(CameraDefaultAngle, interpPitch) == 0x44);
static_assert(offsetof(CameraDefaultAngle, prevBaseDefaultDir) == 0x50);
static_assert(offsetof(CameraDefaultAngle, ratioCntrl) == 0x60);
static_assert(offsetof(CameraDefaultAngle, unused_80) == 0x80);
static_assert(offsetof(CameraDefaultAngle, slopeCntrl) == 0x90);
static_assert(offsetof(CameraDefaultAngle, aimTargetYaw) == 0x350);
static_assert(offsetof(CameraDefaultAngle, aimTargetPitch) == 0x354);
static_assert(offsetof(CameraDefaultAngle, visibleYawCntrl) == 0x358);
static_assert(offsetof(CameraDefaultAngle, visiblePitchCntrl) == 0x368);
static_assert(offsetof(CameraDefaultAngle, visibleRayStatus) == 0x378);
static_assert(offsetof(CameraDefaultAngle, visibleAngleMgr) == 0x390);
static_assert(offsetof(CameraDefaultAngle, unused_780) == 0x780);
static_assert(offsetof(CameraDefaultAngle, unused_790) == 0x790);
static_assert(offsetof(CameraDefaultAngle, unused_7A0) == 0x7A0);
static_assert(offsetof(CameraDefaultAngle, unused_7B0) == 0x7B0);
static_assert(offsetof(CameraDefaultAngle, unused_7C0) == 0x7C0);
static_assert(offsetof(CameraDefaultAngle, unused_7D0) == 0x7D0);
static_assert(offsetof(CameraDefaultAngle, visibleCheckCamPos) == 0x7E0);
static_assert(sizeof(CameraDefaultAngle) == 0x7F0);
// CameraDefaultAngle::status00's status (get_cur_attr_camera_default_angle) as updateCameraTargetAngles feeds it:
// 0 the visible ray holds, 1 it does not (is_safety_camera_default_angle is false only here), 2 the target lost angle
// applied, 3 the visible angle manager reached the normal default angle.
enum CameraDefaultAngleAttr : std::int32_t {
    kCameraDefaultAttrVisible = 0,
    kCameraDefaultAttrBlocked = 1,
    kCameraDefaultAttrLostAngle = 2,
    kCameraDefaultAttrVisibleAngle = 3,
};

struct CameraBaseLookAt {
    float prevLookAt[4];           // guess
    float lookAt[4];               // guess
    float lookAtVelocity[4];       // guess
    float lookAtVelocityLocal[4];  // guess
    float viewHalfWidth;           // guess
    float viewHalfHeight;          // guess
};
static_assert(offsetof(CameraBaseLookAt, prevLookAt) == 0x0);
static_assert(offsetof(CameraBaseLookAt, lookAt) == 0x10);
static_assert(offsetof(CameraBaseLookAt, lookAtVelocity) == 0x20);
static_assert(offsetof(CameraBaseLookAt, lookAtVelocityLocal) == 0x30);
static_assert(offsetof(CameraBaseLookAt, viewHalfWidth) == 0x40);
static_assert(offsetof(CameraBaseLookAt, viewHalfHeight) == 0x44);
static_assert(sizeof(CameraBaseLookAt) == 0x48);

struct CameraTargetOffset {
    std::uint8_t spring00[0x30];  // DoubleSpringInterpCntrl3D; its last quad is vec30
    float springOffset[4];        // guess
    std::uint8_t spring40[0x1C];  // DoubleSpringInterpCntrl; its last float is float5C
    float obstacleHeightOfst;     // guess
    float offset[4];              // guess
    float blendedOffset[4];       // guess
    float totalOffset[4];         // guess
    std::uint8_t spring90[0x1C];  // DoubleSpringInterpCntrl; its last float is floatAC
    float sideBlendRatio;         // guess
    std::int32_t prevOffsetType;  // guess
    std::uint8_t padB4[0xC];
    float vsOfstCntrlPos[4];  // guess
    LookAtVsOffset lookAtVsOffset;
    ::manager::AimAngleInterpCntrl aimYawCntrl;    // guess
    ::manager::AimAngleInterpCntrl aimPitchCntrl;  // guess
    std::int32_t nearObstacle;                     // guess
    std::uint8_t pad148[0x8];
    float nearObstacleTargetPos[4];  // guess
    ::manager::DoubleSpringInterpCntrl spring160;
    float visibleRatio;  // guess
    StatusManager status184;
    std::uint8_t pad194[0xC];
    float blockedTargetPos[4];  // guess
    float blockedCamDir[4];     // guess
};
static_assert(offsetof(CameraTargetOffset, spring00) == 0x00);
static_assert(offsetof(CameraTargetOffset, spring40) == 0x40);
static_assert(offsetof(CameraTargetOffset, spring90) == 0x90);
static_assert(offsetof(CameraTargetOffset, lookAtVsOffset) == 0xD0);
static_assert(offsetof(CameraTargetOffset, aimYawCntrl) == 0x124);
static_assert(offsetof(CameraTargetOffset, aimPitchCntrl) == 0x134);
static_assert(offsetof(CameraTargetOffset, springOffset) == 0x30);
static_assert(offsetof(CameraTargetOffset, obstacleHeightOfst) == 0x5C);
static_assert(offsetof(CameraTargetOffset, offset) == 0x60);
static_assert(offsetof(CameraTargetOffset, blendedOffset) == 0x70);
static_assert(offsetof(CameraTargetOffset, totalOffset) == 0x80);
static_assert(offsetof(CameraTargetOffset, sideBlendRatio) == 0xAC);
static_assert(offsetof(CameraTargetOffset, prevOffsetType) == 0xB0);
static_assert(offsetof(CameraTargetOffset, vsOfstCntrlPos) == 0xC0);
static_assert(offsetof(CameraTargetOffset, nearObstacle) == 0x144);
static_assert(offsetof(CameraTargetOffset, nearObstacleTargetPos) == 0x150);
static_assert(offsetof(CameraTargetOffset, spring160) == 0x160);
static_assert(offsetof(CameraTargetOffset, visibleRatio) == 0x180);
static_assert(offsetof(CameraTargetOffset, status184) == 0x184);
static_assert(offsetof(CameraTargetOffset, blockedTargetPos) == 0x1A0);
static_assert(offsetof(CameraTargetOffset, blockedCamDir) == 0x1B0);
static_assert(sizeof(CameraTargetOffset) == 0x1C0);

// One GetCollisionCameraAttributeShareArray output row: the camera attribute bits (15-20) and a weight it writes 1.0.
struct CameraAttributeShareEntry {  // guess
    std::uint64_t attributeKey;     // guess
    float weight;                   // guess
    std::uint8_t pad0C[0x4];
};
static_assert(offsetof(CameraAttributeShareEntry, attributeKey) == 0x0);
static_assert(offsetof(CameraAttributeShareEntry, weight) == 0x8);
static_assert(sizeof(CameraAttributeShareEntry) == 0x10);

struct CameraPlaceStatus {
    std::int32_t placeStatus;
    std::int32_t manageObj;
    std::int32_t manageStatusObj;  // guess
    std::int32_t hitCameraRegion;
    std::int32_t manageId;                     // guess
    float graceTimer;                          // guess
    std::int32_t bossObj;                      // guess
    std::int32_t shareArrayCount;              // guess
    CameraAttributeShareEntry shareArray[10];  // guess
    std::uint64_t selectedAttributeKey;        // guess
    std::uint8_t padC8[0x8];
    ColPlaneInfoFilter colPlaneInfoFilterD0;
    ColPlaneInfoFilter colPlaneInfoFilter150;
};
static_assert(offsetof(CameraPlaceStatus, placeStatus) == 0x0);
static_assert(offsetof(CameraPlaceStatus, manageObj) == 0x4);
static_assert(offsetof(CameraPlaceStatus, manageStatusObj) == 0x8);
static_assert(offsetof(CameraPlaceStatus, hitCameraRegion) == 0xC);
static_assert(offsetof(CameraPlaceStatus, manageId) == 0x10);
static_assert(offsetof(CameraPlaceStatus, graceTimer) == 0x14);
static_assert(offsetof(CameraPlaceStatus, bossObj) == 0x18);
static_assert(offsetof(CameraPlaceStatus, shareArrayCount) == 0x1C);
static_assert(offsetof(CameraPlaceStatus, shareArray) == 0x20);
static_assert(offsetof(CameraPlaceStatus, selectedAttributeKey) == 0xC0);
static_assert(offsetof(CameraPlaceStatus, colPlaneInfoFilterD0) == 0xD0);
static_assert(offsetof(CameraPlaceStatus, colPlaneInfoFilter150) == 0x150);
static_assert(sizeof(CameraPlaceStatus) == 0x1D0);

struct CameraObstacleAvoidCntrl {
    std::uint8_t pad00[0xC];
    std::int32_t heightRose;  // guess
    float height;
};
static_assert(offsetof(CameraObstacleAvoidCntrl, heightRose) == 0xC);
static_assert(offsetof(CameraObstacleAvoidCntrl, height) == 0x10);
static_assert(sizeof(CameraObstacleAvoidCntrl) == 0x14);

struct CameraCollisionData {
    std::uint32_t hitResult;    // guess
    std::uint32_t unused_04;    // only zeroed
    std::uint32_t pathCrossed;  // guess
    std::uint32_t warped;       // guess
    float clipPos[4];           // guess
    float clipPlane[4];         // CAM_add_plane_offset_in_position's plane  // guess
    std::uint32_t clipObj;      // GAMEUTIL_is_boss_obj's object  // guess
    std::uint8_t pad34[0xC];
    float slideMoveRatioMin;  // guess
    float slideMoveRatioMax;  // guess
};
static_assert(offsetof(CameraCollisionData, hitResult) == 0x0);
static_assert(offsetof(CameraCollisionData, unused_04) == 0x4);
static_assert(offsetof(CameraCollisionData, pathCrossed) == 0x8);
static_assert(offsetof(CameraCollisionData, warped) == 0xC);
static_assert(offsetof(CameraCollisionData, clipPos) == 0x10);
static_assert(offsetof(CameraCollisionData, clipPlane) == 0x20);
static_assert(offsetof(CameraCollisionData, clipObj) == 0x30);
static_assert(offsetof(CameraCollisionData, slideMoveRatioMin) == 0x40);
static_assert(offsetof(CameraCollisionData, slideMoveRatioMax) == 0x44);
static_assert(sizeof(CameraCollisionData) == 0x48);

// add_camera_mode_common_param_segment: 0x194-byte records; GameCameraParam +0x4C.
// SCameraModeCommonParam::baseDirectionKind: where get_base_default_direction takes the base direction.
enum CameraBaseDirectionKind : std::int32_t {
    kCameraBaseDirCharaFront = 0,   // GetCharacterClassControlFrontDirection of the object
    kCameraBaseDirPlaceStatus = 1,  // the camera place status
    kCameraBaseDirFocusNode = 2,    // the skeleton focus node's quaternion
    kCameraBaseDirNodeToNode = 3,   // from the first focus node to the second
    kCameraBaseDirLocalX = 4,       // GAMEUTIL_get_local_directionX
    kCameraBaseDirLocalY = 5,
    kCameraBaseDirLocalZ = 6,
    kCameraBaseDirPlayerSight = 7,   // nico_playerSightOnDirection
    kCameraBaseDirLocalQuatMix = 8,  // GAMEUTIL_get_local_quaternion, mixed by a ratio; guess
};

// SCameraModeCommonParam::defaultAngleMode as the runtime field watch reads it:
// 0 walking, riding and climbing, 1 while the bow is drawn,
// 2 from stage start until the first control (is_must_reach_normal_default_angle).
enum CameraDefaultAngleMode : std::int32_t {
    kCameraDefaultAngleNormal = 0,      // guess
    kCameraDefaultAngleBow = 1,         // guess
    kCameraDefaultAngleStageStart = 2,  // guess
};
// SCameraModeCommonParam::baseDistToLookAtMode 2: is_leave_camera_dist_to_look_at. Value 1 (camera_blend_regions) is
// not settled.
inline constexpr std::int32_t kCameraBaseDistToLookAtLeave = 2;
struct SCameraModeCommonParam {
    std::uint8_t pad00[0x4];
    std::int32_t defaultAngleMode;  // guess
    std::int32_t interestAllowed;   // guess
    std::int32_t manualAllowed;     // guess
    std::uint8_t pad10[0x4];
    std::int32_t lwsAnimRefSlot;          // guess
    std::int32_t targetOfstPlaceReduce;   // guess
    float targetOfstSpringK1;             // guess
    float targetOfstSpringK2;             // guess
    float targetOfstMaxSpeed1;            // guess
    float targetOfstSideSpringScale;      // guess
    std::int32_t targetOfstInterestKind;  // guess
    std::int32_t actLocalVsOfst;          // act_local_vs_ofst_camera_place_status returns 1 when it is 1  // guess
    float vsOfstMinAngleDeg;              // guess
    float vsOfstBlendStartDeg;            // guess
    float vsOfstBlendRangeDeg;            // guess
    float vsOfstNearRatio;                // guess
    float offsetLimitX;                   // guess
    float offsetLimitY;                   // guess
    float vsSideOfst;                     // guess
    float vsSideOfstScaled;               // guess
    float sideOfst;                       // guess
    float sideOfstScaled;                 // guess
    float upOfst;                         // guess
    float upOfstScaled;                   // guess
    float followTargetSpringK;            // guess
    float followYawWeight;                // guess
    float followYawDirScale;              // guess
    float targetAngleMinDeg;              // guess
    float targetAngleMaxDeg;              // guess
    float targetYawOffsetMaxDeg;          // guess
    float followYawRegionWidthDeg;        // guess
    float followPitchWeight;              // guess
    float followPitchUpperLimit;          // guess
    float followPitchLowerLimit;          // guess
    std::int32_t baseDirectionKind;       // guess
    std::int32_t baseDirectionObj;        // guess
    std::uint8_t pad94[0x4];
    std::int32_t baseDirectionNodeRef;  // guess
    std::int32_t baseDirectionObj2;     // guess
    std::uint8_t padA0[0x4];
    std::int32_t baseDirectionNodeRef2;    // guess
    std::int32_t baseDirectionYawOnly;     // guess
    float targetPitchMaxUp;                // guess
    float targetPitchMaxDown;              // guess
    std::int32_t defaultAngleRatioInterp;  // guess
    float defaultYawInterpSpeed;           // guess
    float defaultYawInterpMaxAngle;        // guess
    float defaultPitchInterpSpeed;         // guess
    float defaultPitchInterpMaxAngle;      // guess
    float yawOffset;                       // guess
    float pitchOffset;                     // guess
    std::int32_t targetLostAngleEnable;    // guess
    float slopePitchSpringKA;              // guess
    float slopePitchSpringKB;              // guess
    float slopePitchSpringMaxSpeedA;       // guess
    float slopePitchMaxDeg;                // guess
    float slopePitchMinDeg;                // guess
    std::int32_t slopeDirectionWeight;     // guess
    float slopeAngleThresholdDeg;          // guess
    float slopeRateUp;                     // guess
    float slopeRateDown;                   // guess
    float slopeSnapStepDeg;                // guess
    std::int32_t cliffRiseEnable;          // guess
    float riseAngleThresholdDeg;           // guess
    float riseAngleScale;                  // guess
    float riseSnapStepDeg;                 // guess
    float riseReach;                       // guess
    float riseNearDistance;                // guess
    std::int32_t riseSweepSteps;           // guess
    std::int32_t approachRiseEnable;       // guess
    float warpRiseSpringK1;                // guess
    float warpRiseSpringK2;                // guess
    float warpRiseMaxSpeed1;               // guess
    float warpRiseMinX;                    // guess
    float warpRiseMinY;                    // guess
    float warpRiseMinZ;                    // guess
    float warpRiseDivisorX;                // guess
    float warpRiseDivisorY;                // guess
    float warpRiseDivisorZ;                // guess
    std::int32_t baseDistToLookAtMode;     // guess
    float distSpringK1;                    // guess
    float distSpringK2;                    // guess
    float distMaxSpeed1;                   // guess
    float filterBaseDistToLookAt;
    float viewAngleSpringK1;           // guess
    float viewAngleSpringK2;           // guess
    float viewAngleMaxSpeed1;          // guess
    float viewAngle;                   // guess
    float zoomScale;                   // guess
    std::int32_t targetRollEnable;     // guess
    std::int32_t targetRollUseParent;  // guess
    float targetRollScale;             // guess
    float rollSpringK1;                // guess
    float rollSpringK2;                // guess
    float rollMaxSpeed1;               // guess
    float timeScaleSpringK1;           // guess
    float timeScaleSpringK2;           // guess
    float timeScaleMaxSpeed1;          // guess
    float timeScaleRatio;              // guess
    std::uint8_t pad190[0x4];
};
static_assert(offsetof(SCameraModeCommonParam, defaultAngleMode) == 0x4);
static_assert(offsetof(SCameraModeCommonParam, interestAllowed) == 0x8);
static_assert(offsetof(SCameraModeCommonParam, manualAllowed) == 0xC);
static_assert(offsetof(SCameraModeCommonParam, lwsAnimRefSlot) == 0x14);
static_assert(offsetof(SCameraModeCommonParam, targetOfstPlaceReduce) == 0x18);
static_assert(offsetof(SCameraModeCommonParam, targetOfstSpringK1) == 0x1C);
static_assert(offsetof(SCameraModeCommonParam, targetOfstSpringK2) == 0x20);
static_assert(offsetof(SCameraModeCommonParam, targetOfstMaxSpeed1) == 0x24);
static_assert(offsetof(SCameraModeCommonParam, targetOfstSideSpringScale) == 0x28);
static_assert(offsetof(SCameraModeCommonParam, targetOfstInterestKind) == 0x2C);
static_assert(offsetof(SCameraModeCommonParam, actLocalVsOfst) == 0x30);
static_assert(offsetof(SCameraModeCommonParam, vsOfstMinAngleDeg) == 0x34);
static_assert(offsetof(SCameraModeCommonParam, vsOfstBlendStartDeg) == 0x38);
static_assert(offsetof(SCameraModeCommonParam, vsOfstBlendRangeDeg) == 0x3C);
static_assert(offsetof(SCameraModeCommonParam, vsOfstNearRatio) == 0x40);
static_assert(offsetof(SCameraModeCommonParam, offsetLimitX) == 0x44);
static_assert(offsetof(SCameraModeCommonParam, offsetLimitY) == 0x48);
static_assert(offsetof(SCameraModeCommonParam, vsSideOfst) == 0x4C);
static_assert(offsetof(SCameraModeCommonParam, vsSideOfstScaled) == 0x50);
static_assert(offsetof(SCameraModeCommonParam, sideOfst) == 0x54);
static_assert(offsetof(SCameraModeCommonParam, sideOfstScaled) == 0x58);
static_assert(offsetof(SCameraModeCommonParam, upOfst) == 0x5C);
static_assert(offsetof(SCameraModeCommonParam, upOfstScaled) == 0x60);
static_assert(offsetof(SCameraModeCommonParam, followTargetSpringK) == 0x64);
static_assert(offsetof(SCameraModeCommonParam, followYawWeight) == 0x68);
static_assert(offsetof(SCameraModeCommonParam, followYawDirScale) == 0x6C);
static_assert(offsetof(SCameraModeCommonParam, targetAngleMinDeg) == 0x70);
static_assert(offsetof(SCameraModeCommonParam, targetAngleMaxDeg) == 0x74);
static_assert(offsetof(SCameraModeCommonParam, targetYawOffsetMaxDeg) == 0x78);
static_assert(offsetof(SCameraModeCommonParam, followYawRegionWidthDeg) == 0x7C);
static_assert(offsetof(SCameraModeCommonParam, followPitchWeight) == 0x80);
static_assert(offsetof(SCameraModeCommonParam, followPitchUpperLimit) == 0x84);
static_assert(offsetof(SCameraModeCommonParam, followPitchLowerLimit) == 0x88);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionKind) == 0x8C);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionObj) == 0x90);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionNodeRef) == 0x98);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionObj2) == 0x9C);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionNodeRef2) == 0xA4);
static_assert(offsetof(SCameraModeCommonParam, baseDirectionYawOnly) == 0xA8);
static_assert(offsetof(SCameraModeCommonParam, targetPitchMaxUp) == 0xAC);
static_assert(offsetof(SCameraModeCommonParam, targetPitchMaxDown) == 0xB0);
static_assert(offsetof(SCameraModeCommonParam, defaultAngleRatioInterp) == 0xB4);
static_assert(offsetof(SCameraModeCommonParam, defaultYawInterpSpeed) == 0xB8);
static_assert(offsetof(SCameraModeCommonParam, defaultYawInterpMaxAngle) == 0xBC);
static_assert(offsetof(SCameraModeCommonParam, defaultPitchInterpSpeed) == 0xC0);
static_assert(offsetof(SCameraModeCommonParam, defaultPitchInterpMaxAngle) == 0xC4);
static_assert(offsetof(SCameraModeCommonParam, yawOffset) == 0xC8);
static_assert(offsetof(SCameraModeCommonParam, pitchOffset) == 0xCC);
static_assert(offsetof(SCameraModeCommonParam, targetLostAngleEnable) == 0xD0);
static_assert(offsetof(SCameraModeCommonParam, slopePitchSpringKA) == 0xD4);
static_assert(offsetof(SCameraModeCommonParam, slopePitchSpringKB) == 0xD8);
static_assert(offsetof(SCameraModeCommonParam, slopePitchSpringMaxSpeedA) == 0xDC);
static_assert(offsetof(SCameraModeCommonParam, slopePitchMaxDeg) == 0xE0);
static_assert(offsetof(SCameraModeCommonParam, slopePitchMinDeg) == 0xE4);
static_assert(offsetof(SCameraModeCommonParam, slopeDirectionWeight) == 0xE8);
static_assert(offsetof(SCameraModeCommonParam, slopeAngleThresholdDeg) == 0xEC);
static_assert(offsetof(SCameraModeCommonParam, slopeRateUp) == 0xF0);
static_assert(offsetof(SCameraModeCommonParam, slopeRateDown) == 0xF4);
static_assert(offsetof(SCameraModeCommonParam, slopeSnapStepDeg) == 0xF8);
static_assert(offsetof(SCameraModeCommonParam, cliffRiseEnable) == 0xFC);
static_assert(offsetof(SCameraModeCommonParam, riseAngleThresholdDeg) == 0x100);
static_assert(offsetof(SCameraModeCommonParam, riseAngleScale) == 0x104);
static_assert(offsetof(SCameraModeCommonParam, riseSnapStepDeg) == 0x108);
static_assert(offsetof(SCameraModeCommonParam, riseReach) == 0x10C);
static_assert(offsetof(SCameraModeCommonParam, riseNearDistance) == 0x110);
static_assert(offsetof(SCameraModeCommonParam, riseSweepSteps) == 0x114);
static_assert(offsetof(SCameraModeCommonParam, approachRiseEnable) == 0x118);
static_assert(offsetof(SCameraModeCommonParam, warpRiseSpringK1) == 0x11C);
static_assert(offsetof(SCameraModeCommonParam, warpRiseSpringK2) == 0x120);
static_assert(offsetof(SCameraModeCommonParam, warpRiseMaxSpeed1) == 0x124);
static_assert(offsetof(SCameraModeCommonParam, warpRiseMinX) == 0x128);
static_assert(offsetof(SCameraModeCommonParam, warpRiseMinY) == 0x12C);
static_assert(offsetof(SCameraModeCommonParam, warpRiseMinZ) == 0x130);
static_assert(offsetof(SCameraModeCommonParam, warpRiseDivisorX) == 0x134);
static_assert(offsetof(SCameraModeCommonParam, warpRiseDivisorY) == 0x138);
static_assert(offsetof(SCameraModeCommonParam, warpRiseDivisorZ) == 0x13C);
static_assert(offsetof(SCameraModeCommonParam, baseDistToLookAtMode) == 0x140);
static_assert(offsetof(SCameraModeCommonParam, distSpringK1) == 0x144);
static_assert(offsetof(SCameraModeCommonParam, distSpringK2) == 0x148);
static_assert(offsetof(SCameraModeCommonParam, distMaxSpeed1) == 0x14C);
static_assert(offsetof(SCameraModeCommonParam, filterBaseDistToLookAt) == 0x150);
static_assert(offsetof(SCameraModeCommonParam, viewAngleSpringK1) == 0x154);
static_assert(offsetof(SCameraModeCommonParam, viewAngleSpringK2) == 0x158);
static_assert(offsetof(SCameraModeCommonParam, viewAngleMaxSpeed1) == 0x15C);
static_assert(offsetof(SCameraModeCommonParam, viewAngle) == 0x160);
static_assert(offsetof(SCameraModeCommonParam, zoomScale) == 0x164);
static_assert(offsetof(SCameraModeCommonParam, targetRollEnable) == 0x168);
static_assert(offsetof(SCameraModeCommonParam, targetRollUseParent) == 0x16C);
static_assert(offsetof(SCameraModeCommonParam, targetRollScale) == 0x170);
static_assert(offsetof(SCameraModeCommonParam, rollSpringK1) == 0x174);
static_assert(offsetof(SCameraModeCommonParam, rollSpringK2) == 0x178);
static_assert(offsetof(SCameraModeCommonParam, rollMaxSpeed1) == 0x17C);
static_assert(offsetof(SCameraModeCommonParam, timeScaleSpringK1) == 0x180);
static_assert(offsetof(SCameraModeCommonParam, timeScaleSpringK2) == 0x184);
static_assert(offsetof(SCameraModeCommonParam, timeScaleMaxSpeed1) == 0x188);
static_assert(offsetof(SCameraModeCommonParam, timeScaleRatio) == 0x18C);
static_assert(sizeof(SCameraModeCommonParam) == 0x194);

struct CameraViewAngleCntrl {
    ::manager::DoubleSpringInterpCntrl spring00;
    ::manager::DoubleSpringInterpCntrl spring20;
};
static_assert(offsetof(CameraViewAngleCntrl, spring00) == 0x0);
static_assert(offsetof(CameraViewAngleCntrl, spring20) == 0x20);
static_assert(sizeof(CameraViewAngleCntrl) == 0x40);

struct CameraTargetLostAngle {
    std::int32_t attr;
    std::uint8_t pad04[0xC];
    float lostDir[4];  // guess
    float yaw;         // guess
    float pitch;       // guess
    std::uint8_t pad28[0x8];
    float lostPos[4];  // guess
};
static_assert(offsetof(CameraTargetLostAngle, attr) == 0x0);
static_assert(offsetof(CameraTargetLostAngle, lostDir) == 0x10);
static_assert(offsetof(CameraTargetLostAngle, yaw) == 0x20);
static_assert(offsetof(CameraTargetLostAngle, pitch) == 0x24);
static_assert(offsetof(CameraTargetLostAngle, lostPos) == 0x30);
static_assert(sizeof(CameraTargetLostAngle) == 0x40);

// CameraDistToLookAt::rewindStatus, as checkEventDistanceState writes it: 1 while rewindWaitTime runs, 2 once the
// rewind has begun (rewindBeginDistToTarget taken); setEventScriptEnable and the default-angle reset return it to 0.
enum CameraRewindStatus : std::int32_t {
    kCameraRewindIdle = 0,     // guess
    kCameraRewindWaiting = 1,  // guess
    kCameraRewindActive = 2,   // guess
};
struct CameraDistToLookAt {
    ::manager::DoubleSpringInterpCntrl spring00;
    float distance;  // guess
    std::uint8_t pad24[0xC];
    std::int32_t rewindStatus;  // guess
    float rewindWaitTime;       // guess
    float rewindBeginDistToTarget;
    std::uint8_t pad3C[0x4];
    float savedLookAt[4];     // guess
    float savedDirection[4];  // guess
    float visibleTime;        // guess
    std::uint8_t pad64[0xC];
    float interpTime;            // guess
    std::int32_t interpElapsed;  // guess
    float interpTargetDist;      // guess
    float stretchPhaseRatio;
};
static_assert(offsetof(CameraDistToLookAt, spring00) == 0x0);
static_assert(offsetof(CameraDistToLookAt, distance) == 0x20);
static_assert(offsetof(CameraDistToLookAt, rewindStatus) == 0x30);
static_assert(offsetof(CameraDistToLookAt, rewindWaitTime) == 0x34);
static_assert(offsetof(CameraDistToLookAt, rewindBeginDistToTarget) == 0x38);
static_assert(offsetof(CameraDistToLookAt, savedLookAt) == 0x40);
static_assert(offsetof(CameraDistToLookAt, savedDirection) == 0x50);
static_assert(offsetof(CameraDistToLookAt, visibleTime) == 0x60);
static_assert(offsetof(CameraDistToLookAt, interpTime) == 0x70);
static_assert(offsetof(CameraDistToLookAt, interpElapsed) == 0x74);
static_assert(offsetof(CameraDistToLookAt, interpTargetDist) == 0x78);
static_assert(offsetof(CameraDistToLookAt, stretchPhaseRatio) == 0x7C);
static_assert(sizeof(CameraDistToLookAt) == 0x80);

struct CameraWarpCntrl {
    std::int32_t collisionWarpEnable;  // guess
    float unused_collisionWarped;      // written, never read; guess
    float collisionWarpTime;           // guess
    std::int32_t invisibleWarpMode;    // guess
    float invisibleWarpTime;           // guess
    float invisibleWarpApplyRange[2];
    std::int32_t nearWarpEnable;  // guess
    float nearTime;               // guess
    std::int32_t nearActive;      // guess
    std::int32_t warpOrder;
    std::int32_t trackingActive;  // guess
    float trackedPos[4];          // guess
};
static_assert(offsetof(CameraWarpCntrl, collisionWarpEnable) == 0x0);
static_assert(offsetof(CameraWarpCntrl, unused_collisionWarped) == 0x4);
static_assert(offsetof(CameraWarpCntrl, collisionWarpTime) == 0x8);
static_assert(offsetof(CameraWarpCntrl, invisibleWarpMode) == 0xC);
static_assert(offsetof(CameraWarpCntrl, invisibleWarpTime) == 0x10);
static_assert(offsetof(CameraWarpCntrl, invisibleWarpApplyRange) == 0x14);
static_assert(offsetof(CameraWarpCntrl, nearWarpEnable) == 0x1C);
static_assert(offsetof(CameraWarpCntrl, nearTime) == 0x20);
static_assert(offsetof(CameraWarpCntrl, nearActive) == 0x24);
static_assert(offsetof(CameraWarpCntrl, warpOrder) == 0x28);
static_assert(offsetof(CameraWarpCntrl, trackingActive) == 0x2C);
static_assert(offsetof(CameraWarpCntrl, trackedPos) == 0x30);
static_assert(sizeof(CameraWarpCntrl) == 0x40);

// CameraWarpCntrl::invisibleWarpMode: when accumulateCameraDistance counts warp time while the target is hidden.
enum CameraInvisibleWarpMode : std::int32_t {
    kCameraInvisibleWarpOff = 0,
    kCameraInvisibleWarpAlways = 1,
    kCameraInvisibleWarpYaw = 2,       // only once the yaw is near the target yaw
    kCameraInvisibleWarpYawPitch = 3,  // yaw and pitch both near
};

// CameraControlBlock::finalUpdate: constructor_camera_final_update sets lwsSlot to -1 and builds the spring;
// updateCameraAimSpring steps the spring, refreshCameraTargetGeometry boots the LWS camera into lwsSlot.
struct CameraFinalUpdateWork {  // guess
    std::int32_t lwsSlot;       // guess
    std::uint8_t pad04[0xC];
    ::manager::DoubleSpringInterpCntrl3D aimSpring;  // guess
};
static_assert(offsetof(CameraFinalUpdateWork, lwsSlot) == 0x0);
static_assert(offsetof(CameraFinalUpdateWork, aimSpring) == 0x10);
static_assert(sizeof(CameraFinalUpdateWork) == 0x50);

// The object codes getCameraObjById and getCameraFocusNodePosByType take (SCameraModeCommonParam's
// object fields); getCameraObjById returns no object for 100 and 105.
enum CameraObjCode : std::int32_t {
    kCameraObjNone = 100,          // guess
    kCameraObjTarget = 101,        // CAM_get_target_obj
    kCameraObjTargetParent = 102,  // the place status's object at place status 2, else the target's parent
    kCameraObjPlaceStatus = 103,   // the place status's object
    kCameraObjBoss = 104,          // GAMEUTIL_get_boss_obj
    kCameraObjLookAt = 105,        // getCameraFocusNodePosByType: camData[0].lookAt
};

struct CameraControlBlock {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<SCameraModeCommonParam> commonParam;
    std::int32_t interestAllowed;  // guess
    std::int32_t manualAllowed;    // guess
    float yawInput;                // guess
    float pitchInput;              // guess
    float modeLocalParam[16];      // guess
    std::uint8_t pad54[0xC];
    CameraData camData[5];
    float lookAtXZDist;  // guess
    ::manager::DoubleSpringInterpCntrl rollSpring;
    float roll;  // guess
    CameraViewAngleCntrl viewAngleCntrl;
    ::manager::DoubleSpringInterpCntrl timeScaleRatioSpring;  // guess
    float modeTime;                                           // guess
    float modeEnterYawSpeed;                                  // guess
    float modeEnterPitchSpeed;                                // guess
    float yawSpeed;                                           // guess
    float pitchSpeed;                                         // guess
    CameraTarget camTarget;
    CameraTargetVisibility targetVisibility;
    std::uint8_t pad654[0xC];
    CameraTargetLostAngle targetLostAngle;
    std::uint8_t targetApproach[0x44];
    std::uint8_t aimAngleRot6E4[0x24];
    std::uint8_t interpRatioCntrl708[0x1C];
    std::uint8_t pad724[0xC];
    CameraDefaultAngle defaultAngle;
    float defaultDir[4];       // guess
    float defaultYaw;          // guess
    float defaultPitch;        // guess
    std::int32_t yawMoving;    // guess
    std::int32_t pitchMoving;  // guess
    CameraLookAtSpring lookAtSpring;
    CameraBaseLookAt baseLookAt;
    std::uint8_t pad1008[0x8];
    float smoothLookAt[4];   // guess
    float smoothLookAtDist;  // guess
    std::uint8_t pad1024[0xC];
    CameraTargetOffset targetOffset;
    CameraDistToLookAt distToLookAt;
    CameraPlaceStatus placeStatus;
    std::uint8_t colPlaneInfo[0x60];
    CameraFollowRot followRot;
    std::uint8_t viewCutAvoidCntrl[0x9C];
    CameraObstacleAvoidCntrl obstacleAvoidCntrl;
    std::uint8_t finalUpdate[0x50];
    CameraCollisionData collisionData;
    std::uint8_t pad17F8[0x8];
    std::uint8_t collisionFinder1800[0x14];
    std::uint8_t collisionFinder1814[0x14];
    float timer;
    std::int32_t collisionStuckCount;  // guess
    std::int32_t collisionHit;         // guess
    std::int32_t collisionClear;       // guess
    std::int32_t collisionWarped;      // guess
    std::uint8_t pad183C[0x4];
    CameraWarpCntrl warpCntrl;
    float unused_1880[4];           // written, never read
    float unused_1890[4];           // written, never read
    float unused_18A0[4];           // only zeroed
    float unused_18B0[4];           // written, never read
    std::int32_t aimRegionHeld;     // guess
    float aimRegionHoldTime;        // guess
    std::int32_t yawPitchGettable;  // guess
    std::uint8_t pad18CC[0x4];
};
static_assert(offsetof(CameraControlBlock, commonParam) == 0x0);
static_assert(offsetof(CameraControlBlock, interestAllowed) == 0x4);
static_assert(offsetof(CameraControlBlock, manualAllowed) == 0x8);
static_assert(offsetof(CameraControlBlock, yawInput) == 0xC);
static_assert(offsetof(CameraControlBlock, pitchInput) == 0x10);
static_assert(offsetof(CameraControlBlock, modeLocalParam) == 0x14);
static_assert(offsetof(CameraControlBlock, camData) == 0x60);
static_assert(offsetof(CameraControlBlock, camData) + 1 * sizeof(CameraData) == 0xA0);
static_assert(offsetof(CameraControlBlock, camData) + 2 * sizeof(CameraData) == 0xE0);
static_assert(offsetof(CameraControlBlock, camData) + 3 * sizeof(CameraData) == 0x120);
static_assert(offsetof(CameraControlBlock, camData) + 4 * sizeof(CameraData) == 0x160);
static_assert(offsetof(CameraControlBlock, lookAtXZDist) == 0x1A0);
static_assert(offsetof(CameraControlBlock, rollSpring) == 0x1A4);
static_assert(offsetof(CameraControlBlock, roll) == 0x1C4);
static_assert(offsetof(CameraControlBlock, viewAngleCntrl) == 0x1C8);
static_assert(offsetof(CameraControlBlock, timeScaleRatioSpring) == 0x208);
static_assert(offsetof(CameraControlBlock, modeTime) == 0x228);
static_assert(offsetof(CameraControlBlock, modeEnterYawSpeed) == 0x22C);
static_assert(offsetof(CameraControlBlock, modeEnterPitchSpeed) == 0x230);
static_assert(offsetof(CameraControlBlock, yawSpeed) == 0x234);
static_assert(offsetof(CameraControlBlock, pitchSpeed) == 0x238);
static_assert(offsetof(CameraControlBlock, camTarget) == 0x23C);
static_assert(offsetof(CameraControlBlock, targetVisibility) == 0x520);
static_assert(offsetof(CameraControlBlock, targetLostAngle) == 0x660);
static_assert(offsetof(CameraControlBlock, targetApproach) == 0x6A0);
static_assert(offsetof(CameraControlBlock, aimAngleRot6E4) == 0x6E4);
static_assert(offsetof(CameraControlBlock, interpRatioCntrl708) == 0x708);
static_assert(offsetof(CameraControlBlock, defaultAngle) == 0x730);
static_assert(offsetof(CameraControlBlock, defaultDir) == 0xF20);
static_assert(offsetof(CameraControlBlock, defaultYaw) == 0xF30);
static_assert(offsetof(CameraControlBlock, defaultPitch) == 0xF34);
static_assert(offsetof(CameraControlBlock, yawMoving) == 0xF38);
static_assert(offsetof(CameraControlBlock, pitchMoving) == 0xF3C);
static_assert(offsetof(CameraControlBlock, lookAtSpring) == 0xF40);
static_assert(offsetof(CameraControlBlock, lookAtSpring) + sizeof(::manager::DoubleSpringInterpCntrl3D) == 0xF80);
static_assert(offsetof(CameraControlBlock, baseLookAt) == 0xFC0);
static_assert(offsetof(CameraControlBlock, smoothLookAt) == 0x1010);
static_assert(offsetof(CameraControlBlock, smoothLookAtDist) == 0x1020);
static_assert(offsetof(CameraControlBlock, targetOffset) == 0x1030);
static_assert(offsetof(CameraControlBlock, distToLookAt) == 0x11F0);
static_assert(offsetof(CameraControlBlock, placeStatus) == 0x1270);
static_assert(offsetof(CameraControlBlock, colPlaneInfo) == 0x1440);
static_assert(offsetof(CameraControlBlock, followRot) == 0x14A0);
static_assert(offsetof(CameraControlBlock, viewCutAvoidCntrl) == 0x16B0);
static_assert(offsetof(CameraControlBlock, obstacleAvoidCntrl) == 0x174C);
static_assert(offsetof(CameraControlBlock, finalUpdate) == 0x1760);
static_assert(offsetof(CameraControlBlock, collisionData) == 0x17B0);
static_assert(offsetof(CameraControlBlock, collisionFinder1800) == 0x1800);
static_assert(offsetof(CameraControlBlock, collisionFinder1814) == 0x1814);
static_assert(offsetof(CameraControlBlock, timer) == 0x1828);
static_assert(offsetof(CameraControlBlock, collisionStuckCount) == 0x182C);
static_assert(offsetof(CameraControlBlock, collisionHit) == 0x1830);
static_assert(offsetof(CameraControlBlock, collisionClear) == 0x1834);
static_assert(offsetof(CameraControlBlock, collisionWarped) == 0x1838);
static_assert(offsetof(CameraControlBlock, warpCntrl) == 0x1840);
static_assert(offsetof(CameraControlBlock, unused_1880) == 0x1880);
static_assert(offsetof(CameraControlBlock, unused_1890) == 0x1890);
static_assert(offsetof(CameraControlBlock, unused_18A0) == 0x18A0);
static_assert(offsetof(CameraControlBlock, unused_18B0) == 0x18B0);
static_assert(offsetof(CameraControlBlock, aimRegionHeld) == 0x18C0);
static_assert(offsetof(CameraControlBlock, aimRegionHoldTime) == 0x18C4);
static_assert(offsetof(CameraControlBlock, yawPitchGettable) == 0x18C8);
static_assert(sizeof(CameraControlBlock) == 0x18D0);

}  // namespace gamecore
