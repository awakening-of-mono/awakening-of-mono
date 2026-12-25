#pragma once

#include <cstdint>
#include "user_path_work_struct.h"

// resetTwoFields (GAMECORE 0x401DD858) is at GLOBAL scope.
// Called from createUserPathWorkEx
// below (jal at 0x401dd2bc).
void resetTwoFields(uint8_t* obj);

namespace gamecore {

inline void createAttackWork(void*);
// Exact port of createUserPathWorkEx (RETAIL GAMECORE 0x401FC5F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD250 -- user path work offsets
// UPGRADED: mods -- createUserPathWorkEx is hookable
inline void createUserPathWorkEx(float passageRange, float attainRange, uintptr_t charaObj, uintptr_t pathWorkAddr,
                                 uintptr_t pathIndex) {
    AOM_MOD_HOOK(createUserPathWorkEx, passageRange, attainRange, charaObj, pathWorkAddr, pathIndex);
    char* pathWork = reinterpret_cast<char*>(pathWorkAddr);
    ::gamecore::UserPathWorkEx* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWorkEx*>(pathWork);

    pathWorkObj->gpRootPointIdx = -1;
    pathWorkObj->exMode = -1;
    pathWorkObj->prevExMode = -1;
    pathWorkObj->groupId[0] = -1;
    pathWorkObj->groupId[1] = -1;
    pathWorkObj->prevGroupId[0] = -1;
    pathWorkObj->prevGroupId[1] = -1;
    pathWorkObj->rootPointIdx = -1;
    pathWorkObj->gpAreaType = -1;
    pathWorkObj->gpIdx = -1;
    pathWorkObj->forceInit = 0;
    pathWorkObj->gpReference = 0;
    reinterpret_cast<int32_t&>(pathWorkObj->gpCalcDist) = 0;
    pathWorkObj->gpSelectMode = 0;

    ::resetTwoFields(reinterpret_cast<uint8_t*>(pathWork));

    pathWorkObj->exAttainMode = 1;
    pathWorkObj->goalPointFinish = 0;
    pathWorkObj->subPointFinish = 0;
    pathWorkObj->childSubPointFinish = 0;
    pathWorkObj->pPointPassageNum = 0;

    createUserPathWork(passageRange, attainRange, charaObj, pathWorkAddr, static_cast<std::int32_t>(pathIndex));

    createAttackWork(reinterpret_cast<void*>(charaObj));
}

// Exact port of deleteUserPathWorkEx (PREVIEW GAMECORE 0x401DD318):
// UPGRADED: mods -- deleteUserPathWorkEx is hookable
inline void deleteUserPathWorkEx(int pathWorkAddr) {
    AOM_MOD_HOOK(deleteUserPathWorkEx, pathWorkAddr);
    ::gamecore::deleteUserPathWork(pathWorkAddr);
}

// Exact port of getPathExFinish (RETAIL GAMECORE 0x401FC6F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD350 -- user path work offsets
// UPGRADED: mods -- getPathExFinish is hookable
inline int32_t getPathExFinish(void* scrDataCtrlWorkRaw, int32_t which) {
    AOM_MOD_HOOK(getPathExFinish, scrDataCtrlWorkRaw, which);
    ::gamecore::UserPathWorkEx* const scrDataCtrlWork =
        reinterpret_cast<::gamecore::UserPathWorkEx*>(scrDataCtrlWorkRaw);
    const uint32_t k = static_cast<uint32_t>(which - 2);
    if (k >= 8u) {
        return 0;
    }
    ::gamecore::UserPathWorkEx* const work = scrDataCtrlWork;
    if (k <= 2u) {  // which 2,3,4
        return work->subPointFinish;
    }
    if (k <= 6u) {  // which 5,6,7,8
        return work->goalPointFinish;
    }
    return work->childSubPointFinish;
}

}  // namespace gamecore
