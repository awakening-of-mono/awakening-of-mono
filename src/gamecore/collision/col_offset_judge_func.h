#pragma once

#include <cstdint>
#include "../motion/move_ctrl_work_struct.h"

// Exact port of setColOffsetJudgeFunc (RETAIL GAMECORE 0x40213B88):
// UPGRADED: mods -- setColOffsetJudgeFunc is hookable
// Sets collision offset judge function pointer at work +0xf0.
inline void setColOffsetJudgeFunc(uint8_t* work, uint32_t funcPtr) {
    AOM_MOD_HOOK(setColOffsetJudgeFunc, work, funcPtr);
    reinterpret_cast<::gamecore::WormCtrlWork*>(work)->colOffsetJudgeFunc = funcPtr;
}
