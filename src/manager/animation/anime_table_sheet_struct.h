#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// A row of the eff-def sheet (_EffKind), the effect node the anime table kicks. rotY/rotX/rotZ are degrees, folded
// about the Y, X and Z axes in that order.
struct EffKind {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> childRef;      // guess
    ::kernel::ps2mem::BackRef<void> focusRef;      // guess
    float pos[3];                                  // guess
    float rotY;                                    // guess
    float rotX;                                    // guess
    float rotZ;                                    // guess
    std::int32_t globalRot;                        // guess
    ::kernel::ps2mem::BackRef<void> conditionRef;  // guess
    std::uint8_t pad2C[0x4];
};
static_assert(offsetof(EffKind, pad00) == 0x0);
static_assert(offsetof(EffKind, childRef) == 0x4);
static_assert(offsetof(EffKind, focusRef) == 0x8);
static_assert(offsetof(EffKind, pos) == 0xC);
static_assert(offsetof(EffKind, rotY) == 0x18);
static_assert(offsetof(EffKind, rotX) == 0x1C);
static_assert(offsetof(EffKind, rotZ) == 0x20);
static_assert(offsetof(EffKind, globalRot) == 0x24);
static_assert(offsetof(EffKind, conditionRef) == 0x28);
static_assert(offsetof(EffKind, pad2C) == 0x2C);
static_assert(sizeof(EffKind) == 0x30);

// A row of the shocklist sheet (_ShockList): one pad vibration request. With flags bit 0 the strength falls off
// between innerRadius and outerRadius from the camera. The ref at 0 has no reader.
struct ShockList {
    std::uint8_t pad00[0x4];
    std::int16_t shockId;  // guess
    std::uint16_t flags;   // guess
    float innerRadius;     // guess
    float outerRadius;     // guess
};
static_assert(offsetof(ShockList, pad00) == 0x0);
static_assert(offsetof(ShockList, shockId) == 0x4);
static_assert(offsetof(ShockList, flags) == 0x6);
static_assert(offsetof(ShockList, innerRadius) == 0x8);
static_assert(offsetof(ShockList, outerRadius) == 0xC);
static_assert(sizeof(ShockList) == 0x10);

// A row of the se-random-def sheet (_RandomSE): one weighted choice of a random SE list, which runs until a row with
// an empty childRef. weight is a percentage; a negative weight shares what the others leave of 100.
struct RandomSE {
    ::kernel::ps2mem::BackRef<void> childRef;  // guess
    float weight;                              // guess
};
static_assert(offsetof(RandomSE, childRef) == 0x0);
static_assert(offsetof(RandomSE, weight) == 0x4);
static_assert(sizeof(RandomSE) == 0x8);

// A row of the eff-random-def sheet (_RandomEffKind): RandomSE's layout and weighting, for effect nodes.
struct RandomEffKind {
    ::kernel::ps2mem::BackRef<void> childRef;  // guess
    float weight;                              // guess
};
static_assert(offsetof(RandomEffKind, childRef) == 0x0);
static_assert(offsetof(RandomEffKind, weight) == 0x4);
static_assert(sizeof(RandomEffKind) == 0x8);

// A row of the se-condition-def sheet (_SECondKind): the walk kicks childRef of the first row whose conditionRef holds
// (a _ControlDef or a script condition, or ControlDef_ELSE_ALWAYS), up to a row with an empty conditionRef.
struct SECondKind {
    ::kernel::ps2mem::BackRef<void> conditionRef;  // guess
    ::kernel::ps2mem::BackRef<void> childRef;      // guess
};
static_assert(offsetof(SECondKind, conditionRef) == 0x0);
static_assert(offsetof(SECondKind, childRef) == 0x4);
static_assert(sizeof(SECondKind) == 0x8);

// A row of the eff-condition-def sheet (_EffCondKind): SECondKind's layout, for effect nodes.
struct EffCondKind {
    ::kernel::ps2mem::BackRef<void> conditionRef;  // guess
    ::kernel::ps2mem::BackRef<void> childRef;      // guess
};
static_assert(offsetof(EffCondKind, conditionRef) == 0x0);
static_assert(offsetof(EffCondKind, childRef) == 0x4);
static_assert(sizeof(EffCondKind) == 0x8);

}  // namespace manager
