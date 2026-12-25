#pragma once
#include <cstdint>
#include "user_path_work_struct.h"

namespace gamecore {

// Exact port of setUserPathExMode (RETAIL GAMECORE 0x401FC6D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD330 -- user path work offsets
// UPGRADED: mods -- setUserPathExMode is hookable
inline void setUserPathExMode(int pathWorkRaw, int mode) {
    AOM_MOD_HOOK(setUserPathExMode, pathWorkRaw, mode);
    ::gamecore::UserPathWorkEx* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->exMode = mode;
}

// Exact port of setUserPathGroupID (RETAIL GAMECORE 0x401FC6E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD338 -- user path work offsets
// UPGRADED: mods -- setUserPathGroupID is hookable
inline void setUserPathGroupID(int pathWorkRaw, uint32_t groupId0, uint32_t groupId1) {
    AOM_MOD_HOOK(setUserPathGroupID, pathWorkRaw, groupId0, groupId1);
    ::gamecore::UserPathWorkEx* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->groupId[1] = groupId1;
    pathWork->groupId[0] = groupId0;
}

// Exact port of getUserPathExMode (RETAIL GAMECORE 0x401FC6F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD348 -- user path work offsets
// UPGRADED: mods -- getUserPathExMode is hookable
inline uint32_t getUserPathExMode(int pathWorkRaw) {
    AOM_MOD_HOOK(getUserPathExMode, pathWorkRaw);
    ::gamecore::UserPathWorkEx* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(static_cast<std::uint32_t>(pathWorkRaw));
    return static_cast<uint32_t>(pathWork->exMode);
}

// Exact port of setGpCalcDist (RETAIL GAMECORE 0x401FC860)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD4B8 -- user path work offsets
// UPGRADED: mods -- setGpCalcDist is hookable
inline void setGpCalcDist(float gpCalcDist, int pathWorkRaw) {
    AOM_MOD_HOOK(setGpCalcDist, gpCalcDist, pathWorkRaw);
    ::gamecore::UserPathWorkEx* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->gpCalcDist = gpCalcDist;
}

// Exact port of setGPSelectMode (RETAIL GAMECORE 0x401FC760)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD3B8 -- user path work offsets
// UPGRADED: mods -- setGPSelectMode is hookable
inline void setGPSelectMode(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setGPSelectMode, workRaw, value);
    ::gamecore::UserPathWorkEx* const work = reinterpret_cast<::gamecore::UserPathWorkEx*>(workRaw);
    work->gpSelectMode = value;
}

// Exact port of setForceInitPathEx (RETAIL GAMECORE 0x401FC768)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD3C0 -- user path work offsets
// UPGRADED: mods -- setForceInitPathEx is hookable
inline void setForceInitPathEx(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setForceInitPathEx, workRaw, value);
    ::gamecore::UserPathWorkEx* const work = reinterpret_cast<::gamecore::UserPathWorkEx*>(workRaw);
    work->forceInit = value;
}

// Exact port of setGpReferencePathEx (RETAIL GAMECORE 0x401FC770)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD3C8 -- user path work offsets
// UPGRADED: mods -- setGpReferencePathEx is hookable
inline void setGpReferencePathEx(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setGpReferencePathEx, workRaw, value);
    ::gamecore::UserPathWorkEx* const work = reinterpret_cast<::gamecore::UserPathWorkEx*>(workRaw);
    work->gpReference = value;
}

}  // namespace gamecore
