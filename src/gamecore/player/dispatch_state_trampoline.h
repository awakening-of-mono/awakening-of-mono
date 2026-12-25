#pragma once
// Exact port of dispatchStateTrampoline (PREVIEW GAMECORE 0x401C81D0)
// Name invented: not in the binary

#include <cstdint>

// Slot offset table matching the case values (indices 0-8)
static const int32_t kDispatchOffsets[] = {
    11344,  // case 0: 0x2C50
    11348,  // case 1: 0x2C54
    11568,  // case 2: 0x2D30
    11760,  // case 3: 0x2DF0
    12000,  // case 4: 0x2EE0
    12288,  // case 5: 0x3000
    12592,  // case 6: 0x3130
    12928,  // case 7: 0x3280
    13552,  // case 8: 0x34F0
};
