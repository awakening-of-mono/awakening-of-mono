#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A row of the scr_func_def sheet (_SCRBaseFuncDef, 0x40; _SCRHintFuncDef has the same layout). execSCRBaseFunc and
// scrDataSystemDeleteCallBack walk the rows until func is 0 and call func with the row's arguments: the two ints,
// the two 64-bit ints, the addresses of the four refs, and the four floats.
struct SCRBaseFuncDef {
    std::uint32_t func;      // a PS2 code address
    std::int32_t intArg[2];  // guess
    float floatArg[4];       // guess
    std::uint8_t pad1C[0x4];
    std::int64_t longArg[2];  // guess
    std::uint32_t refArg[4];  // guess
};
static_assert(offsetof(SCRBaseFuncDef, func) == 0x00);
static_assert(offsetof(SCRBaseFuncDef, intArg) == 0x04);
static_assert(offsetof(SCRBaseFuncDef, floatArg) == 0x0C);
static_assert(offsetof(SCRBaseFuncDef, pad1C) == 0x1C);
static_assert(offsetof(SCRBaseFuncDef, longArg) == 0x20);
static_assert(offsetof(SCRBaseFuncDef, refArg) == 0x30);
static_assert(sizeof(SCRBaseFuncDef) == 0x40);

// A row of the hint_status sheet (_SCRHintStatus, 0x1C), one per hint; game int work 14 indexes them. updateHintWork
// counts the hint's time and shows it (hintPlayed) when showCondition holds after firstShowTime, then every
// repeatShowTime; clearCondition runs clearFunc and moves to the next row.
struct SCRHintStatus {
    std::uint32_t enableCondition;  // ref; when it resolves, its condition must hold  // guess
    std::uint32_t showCondition;    // ref  // guess
    float firstShowTime;            // guess
    float repeatShowTime;           // guess
    std::uint32_t clearCondition;   // ref  // guess
    std::uint32_t clearFunc;        // ref to a _SCRHintFuncDef row  // guess
    std::uint8_t pad18[0x4];
};
static_assert(offsetof(SCRHintStatus, enableCondition) == 0x00);
static_assert(offsetof(SCRHintStatus, showCondition) == 0x04);
static_assert(offsetof(SCRHintStatus, firstShowTime) == 0x08);
static_assert(offsetof(SCRHintStatus, repeatShowTime) == 0x0C);
static_assert(offsetof(SCRHintStatus, clearCondition) == 0x10);
static_assert(offsetof(SCRHintStatus, clearFunc) == 0x14);
static_assert(sizeof(SCRHintStatus) == 0x1C);

}  // namespace gamecore
