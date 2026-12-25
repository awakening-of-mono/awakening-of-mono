#pragma once

#include <cstdint>

namespace manager {

// Exact port of initScriptSystem (PREVIEW MANAGER 0x4027FEA0)
// image MANAGER_relocated2.bin base 0x40050000 -> 0x400CFEA0. retail twin 0x40288060; NOT the target here
// UPGRADED: mods -- initScriptSystem is hookable
// No argument (a0 first written at 0x400cfebc). Sixteen calls, a0 = 0x40310800 + 4*n: reloc sect=6 symBase 0x40309A80 + addend 0x6D80.
inline void initScriptSystem() {
    AOM_MOD_HOOK(initScriptSystem);
    int32_t head = cell::manager::execScriptGroup;  // 400cfea4/b0 (reloc symBase + addend)
    for (int32_t n = 15; n >= 0; --n, head += 4) {  // 400cfeb8 / 400cfec8 / 400cfecc
        ::kernel::isysInitGroup(head);              // 400cfec4
    }
}

}  // namespace manager
