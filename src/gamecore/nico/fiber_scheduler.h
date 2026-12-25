#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/memory/ps2_memory.h"

// scrRunExecYieldDispatcher is defined `inline` at GLOBAL scope in player/player_movement.h,
// which lands later in this TU; the call in scrRunM below needs it declared here.
inline void scrRunExecYieldDispatcher(std::int32_t obj);

namespace nico {

// Exact port of scrRunM (PREVIEW GAMECORE 0x40187220):
inline void scrRunM(int count) {
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    for (int i = 0; i < count; i++) {
        ::scrRunExecYieldDispatcher(obj);
    }
}

// Exact port of _gcCreateChildScriptObj (PREVIEW GAMECORE 0x4010B790):
inline int gcCreateChildScriptObj(void (*entry)(void*), void* parent, int pool, int stackSize, int extraSize,
                                  int priority, void* /*ignoredCtx*/, void* parentThread) {
    auto& t = ::kernel::platform::getKernelPlatform().threading;
    if (reinterpret_cast<std::uintptr_t>(entry) >= 0x100000000ULL)
        t.spawnHostEntry = reinterpret_cast<void*>(entry);
    const std::int32_t parentWord =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(parent)));
    const std::int32_t obj = ::manager::createScriptObj(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(reinterpret_cast<void*>(entry)))),  // a0 = entry
        parentWord,                                                              // a1 -> scriptClass+0x24
        static_cast<std::int32_t>(pool),                                         // a2 = the rootPtn PARTITION
        static_cast<std::int32_t>(stackSize),                                    // a3 = paramData
        static_cast<std::int32_t>(extraSize),                                    // t0 = extraSize
        static_cast<std::int32_t>(priority),                                     // t1 -> setupParams[3]
        static_cast<std::int32_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(parentThread))),  // t2 = the caller's t3
        0);                                                                               // t3, zeroed at 0x4010B79C
    t.spawnHostEntry = nullptr;
    const int id = t.findSubThread(obj);
    if (id > 0)
        t.threads[id].work = parent;  // the entry's a0 is scriptClass+0x24 (KERNEL 4001bd2c)
    return obj;
}

}  // namespace nico

#include "../script/scr_condition.h"
#include "../ui/time_attack.h"
// === end transitional wrapper ===
