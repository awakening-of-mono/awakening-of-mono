#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>
#include <SDL.h>
#include "debug_hooks_backend.h"

namespace aom::dbg {

// Fills `poseMats` (12 floats per bone) from AOM_NMO_POSE; leaves it empty when unset or unreadable.
inline void nmoPoseLoad(std::vector<float>& poseMats) {
#if AOM_DEBUG_TOOLS
    const char* posePath = std::getenv("AOM_NMO_POSE");
    if (!posePath)
        return;
    std::ifstream pf(posePath, std::ios::binary);
    char magic[4] = {0, 0, 0, 0};
    std::uint32_t nb = 0;
    if (pf.read(magic, 4) && std::memcmp(magic, "POSE", 4) == 0 && pf.read(reinterpret_cast<char*>(&nb), 4) && nb > 0 &&
        nb < 1024) {
        poseMats.resize(nb * 12);
        if (!pf.read(reinterpret_cast<char*>(poseMats.data()), static_cast<std::streamsize>(poseMats.size() * 4)))
            poseMats.clear();
    }
    SDL_Log("[nmo-pose] %s: %s (%u bones)", posePath, poseMats.empty() ? "FAILED to load" : "applied", nb);
#else
    (void)poseMats;
#endif
}

}  // namespace aom::dbg
