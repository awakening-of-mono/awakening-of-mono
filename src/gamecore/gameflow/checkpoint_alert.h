#pragma once

#include "../../kernel/math/vec.h"
#include "../boss/boss.h"
#include "../gamestat/game_flags.h"
#include "../ios/isys_accessors.h"
#include "../boot/game_object_status_struct.h"  // CheckpointObjectType

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace gamecore {

// The block backStageCheckPointSave / Load copy from checkpointSaveData (0x240 loop + 0xC tail):
// the standard record, backStageGobjRecordAlt (+0x24) and backStageBossSaveArea (+0x48).
constexpr size_t CHECKPOINT_DATA_SIZE = 0x24C;

struct CheckpointSaveData {
    uint32_t objectId;  // +0x00
    float positionX;    // +0x04
    float positionY;    // +0x08
    float positionZ;    // +0x0c
    float rotationX;    // +0x10
    float rotationY;    // +0x14
    float rotationZ;    // +0x18
    uint8_t pad1C[0x8];
};
static_assert(sizeof(CheckpointSaveData) == 0x24, "backStageInit resets the next record at +0x24");
static_assert(offsetof(CheckpointSaveData, objectId) == 0x0);
static_assert(offsetof(CheckpointSaveData, positionX) == 0x4);
static_assert(offsetof(CheckpointSaveData, rotationZ) == 0x18);

inline CheckpointSaveData* checkpointSaveData() {
    return ::kernel::ps2mem::ps2ptr<CheckpointSaveData>(cell::gamecore::checkpointSaveData);
}

// Global unknown value at 0x00032f94 (used for null checks in object traversal)
extern int32_t g_nullSentinel;

// Forward declarations for KERNEL functions
// Note: C++ linkage — these are overloads of GetLayoutClass/GetEulerYXZFromQuaternion
// consistent with their canonical declarations.
extern void GetEulerYXZFromQuaternion(float* outEuler, const float* quat);

// Forward declarations for checkpoint_alert dependencies
extern void scrRun();
extern std::int32_t _gameFlagChk(uint32_t flagId);
extern void _gameFlagSet(int bit_index);
inline void spritedisplay(uint64_t spriteObj, int64_t show);  // ui/sprite_display.h
extern int32_t nico_returnPlayerRidingFlag(void* scriptObj);

}  // namespace gamecore

#include "../stage/back_stage.h"
// === end transitional wrapper ===
