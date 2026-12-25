#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// Sizes from retail: the init at 0x401B3EB0 steps entries by 28 and nodes by 96 from +0x250; initSmallManager passes the
// two managers 0x9E0 apart; searchObjectsInRangeVU0 multiplies the type index by 52;
// getLayoutPointData steps points by 0x30.
namespace gamecore {

struct SmallAnimalType {
    std::uint8_t pad00[0xC];
    std::int32_t spawnById;  // guess
    std::int32_t poolIndex;  // guess
    std::int32_t userPathId;         // Kite_InitKitePathWork copies it to KitePathWork::userPathId  // guess
    std::uint32_t initFunc;          // guess
    std::int32_t requireInitGeometry;  // guess
    std::int32_t limitByDeadBosses;  // guess
    float scatterRadius;             // guess
    float scatterInnerScale;         // guess
    std::uint32_t impactDamageOn;    // guess
    std::int32_t loadCount;          // guess
};
static_assert(offsetof(SmallAnimalType, scatterRadius) == 0x24);
static_assert(offsetof(SmallAnimalType, scatterInnerScale) == 0x28);
static_assert(offsetof(SmallAnimalType, impactDamageOn) == 0x2C);
static_assert(offsetof(SmallAnimalType, spawnById) == 0xC);
static_assert(offsetof(SmallAnimalType, poolIndex) == 0x10);
static_assert(offsetof(SmallAnimalType, userPathId) == 0x14);
static_assert(offsetof(SmallAnimalType, initFunc) == 0x18);
static_assert(offsetof(SmallAnimalType, requireInitGeometry) == 0x1C);
static_assert(offsetof(SmallAnimalType, limitByDeadBosses) == 0x20);
static_assert(offsetof(SmallAnimalType, loadCount) == 0x30);
static_assert(sizeof(SmallAnimalType) == 0x34);

struct LayoutPoint {          // guess
    float pos[4];             // guess
    float radius;             // guess
    std::int16_t animalType;  // guess
    std::int16_t maxCount;    // guess
    std::int16_t idCount;     // guess
    std::int16_t firstId;     // guess
    std::int16_t wallAngleDeg;  // GexWallInitFunc's wall yaw in degrees  // guess
    std::uint16_t flags;  // guess
    float halfHeight;     // guess
    float loadRadius;     // guess
    std::uint8_t pad28[0x8];
};
static_assert(offsetof(LayoutPoint, pos) == 0x0);
static_assert(offsetof(LayoutPoint, radius) == 0x10);
static_assert(offsetof(LayoutPoint, wallAngleDeg) == 0x1C);
static_assert(offsetof(LayoutPoint, flags) == 0x1E);
static_assert(offsetof(LayoutPoint, halfHeight) == 0x20);
static_assert(offsetof(LayoutPoint, animalType) == 0x14);
static_assert(offsetof(LayoutPoint, maxCount) == 0x16);
static_assert(offsetof(LayoutPoint, idCount) == 0x18);
static_assert(offsetof(LayoutPoint, firstId) == 0x1A);
static_assert(offsetof(LayoutPoint, loadRadius) == 0x24);
static_assert(sizeof(LayoutPoint) == 0x30);

struct SmallManagerNode {             // guess
    std::int32_t obj;                 // guess
    std::int32_t secondPartObj;       // guess
    std::int32_t stageLoadRequested;  // guess
    std::int32_t flagId;              // guess
    std::int32_t tailsFlagSet;        // guess
    std::uint8_t pad14[0xC];
    LayoutPoint point20;
    std::int16_t area;        // guess
    std::int16_t pointIndex;  // guess
    std::int32_t locked;      // guess
    std::uint32_t next;  // guess
    std::uint8_t pad5C[0x4];
};
static_assert(offsetof(SmallManagerNode, obj) == 0x0);
static_assert(offsetof(SmallManagerNode, secondPartObj) == 0x4);
static_assert(offsetof(SmallManagerNode, stageLoadRequested) == 0x8);
static_assert(offsetof(SmallManagerNode, flagId) == 0xC);
static_assert(offsetof(SmallManagerNode, tailsFlagSet) == 0x10);
static_assert(offsetof(SmallManagerNode, point20) == 0x20);
static_assert(offsetof(SmallManagerNode, area) == 0x50);
static_assert(offsetof(SmallManagerNode, pointIndex) == 0x52);
static_assert(offsetof(SmallManagerNode, locked) == 0x54);
static_assert(offsetof(SmallManagerNode, next) == 0x58);
static_assert(sizeof(SmallManagerNode) == 0x60);

struct SmallManagerNodeList {  // guess
    std::int32_t count;        // guess
    std::uint32_t head;        // guess
    std::uint32_t tail;        // guess
};
static_assert(offsetof(SmallManagerNodeList, count) == 0x0);
static_assert(offsetof(SmallManagerNodeList, head) == 0x4);
static_assert(offsetof(SmallManagerNodeList, tail) == 0x8);
static_assert(sizeof(SmallManagerNodeList) == 0xC);

struct SmallManagerCandidate {  // guess
    std::int32_t area;        // guess
    std::int32_t pointIndex;  // guess
    float distSq;             // guess
    std::uint32_t point;      // guess
    SmallManagerNodeList list10;
};
static_assert(offsetof(SmallManagerCandidate, area) == 0x0);
static_assert(offsetof(SmallManagerCandidate, pointIndex) == 0x4);
static_assert(offsetof(SmallManagerCandidate, distSq) == 0x8);
static_assert(offsetof(SmallManagerCandidate, point) == 0xC);
static_assert(offsetof(SmallManagerCandidate, list10) == 0x10);
static_assert(sizeof(SmallManagerCandidate) == 0x1C);

struct SmallManagerCandidateList {  // guess
    std::int32_t count;  // guess
    SmallManagerCandidate entries04[10];
};
static_assert(offsetof(SmallManagerCandidateList, count) == 0x0);
static_assert(offsetof(SmallManagerCandidateList, entries04) == 0x4);
static_assert(sizeof(SmallManagerCandidateList) == 0x11C);

// An object of the group at gcGlobalVar pathObjGroup2, as searchObjectsInRangeVU0 reads it.
struct SmallManagerObjAreaInfo {  // guess
    std::uint8_t pad00[0x1C];
    std::int32_t area;  // guess
};
static_assert(offsetof(SmallManagerObjAreaInfo, area) == 0x1C);

struct SmallManagerObj {
    std::uint8_t pad00[0x38];
    ::kernel::ps2mem::Ptr32<SmallManagerObjAreaInfo>
        areaRec;  // its +0x1C is the area searchObjectsInRangeVU0 records  // guess
    std::uint8_t pad3C[0x1C];
    ::kernel::ps2mem::Ptr32<std::uint32_t> layoutPointData;  // +0 is the point count  // guess
};
static_assert(offsetof(SmallManagerObj, areaRec) == 0x38);
static_assert(offsetof(SmallManagerObj, layoutPointData) == 0x58);

struct SmallManager {
    SmallManagerCandidateList list00;
    SmallManagerCandidateList list11C;
    SmallManagerNodeList list238;
    SmallManagerNodeList list244;
    SmallManagerNode nodes250[20];
    std::int32_t nodeCount;  // guess
    std::int32_t poolIndex;  // guess
    std::int32_t lowMemory;  // guess
    std::uint8_t pad9DC[0x4];
};
static_assert(offsetof(SmallManager, list00) == 0x0);
static_assert(offsetof(SmallManager, list11C) == 0x11C);
static_assert(offsetof(SmallManager, list238) == 0x238);
static_assert(offsetof(SmallManager, list244) == 0x244);
static_assert(offsetof(SmallManager, nodes250) == 0x250);
static_assert(offsetof(SmallManager, nodeCount) == 0x9D0);
static_assert(offsetof(SmallManager, poolIndex) == 0x9D4);
static_assert(offsetof(SmallManager, lowMemory) == 0x9D8);
static_assert(sizeof(SmallManager) == 0x9E0);

}  // namespace gamecore
