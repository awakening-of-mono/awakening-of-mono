#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getSightOnRevCntrlUD (PREVIEW GAMECORE 0x40109D20).
// UPGRADED: mods -- getSightOnRevCntrlUD is hookable
inline void* getSightOnRevCntrlUD() {
    AOM_MOD_HOOK(getSightOnRevCntrlUD);
    return reinterpret_cast<void*>(&sightOnReverseCntrlUD());
}

// Exact port of getSightOnAngleVelRatio (PREVIEW GAMECORE 0x40109D30).
// UPGRADED: mods -- getSightOnAngleVelRatio is hookable
inline void* getSightOnAngleVelRatio() {
    AOM_MOD_HOOK(getSightOnAngleVelRatio);
    return reinterpret_cast<void*>(&sightOnAngleVelRatio());
}

// Exact port of getFreeModeRevControlLR (PREVIEW GAMECORE 0x40109D40).
// UPGRADED: mods -- getFreeModeRevControlLR is hookable
inline void* getFreeModeRevControlLR() {
    AOM_MOD_HOOK(getFreeModeRevControlLR);
    return reinterpret_cast<void*>(&freeCameraReverseCntrlLR());
}

// Exact port of getFreeModeRevControlUD (PREVIEW GAMECORE 0x40109D50).
// UPGRADED: mods -- getFreeModeRevControlUD is hookable
inline void* getFreeModeRevControlUD() {
    AOM_MOD_HOOK(getFreeModeRevControlUD);
    return reinterpret_cast<void*>(&freeCameraReverseCntrlUD());
}

// Exact port of getFreeModeRevAngleVelRatio (PREVIEW GAMECORE 0x40109D60).
// UPGRADED: mods -- getFreeModeRevAngleVelRatio is hookable
inline void* getFreeModeRevAngleVelRatio() {
    AOM_MOD_HOOK(getFreeModeRevAngleVelRatio);
    return reinterpret_cast<void*>(&freeCameraAngleVelRatio());
}

}  // namespace gamecore
