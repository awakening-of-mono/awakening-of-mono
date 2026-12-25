#pragma once
#include "../gamestat/game_flags.h"
#include "../nico/task.h"
#include "../../kernel/platform/platform_backend.h"

namespace gamecore {

// Exact port of windThreadEntry (PREVIEW GAMECORE 0x4012D108)
// Name invented: not in the binary
inline void windThreadEntry(void*) {}

// gamecore:: spelling of MANAGER createScriptObj (0x4027FEE8); body in link/link_bridges.h.
std::int64_t createScriptObj(unsigned int base, unsigned int p1, unsigned int pool, unsigned int paramData,
                             int extraSize, int p6, std::uint64_t p7, int p8);

// Exact port of CreateWindThread (PREVIEW GAMECORE 0x4012D0C8)
inline std::int32_t CreateWindThread(std::uint32_t parent, std::uint32_t pool) {
    auto& th = ::kernel::platform::getKernelPlatform().threading;
    th.spawnHostEntry = reinterpret_cast<void*>(&windThreadEntry);
    const std::int32_t obj = static_cast<std::int32_t>(
        createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopScriptObjEntry),
                        parent, pool, 0x1000u, 0, 1, 0ull, 0));
    th.spawnHostEntry = nullptr;
    return obj;
}

}  // namespace gamecore
