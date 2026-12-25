#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "particle_effect_struct.h"

// Forward declarations for unported dependencies
extern "C" {
// ptclDisplayListGet: allocate render buffer

// computeFadeScaleFactor: compute particle fade/alpha

// transMicroCode: set render mode

// ptclmanBegin: finalize render setup

// ptclmanBuildMatPacket: set texture/material

// ptclmanBuildEnvPacket: set blend mode

// ptclmanEnd: end render batch
}

namespace manager {

// Exact port of particleRenderSetup (RETAIL MANAGER 0x402C5050), unnamed FUN_402b77a8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B77A8 -- microcode 7 (retail table)
// UPGRADED: mods -- particleRenderSetup is hookable
// Streak particles, microcode-7 mode 3: each record's +0x20 quad is the streak's other end --
// testParticleVisibility's run-back point when renderMode+0x1B4 is 0 (a particle it rejects gets
// no record), else the emitter position at +0x10.
inline void particleRenderSetup(::manager::ParticleEmitter* emitter, ::manager::ParticleEffect* effect,
                                ::manager::ParticleEffectLod* lod) {
    AOM_MOD_HOOK(particleRenderSetup, emitter, effect, lod);
    using namespace vu0;
    const bool fromEmitter = effect->streakFromEmitter != 0;

    const ::manager::ParticleRecord* particle = emitter->particles.head.get();                      // s1
    uint8_t* const list = static_cast<uint8_t*>(::manager::ptclDisplayListGet(lod->maxParticles));  // s6
    if (list == nullptr)
        return;

    uint32_t visited = 0, rendered = 0;  // s4, s5
    if (static_cast<const uint32_t>(emitter->particles.count) != 0) {
        uint8_t* rec = list;  // s0
        do {
            if (!(particle->life == 0.0f) && (fromEmitter || testParticleVisibility(rec + 0x20, particle) != 0)) {
                std::memcpy(rec, particle->pos, 16);
                *reinterpret_cast<float*>(rec + 0x0c) = emitter->sizeScale * particle->size;
                *reinterpret_cast<float*>(rec + 0x10) = emitter->color[0] * particle->colorR;
                *reinterpret_cast<float*>(rec + 0x14) = emitter->color[1] * particle->colorG;
                *reinterpret_cast<float*>(rec + 0x18) = emitter->color[2] * particle->colorB;
                const float fade = computeFadeScaleFactor(particle);
                *reinterpret_cast<float*>(rec + 0x1c) = emitter->alphaScale * particle->alpha * fade;
                vec4f vf7 = load(rec + 0x10);
                vf7 = vminibc_w(vf7, VF00);
                vf7 = vmaxbc_x(vf7, VF00);
                store(rec + 0x10, vf7);
                if (fromEmitter)
                    std::memcpy(rec + 0x20, emitter->position, 16);  // 0x40107A2C lq/sq
                ++rendered;
                rec += 48;
            }
            ++visited;
            particle = particle->next.get();
        } while (visited < static_cast<const uint32_t>(emitter->particles.count));
    }

    if (rendered == 0)
        return;
    if (ptclDisp() == 0)
        return;

    ::manager::ptclDisplayListPut(static_cast<int32_t>(rendered));
    transMicroCode(7);
    ::manager::ptclmanBegin();
    alignas(16) float uv[4] = {lod->alpha1, lod->alpha2, 0.0f, 0.0f};
    ::manager::ptclmanBuildMatPacket(lod->alpha1, lod->alpha2, effect->blendFunc);
    // a2 is the KERNEL DATA import UnitMatrix (0x402B78DC R_MIPS_LO16, stale +0x10 operand).
    ::manager::ptclmanBuildEnvPacket(1.0f - lod->fogRatio, uv, 3, ::UnitMatrix, nullptr, nullptr);
    ::manager::ptclmanBuildVtxPacket(list, static_cast<int32_t>(rendered));
    ::manager::ptclmanEnd();
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
