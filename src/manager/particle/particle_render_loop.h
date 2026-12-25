#include "particle_effect_struct.h"
// Exact port of particleRenderWithClamp (RETAIL MANAGER 0x402C4DA8), unnamed FUN_402b7500
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B7500 -- microcode 7 (retail table)
// UPGRADED: mods -- particleRenderWithClamp is hookable
inline void particleRenderWithClamp(::manager::ParticleEmitter* emitter, int32_t renderModeRaw,
                                    ::manager::ParticleEffectLod* lod, int32_t renderType, const void* textureParam) {
    AOM_MOD_HOOK(particleRenderWithClamp, emitter, renderModeRaw, lod, renderType, textureParam);
    ::manager::ParticleEffect* const renderMode =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(renderModeRaw));
    using namespace vu0;

    uint8_t* const list = static_cast<uint8_t*>(::manager::ptclDisplayListGet(lod->maxParticles));  // s8
    if (list == nullptr)
        return;

    uint32_t visited = 0, rendered = 0;  // s5, s6
    const ::manager::ParticleRecord* particle = emitter->particles.head.get();
    if (static_cast<const uint32_t>(emitter->particles.count) != 0) {
        uint8_t* rec = list;          // s1
        uint8_t* sincos = list + 32;  // s3
        do {
            if (!(particle->life == 0.0f)) {
                std::memcpy(rec, particle->pos, 16);
                *reinterpret_cast<float*>(rec + 0x0c) = emitter->sizeScale * particle->size;
                *reinterpret_cast<float*>(rec + 0x10) = emitter->color[0] * particle->colorR;
                *reinterpret_cast<float*>(rec + 0x14) = emitter->color[1] * particle->colorG;
                *reinterpret_cast<float*>(rec + 0x18) = emitter->color[2] * particle->colorB;
                const float fade = ::manager::computeFadeScaleFactor(particle);
                *reinterpret_cast<float*>(rec + 0x1c) = emitter->alphaScale * particle->alpha * fade;
                vec4f vf7 = load(rec + 0x10);
                vf7 = vminibc_w(vf7, VF00);
                vf7 = vmaxbc_x(vf7, VF00);
                store(rec + 0x10, vf7);
                const float angle = particle->rotate.angle + 0x1.921fb4p-1f;  // 0x3F490FDA
                rec += 48;
                ++rendered;
                ::kernel::iosGetSinCosf(reinterpret_cast<float*>(sincos), angle);
                sincos += 48;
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
    ::manager::transMicroCode(7);
    ::manager::ptclmanBegin();
    const int32_t blend = renderMode->blendFunc;
    if (renderType == ::manager::kPtclmanCellCard) {
        alignas(16) float uv[4] = {lod->cellWidthUV, lod->cellHeightUV, 0.0f, 0.0f};
        ::manager::ptclmanBuildMatPacket(1.0f, 1.0f, blend);
        ::manager::ptclmanBuildEnvPacket(1.0f - lod->fogRatio, uv, 7, textureParam, nullptr, nullptr);
    } else {
        alignas(16) float uv[4] = {lod->alpha1, lod->alpha2, 0.0f, 0.0f};
        ::manager::ptclmanBuildMatPacket(lod->alpha1, lod->alpha2, blend);
        ::manager::ptclmanBuildEnvPacket(1.0f - lod->fogRatio, uv, renderType, textureParam, nullptr, nullptr);
    }
    if (renderType != ::manager::kPtclmanSprite &&
        (static_cast<uint32_t>(renderType) < static_cast<uint32_t>(::manager::kPtclmanNoPrim) ||
         renderType == ::manager::kPtclmanCellCard))
        ::manager::ptclmanBuildVtxPacket(list, static_cast<int32_t>(rendered));
    ::manager::ptclmanEnd();
}

// Exact port of particleProcessLoop (RETAIL MANAGER 0x402C5878), unnamed FUN_402b7fd0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B7FD0 -- microcode 7 (retail table)
// UPGRADED: mods -- particleProcessLoop is hookable
// Atlas particles (mode 7): +0x90 is the cell index in a grid +0x128 cells wide; the record's
// +0x28/+0x2C carry column * +0x12C and row * +0x130.
inline void particleProcessLoop(::manager::ParticleEmitter* emitter, ::manager::ParticleEffect* effect,
                                ::manager::ParticleEffectLod* lod, uint8_t* matrixStack) {
    AOM_MOD_HOOK(particleProcessLoop, emitter, effect, lod, matrixStack);
    using namespace vu0;

    uint8_t* const list = static_cast<uint8_t*>(::manager::ptclDisplayListGet(lod->maxParticles));  // s6
    if (list == nullptr)
        return;
    const float invCols = ::vu0::ps2_div(1.0f, lod->cellColumnsF);  // f21

    uint32_t visited = 0, rendered = 0;  // s5, s4
    const ::manager::ParticleRecord* particle = emitter->particles.head.get();
    if (static_cast<const uint32_t>(emitter->particles.count) != 0) {
        uint8_t* rec = list;  // s1
        do {
            if (!(particle->life == 0.0f)) {
                const float row =
                    static_cast<float>(static_cast<int32_t>(particle->atlasCell * invCols));  // cvt.w.s / cvt.s.w
                std::memcpy(rec, particle->pos, 16);
                *reinterpret_cast<float*>(rec + 0x0c) = emitter->sizeScale * particle->size;
                *reinterpret_cast<float*>(rec + 0x10) = emitter->color[0] * particle->colorR;
                *reinterpret_cast<float*>(rec + 0x14) = emitter->color[1] * particle->colorG;
                *reinterpret_cast<float*>(rec + 0x18) = emitter->color[2] * particle->colorB;
                const float fade = ::manager::computeFadeScaleFactor(particle);
                *reinterpret_cast<float*>(rec + 0x1c) = emitter->alphaScale * particle->alpha * fade;
                vec4f vf7 = load(rec + 0x10);
                vf7 = vminibc_w(vf7, VF00);
                vf7 = vmaxbc_x(vf7, VF00);
                store(rec + 0x10, vf7);
                ++rendered;
                ::kernel::iosGetSinCosf(reinterpret_cast<float*>(rec + 0x20), particle->rotate.angle + 0x1.921fb4p-1f);
                const float col =
                    static_cast<float>(static_cast<int32_t>(particle->atlasCell - row * lod->cellColumnsF));
                *reinterpret_cast<float*>(rec + 0x28) = col * lod->cellWidthUV;
                *reinterpret_cast<float*>(rec + 0x2c) = row * lod->cellHeightUV;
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
    ::manager::transMicroCode(7);
    ::manager::ptclmanBegin();
    alignas(16) float uv[4] = {lod->cellWidthUV, lod->cellHeightUV, 0.0f, 0.0f};
    ::manager::ptclmanBuildMatPacket(1.0f, 1.0f, effect->blendFunc);
    ::manager::ptclmanBuildEnvPacket(1.0f - lod->fogRatio, uv, 7, matrixStack, nullptr, nullptr);
    ::manager::ptclmanBuildVtxPacket(list, static_cast<int32_t>(rendered));
    ::manager::ptclmanEnd();
}
