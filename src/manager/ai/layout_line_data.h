#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "path_data_struct.h"

namespace manager {

// Exact port of getLayoutDataHeader (RETAIL MANAGER 0x402F10A0)
inline intptr_t getLayoutDataHeader(intptr_t base) {
    if (!base)
        return 0;
    int32_t off = reinterpret_cast<const PathData*>(base)->layoutDataHeader;
    if (off == 0)
        return 0;
    return base + off;
}

// Exact port of getLineData (RETAIL MANAGER 0x402F0E00)
inline intptr_t getLineData(intptr_t base, int32_t index) {
    if (!base)
        return 0;
    if (index < 0)
        return 0;
    uint32_t count = *reinterpret_cast<uint32_t*>(base);
    if (static_cast<uint32_t>(index) >= count)
        return 0;
    // 48-byte stride = ((index * 2) + index) << 4 == index * 48
    return base + static_cast<intptr_t>(index) * 48 + 16;
}

}  // namespace manager
