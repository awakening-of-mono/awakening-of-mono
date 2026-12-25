#pragma once
// Pure body fragment - namespace / includes provided by collision_and_character/character_collision.h.

// Exact port of dispCollisionKeepAreaFlag (PREVIEW MANAGER 0x40243b18):
// UPGRADED: mods -- dispCollisionKeepAreaFlag is hookable
//   Returns constant pointer 0x4031009c.
//   Likely points to global data structure or lookup table.
inline void* dispCollisionKeepAreaFlag() {
    AOM_MOD_HOOK(dispCollisionKeepAreaFlag);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::manager::collisionKeepAreaDispFlag));
}
