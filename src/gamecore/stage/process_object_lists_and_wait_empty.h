#pragma once
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x40117xxx range

// Exact port of processObjectListsAndWaitEmpty (PREVIEW GAMECORE 0x40117C20), unnamed FUN_40117c20 -- 98 instructions
// Name invented: not in the binary
// UPGRADED: mods -- processObjectListsAndWaitEmpty is hookable
inline void processObjectListsAndWaitEmpty(uint64_t group) {
    AOM_MOD_HOOK(processObjectListsAndWaitEmpty, group);
    int lastObj;
    int pendingCount;
    std::int32_t groupIter;

    // First iteration: gcGlobalVar+0x230
    lastObj = 0;
    groupIter = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptAnimationObjGroup)));
    if (groupIter != 0) {
        lastObj = static_cast<int>(groupIter);
        while (true) {
            ::kernel::isysRequestDeleteObj(lastObj);
            groupIter = ::kernel::isysGroupForNext(groupIter);
            if (groupIter == 0)
                break;
            lastObj = static_cast<int>(groupIter);
        }
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);
    }

    // Second iteration: gcGlobalVar+0x234 (a DIFFERENT group, not a repeat of the first)
    lastObj = 0;
    groupIter = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->lwsorientObjGroup)));
    if (groupIter != 0) {
        lastObj = static_cast<int>(groupIter);
        while (true) {
            ::kernel::isysRequestDeleteObj(lastObj);
            groupIter = ::kernel::isysGroupForNext(groupIter);
            if (groupIter == 0)
                break;
            lastObj = static_cast<int>(groupIter);
        }
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);
    }

    // Third iteration: process list at group
    groupIter = ::kernel::isysGroupForFirst(group);
    lastObj = 0;
    if (groupIter != 0) {
        lastObj = static_cast<int>(groupIter);
        while (true) {
            ::kernel::isysRequestDeleteObj(lastObj);
            groupIter = ::kernel::isysGroupForNext(groupIter);
            if (groupIter == 0)
                break;
            lastObj = static_cast<int>(groupIter);
        }
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);
    }

    // Wait loop: keep processing list at group until empty
    while (true) {
        groupIter = ::kernel::isysGroupForFirst(group);
        pendingCount = 0;
        lastObj = 0;
        while (groupIter != 0) {
            lastObj = static_cast<int>(groupIter);
            groupIter = ::kernel::isysGroupForNext(groupIter);
            pendingCount = pendingCount + 1;
        }
        if (lastObj != 0) {
            ::kernel::isysGroupForExit(lastObj);
        }
        if (pendingCount == 0)
            break;
        ::gamecore::scrRun();
    }

    ::gamecore::scrRunM(0x1e);  // 40117DA0 `j scrRunM` (tail call), a0 = 30
}

#include "seamless_stage.h"
// === end transitional wrapper ===
