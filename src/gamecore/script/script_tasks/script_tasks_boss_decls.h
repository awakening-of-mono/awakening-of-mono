#pragma once
#include "script_tasks_point_decls.h"

namespace gamecore {

extern void scrRun();
extern float& gcGameInvDelta;  // update parameter constant
//
extern std::int32_t& g_bossRootScriptGate;  // GAMECORE 0x4020A348
extern std::int32_t bossStatGetActiveBoss();
extern std::int32_t bossStatBootChk();
extern intptr_t gStatGetGObjAdrs(uint32_t param);
extern void _gameFlagSet(int bit_index);
extern void allResetLineAttr(intptr_t scrWork);
extern void setEventLineAttr(uint64_t unused, int16_t lineId, uint32_t attrBits);
extern void unsetEventLineAttr(uint64_t unused, int16_t lineId, uint32_t attrBits);
extern void execSCRBaseFunc(void* param1, void* funcIdPtr);

// Global addresses from decompilation
constexpr intptr_t GAMECORE_TIME_SCALE_PTR =
    cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, gameDelta);  // gcGlobalVar+0x180
// The four below are unresolved; resolve each from its own caller when one appears.
constexpr intptr_t kStCollisionaliasAddr =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_collisionalias);
}  // namespace gamecore
