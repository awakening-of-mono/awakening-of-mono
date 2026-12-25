#include "particle_effect_struct.h"
// Exact port of particleBatchTransform (RETAIL MANAGER 0x402C5AF0), unnamed FUN_402b8248
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B8248 -- microcode 7 (retail table)
// UPGRADED: mods -- particleBatchTransform is hookable
inline void particleBatchTransform(::manager::ParticleEmitter* emitter, ::manager::ParticleEffect* renderMode,
                                   ::manager::ParticleEffectLod* lod) {
    AOM_MOD_HOOK(particleBatchTransform, emitter, renderMode, lod);
    using namespace vu0;

    uint8_t* const list = static_cast<uint8_t*>(::manager::ptclDisplayListGet(lod->maxParticles));  // s7
    const float bright = ::manager::gluGetBrightness(&emitter->dispPos[0]);
    const float lit = lod->brightnessScale * bright;
    float fade = 1.0f;  // f2
    if (!(1.0f < lit)) {
        fade = 0.0f;
        if (!(lit < 0.0f))
            fade = lit;
    }
    if (list == nullptr)
        return;  // 0x401082cc

    // sp+64: { fade, 1 - fade, 0, *(s4+0xb4) }
    alignas(16) float extra[4] = {fade, 1.0f - fade, 0.0f, lod->envFadeW};

    uint32_t rendered = 0;                                                      // s5
    uint32_t visited = 0;                                                       // s6
    const ::manager::ParticleRecord* particle = emitter->particles.head.get();  // s0
    if (static_cast<const uint32_t>(emitter->particles.count) != 0) {
        uint8_t* rec = list;          // s1
        uint8_t* sincos = list + 32;  // s3
        do {
            if (!(particle->life == 0.0f)) {
                std::memcpy(rec, particle->pos, 16);  // lq/sq
                *reinterpret_cast<float*>(rec + 0x0c) = emitter->sizeScale * particle->size;
                *reinterpret_cast<float*>(rec + 0x10) = emitter->color[0] * particle->colorR;
                *reinterpret_cast<float*>(rec + 0x14) = emitter->color[1] * particle->colorG;
                *reinterpret_cast<float*>(rec + 0x18) = emitter->color[2] * particle->colorB;
                const float f = ::manager::computeFadeScaleFactor(particle);
                *reinterpret_cast<float*>(rec + 0x1c) = emitter->alphaScale * particle->alpha * f;
                vec4f vf7 = load(rec + 0x10);
                vf7 = vminibc_w(vf7, VF00);  // <= 1.0
                vf7 = vmaxbc_x(vf7, VF00);   // >= 0.0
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

    alignas(16) float mtx[16];  // sp+0
    ::kernel::iosScaleMatrix(mtx, lod->polygonScaleX, lod->polygonScaleY, 1.0f);
    const uint8_t* const cam = reinterpret_cast<uint8_t*>(globalXformMatrix());
    const vec4f vf14 = load(cam + 0x00);
    const vec4f vf15 = load(cam + 0x10);
    const vec4f vf16 = load(cam + 0x20);
    const vec4f vf17 = load(cam + 0x30);
    for (int r = 0; r < 4; ++r) {
        const vec4f v = load(mtx + r * 4);
        vec4f acc = vmulabc_x(vf14, v);
        acc = vmaddabc_y(acc, vf15, v);
        acc = vmaddabc_z(acc, vf16, v);
        store(mtx + r * 4, vmaddbc_w(acc, vf17, v));
    }

    if (rendered == 0)
        return;
    if (ptclDisp() == 0)
        return;  // sect6 +0x70EC

    ::manager::ptclDisplayListPut(static_cast<int32_t>(rendered));
    ::manager::transMicroCode(7);
    ::manager::ptclmanBegin();
    alignas(16) float uv[4] = {lod->alpha1, lod->alpha2, 0.0f, 0.0f};  // sp+112
    ::manager::ptclmanBuildMatPacket(lod->alpha1, lod->alpha2, renderMode->blendFunc);
    ::manager::ptclmanBuildEnvPacket(1.0f - lod->fogRatio, uv, 4, mtx,
                                     reinterpret_cast<uint8_t*>(&emitter->facingDir[0]), extra);
    ::manager::ptclmanBuildVtxPacket(list, static_cast<int32_t>(rendered));
    ::manager::ptclmanEnd();
}

// Exact port of renderParticleList (PREVIEW MANAGER 0x402BB598)
// Name invented: not in the binary
// UPGRADED: mods -- renderParticleList is hookable
inline void renderParticleList(uint8_t* emitter, uint64_t effect, uint8_t* lod, uint64_t matrixStack) {
    AOM_MOD_HOOK(renderParticleList, emitter, effect, lod, matrixStack);
    ::manager::ParticleEmitter* const emitterObj = reinterpret_cast<::manager::ParticleEmitter*>(emitter);
    ::manager::ParticleEffectLod* const lodObj = reinterpret_cast<::manager::ParticleEffectLod*>(lod);
    // Setup: copy lod+0x58/0x5c to stack, zero-extend to 16 bytes
    uint64_t stack0x10[2];
    stack0x10[0] = *reinterpret_cast<uint64_t*>(&lodObj->alpha1);
    stack0x10[1] = 0;

    // Get particle list
    const ::manager::ParticleRecord* particleRec = emitterObj->particles.head.get();  // 4010b5f4 lw s0,296(s1)

    // Setup render state (pass original params — Ghidra missed this)
    setupEffectRenderState(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(emitter)),
                           static_cast<int>(static_cast<intptr_t>(effect)),
                           static_cast<uint64_t>(reinterpret_cast<uintptr_t>(lod)));

    glLoadMatrixf(::UnitMatrix);

    int32_t count = emitterObj->particles.count;
    if (count <= 0) {
        simpleRenderSetup();
        return;
    }

    // Loop over particles
    for (int32_t i = 0; i < count; i++) {
        float particleW = particleRec->life;
        if (particleW == 0.0f) {
            particleRec = particleRec->next.get();  // 4010b6c8 lw s0,168(s0)
            continue;
        }

        // Build stack particle data at sp+0x20 (32-byte structure)
        uint8_t stack0x20[0x50];

        // Copy base transform (16 bytes from particle+0x00)
        *reinterpret_cast<uint64_t*>(stack0x20 + 0x00) = *reinterpret_cast<const uint64_t*>(&particleRec->pos[0]);
        *reinterpret_cast<uint64_t*>(stack0x20 + 0x08) = *reinterpret_cast<const uint64_t*>(&particleRec->pos[2]);

        // Apply scale factors
        float scale0 = emitterObj->sizeScale * particleRec->size;
        *reinterpret_cast<float*>(stack0x20 + 0x0c) = scale0;

        float scale1 = emitterObj->color[0] * particleRec->colorR;
        float scale2 = emitterObj->color[1] * particleRec->colorG;
        float scale3 = emitterObj->color[2] * particleRec->colorB;
        *reinterpret_cast<float*>(stack0x20 + 0x10) = scale1;
        *reinterpret_cast<float*>(stack0x20 + 0x14) = scale2;
        *reinterpret_cast<float*>(stack0x20 + 0x18) = scale3;

        // Compute alpha from ::manager::computeFadeScaleFactor and scale it
        float alpha = ::manager::computeFadeScaleFactor(particleRec);
        float finalAlpha = emitterObj->alphaScale * particleRec->alpha * alpha;
        *reinterpret_cast<float*>(stack0x20 + 0x1c) = finalAlpha;

        {  // 0x4010B688..94: the colour quad clamped to [0, 1]
            vu0::vec4f vf7 = vu0::load(stack0x20 + 0x10);
            vf7 = vu0::vminibc_w(vf7, vu0::VF00);
            vf7 = vu0::vmaxbc_x(vf7, vu0::VF00);
            vu0::store(stack0x20 + 0x10, vf7);
        }

        // Copy particle color/texture data (16 bytes from s0+0x30)
        *reinterpret_cast<uint64_t*>(stack0x20 + 0x30) = *reinterpret_cast<const uint64_t*>(&particleRec->orientDir[0]);
        *reinterpret_cast<uint64_t*>(stack0x20 + 0x38) = *reinterpret_cast<const uint64_t*>(&particleRec->orientDir[2]);

        // Copy particle extra field (float at s0+0x98)
        *reinterpret_cast<float*>(stack0x20 + 0x40) = particleRec->rotate.angle;

        matrixTransformAndRender4x4(stack0x20, reinterpret_cast<const float*>(stack0x10),
                                    reinterpret_cast<const void*>(static_cast<uintptr_t>(matrixStack)));

        // Next particle in linked list
        particleRec = particleRec->next.get();  // 4010b6c8 lw s0,168(s0)
    }

    simpleRenderSetup();
}

// Exact port of testParticleVisibility (PREVIEW MANAGER 0x402BBA10), unnamed FUN_402bba10
// Name invented: not in the binary
// UPGRADED: mods -- testParticleVisibility is hookable
// UNRECOVERABLE: out.w is vf10.w, which nothing here writes, so the PS2 stores whatever VU0 last
// held there. Its one consumer (microcode 7 mode 3, 0x0468 `muli.w vf30,vf31,I`) overwrites w
// before reading it. Choice: 0.
inline int testParticleVisibility(uint8_t* output, const ::manager::ParticleRecord* particle) {
    AOM_MOD_HOOK(testParticleVisibility, output, particle);
    using namespace vu0;
    const float age = particle->age;   // f1
    float t = particle->trail.length;  // f2
    if (ps2_fsub(age, t) < particle->trail.restartAge)
        t = ps2_fsub(age, particle->trail.restartAge);  // 4010ba20..30
    if (!(0.0f < t))
        return 0;                                            // 4010ba38
    const vec4f vf4 = {ps2_fsub(age, t), 0.0f, 0.0f, 0.0f};  // 4010ba4c sub.s
    const vec4f vf5 = {t, 0.0f, 0.0f, 0.0f};
    const vec4f vf6 = {ps2_fmul(ps2_fmul(t, 0.5f), t), 0.0f, 0.0f, 0.0f};  // 4010ba50/54 mul.s
    const vec4f vf7 = load(particle->accel);
    const vec4f vf8 = load(particle->orientDir);
    const vec4f vf9 = load(particle->pos);
    vec4f vf11 = vmulbc_x(vf7, vf4);  // 4010ba7c vmulbc.xyz.x
    vf11 = vaddbc_x(vf8, vf11);       // vaddbc.xyz.x: vf8 + vf11.x
    vf11 = vmulbc_x(vf11, vf5);
    vec4f vf10 = vsub(vf9, vf11);
    vf11 = vmulbc_x(vf7, vf6);
    vf10 = vsub(vf10, vf11);  // 4010ba90 vsub.xyz
    vf10.w = 0.0f;
    store(output, vf10);
    return 1;
}

// Exact port of transformParticleUVs (PREVIEW MANAGER 0x402BBB50)
// Name invented: not in the binary
// UPGRADED: mods -- transformParticleUVs is hookable
inline void transformParticleUVs(int corners, int uvs, int particle) {
    AOM_MOD_HOOK(transformParticleUVs, corners, uvs, particle);
    using namespace vu0;

    // 0x4010bb50/58 `lui v0,0x4031` / `addiu t0,v0,2944` -> 0x40310B80, the matrix
    // disp_particle_manager writes; four `lqc2 vf14..vf17` read it as rows.
    const uint8_t* const dispMatrix = ::kernel::ps2mem::ps2ptr<uint8_t>(cell::manager::particleDispMatrix);

    for (int corner = 0; corner <= 7; corner++) {
        int cornerOffset = corner * 0x10;

        // Load input vector (lqc2)
        vec4f uvIn =
            load(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(uvs))) + cornerOffset);

        // Load offset from particle+0x30
        vec4f orientVec =
            load(::kernel::ps2mem::ps2ptr<::manager::ParticleRecord>(static_cast<uint32_t>(particle))->orientDir);

        // Load projection matrix rows
        vec4f row0 = load(dispMatrix);
        vec4f row1 = load(dispMatrix + 0x10);
        vec4f row2 = load(dispMatrix + 0x20);
        vec4f row3 = load(dispMatrix + 0x30);

        vec4f acc = vmulabc_x(row0, uvIn);
        acc = vmaddabc_y(acc, row1, uvIn);
        acc = vmaddabc_z(acc, row2, uvIn);
        vec4f projected = vmaddabc_w(acc, row3, uvIn);

        // Perspective divide: result /= result.w
        if (projected.w != 0.0f) {
            float invW = ::vu0::ps2_div(1.0f, projected.w);
            projected = vmulbc_w(projected, vec4f{invW, invW, invW, invW});
        }

        // Add offset
        {  // vadd.xy vf10,vf10,vf9
            const vec4f sum = vadd(projected, orientVec);
            projected.x = sum.x;
            projected.y = sum.y;
        }

        // Store result (sqc2)
        store(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(corners))) + cornerOffset,
              projected);
    }
}
