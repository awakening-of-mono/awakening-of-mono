#pragma once

#include <cstdint>

namespace gamecore {

// Script yield and collision / motion helpers called from this file
extern void scrRun();

// Exact port of nico_boxtest (PREVIEW GAMECORE 0x40139598):
// UPGRADED: mods -- nico_boxtest is hookable
inline void nico_boxtest() {
    AOM_MOD_HOOK(nico_boxtest);
    do {
        scrRun();
    } while (true);
}
}  // namespace gamecore
