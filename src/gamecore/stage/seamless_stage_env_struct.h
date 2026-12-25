#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

struct SeamlessStageEnv {
    std::int32_t isSeamlessStage;
    std::int32_t pauseSeamlessStageManager;
    std::uint32_t stageChipParam;  // stageChipNum cells of 0x18 bytes
    std::uint32_t sheetMgr;
    std::uint32_t stageDesc;      // guess
    std::uint32_t rectElemArray;  // guess
    std::uint32_t rectElemCount;  // guess
    std::uint32_t cellElemArray;  // guess
    std::uint32_t cellElemCount;  // guess
    std::uint32_t controlObject;
    std::int32_t stageOriginCellX;  // guess
    std::int32_t stageOriginCellZ;  // guess
    std::int32_t stageAreaCountX;   // guess
    std::int32_t stageAreaCountZ;   // guess
    std::int32_t stageAreaCellsX;   // guess
    std::int32_t stageAreaCellsZ;   // guess
    float stageChipSizeX;           // guess
    float stageChipSizeZ;           // guess
    std::int32_t chipGridWidth;     // guess
    std::int32_t chipGridHeight;    // guess
    float stageOriginWorldX;        // guess
    float stageOriginWorldZ;        // guess
    std::int32_t stageChipNum;
    std::uint8_t pad5c[0x90 - 0x5C];  // cells with their own readers (zfog, the 0x40209854 group)
    std::int32_t objCount;            // guess
    std::uint32_t objListHead;        // guess
};

static_assert(sizeof(SeamlessStageEnv) == 0x98, "PS2 work block through +0x94");
static_assert(offsetof(SeamlessStageEnv, isSeamlessStage) == 0x00);
static_assert(offsetof(SeamlessStageEnv, pauseSeamlessStageManager) == 0x04);
static_assert(offsetof(SeamlessStageEnv, stageChipParam) == 0x08);
static_assert(offsetof(SeamlessStageEnv, sheetMgr) == 0x0C);
static_assert(offsetof(SeamlessStageEnv, stageDesc) == 0x10);
static_assert(offsetof(SeamlessStageEnv, rectElemArray) == 0x14);
static_assert(offsetof(SeamlessStageEnv, rectElemCount) == 0x18);
static_assert(offsetof(SeamlessStageEnv, cellElemArray) == 0x1C);
static_assert(offsetof(SeamlessStageEnv, cellElemCount) == 0x20);
static_assert(offsetof(SeamlessStageEnv, controlObject) == 0x24);
static_assert(offsetof(SeamlessStageEnv, stageOriginCellX) == 0x28);
static_assert(offsetof(SeamlessStageEnv, stageOriginCellZ) == 0x2C);
static_assert(offsetof(SeamlessStageEnv, stageAreaCountX) == 0x30);
static_assert(offsetof(SeamlessStageEnv, stageAreaCountZ) == 0x34);
static_assert(offsetof(SeamlessStageEnv, stageAreaCellsX) == 0x38);
static_assert(offsetof(SeamlessStageEnv, stageAreaCellsZ) == 0x3C);
static_assert(offsetof(SeamlessStageEnv, stageChipSizeX) == 0x40);
static_assert(offsetof(SeamlessStageEnv, stageChipSizeZ) == 0x44);
static_assert(offsetof(SeamlessStageEnv, chipGridWidth) == 0x48);
static_assert(offsetof(SeamlessStageEnv, chipGridHeight) == 0x4C);
static_assert(offsetof(SeamlessStageEnv, stageOriginWorldX) == 0x50);
static_assert(offsetof(SeamlessStageEnv, stageOriginWorldZ) == 0x54);
static_assert(offsetof(SeamlessStageEnv, stageChipNum) == 0x58);
static_assert(offsetof(SeamlessStageEnv, pad5c) == 0x5C);
static_assert(offsetof(SeamlessStageEnv, objCount) == 0x90);
static_assert(offsetof(SeamlessStageEnv, objListHead) == 0x94);

// A state word's bits 0..3 are the slot's stat (getStageStatByChipNo; 7 stands for no cell), the bits above the
// value EntrySeamlessStageObject stores there.
inline constexpr std::int32_t kStageChipStatMask = 0xF;
inline constexpr int kStageChipStatHiShift = 4;

// One cell of SeamlessStageEnv::stageChipParam (stride 0x18): two object slots, their state words, and the area node.
struct SeamlessStageChip {
    std::uint32_t objEntry[2];  // guess
    std::int32_t objState[2];   // guess
    std::int32_t areaGroup;     // guess
    std::int32_t seesOutside;   // guess
};
static_assert(offsetof(SeamlessStageChip, objEntry) == 0x0);
static_assert(offsetof(SeamlessStageChip, objState) == 0x8);
static_assert(offsetof(SeamlessStageChip, areaGroup) == 0x10);
static_assert(offsetof(SeamlessStageChip, seesOutside) == 0x14);
static_assert(sizeof(SeamlessStageChip) == 0x18);

// The stage definition InitSeamlessStageLoad reads through its argument's +0x10; it copies the grid into the env.
struct SeamlessStageDesc {
    std::int32_t unused_00;    // loaded, never read
    std::int32_t originCellX;  // guess
    std::int32_t originCellZ;  // guess
    std::int32_t areaCountX;   // guess
    std::int32_t areaCountZ;   // guess
    float originCellSizeX;     // guess
    float originCellSizeZ;     // guess
    std::int32_t areaCellsX;   // guess
    std::int32_t areaCellsZ;   // guess
    float chipSizeX;           // guess
    float chipSizeZ;           // guess
    std::uint8_t pad2C[0x18];
    ::kernel::ps2mem::BackRef<void> rectElemsRef;  // guess
    ::kernel::ps2mem::BackRef<void> cellElemsRef;  // guess
};
static_assert(offsetof(SeamlessStageDesc, originCellX) == 0x4);
static_assert(offsetof(SeamlessStageDesc, originCellZ) == 0x8);
static_assert(offsetof(SeamlessStageDesc, areaCountX) == 0xC);
static_assert(offsetof(SeamlessStageDesc, areaCountZ) == 0x10);
static_assert(offsetof(SeamlessStageDesc, originCellSizeX) == 0x14);
static_assert(offsetof(SeamlessStageDesc, originCellSizeZ) == 0x18);
static_assert(offsetof(SeamlessStageDesc, areaCellsX) == 0x1C);
static_assert(offsetof(SeamlessStageDesc, areaCellsZ) == 0x20);
static_assert(offsetof(SeamlessStageDesc, chipSizeX) == 0x24);
static_assert(offsetof(SeamlessStageDesc, chipSizeZ) == 0x28);
static_assert(offsetof(SeamlessStageDesc, rectElemsRef) == 0x44);
static_assert(offsetof(SeamlessStageDesc, cellElemsRef) == 0x48);

struct SeamlessStageDescHolder {
    std::uint8_t pad00[0x10];
    ::kernel::ps2mem::Ptr32<SeamlessStageDesc> stageDesc;  // guess
};
static_assert(offsetof(SeamlessStageDescHolder, stageDesc) == 0x10);

// The two element arrays allocSeamlessStageNodes walks (stride 0x14 each).
struct SeamlessStageRectGroup {  // guess
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> rectsRef;  // guess
    std::uint32_t tileType;                    // guess
    std::uint32_t highModelDispDist;           // copied to LoadAreaGroupData::highModelDispDist; guess
    std::uint32_t middleModelDispDist;         // copied to LoadAreaGroupData::middleModelDispDist; guess
};
static_assert(offsetof(SeamlessStageRectGroup, rectsRef) == 0x4);
static_assert(offsetof(SeamlessStageRectGroup, tileType) == 0x8);
static_assert(offsetof(SeamlessStageRectGroup, highModelDispDist) == 0xC);
static_assert(offsetof(SeamlessStageRectGroup, middleModelDispDist) == 0x10);
static_assert(sizeof(SeamlessStageRectGroup) == 0x14);

struct SeamlessStageCellGroup {               // guess
    std::int32_t cellX;                       // guess
    std::int32_t cellZ;                       // guess
    std::int32_t highModelDispDist;           // copied to LoadAreaGroupData::highModelDispDist; guess
    std::int32_t middleModelDispDist;         // copied to LoadAreaGroupData::middleModelDispDist; guess
    ::kernel::ps2mem::BackRef<void> runsRef;  // guess
};
static_assert(offsetof(SeamlessStageCellGroup, cellX) == 0x0);
static_assert(offsetof(SeamlessStageCellGroup, cellZ) == 0x4);
static_assert(offsetof(SeamlessStageCellGroup, highModelDispDist) == 0x8);
static_assert(offsetof(SeamlessStageCellGroup, middleModelDispDist) == 0xC);
static_assert(offsetof(SeamlessStageCellGroup, runsRef) == 0x10);
static_assert(sizeof(SeamlessStageCellGroup) == 0x14);

// The sub-arrays those elements point at (source strides 0x18 and 0xC) and the node arrays built from them.
struct SeamlessStageRectSource {  // guess
    std::uint8_t pad00[0x4];
    std::uint16_t cellX;  // guess
    std::uint8_t pad06[0x2];
    std::uint16_t cellZ;  // guess
    std::uint8_t pad0A[0x2];
    std::uint16_t width;  // guess
    std::uint8_t pad0E[0x2];
    std::uint16_t depth;  // guess
    std::uint8_t pad12[0x2];
    std::uint32_t seesOutside;  // guess
};
static_assert(offsetof(SeamlessStageRectSource, cellX) == 0x4);
static_assert(offsetof(SeamlessStageRectSource, cellZ) == 0x8);
static_assert(offsetof(SeamlessStageRectSource, width) == 0xC);
static_assert(offsetof(SeamlessStageRectSource, depth) == 0x10);
static_assert(offsetof(SeamlessStageRectSource, seesOutside) == 0x14);
static_assert(sizeof(SeamlessStageRectSource) == 0x18);

struct SeamlessStageRectNode {  // guess
    std::uint16_t cellX;        // guess
    std::int16_t cellZ;         // guess
    std::uint16_t width;        // guess
    std::int16_t depth;         // guess
    std::uint32_t seesOutside;  // guess
};
static_assert(offsetof(SeamlessStageRectNode, cellZ) == 0x2);
static_assert(offsetof(SeamlessStageRectNode, width) == 0x4);
static_assert(offsetof(SeamlessStageRectNode, depth) == 0x6);
static_assert(offsetof(SeamlessStageRectNode, seesOutside) == 0x8);
static_assert(sizeof(SeamlessStageRectNode) == 0xC);

struct SeamlessStageCellSource {  // guess
    std::uint16_t cellX;          // guess
    std::uint8_t pad02[0x2];
    std::uint16_t cellZ;  // guess
    std::uint8_t pad06[0x2];
    std::uint16_t width;  // guess
    std::uint8_t pad0A[0x2];
};
static_assert(offsetof(SeamlessStageCellSource, cellZ) == 0x4);
static_assert(offsetof(SeamlessStageCellSource, width) == 0x8);
static_assert(sizeof(SeamlessStageCellSource) == 0xC);

struct SeamlessStageCellNode {  // guess
    std::uint16_t cellX;        // guess
    std::uint16_t cellZ;        // guess
    std::uint16_t width;        // guess
    std::uint8_t pad06[0x2];
};
static_assert(offsetof(SeamlessStageCellNode, cellZ) == 0x2);
static_assert(offsetof(SeamlessStageCellNode, width) == 0x4);
static_assert(sizeof(SeamlessStageCellNode) == 0x8);

}  // namespace gamecore

inline ::gamecore::SeamlessStageEnv* seamlessStageEnv() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::SeamlessStageEnv>(cell::gamecore::seamlessStageEnv);
}
