#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// NICO type _SmallAnimalData (smallanimal_data, 0x8, ref +0x0): the small animal's script data record.
struct SmallAnimalData {
    std::uint32_t dataRef;   // packed sheet reference to the animal's GexData  // guess
    float optimizeDistance;  // copied to the work's optimize.distance  // guess
};
static_assert(offsetof(SmallAnimalData, dataRef) == 0x0);
static_assert(offsetof(SmallAnimalData, optimizeDistance) == 0x4);
static_assert(sizeof(SmallAnimalData) == 0x8);

// NICO type _GexData (gex_data, 0x24, refs +0x4/+0x8/+0x10/+0x14/+0x18/+0x1C/+0x20): GexWork::setupRecord.
// The four motion-kind refs are compared with AI_GetCurMotionKind of the animal itself.
struct GexData {
    float rootScaleRatio;           // guess
    std::uint32_t motionKindRef04;  // guess
    std::uint32_t motionKindRef08;  // guess
    float surprisedArea;            // AI_SetSurprisedArea's argument  // guess
    std::uint32_t motionKindRef10;  // guess
    std::uint32_t motionKindRef14;  // guess
    std::uint32_t motionListRef;    // _AnimalMotionList  // guess
    std::uint32_t ctrlModeListRef;  // _AnimalCtrlModeList  // guess
    std::uint32_t boneListRef;      // _AnimalBoneList  // guess
};
static_assert(offsetof(GexData, rootScaleRatio) == 0x0);
static_assert(offsetof(GexData, motionKindRef04) == 0x4);
static_assert(offsetof(GexData, motionKindRef08) == 0x8);
static_assert(offsetof(GexData, surprisedArea) == 0xC);
static_assert(offsetof(GexData, motionKindRef10) == 0x10);
static_assert(offsetof(GexData, motionKindRef14) == 0x14);
static_assert(offsetof(GexData, motionListRef) == 0x18);
static_assert(offsetof(GexData, ctrlModeListRef) == 0x1C);
static_assert(offsetof(GexData, boneListRef) == 0x20);
static_assert(sizeof(GexData) == 0x24);

// NICO type _AnimalBoneList (animal_bonelist, 0x8, ref +0x0): a {node, radius} pair GexData::boneListRef lists.
struct AnimalBoneList {
    std::uint32_t nodeRef;  // packed sheet reference SCRGetCharNodePos resolves  // guess
    float radius;           // isNearSetupNode's proximity radius  // guess
};
static_assert(offsetof(AnimalBoneList, nodeRef) == 0x0);
static_assert(offsetof(AnimalBoneList, radius) == 0x4);
static_assert(sizeof(AnimalBoneList) == 0x8);

}  // namespace gamecore
