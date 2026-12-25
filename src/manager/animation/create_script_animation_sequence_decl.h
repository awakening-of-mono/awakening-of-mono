#pragma once

#include <cstdint>

namespace manager {
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);  // 0x40283f88
std::int64_t CreateScriptAnimationObj(std::uint64_t partition, int extraDataSize, std::uint64_t createParam);
}  // namespace manager
