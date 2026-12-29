#pragma once
// The layout class whose cloth displayClothSegmentMesh draws now, for what depends on who wears it (a mane and a tail
// are cloth of their horse: horse_coat_backend.h).
#include <cstdint>

namespace manager {

inline std::uint32_t& clothOwner() {
    static std::uint32_t s = 0;
    return s;
}

}  // namespace manager
