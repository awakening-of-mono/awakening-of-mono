#pragma once
#include "scr_functions_decls.h"
#include <cstdint>

namespace gamecore {

// =============================================================================
extern uint32_t* gUnresolvedGC_6cc98_A;  // checkPlayerObjectDistanceCollision: glob for a1 comparison at 0x4016cc98
extern uint32_t* gUnresolvedGC_6cc98_B;  // checkPlayerObjectDistanceCollision: glob for a1 comparison at 0x4016ccac
extern uint32_t* gUnresolvedGC_6cc98_C;  // checkPlayerObjectDistanceCollision: glob for fallback at 0x4016cdb4

extern void* _SCRSetupLWSWithTargetNodeParent(uint32_t animObjDef, uint32_t targetObj,
                                              int32_t nodeParentDef);  // 0x4013CC60
extern void updateOmakeDisplayVisibility(uintptr_t aiWork);            // 0x4016CF70
extern void SCRSetupArrow1ByPlayer2(std::int32_t objHandle, uint32_t state, uint8_t* direction, uint8_t* position);
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* worldP);
}  // namespace gamecore
