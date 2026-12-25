#pragma once

#include <cstddef>
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the worm_movectrl sheet (_WormMoveData, 0x28): the move data a worm's script class moveCtrlParamRef names.
// createWormCtrlWork copies it into the WormCtrlWork fields named below; SCRFuncResetAcceleParamWormCtrlParam
// re-reads the two accelerations.
struct WormMoveData {
    ::kernel::ps2mem::BackRef<void> stopCtrlModeRef;
    float pathReachRadius;
    float maxAttainSpeed;
    float accel1;  // WormCtrlWork::acceleParam5C
    float accel2;  // WormCtrlWork::acceleParam60
    float decelAccel;
    float decelInterp;
    float rotColCheckWidth;
    ::kernel::ps2mem::BackRef<void> groundCheckMode0Ref;
    ::kernel::ps2mem::BackRef<void> groundCheckMode1Ref;
};
static_assert(offsetof(WormMoveData, pathReachRadius) == 0x4);
static_assert(offsetof(WormMoveData, maxAttainSpeed) == 0x8);
static_assert(offsetof(WormMoveData, accel1) == 0xC);
static_assert(offsetof(WormMoveData, accel2) == 0x10);
static_assert(offsetof(WormMoveData, decelAccel) == 0x14);
static_assert(offsetof(WormMoveData, decelInterp) == 0x18);
static_assert(offsetof(WormMoveData, rotColCheckWidth) == 0x1C);
static_assert(offsetof(WormMoveData, groundCheckMode0Ref) == 0x20);
static_assert(offsetof(WormMoveData, groundCheckMode1Ref) == 0x24);
static_assert(sizeof(WormMoveData) == 0x28);

}  // namespace gamecore
