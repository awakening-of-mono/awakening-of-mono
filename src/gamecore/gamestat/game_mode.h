#pragma once

#include <cstdint>
#include <cstring>
#include "player_accessory_entry_struct.h"

#include "../gameflow/game_mode.h"

namespace gamecore {

// --- Game Object Display ---

constexpr int GOBJ_DISP_FLAGS_OFFSET = 0x10;

// Exact port of gStatGObjDispOff (PREVIEW GAMECORE 0x40116C08)
//   *(uint*)(obj + 0x10) &= ~1;

// Exact port of gStatGObjDispChk (PREVIEW GAMECORE 0x40116C20)
//   return *(uint*)(obj + 0x10) & 1;

// Exact port of gStatGObjDispOn (PREVIEW GAMECORE 0x40116BF8).
// UPGRADED: mods -- gStatGObjDispOn is hookable
inline void gStatGObjDispOn(int32_t obj) {
    AOM_MOD_HOOK(gStatGObjDispOn, obj);
    *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)) + GOBJ_DISP_FLAGS_OFFSET) |= 1u;
}

// Exact port of gStatGObjDispOff (PREVIEW GAMECORE 0x40116C08).
// UPGRADED: mods -- gStatGObjDispOff is hookable
inline void gStatGObjDispOff(int32_t obj) {
    AOM_MOD_HOOK(gStatGObjDispOff, obj);
    *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)) + GOBJ_DISP_FLAGS_OFFSET) &= ~1u;
}

// Exact port of gStatGObjDispChk (PREVIEW GAMECORE 0x40116C20).
// UPGRADED: mods -- gStatGObjDispChk is hookable
inline std::int32_t gStatGObjDispChk(int32_t obj) {
    AOM_MOD_HOOK(gStatGObjDispChk, obj);
    return static_cast<std::int32_t>(
        *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)) + GOBJ_DISP_FLAGS_OFFSET) & 1u);
}

// --- Accessories damage ratio ---

// Exact port of gStatGetPlayerAccessoriesDamgeRaitoToPlayer (PREVIEW GAMECORE 0x40116D78)
// ...ToBoss.

// --- gStatGetOmakeStatAdrs ---

bool aom_netWearPowerless();  // link/bridges/net_world.h

// Exact port of gStatGetPlayerAccessoriesDamgeRaitoToPlayer (PREVIEW GAMECORE 0x40116D78)
// UPGRADED: online -- 1 while the host keeps masks and cloaks to their looks
// UPGRADED: mods -- gStatGetPlayerAccessoriesDamgeRaitoToPlayer is hookable
inline float gStatGetPlayerAccessoriesDamgeRaitoToPlayer() {
    AOM_MOD_HOOK(gStatGetPlayerAccessoriesDamgeRaitoToPlayer);
    if (aom_netWearPowerless())
        return 1.0f;
    const uint32_t slotA = playerAccessoryCurA();
    const uint32_t slotB =
        *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::gamecore::playerAccessoryCurB));

    float result = 1.0f;                                             // 40116d7c/d80 lui at,0x3f80; mtc1
    if (slotA != 0) {                                                // 40116d88 bnel v0,zero
        result =
            ::kernel::ps2mem::ps2ptr<const PlayerAccessoryEntry>(slotA)->damageRatioToPlayer;  // 40116d8c lwc1 f0,8(v0)
    }
    if (slotB != 0) {                                                 // 40116d98 beq v0,zero
        result *= ::kernel::ps2mem::ps2ptr<const PlayerAccessoryEntry>(slotB)->damageRatioToPlayer;  // 40116da0/da4
    }
    return result;  // 40116dac mov.s f0,f1
}

// Exact port of gStatGetPlayerAccessoriesDamgeRaitoToBoss (PREVIEW GAMECORE 0x40116DB0)
// UPGRADED: online -- 1 while the host keeps masks and cloaks to their looks
// UPGRADED: mods -- gStatGetPlayerAccessoriesDamgeRaitoToBoss is hookable
inline float gStatGetPlayerAccessoriesDamgeRaitoToBoss() {
    AOM_MOD_HOOK(gStatGetPlayerAccessoriesDamgeRaitoToBoss);
    if (aom_netWearPowerless())
        return 1.0f;
    const uint32_t slotA = playerAccessoryCurA();
    const uint32_t slotB =
        *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::gamecore::playerAccessoryCurB));

    float result = 1.0f;                                               // 40116db4/db8 lui at,0x3f80; mtc1
    if (slotA != 0) {                                                  // 40116dc0 bnel v0,zero
        result = ::kernel::ps2mem::ps2ptr<const PlayerAccessoryEntry>(slotA)->damageRatioToBoss;  // 40116dc4
    }
    if (slotB != 0) {                                                   // 40116dd0 beq v0,zero
        result *= ::kernel::ps2mem::ps2ptr<const PlayerAccessoryEntry>(slotB)->damageRatioToBoss;  // 40116dd8/ddc
    }
    return result;  // 40116de4 mov.s f0,f1
}
// Exact port: return 0;
// (Returns null pointer — omake stat not stored in gStat?)

// --- gStatStartTimeAttack ---
// Exact port: state = 2; SetTimeAttackTimeFlag(1);
// (Already in time_attack.h)

// --- gStatStopTimeAttack ---
// Exact port: state = 3; SetTimeAttackTimeFlag(0);

// --- pauseEventDemoManger ---

}  // namespace gamecore

#include "../demo/demo_common.h"
// === end transitional wrapper ===
