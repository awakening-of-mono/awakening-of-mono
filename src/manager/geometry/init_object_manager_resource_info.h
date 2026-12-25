#pragma once

#include <cstdint>

namespace manager {

extern std::int32_t objectManagerResourceInfo;  // PS2 0x403106b0; storage in src/link/link_globals.cpp

// Exact port of InitObjectManagerResourceInfo (PREVIEW MANAGER 0x4027E120):
// UPGRADED: mods -- InitObjectManagerResourceInfo is hookable
inline void InitObjectManagerResourceInfo(std::int32_t resourceInfo) {
    AOM_MOD_HOOK(InitObjectManagerResourceInfo, resourceInfo);
    objectManagerResourceInfo = resourceInfo;

    // Seven isysInitGroup calls in the binary's order. The first uses the register copy of
    // a0; each later one re-reads *(0x403106b0) (`lw a0,0(s0)`) before adding its offset.
    ::kernel::isysInitGroup(resourceInfo + 4);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 0);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 8);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 0xc);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 0x10);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 0x14);
    ::kernel::isysInitGroup(objectManagerResourceInfo + 0x18);
}

}  // namespace manager
