#pragma once
#include "../../link/data_cells.h"
#include <cstdint>

namespace kernel {

inline constexpr std::uint32_t gbPtn = cell::kernel::gbPtn;
// Host homes just under the info area, so the area can grow up.
inline constexpr std::uint32_t rootPtn = 0x003FFFF0u;  // 12-byte object
inline constexpr std::uint32_t mallocStartAdrs = 0x003FFFFCu;

}  // namespace kernel
