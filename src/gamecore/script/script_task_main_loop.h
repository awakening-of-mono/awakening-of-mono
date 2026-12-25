#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "exec_object_with_non_task_switch.h"

namespace gamecore {
extern int32_t& gScriptDispObjGroupHead;
}  // GAMECORE .bss anon script-group head (link_globals.cpp)

// Exact port of defaultAIGroupStep (RETAIL GAMECORE 0x40195150), unnamed FUN_40195150
// Name invented: not in the binary
// One pass of the default-AI group (GAMECORE .bss + 0x17D48) that initdefaultaitask initialises.
inline void defaultAIGroupStep() {
    const int32_t dispGroup = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&gamecore::gScriptDispObjGroupHead));
    int64_t node = ::kernel::isysGroupForFirst(dispGroup);
    int32_t objId = 0;
    if (node != 0) {
        objId = node;
        while (true) {
            execObjectWithNonTaskSwitch(reinterpret_cast<void*>(static_cast<uintptr_t>(objId)));
            node = ::kernel::isysGroupForNext(node);
            if (node == 0)
                break;
            objId = node;
        }
    }
    if (objId != 0)
        ::kernel::isysGroupForExit(objId);
}

// Exact port of defaultAIGroupStepOnTaskStack (RETAIL GAMECORE 0x401950D8), unnamed FUN_401950d8
// Name invented: not in the binary
// The binary saves sp in .bss + 0x17D40 and runs defaultAIGroupStep with sp at that cell, on the
// stack below it, then restores sp. The host keeps its own stack, so only the call remains.
inline void defaultAIGroupStepOnTaskStack() {
    defaultAIGroupStep();
}

// Exact port of defaultAITaskLoop (RETAIL GAMECORE 0x401950B0), unnamed FUN_401950b0
// Name invented: not in the binary
// The "st_defaultAI" task initdefaultaitask creates: one group pass, then scrRun, for ever.
inline void defaultAITaskLoop() {
    do {
        defaultAIGroupStepOnTaskStack();
        ::gamecore::scrRun();
    } while (true);
}
