#pragma once

#include <cstdint>

namespace kernel {
namespace gslm {

// GS pixel storage modes (TEX0 / BITBLTBUF PSM field, GS spec names).
enum : uint32_t {
    PSMCT32 = 0x00,
    PSMCT24 = 0x01,
    PSMCT16 = 0x02,
    PSMCT16S = 0x0A,
    PSMT8 = 0x13,
    PSMT4 = 0x14,
    PSMT8H = 0x1B,
    PSMT4HL = 0x24,
    PSMT4HH = 0x2C,
    PSMZ32 = 0x30,
    PSMZ24 = 0x31,
    PSMZ16 = 0x32,
    PSMZ16S = 0x3A,
};

}  // namespace gslm
}  // namespace kernel
