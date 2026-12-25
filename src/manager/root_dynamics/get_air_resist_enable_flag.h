#pragma once
// Pure body fragment - namespace / includes provided by collision_and_character/character_collision.h.

// Exact port of getAirResistEnableFlag (PREVIEW MANAGER 0x4025f2f0):
// UPGRADED: mods -- getAirResistEnableFlag is hookable
//   Returns pointer to global data at 0x403105c4.
inline void* getAirResistEnableFlag() {
    AOM_MOD_HOOK(getAirResistEnableFlag);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::manager::airResistEnableFlag));
}
