#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// SCRAttackData::triggerType: the SCRDataCtrlWork word get_scrdata_ctrl_field_by_type returns for it.
enum SCRAttackTriggerType : std::int32_t {
    kAttackTriggerAlways = 0,
    kAttackTriggerPlayerInSight = 1,  // playerInSight
    kAttackTriggerInstantSight = 2,   // this frame's perception sightFlags
};

// One entry of the table at SCRDataCtrlWork::attackTable, stride 0x54 (`addiu s1,s1,84` at 0x40214E34).
struct SCRAttackData {  // NICO.DAT sheet type _SCRAttackData
    std::uint8_t pad00[0xC];
    ::kernel::ps2mem::BackRef<void> objList;                  // guess
    std::uint32_t fallbackFlag;                               // guess
    float reselectTime;                                       // guess
    std::int32_t triggerType;                                 // guess
    ::kernel::ps2mem::BackRef<void> condition;                // guess
    ::kernel::ps2mem::BackRef<void> firstPassJudgeVolume;     // guess
    ::kernel::ps2mem::BackRef<void> defaultJudgeVolume;       // guess
    ::kernel::ps2mem::BackRef<void> altJudgeVolume;           // guess
    ::kernel::ps2mem::BackRef<void> altJudgeVolumeCondition;  // guess
    ::kernel::ps2mem::BackRef<void> judgeVolumeGroup;         // guess
    ::kernel::ps2mem::BackRef<void> scriptCtrlStatusA;        // guess
    ::kernel::ps2mem::BackRef<void> scriptCtrlStatusB;        // guess
    ::kernel::ps2mem::BackRef<void> shiftCallbackMotion;      // guess
    ::kernel::ps2mem::BackRef<void> pinAttackIkTarget;        // guess
    ::kernel::ps2mem::BackRef<void> pinAttackJudgeVolume;     // guess
    std::uint32_t pinAttackIkParam;                           // guess
    float attackCooldown;                                     // guess
    std::uint32_t waitWayFinish;                              // guess
};
static_assert(offsetof(SCRAttackData, objList) == 0x0C);
static_assert(offsetof(SCRAttackData, fallbackFlag) == 0x10);
static_assert(offsetof(SCRAttackData, reselectTime) == 0x14);
static_assert(offsetof(SCRAttackData, triggerType) == 0x18);
static_assert(offsetof(SCRAttackData, condition) == 0x1C);
static_assert(offsetof(SCRAttackData, firstPassJudgeVolume) == 0x20);
static_assert(offsetof(SCRAttackData, defaultJudgeVolume) == 0x24);
static_assert(offsetof(SCRAttackData, altJudgeVolume) == 0x28);
static_assert(offsetof(SCRAttackData, altJudgeVolumeCondition) == 0x2C);
static_assert(offsetof(SCRAttackData, judgeVolumeGroup) == 0x30);
static_assert(offsetof(SCRAttackData, scriptCtrlStatusA) == 0x34);
static_assert(offsetof(SCRAttackData, scriptCtrlStatusB) == 0x38);
static_assert(offsetof(SCRAttackData, shiftCallbackMotion) == 0x3C);
static_assert(offsetof(SCRAttackData, pinAttackIkTarget) == 0x40);
static_assert(offsetof(SCRAttackData, pinAttackJudgeVolume) == 0x44);
static_assert(offsetof(SCRAttackData, pinAttackIkParam) == 0x48);
static_assert(offsetof(SCRAttackData, attackCooldown) == 0x4C);
static_assert(offsetof(SCRAttackData, waitWayFinish) == 0x50);
static_assert(sizeof(SCRAttackData) == 0x54);

// The record at SCRDataCtrlWork::attackEntry. Only the two words maybe_select_scrdata_ctrl_ref reads.
struct SCRDataCtrlAttackSelect {  // guess
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> attackTableRef;  // guess
    float selectChancePercent;                       // guess
};
static_assert(offsetof(SCRDataCtrlAttackSelect, attackTableRef) == 0x4);
static_assert(offsetof(SCRDataCtrlAttackSelect, selectChancePercent) == 0x8);

}  // namespace gamecore
