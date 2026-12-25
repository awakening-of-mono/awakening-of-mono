#pragma once
#include <cstdint>
#include <cstring>

// Unknown GAMECORE functions in 0x40112xxx-0x40113xxx range

// Forward declarations for external dependencies
namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}
extern void _omakeGetFlagCls(int flag_index);
namespace gamecore {
void _omakeSelectFlagSet(int flagId);  // 0x401126E8
void _omakeSelectFlagCls(int flagId);  // 0x40113928
}  // namespace gamecore

// Globals
namespace gamecore {}

// Exact port of _gameFlagSet (PREVIEW GAMECORE 0x40112EE0)
void _gameFlagSet(int bit_index);

// Exact port of gameFlagInit (RETAIL GAMECORE 0x40115188)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112DD0 -- 0x50/0x68-byte first blocks; the player stat gets 100.0f at +0x2C and +0x30
// UPGRADED: mods -- gameFlagInit is hookable
extern "C" inline void gameFlagInit() {
    AOM_MOD_HOOK(gameFlagInit);
    std::memset(::gameFlags(), 0, 0x50);  // .bss+0x3D0
    std::memset(gameWork(), 0, 0x68);     // .bss+0x420

    // The float work table _gameFWorkSet / _gameFWorkChk index (sect5+0x788): entries 11 and 12.
    ::kernel::ps2mem::ps2ptr<float>(gameFWorkTable())[11] = 100.0f;  // 0x42C80000
    ::kernel::ps2mem::ps2ptr<float>(gameFWorkTable())[12] = 100.0f;

    std::memset(fruitsFlags(), 0, 400);
    std::memset(tailsFlags(), 0, 800);
    std::memset(gexsFlags(), 0, 800);
}

#include "../omake/omake_menu.h"
