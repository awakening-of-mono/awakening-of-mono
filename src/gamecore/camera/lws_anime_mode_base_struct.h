#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// CAM_get_base_space_posi_and_axisXYZ writes the four vectors.
struct CamBaseSpace {
    float posi[4];
    float axisX[4];
    float axisY[4];
    float axisZ[4];
};
static_assert(offsetof(CamBaseSpace, posi) == 0x0);
static_assert(offsetof(CamBaseSpace, axisX) == 0x10);
static_assert(offsetof(CamBaseSpace, axisY) == 0x20);
static_assert(offsetof(CamBaseSpace, axisZ) == 0x30);
static_assert(sizeof(CamBaseSpace) == 0x40);

// CAM_copy_camera_base_data copies 0x30; CAM_set_all_camera_base_data and CAM_get_interp_cam_and_look_at_posi show the two vectors.
struct CameraBaseData {
    float camPosi[4];
    float lookAtPosi[4];
    float roll;  // guess
    float viewAngle;
    float timeScaleRatio;
    std::uint8_t pad2C[0x4];
};
static_assert(offsetof(CameraBaseData, camPosi) == 0x0);
static_assert(offsetof(CameraBaseData, lookAtPosi) == 0x10);
static_assert(offsetof(CameraBaseData, roll) == 0x20);
static_assert(offsetof(CameraBaseData, viewAngle) == 0x24);
static_assert(offsetof(CameraBaseData, timeScaleRatio) == 0x28);
static_assert(sizeof(CameraBaseData) == 0x30);

// constructor_camera_lws_anime_data and get_camera_lws_animation_data fill it; LwsAnimeModeBase holds it at +0x170, next member +0x200.
struct CameraLwsAnimeData {
    std::int32_t hasInterest;  // guess
    std::int32_t baseSpaceParentObj0;
    std::int32_t baseSpaceNodeId0;  // guess
    std::uint8_t padC[0x4];
    float sampledEyeEuler[4];  // guess
    float eyeEuler[4];         // guess
    float sampledEyePos[4];    // guess
    float eyePos[4];           // guess
    std::int32_t baseSpaceParentObj1;
    std::int32_t baseSpaceNodeId1;  // guess
    std::uint8_t pad58[0x8];
    float sampledInterestPos[4];  // guess
    float interestPos[4];         // guess
    std::int32_t hasViewAngle;    // guess
    float viewAngle;              // guess
    float unused_88;              // written, never read
    float timeScaleRatio;  // guess
};
static_assert(offsetof(CameraLwsAnimeData, hasInterest) == 0x0);
static_assert(offsetof(CameraLwsAnimeData, baseSpaceParentObj0) == 0x4);
static_assert(offsetof(CameraLwsAnimeData, baseSpaceNodeId0) == 0x8);
static_assert(offsetof(CameraLwsAnimeData, sampledEyeEuler) == 0x10);
static_assert(offsetof(CameraLwsAnimeData, eyeEuler) == 0x20);
static_assert(offsetof(CameraLwsAnimeData, sampledEyePos) == 0x30);
static_assert(offsetof(CameraLwsAnimeData, eyePos) == 0x40);
static_assert(offsetof(CameraLwsAnimeData, baseSpaceParentObj1) == 0x50);
static_assert(offsetof(CameraLwsAnimeData, baseSpaceNodeId1) == 0x54);
static_assert(offsetof(CameraLwsAnimeData, sampledInterestPos) == 0x60);
static_assert(offsetof(CameraLwsAnimeData, interestPos) == 0x70);
static_assert(offsetof(CameraLwsAnimeData, hasViewAngle) == 0x80);
static_assert(offsetof(CameraLwsAnimeData, viewAngle) == 0x84);
static_assert(offsetof(CameraLwsAnimeData, unused_88) == 0x88);
static_assert(offsetof(CameraLwsAnimeData, timeScaleRatio) == 0x8C);
static_assert(sizeof(CameraLwsAnimeData) == 0x90);

enum LwsInterpState : std::int32_t {  // guess
    kLwsInterpIn = 0,                 // guess
    kLwsInterpInDone = 1,             // guess
    kLwsInterpOut = 2,                // guess
    kLwsInterpHold = 3,               // guess
    kLwsInterpEnd = 4,                // guess
};

// get_cur_using_lws_anime_mode_base_class returns game camera +0x3270 or +0x34E0. Stride 0x270; the next member is +0x3750.
struct LwsAnimeModeBase {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    CamBaseSpace eyeBaseSpace;     // guess
    CamBaseSpace lookAtBaseSpace;  // guess
    std::int32_t gameModeSetCount;
    std::int32_t cutStart;        // guess
    std::int32_t bgmDemoPending;  // guess
    std::int32_t interpState;     // guess
    Ptr32<void> lwsAnimation;
    std::int32_t streamMoviePlaying;
    std::int32_t noInterp;  // guess
    std::int32_t keepTarget;  // flags bit 6; non-zero skips the camera target refinement  // guess
    std::int32_t demoBar;
    float aimYawLimitPos;         // degrees; the aim-angle spring limits  // guess
    float aimYawLimitNeg;         // degrees; the aim-angle spring limits  // guess
    float aimPitchLimitUp;        // degrees; the aim-angle spring limits  // guess
    float aimPitchLimitDown;      // degrees; the aim-angle spring limits  // guess
    float zoomScale;              // guess
    std::int32_t collisionCheck;  // guess
    float collisionMinRadius;     // guess
    float collisionBaseRadius;    // guess
    std::int32_t gameModeSetFlag;
    std::int32_t attentionHeadActFlag;
    Ptr32<void> parentObj;
    std::int32_t interpMode;     // guess
    float interpCurvePower;      // guess
    std::int32_t outInterpType;  // guess
    std::int32_t directionMode;  // guess
    float dirValueX;  // X/Y: yaw/pitch offsets in degrees in direction modes 2-3; XYZ: an LW direction in 4-5  // guess
    float dirValueY;  // guess
    float dirValueZ;  // guess
    float outDirTime;   // guess
    float outDistTime;  // guess
    float baseDistToLookAt;
    std::int32_t bootByScript;
    std::int32_t holdAtEnd;  // guess
    float interpTime;
    float interpTime2;
    std::uint8_t pad108[0x8];
    CameraBaseData startBaseData;     // guess
    CameraBaseData outStartBaseData;  // guess
    CameraLwsAnimeData lwsAnimeData;
    CameraBaseData lwsBaseData;    // guess
    CameraBaseData curBaseData;    // guess
    std::int32_t collisionStatus;  // guess
    std::uint8_t pad264[0xC];
};
static_assert(offsetof(LwsAnimeModeBase, eyeBaseSpace) == 0x0);
static_assert(offsetof(LwsAnimeModeBase, lookAtBaseSpace) == 0x40);
static_assert(offsetof(LwsAnimeModeBase, gameModeSetCount) == 0x80);
static_assert(offsetof(LwsAnimeModeBase, cutStart) == 0x84);
static_assert(offsetof(LwsAnimeModeBase, bgmDemoPending) == 0x88);
static_assert(offsetof(LwsAnimeModeBase, interpState) == 0x8C);
static_assert(offsetof(LwsAnimeModeBase, lwsAnimation) == 0x90);
static_assert(offsetof(LwsAnimeModeBase, streamMoviePlaying) == 0x94);
static_assert(offsetof(LwsAnimeModeBase, noInterp) == 0x98);
static_assert(offsetof(LwsAnimeModeBase, keepTarget) == 0x9C);
static_assert(offsetof(LwsAnimeModeBase, demoBar) == 0xA0);
static_assert(offsetof(LwsAnimeModeBase, aimYawLimitPos) == 0xA4);
static_assert(offsetof(LwsAnimeModeBase, aimYawLimitNeg) == 0xA8);
static_assert(offsetof(LwsAnimeModeBase, aimPitchLimitUp) == 0xAC);
static_assert(offsetof(LwsAnimeModeBase, aimPitchLimitDown) == 0xB0);
static_assert(offsetof(LwsAnimeModeBase, zoomScale) == 0xB4);
static_assert(offsetof(LwsAnimeModeBase, collisionCheck) == 0xB8);
static_assert(offsetof(LwsAnimeModeBase, collisionMinRadius) == 0xBC);
static_assert(offsetof(LwsAnimeModeBase, collisionBaseRadius) == 0xC0);
static_assert(offsetof(LwsAnimeModeBase, gameModeSetFlag) == 0xC4);
static_assert(offsetof(LwsAnimeModeBase, attentionHeadActFlag) == 0xC8);
static_assert(offsetof(LwsAnimeModeBase, parentObj) == 0xCC);
static_assert(offsetof(LwsAnimeModeBase, interpMode) == 0xD0);
static_assert(offsetof(LwsAnimeModeBase, interpCurvePower) == 0xD4);
static_assert(offsetof(LwsAnimeModeBase, outInterpType) == 0xD8);
static_assert(offsetof(LwsAnimeModeBase, directionMode) == 0xDC);
static_assert(offsetof(LwsAnimeModeBase, dirValueX) == 0xE0);
static_assert(offsetof(LwsAnimeModeBase, dirValueY) == 0xE4);
static_assert(offsetof(LwsAnimeModeBase, dirValueZ) == 0xE8);
static_assert(offsetof(LwsAnimeModeBase, outDirTime) == 0xEC);
static_assert(offsetof(LwsAnimeModeBase, outDistTime) == 0xF0);
static_assert(offsetof(LwsAnimeModeBase, baseDistToLookAt) == 0xF4);
static_assert(offsetof(LwsAnimeModeBase, bootByScript) == 0xF8);
static_assert(offsetof(LwsAnimeModeBase, holdAtEnd) == 0xFC);
static_assert(offsetof(LwsAnimeModeBase, interpTime) == 0x100);
static_assert(offsetof(LwsAnimeModeBase, interpTime2) == 0x104);
static_assert(offsetof(LwsAnimeModeBase, startBaseData) == 0x110);
static_assert(offsetof(LwsAnimeModeBase, outStartBaseData) == 0x140);
static_assert(offsetof(LwsAnimeModeBase, lwsAnimeData) == 0x170);
static_assert(offsetof(LwsAnimeModeBase, lwsBaseData) == 0x200);
static_assert(offsetof(LwsAnimeModeBase, curBaseData) == 0x230);
static_assert(offsetof(LwsAnimeModeBase, collisionStatus) == 0x260);
static_assert(sizeof(LwsAnimeModeBase) == 0x270);

}  // namespace gamecore
