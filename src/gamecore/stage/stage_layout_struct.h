#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// A stage layout element: initlayout and processStructArrayWithDependencies step the table by 0x4C, and
// backStageGobjLoad fills a copy of the same shape. searchObjectsInRangeVU0 reads the small-animal part tables
// as the same record.
namespace gamecore {

struct StageLayout {
    std::uint32_t loadEnable;                          // guess
    ::kernel::ps2mem::BackRef<void> gameObjectRef;     // guess
    std::uint32_t useCameraTarget;                     // guess
    ::kernel::ps2mem::BackRef<void> dependencyRef;     // guess
    std::uint32_t parentAttachRef;                     // guess
    std::uint32_t initialMotionStartTime;              // guess
    float posX;                                        // guess
    float posY;                                        // guess
    float posZ;                                        // guess
    float rotXDeg;                                     // guess
    float rotYDeg;                                     // guess
    float rotZDeg;                                     // guess
    float scaleX;                                      // guess
    float scaleY;                                      // guess
    float scaleZ;                                      // guess
    ::kernel::ps2mem::BackRef<void> focusSkeletonRef;  // guess
    float cameraEyeDistance;                           // guess
    std::uint32_t unused_44;                           // only feeds LayoutObjInitDef::unused_1C
    std::uint32_t loadedObj;                           // guess
};
static_assert(offsetof(StageLayout, loadEnable) == 0x0);
static_assert(offsetof(StageLayout, gameObjectRef) == 0x4);
static_assert(offsetof(StageLayout, useCameraTarget) == 0x8);
static_assert(offsetof(StageLayout, dependencyRef) == 0xC);
static_assert(offsetof(StageLayout, parentAttachRef) == 0x10);
static_assert(offsetof(StageLayout, initialMotionStartTime) == 0x14);
static_assert(offsetof(StageLayout, posX) == 0x18);
static_assert(offsetof(StageLayout, posY) == 0x1C);
static_assert(offsetof(StageLayout, posZ) == 0x20);
static_assert(offsetof(StageLayout, rotXDeg) == 0x24);
static_assert(offsetof(StageLayout, rotYDeg) == 0x28);
static_assert(offsetof(StageLayout, rotZDeg) == 0x2C);
static_assert(offsetof(StageLayout, scaleX) == 0x30);
static_assert(offsetof(StageLayout, scaleY) == 0x34);
static_assert(offsetof(StageLayout, scaleZ) == 0x38);
static_assert(offsetof(StageLayout, focusSkeletonRef) == 0x3C);
static_assert(offsetof(StageLayout, cameraEyeDistance) == 0x40);
static_assert(offsetof(StageLayout, unused_44) == 0x44);
static_assert(offsetof(StageLayout, loadedObj) == 0x48);
static_assert(sizeof(StageLayout) == 0x4C);

// A record of a _GameObject sheet: a layout entry's +0x04 reference resolves to one, and initlayout's
// teardown steps the sheet by 0x14.
struct GameObject {
    std::uint8_t pad00[0x8];
    std::uint32_t loadedObj;  // guess
    std::int16_t treeId;      // guess
    std::uint16_t
        checkpointKey;  // backStageGobjSave stores it in the checkpoint record, backStageGobjLoad matches it  // guess
    ::kernel::ps2mem::BackRef<void> gobjStatRef;  // guess
};
static_assert(offsetof(GameObject, loadedObj) == 0x8);
static_assert(offsetof(GameObject, treeId) == 0xC);
static_assert(offsetof(GameObject, gobjStatRef) == 0x10);
static_assert(sizeof(GameObject) == 0x14);

}  // namespace gamecore
