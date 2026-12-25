// Generated from docs/reference/data_cell_scalar_types.tsv. Do not edit.
#pragma once

#include <cstdint>
#include "../kernel/memory/ps2_memory.h"
#include "gamecore_cells_array.h"

inline std::int32_t& forceMemSizeKB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::forceMemSizeKB);
}

inline std::uint32_t& forceMemBuffer() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::forceMemBuffer);
}

inline std::uint32_t& statusMode() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::statusMode);
}

inline float& padMoveSpeedRamp() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::padMoveSpeedRamp);
}

inline std::int32_t& dispDebugObjectInfo() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dispDebugObjectInfo);
}

inline std::int32_t& collisionDispMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::collisionDispMode);
}

inline std::int32_t& mutekiMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mutekiMode);
}

inline float& collisionDispModeChangeTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::collisionDispModeChangeTime);
}

inline std::int32_t& snapShotSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::snapShotSize);
}

inline std::int32_t& snapShotFormat() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::snapShotFormat);
}

inline float& snapShotSweepAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::snapShotSweepAngle);
}

inline float& snapShotPressTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::snapShotPressTime);
}

inline std::int32_t& freezeBossFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::freezeBossFlag);
}

inline std::int32_t& debugObjectListSelection() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::debugObjectListSelection);
}

inline std::int32_t& dispGpsMarker() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dispGpsMarker);
}

inline float& gpsGridWidth() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gpsGridWidth);
}

inline float& dbgPursueFollowRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueFollowRatio);
}

inline std::int32_t& dbgPursueInterpStep() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dbgPursueInterpStep);
}

inline std::int32_t& dbgPursueTimingSampleCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dbgPursueTimingSampleCount);
}

inline float& dbgPursueTimingAccum() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueTimingAccum);
}

inline std::int32_t& sightOnReverseCntrlLR() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::sightOnReverseCntrlLR);
}

inline std::int32_t& sightOnReverseCntrlUD() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::sightOnReverseCntrlUD);
}

inline std::int32_t& sightOnAngleVelRatio() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::sightOnAngleVelRatio);
}

inline std::int32_t& freeCameraReverseCntrlLR() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::freeCameraReverseCntrlLR);
}

inline std::int32_t& freeCameraReverseCntrlUD() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::freeCameraReverseCntrlUD);
}

inline std::int32_t& freeCameraAngleVelRatio() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::freeCameraAngleVelRatio);
}

inline std::int32_t& bossInterestAutoGetFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossInterestAutoGetFlag);
}

inline std::int32_t& cullingScreenSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cullingScreenSize);
}

inline std::int32_t& scissoringScreenSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::scissoringScreenSize);
}

inline float& defaultGameAnimeTimeScaleRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::defaultGameAnimeTimeScaleRatio);
}

inline std::int32_t& frameRateMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::frameRateMode);
}

inline std::int64_t& dummyCount() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::dummyCount);
}

inline std::uint32_t& dummyCountFieldToggle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::dummyCountFieldToggle);
}

inline std::uint64_t& globalTimestamp() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::globalTimestamp);
}

inline float& screenFadeValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::screenFadeValue);
}

inline std::uint32_t& layerFadeValue() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::layerFadeValue);
}

inline float& demoBarFadeValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::demoBarFadeValue);
}

inline std::int32_t& activeBossCachedIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::activeBossCachedIdx);
}

inline std::int32_t& activeBossCachedRow() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::activeBossCachedRow);
}

inline std::int32_t& deadBoss() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::deadBoss);
}

inline std::int32_t& camFinalizerReady() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::camFinalizerReady);
}

inline std::uint64_t& camFinalizerTargetSrc() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::camFinalizerTargetSrc);
}

inline std::int32_t& camFinalizerPause() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::camFinalizerPause);
}

inline std::int32_t& captionSubThreadRunning() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::captionSubThreadRunning);
}

inline std::int32_t& captionPauseFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::captionPauseFlag);
}

inline std::uint32_t& captionQuitFlag() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::captionQuitFlag);
}

inline std::uint32_t& captionListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::captionListHead);
}

inline std::uint32_t& captionCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::captionCount);
}

inline std::int32_t& defaultStageLoad() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::defaultStageLoad);
}

inline std::uint32_t& endingFlowShamanStat() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::endingFlowShamanStat);
}

inline std::uint32_t& endingAdpcmSkipSeq() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::endingAdpcmSkipSeq);
}

inline std::int32_t& endingAdpcmSkipHandle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::endingAdpcmSkipHandle);
}

inline float& endingHpRate() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::endingHpRate);
}

inline std::uint32_t& endingAdpcmCursor() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::endingAdpcmCursor);
}

inline std::uint32_t& endingReady() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::endingReady);
}

inline std::uint32_t& endingFlag() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::endingFlag);
}

inline float& fadeMaxValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fadeMaxValue);
}

inline float& fadeDuration() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fadeDuration);
}

inline std::uint32_t& fadeState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::fadeState);
}

inline std::uint32_t& fadeStatBits() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::fadeStatBits);
}

inline std::uint32_t& scriptAnimTreeId() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::scriptAnimTreeId);
}

inline std::int32_t& scriptAnimFruitId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::scriptAnimFruitId);
}

inline std::uint32_t& gameFWorkTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::gameFWorkTable);
}

inline std::int32_t& gameflowFilmNoise() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowFilmNoise);
}

inline std::int32_t& gameflowBootCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowBootCount);
}

inline std::int32_t& gameflowAlertDisable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowAlertDisable);
}

inline std::uint32_t& lowHpSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::lowHpSeHandle);
}

inline std::int32_t& lowHpFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::lowHpFlag);
}

inline std::uint32_t& lowGripSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::lowGripSeHandle);
}

inline std::uint32_t& lowGripVoiceHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::lowGripVoiceHandle);
}

inline std::int32_t& lowGripFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::lowGripFlag);
}

inline std::int32_t& gameflowBootBossWait() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowBootBossWait);
}

inline std::int32_t& bossEyeCameraDisableCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossEyeCameraDisableCount);
}

inline std::uint32_t& bossSubjectiveCameraLwsActive() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossSubjectiveCameraLwsActive);
}

inline std::int32_t& alertNest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::alertNest);
}

inline std::int32_t& jumpSekiban() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::jumpSekiban);
}

inline std::int32_t& pauseDisableCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::pauseDisableCount);
}

inline std::int32_t& captionPauseCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::captionPauseCount);
}

inline std::uint32_t& pauseState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::pauseState);
}

inline std::int32_t& checkPointChangeHorse() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::checkPointChangeHorse);
}

inline std::uint32_t& underwaterSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::underwaterSeHandle);
}

inline std::int32_t& gripReleased() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gripReleased);
}

inline std::int32_t& gameflowStartMenuKaisou() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowStartMenuKaisou);
}

inline std::int32_t& __gameMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::__gameMode);
}

inline std::int32_t& gstatTimeAttackMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gstatTimeAttackMode);
}

inline std::int32_t& gstatKaisouMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gstatKaisouMode);
}

inline std::int32_t& playerCharaStage() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::playerCharaStage);
}

inline std::uint32_t& playerAccessoryCurA() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::playerAccessoryCurA);
}

inline std::int32_t& currentHorseCharaId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::currentHorseCharaId);
}

inline std::int32_t& mcBootState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootState);
}

inline std::uint32_t& mcLastSaveOmakeStat() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcLastSaveOmakeStat);
}

inline std::uint32_t& mcExistIcoData() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcExistIcoData);
}

inline std::int32_t& hokoraBackLoadingDone() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::hokoraBackLoadingDone);
}

inline std::uint32_t& jumphokoraFlag() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::jumphokoraFlag);
}

inline float& playerCollisionProbeOffsets() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::playerCollisionProbeOffsets);
}

inline std::int32_t& reloadTaskBootFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::reloadTaskBootFlag);
}

inline std::int32_t& stageReloadRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageReloadRequest);
}

inline std::int32_t& stageReloadParam() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageReloadParam);
}

inline std::int32_t& opflowCancelFadeStart() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowCancelFadeStart);
}

inline std::int32_t& opflowOpCancel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowOpCancel);
}

inline std::int32_t& opflowOpDeleteReq() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowOpDeleteReq);
}

inline std::int32_t& opflowMcBootLoadedOptionData() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowMcBootLoadedOptionData);
}

inline std::int32_t& buttonBgm() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::buttonBgm);
}

inline std::int32_t& buttonBgmPlay() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::buttonBgmPlay);
}

inline std::int32_t& opflowAdvertiseDemoStat() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowAdvertiseDemoStat);
}

inline std::uint32_t& opFlag() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::opFlag);
}

inline std::uint32_t& titleBgm() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::titleBgm);
}

inline float& playerO2() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::playerO2);
}

inline std::uint32_t& loadAreaGroupDataHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::loadAreaGroupDataHead);
}

inline std::int32_t& seamlessHighModelDispDist() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessHighModelDispDist);
}

inline std::int32_t& seamlessMiddleModelDispDist() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessMiddleModelDispDist);
}

inline std::int32_t& zfogLastChipBase() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::zfogLastChipBase);
}

inline std::int32_t& zfogLastChipCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::zfogLastChipCount);
}

inline std::int32_t& seamlessHighModelDispDistDefault() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessHighModelDispDistDefault);
}

inline std::int32_t& seamlessMiddleModelDispDistDefault() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessMiddleModelDispDistDefault);
}

inline std::int32_t& seamlessReloadRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessReloadRequest);
}

inline std::int32_t& seamlessStageManagerPaused() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessStageManagerPaused);
}

inline std::int32_t& stageChipTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageChipTable);
}

inline std::int32_t& seamlessSheetMgr() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessSheetMgr);
}

inline std::uint32_t& seamlessStageControlObject() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::seamlessStageControlObject);
}

inline std::int32_t& stageOriginCellX() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageOriginCellX);
}

inline std::int32_t& stageOriginCellZ() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageOriginCellZ);
}

inline std::int32_t& stageAreaCountX() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageAreaCountX);
}

inline std::int32_t& stageAreaCountZ() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageAreaCountZ);
}

inline std::int32_t& stageAreaCellsX() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageAreaCellsX);
}

inline std::int32_t& stageAreaCellsZ() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageAreaCellsZ);
}

inline float& stageChipSizeX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::stageChipSizeX);
}

inline float& stageChipSizeZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::stageChipSizeZ);
}

inline std::int32_t& stageChipCountX() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageChipCountX);
}

inline std::int32_t& stageChipCountZ() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageChipCountZ);
}

inline float& stageOriginWorldX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::stageOriginWorldX);
}

inline float& stageOriginWorldZ() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::stageOriginWorldZ);
}

inline std::int32_t& stageChipNum() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageChipNum);
}

inline float& zfogNearBias() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::zfogNearBias);
}

inline std::int32_t& zfogRampFrames() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::zfogRampFrames);
}

inline std::int32_t& seamlessStageFileEntryCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessStageFileEntryCount);
}

inline std::uint32_t& stageAlignParamListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::stageAlignParamListHead);
}

inline std::int32_t& staffRollCharWidthTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollCharWidthTable);
}

inline std::int32_t& staffRollScrollY() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollScrollY);
}

inline std::int32_t& staffRollLineHeight() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollLineHeight);
}

inline std::int32_t& staffRollScrollAlignShift() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollScrollAlignShift);
}

inline std::int32_t& staffRollGlyphWidth() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollGlyphWidth);
}

inline std::int32_t& staffRollGlyphHeight() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollGlyphHeight);
}

inline float& staffRollFadeTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::staffRollFadeTime);
}

inline float& staffRollTimer() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::staffRollTimer);
}

inline float& staffRollScrollRate() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::staffRollScrollRate);
}

inline std::int32_t& staffRollShadowDx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollShadowDx);
}

inline std::int32_t& staffRollShadowDy() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollShadowDy);
}

inline std::int32_t& staffRollShadowEnable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollShadowEnable);
}

inline std::int32_t& staffRollActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollActive);
}

inline float& staffRollAlpha() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::staffRollAlpha);
}

inline std::uint32_t& stageManagerState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::stageManagerState);
}

inline std::uint32_t& stageLayoutData() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::stageLayoutData);
}

inline std::int32_t& segmentStreamReady() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::segmentStreamReady);
}

inline std::uint32_t& segmentVariation() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::segmentVariation);
}

inline std::int32_t& segmentVariationSwapBusy() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::segmentVariationSwapBusy);
}

inline std::int32_t& segmentVariationRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::segmentVariationRequest);
}

inline std::int32_t& stageGridCoveredCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageGridCoveredCount);
}

inline std::int32_t& stageBoundaryPause() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageBoundaryPause);
}

inline std::uint32_t& stageBoundaryChangeFn() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::stageBoundaryChangeFn);
}

inline std::uint64_t& stageBoundaryCameraCtx() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::stageBoundaryCameraCtx);
}

inline std::int32_t& bossExtControl() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossExtControl);
}

inline std::int32_t& targetAIControlMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::targetAIControlMode);
}

inline float& timeAttackBestTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::timeAttackBestTime);
}

inline std::int32_t& timeAttackBossStatus() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackBossStatus);
}

inline std::int32_t& bgmScriptStatus() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bgmScriptStatus);
}

inline std::int32_t& bgmCurrentObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bgmCurrentObj);
}

inline std::int32_t& bgmMinPriority() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bgmMinPriority);
}

inline std::int32_t& cachedBossObjValid() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cachedBossObjValid);
}

inline std::int32_t& cachedHorseObjValid() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cachedHorseObjValid);
}

inline std::int32_t& cachedBossObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cachedBossObj);
}

inline std::int32_t& cachedHorseObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cachedHorseObj);
}

inline std::uint32_t& envBgmChannel() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::envBgmChannel);
}

inline std::int32_t& bgmEnvTickMaskFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bgmEnvTickMaskFlag);
}

inline std::int32_t& arrowPartition() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::arrowPartition);
}

inline std::uint32_t& mcBootCheckState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcBootCheckState);
}

inline std::int32_t& mcBootFullMask() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootFullMask);
}

inline std::int32_t& mcBootAlertReady() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootAlertReady);
}

inline std::int32_t& mcBootLoadOption() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootLoadOption);
}

inline std::int32_t& mcBootCheckResult() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootCheckResult);
}

inline std::uint32_t& mcBootCheckSelf() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcBootCheckSelf);
}

inline std::uint32_t& mcBootCheckClass() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcBootCheckClass);
}

inline std::uint32_t& bootSceLogoState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bootSceLogoState);
}

inline std::int32_t& bootLanguageChosen() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bootLanguageChosen);
}

inline std::int32_t& selectLanguage() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::selectLanguage);
}

inline std::int32_t& bootDisplayModeFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bootDisplayModeFlag);
}

inline std::int32_t& controllerAlertDisableCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::controllerAlertDisableCount);
}

inline std::uint32_t& deathTentaclePending() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::deathTentaclePending);
}

inline float& pendulumGravityRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::pendulumGravityRatio);
}

inline float& pendulumAirResistRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::pendulumAirResistRatio);
}

inline float& pendulumSideFriction() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::pendulumSideFriction);
}

inline float& bloodEmitParamF15() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF15);
}

inline float& bloodEmitParamF16() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF16);
}

inline float& bloodEmitParamF17() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF17);
}

inline std::int32_t& bloodParticleCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bloodParticleCount);
}

inline float& bloodEmitParamF12() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF12);
}

inline float& bloodEmitParamF13() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF13);
}

inline float& bloodEmitParamF14() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bloodEmitParamF14);
}

inline std::int32_t& matrixInterpRingIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::matrixInterpRingIndex);
}

inline float& weakGlowSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::weakGlowSpeed);
}

inline float& weakGlowTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::weakGlowTime);
}

inline std::uint32_t& weakpointEffectEnable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::weakpointEffectEnable);
}

inline std::uint32_t& gameoverState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::gameoverState);
}

inline std::uint32_t& guardSwordPickedUp() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::guardSwordPickedUp);
}

inline std::uint32_t& guardSwordPickupLatch() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::guardSwordPickupLatch);
}

inline std::int32_t& horseAIStopFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::horseAIStopFlag);
}

inline std::uint32_t& nowLoadingLayerState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::nowLoadingLayerState);
}

inline std::int32_t& nowLoadingId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::nowLoadingId);
}

inline std::int32_t& nowLoadingBuilt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::nowLoadingBuilt);
}

inline std::int32_t& nowLoadingHokoraBack() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::nowLoadingHokoraBack);
}

inline std::int32_t& nowLoadingState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::nowLoadingState);
}

inline std::int32_t& mcLoadScriptBusy() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcLoadScriptBusy);
}

inline std::int32_t& mcSaveState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcSaveState);
}

inline std::int32_t& mcNoContinue() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcNoContinue);
}

inline std::int32_t& mcState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcState);
}

inline float& loadMapCurX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapCurX);
}

inline float& loadMapCurY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapCurY);
}

inline float& loadMapTargetX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapTargetX);
}

inline float& loadMapTargetY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapTargetY);
}

inline std::int32_t& loadMapPlaceId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadMapPlaceId);
}

inline std::int32_t& loadMapBossClearCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadMapBossClearCnt);
}

inline std::uint32_t& projectileExcludedPlayer() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::projectileExcludedPlayer);
}

inline std::uint32_t& projectileExcludedHorse() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::projectileExcludedHorse);
}

inline std::int32_t& dispCompleteAlertNormal() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dispCompleteAlertNormal);
}

inline std::int32_t& dispCompleteAlertHard() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dispCompleteAlertHard);
}

inline std::int32_t& op1DemoSkipped() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::op1DemoSkipped);
}

inline std::uint64_t& playerLastAttrStatus() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::playerLastAttrStatus);
}

inline std::uint32_t& playerLastParentObj() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::playerLastParentObj);
}

inline std::int32_t& playerAutoHorseCtrlOff() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::playerAutoHorseCtrlOff);
}

inline std::uint32_t& mantleDemoCollisionPos() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mantleDemoCollisionPos);
}

inline std::uint32_t& mantleDemoCollisionPosArg() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mantleDemoCollisionPosArg);
}

inline std::uint32_t& mantleDemoCollisionNeg() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mantleDemoCollisionNeg);
}

inline std::uint32_t& mantleDemoCollisionNegArg() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mantleDemoCollisionNegArg);
}

inline std::uint32_t& fringeDemoCollision() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::fringeDemoCollision);
}

inline std::uint32_t& fringeDemoCollisionArg() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::fringeDemoCollisionArg);
}

inline std::int32_t& charaGeometryObj() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::charaGeometryObj);
}

inline std::uint32_t& initStageLayoutId() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageLayoutId);
}

inline std::uint32_t& initStageDataId() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageDataId);
}

inline std::uint32_t& initStageParam3() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageParam3);
}

inline std::uint32_t& initStageParam4() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageParam4);
}

inline std::uint32_t& initStageParam5() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageParam5);
}

inline std::uint32_t& initStageParam6() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::initStageParam6);
}

inline std::int32_t& bossRootScriptGate() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossRootScriptGate);
}

inline std::uint32_t& bossCloudState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossCloudState);
}

inline std::uint32_t& bossCloudObj() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossCloudObj);
}

inline std::int32_t& bossDemoPlayerBreakDownState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossDemoPlayerBreakDownState);
}

inline std::int32_t& kiteAdvertiseStartFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::kiteAdvertiseStartFlag);
}

inline std::uint32_t& nowExecEventScriptObj() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::nowExecEventScriptObj);
}

inline std::uint32_t& loadingCheckParam() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::loadingCheckParam);
}

inline std::uint32_t& loadingCheckFunc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::loadingCheckFunc);
}

inline std::int32_t& eventScriptEnable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::eventScriptEnable);
}

inline std::uint32_t& statusTriggerPadCounter() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::statusTriggerPadCounter);
}

inline std::int32_t& playerStatusSwitch() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::playerStatusSwitch);
}

inline std::int32_t& playerStatusDisableFadeCompare() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::playerStatusDisableFadeCompare);
}

inline float& circleScaleFactor() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::circleScaleFactor);
}

inline std::int32_t& gripDecreasingFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gripDecreasingFlag);
}

inline float& gripDecreaseStartTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gripDecreaseStartTime);
}

inline float& circleBlendControl() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::circleBlendControl);
}

inline float& gripGaugeBlend() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gripGaugeBlend);
}

inline float& rollUpBlend() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::rollUpBlend);
}

inline float& gripGaugeTarget() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gripGaugeTarget);
}

inline float& gripGaugeValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gripGaugeValue);
}

inline float& rollUpTarget() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::rollUpTarget);
}

inline float& rollUpPrev() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::rollUpPrev);
}

inline float& rollUpValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::rollUpValue);
}

inline std::int32_t& rollUpTrailCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::rollUpTrailCount);
}

inline std::int32_t& rollUpTrailFading() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::rollUpTrailFading);
}

inline float& playerLifebarTarget() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::playerLifebarTarget);
}

inline std::uint32_t& playerLifebarFlags() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::playerLifebarFlags);
}

inline std::int32_t& weaponSpritePrevSel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::weaponSpritePrevSel);
}

inline std::int32_t& weaponSpriteCurSel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::weaponSpriteCurSel);
}

inline float& bossLifebarRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossLifebarRatio);
}

inline float& bossLifebarDispRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossLifebarDispRatio);
}

inline float& bossLifebarResetWord() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossLifebarResetWord);
}

inline std::int32_t& bossLifeAnimPending() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossLifeAnimPending);
}

inline float& bossLifebarHpScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossLifebarHpScale);
}

inline float& bossLifebarSecondRatio() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossLifebarSecondRatio);
}

inline std::int32_t& playerSprStatusActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::playerSprStatusActive);
}

inline std::int32_t& bossSprStatusActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossSprStatusActive);
}

inline std::uint32_t& swordFxCleanupDone() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordFxCleanupDone);
}

inline float& swordMinAmbient() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAmbient);
}

inline float& swordMaxAmbient() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAmbient);
}

inline float& swordMinAmbientLine() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAmbientLine);
}

inline float& swordMaxAmbientLine() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAmbientLine);
}

inline float& swordMinAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAngle);
}

inline float& swordMaxAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAngle);
}

inline float& swordMaxLineAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxLineAngle);
}

inline float& swordMinAmbientWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAmbientWeak);
}

inline float& swordMaxAmbientWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAmbientWeak);
}

inline float& swordMinAmbientLineWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAmbientLineWeak);
}

inline float& swordMaxAmbientLineWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAmbientLineWeak);
}

inline float& swordMinAngleWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMinAngleWeak);
}

inline float& swordMaxAngleWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxAngleWeak);
}

inline float& swordMaxLineAngleWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordMaxLineAngleWeak);
}

inline float& maxFogMulVal() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::maxFogMulVal);
}

inline float& fogChangeSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fogChangeSpeed);
}

inline float& swordLineWidthMax() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLineWidthMax);
}

inline float& swordLineChangeSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLineChangeSpeed);
}

inline float& swordLineChangeThreshold() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLineChangeThreshold);
}

inline float& swordStartTiltScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordStartTiltScale);
}

inline float& bossHpRatioBase() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossHpRatioBase);
}

inline float& swordShockLightThreshold() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordShockLightThreshold);
}

inline float& fogMulCur() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fogMulCur);
}

inline float& swordLineWidthCur() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLineWidthCur);
}

inline float& swordLineWidthTarget() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLineWidthTarget);
}

inline std::uint32_t& swordSeCache() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordSeCache);
}

inline std::uint32_t& swordSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordSeHandle);
}

inline std::uint32_t& swordBossSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordBossSeHandle);
}

inline std::uint32_t& swordWeakSeHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordWeakSeHandle);
}

inline float& avEffectBlend2() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::avEffectBlend2);
}

inline float& avEffectBlend1() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::avEffectBlend1);
}

inline float& swordAvRangeMinWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordAvRangeMinWeak);
}

inline float& swordAvRangeMaxWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordAvRangeMaxWeak);
}

inline float& swordAvRangeMin() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordAvRangeMin);
}

inline float& swordAvRangeMax() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordAvRangeMax);
}

inline std::uint64_t& swordFlareHitPlaneAttribute() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::swordFlareHitPlaneAttribute);
}

inline float& swordShockLastTimeWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordShockLastTimeWeak);
}

inline float& swordShockIntervalWeak() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordShockIntervalWeak);
}

inline float& swordShockInterval() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordShockInterval);
}

inline std::int32_t& swordFxBossActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::swordFxBossActive);
}

inline std::int32_t& swordFxFieldActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::swordFxFieldActive);
}

inline std::uint32_t& swordFxRefCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordFxRefCount);
}

inline float& swordGlowDistMin() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordGlowDistMin);
}

inline float& swordGlowDistMax() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordGlowDistMax);
}

inline std::uint32_t& swordGlowParticle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordGlowParticle);
}

inline std::uint32_t& swordGlowGeometry() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordGlowGeometry);
}

inline float& collisionGlowSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::collisionGlowSpeed);
}

inline float& collisionGlowTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::collisionGlowTime);
}

inline float& collisionPosOffset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::collisionPosOffset);
}

inline std::uint32_t& swordWeakFxTime() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordWeakFxTime);
}

inline float& swordWeakFxScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordWeakFxScale);
}

inline std::uint32_t& swordWeakFxParamA() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordWeakFxParamA);
}

inline std::uint32_t& swordWeakFxParamB() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::swordWeakFxParamB);
}

inline std::int32_t& swordIndicateAimPoint() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::swordIndicateAimPoint);
}

inline float& swordLastAimDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::swordLastAimDist);
}

inline std::int32_t& timeAttackRetryAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackRetryAnimFlag);
}

inline std::int32_t& timeAttackEndAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackEndAnimFlag);
}

inline std::int32_t& timeAttackOverAlertAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackOverAlertAnimFlag);
}

inline std::int32_t& replayPauseAnimRequest() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::replayPauseAnimRequest);
}

inline std::int32_t& replayRetryAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::replayRetryAnimFlag);
}

inline std::int32_t& replayEndAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::replayEndAnimFlag);
}

inline std::int32_t& replayOverBgAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::replayOverBgAnimFlag);
}

inline std::int32_t& replayOverAlertAnimFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::replayOverAlertAnimFlag);
}

inline float& titleWaitTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::titleWaitTime);
}

inline std::int32_t& titleDemoFinishFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleDemoFinishFlag);
}

inline std::int32_t& titleMenuOpen() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen);
}

inline std::int32_t& titleLoadBusy() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleLoadBusy);
}

inline std::int32_t& titleLoadFileDoneFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleLoadFileDoneFlag);
}

inline std::int32_t& titleMenuLayer() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleMenuLayer);
}

inline std::int32_t& titlePadOn() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titlePadOn);
}

inline std::int32_t& titleBonusState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleBonusState);
}

inline std::uint32_t& titleGalleryCursor() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::titleGalleryCursor);
}

inline std::int32_t& titleGalleryCaptionShown() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleGalleryCaptionShown);
}

inline std::int32_t& titleGalleryPictureShown() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleGalleryPictureShown);
}

inline std::int32_t& titleGalleryClassicToggle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::titleGalleryClassicToggle);
}

inline float& titleGalleryTimer() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::titleGalleryTimer);
}

inline std::uint32_t& selectWeapon() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::selectWeapon);
}

inline std::uint32_t& selectWeaponPrev() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::selectWeaponPrev);
}

inline std::int32_t& mapLogDispMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mapLogDispMode);
}

inline float& logLineColorR() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::logLineColorR);
}

inline float& logLineColorG() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::logLineColorG);
}

inline float& logLineColorB() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::logLineColorB);
}

inline float& logLineColorA() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::logLineColorA);
}

inline float& sprLogLastTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::sprLogLastTime);
}

inline std::int32_t& pauseMenuMapHandle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::pauseMenuMapHandle);
}

inline float& loadMapOffsetX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapOffsetX);
}

inline float& loadMapOffsetY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapOffsetY);
}

inline std::int32_t& loadMapOffsetPlaceId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadMapOffsetPlaceId);
}

inline std::int32_t& loadMapOffsetBossClearCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadMapOffsetBossClearCnt);
}

inline float& loadMapScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::loadMapScale);
}

inline std::uint32_t& layerStrArray() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::layerStrArray);
}

inline std::int32_t& loadWaitIdle() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadWaitIdle);
}

inline std::uint32_t& loadWaitDone() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::loadWaitDone);
}

inline std::int32_t& loadWaitCancel() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadWaitCancel);
}

inline std::int32_t& smallAnimalSectorRemap() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::smallAnimalSectorRemap);
}

inline std::int32_t& bossInterestAxisXFlip() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossInterestAxisXFlip);
}

inline float& debugManualCameraBiasX() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugManualCameraBiasX);
}

inline float& debugManualCameraBiasY() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugManualCameraBiasY);
}

inline std::int32_t& debugCamTargetFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::debugCamTargetFlag);
}

inline float& debugCameraViewAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugCameraViewAngle);
}

inline std::int32_t& dispGameCameraModelOk() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::dispGameCameraModelOk);
}

inline float& debugCameraDistToLookAt() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugCameraDistToLookAt);
}

inline float& debugManualCameraAccum() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugManualCameraAccum);
}

inline float& cameraFrameDelta() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::cameraFrameDelta);
}

inline std::uint32_t& bossInterestKey() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossInterestKey);
}

inline std::uint32_t& bossInterestButtonLatch() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossInterestButtonLatch);
}

inline std::uint32_t& interestKey() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::interestKey);
}

inline std::uint32_t& zoomKey() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::zoomKey);
}

inline std::uint32_t& gazeToolEnabled() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::gazeToolEnabled);
}

inline std::uint32_t& scrDemoManagerFinishFunc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::scrDemoManagerFinishFunc);
}

inline std::uint32_t& scrDemoManagerFinishParam() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::scrDemoManagerFinishParam);
}

inline std::int32_t& eventDemoManagerCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::eventDemoManagerCount);
}

inline std::uint32_t& beardNodeCounter() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::beardNodeCounter);
}

inline std::uint32_t& beardHitFlag() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::beardHitFlag);
}

inline std::uint32_t& tailGenealogicalNodeCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::tailGenealogicalNodeCount);
}

inline std::uint32_t& eventScriptObjDefMain() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::eventScriptObjDefMain);
}

inline std::int64_t& vuColiDispConstVec() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::vuColiDispConstVec);
}

inline std::uint64_t& stageBoundaryInitRecord() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::stageBoundaryInitRecord);
}

inline std::int64_t& arrowProjectileDownVec() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::arrowProjectileDownVec);
}

inline std::int32_t& vifUnpackBitsTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::vifUnpackBitsTable);
}

inline std::int64_t& dischargeColorConstB() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::dischargeColorConstB);
}

inline std::int64_t& guardHandFocusOfs() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::guardHandFocusOfs);
}

inline float& horseNoHeadingInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::horseNoHeadingInit);
}

inline float& horseTimerUnsetInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::horseTimerUnsetInit);
}

inline float& horseEscapeBestDistInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::horseEscapeBestDistInit);
}

inline float& charaAITimerUnset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::charaAITimerUnset);
}

inline float& charaAINoHeading() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::charaAINoHeading);
}

inline float& steeringRotationNoHeading() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::steeringRotationNoHeading);
}

inline float& damageAngleNoHeading() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::damageAngleNoHeading);
}

inline std::uint32_t& poseidonGp2AttainPosTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::poseidonGp2AttainPosTable);
}

inline float& playerMoveDirSentinel() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::playerMoveDirSentinel);
}

inline float& animalWorkFltMax() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::animalWorkFltMax);
}

inline std::uint64_t& tailsResetSecondsLimit() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::tailsResetSecondsLimit);
}

inline float& proximitySearchInitDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::proximitySearchInitDist);
}

inline std::uint64_t& gaugeHighlightTexSt() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::gaugeHighlightTexSt);
}

inline float& omakeSelectionFadeFloor() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::omakeSelectionFadeFloor);
}

inline std::int64_t& collisionLerpFrameInit() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::collisionLerpFrameInit);
}

inline std::int64_t& swordStartNegXAxis() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::swordStartNegXAxis);
}

inline std::int64_t& swordStartTipOfs() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::swordStartTipOfs);
}

inline std::int64_t& kameRockRefPoint() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::kameRockRefPoint);
}

inline std::int64_t& splinePathMarkerColor() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::splinePathMarkerColor);
}

inline float& bossAttackTimerReset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bossAttackTimerReset);
}

inline float& yamori2Work41A4Init() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::yamori2Work41A4Init);
}

inline std::int64_t& yamoriStandUpProbePoint() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::yamoriStandUpProbePoint);
}

inline float& yamoriBillboardSentinel() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::yamoriBillboardSentinel);
}

inline std::int64_t& yamoriAttackPosBase() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::yamoriAttackPosBase);
}

inline std::int64_t& yamoriAttainPosBase() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::yamoriAttainPosBase);
}

inline float& yamoriBellyDamageInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::yamoriBellyDamageInit);
}

inline float& pauseRiseBeginInterpTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::pauseRiseBeginInterpTime);
}

inline float& pauseRiseEndInterpTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::pauseRiseEndInterpTime);
}

inline float& camWarpResetFltMax() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::camWarpResetFltMax);
}

inline float& cameraShakeHeightScale() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::cameraShakeHeightScale);
}

inline float& nearestTargetInitDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nearestTargetInitDist);
}

inline float& deadPosBestDistInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::deadPosBestDistInit);
}

inline float& closestWaypointInitDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::closestWaypointInitDist);
}

inline float& attainSweepAngleTable() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::attainSweepAngleTable);
}

inline float& moveTurnAngleNoLimit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::moveTurnAngleNoLimit);
}

inline float& hitPosWayMinDistInit() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::hitPosWayMinDistInit);
}

inline float& cameraAvoidSweepDeg() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::cameraAvoidSweepDeg);
}

inline float& birdCtrlUnsetBits() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::birdCtrlUnsetBits);
}

inline float& birdCtrlResetValue() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::birdCtrlResetValue);
}

inline float& fastLegTargetUnset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fastLegTargetUnset);
}

inline float& fastLegFootUnset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fastLegFootUnset);
}

inline float& movementDirUnsetSentinel() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::movementDirUnsetSentinel);
}

inline float& movementDirNoHeading() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::movementDirNoHeading);
}

inline float& turnAngleUnsetSentinel() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::turnAngleUnsetSentinel);
}

inline float& horseCtrlTargetUnset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::horseCtrlTargetUnset);
}

inline float& horseCtrlFootUnset() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::horseCtrlFootUnset);
}

inline float& movementSteeringNoHeading() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::movementSteeringNoHeading);
}

inline float& interestRadiusSeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::interestRadiusSeed);
}

inline std::int64_t& beardDownVec() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::beardDownVec);
}

inline std::uint64_t& wormTailNegZPoint() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::wormTailNegZPoint);
}

inline std::uint32_t& vuColiDispEnabled() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::vuColiDispEnabled);
}

inline std::uint32_t& activeDemoBgm() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::activeDemoBgm);
}

inline std::int32_t& backStageGobjRecordAlt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::backStageGobjRecordAlt);
}

inline std::int32_t& bossStatusRowIndex() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossStatusRowIndex);
}

inline std::int32_t& endingAdpcmTick() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::endingAdpcmTick);
}

inline std::int32_t& bossClearCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bossClearCnt);
}

inline std::int32_t& gameClearCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameClearCnt);
}

inline std::int32_t& gameDataExistIcoData() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameDataExistIcoData);
}

inline std::int32_t& gameHardMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameHardMode);
}

inline std::uint64_t& savedClock() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::savedClock);
}

inline std::int32_t& gameflowState() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowState);
}

inline std::int32_t& gameOverSelection() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameOverSelection);
}

inline std::int32_t& gameflowStageFlags() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameflowStageFlags);
}

inline std::int64_t& gStatInitData() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::gamecore::gStatInitData);
}

inline std::uint32_t& jumpHokoraDemoInfo() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::jumpHokoraDemoInfo);
}

inline std::uint32_t& jumpHokoraDemoArg() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::jumpHokoraDemoArg);
}

inline std::int32_t& opflowSelector() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowSelector);
}

inline std::int32_t& opflowHorseSelect() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowHorseSelect);
}

inline float& opflowDemoTime() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::opflowDemoTime);
}

inline std::uint32_t& sceneOptBackup() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::sceneOptBackup);
}

inline float& seamlessZFogDist() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::seamlessZFogDist);
}

inline std::int32_t& staffRollLine() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollLine);
}

inline std::int32_t& staffRollClip() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollClip);
}

inline std::int32_t& staffRollRgba() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::staffRollRgba);
}

inline std::int32_t& stageFarAreaStore() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageFarAreaStore);
}

inline std::int32_t& stageNearAreaStore() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageNearAreaStore);
}

inline std::int32_t& stageCoveredChipList() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::stageCoveredChipList);
}

inline std::int32_t& timeAttackSekibanBossIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackSekibanBossIdx);
}

inline std::int32_t& timeAttackKaisouSelect() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackKaisouSelect);
}

inline std::int32_t& timeAttackBestTimeBossIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::timeAttackBestTimeBossIdx);
}

inline std::uint32_t& adpcmPackageSingle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::adpcmPackageSingle);
}

inline std::int32_t& bgmPackageCurrent() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::bgmPackageCurrent);
}

inline std::int32_t& soundScriptCurrent() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::soundScriptCurrent);
}

inline std::int32_t& soundSignalMask() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::soundSignalMask);
}

inline std::uint32_t& arrowActiveHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::arrowActiveHead);
}

inline std::uint32_t& arrowExpHitLws() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::arrowExpHitLws);
}

inline std::int32_t& mcBootInfoBuf() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootInfoBuf);
}

inline std::int32_t& mcBootChkActive() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootChkActive);
}

inline std::int32_t& mcBootLoadSlot() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::mcBootLoadSlot);
}

inline float& nicoIkLegBlendAngle() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegBlendAngle);
}

inline float& nicoIkLegAngleSum() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegAngleSum);
}

inline std::int32_t& effectDamageWork() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::effectDamageWork);
}

inline std::int32_t& arrowWaterSlots() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::arrowWaterSlots);
}

inline std::int32_t& demoBattleStarter() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleStarter);
}

inline std::int32_t& demoBattleRecordsBase() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleRecordsBase);
}

inline std::int32_t& demoBattleRecordsLast() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleRecordsLast);
}

inline std::int32_t& demoBattleRecordsCursor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleRecordsCursor);
}

inline std::int32_t& demoBattleObjBound() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleObjBound);
}

inline std::int32_t& demoBattleFinishResult() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoBattleFinishResult);
}

inline float& demoBattleSpeed() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::demoBattleSpeed);
}

inline std::uint32_t& nowLoadingLws() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::nowLoadingLws);
}

inline std::uint32_t& mcLoadCheck() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::mcLoadCheck);
}

inline std::int32_t& demoOp2Skipped() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::demoOp2Skipped);
}

inline std::uint32_t& optionMenuWork() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionMenuWork);
}

inline std::uint32_t& subMenuIdMirrorSlot3() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::subMenuIdMirrorSlot3);
}

inline std::uint32_t& cameraRelationResult() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::cameraRelationResult);
}

inline std::int32_t& proximityLoadDone() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::proximityLoadDone);
}

inline std::int32_t& proximityGeoDone() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::proximityGeoDone);
}

inline std::int32_t& proximityAccept() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::proximityAccept);
}

inline std::int32_t& smallManagerSystemLock() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::smallManagerSystemLock);
}

inline float& coopHudB() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::coopHudB);
}

inline float& attackGaugePulsePhase() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::attackGaugePulsePhase);
}

inline float& lifeGaugePulsePhase() {
    return *::kernel::ps2mem::ps2ptr<float>(cell::gamecore::lifeGaugePulsePhase);
}

inline std::uint32_t& titleGalleryHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::titleGalleryHandle);
}

inline std::int32_t& loadOmakeReloadDone() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::loadOmakeReloadDone);
}

inline std::uint32_t& vsOfstSegments() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::vsOfstSegments);
}

inline std::int32_t& cameramanManagerAddr() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::cameramanManagerAddr);
}

inline std::uint32_t& totalCameraman() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::totalCameraman);
}

inline std::uint32_t& cameramanTable() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::cameramanTable);
}

inline std::uint32_t& bossPathColiGroup() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossPathColiGroup);
}

inline std::uint32_t& horsePathColiGroup() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::horsePathColiGroup);
}

inline std::uint32_t& pathInfoPlayerObj() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::pathInfoPlayerObj);
}

inline std::uint32_t& pathInfoPlayerCharaClass() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::pathInfoPlayerCharaClass);
}

inline std::uint32_t& bossConditionResult() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::bossConditionResult);
}

inline std::uint32_t& horseConditionResult() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::horseConditionResult);
}
