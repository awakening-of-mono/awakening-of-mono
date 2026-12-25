#pragma once
// Camera blend region dispatch - copyRegionsDispatch orchestrates blending across camera regions
// DESCRIPTIVE names for locals (0x401d19a0, 0x401d24a8, 0x401d3540, 0x401d3d48) - not recovered from binary

#include <cstdint>
#include "camera_blend_regions.h"

namespace gamecore {
namespace camera {

// Exact port of blendNormalCameraParam (RETAIL GAMECORE 0x401F0370)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D24A8 -- the 0xCC-byte retail record ends before the preview's last field (+0xCC)
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools. Choice: three
// pointers then the two floats, matching blendFreeCameraParam/blendInterestCameraParam.
inline void blendNormalCameraParam(uint8_t* dest, uint8_t* srcA, uint8_t* srcB, float weightA, float weightB) {
    SCameraNormalModeParam* const d = reinterpret_cast<SCameraNormalModeParam*>(dest);
    const SCameraNormalModeParam* const a = reinterpret_cast<const SCameraNormalModeParam*>(srcA);
    const SCameraNormalModeParam* const b = reinterpret_cast<const SCameraNormalModeParam*>(srcB);

    d->modeLocalParam0 = weightA * a->modeLocalParam0 + weightB * b->modeLocalParam0;
    if (0.0f < a->warpDistThresh && 0.0f < b->warpDistThresh && b->warpDistThresh != 0x1.0624dcp-10f) {
        d->warpDistThresh = weightA * a->warpDistThresh + weightB * b->warpDistThresh;
    }
    if (0.0f < a->warpAngleThresh && 0.0f < b->warpAngleThresh && b->warpAngleThresh != 0x1.0624dcp-10f) {
        d->warpAngleThresh = weightA * a->warpAngleThresh + weightB * b->warpAngleThresh;
    }
    if (0.0f < a->warpNearDistRatio && 0.0f < b->warpNearDistRatio) {
        d->warpNearDistRatio = weightA * a->warpNearDistRatio + weightB * b->warpNearDistRatio;
    }
    if (0.0f < a->yawAimStartTime && 0.0f < b->yawAimStartTime) {
        d->yawAimStartTime = weightA * a->yawAimStartTime + weightB * b->yawAimStartTime;
    }
    d->yawAimDuration = weightA * a->yawAimDuration + weightB * b->yawAimDuration;
    d->yawAimWidthOuterDeg = weightA * a->yawAimWidthOuterDeg + weightB * b->yawAimWidthOuterDeg;
    d->yawAimWidthInnerDeg = weightA * a->yawAimWidthInnerDeg + weightB * b->yawAimWidthInnerDeg;
    d->yawAimRateFarDeg = weightA * a->yawAimRateFarDeg + weightB * b->yawAimRateFarDeg;
    d->yawAimRateNearDeg = weightA * a->yawAimRateNearDeg + weightB * b->yawAimRateNearDeg;
    d->yawAimBlendRangeDeg = weightA * a->yawAimBlendRangeDeg + weightB * b->yawAimBlendRangeDeg;
    d->yawAimBlendExponent = weightA * a->yawAimBlendExponent + weightB * b->yawAimBlendExponent;
    if (0.0f < a->pitchAimStartTime && 0.0f < b->pitchAimStartTime) {
        d->pitchAimStartTime = weightA * a->pitchAimStartTime + weightB * b->pitchAimStartTime;
    }
    d->pitchAimDuration = weightA * a->pitchAimDuration + weightB * b->pitchAimDuration;
    d->pitchAimWidthOuterDeg = weightA * a->pitchAimWidthOuterDeg + weightB * b->pitchAimWidthOuterDeg;
    d->pitchAimWidthInnerDeg = weightA * a->pitchAimWidthInnerDeg + weightB * b->pitchAimWidthInnerDeg;
    d->pitchAimRateFarDeg = weightA * a->pitchAimRateFarDeg + weightB * b->pitchAimRateFarDeg;
    d->pitchAimRateNearDeg = weightA * a->pitchAimRateNearDeg + weightB * b->pitchAimRateNearDeg;
    d->pitchAimBlendRangeDeg = weightA * a->pitchAimBlendRangeDeg + weightB * b->pitchAimBlendRangeDeg;
    d->pitchAimBlendExponent = weightA * a->pitchAimBlendExponent + weightB * b->pitchAimBlendExponent;
    d->viewCutYawInterpStart = weightA * a->viewCutYawInterpStart + weightB * b->viewCutYawInterpStart;
    d->viewCutYawInterpDuration = weightA * a->viewCutYawInterpDuration + weightB * b->viewCutYawInterpDuration;
    d->viewCutYawInterpNegScale = weightA * a->viewCutYawInterpNegScale + weightB * b->viewCutYawInterpNegScale;
    d->viewCutYawRateFarDeg = weightA * a->viewCutYawRateFarDeg + weightB * b->viewCutYawRateFarDeg;
    d->viewCutYawRateNearDeg = weightA * a->viewCutYawRateNearDeg + weightB * b->viewCutYawRateNearDeg;
    d->viewCutYawBlendRangeDeg = weightA * a->viewCutYawBlendRangeDeg + weightB * b->viewCutYawBlendRangeDeg;
    d->viewCutYawBlendExponent = weightA * a->viewCutYawBlendExponent + weightB * b->viewCutYawBlendExponent;
    d->viewCutPitchInterpStart = weightA * a->viewCutPitchInterpStart + weightB * b->viewCutPitchInterpStart;
    d->viewCutPitchInterpDuration = weightA * a->viewCutPitchInterpDuration + weightB * b->viewCutPitchInterpDuration;
    d->viewCutPitchInterpNegScale = weightA * a->viewCutPitchInterpNegScale + weightB * b->viewCutPitchInterpNegScale;
    d->viewCutPitchRateFarDeg = weightA * a->viewCutPitchRateFarDeg + weightB * b->viewCutPitchRateFarDeg;
    d->viewCutPitchRateNearDeg = weightA * a->viewCutPitchRateNearDeg + weightB * b->viewCutPitchRateNearDeg;
    d->viewCutPitchBlendRangeDeg = weightA * a->viewCutPitchBlendRangeDeg + weightB * b->viewCutPitchBlendRangeDeg;
    d->viewCutPitchBlendExponent = weightA * a->viewCutPitchBlendExponent + weightB * b->viewCutPitchBlendExponent;
    if (a->obstacleAvoidRotEnable == 1) {
        d->obstacleAvoidOfstScale = weightA * a->obstacleAvoidOfstScale + weightB * b->obstacleAvoidOfstScale;
        d->obstacleAvoidPitchDeg = weightA * a->obstacleAvoidPitchDeg + weightB * b->obstacleAvoidPitchDeg;
        d->avoidAimWidthOuterDeg = weightA * a->avoidAimWidthOuterDeg + weightB * b->avoidAimWidthOuterDeg;
        d->avoidAimWidthInnerDeg = weightA * a->avoidAimWidthInnerDeg + weightB * b->avoidAimWidthInnerDeg;
        d->avoidAimRateFarDeg = weightA * a->avoidAimRateFarDeg + weightB * b->avoidAimRateFarDeg;
        d->avoidAimRateNearDeg = weightA * a->avoidAimRateNearDeg + weightB * b->avoidAimRateNearDeg;
        d->avoidAimBlendRangeDeg = weightA * a->avoidAimBlendRangeDeg + weightB * b->avoidAimBlendRangeDeg;
        d->avoidAimBlendExponent = weightA * a->avoidAimBlendExponent + weightB * b->avoidAimBlendExponent;
    }
}

// Exact port of copyRegionsDispatch (RETAIL GAMECORE 0x401EF7A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D1820 -- retail record offsets; t0 carries the game camera to the three blends that test its mode
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the place of the two
// floats among the five GPR arguments is not in the binary. Choice: GPRs first, as the callees.
inline void copyRegionsDispatch(uint8_t* dest, uint8_t* srcA, uint8_t* srcB, int32_t mode, uint8_t* gameCam,
                                float weightA, float weightB) {
    ::gamecore::GameCameraParam* const destObj = reinterpret_cast<::gamecore::GameCameraParam*>(dest);
    ::gamecore::GameCameraParam* const srcAObj = reinterpret_cast<::gamecore::GameCameraParam*>(srcA);
    ::gamecore::GameCameraParam* const srcBObj = reinterpret_cast<::gamecore::GameCameraParam*>(srcB);
    uint8_t* const commonB = reinterpret_cast<uint8_t*>(&srcBObj->commonParam);
    uint8_t* const commonDest = reinterpret_cast<uint8_t*>(&destObj->commonParam);
    uint8_t* const commonA = reinterpret_cast<uint8_t*>(&srcAObj->commonParam);

    blendModeCommonCameraParam(commonDest, commonA, commonB, weightA, weightB);
    blendNormalCameraParam(destObj->rec1E0, srcAObj->rec1E0, srcBObj->rec1E0, weightA, weightB);
    // The binary also hands this identical body commonB in a3; it never reads it.
    blendInterestCameraParam(&destObj->rec2AC, &srcAObj->rec2AC, &srcBObj->rec2AC, weightA, weightB);
    blendLookAroundCameraParam(&destObj->rec330, &srcAObj->rec330, &srcBObj->rec330, commonB, gameCam, weightA,
                               weightB);
    blendBossInterestCameraParam(&destObj->rec400, &srcAObj->rec400, &srcBObj->rec400, commonB, gameCam, weightA,
                                 weightB);
    blendObjectInterestCameraParam(&destObj->rec4E4, &srcAObj->rec4E4, &srcBObj->rec4E4, commonB, gameCam, weightA,
                                   weightB);
    blendFreeCameraParam(&destObj->rec5C8, &srcAObj->rec5C8, &srcBObj->rec5C8, weightA, weightB);
    if (mode == 1) {
        angleWrapInterpolation(commonDest, commonA, commonB, weightA, weightB);
    }
}

}  // namespace camera
}  // namespace gamecore
