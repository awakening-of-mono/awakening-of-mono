#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of SH_HorseTypeDEFAULT (NICO type `_HorseType`, size 0x14). The gStat*HorseChara functions
// pick the first row past row 0 whose selectFlag is set, else row 0.
struct HorseType {
    std::int32_t charaStageId;                    // the stage stagemanager_loadstagecore loads  // guess
    std::int32_t selectFlag;                      // an omake select flag id  // guess
    std::int32_t demoStageIndex;                  // gStatGetHorseDemoStageIndex's result  // guess
    ::kernel::ps2mem::BackRef<void> demoIsysObj;  // gStatGetHorseDemoISYSObj resolves it  // guess
    std::int32_t advertiseFlag;  // the omake select flag gStat(Un)LoadAdvertiseHorseChara sets  // guess
};
static_assert(offsetof(HorseType, charaStageId) == 0x0);
static_assert(offsetof(HorseType, selectFlag) == 0x4);
static_assert(offsetof(HorseType, demoStageIndex) == 0x8);
static_assert(offsetof(HorseType, demoIsysObj) == 0xC);
static_assert(offsetof(HorseType, advertiseFlag) == 0x10);
static_assert(sizeof(HorseType) == 0x14);

}  // namespace gamecore
