#pragma once
#include <cstdint>

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);

namespace gamecore {

// Exact port of CheckSwordIndicateAimPoint (PREVIEW GAMECORE 0x401AF150):
// UPGRADED: mods -- CheckSwordIndicateAimPoint is hookable
// Returns sword-aim-flag cell (0x4020A5B4) if obj is player, else 0.
inline int32_t CheckSwordIndicateAimPoint(uint32_t obj) {
    AOM_MOD_HOOK(CheckSwordIndicateAimPoint, obj);
    if (GAMEUTIL_is_player_obj(obj) == 1) {
        return swordIndicateAimPoint();
    }
    return 0;
}

// Exact port of GetSwordFlareHitPlaneAttribute (PREVIEW GAMECORE 0x401AF180)
// 64-bit load of sword-flare hit-plane attribute (0x4020a508).
// UPGRADED: mods -- GetSwordFlareHitPlaneAttribute is hookable
inline uint64_t GetSwordFlareHitPlaneAttribute() {
    AOM_MOD_HOOK(GetSwordFlareHitPlaneAttribute);
    return swordFlareHitPlaneAttribute();
}

// Exact port of getMinAmbient (PREVIEW GAMECORE 0x401AF190).
// UPGRADED: mods -- getMinAmbient is hookable
// Returns address of minimum-ambient parameter (0x4020A470; values 0.735/1.155/0.735/1.26).
inline void* getMinAmbient() {
    AOM_MOD_HOOK(getMinAmbient);
    return reinterpret_cast<void*>(&swordMinAmbient());
}

// Exact port of getMinAngle (PREVIEW GAMECORE 0x401AF1D0)
// UPGRADED: mods -- getMinAngle is hookable
// Returns 0x4020A480 (reads 0.0 in both builds; neighbors verify across builds).
// Zero is the real datum, not a non-resident indicator.
inline void* getMinAngle() {
    AOM_MOD_HOOK(getMinAngle);
    return reinterpret_cast<void*>(&swordMinAngle());
}

// Exact port of getMaxAmbientWeak (PREVIEW GAMECORE 0x401AF210)
// UPGRADED: mods -- getMaxAmbientWeak is hookable
// Returns 0x4020A490 (holds 0.84); parameter table byte-identical across builds.
inline void* getMaxAmbientWeak() {
    AOM_MOD_HOOK(getMaxAmbientWeak);
    return reinterpret_cast<void*>(&swordMaxAmbientWeak());
}

// Exact port of getMinAngleWeak (PREVIEW GAMECORE 0x401AF240)
// UPGRADED: mods -- getMinAngleWeak is hookable
// Returns 0x4020a49c.
inline void* getMinAngleWeak() {
    AOM_MOD_HOOK(getMinAngleWeak);
    return reinterpret_cast<void*>(&swordMinAngleWeak());
}

// Exact port of getMaxLineAngleWeak (PREVIEW GAMECORE 0x401AF260)
// UPGRADED: mods -- getMaxLineAngleWeak is hookable
// Returns 0x4020A4A4 (holds 90.0, weak-mode line limit).
inline void* getMaxLineAngleWeak() {
    AOM_MOD_HOOK(getMaxLineAngleWeak);
    return reinterpret_cast<void*>(&swordMaxLineAngleWeak());
}

// Exact port of getSwordGlowDistMin (PREVIEW GAMECORE 0x401AF380)
// UPGRADED: mods -- getSwordGlowDistMin is hookable
// Returns 0x4020A584 (holds 3.0, min glow distance).
inline void* getSwordGlowDistMin() {
    AOM_MOD_HOOK(getSwordGlowDistMin);
    return reinterpret_cast<void*>(&swordGlowDistMin());
}

// Exact port of getSwordGlowDistMax (PREVIEW GAMECORE 0x401AF390).
// UPGRADED: mods -- getSwordGlowDistMax is hookable
// Returns 0x4020A588 (holds 5.0, max glow distance).
inline void* getSwordGlowDistMax() {
    AOM_MOD_HOOK(getSwordGlowDistMax);
    return reinterpret_cast<void*>(&swordGlowDistMax());
}

// Exact port of getMaxAmbient (PREVIEW GAMECORE 0x401AF1A0)
// UPGRADED: mods -- getMaxAmbient is hookable
// Returns 0x4020a474 (index [1] of ambient table: 0.735, 1.155, 0.735, 1.26).
inline void* getMaxAmbient() {
    AOM_MOD_HOOK(getMaxAmbient);
    return reinterpret_cast<void*>(&swordMaxAmbient());
}

// Exact port of getMinAmbientLine (PREVIEW GAMECORE 0x401AF1B0)
// UPGRADED: mods -- getMinAmbientLine is hookable
// Returns 0x4020a478 (index [2] of ambient table: 0.735).
inline void* getMinAmbientLine() {
    AOM_MOD_HOOK(getMinAmbientLine);
    return reinterpret_cast<void*>(&swordMinAmbientLine());
}

// Exact port of getMaxAmbientLine (PREVIEW GAMECORE 0x401AF1C0)
// UPGRADED: mods -- getMaxAmbientLine is hookable
// Returns 0x4020a47c (holds 1.26).
inline void* getMaxAmbientLine() {
    AOM_MOD_HOOK(getMaxAmbientLine);
    return reinterpret_cast<void*>(&swordMaxAmbientLine());
}

// Exact port of getMaxAngle (PREVIEW GAMECORE 0x401AF1E0)
// UPGRADED: mods -- getMaxAngle is hookable
// Returns 0x4020a484 (holds 180.0, max angle in degrees).
inline void* getMaxAngle() {
    AOM_MOD_HOOK(getMaxAngle);
    return reinterpret_cast<void*>(&swordMaxAngle());
}

// Exact port of getMaxLineAngle (PREVIEW GAMECORE 0x401AF1F0)
// UPGRADED: mods -- getMaxLineAngle is hookable
// Returns 0x4020A488 (maximum angle for line rendering).
inline void* getMaxLineAngle() {
    AOM_MOD_HOOK(getMaxLineAngle);
    return reinterpret_cast<void*>(&swordMaxLineAngle());
}

// Exact port of getMinAmbientWeak (PREVIEW GAMECORE 0x401AF200)
// UPGRADED: mods -- getMinAmbientWeak is hookable
// Returns 0x4020A48C (contiguous with neighbors: getMaxLineAngle 0x4020A488, next 0x4020A490).
inline void* getMinAmbientWeak() {
    AOM_MOD_HOOK(getMinAmbientWeak);
    // sect 5 base 0x40208DF0 + addend 0x169C.
    return reinterpret_cast<void*>(&swordMinAmbientWeak());
}

// Exact port of getMinAmbientLineWeak (PREVIEW GAMECORE 0x401AF220)
// UPGRADED: mods -- getMinAmbientLineWeak is hookable
// Returns 0x4020A494 (holds 0.63, min of 0.63/0.84 weak-line pair).
inline void* getMinAmbientLineWeak() {
    AOM_MOD_HOOK(getMinAmbientLineWeak);
    return reinterpret_cast<void*>(&swordMinAmbientLineWeak());
}

// Exact port of getMaxAmbientLineWeak (PREVIEW GAMECORE 0x401AF230)
// UPGRADED: mods -- getMaxAmbientLineWeak is hookable
// Returns 0x4020a498 (holds 0.84, max of 0.63/0.84 weak-line pair).
inline void* getMaxAmbientLineWeak() {
    AOM_MOD_HOOK(getMaxAmbientLineWeak);
    return reinterpret_cast<void*>(&swordMaxAmbientLineWeak());
}

// Exact port of getMaxAngleWeak (PREVIEW GAMECORE 0x401AF250)
// UPGRADED: mods -- getMaxAngleWeak is hookable
// Returns 0x4020a4a0 (holds 30.0); parameter table byte-identical across builds.
inline void* getMaxAngleWeak() {
    AOM_MOD_HOOK(getMaxAngleWeak);
    return reinterpret_cast<void*>(&swordMaxAngleWeak());
}

// Exact port of getMaxFogMulVal (PREVIEW GAMECORE 0x401AF270).
// UPGRADED: mods -- getMaxFogMulVal is hookable
// Returns 0x4020a4a8 (holds 1.0).
inline void* getMaxFogMulVal() {
    AOM_MOD_HOOK(getMaxFogMulVal);
    return reinterpret_cast<void*>(&maxFogMulVal());
}

// Exact port of getFogChangeSpeed (PREVIEW GAMECORE 0x401AF280).
// UPGRADED: mods -- getFogChangeSpeed is hookable
// Returns 0x4020a4ac (holds 0.15, one word past getMaxFogMulVal).
inline void* getFogChangeSpeed() {
    AOM_MOD_HOOK(getFogChangeSpeed);
    return reinterpret_cast<void*>(&fogChangeSpeed());
}

// Exact port of getSwordLineWidthMax (PREVIEW GAMECORE 0x401AF290)
// UPGRADED: mods -- getSwordLineWidthMax is hookable
// Returns 0x4020A4B0 (sect 5 base 0x40208DF0 + addend 0x16C0).
inline void* getSwordLineWidthMax() {
    AOM_MOD_HOOK(getSwordLineWidthMax);
    // sect 5 base 0x40208DF0 + addend 0x16C0.
    return reinterpret_cast<void*>(&swordLineWidthMax());
}

// Exact port of getSwordLineChangeSpeed (PREVIEW GAMECORE 0x401AF2A0)
// UPGRADED: mods -- getSwordLineChangeSpeed is hookable
// Returns 0x4020A4B4 (one 4-byte step past getSwordLineWidthMax 0x4020A4B0).
inline void* getSwordLineChangeSpeed() {
    AOM_MOD_HOOK(getSwordLineChangeSpeed);
    // sect 5 base 0x40208DF0 + addend 0x16C4.
    return reinterpret_cast<void*>(&swordLineChangeSpeed());
}

// Exact port of getCollisionGlowSpeed (PREVIEW GAMECORE 0x401AF3A0)
// UPGRADED: mods -- getCollisionGlowSpeed is hookable
// Returns 0x4020a598 (holds 1.0).
inline void* getCollisionGlowSpeed() {
    AOM_MOD_HOOK(getCollisionGlowSpeed);
    return reinterpret_cast<void*>(&collisionGlowSpeed());
}

// Exact port of getCollisionGlowTime (PREVIEW GAMECORE 0x401AF3B0)
// UPGRADED: mods -- getCollisionGlowTime is hookable
// Returns 0x4020a59c (holds 0.05, word after getCollisionGlowSpeed's 1.0).
inline void* getCollisionGlowTime() {
    AOM_MOD_HOOK(getCollisionGlowTime);
    return reinterpret_cast<void*>(&collisionGlowTime());
}

}  // namespace gamecore

#include "../boss/boss_common.h"
// === end transitional wrapper ===
