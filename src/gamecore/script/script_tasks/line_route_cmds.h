#pragma once

#include "script_tasks_boss_decls.h"

namespace gamecore {
// Exact port of SCRFuncLineSetRoute (RETAIL GAMECORE 0x40216718)
// retail-only
// UPGRADED: mods -- SCRFuncLineSetRoute is hookable
inline void SCRFuncLineSetRoute(intptr_t param1, int16_t lineId) {
    AOM_MOD_HOOK(SCRFuncLineSetRoute, param1, lineId);
    intptr_t scrWork = reinterpret_cast<intptr_t>(getSCRDataCtrlWork(reinterpret_cast<void*>(param1)));
    setEventLineAttr(scrWork, lineId, 2);
}

inline void setSearchRouteMaxAngle(uint8_t* work, float angle);
// Exact port of SCRFuncSetNextRouteMaxAngle (RETAIL GAMECORE 0x40216670)
// retail-only
// UPGRADED: mods -- SCRFuncSetNextRouteMaxAngle is hookable
inline void SCRFuncSetNextRouteMaxAngle(intptr_t param1, float angle) {
    AOM_MOD_HOOK(SCRFuncSetNextRouteMaxAngle, param1, angle);

    intptr_t scrWork = reinterpret_cast<intptr_t>(getSCRDataCtrlWork(reinterpret_cast<void*>(param1)));
    // 0x43340000 = 180.0f, 0x3c8efa35 = PI/180 (degrees -> radians), hex-verified.
    const uint32_t deg180_bits = 0x43340000u;
    const uint32_t deg2rad_bits = 0x3c8efa35u;
    float deg180 = *reinterpret_cast<const float*>(&deg180_bits);
    float deg2rad = *reinterpret_cast<const float*>(&deg2rad_bits);
    float radians = (deg180 - angle) * deg2rad;
    setSearchRouteMaxAngle(reinterpret_cast<uint8_t*>(scrWork), radians);
}

inline void setEventLinePrio(uint64_t unused, int16_t lineId, int16_t priority);
// Exact port of SCRFuncLineSetForcePrio (RETAIL GAMECORE 0x40216778)
// retail-only
// UPGRADED: mods -- SCRFuncLineSetForcePrio is hookable
inline void SCRFuncLineSetForcePrio(intptr_t param1, int16_t lineId) {
    AOM_MOD_HOOK(SCRFuncLineSetForcePrio, param1, lineId);

    intptr_t scrWork = reinterpret_cast<intptr_t>(getSCRDataCtrlWork(reinterpret_cast<void*>(param1)));
    setEventLinePrio(static_cast<uint64_t>(scrWork), lineId, 0x81);
}
}  // namespace gamecore
