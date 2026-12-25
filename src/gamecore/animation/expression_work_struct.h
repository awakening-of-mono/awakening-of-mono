#pragma once

#include <cstddef>
#include <cstdint>
#include "../game_util/status_manager.h"

// init_expression clears thirty 0x38 records from +0xA0, which ends at PlayerWork::expression5E0's 0x730.
namespace gamecore {

struct ExpressionNode {
    std::uint32_t node;  // guess
    float heading;       // guess
    float pitch;         // guess
    float bank;          // guess
    std::uint8_t interpValue10[0xC];
    std::uint8_t interpValue1C[0xC];
    std::uint8_t interpValue28[0xC];
    std::int32_t convMode;  // guess
};
static_assert(offsetof(ExpressionNode, node) == 0x00);
static_assert(offsetof(ExpressionNode, heading) == 0x04);
static_assert(offsetof(ExpressionNode, pitch) == 0x08);
static_assert(offsetof(ExpressionNode, bank) == 0x0C);
static_assert(offsetof(ExpressionNode, interpValue10) == 0x10);
static_assert(offsetof(ExpressionNode, interpValue1C) == 0x1C);
static_assert(offsetof(ExpressionNode, interpValue28) == 0x28);
static_assert(offsetof(ExpressionNode, convMode) == 0x34);
static_assert(sizeof(ExpressionNode) == 0x38);

struct ExpressionWork {
    std::uint32_t obj;  // guess
    StatusManager status04;
    std::uint8_t interpRatio14[0x20];
    std::int32_t unused_34;  // only zeroed
    float rootHeading;  // guess
    float rootPitch;    // guess
    float rootBank;     // guess
    std::uint8_t interpValue44[0xC];
    std::uint8_t interpValue50[0xC];
    std::uint8_t interpValue5C[0xC];
    std::int32_t unused_68;  // only zeroed
    float rootX;  // guess
    float rootY;  // guess
    float rootZ;  // guess
    std::uint8_t interpValue78[0xC];
    std::uint8_t interpValue84[0xC];
    std::uint8_t interpValue90[0xC];
    std::int32_t nodeCount;  // guess
    ExpressionNode nodeA0[30];
};
static_assert(offsetof(ExpressionWork, obj) == 0x00);
static_assert(offsetof(ExpressionWork, status04) == 0x04);
static_assert(offsetof(ExpressionWork, interpRatio14) == 0x14);
static_assert(offsetof(ExpressionWork, unused_34) == 0x34);
static_assert(offsetof(ExpressionWork, rootHeading) == 0x38);
static_assert(offsetof(ExpressionWork, rootPitch) == 0x3C);
static_assert(offsetof(ExpressionWork, rootBank) == 0x40);
static_assert(offsetof(ExpressionWork, interpValue44) == 0x44);
static_assert(offsetof(ExpressionWork, interpValue50) == 0x50);
static_assert(offsetof(ExpressionWork, interpValue5C) == 0x5C);
static_assert(offsetof(ExpressionWork, unused_68) == 0x68);
static_assert(offsetof(ExpressionWork, rootX) == 0x6C);
static_assert(offsetof(ExpressionWork, rootY) == 0x70);
static_assert(offsetof(ExpressionWork, rootZ) == 0x74);
static_assert(offsetof(ExpressionWork, interpValue78) == 0x78);
static_assert(offsetof(ExpressionWork, interpValue84) == 0x84);
static_assert(offsetof(ExpressionWork, interpValue90) == 0x90);
static_assert(offsetof(ExpressionWork, nodeCount) == 0x9C);
static_assert(offsetof(ExpressionWork, nodeA0) == 0xA0);
static_assert(sizeof(ExpressionWork) == 0x730);

// add_element_expression_change appends up to five 0x18 records after the count word.
struct ExpressionChangeElement {
    std::int32_t expressionType;  // guess
    float baseYaw;                // guess
    float posDeltaLimit;          // guess
    std::int32_t posMotion;       // guess
    float negDeltaLimit;          // guess
    std::int32_t negMotion;       // guess
};
static_assert(offsetof(ExpressionChangeElement, expressionType) == 0x00);
static_assert(offsetof(ExpressionChangeElement, baseYaw) == 0x04);
static_assert(offsetof(ExpressionChangeElement, posDeltaLimit) == 0x08);
static_assert(offsetof(ExpressionChangeElement, posMotion) == 0x0C);
static_assert(offsetof(ExpressionChangeElement, negDeltaLimit) == 0x10);
static_assert(offsetof(ExpressionChangeElement, negMotion) == 0x14);
static_assert(sizeof(ExpressionChangeElement) == 0x18);

struct ExpressionChangeWork {
    std::int32_t count;  // guess
    ExpressionChangeElement elements04[5];
};
static_assert(offsetof(ExpressionChangeWork, count) == 0x00);
static_assert(offsetof(ExpressionChangeWork, elements04) == 0x04);
static_assert(sizeof(ExpressionChangeWork) == 0x7C);

}  // namespace gamecore
