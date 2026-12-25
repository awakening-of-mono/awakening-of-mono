#pragma once
#include "scr_condition_decls.h"
#include <cstdint>
#include "../../path/user_path_work_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRConditionLastPassagePointEventID (PREVIEW GAMECORE 0x401FB3E8)
// 0x401FB43C `beq s2,v1`: the whole a1 word against the sign-extended `lh` at +0x1C.
// UPGRADED: mods -- SCRConditionLastPassagePointEventID is hookable
inline uint32_t SCRConditionLastPassagePointEventID(void* charaObj, std::int32_t eventId) {
    AOM_MOD_HOOK(SCRConditionLastPassagePointEventID, charaObj, eventId);
    ::gamecore::UserPathWork* pathWork =
        reinterpret_cast<::gamecore::UserPathWork*>(reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj)));
    uint32_t pointIdx = getLastPassagePointIdx(pathWork);
    uint32_t areaIdx = getLastPassageAreaIdx(pathWork);
    uint8_t* pointData =
        static_cast<uint8_t*>(getPointDataByAreaIdx(pathWork, pointIdx, static_cast<int32_t>(areaIdx)));
    if (pointData == nullptr ||
        eventId != static_cast<std::int32_t>(reinterpret_cast<::gamecore::UserPathPointData*>(pointData)->eventId)) {
        return 0;
    }
    return 1;
}

// Exact port of SCRConditionNextPointEventID (RETAIL GAMECORE 0x4021D4A8)
// UPGRADED: mods -- SCRConditionNextPointEventID is hookable
inline uint32_t SCRConditionNextPointEventID(void* charaObj, short eventId) {
    AOM_MOD_HOOK(SCRConditionNextPointEventID, charaObj, eventId);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj));
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(ctrlWork);
    ::gamecore::PassageWork* const passage = getPassageWork(reinterpret_cast<void*>(ctrlWork), 0);
    if (passage == nullptr) {
        return 0;
    }

    short pointIdx = passage->pointIdx;
    uint32_t areaIdx = static_cast<uint32_t>(passage->areaIdx);
    uint8_t* pointData = static_cast<uint8_t*>(
        getPointDataByAreaIdx(pathWork, static_cast<uint32_t>(pointIdx), static_cast<int32_t>(areaIdx)));
    if (pointData == nullptr) {
        return 0;
    }

    short eventID = reinterpret_cast<::gamecore::UserPathPointData*>(pointData)->eventId;
    return (eventId == eventID) ? 1 : 0;
}

// Exact port of SCRConditionNowPassagePointEventID (RETAIL GAMECORE 0x4021D518)
// UPGRADED: mods -- SCRConditionNowPassagePointEventID is hookable
inline uint32_t SCRConditionNowPassagePointEventID(void* charaObj, short eventId) {
    AOM_MOD_HOOK(SCRConditionNowPassagePointEventID, charaObj, eventId);
    ::gamecore::UserPathWork* pathWork =
        reinterpret_cast<::gamecore::UserPathWork*>(reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj)));
    uint32_t pointIdx = getNowPassagePointIdx(pathWork);
    uint32_t areaIdx = getNowPassageAreaIdx(pathWork);
    uint8_t* pointData =
        static_cast<uint8_t*>(getPointDataByAreaIdx(pathWork, pointIdx, static_cast<int32_t>(areaIdx)));
    if (pointData == nullptr || eventId != reinterpret_cast<::gamecore::UserPathPointData*>(pointData)->eventId) {
        return 0;
    }
    return 1;
}

// Exact port of SCRConditionNowPassagePointEventIDRange (PREVIEW GAMECORE 0x401FB548):
// UPGRADED: mods -- SCRConditionNowPassagePointEventIDRange is hookable
inline uint32_t SCRConditionNowPassagePointEventIDRange(void* charaObj, std::int32_t minEventId,
                                                        std::int32_t maxEventId) {
    AOM_MOD_HOOK(SCRConditionNowPassagePointEventIDRange, charaObj, minEventId, maxEventId);
    ::gamecore::UserPathWork* pathWork =
        reinterpret_cast<::gamecore::UserPathWork*>(reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj)));
    uint32_t pointIdx = getNowPassagePointIdx(pathWork);
    uint32_t areaIdx = getNowPassageAreaIdx(pathWork);
    uint8_t* pointData =
        static_cast<uint8_t*>(getPointDataByAreaIdx(pathWork, pointIdx, static_cast<int32_t>(areaIdx)));

    if (pointData == nullptr) {
        return 0;
    }

    if (maxEventId < minEventId) {
        return 0;
    }

    // Check if event ID falls in range [minEventId, maxEventId]
    for (std::int32_t id = minEventId; id <= maxEventId; id++) {
        if (static_cast<int>(id) == reinterpret_cast<::gamecore::UserPathPointData*>(pointData)->eventId) {
            return 1;
        }
    }

    return 0;
}

// Exact port of SCRConditionCheckWayOrientAttainPlayer (RETAIL GAMECORE 0x4021D640)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FB5F8 -- script control work offsets
// UPGRADED: mods -- SCRConditionCheckWayOrientAttainPlayer is hookable
// Nothing follows the `jal getNearPoint`, so its v0 is this predicate's answer.
inline std::int32_t SCRConditionCheckWayOrientAttainPlayer(void* ctx) {
    AOM_MOD_HOOK(SCRConditionCheckWayOrientAttainPlayer, ctx);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(ctrlWork);
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlWork);
    uintptr_t listAddr = reinterpret_cast<uintptr_t>(&pathWork->sortedListCount);
    uint32_t posCell = ctrl->playerLayout->posPtr.addr;

    execPointListSort(reinterpret_cast<void*>(ctrlWork), reinterpret_cast<void*>(listAddr),
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(posCell)));

    int32_t nearPointIdx = 0;  // sp+0
    int32_t nearAreaIdx = 0;   // sp+4
    return getNearPoint(reinterpret_cast<void*>(ctrlWork), 0, &nearPointIdx, &nearAreaIdx,
                        reinterpret_cast<void*>(listAddr), reinterpret_cast<void*>(static_cast<uintptr_t>(posCell)), 1,
                        1);
}
}  // namespace gamecore
