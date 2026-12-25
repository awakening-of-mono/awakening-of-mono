#include "particle_batch.h"
#include "particle_effect_struct.h"
#include "../sprite/sprite_menu_layer_struct.h"

// Exact port of particleOnOff (PREVIEW MANAGER 0x40288b48):
// UPGRADED: mods -- particleOnOff is hookable
inline uint64_t particleOnOff(intptr_t particleHandle, uint64_t unusedA1, uint64_t flag) {
    AOM_MOD_HOOK(particleOnOff, particleHandle, unusedA1, flag);
    if (particleHandle == 0) {
        return 0;
    }

    uint64_t emitterId = KickParticleGetResourceId(static_cast<int>(particleHandle));
    return set_generate_particle_flag(unusedA1, emitterId, static_cast<int32_t>(flag));
}

// Exact port of SpriteMenuIsFadeCheckSelectLayer (RETAIL MANAGER 0x40294658)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F008 -- no selected layer reads layer 0, 0x44-byte layers
// UPGRADED: mods -- SpriteMenuIsFadeCheckSelectLayer is hookable
inline int32_t SpriteMenuIsFadeCheckSelectLayer(uint8_t* param) {
    AOM_MOD_HOOK(SpriteMenuIsFadeCheckSelectLayer, param);
    namespace pm = ::kernel::ps2mem;
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));
    const ::manager::SpriteMenuClass* const cls =
        pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteMenuObj
            ? &pm::ps2ptr<::manager::ScriptSpriteMenuObj>(o)->spriteMenu90
            : pm::ps2ptr<::manager::SpriteMenuClass>(0u);
    const int32_t sel = cls->selectLayer;
    const uint32_t layer = cls->layers.addr + (sel == -1 ? 0u : static_cast<uint32_t>(sel) * 68u);
    const ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    const int32_t type = static_cast<int32_t>(pm::ps2ptr<::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);
    const float* const field = (type == 2 || type == 3)   ? &lay->posX
                               : (type == 1 || type == 4) ? &lay->posY
                                                          : &lay->fade;
    return lay->fadeTarget == *field ? 0 : 1;
}

// Exact port of set_generate_particle_flag (PREVIEW MANAGER 0x402b9138):
// UPGRADED: mods -- set_generate_particle_flag is hookable
inline bool set_generate_particle_flag(uint64_t unreadA0, uint64_t emitterId, int32_t value) {
    AOM_MOD_HOOK(set_generate_particle_flag, unreadA0, emitterId, value);
    int64_t effect = get_particle_emitter_from_emitter_id(static_cast<int32_t>(emitterId));
    ::manager::ParticleEmitter* const effectObj = reinterpret_cast<::manager::ParticleEmitter*>(effect);
    if (effect != 0) {
        effectObj->generateFlag = value;
    }
    return effect != 0;
}

// Exact port of create_particle_effect_lod (PREVIEW MANAGER 0x402b94f0):
// UPGRADED: mods -- create_particle_effect_lod is hookable
inline void* create_particle_effect_lod() {
    AOM_MOD_HOOK(create_particle_effect_lod);
    void* ptr = malloc_from_root_partition(0x140);
    int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ptr));
    ::manager::ParticleEffectLod* const baseObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(base));

    // Clear fields at +0xd0 through +0xdc
    baseObj->effectCount = 0;
    baseObj->effects.addr = 0;
    baseObj->sheet.addr = 0;
    baseObj->polygonScaled = 0;

    // Initialize identity matrix at +0xe0
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(baseObj->polygonScaleRotation));

    return ptr;
}

}  // namespace manager
