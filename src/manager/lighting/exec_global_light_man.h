#pragma once
#include "../../debug/debug_hooks_backend.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include <cstdlib>                              // getenv (AOM_DIAG_AMBPTR probe below)
#include <SDL.h>                                // SDL_Log (AOM_DIAG_AMBPTR probe below)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls (applySortedGlobalLights etc.)
#include "light_col_man_struct.h"

namespace kernel {
inline float iosCalcFColorToBrightness(const float* color);
inline void GetInverseMatrixFromQuaternionPos(float* mat, const float* q, const float* pos);
}

namespace manager {

int getAmbientColorC(uint8_t* outColor, float* pos);
float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                          const float* innerRadii, const float* outerRadii);
float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point, const float* innerRadii,
                                              const float* outerRadii);

}  // namespace manager (helper decls)

// Exact port of applySortedGlobalLights (PREVIEW MANAGER 0x402758C8)
// Name invented: not in the binary
// UPGRADED: mods -- applySortedGlobalLights is hookable
// "apply sorted lights".
extern "C" inline void applySortedGlobalLights(uint8_t* lightManAddr, int32_t lightCount, uint8_t* refPos) {
    AOM_MOD_HOOK(applySortedGlobalLights, lightManAddr, lightCount, refPos);
    using namespace vu0;

    ::manager::LightColMan* const m = reinterpret_cast<::manager::LightColMan*>(lightManAddr);

    float slotWeightSum[4];
    std::memset(static_cast<void*>(slotWeightSum), 0, 0xcu);  // clear 3 floats (RGB acc)

    int activeCount = 0;
    float totalWeight = 0.0f;
    m->light240.flags |= ::manager::kGlobalLightAllLights;

    // Clear the 3 output orientation quadwords' w to 1 (sqc2 vf0; vf0 = {0,0,0,1}).
    for (int i = 0; i < 3; i++) {
        store(m->light240.slots[i].quaternion, VF00);
    }

    activeCount = 0;
    if (lightCount > 0) {
        ::kernel::ps2mem::Ptr32<::manager::GlobalLightClass>* lightCursor = m->activeLights;
        do {
            ::manager::GlobalLightClass* light = lightCursor->get();
            float lightWeight = light->rate * (1.0f - totalWeight);
            light->weight = lightWeight;

            vec4f scaledAmbient;
            if ((light->flags & ::manager::kGlobalLightAmbient) == 0) {
                vec4f a = load(m->stageLight.ambientColor);
                a = vmulbc_x(a, qmtc2(lightWeight));
                scaledAmbient = a;
            } else {
                vec4f a = load(light->ambientColor);
                a = vmulbc_x(a, qmtc2(lightWeight));
                scaledAmbient = a;
            }
            {
                vec4f acc = load(m->light240.ambientColor);
                acc = vadd_xyz(acc, scaledAmbient);  // 0x400C59BC vadd.xyz
                store(m->light240.ambientColor, acc);
            }
            m->light240.ambientIntensity = m->light240.ambientIntensity + m->light240.ambientIntensity * lightWeight;
            totalWeight = totalWeight + lightWeight;

            // RGB accumulator: slotWeightSum[k] += light[0x28 + k*0x40] * lightWeight, k=0..2
            m->light240.flags |= light->flags & ::manager::kGlobalLightStageDistants;
            for (int k = 0; k < 3; k++) {
                slotWeightSum[k] = slotWeightSum[k] + light->slots[k].brightnessWeight * lightWeight;
            }

            activeCount = activeCount + 1;
            if (!(totalWeight < 1.0f))
                break;
            lightCursor = lightCursor + 1;
        } while (activeCount < lightCount);
    }

    if (totalWeight < 1.0f) {
        // Fold in the ambient fallback (lightManAddr+0xf0 light) with the remaining weight.
        float lightWeight = 1.0f - totalWeight;
        m->activeLights[activeCount].addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&m->stageLight));
        m->stageLight.weight = lightWeight;

        {
            vec4f a = load(m->stageLight.ambientColor);
            a = vmulbc_x(a, qmtc2(lightWeight));
            vec4f acc = load(m->light240.ambientColor);
            acc = vadd_xyz(acc, a);  // 0x400C5A8C vadd.xyz
            store(m->light240.ambientColor, acc);
        }
        totalWeight = totalWeight + lightWeight;
        m->light240.ambientIntensity = m->light240.ambientIntensity + m->light240.ambientIntensity * lightWeight;

        // RGB accumulator from lightManAddr+0x118 (stride 0x40)
        for (int k = 0; k < 3; k++) {
            slotWeightSum[k] = slotWeightSum[k] + m->stageLight.slots[k].brightnessWeight * lightWeight;
        }
        activeCount = activeCount + 1;
    }

    // Blend the per-light orientation matrices (3 columns) into the output block.
    int lightIndex = 0;
    if (activeCount > 0) {
        ::kernel::ps2mem::Ptr32<::manager::GlobalLightClass>* lightCursor = m->activeLights;
        do {
            ::manager::GlobalLightClass* light = lightCursor->get();
            float lightWeight = light->weight;

            for (int col = 0; col < 3; col++) {
                ::manager::GlobalLightSlot* srcCol = &light->slots[col];
                ::manager::GlobalLightSlot* dstCol = &m->light240.slots[col];

                float slotShare = ::vu0::ps2_div((srcCol->brightnessWeight * lightWeight), slotWeightSum[col]);

                // dstCol[1] (the +0x10 row) += srcCol[1] * lightWeight
                {
                    vec4f a = load(srcCol->color);
                    a = vmulbc_x(a, qmtc2(lightWeight));
                    vec4f acc = load(dstCol->color);
                    acc = vadd_xyz(acc, a);  // 0x400C5B60 vadd.xyz
                    store(dstCol->color, acc);
                }
                // dstCol[2] (the +0x20 row, scalar xyz) += srcCol[2] * lightWeight
                {
                    float* dc2 = reinterpret_cast<float*>(&dstCol->brightness);
                    float* sc2 = reinterpret_cast<float*>(&srcCol->brightness);
                    dc2[0] = dc2[0] + sc2[0] * lightWeight;
                    dc2[1] = dc2[1] + sc2[1] * lightWeight;
                    dc2[2] = dc2[2] + sc2[2] * lightWeight;
                }

                if (lightIndex == 0) {
                    if (lightWeight != 0.0f) {
                        // First light: copy the orientation quaternion (srcCol[0]) straight in.
                        vec4f q = load(srcCol->quaternion);
                        store(dstCol->quaternion, q);
                    }
                } else if (lightWeight != 0.0f) {
                    vec4f srcQ = load(srcCol->quaternion);
                    vec4f dstQ = load(dstCol->quaternion);
                    // dot(dstQ, srcQ) — 4-component quaternion dot reduced into .x:
                    //   vmul -> {xx,yy,zz,ww}; vaddbc.x.y (x+=y); vaddbc.x.z (x+=z); vaddbc.x.w (x+=w)
                    vec4f d = vmul(dstQ, srcQ);
                    d.x = vaddbc_y(d, d).x;
                    d.x = vaddbc_z(d, d).x;
                    d.x = vaddbc_w(d, d).x;
                    float dot = qmfc2_x(d);
                    if (dot < 0.0f) {
                        // negate srcQ (vmulbc with -1.0)
                        uint32_t negBits = 0xbf800000u;  // -1.0f
                        float neg;
                        std::memcpy(&neg, &negBits, sizeof(float));
                        srcQ = vmulbc_x(srcQ, qmtc2(neg));
                    }
                    float t = ::vu0::ps2_div((1.0f - slotShare), (totalWeight + slotShare));
                    // NLERP: out = dstQ*t + srcQ*(1-t).
                    //   tB = qmtc2(t); oneMt = vsubbc.w(vf0,tB) -> .w lane = 1-t
                    //   ACC = vmulabc.x(dstQ, t);  out = vmaddbc.w(ACC, srcQ, (1-t))
                    vec4f tB = qmtc2(t);
                    vec4f oneMt = vsubbc_w(VF00, tB);          // .w lane = 1 - t
                    vec4f acc = vmulabc_x(dstQ, tB);           // ACC = dstQ * t
                    vec4f outQ = vmaddbc_w(acc, srcQ, oneMt);  // out = ACC + srcQ*(1-t)
                    store(dstCol->quaternion, outQ);
                }
            }

            lightIndex = lightIndex + 1;
            lightCursor = lightCursor + 1;
        } while (lightIndex < activeCount);
    }
}

namespace manager {

// Exact port of ExecGlobalLightMan (RETAIL MANAGER 0x4027DFE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40275C90 -- a dynamic light whose +0x144 is 0 is skipped
// UPGRADED: mods -- ExecGlobalLightMan is hookable
//   Returns the number of active lights (s8_activeLightCount).
inline int32_t ExecGlobalLightMan(uint8_t* lightMgr, uint8_t* stateMan) {
    AOM_MOD_HOOK(ExecGlobalLightMan, lightMgr, stateMan);
    using namespace vu0;

    ::manager::LightColMan* const mgr = reinterpret_cast<::manager::LightColMan*>(lightMgr);
    ::manager::LightColMan* const state = reinterpret_cast<::manager::LightColMan*>(stateMan);
    alignas(16) float refPos[4];
    alignas(16) float ambientOut[4];
    alignas(16) float innerRadii[4];
    alignas(16) float outerRadii[4];

    int32_t s8_activeLightCount = 0;

    // Check if lighting is disabled
    int32_t disableFlag = static_cast<int32_t>(mgr->outsideFlag);
    if (disableFlag == 0) {
        // ===== Phase 1: backup light slots (0x100 -> 0x3a0) for 3 slots (idx 2..0) =====
        // Save the global light vec4 to stack (uStack_a0..uStack_94).
        vec4f lightData = load(mgr->position);
        store(refPos, lightData);

        ::manager::GlobalLightSlot* slot = state->stageLight.slots;
        ::manager::GlobalLightSlot* backup = state->stageSlotBackup;
        int32_t s3_counter = 2;
        do {
            vec4f lightPos = load(slot->color);
            float r = slot->brightness;
            float g = slot->intensity;
            float b = slot->brightnessWeight;

            store(backup->color, lightPos);
            backup->brightness = r;
            backup->intensity = g;
            backup->brightnessWeight = b;

            s3_counter--;
            slot++;
            backup++;
        } while (s3_counter >= 0);

        std::int32_t intersectResult = getAmbientColorC(reinterpret_cast<uint8_t*>(ambientOut), refPos);

        if (AOM_DBG_ON(DiagAmbptr)) {
            static int gated = 0;
            if (gated++ < 4) {
                const float* pos = refPos;
                AOM_DBG_LOG("[amb-ptr] getAmbientColorC a1=%p hi32=0x%08x pos=(%.3f,%.3f,%.3f) rc=%d",
                            static_cast<const void*>(refPos),
                            static_cast<uint32_t>(reinterpret_cast<uint64_t>(refPos) >> 32), pos[0], pos[1], pos[2],
                            intersectResult);
            }
        }

        if (intersectResult != 0) {
            // ===== Phase 3: scale brightness by distance factor (ambientScale = ambientW * 0.0078125) =====
            float ambientW = ambientOut[3];  // ambientOut occupies sp+0x10..0x1f; ambientW == sp+0x1c
            // 0x3c000000 == 0.0078125f exactly (lui at,0x3c00 -> mtc1 -> mul.s). Bit-cast to stay faithful.
            uint32_t scaleBits = 0x3c000000u;
            float scaleFactor;
            std::memcpy(&scaleFactor, &scaleBits, sizeof(float));
            float ambientScale = ambientW * scaleFactor;

            slot = state->stageLight.slots;
            int32_t s3_counter = 2;
            do {
                vec4f vf5 = load(slot->color);  // lqc2
                const float w = vf5.w;
                vec4f vf6 = qmtc2(ambientScale);  // qmtc2 broadcast
                vf5 = vmulbc_x(vf5, vf6);         // 0x400C5D50 vmulbc.xyz.x: w untouched
                vf5.w = w;
                store(slot->color, vf5);  // sqc2

                slot->brightness = slot->brightness * ambientScale;
                slot->brightnessWeight = slot->brightnessWeight * ambientScale;

                s3_counter--;
                slot++;
            } while (s3_counter >= 0);
        }

        // ===== Phase 4: reference-light brightness (0x40275d80-0x40275dd0) =====
        // *(vec4)(stateMan+0x1f0) = ambientOut (sp+0x10), with w = ambientW.
        reinterpret_cast<int32_t&>(state->stageLight.ambientColor[0]) = *reinterpret_cast<int32_t*>(&ambientOut[0]);
        reinterpret_cast<int32_t&>(state->stageLight.ambientColor[1]) = *reinterpret_cast<int32_t*>(&ambientOut[1]);
        reinterpret_cast<int32_t&>(state->stageLight.ambientColor[2]) = *reinterpret_cast<int32_t*>(&ambientOut[2]);
        state->stageLight.ambientColor[3] = ambientOut[3];  // ambientW

        // *(float*)(stateMan+0x21c) = 1.0f (0x3f800000).
        uint32_t oneBits = 0x3f800000u;
        float one;
        std::memcpy(&one, &oneBits, sizeof(float));
        state->stageLight.ambientIntensity = one;

        float ambientBright = ::kernel::iosCalcFColorToBrightness(state->stageLight.ambientColor);
        float absScale = state->stageLight.ambientIntensity;  // == 1.0
        state->stageLight.ambientBrightness = ambientBright;  // brightness
        if (absScale < 0.0f)
            absScale = -absScale;
        state->stageLight.ambientBrightnessWeight = absScale * ambientBright;

        // ===== Phase 5: process dynamic lights (0x40275dc8-0x40275ed4) =====
        int32_t numLights = state->globalLightCount;
        if (numLights > 0) {
            int32_t s3_lightIdx = 0;
            ::kernel::ps2mem::Ptr32<::manager::GlobalLightClass>* s6_lightPtrArray = state->globalLights;
            ::kernel::ps2mem::Ptr32<::manager::GlobalLightClass>* s5_activeLightSlots = state->activeLights;

            do {
                ::manager::GlobalLightClass* s0_light = s6_lightPtrArray->get();
                if (s0_light->available == 0) {
                    s3_lightIdx++;
                    s6_lightPtrArray++;
                    continue;
                }

                // ----- squared distance (light+0xc0 vs global light at sp) -----
                vec4f vf5 = load(s0_light->position);
                vec4f vf6 = load(refPos);
                vec4f vf7 = vsub(vf5, vf6);
                vf7 = vmul(vf7, vf7);
                vf7.x = vaddbc_y(vf7, vf7).x;
                vf7.x = vaddbc_z(vf7, vf7).x;
                float distSq = qmfc2_x(vf7);

                s0_light->distanceSq = distSq;

                // if (distSq < range) process the light; else fall through to increment.
                float range = s0_light->rangeSq;
                if (distSq < range) {
                    // ----- copy light basis vectors to stack (uStack_80.., uStack_70..) -----
                    vec4f basis1 = load(s0_light->inRange);
                    vec4f basis2 = load(s0_light->outRange);
                    store(innerRadii, basis1);
                    store(outerRadii, basis2);

                    float* s1_transform = state->inverseMatrix;
                    bool visible = false;

                    // The pos argument is never set at the call: a2 still holds light+0xc0 from
                    // 0x400C5DEC `addiu a2,s0,192`, the distance test's base.
                    ::kernel::GetInverseMatrixFromQuaternionPos(s1_transform, s0_light->quaternion, s0_light->position);

                    uint32_t lightFlags = s0_light->flags;
                    if (lightFlags & kGlobalLightBall) {
                        float volumeRate = GetRateInOutEllipticalSphereVolumeWithInverseMatrix(
                            s1_transform, mgr->position, innerRadii, outerRadii);
                        s0_light->rate = volumeRate;
                        if (0.0f <= volumeRate)
                            visible = true;
                    } else if (lightFlags & kGlobalLightBox) {
                        float volumeRate = GetRateInOutCubeVolumeWithInverseMatrix(s1_transform, mgr->position,
                                                                                   innerRadii, outerRadii);
                        s0_light->rate = volumeRate;
                        if (0.0f <= volumeRate)
                            visible = true;
                    }

                    // Apply falloff multiplier at light+0x13c.
                    s0_light->rate = s0_light->rate * s0_light->rateScale;

                    if (visible && s8_activeLightCount < 0x20) {
                        s5_activeLightSlots->addr = s6_lightPtrArray->addr;
                        s5_activeLightSlots++;
                        s8_activeLightCount++;
                    }
                }

                s3_lightIdx++;
                s6_lightPtrArray++;
                numLights = state->globalLightCount;
            } while (s3_lightIdx < numLights);
        }
    }

    // ===== Phase 6: finalize (0x40275ed8-0x40276044) =====
    if (s8_activeLightCount == 0) {
        // No active lights — copy backup block (0xf0..0x230) to 0x240.. (288 bytes total).
        uint64_t* dst = reinterpret_cast<uint64_t*>(&state->light240);
        uint64_t* src = reinterpret_cast<uint64_t*>(&state->stageLight);
        uint64_t* end = reinterpret_cast<uint64_t*>(&state->stageLight.ambientBrightness);
        do {
            uint64_t* curSrc = src;
            uint64_t* curDst = dst;
            uint64_t d1 = curSrc[1];
            uint64_t d2 = curSrc[2];
            uint64_t d3 = curSrc[3];
            curDst[0] = curSrc[0];
            curDst[1] = d1;
            curDst[2] = d2;
            curDst[3] = d3;
            src = curSrc + 4;
            dst = curDst + 4;
        } while (src != end);
        // final 16 bytes
        uint64_t tail = src[1];
        dst[0] = src[0];
        dst[1] = tail;
    } else {
        std::memset(static_cast<void*>(&state->light240), 0, 0x150u);

        if (s8_activeLightCount > 1) {
            // Insertion sort active light pointers (at 0x540) by brightness (light+0x134).
            ::kernel::ps2mem::Ptr32<::manager::GlobalLightClass>* slots = state->activeLights;
            for (int32_t i = 1; i < s8_activeLightCount; i++) {
                const uint32_t insertLight = slots[i].addr;
                float insertBrightness = slots[i].get()->rangeLength;

                int32_t j = i - 1;
                while (j >= 0) {
                    float cmpBrightness = slots[j].get()->rangeLength;
                    if (!(insertBrightness < cmpBrightness))  // c.olt.s: NaN stops the shift
                        break;
                    slots[j + 1].addr = slots[j].addr;
                    j--;
                }
                slots[j + 1].addr = insertLight;
            }
        }

        applySortedGlobalLights(stateMan, s8_activeLightCount, reinterpret_cast<uint8_t*>(refPos));
    }

    // ===== Phase 7: restore backup slots (0x3a0 -> 0x100) if lighting enabled =====
    disableFlag = static_cast<int32_t>(mgr->outsideFlag);
    if (disableFlag == 0) {
        ::manager::GlobalLightSlot* stageSlot = state->stageLight.slots;
        ::manager::GlobalLightSlot* backupSlot = state->stageSlotBackup;
        int32_t s3_counter = 2;
        do {
            vec4f backup = load(backupSlot->color);
            float r = backupSlot->brightness;
            float g = backupSlot->intensity;
            float b = backupSlot->brightnessWeight;

            store(stageSlot->color, backup);
            stageSlot->brightness = r;
            stageSlot->intensity = g;
            stageSlot->brightnessWeight = b;

            s3_counter--;
            stageSlot++;
            backupSlot++;
        } while (s3_counter >= 0);
    }

    return s8_activeLightCount;
}

}  // namespace manager
