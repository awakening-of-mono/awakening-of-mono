#pragma once

// Forward declaration:
void GetTRS_Onake_From_ObjectAnimation(int32_t kf, int32_t T, int32_t R, int32_t S, int32_t E);

// Exact port of InterPOrObjectAnimation (RETAIL MANAGER 0x4023B1E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40237060 -- the same body; cases keyed to the retail jump table 0x40326DD0
// UPGRADED: mods -- InterPOrObjectAnimation is hookable
//   Interpolate P/R/S/E animation parameters toward input targets with lerp factor t.
//   168 instructions. VU0 lerp blocks + quaternion dot-product conditional negate.
//   Jump table dispatch writes interpolated values to output object based on type.
inline void InterPOrObjectAnimation(uint8_t* obj, const float* inputP, const float* inputR, const float* inputS,
                                    const float* inputE, float t) {
    AOM_MOD_HOOK(InterPOrObjectAnimation, obj, inputP, inputR, inputS, inputE, t);
    using namespace vu0;
    // The four TRS outputs live in the low-4GB arena: GetTRS_Onake_From_ObjectAnimation takes them
    // as 4-byte words.
    static thread_local const std::uintptr_t s_trs = ::kernel::ps2mem::createPartition(0x40, 0x10);
    float* const spT = reinterpret_cast<float*>(s_trs);
    float* const spR = reinterpret_cast<float*>(s_trs + 0x10);
    float* const spS = reinterpret_cast<float*>(s_trs + 0x20);
    float* const spE = reinterpret_cast<float*>(s_trs + 0x30);
    alignas(16) float sampledRot[4];
    float dotResult;

    const int32_t objA = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    const int32_t spTA = static_cast<int32_t>(reinterpret_cast<uintptr_t>(spT));
    const int32_t spRA = static_cast<int32_t>(reinterpret_cast<uintptr_t>(spR));
    const int32_t spSA = static_cast<int32_t>(reinterpret_cast<uintptr_t>(spS));
    const int32_t spEA = static_cast<int32_t>(reinterpret_cast<uintptr_t>(spE));
    GetTRS_Onake_From_ObjectAnimation(objA, spTA, spRA, spSA, spEA);

    // Lerp block 1: spT = inputP*t + spT*(1-t) [0x400870c4..0x400870e0, words: 0x4a270204,0x4be729bc,0x4be8324b]
    vec4f vf7, vf5, vf6, vf8, vf9;
    vf7.x = t;
    vf5 = load(inputP);
    vf6 = load(spT);
    vf8.w = VF00.w - vf7.x;
    vf9.x = vf5.x * vf7.x;
    vf9.y = vf5.y * vf7.x;
    vf9.z = vf5.z * vf7.x;
    vf9.w = vf5.w * vf7.x;
    vf9.x += vf6.x * vf8.w;
    vf9.y += vf6.y * vf8.w;
    vf9.z += vf6.z * vf8.w;
    vf9.w += vf6.w * vf8.w;
    store(spT, vf9);

    // Quat dot + conditional negate [0x400870e4..0x40087138, words: 0x4bef73ea,0x4b0f7bc1/2/3,0x4be62958]
    for (int i = 0; i < 4; i++)
        sampledRot[i] = spR[i];
    vec4f vf14 = load(inputR), vf15 = load(sampledRot);
    vf15.x = vf14.x * vf15.x;
    vf15.y = vf14.y * vf15.y;
    vf15.z = vf14.z * vf15.z;
    vf15.w = vf14.w * vf15.w;
    vf15.x = vf15.x + vf15.y + vf15.z + vf15.w;
    std::memcpy(&dotResult, &vf15.x, 4);
    if (*reinterpret_cast<int32_t*>(&dotResult) < 0) {
        vec4f vf5 = load(sampledRot);
        const float neg1 = -1.0f;
        vf5.x *= neg1;
        vf5.y *= neg1;
        vf5.z *= neg1;
        vf5.w *= neg1;
        store(sampledRot, vf5);
    }

    // Lerp block 2: spR = inputR*t + sampledRot*(1-t) [0x4008713c..0x40087158]
    vf7.x = t;
    vf5 = load(inputR);
    vf6 = load(sampledRot);
    vf8.w = VF00.w - vf7.x;
    vf9.x = vf5.x * vf7.x;
    vf9.y = vf5.y * vf7.x;
    vf9.z = vf5.z * vf7.x;
    vf9.w = vf5.w * vf7.x;
    vf9.x += vf6.x * vf8.w;
    vf9.y += vf6.y * vf8.w;
    vf9.z += vf6.z * vf8.w;
    vf9.w += vf6.w * vf8.w;
    store(spR, vf9);

    // Lerp blocks 3 & 4: spS, spE [0x4008715c..0x40087198]
    vf7.x = t;
    vf5 = load(inputS);
    vf6 = load(spS);
    vf8.w = VF00.w - vf7.x;
    vf9.x = vf5.x * vf7.x;
    vf9.y = vf5.y * vf7.x;
    vf9.z = vf5.z * vf7.x;
    vf9.w = vf5.w * vf7.x;
    vf9.x += vf6.x * vf8.w;
    vf9.y += vf6.y * vf8.w;
    vf9.z += vf6.z * vf8.w;
    vf9.w += vf6.w * vf8.w;
    store(spS, vf9);
    vf7.x = t;
    vf5 = load(inputE);
    vf6 = load(spE);
    vf8.w = VF00.w - vf7.x;
    vf9.x = vf5.x * vf7.x;
    vf9.y = vf5.y * vf7.x;
    vf9.z = vf5.z * vf7.x;
    vf9.w = vf5.w * vf7.x;
    vf9.x += vf6.x * vf8.w;
    vf9.y += vf6.y * vf8.w;
    vf9.z += vf6.z * vf8.w;
    vf9.w += vf6.w * vf8.w;
    store(spE, vf9);

    // Cases follow the jump table (retail 0x40326DD0), not the handler address order.
    ObjectAnimationFrame* const frame = reinterpret_cast<ObjectAnimationFrame*>(obj);
    int32_t objType = frame->trackType;
    switch (objType - 1) {
    case ::manager::kAnimTrackLayoutObj - 1:
    case ::manager::kAnimTrackLayoutObjDissolve - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(&frame->layout.dissolve, &spE[0], 4);
        std::memcpy(frame->rotate, spR, 16);
        std::memcpy(frame->scale, spS, 16);
        break;
    case ::manager::kAnimTrackParticleDissolve - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(&frame->particle.blendRatio, &spE[0], 4);
        std::memcpy(frame->rotate, spR, 16);
        break;
    case ::manager::kAnimTrackDamage - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(frame->damage.size, spS, 16);
        break;
    case ::manager::kAnimTrackEffectSe - 1:
        std::memcpy(frame->translate, spT, 16);
        break;
    case ::manager::kAnimTrackParticle - 1:
    case ::manager::kAnimTrackCameraVibration - 1:
    case ::manager::kAnimTrackLwsTrigger - 1:
    case ::manager::kAnimTrackEffectParticle - 1:
    case ::manager::kAnimTrackSubobjSprit - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(frame->rotate, spR, 16);
        break;
    case ::manager::kAnimTrackWind - 1:
    case ::manager::kAnimTrackDamageCylinder - 1:
    case ::manager::kAnimTrackSubobjRoot - 1:
    case ::manager::kAnimTrackFogColBall - 1:
    case ::manager::kAnimTrackFogColBox - 1:
    case ::manager::kAnimTrackFogAnim - 1:
    case ::manager::kAnimTrackFogColBallFlag4 - 1:
    case ::manager::kAnimTrackFogColBoxFlag4 - 1:
    case ::manager::kAnimTrackFogColBallDirectional - 1:
    case ::manager::kAnimTrackFogColBoxDirectional - 1:
    case ::manager::kAnimTrackGlobalLightInRangeBall - 1:
    case ::manager::kAnimTrackGlobalLightInRangeBox - 1:
    case ::manager::kAnimTrackGlobalLightOutRange - 1:
    case ::manager::kAnimTrackGlobalLightAmbient - 1:
    case ::manager::kAnimTrackFogColExtent - 1:
    case ::manager::kAnimTrackWindBox - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(frame->scale, spS, 16);
        std::memcpy(frame->rotate, spR, 16);
        break;
    case ::manager::kAnimTrackGlobalLightDistant - 1:
        std::memcpy(frame->translate, spR, 16);
        std::memcpy(&frame->globalLightDistant.color[2], &spE[1], 4);
        std::memcpy(&frame->globalLightDistant.intensity, &spS[1], 4);
        std::memcpy(&frame->globalLightDistant.color[0], &spS[3], 4);
        std::memcpy(&frame->globalLightDistant.color[1], &spE[0], 4);
        break;
    case ::manager::kAnimTrackLight - 1:
    case ::manager::kAnimTrackGameLightFlag2 - 1:
    case ::manager::kAnimTrackGameLightFlag1 - 1:
    case ::manager::kAnimTrackClipGameLightDirectional - 1:
    case ::manager::kAnimTrackClipGameLightFlag8 - 1:
    case ::manager::kAnimTrackClipGameLightFlag10 - 1:
        std::memcpy(frame->translate, spT, 16);
        std::memcpy(&frame->gameLight.colorB, &spE[1], 4);
        std::memcpy(frame->rotate, spR, 16);
        std::memcpy(&frame->gameLight.range, &spS[0], 4);
        std::memcpy(&frame->gameLight.intensity, &spS[1], 4);
        std::memcpy(&frame->gameLight.colorR, &spS[3], 4);
        std::memcpy(&frame->gameLight.colorG, &spE[0], 4);
        break;
    default:
        break;
    }
}
