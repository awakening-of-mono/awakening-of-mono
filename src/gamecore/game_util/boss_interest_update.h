#pragma once
#include "game_util_decls.h"
#include "../effects/death_tentacle_work_struct.h"

inline int computeSteeringBlendWeights(std::uint8_t* obj);  // 0x40143C68, camera/init_mesh_table_planes.h

namespace gamecore {

// --- Custom Boss Interest Position ---

// Exact port of GAMEUTIL_set_custom_boss_interest_position (PREVIEW GAMECORE 0x40109280)
// UPGRADED: mods -- GAMEUTIL_set_custom_boss_interest_position is hookable
inline void GAMEUTIL_set_custom_boss_interest_position(const float* position) {
    AOM_MOD_HOOK(GAMEUTIL_set_custom_boss_interest_position, position);
    // PS2 quadword copy (128-bit): 40109280 lq v1,0(a0) / 40109290 sq v1,0(v0).
    // Same raw-address spelling the consumer at 0x401077EC already uses, so both bind to
    // the one PS2 cell rather than to two host arrays.
    float* const dst =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::customBossInterestPosition));
    dst[0] = position[0];
    dst[1] = position[1];
    dst[2] = position[2];
    dst[3] = position[3];
}

inline void runDeathTentacleChain(uint32_t* tentacle);  // 0x4014A118, boss/boss_ai_script.h

// Exact port of jumpToRunDeathTentacleChain (RETAIL GAMECORE 0x4014A6E8), unnamed FUN_4014a6e8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144BA0 -- the same stub; a0 = 0x4014A118, passed as its host body
// UPGRADED: mods -- jumpToRunDeathTentacleChain is hookable
inline void jumpToRunDeathTentacleChain(uint8_t* nodeWork) {
    AOM_MOD_HOOK(jumpToRunDeathTentacleChain, nodeWork);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::gamecore::runDeathTentacleChain), nodeWork);
}

// Exact port of waitOwnerThenLoopUpdate (RETAIL GAMECORE 0x4014A720)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144C38 -- the same 22 instructions at the retail address
// UPGRADED: mods -- waitOwnerThenLoopUpdate is hookable
inline void waitOwnerThenLoopUpdate(std::uint8_t* nodeWork) {
    AOM_MOD_HOOK(waitOwnerThenLoopUpdate, nodeWork);
    ::gamecore::DeathTentacleNodeWork* const nodeWorkObj =
        reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeWork);
    const ::gamecore::DeathTentacleWork* const owner = nodeWorkObj->owner.get();
    while (owner->chainReady == 0) {
        ::nico::scrRunM(1);  // 40144c60
    }
    while (true) {
        const int v = ::computeSteeringBlendWeights(nodeWork);       // 40144c78
        nodeWorkObj->interestCount = static_cast<std::uint32_t>(v);  // 40144c88 (delay slot)
        ::nico::scrRunM(1);                                          // 40144c84
    }
}

// Exact port of jumpToWaitOwnerThenLoopUpdate (RETAIL GAMECORE 0x4014A6C8), unnamed FUN_4014a6c8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144B58 -- the same stub; a0 = 0x4014A720, passed as its host body
// UPGRADED: mods -- jumpToWaitOwnerThenLoopUpdate is hookable
inline void jumpToWaitOwnerThenLoopUpdate(std::uint8_t* nodeWork) {
    AOM_MOD_HOOK(jumpToWaitOwnerThenLoopUpdate, nodeWork);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::gamecore::waitOwnerThenLoopUpdate), nodeWork);
}

}  // namespace gamecore
