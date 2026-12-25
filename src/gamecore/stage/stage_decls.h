#pragma once

#include "../../kernel/math/libm.h"
#include "../../kernel/isys/isys_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstddef>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // ps2mem::ps2lowp (sub-64KB main-RAM globals shadow)

// Cross-module leaf used by the stage-load coroutine stageLoadCoroutine (def in manager/asset/
// sheet_backend.h, in the TU). Forward-declared so stage.h stays include-order-independent.
namespace manager {
void sheetMgrAllReqWait(int32_t status);
inline void sheetMgrNopSegmentIndex(int32_t status);      // 0x402D7F78, asset/sheet_backend.h
inline int sheetMgrChkStageIndexResolve(int stageIndex);  // asset/sheet_mgr_requests.h
}

#include "load_area_group_data_struct.h"
namespace gamecore {

extern std::uint32_t& g_loadAreaGroupDataHead;

// Global stage manager state (addresses unknown)
extern uint32_t& g_stageManagerState;    // 0x40209CD4 world stage-layout info
extern uint32_t& g_stageLayoutData;      // 0x40209CD8 world grid table
extern int32_t g_stageLoadCounter;       // Load request counter (sRam00000010)
extern uint16_t g_stageLoadRequestFlag;  // Load requested flag (uRam00000010)
extern uint16_t g_stageLoadedFlag;       // Stage loaded flag (uRam00000012)
extern int32_t g_currentAreaId;          // Current area ID (iRam00000000)
extern int32_t g_nullSentinel;           // Null sentinel (DldSysUndefSymbol)
extern int32_t DldSysUndefSymbol;
extern std::int32_t& stageChipTable;
extern std::int32_t& stageAreaCellsX;  // Area size parameter (int)
extern float& stageChipSizeX;          // Area size X multiplier (float)
extern float& stageChipSizeZ;          // Area size Z multiplier (float)
extern float& stageOriginWorldX;       // Area center X offset (float)
extern float& stageOriginWorldZ;       // Area center Z offset (float)
extern std::int32_t& stageChipNum;
extern uint32_t g_worldLayoutSheetSegHeader;
extern void* g_seamlessStageEnv;                    // Seamless stage environment data pointer
extern void* g_seamlessHighModelDispDist;           // High-detail model display distance
extern void* g_seamlessHighModelDispDistDefault;    // Default high-detail model display distance
extern void* g_seamlessMiddleModelDispDist;         // Mid-detail model display distance
extern void* g_seamlessMiddleModelDispDistDefault;  // Default mid-detail model display distance
extern uint32_t g_seamlessStageControlObject;       // Seamless stage control object ID (at 0x40100000)

// External function declarations
extern void scrRun();
extern void initstage(uint64_t param1, uint64_t param2, uint64_t param3, uint64_t param4, uint64_t param5, int param6);
extern void sheetMgrLoadSegmentIndex(int param1, int segment, int* outStatus);
extern void sheetMgrUnloadSegmentIndex(int param1, int segment, int* outStatus);
extern void isysAddGroupWithLinkParam(uint64_t threadId, uint32_t param1, int param2, int param3);

// Canonical: GetLayoutClass(int32_t) → int32_t  (reference sig from instructions)
}  // namespace gamecore
