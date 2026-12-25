#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "particle_effect_struct.h"

namespace manager {

// Exact port of particleRenderMotionBlur (RETAIL MANAGER 0x402C5DF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B8548 -- microcode 7 (retail table)
// UPGRADED: mods -- particleRenderMotionBlur is hookable
// a0 = the emitter, a1 = its emitter data (+0x1B4 selects the arm), a2 = the emitter class.
inline void particleRenderMotionBlur(::manager::ParticleEmitter* emitter, ::manager::ParticleEffect* effect,
                                     ::manager::ParticleEffectLod* lod) {
    AOM_MOD_HOOK(particleRenderMotionBlur, emitter, effect, lod);
    using namespace vu0;

    ::manager::ParticleRecord* particle = emitter->particles.head.get();
    const bool trailArm = static_cast<uint32_t>(effect->streakFromEmitter) == 0;  // 0x402C5E2C

    uint8_t* const buffer = static_cast<uint8_t*>(::manager::ptclDisplayListGet(lod->maxParticles));
    const float brightness = ::manager::gluGetBrightness(&emitter->dispPos[0]);
    const float raw = lod->brightnessScale * brightness;
    float blend = 1.0f;
    if (!(1.0f < raw))
        blend = (raw < 0.0f) ? 0.0f : raw;
    if (buffer == nullptr)
        return;

    // sp+64: {blend, 1 - blend, 0, +0xB4} (0x402C5E98..0x402C5EBC).
    alignas(16) float fade[4] = {blend, 1.0f - blend, 0.0f, lod->envFadeW};

    uint32_t written = 0;
    uint8_t* out = buffer;
    const float zero = 0.0f;  // f20 = sp+88
    for (uint32_t i = 0; i < static_cast<uint32_t>(emitter->particles.count); ++i) {
        ::manager::ParticleRecord* const cur = particle;
        particle = cur->next.get();
        if (cur->life == zero)
            continue;

        if (trailArm) {
            // 0x402C5EE0..0x402C5F68: the trail point, written only when the clamped +0x98 is positive.
            const float now = cur->age;
            float back = cur->trail.length;
            const float limit = cur->trail.restartAge;
            if (now - back < limit)
                back = now - limit;
            if (!(zero < back))
                continue;
            const float span = now - back;
            const float halfSq = (back * 0.5f) * back;
            const vec4f vel = load(cur->accel);
            const vec4f acc = load(cur->orientDir);
            vec4f v11 = vmulbc_xyz_x(vel, qmtc2(span));
            v11 = vmove_xyz(v11, vaddbc_x(acc, v11));  // 0x402C5F50 vaddbc.xyz.x: broadcasts v11.x
            v11 = vmulbc_xyz_x(v11, qmtc2(back));
            // UNRECOVERABLE: 0x402C5F58 `vsub.xyz vf10` leaves vf10.w as whatever the register held, and
            // 0x402C5F64 stores all four lanes. CHOICE: the particle's own w (vf9.w), the only w on hand.
            vec4f trail = vmove_xyz(load(cur->pos), vsub(load(cur->pos), v11));
            trail = vmove_xyz(trail, vsub(trail, vmulbc_xyz_x(vel, qmtc2(halfSq))));
            store(out + 0x20, trail);
        }

        std::memcpy(out, cur->pos, 16);
        *reinterpret_cast<float*>(out + 0x0c) = emitter->sizeScale * cur->size;
        *reinterpret_cast<float*>(out + 0x10) = emitter->color[0] * cur->colorR;
        *reinterpret_cast<float*>(out + 0x14) = emitter->color[1] * cur->colorG;
        *reinterpret_cast<float*>(out + 0x18) = emitter->color[2] * cur->colorB;
        const float fadeScale = computeFadeScaleFactor(cur);
        *reinterpret_cast<float*>(out + 0x1c) = (emitter->alphaScale * cur->alpha) * fadeScale;
        vec4f rgba = load(out + 0x10);
        rgba = vminibc_w(rgba, VF00);
        rgba = vmaxbc_x(rgba, VF00);
        store(out + 0x10, rgba);
        if (!trailArm)
            std::memcpy(out + 0x20, emitter->position, 16);  // 0x402C624C
        out += 0x30;
        ++written;
    }

    alignas(16) float mtx[16];
    ::kernel::iosScaleMatrix(mtx, lod->polygonScaleX, lod->polygonScaleY, 1.0f);
    {
        const uint8_t* g = reinterpret_cast<const uint8_t*>(globalXformMatrix());
        const vec4f g0 = load(g + 0x00), g1 = load(g + 0x10), g2 = load(g + 0x20), g3 = load(g + 0x30);
        for (int r = 0; r < 4; ++r)
            store(mtx + r * 4, mat4_mul_vec4(g0, g1, g2, g3, load(mtx + r * 4)));
    }

    if (written == 0)
        return;
    if (reinterpret_cast<const volatile uint32_t&>(ptclDisp()) == 0)
        return;
    ::manager::ptclDisplayListPut(written);
    transMicroCode(7);
    ::manager::ptclmanBegin();
    alignas(16) float uv[4] = {lod->alpha1, lod->alpha2, 0.0f, 0.0f};
    ::manager::ptclmanBuildMatPacket(lod->alpha1, lod->alpha2, static_cast<uint32_t>(effect->blendFunc));
    ::manager::ptclmanBuildEnvPacket(
        1.0f - lod->fogRatio, reinterpret_cast<uint8_t*>(uv), 5, reinterpret_cast<uint8_t*>(mtx),
        reinterpret_cast<uint8_t*>(&emitter->facingDir[0]), reinterpret_cast<uint8_t*>(fade));
    ptclmanBuildVtxPacket(buffer, written);
    ::manager::ptclmanEnd();
}

}  // namespace manager
