#pragma once
#include <cstdint>
#include "../path/user_path_work_struct.h"

// Exact port of resetTwoFields (RETAIL GAMECORE 0x401FCC00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD858 -- user path work offsets
// UPGRADED: mods -- resetTwoFields is hookable
inline void resetTwoFields(uint8_t* objRaw) {
    AOM_MOD_HOOK(resetTwoFields, objRaw);
    ::gamecore::UserPathWorkEx* const obj = reinterpret_cast<::gamecore::UserPathWorkEx*>(objRaw);
    int32_t neg1 = -1;
    obj->subPointIdx = neg1;       // offset 15464
    obj->childSubPointIdx = neg1;  // offset 15468
}
