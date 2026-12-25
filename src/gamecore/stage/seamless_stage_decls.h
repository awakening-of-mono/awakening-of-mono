#pragma once

#include <cstdint>
#include <cstring>  // for std::memcpy
#include "seamless_stage_env_struct.h"
#include "stage.h"  // provides scrRun, initstage, sheetMgr*, createScriptObj,
#include "stage_layout_info_struct.h"
// isysAddGroupWithLinkParam, GetLayoutClass, vu0::, kernel::,
// stageChipTable/38/48, stageChipCountZ, fRam401000*,
// resolveStageObjectRef, stagemanager_*

namespace gamecore {

extern std::uint32_t& seamlessStageObjListHead;  // link_globals.cpp: SeamlessStageEnv::objListHead

// Forward declarations for functions defined later in this file
void PauseSeamlessStageManager(int32_t pause);
void SetupStageManager(int32_t stageId);
void SetupStageManagerWithVariationId(int32_t stageId, int32_t variationId);
int32_t SeamlessStageLoadComplete();
void SetStageManagerAreaPreload(int32_t areaIdx);
void SetStageManagerAreaPreloadWithAreaOffset(int32_t areaIdx, const float* offset);
std::int32_t gcCheckStageLoadFinish();

// Extern declarations for functions not declared in headers included before this file
extern void PauseCamFinalizer(int32_t pause);

extern uint32_t AdpcmSeq_MONO_VOICE_05;
extern int32_t g_stage_restart_ptr[];
extern const std::int32_t& gstatTimeAttackMode;

// iRam/fRam/sRam/uRam globals not declared in stage.h
// iRam40100000 == stageChipTable == 0x402097F0; see game_util_decls.h for the derivation.
extern std::int32_t& stageAreaCountX;
extern std::int32_t& stageAreaCountZ;
extern std::int32_t& stageAreaCellsZ;
extern std::int32_t& stageChipCountX;
extern std::int32_t& stageChipCountZ;
extern std::int32_t& stageChipNum;
extern int32_t DldSysUndefSymbol;

struct SeamlessStageObjEntry {
    int32_t cellX;      // +0x00
    int32_t cellZ;      // +0x04
    int32_t objType;    // +0x08
    int32_t objHandle;  // +0x0c
    int32_t loadState;  // +0x10
    uint32_t next;      // +0x14  toward newer nodes
    uint32_t prev;      // +0x18  toward the tail; the list head's walk direction
};
static_assert(sizeof(SeamlessStageObjEntry) == 0x1C, "PS2 node size");


// Link resolution helpers
extern int32_t calcSegmentIndex(int32_t data_ptr);
extern std::int32_t gStatGObjDispChk(int32_t obj);
extern void SetCamFinalizerGeometry(const float*, const float*);

extern int32_t g_stageLoadInProgress;

extern void PauseGame(int pause);
extern void fadeOut(float duration, int mode, int flag);
extern void backStageInit();
extern int getPlayerColCont2(uint32_t param);
extern void ColCont2_Release(char* colCont);
extern void backStageGobjSave(int32_t objPtr);
}  // namespace gamecore
