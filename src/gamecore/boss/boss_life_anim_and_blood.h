#pragma once
#include "boss_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include "../../manager/ui/param_menu_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../effects/blood_particle_struct.h"

extern "C" const float IdentityQuaternion[4];

namespace manager {
inline void SpriteMenuSetAnimParam(int objPtr, int animType, int loopFlag, int force,
                                   float animSpeed);  // sprite/sprite_menu_ops.h
}

namespace gamecore {

// Exact port of boss_life_anim (RETAIL GAMECORE 0x401BF748)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AAA78 -- animates the +4 sprite with type 3 through SpriteMenuSetAnimParam
// UPGRADED: mods -- boss_life_anim is hookable
inline void boss_life_anim(void* bossLifeObj) {
    AOM_MOD_HOOK(boss_life_anim, bossLifeObj);
    if (bossLifeAnimPending() != 0) {
        ::manager::SpriteMenuSetAnimParam(
            static_cast<int>(static_cast<const ::manager::SpriteMenuPartsParam*>(bossLifeObj)->anim), 3, 0, 1, 0.0f);
    }
}

// Exact port of createBossBloodParamMenu (PREVIEW GAMECORE 0x40147AC8)
// UPGRADED: mods -- createBossBloodParamMenu is hookable
// a0 = 0x40209FC0 (HI16/LO16 0x40147ACC/AD4, sect 5), the boss-blood param-menu work; mw[12]
// (0x40147AD8 `lw v0,48(a0)`) is createParamMenu's own already-open flag.  The tail call is
// `j` createParamMenu (R_MIPS_26 import by name, MANAGER 0x402C70F0).
inline void createBossBloodParamMenu() {
    AOM_MOD_HOOK(createBossBloodParamMenu);
    ::manager::ParamMenu* const mw =
        ::kernel::ps2mem::ps2ptr<::manager::ParamMenu>(static_cast<std::uint32_t>(cell::gamecore::bossBloodParamMenu));
    if (mw->isOpen != 0)
        return;                         // 40147ad8/dc
    ::manager::createParamMenu(mw, 0);  // 40147ae8 j, a1 = 0
}

extern int32_t& g_bloodParticleCount;  // GAMECORE .data 0x40209E2C

// Exact port of effect_blood_frame (RETAIL GAMECORE 0x4014D650)
// UPGRADED: mods -- effect_blood_frame is hookable
inline void effect_blood_frame(uint8_t* particles, int textureBase) {
    AOM_MOD_HOOK(effect_blood_frame, particles, textureBase);
    using namespace vu0;

    // 0x4014D6D0 reloads the count every pass.
    for (int i = 0; i < g_bloodParticleCount; i++) {
        uint8_t* particle = particles + i * 0x30;

        const uint32_t texturePtr = reinterpret_cast<const ::gamecore::BloodParticle*>(particle)->texturePtr;
        if (texturePtr == 0)
            continue;

        // vadd/vmax/vmini are .xyz (0x4014D684/88/9C): the alpha lane is never stepped or clamped,
        // although +0x1C (the delta's w) is non-zero -- effect_blood_set leaves the alpha byte there.
        vec4f color = load(particle);
        color = vmove_xyz(color,
                          vadd(color, load(reinterpret_cast<const ::gamecore::BloodParticle*>(particle)->colorDelta)));
        color = vmove_xyz(color, vmax(color, VF00));
        // pceqw + psrlw 24 give 0xFF per lane; vitof0.xyz makes 255.0.
        color = vmove_xyz(color, vmini(color, vec4f{255.0f, 255.0f, 255.0f, 255.0f}));
        store(particle, color);

        // vftoi0.xyzw + ppach + ppacb: the low byte of each lane, x in the lowest.
        const vec4i c = vftoi0(color);
        const uint32_t packed = (static_cast<uint32_t>(c.x) & 0xFFu) | ((static_cast<uint32_t>(c.y) & 0xFFu) << 8) |
                                ((static_cast<uint32_t>(c.z) & 0xFFu) << 16) |
                                ((static_cast<uint32_t>(c.w) & 0xFFu) << 24);
        *::kernel::ps2mem::ps2ptr<uint32_t>(
            static_cast<std::uint32_t>(texturePtr + static_cast<uint32_t>(textureBase))) = packed;

        const int32_t lifetime = reinterpret_cast<::gamecore::BloodParticle*>(particle)->lifetime - 1;
        reinterpret_cast<::gamecore::BloodParticle*>(particle)->lifetime = lifetime;
        if (lifetime <= 0)
            reinterpret_cast<::gamecore::BloodParticle*>(particle)->texturePtr = 0;
    }
}

}  // namespace gamecore
