#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getexpressiondatapoint (PREVIEW GAMECORE 0x4013DE20)
// UPGRADED: mods -- getexpressiondatapoint is hookable
inline float getexpressiondatapoint(int pointTable, int pointIdx) {
    AOM_MOD_HOOK(getexpressiondatapoint, pointTable, pointIdx);
    return *::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(static_cast<uint32_t>(pointTable) + static_cast<uint32_t>(pointIdx) * 0x10u + 4u));
}

}  // namespace gamecore
