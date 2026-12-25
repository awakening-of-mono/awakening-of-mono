// Generated from docs/reference/data_cell_scalar_types.tsv. Do not edit.
#pragma once

#include <cstdint>
#include "../kernel/memory/ps2_memory.h"
#include "manager_cells_array.h"

inline std::uint32_t& debugCameraLockMode() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::debugCameraLockMode);
}

inline float& debugUtilityDispTimer() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::debugUtilityDispTimer);
}

inline std::uint32_t& debugUpdatePositionMethod() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::debugUpdatePositionMethod);
}

inline std::uint32_t& debugCylinderGluObject() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::debugCylinderGluObject);
}

inline std::int32_t& fastGetMallocPartition() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fastGetMallocPartition);
}

inline std::uint32_t& managerPartitionConf() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::managerPartitionConf);
}

inline std::int32_t& bossEffectFlags() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectFlags);
}

inline std::int32_t& shadowEffectFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shadowEffectFlag);
}

inline float& bossDeathEffectRamp() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bossDeathEffectRamp);
}

inline float& bossDeathEffectRampRate() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bossDeathEffectRampRate);
}

inline std::int32_t& bossEffectBlurLevel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectBlurLevel);
}

inline std::int32_t& bossEffectColorR() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectColorR);
}

inline std::int32_t& bossEffectColorG() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectColorG);
}

inline std::int32_t& bossEffectColorB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectColorB);
}

inline std::int32_t& bossEffectBlendRatio() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectBlendRatio);
}

inline std::int32_t& bossEffectOutLine() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bossEffectOutLine);
}

inline std::int32_t& depthOfFieldSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::depthOfFieldSw);
}

inline std::int32_t& depthOfFieldLevel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::depthOfFieldLevel);
}

inline std::int32_t& depthOfFieldPlanes() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::depthOfFieldPlanes);
}

inline float& depthOfFieldNearZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::depthOfFieldNearZ);
}

inline std::uint32_t& fsEffectListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::fsEffectListHead);
}

inline std::int32_t& fsEffectListCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fsEffectListCount);
}

inline std::int32_t& fogInterpTimer() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fogInterpTimer);
}

inline float& fogColorMulRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::fogColorMulRatio);
}

inline std::int32_t& bgColorLock() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::bgColorLock);
}

inline std::int32_t& blurSkipCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::blurSkipCount);
}

inline std::int32_t& fadeColor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fadeColor);
}

inline std::int32_t& fadeLayer() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fadeLayer);
}

inline std::int32_t& cameraBlurSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::cameraBlurSw);
}

inline std::int32_t& blurAlsoChara() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::blurAlsoChara);
}

inline std::int32_t& blurWorkSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::blurWorkSize);
}

inline std::int32_t& nBlurPlanes() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nBlurPlanes);
}

inline std::int32_t& blurIntensity() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::blurIntensity);
}

inline float& blurDistArray() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurDistArray);
}

inline float& blurZBase() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurZBase);
}

inline float& blurMinThreshold() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurMinThreshold);
}

inline float& blurMaxThreshold() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurMaxThreshold);
}

inline float& blurShutterSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurShutterSpeed);
}

inline float& blurXYZRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurXYZRatio);
}

inline float& blurCamMoveThreshold() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurCamMoveThreshold);
}

inline std::uint32_t& glRegPacketCursor() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::glRegPacketCursor);
}

inline std::int32_t& glLineSmooth() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glLineSmooth);
}

inline std::int32_t& glAlphaContext2() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glAlphaContext2);
}

inline std::int32_t& glZTest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glZTest);
}

inline std::int32_t& glZWrite() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glZWrite);
}

inline std::uint32_t& glFogFactor() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::glFogFactor);
}

inline float& glCurrentTexCoord() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::glCurrentTexCoord);
}

inline float& glZScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::glZScale);
}

inline std::int32_t& mBlur() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mBlur);
}

inline std::int32_t& brightness() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::brightness);
}

inline std::int32_t& fullScreenEffect() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fullScreenEffect);
}

inline std::int32_t& graphReady() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::graphReady);
}

inline float& graphFrameDelta() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::graphFrameDelta);
}

inline std::int32_t& frameBufferReInitRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::frameBufferReInitRequest);
}

inline std::int32_t& frameBufferReInitCallback() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::frameBufferReInitCallback);
}

inline std::int32_t& fullScreenEffectLock() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fullScreenEffectLock);
}

inline std::int32_t& printfContext() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::printfContext);
}

inline std::int32_t& printfFontSlot() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::printfFontSlot);
}

inline std::int32_t& fontBoard() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fontBoard);
}

inline float& printfColorR() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::printfColorR);
}

inline float& printfColorG() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::printfColorG);
}

inline float& printfColorB() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::printfColorB);
}

inline float& printfColorA() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::printfColorA);
}

inline std::int32_t& printfColorAlpha() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::printfColorAlpha);
}

inline std::int32_t& printfTexHandle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::printfTexHandle);
}

inline float& specularity() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::specularity);
}

inline float& lightSrcHpb0() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::lightSrcHpb0);
}

inline float& light0Pitch() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::light0Pitch);
}

inline float& light0Bank() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::light0Bank);
}

inline float& lightSrcHpb1() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::lightSrcHpb1);
}

inline float& ambientColorG() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::ambientColorG);
}

inline float& ambientColorB() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::ambientColorB);
}

inline std::int32_t& lightSrcEnable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lightSrcEnable);
}

inline std::uint32_t& modelArray() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::modelArray);
}

inline std::uint32_t& modelLayerArray() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::modelLayerArray);
}

inline std::int32_t& modelMaxCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::modelMaxCount);
}

inline std::int32_t& modelNearClippingSwitch() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::modelNearClippingSwitch);
}

inline std::int32_t& refBlurLevel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::refBlurLevel);
}

inline float& reflectionPhase() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::reflectionPhase);
}

inline float& refractBlurLevel() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::refractBlurLevel);
}

inline float& refractBlurLevelRand() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::refractBlurLevelRand);
}

inline float& refractLengthRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::refractLengthRatio);
}

inline std::int32_t& refractBlendRatio() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::refractBlendRatio);
}

inline std::int32_t& refractBrightness() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::refractBrightness);
}

inline float& refractStrength() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::refractStrength);
}

inline std::uint32_t& inWaterEffectBuffer() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::inWaterEffectBuffer);
}

inline std::int32_t& shadowDispFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shadowDispFlag);
}

inline std::int32_t& shadowGate() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shadowGate);
}

inline std::int32_t& shadowIntensity() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shadowIntensity);
}

inline std::int32_t& shadowDebug() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shadowDebug);
}

inline std::uint32_t& shadowDC() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::shadowDC);
}

inline std::int32_t& solarFlareSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareSw);
}

inline std::int32_t& solarFlarePanelZ() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlarePanelZ);
}

inline std::int32_t& solarFlareSamplePix() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareSamplePix);
}

inline std::int32_t& solarFlareBlur() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareBlur);
}

inline std::int32_t& solarFlareSolarLevel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareSolarLevel);
}

inline std::int32_t& solarGlowLevel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarGlowLevel);
}

inline std::int32_t& solarFlareColorR() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareColorR);
}

inline std::int32_t& solarFlareColorG() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareColorG);
}

inline std::int32_t& solarFlareColorB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareColorB);
}

inline std::int32_t& solarFlareFeedbackAlpha() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareFeedbackAlpha);
}

inline std::int32_t& solarFlareGhostAlpha() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareGhostAlpha);
}

inline std::int32_t& solarFlareFinalRGBA() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareFinalRGBA);
}

inline std::int32_t& solarFlareFinalG() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareFinalG);
}

inline std::int32_t& solarFlareFinalB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareFinalB);
}

inline std::int32_t& solarFlareFinalAlpha() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::solarFlareFinalAlpha);
}

inline std::int32_t& texModelName() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::texModelName);
}

inline std::uint32_t& vramBlockListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::vramBlockListHead);
}

inline std::uint32_t& vramNodeBlock() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::vramNodeBlock);
}

inline std::uint32_t& vramFreeNodeHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::vramFreeNodeHead);
}

inline std::uint32_t& vramFreeNodeCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::vramFreeNodeCount);
}

inline std::int32_t& zFogDivide() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::zFogDivide);
}

inline float& zFogWidth() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::zFogWidth);
}

inline float& zFogFarMargin() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::zFogFarMargin);
}

inline float& zFogFar() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::zFogFar);
}

inline std::int8_t& motionBoolInfoDefaults() {
    return *::kernel::ps2mem::ps2ptr<std::int8_t>(cell::manager::motionBoolInfoDefaults);
}

inline std::int32_t& padControlFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::padControlFlag);
}

inline std::int32_t& yattsukePlayerR1On() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::yattsukePlayerR1On);
}

inline float& avgNormalProbeAxisYLaneY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::avgNormalProbeAxisYLaneY);
}

inline float& avgNormalProbeAxisZLaneZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::avgNormalProbeAxisZLaneZ);
}

inline float& fittingYqAxisOffsetYLaneY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::fittingYqAxisOffsetYLaneY);
}

inline float& fittingYqAxisOffsetZLaneZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::fittingYqAxisOffsetZLaneZ);
}

inline std::int32_t& ikExpressionSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::ikExpressionSw);
}

inline float& ellipsoidClipLocalPosZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::ellipsoidClipLocalPosZ);
}

inline std::uint16_t& layoutSeqNo() {
    return *::kernel::ps2mem::ps2ptr<std::uint16_t>(cell::manager::layoutSeqNo);
}

inline std::int32_t& subObjDispSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::subObjDispSw);
}

inline std::int32_t& cameraResetSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::cameraResetSw);
}

inline std::int32_t& layoutDisplayFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::layoutDisplayFlag);
}

inline std::int32_t& sortDisplayList1() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sortDisplayList1);
}

inline std::int32_t& sortDisplayList2() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sortDisplayList2);
}

inline std::uint32_t& lightColMan() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::lightColMan);
}

inline std::int32_t& colLightDebugSts() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::colLightDebugSts);
}

inline std::int32_t& lwsDemoOrientInterpFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lwsDemoOrientInterpFlag);
}

inline std::uint32_t& memInfoTotals() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memInfoTotals);
}

inline std::uint32_t& memoryInfoMode() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memoryInfoMode);
}

inline std::uint32_t& memoryInfoLightSw() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memoryInfoLightSw);
}

inline std::int32_t& scriptCharDefaultScriptFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::scriptCharDefaultScriptFunc);
}

inline std::int32_t& scriptLwsOrientObjDefaultScriptFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::scriptLwsOrientObjDefaultScriptFunc);
}

inline std::uint32_t& menuControlButtonMap() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::menuControlButtonMap);
}

inline std::uint32_t& MicroCode() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::MicroCode);
}

inline std::int32_t& collisionDebugIterationCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::collisionDebugIterationCount);
}

inline std::int32_t& colDebug() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::colDebug);
}

inline std::int32_t& collisionWideAreaSearchGroup() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::collisionWideAreaSearchGroup);
}

inline std::int32_t& particleWaterGroup() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::particleWaterGroup);
}

inline std::int32_t& particleCollisionGroup() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::particleCollisionGroup);
}

inline std::uint32_t& particleStepPtr() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::particleStepPtr);
}

inline std::int32_t& particlePlayerObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::particlePlayerObj);
}

inline std::int32_t& ptclDisp() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::ptclDisp);
}

inline std::int32_t& particleBudgetAccum() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::particleBudgetAccum);
}

inline std::int32_t& limitGlDrawParticleFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::limitGlDrawParticleFlag);
}

inline float& particleDispMatrix() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleDispMatrix);
}

inline std::int32_t& actParticleLodSelectFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::actParticleLodSelectFlag);
}

inline std::int32_t& dispParticleCollisionDebugFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::dispParticleCollisionDebugFlag);
}

inline float& mcProcessPer() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::mcProcessPer);
}

inline std::int32_t& mcLastSaveGameDataIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcLastSaveGameDataIndex);
}

inline std::int32_t& mcGameClearFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcGameClearFlag);
}

inline std::int32_t& mcCompleteTimeAttack1() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcCompleteTimeAttack1);
}

inline std::int32_t& mcCompleteTimeAttack2() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcCompleteTimeAttack2);
}

inline std::int32_t& mcRequestActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcRequestActive);
}

inline std::int32_t& mcMainNeedCluster() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcMainNeedCluster);
}

inline float& mouseLastEventTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::mouseLastEventTime);
}

inline std::uint32_t& padHistoryWriteIndex() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::padHistoryWriteIndex);
}

inline std::uint32_t& padHistoryCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::padHistoryCount);
}

inline std::uint32_t& vibrationEnableWorkAdrs() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::vibrationEnableWorkAdrs);
}

inline std::int32_t& shockRequestSeq() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shockRequestSeq);
}

inline std::int32_t& shockRequestCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shockRequestCount);
}

inline std::int32_t& yesNoDialogLatch() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::yesNoDialogLatch);
}

inline std::uint32_t& yesNoDialogSelection() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::yesNoDialogSelection);
}

inline std::uint32_t& stringInputCharsetTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::stringInputCharsetTable);
}

inline std::int32_t& stringInputCursorColumn() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::stringInputCursorColumn);
}

inline std::int32_t& stringInputCursorRow() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::stringInputCursorRow);
}

inline std::uint32_t& windowState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::windowState);
}

inline std::uint32_t& windowMouseStatus() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::windowMouseStatus);
}

inline std::int32_t& windowMouseButton1() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windowMouseButton1);
}

inline std::int32_t& windowMouseButton2() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windowMouseButton2);
}

inline std::uint32_t& menuRegionHit() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::menuRegionHit);
}

inline std::uint32_t& windowListTail() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::windowListTail);
}

inline std::int32_t& windowSemiTransRate() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windowSemiTransRate);
}

inline float& windowMousePressTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::windowMousePressTime);
}

inline std::int32_t& adpcmBoot() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::adpcmBoot);
}

inline std::int32_t& adpcmBufferSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::adpcmBufferSize);
}

inline std::int32_t& adpcmGamePausedFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::adpcmGamePausedFlag);
}

inline std::uint32_t& adpcmScriptTickProc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::adpcmScriptTickProc);
}

inline float& adpcmPauseFadeScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::adpcmPauseFadeScale);
}

inline std::int32_t& nicosysdEnable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdEnable);
}

inline std::int32_t& nicosysdSendFd() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdSendFd);
}

inline std::int32_t& nicosysdRecvFd() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdRecvFd);
}

inline std::int32_t& nicosysdBooted() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdBooted);
}

inline std::int32_t& sheetFsSpecialFs() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFsSpecialFs);
}

inline std::int32_t& sheetBootSeqCounter() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetBootSeqCounter);
}

inline std::int32_t& sheetDebugNoLoadMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetDebugNoLoadMode);
}

inline std::int32_t& sheetRegistryTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetRegistryTable);
}

inline std::uint32_t& sheetTypeDescHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetTypeDescHead);
}

inline std::uint32_t& sheetLoadedObjHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetLoadedObjHead);
}

inline std::int32_t& sheetServicerWakeRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetServicerWakeRequest);
}

inline std::int32_t& sheetMgrNoWaitMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetMgrNoWaitMode);
}

inline std::uint32_t& sheetCurrentRequest() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetCurrentRequest);
}

inline std::int32_t& sheetServicerStarted() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetServicerStarted);
}

inline std::int32_t& waitSemaphore() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::waitSemaphore);
}

inline std::int32_t& debPcWinSw() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::debPcWinSw);
}

inline std::int32_t& debPcWinType() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::debPcWinType);
}

inline std::int32_t& debPcWinCategory() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::debPcWinCategory);
}

inline std::int32_t& currentCameraContextIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::currentCameraContextIndex);
}

inline std::int32_t& mainTypeCameraLwsAnimationUpdateFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mainTypeCameraLwsAnimationUpdateFlag);
}

inline std::int32_t& colAttrCamRegionCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::colAttrCamRegionCount);
}

inline std::uint32_t& colAttrCamRegionTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::colAttrCamRegionTable);
}

inline float& wideRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::wideRatio);
}

inline float& screenSizeRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::screenSizeRatio);
}

inline float& screenSizeScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::screenSizeScale);
}

inline std::int32_t& damageLetterTypeA() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::damageLetterTypeA);
}

inline std::int32_t& damageLetterTypeB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::damageLetterTypeB);
}

inline std::int32_t& damageTableTypeCell() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::damageTableTypeCell);
}

inline std::int32_t& animeTableDebugMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::animeTableDebugMode);
}

inline std::uint32_t& moviePcmBuf() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::moviePcmBuf);
}

inline std::int32_t& movieSkip() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::movieSkip);
}

inline std::int32_t& mpegMovieId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mpegMovieId);
}

inline std::int32_t& mpegPlayState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mpegPlayState);
}

inline std::int32_t& muxBuff() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::muxBuff);
}

inline std::int64_t& bossDeathEffectRect() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::bossDeathEffectRect);
}

inline std::int64_t& screenBlurRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::screenBlurRgba);
}

inline float& blurRadiusZeroVec() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::blurRadiusZeroVec);
}

inline float& glVertex2fDepth() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::glVertex2fDepth);
}

inline float& glVertex2fvDepth() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::glVertex2fvDepth);
}

inline float& reflectionBandScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::reflectionBandScale);
}

inline std::int64_t& refractionSpriteRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::refractionSpriteRgba);
}

inline std::int64_t& waterRefractionRgbaA() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::waterRefractionRgbaA);
}

inline std::int64_t& waterRefractionRgbaB() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::waterRefractionRgbaB);
}

inline std::int64_t& waterRefractionRgbaC() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::waterRefractionRgbaC);
}

inline std::int64_t& shadowDrawRectA() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::shadowDrawRectA);
}

inline std::int64_t& shadowDrawRectB() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::shadowDrawRectB);
}

inline std::int64_t& shadowTexRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::shadowTexRgba);
}

inline std::int64_t& shadowCompUvRect() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::shadowCompUvRect);
}

inline std::int64_t& shadowFinalRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::shadowFinalRgba);
}

inline std::int64_t& fogColClassDefaultColor() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::fogColClassDefaultColor);
}

inline std::int64_t& clothReflectionRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::clothReflectionRgba);
}

inline std::int64_t& memInfoHeaderRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::memInfoHeaderRgba);
}

inline std::int64_t& debugVolumeColor() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::debugVolumeColor);
}

inline std::int32_t& triNextVertexIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::triNextVertexIndex);
}

inline float& surfJudgeNoHeight() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::surfJudgeNoHeight);
}

inline std::int64_t& dialogColors() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::dialogColors);
}

inline std::uint8_t& csvEmptyStr() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::manager::csvEmptyStr);
}

inline std::int64_t& csvMemberTag() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::csvMemberTag);
}

inline std::int32_t& csvValueTag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::csvValueTag);
}

inline std::int64_t& cameraLwsSegColorA() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::cameraLwsSegColorA);
}

inline std::int64_t& cameraLwsSegColorB() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::cameraLwsSegColorB);
}

inline float& cameraRegionMaxDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::cameraRegionMaxDist);
}

inline std::int64_t& movieSpriteRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::movieSpriteRgba);
}

inline std::int64_t& movieSpriteUvRect() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::movieSpriteUvRect);
}

inline float& bossDeathEffectPos() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bossDeathEffectPos);
}

inline std::int32_t& fsEffectFogRecord() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fsEffectFogRecord);
}

inline std::int32_t& fogNowColorR() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::fogNowColorR);
}

inline float& bgColorR() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bgColorR);
}

inline float& bgColorG() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bgColorG);
}

inline float& bgColorB() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::bgColorB);
}

inline float& cameraBlurIntensity() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::cameraBlurIntensity);
}

inline std::uint32_t& glMatrixStackIndex() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::glMatrixStackIndex);
}

inline std::int8_t& kprintfTextBuffer() {
    return *::kernel::ps2mem::ps2ptr<std::int8_t>(cell::manager::kprintfTextBuffer);
}

inline std::int32_t& lightEnable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lightEnable);
}

inline std::int32_t& lightEnable1() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lightEnable1);
}

inline std::int32_t& lightEnable2() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lightEnable2);
}

inline std::int32_t& lightEnable3() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::lightEnable3);
}

inline std::int32_t& texSlotArrayACell() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::texSlotArrayACell);
}

inline std::int32_t& texSlotArrayBCell() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::texSlotArrayBCell);
}

inline std::int32_t& texSlotCountCell() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::texSlotCountCell);
}

inline std::uint32_t& debugMotionObjs() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::debugMotionObjs);
}

inline std::int32_t& binarySizeTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeTable);
}

inline std::int32_t& binarySizeColResCluster() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeColResCluster);
}

inline std::int32_t& binarySizeCollisionWorkBoss() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeCollisionWorkBoss);
}

inline std::int32_t& binarySizeColResNormal() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeColResNormal);
}

inline std::int32_t& binarySizeCollisionWorkStage() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeCollisionWorkStage);
}

inline std::int32_t& binarySizeNmo() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeNmo);
}

inline std::int32_t& binarySizeNso() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeNso);
}

inline std::int32_t& binarySizeNto() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeNto);
}

inline std::int32_t& binarySizeSeamlessWork() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeSeamlessWork);
}

inline std::int32_t& binarySizeSheetWork() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeSheetWork);
}

inline std::int32_t& binarySizeXff() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeXff);
}

inline std::int32_t& binarySizeGameObject() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::binarySizeGameObject);
}

inline std::uint32_t& memInfoStats() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memInfoStats);
}

inline float& particleStepGame() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleStepGame);
}

inline float& particleStepFixed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleStepFixed);
}

inline float& particleStepSecond() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleStepSecond);
}

inline float& particleCameraDepth() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleCameraDepth);
}

inline float& particleGameTimeDelta() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::particleGameTimeDelta);
}

inline std::int32_t& particleDispGate() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::particleDispGate);
}

inline std::uint32_t& windEmitterPool() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::windEmitterPool);
}

inline std::int32_t& windEffectArray() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windEffectArray);
}

inline std::int32_t& mcThreadId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcThreadId);
}

inline std::uint32_t& mcOptionList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::mcOptionList);
}

inline std::uint32_t& mcGameList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::mcGameList);
}

inline std::uint32_t& mcSheetList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::mcSheetList);
}

inline std::int32_t& mcListCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcListCount);
}

inline std::int64_t& mcLoadDate() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::manager::mcLoadDate);
}

inline std::int32_t& mcCommand() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::mcCommand);
}

inline float& mcProgress() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::mcProgress);
}

inline std::uint32_t& mcWaitFunc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::mcWaitFunc);
}

inline float& usbMouseState() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::usbMouseState);
}

inline std::int32_t& padHistorySema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::padHistorySema);
}

inline std::uint32_t& usbdevCallbackList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::usbdevCallbackList);
}

inline std::uint32_t& usbdevKeybdCallbackList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::usbdevKeybdCallbackList);
}

inline std::int32_t& usbdevKeybdState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::usbdevKeybdState);
}

inline std::uint32_t& adpcmStreamSectors() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::adpcmStreamSectors);
}

inline std::int32_t& adpcmSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::adpcmSema);
}

inline std::uint32_t& seRegionTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::seRegionTable);
}

inline std::int32_t& seRegionCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seRegionCount);
}

inline std::int32_t& seHdBytesLeft() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdBytesLeft);
}

inline std::int32_t& seHdDirectFileIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdDirectFileIndex);
}

inline std::int32_t& seHdLoadOffset() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdLoadOffset);
}

inline std::int32_t& seHdLoadCallback() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdLoadCallback);
}

inline std::int32_t& seHdDirectFileHandle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdDirectFileHandle);
}

inline std::int32_t& seHdLoadBuffer() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::seHdLoadBuffer);
}

inline std::uint32_t& sePlay3DParam2() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sePlay3DParam2);
}

inline std::uint32_t& sePlay3DParam3() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sePlay3DParam3);
}

inline std::uint32_t& sePlay3DParam4() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sePlay3DParam4);
}

inline std::uint32_t& dsysFreeList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::dsysFreeList);
}

inline std::uint32_t& dsysOpenList() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::dsysOpenList);
}

inline std::int32_t& nicosysdSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdSema);
}

inline std::int32_t& nicosysdRecvStaged() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdRecvStaged);
}

inline std::int32_t& nicosysdRecvPending() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::nicosysdRecvPending);
}

inline std::uint32_t& stageTexSegTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::stageTexSegTable);
}

inline std::int32_t& stageTexSegCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::stageTexSegCount);
}

inline std::uint32_t& sheetFileIndex() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetFileIndex);
}

inline std::int32_t& sheetBootHeader() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetBootHeader);
}

inline std::int32_t& sheetRootHeader() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetRootHeader);
}

inline std::int32_t& sheetSegDefCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetSegDefCount);
}

inline std::int32_t& sheetSegDefNames() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetSegDefNames);
}

inline std::int32_t& sheetSegDefTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetSegDefTable);
}

inline std::int32_t& sheetMapCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetMapCount);
}

inline std::uint32_t& sheetMapTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetMapTable);
}

inline std::int32_t& sheetAdpcmIntCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetAdpcmIntCount);
}

inline std::uint32_t& sheetAdpcmIntTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetAdpcmIntTable);
}

inline std::int32_t& sheetDirectFileCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetDirectFileCount);
}

inline std::uint32_t& sheetDirectFileTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetDirectFileTable);
}

inline std::int32_t& sheetSpecialFs() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetSpecialFs);
}

inline std::int32_t& sheetFileUnloadWork() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFileUnloadWork);
}

inline std::int32_t& sheetFileCompletion() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFileCompletion);
}

inline std::int32_t& sheetFilePtn() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFilePtn);
}

inline std::int32_t& sheetFileMapArg() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFileMapArg);
}

inline std::int32_t& sheetFileMapCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetFileMapCount);
}

inline std::int32_t& sheetBootCallbackB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetBootCallbackB);
}

inline std::int32_t& sheetBootCallbackA() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetBootCallbackA);
}

inline std::int32_t& sheetBootCallbackC() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetBootCallbackC);
}

inline std::int32_t& sheetMgrSlotCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetMgrSlotCount);
}

inline std::int32_t& sheetMgrNoWaitObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetMgrNoWaitObj);
}

inline std::uint32_t& segLoadListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::segLoadListHead);
}

inline std::int32_t& segLoadListTail() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::segLoadListTail);
}

inline std::uint32_t& segInitListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::segInitListHead);
}

inline std::int32_t& segInitListTail() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::segInitListTail);
}

inline std::int32_t& sheetMgrSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetMgrSema);
}

inline std::uint32_t& sheetReqFreeHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetReqFreeHead);
}

inline std::uint32_t& sheetReqFreeTail() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetReqFreeTail);
}

inline std::uint32_t& sheetReqQueue1() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::sheetReqQueue1);
}

inline std::int32_t& sheetServicerThreadId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetServicerThreadId);
}

inline std::uint32_t& stageIndexResolvedBits() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::stageIndexResolvedBits);
}

inline std::int32_t& sheetServicerExecCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetServicerExecCnt);
}

inline std::uint32_t& cameraContextArray() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::cameraContextArray);
}

inline std::uint32_t& cameraRegionTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::cameraRegionTable);
}

inline std::int32_t& pssAudioPresetLatched() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssAudioPresetLatched);
}

inline float& pssFrameAreaScaled() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::manager::pssFrameAreaScaled);
}

inline std::int32_t& pssMuxBytesLeft() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssMuxBytesLeft);
}

inline std::int32_t& pssImageDmaChain() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssImageDmaChain);
}

inline std::int32_t& pssAudioBufBase() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssAudioBufBase);
}

inline std::uint32_t& pssAudioBufSize() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::pssAudioBufSize);
}

inline std::int32_t& pssAudioBufWrite() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssAudioBufWrite);
}

inline std::int32_t& pssAudioBufReadMark() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssAudioBufReadMark);
}

inline std::int32_t& pssAudioBufRead() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::pssAudioBufRead);
}

inline std::int32_t& strFileRunning() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::strFileRunning);
}

inline std::int32_t& strFileStopped() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::strFileStopped);
}

inline std::int32_t& strFileThreadId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::strFileThreadId);
}
