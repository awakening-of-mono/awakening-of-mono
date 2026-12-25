#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
std::uint32_t matchLinkedRecord();
std::uint32_t checkLinkedRecordMismatch();
std::uint32_t matchDualLinkedRecords();

namespace gamecore {
inline int32_t AI_CheckDamage_Impact(int32_t a0, void* obj);
inline int32_t AI_CheckNearArrow(uint32_t* outPos, uint8_t* checkPos, uint8_t* work);
}  // namespace gamecore

namespace gamecore {
extern "C" inline void GAMEUTIL_get_object_scale(float* out, std::uintptr_t obj);  // 0x401086E8
}
