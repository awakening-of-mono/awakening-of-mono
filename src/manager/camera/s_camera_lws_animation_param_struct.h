#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The LWS animation record a slot's paramID addresses: free_camera_lws_animation_segment steps the array by 0xC8.
struct SCameraLwsAnimationParam {
    std::uint8_t pad00[0x4];
    std::uint32_t animResource;  // guess
    std::uint32_t animObjDefRef;  // the _AnimObjDef ref getAnimObjResource takes  // guess
    std::int32_t frameRate;  // guess
    std::uint32_t flags;     // guess
    std::uint32_t bgmPackageList;  // the BGM package segment bgmDemoPackageTick reads  // guess
    std::uint32_t effectRef;  // guess
    float effectRadius;       // guess
    float aimYawLimitPos;     // degrees; copied to LwsAnimeModeBase  // guess
    float aimYawLimitNeg;     // guess
    float aimPitchLimitUp;    // guess
    float aimPitchLimitDown;  // guess
    float zoomScale;            // guess
    float collisionMinRadius;   // guess
    float collisionBaseRadius;  // guess
    std::int32_t eyeBaseSpace;  // guess
    std::int32_t eyeLayoutSheet;           // CAM_get_base_space_posi_and_axisXYZ takes its address  // guess
    std::int32_t eyeBaseSpaceKeep;         // 0: the eye base space is recomputed every frame  // guess
    std::int32_t eyeBaseSpaceOption;       // CAM_get_base_space_posi_and_axisXYZ's last argument  // guess
    std::int32_t interestBaseSpace;        // guess
    std::int32_t interestLayoutSheet;      // guess
    std::int32_t interestBaseSpaceKeep;    // guess
    std::int32_t interestBaseSpaceOption;  // guess
    std::int32_t useProbeB;     // guess
    float blendWeight;          // guess
    std::int32_t falloffShape;  // guess
    float innerX;               // guess
    float innerY;               // guess
    float innerZ;               // guess
    float outerX;               // guess
    float outerY;               // guess
    float outerZ;               // guess
    std::uint32_t
        modeManagerRef;       // packed ref; the record cameraModeConditionMatcher installs as update data  // guess
    std::int32_t interpMode;  // guess
    float interpCurvePower;   // guess
    float inDirTime;          // interpolation-in times, the pair outDirTime/outDistTime mirror  // guess
    float inDistTime;         // guess
    std::int32_t outInterpType;     // guess
    std::int32_t directionMode;     // guess
    float dirValueX;                // guess
    float dirValueY;                // guess
    float dirValueZ;                // guess
    float outDirTime;               // guess
    float outDistTime;              // guess
    float baseDistToLookAt;         // guess
    std::uint32_t bootByScriptRef;  // guess
    std::int32_t holdAtEnd;         // guess
    float refPosX;                  // guess
    float refPosY;                  // guess
    float refPosZ;                  // guess
};
static_assert(offsetof(SCameraLwsAnimationParam, animResource) == 0x4);
static_assert(offsetof(SCameraLwsAnimationParam, animObjDefRef) == 0x8);
static_assert(offsetof(SCameraLwsAnimationParam, frameRate) == 0xC);
static_assert(offsetof(SCameraLwsAnimationParam, flags) == 0x10);
static_assert(offsetof(SCameraLwsAnimationParam, bgmPackageList) == 0x14);
static_assert(offsetof(SCameraLwsAnimationParam, effectRef) == 0x18);
static_assert(offsetof(SCameraLwsAnimationParam, effectRadius) == 0x1C);
static_assert(offsetof(SCameraLwsAnimationParam, aimYawLimitPos) == 0x20);
static_assert(offsetof(SCameraLwsAnimationParam, collisionBaseRadius) == 0x38);
static_assert(offsetof(SCameraLwsAnimationParam, eyeBaseSpace) == 0x3C);
static_assert(offsetof(SCameraLwsAnimationParam, eyeLayoutSheet) == 0x40);
static_assert(offsetof(SCameraLwsAnimationParam, eyeBaseSpaceKeep) == 0x44);
static_assert(offsetof(SCameraLwsAnimationParam, eyeBaseSpaceOption) == 0x48);
static_assert(offsetof(SCameraLwsAnimationParam, interestBaseSpace) == 0x4C);
static_assert(offsetof(SCameraLwsAnimationParam, interestLayoutSheet) == 0x50);
static_assert(offsetof(SCameraLwsAnimationParam, interestBaseSpaceKeep) == 0x54);
static_assert(offsetof(SCameraLwsAnimationParam, interestBaseSpaceOption) == 0x58);
static_assert(offsetof(SCameraLwsAnimationParam, useProbeB) == 0x5C);
static_assert(offsetof(SCameraLwsAnimationParam, blendWeight) == 0x60);
static_assert(offsetof(SCameraLwsAnimationParam, falloffShape) == 0x64);
static_assert(offsetof(SCameraLwsAnimationParam, innerX) == 0x68);
static_assert(offsetof(SCameraLwsAnimationParam, outerZ) == 0x7C);
static_assert(offsetof(SCameraLwsAnimationParam, modeManagerRef) == 0x80);
static_assert(offsetof(SCameraLwsAnimationParam, interpMode) == 0x84);
static_assert(offsetof(SCameraLwsAnimationParam, interpCurvePower) == 0x88);
static_assert(offsetof(SCameraLwsAnimationParam, inDirTime) == 0x8C);
static_assert(offsetof(SCameraLwsAnimationParam, inDistTime) == 0x90);
static_assert(offsetof(SCameraLwsAnimationParam, outInterpType) == 0x94);
static_assert(offsetof(SCameraLwsAnimationParam, directionMode) == 0x98);
static_assert(offsetof(SCameraLwsAnimationParam, dirValueX) == 0x9C);
static_assert(offsetof(SCameraLwsAnimationParam, baseDistToLookAt) == 0xB0);
static_assert(offsetof(SCameraLwsAnimationParam, bootByScriptRef) == 0xB4);
static_assert(offsetof(SCameraLwsAnimationParam, holdAtEnd) == 0xB8);
static_assert(offsetof(SCameraLwsAnimationParam, refPosX) == 0xBC);
static_assert(offsetof(SCameraLwsAnimationParam, refPosZ) == 0xC4);
static_assert(sizeof(SCameraLwsAnimationParam) == 0xC8);

}  // namespace manager
