#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// CharacterClass::workModules[1] when word10FC[1] is CharIkTypeDef_PINATTACKIK: indexed by the bone with `<< 6`.
// SCRSetCharacterObjPinAttackIKTargetInfo fills +0x20..+0x3C; spatialTargetTransform consumes them.
struct PinAttackIkWorkNode {  // guess
    float footPos[4];         // guess
    float footVel[4];         // guess
    float targetPos[4];       // guess
    std::int32_t judgeVolumeId;    // the target's back-ref index; < 0 (0xFFFFFFFF) for none  // guess
    float blendTime;               // guess
    float blendTimer;              // guess
    std::int32_t clipToCollision;  // guess
};
static_assert(offsetof(PinAttackIkWorkNode, footPos) == 0x00);
static_assert(offsetof(PinAttackIkWorkNode, footVel) == 0x10);
static_assert(offsetof(PinAttackIkWorkNode, targetPos) == 0x20);
static_assert(offsetof(PinAttackIkWorkNode, judgeVolumeId) == 0x30);
static_assert(offsetof(PinAttackIkWorkNode, blendTime) == 0x34);
static_assert(offsetof(PinAttackIkWorkNode, blendTimer) == 0x38);
static_assert(offsetof(PinAttackIkWorkNode, clipToCollision) == 0x3C);
static_assert(sizeof(PinAttackIkWorkNode) == 0x40);

}  // namespace gamecore
