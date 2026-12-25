#pragma once

#include <cstdint>

#include "../gamestat/game_flags.h"

namespace gamecore {

// Exact port of getPlayerMaxHp (RETAIL GAMECORE 0x4011E9C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B4A8 -- max HP is work 0x0B alone (a tail call), no 0x0C bonus
// UPGRADED: mods -- getPlayerMaxHp is hookable
inline float getPlayerMaxHp() {
    AOM_MOD_HOOK(getPlayerMaxHp);
    return _gameFWorkChk(0x0b);
}

// Exact port of getPlayerMaxGrip (RETAIL GAMECORE 0x4011EBC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B748 -- max grip is work 0x0C alone (a tail call), not 0x0D + 0x0E
// UPGRADED: mods -- getPlayerMaxGrip is hookable
inline float getPlayerMaxGrip() {
    AOM_MOD_HOOK(getPlayerMaxGrip);
    return _gameFWorkChk(0x0c);
}

// HP / grip current values: GAMECORE .bss + 0x49FC / + 0x49F8 (sect=11 LO16 addends behind an unapplied `lui v0,0`).
extern float player_initstate_hp_cur;    // GAMECORE .bss base + 0x49fc
extern float player_initstate_grip_cur;  // GAMECORE .bss base + 0x49f8 (the grip cell)

inline void playerlifebar_sethp(float hp);  // 0x401AA7C8, player_lifebar.h

inline float getPlayerHp();

// Exact port of setPlayerHp (RETAIL GAMECORE 0x4011E820)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B2C8 -- clamps against work 0x0B; the bar ratio reads the stored HP back
// UPGRADED: mods -- setPlayerHp is hookable
inline void setPlayerHp(float hp) {
    AOM_MOD_HOOK(setPlayerHp, hp);
    float result;
    if (_gameFWorkChk(0x0b) < hp) {
        result = _gameFWorkChk(0x0b);
    } else {
        result = 0.0f;
        if (!(hp < 0.0f))
            result = hp;
    }
    player_initstate_hp_cur = result;
    const float cur = getPlayerHp();
    playerlifebar_sethp(::vu0::ps2_div(cur, getPlayerMaxHp()));
}

extern float gPlayerAttackPowerAccum;  // GAMECORE .bss + 0x4a00 (link_globals.cpp:299)

// initPowerWork (GAMECORE 0x4011b928): `sw zero` to .bss+0x4a00, a float cell (its accessors use lwc1/swc1); +0.0f is bit-identical.
inline void initPowerWork() {
    gPlayerAttackPowerAccum = 0.0f;  // 0x4011b930  sw zero,0x4a00(v0)
}

// ---------------------------------------------------------------------------
// getPlayerHp reads the same .bss+0x49FC cell setPlayerHp writes, so it uses the same host storage.
// ---------------------------------------------------------------------------

// Exact port of getPlayerHp (PREVIEW GAMECORE 0x4011B2B8).
// UPGRADED: mods -- getPlayerHp is hookable
inline float getPlayerHp() {
    AOM_MOD_HOOK(getPlayerHp);
    return player_initstate_hp_cur;  // .bss + 0x49FC, the cell setPlayerHp writes
}

// Exact port of _getPlayerHpRatio (PREVIEW GAMECORE 0x4011B430).
// UPGRADED: mods -- _getPlayerHpRatio is hookable
// No zero check: the binary divides unconditionally. Order: current HP first, max HP second.
inline float _getPlayerHpRatio() {
    AOM_MOD_HOOK(_getPlayerHpRatio);
    const float hp = getPlayerHp();        // 4011b438
    const float maxHp = getPlayerMaxHp();  // 4011b440
    return ::vu0::ps2_div(hp, maxHp);      // 4011b450 div.s
}

// Exact port of getPlayerHpRatio (PREVIEW GAMECORE 0x4011B468).
// UPGRADED: mods -- getPlayerHpRatio is hookable
// A separate function, not a wrapper: it re-inlines both calls and the div.s (no jal to _getPlayerHpRatio).
inline float getPlayerHpRatio() {
    AOM_MOD_HOOK(getPlayerHpRatio);
    const float hp = getPlayerHp();               // 4011b470
    const float maxHp = getPlayerMaxHp();         // 4011b478
    return (::vu0::ps2_div(hp, maxHp)) * 100.0f;  // 4011b488 div.s ; 4011b498 mul.s
}

}  // namespace gamecore

namespace gamecore {

float player_initstate_hp_cur = 0.0f;    // GAMECORE .bss + 0x49fc
float player_initstate_grip_cur = 0.0f;  // GAMECORE .bss + 0x49f8

}  // namespace gamecore
