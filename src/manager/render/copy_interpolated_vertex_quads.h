#pragma once
#include <cstdint>
#include <cstring>
#include "gl_state_struct.h"

namespace manager {

// Exact port of copyInterpolatedVertexQuads (PREVIEW MANAGER 0x402138B0)
// Name invented: not in the binary
// UPGRADED: mods -- copyInterpolatedVertexQuads is hookable
inline void copyInterpolatedVertexQuads(uint8_t* dest, uint8_t* source, uint32_t sourceIndex) {
    AOM_MOD_HOOK(copyInterpolatedVertexQuads, dest, source, sourceIndex);
    // Load counter from dest buffer offset 1920 (line 400638b0)
    uint32_t counter = static_cast<uint32_t>(reinterpret_cast<::manager::GlClipBuffer*>(dest)->count);

    // Compute offsets (lines 400638b4-400638c8)
    uint32_t sourceOffset = sourceIndex << 4;  // multiply by 16
    uint8_t* src = source + sourceOffset;

    uint32_t destOffset = counter << 4;  // multiply by 16
    uint8_t* dst = dest + destOffset;

    // Copy first quad at offset 384 (lines 400638cc-400638d0)
    uint64_t quad1[2];
    std::memcpy(quad1, src + 384, 16);
    std::memcpy(dst + 384, quad1, 16);

    // Copy second quad at offset 1152 (lines 400638d4-400638e0)
    uint64_t quad2[2];
    std::memcpy(quad2, src + 1152, 16);
    std::memcpy(dst + 1152, quad2, 16);

    // Copy third quad at offset 1536 (lines 400638e4-400638f0)
    uint64_t quad3[2];
    std::memcpy(quad3, src + 1536, 16);
    std::memcpy(dst + 1536, quad3, 16);

    // Increment counter and store back (lines 400638f4-400638fc delay slot)
    counter = counter + 1;
    reinterpret_cast<::manager::GlClipBuffer*>(dest)->count = counter;
}

}  // namespace manager
