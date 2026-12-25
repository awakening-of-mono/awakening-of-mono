#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One row of a condition list execCondition walks: rows are 0x50 apart (addiu s0,s0,80) and the list ends at the
// first row whose conditionFunc is 0. listMode is read on the first row only (1: every row must match, 2: any).
// The int/float/long args go to conditionFunc in registers; argCell0..2 only have their addresses passed on.
struct SCRConditionDef {
    std::int32_t listMode;        // guess
    std::int32_t expectedResult;  // guess
    std::uint32_t conditionFunc;  // guess
    std::int32_t intArg0;         // guess
    std::int32_t intArg1;         // guess
    std::int32_t intArg2;         // guess
    float floatArg0;              // guess
    float floatArg1;              // guess
    float floatArg2;              // guess
    std::uint8_t pad24[0x4];
    std::int64_t longArg0;   // guess
    std::int64_t longArg1;   // guess
    std::int64_t longArg2;   // guess
    std::uint32_t argCell0;  // guess
    std::uint32_t argCell1;  // guess
    std::uint32_t argCell2;  // guess
    std::uint8_t pad4C[0x4];
};
static_assert(offsetof(SCRConditionDef, listMode) == 0x00);
static_assert(offsetof(SCRConditionDef, expectedResult) == 0x04);
static_assert(offsetof(SCRConditionDef, conditionFunc) == 0x08);
static_assert(offsetof(SCRConditionDef, intArg0) == 0x0C);
static_assert(offsetof(SCRConditionDef, intArg1) == 0x10);
static_assert(offsetof(SCRConditionDef, intArg2) == 0x14);
static_assert(offsetof(SCRConditionDef, floatArg0) == 0x18);
static_assert(offsetof(SCRConditionDef, floatArg1) == 0x1C);
static_assert(offsetof(SCRConditionDef, floatArg2) == 0x20);
static_assert(offsetof(SCRConditionDef, longArg0) == 0x28);
static_assert(offsetof(SCRConditionDef, longArg1) == 0x30);
static_assert(offsetof(SCRConditionDef, longArg2) == 0x38);
static_assert(offsetof(SCRConditionDef, argCell0) == 0x40);
static_assert(offsetof(SCRConditionDef, argCell1) == 0x44);
static_assert(offsetof(SCRConditionDef, argCell2) == 0x48);
static_assert(sizeof(SCRConditionDef) == 0x50);

}  // namespace gamecore
