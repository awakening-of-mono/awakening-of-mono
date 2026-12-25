#pragma once

#include <cstddef>
#include <cstdint>
#include "scr_intr_def_struct.h"  // script_intr.h is included inside namespace manager

namespace manager {

// The child-thread context scriptIntrEntryChildThread links into an interrupt's group (its address is the link
// param); scriptIntrSignal reads +0x04/+0x08/+0x10 back for createScriptObj. The time-attack table holds 14 of them
// 0x18 apart (st_menupause forms each address).
struct ScriptIntrContext {
    std::int32_t
        linkTag;  // 0xA5A5A5A4 in all 14 time-attack contexts; scriptIntrAllDeleteSubThread's predicate matches it  // guess
    std::int32_t threadEntry;  // guess
    std::int32_t argument;     // guess
    std::int32_t unused_0C;    // zero in all 14 contexts, never read
    std::int32_t parentObj;  // guess
    std::int32_t unused_14;  // zero in all 14 contexts, never read
};

static_assert(offsetof(ScriptIntrContext, threadEntry) == 0x04);
static_assert(offsetof(ScriptIntrContext, argument) == 0x08);
static_assert(offsetof(ScriptIntrContext, parentObj) == 0x10);
static_assert(sizeof(ScriptIntrContext) == 0x18);

}  // namespace manager
