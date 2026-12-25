#pragma once

#include <SDL.h>

#include <cstdint>
#include <cstring>
#include <unordered_map>

#include "../../kernel/memory/ps2_memory.h"

namespace manager {

inline std::unordered_map<uint32_t, uint32_t>& spritePartTexHash() {
    static std::unordered_map<uint32_t, uint32_t> table;
    return table;
}

inline void spritePartsBackendBindPart(uint32_t renderBlock, int32_t index, int32_t count, uint32_t partDef,
                                       uint32_t texObj, uint32_t partAddr) {
    const uint32_t back = *::kernel::ps2mem::ps2ptr<uint32_t>(partDef) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t record = back ? (partDef - back) : 0u;
    const uint32_t texHash = record ? *::kernel::ps2mem::ps2ptr<uint32_t>(record + 4) : 0u;

    static int dbg = 0;
    if (++dbg <= 14) {
        auto rdf = [](uint32_t a) -> float {
            float f;
            const uint32_t u = *::kernel::ps2mem::ps2ptr<uint32_t>(a);
            std::memcpy(&f, &u, 4);
            return f;
        };
        SDL_Log("[sprite-parts] rb=0x%08x i=%d/%d s0=0x%08x texObj=0x%08x texHash=0x%08x "
                "uv=(%.0f,%.0f,%.0f,%.0f)",
                renderBlock, index, count, partDef, texObj, texHash, rdf(partDef + 28), rdf(partDef + 32),
                rdf(partDef + 36), rdf(partDef + 40));
    }
    if (texHash != 0)
        spritePartTexHash()[partAddr] = texHash;
}

}  // namespace manager
