#pragma once
#include "player_common_decls.h"

namespace gamecore {

// Exact port of getPlayerGrip (PREVIEW GAMECORE 0x4011B5D8)
// return *(float*)(.bss+0x49F8);
// UPGRADED: mods -- getPlayerGrip is hookable
//   That cell is `player_initstate_grip_cur`; Ghidra rendered the lost HI16 reloc as `fRam00000000`.
inline float getPlayerGrip() {
    AOM_MOD_HOOK(getPlayerGrip);
    return player_initstate_grip_cur;
}

// Exact port of setPlayerGrip (RETAIL GAMECORE 0x4011EAC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B5E8 -- max grip is work 0x0C, not 0x0D + 0x0E
// UPGRADED: mods -- setPlayerGrip is hookable
inline void setPlayerGrip(float val) {
    AOM_MOD_HOOK(setPlayerGrip, val);
    float result;
    if (_gameFWorkChk(0x0c) < val) {
        result = _gameFWorkChk(0x0c);
    } else {
        result = 0.0f;
        if (!(val < 0.0f))
            result = val;
    }
    player_initstate_grip_cur = result;
    setgrip(::vu0::ps2_div(result, _gameFWorkChk(0x0c)));
}

// Exact port of addPlayerGrip (RETAIL GAMECORE 0x4011EB40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B690 -- the max grip is work 0x0C alone, read once per use
// UPGRADED: mods -- addPlayerGrip is hookable
inline void addPlayerGrip(float amount) {
    AOM_MOD_HOOK(addPlayerGrip, amount);
    float val = player_initstate_grip_cur + amount;  // add.s f20,f0,f12 in the jal delay slot
    float result;
    if (_gameFWorkChk(0x0c) < val) {   // c.olt.s f0,f20 ; bc1f (plain)
        result = _gameFWorkChk(0x0c);  // recomputed
    } else {
        float clamped = 0.0f;  // mtc1 zero,f1
        if (!(val < 0.0f))
            clamped = val;  // bc1fl + nullifiable delay slot
        result = clamped;
    }
    player_initstate_grip_cur = result;                    // jal delay slot
    setgrip(::vu0::ps2_div(result, _gameFWorkChk(0x0c)));  // div.s f12 ; j setgrip
}

// Exact port of setPlayerMaxGrip (RETAIL GAMECORE 0x4011EBE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B780 -- clamps to [100, 700] and sets work 0x0C (preview set 0x0D unclamped)
// UPGRADED: mods -- setPlayerMaxGrip is hookable
inline void setPlayerMaxGrip(float val) {
    AOM_MOD_HOOK(setPlayerMaxGrip, val);
    float v = 700.0f;    // 0x442F0000
    if (!(v < val)) {    // c.olt.s f0,f12 ; bc1t
        v = 100.0f;      // 0x42C80000
        if (!(val < v))  // bc1fl + nullifiable delay slot
            v = val;
    }
    ::gamecore::_gameFWorkSet(0x0c, v);  // tail call
}

// ---------------------------------------------------------------------------
// Attack-power free functions
// ---------------------------------------------------------------------------

// PS2 global for attack power — GAMECORE anon .bss + 0x4A00.
// Distinct from the grip cell (+0x49F8): both are sect=11 .bss LO16 addends behind `lui v0,0x0000`, which Ghidra rendered as fRam00000000.
extern float gPlayerAttackPowerAccum;  // GAMECORE .bss+0x4A00 (link_globals.cpp:299)

// Exact port of resetAttackPower (PREVIEW GAMECORE 0x4011B938): *(.bss+0x4A00) = 0.
// UPGRADED: mods -- resetAttackPower is hookable
// The store is an integer `sw zero`, bit-identical to +0.0f.
inline void resetAttackPower() {
    AOM_MOD_HOOK(resetAttackPower);
    gPlayerAttackPowerAccum = 0.0f;
}

// Exact port of getNowPower (RETAIL GAMECORE 0x4011ED80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B968 -- the scale is work 0x0C alone (preview 0x0D + 0x0E)
// UPGRADED: mods -- getNowPower is hookable
// The binary divides by 100.0f (div.s on 0x42C80000); `* 0.01f` is numerically different.
inline float getNowPower() {
    AOM_MOD_HOOK(getNowPower);
    return gPlayerAttackPowerAccum * (_gameFWorkChk(0x0c) / 100.0f);
}

// Exact port of getNowPowerRatio (RETAIL GAMECORE 0x4011EDC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B9C0 -- the scale is work 0x0C alone (preview 0x0D + 0x0E)
// UPGRADED: mods -- getNowPowerRatio is hookable
// Both scalings are div.s by 100.0f (NOT `* 0.01f`).
inline float getNowPowerRatio() {
    AOM_MOD_HOOK(getNowPowerRatio);
    return gPlayerAttackPowerAccum * (_gameFWorkChk(0x0c) / 100.0f) / 100.0f;
}

// Exact port of setFullPower (PREVIEW GAMECORE 0x4011BA20)
// UPGRADED: mods -- setFullPower is hookable
// ENTRY IS PREVIEW 0x4011BA20
// swc1 = float store (contrast resetAttackPower's integer `sw zero`).
inline void setFullPower() {
    AOM_MOD_HOOK(setFullPower);
    gPlayerAttackPowerAccum = 100.0f;
}

inline float getPlayerMaxHp();
inline void setPlayerHp(float hp);

// Exact port of playerFullPowerAndHpShift (RETAIL GAMECORE 0x4017C020)
// Name invented: not in the binary
// UPGRADED: mods -- playerFullPowerAndHpShift is hookable
inline void playerFullPowerAndHpShift() {
    AOM_MOD_HOOK(playerFullPowerAndHpShift);
    setFullPower();
    setPlayerHp(getPlayerMaxHp());
}

// Exact port of getPlayerO2 (PREVIEW GAMECORE 0x4011B8B0).
// UPGRADED: mods -- getPlayerO2 is hookable
inline float getPlayerO2() {
    AOM_MOD_HOOK(getPlayerO2);
    // sect 5 base 0x40208DF0 + addend 0x9BC.
    return playerO2();
}

// Exact port of setPlayerO2 (PREVIEW GAMECORE 0x4011B8C0).
// UPGRADED: mods -- setPlayerO2 is hookable
// Two ordered compares: a NaN fails both and is stored through unchanged; std::min/max would not reproduce that.
inline void setPlayerO2(float value) {
    AOM_MOD_HOOK(setPlayerO2, value);
    // sect 5 base 0x40208DF0 + addend 0x9BC.
    float* const cell = &playerO2();
    float out;
    if (100.0f < value) {
        out = 100.0f;
    } else if (value < 0.0f) {
        out = 0.0f;
    } else {
        out = value;  // also the NaN path: neither ordered compare is true
    }
    *cell = out;
}

// Exact port of addPlayerO2 (PREVIEW GAMECORE 0x4011B8F0).
// UPGRADED: mods -- addPlayerO2 is hookable
// The clamp applies to the sum, with setPlayerO2's NaN behaviour.
inline void addPlayerO2(float delta) {
    AOM_MOD_HOOK(addPlayerO2, delta);
    // sect 5 base 0x40208DF0 + addend 0x9BC.
    float* const cell = &playerO2();
    const float sum = *cell + delta;
    float out;
    if (100.0f < sum) {
        out = 100.0f;
    } else if (sum < 0.0f) {
        out = 0.0f;
    } else {
        out = sum;  // also the NaN path
    }
    *cell = out;
}

extern float player_initstate_hp_cur;                 // GAMECORE .bss + 0x49FC (HP current)
float gStatGetPlayerAccessoriesDamgeRaitoToPlayer();  // 0x40116D78
float getPlayerHp();                                  // 0x4011B2B8
float getPlayerMaxHp();                               // 0x4011B4A8
inline void playerlifebar_sethp(float hp);            // 0x401AA7C8, player_lifebar.h
// ---------------------------------------------------------------------------------------------

// Exact port of addPlayerHp (RETAIL GAMECORE 0x4011E8A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B360 -- the cap is fwork 11 alone (preview added the fruits bonus,
// fwork 12)
// UPGRADED: mods -- addPlayerHp is hookable
inline void addPlayerHp(float delta) {
    AOM_MOD_HOOK(addPlayerHp, delta);
    if (delta < 0.0f) {
        delta *= gStatGetPlayerAccessoriesDamgeRaitoToPlayer();
    }
    const float candidate = player_initstate_hp_cur + delta;
    const float maxHp = _gameFWorkChk(0x0b);
    float result;
    if (maxHp < candidate) {
        result = _gameFWorkChk(0x0b);  // recomputed
    } else {
        float clamped = 0.0f;
        if (!(candidate < 0.0f))
            clamped = candidate;
        result = clamped;
    }
    player_initstate_hp_cur = result;
    // Read back AFTER the store -- the delay-slot ordering is load-bearing.
    playerlifebar_sethp(::vu0::ps2_div(getPlayerHp(), getPlayerMaxHp()));
}

}  // namespace gamecore
