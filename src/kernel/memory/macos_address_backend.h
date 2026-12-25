#pragma once

#include <cstdint>

namespace aom::mac {
inline constexpr std::uint64_t window = 1ULL << 42;
inline constexpr std::uint64_t guard = 1ULL << 16;
inline constexpr std::uint64_t span = 1ULL << 32;
}
