#pragma once

#include <cstddef>
#include <cstdint>

// A `_LwsorientRes` sheet record (0x2C, refs at 4..0x24). initType17ResourceBindings hands each ref slot's
// address to the *ByName lookup of the binding type that names it.
namespace manager {

struct LwsorientRes {
    std::uint8_t pad00[0x4];
    std::uint32_t animationDefs;        // getAnimationDefByName  // guess
    std::uint32_t layoutObjDefs;        // SearchLayoutObjDefByName  // guess
    std::uint32_t particleEffects;      // get_particle_effect_id_by_name  // guess
    std::uint32_t damageDefs;           // GetDamageDefByName  // guess
    std::uint32_t windEffects;          // get_wind_effect_data  // guess
    std::uint32_t cameraLwsAnimations;  // get_camera_lws_animation_parameter_by_name  // guess
    std::uint32_t cameraRegions;        // get_camera_region_resource_id_by_name  // guess
    std::uint32_t effectParticles;      // GetAnimationEffectDefByName, kAnimTrackEffectParticle  // guess
    std::uint32_t effectSes;            // GetAnimationEffectDefByName, kAnimTrackEffectSe  // guess
    std::uint8_t pad28[0x4];
};
static_assert(offsetof(LwsorientRes, animationDefs) == 0x04);
static_assert(offsetof(LwsorientRes, layoutObjDefs) == 0x08);
static_assert(offsetof(LwsorientRes, particleEffects) == 0x0C);
static_assert(offsetof(LwsorientRes, damageDefs) == 0x10);
static_assert(offsetof(LwsorientRes, windEffects) == 0x14);
static_assert(offsetof(LwsorientRes, cameraLwsAnimations) == 0x18);
static_assert(offsetof(LwsorientRes, cameraRegions) == 0x1C);
static_assert(offsetof(LwsorientRes, effectParticles) == 0x20);
static_assert(offsetof(LwsorientRes, effectSes) == 0x24);
static_assert(offsetof(LwsorientRes, pad28) == 0x28);
static_assert(sizeof(LwsorientRes) == 0x2C);

}  // namespace manager
