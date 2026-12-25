#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the scr_eye_status sheet (_SCREyeStatus). updateEyeWork steps the rows by 0x18, eases each texture's
// CLUT scale toward clutScale over blendTime, and stops at a row whose texRef is empty.
struct SCREyeStatus {
    ::kernel::ps2mem::BackRef<void> texRef;  // guess
    float clutScale[4];                      // guess
    float blendTime;                         // guess
};
static_assert(offsetof(SCREyeStatus, texRef) == 0x0);
static_assert(offsetof(SCREyeStatus, clutScale) == 0x4);
static_assert(offsetof(SCREyeStatus, blendTime) == 0x14);
static_assert(sizeof(SCREyeStatus) == 0x18);

// A row of the scr_eye_orient sheet (_SCREyeOrient). updateEyeWork steps the rows by 0xC up to the
// SCRConditionDef_ORIENT_FINISH row and switches to modeRef at the first row past startTime whose condition holds.
struct SCREyeOrient {
    ::kernel::ps2mem::BackRef<void> conditionRef;  // guess
    ::kernel::ps2mem::BackRef<void> modeRef;       // guess
    float startTime;                               // guess
};
static_assert(offsetof(SCREyeOrient, conditionRef) == 0x0);
static_assert(offsetof(SCREyeOrient, modeRef) == 0x4);
static_assert(offsetof(SCREyeOrient, startTime) == 0x8);
static_assert(sizeof(SCREyeOrient) == 0xC);

// A row of the scr_eye_mode sheet (_SCREyeMode): the eye mode updateEyeWork holds, its status rows and the orient
// rows that switch it.
struct SCREyeMode {
    ::kernel::ps2mem::BackRef<void> statusRef;  // guess
    ::kernel::ps2mem::BackRef<void> orientRef;  // guess
    std::uint8_t pad08[0x4];
};
static_assert(offsetof(SCREyeMode, statusRef) == 0x0);
static_assert(offsetof(SCREyeMode, orientRef) == 0x4);
static_assert(offsetof(SCREyeMode, pad08) == 0x8);
static_assert(sizeof(SCREyeMode) == 0xC);

}  // namespace gamecore
