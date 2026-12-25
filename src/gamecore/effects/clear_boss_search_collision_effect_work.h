#pragma once

// Exact port of clearBossSearchCollisionEffectWork (PREVIEW GAMECORE 0x401AF3D0), unnamed FUN_401af3d0
// Name invented: not in the binary
// UPGRADED: mods -- clearBossSearchCollisionEffectWork is hookable
// Particle emitter release callback (boot_particle_emitter a2 at 0x401ACF28); a0 = the
// boss_search_collision_effect work, a PS2 address.
inline void clearBossSearchCollisionEffectWork(uint32_t workAddr) {
    AOM_MOD_HOOK(clearBossSearchCollisionEffectWork, workAddr);
    *::kernel::ps2mem::ps2ptr<uint32_t>(workAddr) = 0;
}
