#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "active_demo_info_struct.h"

// Global scope: a gamecore-scope declaration would capture unqualified lookup from this subsystem.

namespace gamecore {

// activedemoInfo @ GAMECORE 0x40209468 (Ghidra mislabels it 0x40100000): +0x00 flags (bit0 start, bit1 end, bit2 cancel), +0x04 id/stage, +0x08 task handle.
#ifndef GAMECORE_ACTIVEDEMOINFO_DEFINED
#define GAMECORE_ACTIVEDEMOINFO_DEFINED
inline uint32_t& g_activeDemoFlags =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->flags;
inline uint32_t& g_activeDemoId =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline uint32_t& g_activeDemoStage =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline int32_t& g_activeDemoHandle =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->handle;
#endif  // GAMECORE_ACTIVEDEMOINFO_DEFINED

extern std::int64_t createScriptObj(uint32_t base, uint32_t p1, uint32_t type, uint32_t flags, int priority, int p5,
                                    std::uint64_t parent, int p7);

extern "C" {}

void CancelCaptionSubThreadAll();

// a0 is a pointer (isysGroupForFirst does `lhu v0,0(a0)`); the result is a sign-extended 32-bit address.
inline uint64_t SCRGetFirstObj(uint32_t listAddr);

}  // namespace gamecore
