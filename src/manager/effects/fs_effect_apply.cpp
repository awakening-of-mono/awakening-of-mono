#include "../geometry/geometry_pointer_struct.h"
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "../render/graph_env_struct.h"
#include "../lighting/fog_effect_struct.h"
#include "fs_effect_manager.h"             // effectReset + the fs family (self-contained)
#include "../render/render_state.h"        // fog getters, changeFogParam, g_refractLengthRatio
#include "../render/kprintf_context.h"     // graph_frame_fx fragment -> getMBlur
#include "../render/camera_blur_params.h"  // blur family + cameraBlurClearIntensityArray
#include "boss_effect.h"                   // DOF + boss-effect getters
#include "../lighting/light_param.h"       // getSpecularity
#include "../../kernel/platform/coop_view_backend.h"

namespace manager {

inline int* getZFogDivide();  // render/zfog.h

// Exact port of fsEffectApply (RETAIL MANAGER 0x4020D048)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020C978 -- the 0x60-byte record of packed signed bit fields
// UPGRADED: mods -- fsEffectApply is hookable
// Each field is skipped while it holds its sentinel (all ones, -1, -1.0f).
void fsEffectApply(int32_t desc) {
    AOM_MOD_HOOK(fsEffectApply, desc);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t* const w = ps2ptr<const uint32_t>(static_cast<uint32_t>(desc));
    const int16_t* const h = reinterpret_cast<const int16_t*>(w);
    const float* const f = reinterpret_cast<const float*>(w);
    // ---- solar flare: +0x08, +0x0C, +0x10 ----
    if ((w[2] & 0x1Fu) != 0x1Fu) {
        if (*getSolarFlareSw() != static_cast<int32_t>(w[2] << 27) >> 27)
            solarFlareReset();
        *reinterpret_cast<int32_t*>(getSolarFlareSw()) = static_cast<int32_t>(w[2] << 27) >> 27;
    }
    if ((w[2] & 0x3FE0u) != 0x3FE0u)
        *reinterpret_cast<int32_t*>(getSolarFlareBlur()) = static_cast<int32_t>(w[2] << 18) >> 23;
    if ((w[2] & 0x7FC000u) != 0x7FC000u)
        *reinterpret_cast<int32_t*>(getSolarFlareSolarLevel()) = static_cast<int32_t>(w[2] << 9) >> 23;
    if ((w[2] & 0xFF800000u) != 0xFF800000u)
        *reinterpret_cast<int32_t*>(getSolarGlowLevel()) = static_cast<int32_t>(w[2]) >> 23;
    if ((w[3] & 0x1FFu) != 0x1FFu)
        *reinterpret_cast<int32_t*>(getSolarFlareColorR()) = static_cast<int32_t>(w[3] << 23) >> 23;
    if ((w[3] & 0x3FE00u) != 0x3FE00u)
        *reinterpret_cast<int32_t*>(getSolarFlareColorG()) = static_cast<int32_t>(w[3] << 14) >> 23;
    if ((w[3] & 0x7FC0000u) != 0x7FC0000u)
        *reinterpret_cast<int32_t*>(getSolarFlareColorB()) = static_cast<int32_t>(w[3] << 5) >> 23;
    if (static_cast<int32_t>(w[4]) != -1)
        *reinterpret_cast<int32_t*>(getSolarFlareSamplePix()) = static_cast<int32_t>(w[4]);
    // ---- depth of field: +0x14, near Z the half at +0x16 ----
    if ((w[5] & 3u) != 3u)
        *reinterpret_cast<int32_t*>(getDepthOfFieldSw()) = static_cast<int32_t>(w[5] << 30) >> 30;
    if ((w[5] & 0x3Cu) != 0x3Cu)
        *reinterpret_cast<int32_t*>(getDepthOfFieldLevel()) = static_cast<int32_t>(w[5] << 26) >> 28;
    if ((w[5] & 0xFFC0u) != 0xFFC0u)
        *reinterpret_cast<int32_t*>(getDepthOfFieldPlanes()) = static_cast<int32_t>(w[5] << 16) >> 22;
    if (h[0x16 / 2] != -1)
        *reinterpret_cast<int32_t*>(getDepthOfFieldNearZ()) = h[0x16 / 2];
    // ---- water / reflection / refraction: +0x18, floats +0x1C..+0x2C ----
    if ((w[6] & 3u) != 3u)
        *reinterpret_cast<int32_t*>(getIsInWater()) = static_cast<int32_t>(w[6] << 30) >> 30;
    if ((w[6] & 0x1Cu) != 0x1Cu)
        *reinterpret_cast<int32_t*>(getRefBlurLevel()) = static_cast<int32_t>(w[6] << 27) >> 29;
    if (f[7] != -1.0f)
        *reinterpret_cast<float*>(getRefractBlurSpeed()) = f[7];
    if (f[8] != -1.0f)
        *reinterpret_cast<float*>(getRefractBlurSpeedRand()) = f[8];
    if (f[9] != -1.0f)
        *reinterpret_cast<float*>(getRefractBlurLevel()) = f[9];
    if (f[10] != -1.0f)
        *reinterpret_cast<float*>(getRefractBlurLevelRand()) = f[10];
    if (f[11] != -1.0f)  // cvt.w.s -> int store
        *reinterpret_cast<int32_t*>(getRefractLengthRatio()) = static_cast<int32_t>(f[11]);
    if ((w[6] & 0x3FE0u) != 0x3FE0u)
        *reinterpret_cast<int32_t*>(getRefractBlendRatio()) = static_cast<int32_t>(w[6] << 18) >> 23;
    if ((w[6] & 0x7FC000u) != 0x7FC000u)
        *reinterpret_cast<int32_t*>(getRefractBrightness()) = static_cast<int32_t>(w[6] << 9) >> 23;
    // ---- misc: +0x30, +0x34 ----
    if (f[12] != -1.0f)
        *reinterpret_cast<float*>(getSpecularity()) = f[12];
    if (static_cast<int32_t>(w[13]) != -1)
        *reinterpret_cast<int32_t*>(getShadowIntensity()) = static_cast<int32_t>(w[13]);
    // ---- motion / camera blur: +0x38, floats +0x3C..+0x50 ----
    if ((w[14] & 0x1FFu) != 0x1FFu)
        *reinterpret_cast<int32_t*>(getMBlur()) = static_cast<int32_t>(w[14] << 23) >> 23;
    if ((w[14] & 0x600u) != 0x600u)
        *reinterpret_cast<int32_t*>(getCameraBlurSw()) = static_cast<int32_t>(w[14] << 21) >> 30;
    if ((w[14] & 0x1800u) != 0x1800u)
        *reinterpret_cast<int32_t*>(getBlurAlsoChara()) = static_cast<int32_t>(w[14] << 19) >> 30;
    if ((w[14] & 0x6000u) != 0x6000u)
        *reinterpret_cast<int32_t*>(getBlurWorkSize()) = static_cast<int32_t>(w[14] << 17) >> 30;
    if ((w[14] & 0x1F8000u) != 0x1F8000u)
        *reinterpret_cast<int32_t*>(getNBlurPlanes()) = static_cast<int32_t>(w[14] << 11) >> 26;
    if ((w[14] & 0x1FE00000u) != 0x1FE00000u)
        *reinterpret_cast<int32_t*>(getBlurIntensity()) = static_cast<int32_t>(w[14] << 3) >> 24;
    if (f[15] != -1.0f)
        *reinterpret_cast<float*>(getBlurZBase()) = f[15];
    // code order: +0x44, +0x48, then +0x40
    if (f[17] != -1.0f)
        *reinterpret_cast<float*>(getBlurMinThreshold()) = f[17];
    if (f[18] != -1.0f)
        *reinterpret_cast<float*>(getBlurMaxThreshold()) = f[18];
    if (f[16] != -1.0f)
        *reinterpret_cast<float*>(getBlurShutterSpeed()) = f[16];
    if (f[19] != -1.0f)
        *reinterpret_cast<float*>(getBlurXYZRatio()) = f[19];
    if (f[20] != -1.0f)
        *reinterpret_cast<float*>(getBlurCamMoveThreshold()) = f[20];
    // ---- boss effect: +0x54, halves +0x58, +0x5A ----
    if ((w[21] & 0x1Fu) != 0x1Fu)
        *reinterpret_cast<int32_t*>(getBossEffectBlurLevel()) = static_cast<int32_t>(w[21] << 27) >> 27;
    if ((w[21] & 0x3FE0u) != 0x3FE0u)
        *reinterpret_cast<int32_t*>(getBossEffectColorR()) = static_cast<int32_t>(w[21] << 18) >> 23;
    if ((w[21] & 0x7FC000u) != 0x7FC000u)
        *reinterpret_cast<int32_t*>(getBossEffectColorG()) = static_cast<int32_t>(w[21] << 9) >> 23;
    if ((w[21] & 0xFF800000u) != 0xFF800000u)
        *reinterpret_cast<int32_t*>(getBossEffectColorB()) = static_cast<int32_t>(w[21]) >> 23;
    if (h[0x58 / 2] != -1)
        *reinterpret_cast<int32_t*>(getBossEffectBlendRatio()) = h[0x58 / 2];
    if (h[0x5A / 2] != -1)
        *reinterpret_cast<int32_t*>(getBossEffectOutLine()) = h[0x5A / 2];
    // ---- fog mode and Z-fog divide: half +0x5C ----
    if (h[0x5C / 2] != -1) {
        *ps2ptr<int32_t>(static_cast<uint32_t>(getFogMode())) = (0 < h[0x5C / 2]) ? 1 : 0;
        *getZFogDivide() = h[0x5C / 2];
    }
}

// Exact port of effectSet (RETAIL MANAGER 0x4020D720)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020CED0 -- applies every list node head to tail, then clears the blur
// intensity when the last node's priority is >= 100; the fog record is .bss+0x70
// UPGRADED: coop_split_render -- the other half's pass keeps that player's effect state from its own last frame
// UPGRADED: mods -- effectSet is hookable
void effectSet() {
    AOM_MOD_HOOK(effectSet);
    if (::kernel::platform::coop::view().otherView)
        return;
    using ::kernel::ps2mem::ps2ptr;
    uint32_t node = ::fsEffectListHead();
    if (node != 0) {
        uint32_t last;
        do {
            fsEffectApply(*ps2ptr<int32_t>(node));
            last = node;
            node = ps2ptr<uint32_t>(node)[1];
        } while (node != 0);
        const uint32_t record = *ps2ptr<uint32_t>(last);
        if (!(static_cast<int32_t>(ps2ptr<uint32_t>(record)[1] << 4) < 1585))  // sll 4; slti 1585
            cameraBlurClearIntensityArray();
    }
    const int32_t fogWork = ::fsEffectFogRecord();
    if (fogWork == 0)
        return;
    const ::manager::FogEffect* const fog = ps2ptr<const ::manager::FogEffect>(static_cast<uint32_t>(fogWork));
    // float params +4..+0x10 (c.eq.s vs -1.0f; stores are float-register moves)
    if (fog->nearDist != -1.0f)
        *ps2ptr<float>(static_cast<uint32_t>(getFogNearDist())) = fog->nearDist;
    if (fog->farDist != -1.0f)
        *ps2ptr<float>(static_cast<uint32_t>(getFogFarDist())) = fog->farDist;
    if (fog->nearRate != -1.0f)
        *ps2ptr<float>(static_cast<uint32_t>(getFogNearRate())) = fog->nearRate;
    if (fog->farRate != -1.0f)
        *ps2ptr<float>(static_cast<uint32_t>(getFogFarRate())) = fog->farRate;
    // int params +0x14..+0x20 (beql vs -1)
    if (fog->colorR != -1)
        *ps2ptr<int32_t>(static_cast<uint32_t>(getFogColorR())) = fog->colorR;
    if (fog->colorG != -1)
        *ps2ptr<int32_t>(static_cast<uint32_t>(getFogColorG())) = fog->colorG;
    if (fog->colorB != -1)
        *ps2ptr<int32_t>(static_cast<uint32_t>(getFogColorB())) = fog->colorB;
    if (fog->offset != -1)
        *ps2ptr<int32_t>(static_cast<uint32_t>(getFogOffset())) = fog->offset;
    changeFogParam();  // tail call
}

}  // namespace manager
