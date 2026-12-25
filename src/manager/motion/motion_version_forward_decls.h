#pragma once

#include <cstdint>

namespace manager {

// GetMotionVersion (0x40234d90)
extern std::int32_t GetMotionVersion(std::uint32_t* refAddr);

// GetMotionOptionNodePhysicalId (0x40234bf0) — model/model.h.  a1 is the byte search key.
extern int GetMotionOptionNodePhysicalId(std::uint32_t* chain, std::uint64_t key);

}  // namespace manager
