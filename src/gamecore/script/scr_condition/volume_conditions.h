#pragma once

#include "scr_condition_decls.h"
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionVolumeTime0 (RETAIL GAMECORE 0x4021EEF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCC50 -- script control work offsets
// UPGRADED: mods -- SCRConditionVolumeTime0 is hookable
inline bool SCRConditionVolumeTime0(float threshold, const ::gamecore::SCRDataCtrlWork* scrWork) {
    AOM_MOD_HOOK(SCRConditionVolumeTime0, threshold, scrWork);
    return threshold <= scrWork->volumeTime0;
}

// Exact port of SCRConditionVolumeCheckForPlayerPos (RETAIL GAMECORE 0x4021EF28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCC88 -- script control work offsets
// UPGRADED: mods -- SCRConditionVolumeCheckForPlayerPos is hookable
inline uint64_t SCRConditionVolumeCheckForPlayerPos(void* charaObj, uint32_t packedRef) {
    AOM_MOD_HOOK(SCRConditionVolumeCheckForPlayerPos, charaObj, packedRef);
    // CheckPositionInsideOfJudgeVolumeObject declared at namespace scope

    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj));
    ::gamecore::SCRDataCtrlWork* ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlWork);
    ::manager::LayoutClass* const playerLayout = ctrl->playerLayout.get();
    std::int32_t cloakOn = equipmentInvisibilityCloak();

    uint64_t inside;
    if (cloakOn == 0) {
        uint8_t volumeResult[96];
        uint32_t posPtr = playerLayout->posPtr.addr;
        inside = static_cast<uint64_t>(::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(volumeResult), static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)),
            ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(packedRef)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(posPtr))));
    } else {
        inside = 0;
    }
    return inside;
}

// Exact port of SCRConditionVolumeCheckForPointPos (RETAIL GAMECORE 0x4021EF88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCCE8 -- the same body; returns the volume test (v0), 0 without a point
// UPGRADED: mods -- SCRConditionVolumeCheckForPointPos is hookable
inline int32_t SCRConditionVolumeCheckForPointPos(void* charaObj, void* eventId, uint32_t packedRef) {
    AOM_MOD_HOOK(SCRConditionVolumeCheckForPointPos, charaObj, eventId, packedRef);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(charaObj));
    uint8_t pointIdxOut[16];
    intptr_t pointData = getPointDataFromEvent(static_cast<intptr_t>(ctrlWork),
                                               static_cast<int32_t>(reinterpret_cast<intptr_t>(eventId)),
                                               reinterpret_cast<int32_t*>(pointIdxOut));
    if (pointData == 0) {
        return 0;  // 4021efcc: v0 is still getPointDataFromEvent's 0
    }
    uint8_t volumeResult[96];
    return ::manager::CheckPositionInsideOfJudgeVolumeObject(
        reinterpret_cast<int32_t*>(volumeResult), static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(packedRef)),
        reinterpret_cast<const float*>(static_cast<uintptr_t>(pointData)));
}

}  // namespace gamecore
