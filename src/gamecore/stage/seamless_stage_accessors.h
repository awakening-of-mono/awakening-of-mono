#pragma once
#include "../../kernel/isys/sheet_header_struct.h"
#include "seamless_stage_env_struct.h"
#include "stage_decls.h"
#include "stage_data_struct.h"

namespace gamecore {

// Exact port of stagemanager_getSegmentVariation (PREVIEW GAMECORE 0x401295B0)
// (retail 0x4012D0C8).
// UPGRADED: mods -- stagemanager_getSegmentVariation is hookable
inline uint32_t stagemanager_getSegmentVariation() {
    AOM_MOD_HOOK(stagemanager_getSegmentVariation);
    // gcGlobalVar+0xCE8 -- from 401295b8 `lw v0,-25368(v1)` against lui 0x4021.
    static uint32_t* g_segmentVariationId = reinterpret_cast<uint32_t*>(&segmentVariationRequest());
    return *g_segmentVariationId;
}

// Exact port of stagemanager_changeSegmentVariation (PREVIEW GAMECORE 0x40129530)
// UPGRADED: mods -- stagemanager_changeSegmentVariation is hookable
inline void stagemanager_changeSegmentVariation(int variation) {
    AOM_MOD_HOOK(stagemanager_changeSegmentVariation, variation);
    int32_t* const requested = &segmentVariationRequest();
    if (*requested != variation) {  // 0x40129540 / 0x40129550
        uint64_t threadId = createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::segmentVariationSwapTask),
            variation, gcGlobal()->rootPtn, 0x1000, 0, 1, 0, 0);  // 0x40129578
        isysAddGroupWithLinkParam(threadId, static_cast<int32_t>(cell::gamecore::stageStreamGroup), 0,
                                  0);                                                       // 0x40129590
        *requested = variation;                                                             // 0x40129598
    }
}

// Exact port of getSeamlessStageEnv (PREVIEW GAMECORE 0x40121068)
// UPGRADED: mods -- getSeamlessStageEnv is hookable
inline void* getSeamlessStageEnv() {
    AOM_MOD_HOOK(getSeamlessStageEnv);
    return seamlessStageEnv();
}

// Exact port of GetSeamlessStageObjectGroup (PREVIEW GAMECORE 0x401213D8)
// UPGRADED: mods -- GetSeamlessStageObjectGroup is hookable
inline void* GetSeamlessStageObjectGroup() {
    AOM_MOD_HOOK(GetSeamlessStageObjectGroup);
    // preview 401213d8 lui v0,0x4021 / 401213e0 addiu v0,v0,-26540 (delay slot) -> 0x40209854
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::seamlessStageObjectGroup));
}

// Exact port of getSeamlessStageCenter (PREVIEW GAMECORE 0x40120FB8)
// was "address unknown"
// UPGRADED: mods -- getSeamlessStageCenter is hookable
inline void getSeamlessStageCenter(float* outCenter, const float* inPos) {
    AOM_MOD_HOOK(getSeamlessStageCenter, outCenter, inPos);
    // Compute Z grid coordinate
    float zGrid = ::vu0::ps2_div((-inPos[2] - stageOriginWorldZ), stageChipSizeZ);

    // Compute X center: snap to grid cell and find center
    int xCell = static_cast<int>(::vu0::ps2_div((-inPos[0] - stageOriginWorldX), stageChipSizeX));
    outCenter[0] = -(static_cast<float>(xCell) * stageChipSizeX + stageChipSizeX * 0.5f + stageOriginWorldX);

    // Compute Z center: snap to grid cell and find center
    int zCell = static_cast<int>(zGrid);
    outCenter[2] = -(static_cast<float>(zCell) * stageChipSizeZ + stageChipSizeZ * 0.5f + stageOriginWorldZ);
}

// Exact port of getSeamlessStageHighModelDispDist (PREVIEW GAMECORE 0x40120DD8)
// UPGRADED: mods -- getSeamlessStageHighModelDispDist is hookable
// Returns the cell ADDRESS (lui 0x4021 / addiu, sect 5), not its contents.
inline void* getSeamlessStageHighModelDispDist() {
    AOM_MOD_HOOK(getSeamlessStageHighModelDispDist);
    return reinterpret_cast<void*>(&seamlessHighModelDispDist());
}

// Exact port of getSeamlessStageHighModelDispDistDefault (PREVIEW GAMECORE 0x40120DF8)
// UPGRADED: mods -- getSeamlessStageHighModelDispDistDefault is hookable
// Returns the cell ADDRESS (lui 0x4021 / addiu, sect 5), not its contents.
inline void* getSeamlessStageHighModelDispDistDefault() {
    AOM_MOD_HOOK(getSeamlessStageHighModelDispDistDefault);
    return reinterpret_cast<void*>(&seamlessHighModelDispDistDefault());
}

// Exact port of getSeamlessStageMiddleModelDispDist (PREVIEW GAMECORE 0x40120DE8)
// UPGRADED: mods -- getSeamlessStageMiddleModelDispDist is hookable
// Returns the cell ADDRESS (lui 0x4021 / addiu, sect 5), not its contents.
inline void* getSeamlessStageMiddleModelDispDist() {
    AOM_MOD_HOOK(getSeamlessStageMiddleModelDispDist);
    return reinterpret_cast<void*>(&seamlessMiddleModelDispDist());
}

// Exact port of getSeamlessStageMiddleModelDispDistDefault (PREVIEW GAMECORE 0x40120E08)
// UPGRADED: mods -- getSeamlessStageMiddleModelDispDistDefault is hookable
// Returns the cell ADDRESS (lui 0x4021 / addiu, sect 5), not its contents.
inline void* getSeamlessStageMiddleModelDispDistDefault() {
    AOM_MOD_HOOK(getSeamlessStageMiddleModelDispDistDefault);
    return reinterpret_cast<void*>(&seamlessMiddleModelDispDistDefault());
}

// Exact port of stagemanager_checkstageAlreadyLoadRequested (RETAIL GAMECORE 0x4012CDF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401293B8 -- same body; the base is SH_StageDataDEFAULT behind the DldSysUndefSymbol guard, not DldSysUndefSymbol
// UPGRADED: mods -- stagemanager_checkstageAlreadyLoadRequested is hookable
// With no stage data the binary reads +0x10 of address 0 (4012ce30 / 4012ce38), not the record.
inline uint16_t stagemanager_checkstageAlreadyLoadRequested(int stageIndex) {
    AOM_MOD_HOOK(stagemanager_checkstageAlreadyLoadRequested, stageIndex);
    extern uint32_t* g_stageDataBase;  // &SH_StageDataDEFAULT
    const uint32_t stageData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));  // 4012cdfc/08
    const uint32_t root = (stageData == static_cast<uint32_t>(DldSysUndefSymbol)) ? 0u : stageData;  // 4012ce10/14
    const uint32_t rec = (root != 0) ? ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                           static_cast<std::uint32_t>(static_cast<uintptr_t>(root)))
                                               ->dataAdrs +
                                           static_cast<uint32_t>(stageIndex) * 20u  // 4012ce20 / 28
                                     : 0u;                                          // 4012ce30
    return ::kernel::ps2mem::ps2ptr<const StageData>(rec)->refCount;                // 4012ce38 lhu
}

// Exact port of stagemanager_checkstageAlreadyLoaded (RETAIL GAMECORE 0x4012CE40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129400 -- a tail call of sheetMgrChkStageIndexResolve instead of reading the record's +0x12
// UPGRADED: mods -- stagemanager_checkstageAlreadyLoaded is hookable
inline uint16_t stagemanager_checkstageAlreadyLoaded(int stageIndex) {
    AOM_MOD_HOOK(stagemanager_checkstageAlreadyLoaded, stageIndex);
    return static_cast<uint16_t>(::manager::sheetMgrChkStageIndexResolve(stageIndex));  // 4012ce4c j
}

// Exact port of stagemanager_checkstageAlreadyLoadedByStageData (RETAIL GAMECORE 0x4012CF18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129448 -- the record's stage index goes to sheetMgrChkStageIndexResolve instead of reading its +0x12
// UPGRADED: mods -- stagemanager_checkstageAlreadyLoadedByStageData is hookable
inline uint16_t stagemanager_checkstageAlreadyLoadedByStageData(int stageDataPtr) {
    AOM_MOD_HOOK(stagemanager_checkstageAlreadyLoadedByStageData, stageDataPtr);
    extern uint32_t* g_stageDataBase;  // &SH_StageDataDEFAULT
    const uint32_t stageData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));  // 4012cf1c/28
    const uint32_t root = (stageData == static_cast<uint32_t>(DldSysUndefSymbol)) ? 0u : stageData;  // 4012cf30/34
    const uint32_t origin =
        (root != 0) ? ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(root))->dataAdrs
                    : 0u;                                                                          // 4012cf38/40
    const int32_t diff = static_cast<int32_t>(static_cast<uint32_t>(stageDataPtr) - origin) >> 2;  // 4012cf44/4c
    return static_cast<uint16_t>(::manager::sheetMgrChkStageIndexResolve(
        static_cast<int32_t>(static_cast<uint32_t>(diff) * 0xCCCCCCCDu)));  // 4012cf58 (delay), 4012cf54
}

// Forward declaration for externs
extern std::int32_t& stageChipCountX;  // Grid width (cells)
extern std::int32_t& stageChipCountZ;  // Grid height (cells)

// Exact port of SetSeamlessStageControlObject (PREVIEW GAMECORE 0x401212A8).
// UPGRADED: mods -- SetSeamlessStageControlObject is hookable
inline void SetSeamlessStageControlObject(uint32_t objectId) {
    AOM_MOD_HOOK(SetSeamlessStageControlObject, objectId);
    // sect 5 base 0x40208DF0 + addend 0xA1C.
    seamlessStageControlObject() = objectId;
}

// Exact port of SetSeamlessZFogDist (PREVIEW GAMECORE 0x40120D30)
// preview symbol table
// UPGRADED: mods -- SetSeamlessZFogDist is hookable
inline void SetSeamlessZFogDist(int32_t chipBase, int32_t chipCount) {
    AOM_MOD_HOOK(SetSeamlessZFogDist, chipBase, chipCount);
    int32_t* lastChipBase = &zfogLastChipBase();    // gcGlobalVar+0x7C4
    int32_t* lastChipCount = &zfogLastChipCount();  // gcGlobalVar+0x7C8

    if (*lastChipBase == chipBase && *lastChipCount == chipCount) {
        return;  // 40120d48 not taken, then 40120d58 taken
    }
    *lastChipBase = chipBase;  // 40120d64 / 40120d6c -- stored on BOTH live paths

    const float chipSize = ::stageChipSizeX();                  // gcGlobalVar+0x828
    const float nearBias = zfogNearBias();                      // gcGlobalVar+0x858
    const float n = static_cast<float>(chipBase + chipCount - 1);  // 40120d4c/70/74

    *lastChipCount = chipCount;                    // 40120dac
    zfogRampFrames() = 15;                      // 40120da8/db0

    float dist = chipSize * 0.5f;
    dist = dist + chipSize * n;
    dist = dist - nearBias;
    dist = dist / 15.0f;

    seamlessZFogDist() = dist;  // 40120dc8, sect 11 NOBITS
}

}  // namespace gamecore
