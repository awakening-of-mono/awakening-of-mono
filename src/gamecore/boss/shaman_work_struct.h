#pragma once

#include <cstddef>
#include <cstdint>
#include "../path/user_path_work_struct.h"

namespace gamecore {

// The shaman's AI work: nico_shamanStart allocates 0x3CC0 and hangs it on ScriptCharacterClass::aiWork.
struct ShamanWork {
    std::uint8_t pad00[0x10];
    UserPathWork path;
    std::uint8_t humanCtrl[0x40];    // the HumanCtrlWork createHumanCtrlWork fills
    std::int32_t endCameraStarted;   // latched when the last passage point's kind is 1  // guess
    float spellWait;                 // counts down while no spell motion plays  // guess
    std::int32_t turnRequest;        // turns at once; cleared with the Dormin freeze  // guess
    std::uint32_t editWorkInitData;  // four floats: spell range, wait base, wait random, guard range  // guess
};
static_assert(offsetof(ShamanWork, path) == 0x10);
static_assert(offsetof(ShamanWork, humanCtrl) == 0x3C70);
static_assert(offsetof(ShamanWork, endCameraStarted) == 0x3CB0);
static_assert(offsetof(ShamanWork, spellWait) == 0x3CB4);
static_assert(offsetof(ShamanWork, turnRequest) == 0x3CB8);
static_assert(offsetof(ShamanWork, editWorkInitData) == 0x3CBC);
static_assert(sizeof(ShamanWork) == 0x3CC0);

}  // namespace gamecore
