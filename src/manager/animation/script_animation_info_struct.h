#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// info, the 0x2C-byte MANAGER global (retail XFF symbol, sized by its own symbol);
// SetScriptAnimationGlobalBaseInfo copies all of it.
struct ScriptAnimationGlobalBaseInfo {
    std::int32_t unused_00;        // a GAMECORE data address; copied in, never read
    std::int32_t childGroup;       // guess
    std::int32_t damageRecvGroup;  // guess
    std::int32_t activeAnimGroup;  // guess
    std::int32_t lwsOriObjGroup;   // guess
    std::int32_t lwsOriGroup;         // guess
    std::int32_t defaultThreadEntry;  // guess
    std::int32_t priority;            // guess
    std::int32_t unused_20;           // a GAMECORE data address; copied in, never read
    std::int32_t childStatusHook;  // guess
    std::int32_t kindGroupTable;   // guess
};
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, unused_00) == 0x00);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, childGroup) == 0x04);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, damageRecvGroup) == 0x08);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, activeAnimGroup) == 0x0C);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, lwsOriObjGroup) == 0x10);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, lwsOriGroup) == 0x14);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, defaultThreadEntry) == 0x18);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, priority) == 0x1C);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, unused_20) == 0x20);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, childStatusHook) == 0x24);
static_assert(offsetof(ScriptAnimationGlobalBaseInfo, kindGroupTable) == 0x28);
static_assert(sizeof(ScriptAnimationGlobalBaseInfo) == 0x2C);

}  // namespace manager

// Callers spell it ::info(): many functions have a local named info.
inline ::manager::ScriptAnimationGlobalBaseInfo* info() {
    return ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationGlobalBaseInfo>(cell::manager::info);
}
