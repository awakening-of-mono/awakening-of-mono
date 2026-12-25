// Generated from docs/reference/data_cell_scalar_types.tsv. Do not edit.
#pragma once

#include <cstdint>
#include "memory/ps2_memory.h"
#include "kernel_cells_array.h"

inline std::uint32_t& cdCallback1() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdCallback1);
}

inline std::uint32_t& cdCallback2() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdCallback2);
}

inline std::int64_t& iosClock() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::iosClock);
}

inline std::uint32_t& rootPtnRemainWords() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::rootPtnRemainWords);
}

inline std::int8_t& heapSizeClassTable() {
    return *::kernel::ps2mem::ps2ptr<std::int8_t>(cell::kernel::heapSizeClassTable);
}

inline std::int32_t& padTickHook() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::padTickHook);
}

inline std::uint32_t& shockVoiceSetRegistry() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::shockVoiceSetRegistry);
}

inline std::uint32_t& ShockVoiceSetCommon() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::ShockVoiceSetCommon);
}

inline std::int32_t& execModuleSize() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::execModuleSize);
}

inline std::uint32_t& isysDefaultModuleName() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::isysDefaultModuleName);
}

inline std::int32_t& arcFuncCallD() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::arcFuncCallD);
}

inline std::int32_t& arcFuncCallC() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::arcFuncCallC);
}

inline std::int32_t& arcFuncCallB() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::arcFuncCallB);
}

inline std::int32_t& arcFuncCallA() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::arcFuncCallA);
}

inline std::int32_t& currentDC() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::currentDC);
}

inline std::int32_t& rootDC() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::rootDC);
}

inline std::int32_t& dcStackDepth() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::dcStackDepth);
}

inline std::int32_t& dlInitDone() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::dlInitDone);
}

inline std::int32_t& dlPacketQwords() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::dlPacketQwords);
}

inline std::uint32_t& dlLayerDepth() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::dlLayerDepth);
}

inline std::int32_t& gsInterlace() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gsInterlace);
}

inline std::int32_t& gsVideoMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gsVideoMode);
}

inline std::int32_t& gsFieldFrameMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gsFieldFrameMode);
}

inline std::int32_t& screenClearColor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenClearColor);
}

inline std::int32_t& gpFinishSignaled() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gpFinishSignaled);
}

inline std::int64_t& intrGpCount() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::intrGpCount);
}

inline std::int32_t& gpTransInFlight() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gpTransInFlight);
}

inline std::int32_t& gpSkipFrameCopy() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::gpSkipFrameCopy);
}

inline std::uint32_t& gsRegListState() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::gsRegListState);
}

inline std::int32_t& spriteDrawFirst() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::spriteDrawFirst);
}

inline std::int64_t& transTexPacketTail() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::transTexPacketTail);
}

inline std::int32_t& isysObjSemaOwner() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::isysObjSemaOwner);
}

inline std::int32_t& isysObjSemaCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::isysObjSemaCount);
}

inline std::int32_t& vIntrCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::vIntrCount);
}

inline std::uint32_t& schedAdpcmTickProc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::schedAdpcmTickProc);
}

inline std::int32_t& ivSyncMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ivSyncMode);
}

inline std::int32_t& ischedExecSubThread() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ischedExecSubThread);
}

inline std::int32_t& ischedulerExecCount() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ischedulerExecCount);
}

inline std::int32_t& schedGarbageDisableFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::schedGarbageDisableFlag);
}

inline std::uint32_t& schedAdpcmFunc() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::schedAdpcmFunc);
}

inline std::int32_t& ischedulerSubthreadTask() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ischedulerSubthreadTask);
}

inline std::int32_t& systemConfLang() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::systemConfLang);
}

inline std::int32_t& vschedGameTime() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::vschedGameTime);
}

inline std::int32_t& vschedGameTimeExec() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::vschedGameTimeExec);
}

inline std::int32_t& g_pLetterMem() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::g_pLetterMem);
}

inline std::int32_t& subThreadSleepProtection() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::subThreadSleepProtection);
}

inline std::int32_t& sndSepAllPausedFlag() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sndSepAllPausedFlag);
}

inline std::int32_t& soundOutputMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::soundOutputMode);
}

inline std::int32_t& soundTickProcCnt() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::soundTickProcCnt);
}

inline std::int32_t& soundTickStopMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::soundTickStopMode);
}

inline std::int32_t& sg2NicoReverbMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2NicoReverbMode);
}

inline std::int32_t& sepDebugPosMinutes() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sepDebugPosMinutes);
}

inline std::int32_t& sepDebugPosSeconds() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sepDebugPosSeconds);
}

inline std::int32_t& sepDebugPosMillis() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sepDebugPosMillis);
}

inline std::int32_t& smfpDebugTimeMinutes() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::smfpDebugTimeMinutes);
}

inline std::int32_t& smfpDebugTimeSeconds() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::smfpDebugTimeSeconds);
}

inline std::int32_t& smfpDebugTimeMillis() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::smfpDebugTimeMillis);
}

inline std::int16_t& scfT10kConfig() {
    return *::kernel::ps2mem::ps2ptr<std::int16_t>(cell::kernel::scfT10kConfig);
}

inline std::uint8_t& scfT10kAspect() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::scfT10kAspect);
}

inline std::uint8_t& scfT10kDateNotation() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::scfT10kDateNotation);
}

inline std::uint8_t& scfT10kLanguage() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::scfT10kLanguage);
}

inline std::uint8_t& scfT10kSpdif() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::scfT10kSpdif);
}

inline std::int8_t& scfT10kMarker() {
    return *::kernel::ps2mem::ps2ptr<std::int8_t>(cell::kernel::scfT10kMarker);
}

inline std::uint8_t& strVolEmpty() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::strVolEmpty);
}

inline std::uint8_t& strSepEmpty() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::strSepEmpty);
}

inline std::int64_t& sepDebugMsPerSecond() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::sepDebugMsPerSecond);
}

inline std::uint8_t& strSmfpEmpty() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::strSmfpEmpty);
}

inline std::int64_t& smfpDebugMsPerSecond() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::smfpDebugMsPerSecond);
}

inline std::int64_t& smfpUsPerMinute() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::smfpUsPerMinute);
}

inline std::int64_t& smfpUsPerSecond() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::smfpUsPerSecond);
}

inline std::uint32_t& cdReadModePtr() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdReadModePtr);
}

inline std::uint32_t& cdStreamModePtr() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdStreamModePtr);
}

inline std::uint32_t& cdLoaderDiscFileLsn() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdLoaderDiscFileLsn);
}

inline std::uint32_t& cdLoaderUseHostFile() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdLoaderUseHostFile);
}

inline std::uint32_t& cdLoaderFileHandle() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::cdLoaderFileHandle);
}

inline std::int64_t& cdLoaderReadOffset() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::cdLoaderReadOffset);
}

inline std::int64_t& cdLoaderReadEnd() {
    return *::kernel::ps2mem::ps2ptr<std::int64_t>(cell::kernel::cdLoaderReadEnd);
}

inline std::int32_t& mallocSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::mallocSema);
}

inline std::int32_t& shockVoiceSetRegistryHeader() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::shockVoiceSetRegistryHeader);
}

inline std::int32_t& shockNodePoolHeader() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::shockNodePoolHeader);
}

inline std::int32_t& vu0PushPopSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::vu0PushPopSema);
}

inline std::int32_t& ivArbitrationSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ivArbitrationSema);
}

inline std::int32_t& screenEnv() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenEnv);
}

inline std::int32_t& screenDCArray() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenDCArray);
}

inline std::int32_t& crtcFieldSelectWord() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::crtcFieldSelectWord);
}

inline std::int32_t& screenAntiAlias() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenAntiAlias);
}

inline std::int32_t& screenOffsetX() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenOffsetX);
}

inline std::int32_t& screenOffsetY() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::screenOffsetY);
}

inline std::uint32_t& isysObjNodeListHead() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::isysObjNodeListHead);
}

inline std::uint64_t& vschedLastTCount() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::kernel::vschedLastTCount);
}

inline std::uint64_t& garbageTime() {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::kernel::garbageTime);
}

inline std::int32_t& ischedStopDepth() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::ischedStopDepth);
}

inline std::int32_t& vschedThreadRecord() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::vschedThreadRecord);
}

inline std::uint32_t& letterRootPost() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::letterRootPost);
}

inline std::int32_t& sjisEncodeInput() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sjisEncodeInput);
}

inline std::int32_t& sjisEncodeOutput() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sjisEncodeOutput);
}

inline std::int32_t& sndSepSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sndSepSema);
}

inline std::int32_t& adpcmTickProcFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::adpcmTickProcFunc);
}

inline std::int32_t& pcmTickProcFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::pcmTickProcFunc);
}

inline std::int32_t& iopDevSema() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::iopDevSema);
}

inline std::int32_t& sg2CtrlTickProcTable() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2CtrlTickProcTable);
}

inline std::int32_t& sg2CtrlTickProcArg0() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2CtrlTickProcArg0);
}

inline std::int32_t& sg2CtrlTickTime() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2CtrlTickTime);
}

inline std::int32_t& sg2CtrlTickMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2CtrlTickMode);
}

inline std::int32_t& sg2ExStAdpcmOutputMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ExStAdpcmOutputMode);
}

inline std::int32_t& sg2ExStAdpcmStopMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ExStAdpcmStopMode);
}

inline std::int32_t& sg2ExStAdpcmSlotFlags() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ExStAdpcmSlotFlags);
}

inline std::int32_t& sg2ExStAdpcmSignalFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ExStAdpcmSignalFunc);
}

inline std::int32_t& sg2ModCurrentId() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ModCurrentId);
}

inline std::uint32_t& sg2ModCurrentEvent() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::sg2ModCurrentEvent);
}

inline std::uint32_t& sg2ModCurrentRec() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::sg2ModCurrentRec);
}

inline std::int32_t& sg2ModOpenCursor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ModOpenCursor);
}

inline std::int32_t& sg2RemoteCmdWrite() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2RemoteCmdWrite);
}

inline std::int32_t& sg2RemoteCmdRead() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2RemoteCmdRead);
}

inline std::int32_t& sg2RemotePcmStmTransOffset() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2RemotePcmStmTransOffset);
}

inline std::int32_t& sg2RemoteDmaWrite() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2RemoteDmaWrite);
}

inline std::int32_t& sg2RemoteDmaRead() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2RemoteDmaRead);
}

inline std::int32_t& sg2SepOpenCursor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SepOpenCursor);
}

inline std::uint8_t& sg2SepEventRing() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::sg2SepEventRing);
}

inline std::int32_t& sg2SepEventRingIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SepEventRingIdx);
}

inline std::int32_t& sg2SepEventRingLastStatus() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SepEventRingLastStatus);
}

inline std::int32_t& sg2SepCmdRingIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SepCmdRingIdx);
}

inline std::int32_t& sg2SlotKeyOnBitsHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotKeyOnBitsHi);
}

inline std::int32_t& sg2SlotKeyOffBitsHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotKeyOffBitsHi);
}

inline std::int32_t& sg2SlotNoiseBitsHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotNoiseBitsHi);
}

inline std::int32_t& sg2SlotNoiseBitsSent() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotNoiseBitsSent);
}

inline std::int32_t& sg2SlotNoiseBitsSentHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotNoiseBitsSentHi);
}

inline std::int32_t& sg2SlotReverbBitsHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotReverbBitsHi);
}

inline std::int32_t& sg2SlotReverbBitsSent() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotReverbBitsSent);
}

inline std::int32_t& sg2SlotReverbBitsSentHi() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotReverbBitsSentHi);
}

inline std::uint32_t& sg2SlotAllocStamp() {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::sg2SlotAllocStamp);
}

inline std::int32_t& sg2SlotClassCounter() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotClassCounter);
}

inline std::int32_t& sg2SlotOutputMode() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotOutputMode);
}

inline std::int32_t& sg2SlotVolShiftDown() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotVolShiftDown);
}

inline std::uint8_t& sg2SmfpTickingIndex() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::sg2SmfpTickingIndex);
}

inline std::int32_t& sg2SmfpOpenCursor() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SmfpOpenCursor);
}

inline std::int32_t& sg2SmfpSignalFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SmfpSignalFunc);
}

inline std::uint8_t& sg2SmfpEventRing() {
    return *::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::kernel::sg2SmfpEventRing);
}

inline std::int32_t& sg2SmfpEventRingIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SmfpEventRingIdx);
}

inline std::int32_t& sg2SmfpEventRingLastStatus() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SmfpEventRingLastStatus);
}

inline std::int32_t& sg2SmfpMidiOutRingIdx() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SmfpMidiOutRingIdx);
}

inline std::int32_t& sg2ExPcmSignalFunc() {
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2ExPcmSignalFunc);
}
