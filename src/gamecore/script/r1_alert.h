#pragma once
#include "../../kernel/memory/ps2_memory.h"
#include "../ios/isys_accessors.h"

#include <cstdint>

namespace gamecore {

inline void spritedisplay(std::uint64_t spriteObj, std::int64_t show);  // ui/sprite_display.h
extern std::int32_t _gameFlagChk(uint32_t id);

}  // namespace gamecore
