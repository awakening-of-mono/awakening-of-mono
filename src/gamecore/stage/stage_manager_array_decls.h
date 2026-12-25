#pragma once
#include "stage_decls.h"

namespace gamecore {

// Global stage manager arrays (from CreateStageManager)
extern int32_t g_stageManagerArray1[5];  // First array, initialized to -1
extern int32_t g_stageManagerArray2[5];  // Second array, initialized to -1
extern int32_t g_stageManagerArray3[5];  // Third array, initialized to -1

// External functions
// isysInitGroup: canonical is void isysInitGroup(int32_t) in the kernel (already included via libm.h)

inline int32_t GetStageAreaNumberByPos(void* pos);
}  // namespace gamecore
