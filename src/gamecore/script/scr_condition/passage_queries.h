#pragma once
#include "script_conditions_path_decls.h"
#include "../../path/user_path_work_struct.h"

namespace gamecore {

// Exact port of getPassageNum (RETAIL GAMECORE 0x401F8A28)
// UPGRADED: mods -- getPassageNum is hookable
inline int32_t getPassageNum(void* pathWorkRaw) {
    AOM_MOD_HOOK(getPassageNum, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkRaw);
    return static_cast<uint32_t>(pathWork->passageCount);
}

// Exact port of getLastPassageAreaIdx (RETAIL GAMECORE 0x401F9520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA358 -- script control work offsets
// UPGRADED: mods -- getLastPassageAreaIdx is hookable
inline uint32_t getLastPassageAreaIdx(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(getLastPassageAreaIdx, pathWork);
    return static_cast<uint32_t>(pathWork->lastPassageAreaIdx);
}

// Exact port of getLastPassagePointIdx (RETAIL GAMECORE 0x401F9518)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA350 -- script control work offsets
// UPGRADED: mods -- getLastPassagePointIdx is hookable
inline uint32_t getLastPassagePointIdx(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(getLastPassagePointIdx, pathWork);
    return static_cast<uint32_t>(pathWork->lastPassagePointIdx);
}

}  // namespace gamecore
