#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../particle/particle_effect_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Forward declarations

// Forward declarations for external functions

}  // namespace manager

// Exact port of get_polygon_scale_rotation_matrix (PREVIEW MANAGER 0x402b9950):
namespace manager {
void get_polygon_scale_rotation_matrix(uint8_t* obj);
}  // namespace manager

namespace manager {

// Exact port of computeFadeScaleFactor (PREVIEW MANAGER 0x402BB8A8)
// Name invented: not in the binary
// UPGRADED: mods -- computeFadeScaleFactor is hookable
inline float computeFadeScaleFactor(const ParticleRecord* particle) {
    AOM_MOD_HOOK(computeFadeScaleFactor, particle);
    float currentVal = particle->age;
    float threshold1 = particle->fadeInTime;

    if (currentVal < threshold1) {
        float scale = particle->invFadeInTime;
        return currentVal * scale;
    }

    float threshold2 = particle->fadeOutStart;
    if (threshold2 <= currentVal) {
        float maxVal = particle->life;
        float inverseScale = particle->invFadeOutTime;
        return (maxVal - currentVal) * inverseScale;
    }

    return 1.0f;
}

inline void setEffectAlphaFromFade(int emitterAddr, int lodAddr);  // defined below in this file

// Exact port of setupEffectRenderState (PREVIEW MANAGER 0x402BB8F8)
// Name invented: not in the binary
// UPGRADED: mods -- setupEffectRenderState is hookable

inline void setupEffectRenderState(uint64_t emitter, int effect, uint64_t lod) {
    AOM_MOD_HOOK(setupEffectRenderState, emitter, effect, lod);
    glBegin(8);
    glDisable(9);
    glEnable(3);
    glEnable(0);
    glEnable(7);
    glDisable(8);
    glEnable(4);
    glEnable(1);

    int currentDC = ::kernel::iosGetCurrentDC();  // 0x40012318
    int64_t combinedValue =
        static_cast<int64_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IosDC>(static_cast<std::uint32_t>(currentDC))->zbufWord) |
        0x131000000LL;
    ::manager::glSetReg(::kernel::gsp1::R_ZBUF_1, combinedValue);

    glBlendFuncParticle(static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(effect))->blendFunc));
    glEnd();
    ::manager::gluSetWrapMode(1, 1);
    setEffectAlphaFromFade(emitter, lod);
}

// Exact port of simpleRenderSetup (PREVIEW MANAGER 0x402BB9C0)
// Name invented: not in the binary
// UPGRADED: mods -- simpleRenderSetup is hookable
//   Simplified render setup function (no parameters).
//   Sets render mode 8, configures GS register, sets params 0/3/4, finalizes.
inline void simpleRenderSetup() {
    AOM_MOD_HOOK(simpleRenderSetup);
    glBegin(8);

    int currentDC = ::kernel::iosGetCurrentDC();  // 0x40012318
    uint32_t gsValue = static_cast<uint32_t>(
                           ::kernel::ps2mem::ps2ptr<::kernel::IosDC>(static_cast<std::uint32_t>(currentDC))->zbufWord) |
                       0x31000000U;
    ::manager::glSetReg(::kernel::gsp1::R_ZBUF_1, static_cast<int64_t>(gsValue));

    glDisable(0);
    glDisable(3);
    glDisable(4);
    glEnd();
}

// Exact port of setEffectAlphaFromFade (PREVIEW MANAGER 0x402BBE68)
// Name invented: not in the binary
// UPGRADED: mods -- setEffectAlphaFromFade is hookable
inline void setEffectAlphaFromFade(int emitterAddr, int lodAddr) {
    AOM_MOD_HOOK(setEffectAlphaFromFade, emitterAddr, lodAddr);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterAddr));
    ::manager::ParticleEffectLod* const lod =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodAddr));
    // Copy vec4 from emitter+0x10
    uint32_t vec4[4];
    vec4[0] = reinterpret_cast<uint32_t&>(emitter->position[0]);
    vec4[1] = reinterpret_cast<uint32_t&>(emitter->position[1]);
    vec4[2] = reinterpret_cast<uint32_t&>(emitter->position[2]);
    vec4[3] = reinterpret_cast<uint32_t&>(emitter->position[3]);

    // 4010be80 `jal glSetFogFactor` with a0 = sp, the quadword copied above.
    float baseAlpha = ::manager::glSetFogFactor(reinterpret_cast<const float*>(vec4));

    // Apply fade factor from lod+0x24
    float fadeFactor = lod->fogRatio;
    float scaledAlpha = (255.0f - baseAlpha) * fadeFactor;

    // Compute final alpha: 0xff - scaled
    int finalAlpha = 0xff - static_cast<int>(scaledAlpha);

    // Set render alpha
    ::manager::glSetFogFactorDirect(finalAlpha);
}

}  // namespace manager

#include <cstdint>
#include "../render/particle_sprite_includes.h"

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
