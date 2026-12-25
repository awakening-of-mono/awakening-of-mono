#pragma once

#include <bgfx/bgfx.h>

#include <cstdint>
#include <cmath>
#include <cstring>  // std::memset / std::memcpy (blendFogLayers)
#include <algorithm>
#include "../../kernel/math/vu0_intrinsics.h"      // vu0::vec4f + the VU0 macro-op helpers
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 (SH_FsEffectDEFAULT)

// changeFogParam (0x4020DDD8) is defined at global scope: sprite/sprite_object.h is parsed outside
// any namespace.  A manager:: declaration would capture fs_effect_apply.cpp's unqualified call.
inline void changeFogParam();

namespace manager {

// Forward declarations for fog-factor helpers (defined in render/render_state.h).
// Avoids pulling in the full render_state.h while breaking the include cycle that
// arises when render_state.h is included before this header.
float getFogFactor0();
float getFogFactor1();

inline void graphSetFogParam(int32_t r, int32_t g, int32_t b, int32_t fogOffset, float fogA, float fogB);

inline int getFogNearDist();
inline int getFogFarDist();
inline int getFogNearRate();
inline int getFogFarRate();

struct FogParams {
    // Current (interpolated) fog parameters
    int mode = 1;            // 0x0f0: 0 = depth fog, non-0 = fog disabled/max
    float nearDist = 10.0f;  // 0x0f4
    float farDist = 200.0f;  // 0x0f8
    float nearRate = 0.0f;   // 0x0fc
    float farRate = 1.0f;    // 0x100
    float offset = 1.0f;     // 0x104
    int colorR = 200;        // 0x108
    int colorG = 200;        // 0x10c
    int colorB = 220;        // 0x110
    int fogOffset = 0;       // 0x114

    // Target params (for interpolation)
    int mode_tgt = 1;
    float near_tgt = 10.0f;
    float far_tgt = 200.0f;
    float nearRate_tgt = 0.0f;
    float farRate_tgt = 1.0f;
    int colorR_tgt = 200;
    int colorG_tgt = 200;
    int colorB_tgt = 220;
    int fogOffset_tgt = 0;

    // Default params (set by setFogParamDefault)
    int mode_def = 1;
    float near_def = 10.0f;
    float far_def = 200.0f;
    float nearRate_def = 0.0f;
    float farRate_def = 1.0f;
    int colorR_def = 200;
    int colorG_def = 200;
    int colorB_def = 220;
    int fogOffset_def = 0;

    // Interpolation state
    int interpTimer = 0;    // 0x4a0: countdown frames
    float fogScale = 1.0f;  // 0x4a4: per-frame scale
    int customBgColor = 0;  // 0x4ac

    // Front fog overlay (from drawFrontFog)
    int frontFogR = 0;      // 0x5a44
    int frontFogG = 0;      // 0x5a48
    int frontFogB = 0;      // 0x5a4c
    int frontFogAlpha = 0;  // 0x5a58 (0 = disabled)
};

struct FogBackend {
    FogParams params;

    // bgfx uniform handle for fog parameters
    bgfx::UniformHandle u_fogParams = BGFX_INVALID_HANDLE;  // vec4: (factor0, factor1, FGE, fixed F or -1)
    bgfx::UniformHandle u_fogColor = BGFX_INVALID_HANDLE;   // vec4: (r, g, b, alpha) normalized
    // fs_textured's GS texture LOD (GsVramBackend::lodParams), for the next applyUniforms only.
    bgfx::UniformHandle u_gsLod = BGFX_INVALID_HANDLE;
    mutable float nextLod[4] = {0.0f, 0.0f, 1.0f, 0.0f};
    void setDrawLod(const float lod[4]) { std::memcpy(nextLod, lod, sizeof(nextLod)); }
    // fs_textured's GS alpha test (x 1 = on, ATST, AREF, 1 = the failing texels), next draw only.
    bgfx::UniformHandle u_gsAtest = BGFX_INVALID_HANDLE;
    mutable float nextAtest[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    void setDrawAtest(const float t[4]) { std::memcpy(nextAtest, t, sizeof(nextAtest)); }
    // fs_textured's VU1 clip near plane (x = view depth, 0 = none), next draw only.
    bgfx::UniformHandle u_gsClip = BGFX_INVALID_HANDLE;
    mutable float nextClip[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    void setDrawClip(float nearDepth) { nextClip[0] = nearDepth; }
    // u_gsClip.x as the last applyUniforms wrote it (GsMeshBackend::modelProgramFor).
    mutable float appliedClip = 0.0f;
    // True when the next draw's u_gsLod.x, u_gsAtest.x and u_gsClip.x take none of the branches fs_ptclhalf_lean
    // leaves out.
    bool nextDrawLean() const { return nextLod[0] <= 0.5f && nextAtest[0] <= 0.5f && nextClip[0] <= 0.0f; }
    // fs_textured's u_gsAmpT (x 1 = writes Cs x As, ntohalf::ampBlend), next draw only. bgfx keeps a
    // uniform's value, so it is written only when it changes: a second write in one draw is a bgfx error.
    bgfx::UniformHandle u_gsAmpT = BGFX_INVALID_HANDLE;
    mutable bool nextAmp = false;
    mutable bool liveAmp = false;
    void setDrawAmp(bool on) { nextAmp = on; }
    // u_gsAmpT.y, next draw only: 1 when the draw's blend leaves the target as it was at a written alpha of 0
    // (source factor SRC_ALPHA, or ONE on Cs x As; destination factor 1 there), so fs_textured drops those pixels.
    mutable bool nextSkipClear = false;
    mutable bool liveSkipClear = false;
    void setDrawSkipClear(bool on) { nextSkipClear = on; }
    // Eye glow (manager/geometry/eye_glow_backend.h): fs_modeltex's u_eyeTone, x > 0 = the eye
    // surface's brightness x and contrast y; held until set again, written only when it changes.
    bgfx::UniformHandle u_eyeTone = BGFX_INVALID_HANDLE;
    float eyeTone[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    mutable float liveTone[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    // PC enhancement (soft particles, GsVramBackend::softView), next draw only: u_softParams =
    // (fade range in view depth, 0 = off; a, b of NDC z = a d + b), u_softProj = the projection's
    // p10, p11, p14, p15, s_sceneDepth = the depth copy at stage 1.
    bgfx::UniformHandle u_softParams = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_softProj = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_sceneDepth = BGFX_INVALID_HANDLE;
    mutable float nextSoft[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    mutable float nextSoftProj[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    mutable bgfx::TextureHandle nextSoftDepth = BGFX_INVALID_HANDLE;
    // Stage 1 of every other draw: fs_textured declares s_sceneDepth, and Vulkan needs each declared
    // sampler bound.
    bgfx::TextureHandle noSceneDepth = BGFX_INVALID_HANDLE;
    // Stage 1 of the next draw without a soft fade, in place of noSceneDepth (a half-size particle card's reduced
    // depth, fs_ptclhalf's Z test): bgfx warns at a second setTexture on one stage in a draw.
    mutable bgfx::TextureHandle nextSceneDepth = BGFX_INVALID_HANDLE;
    void setDrawSceneDepth(bgfx::TextureHandle depth) { nextSceneDepth = depth; }
    void setDrawSoft(bgfx::TextureHandle depth, float range, const float proj4[4], const float ndc[2]) {
        nextSoftDepth = depth;
        nextSoft[0] = range;
        nextSoft[1] = ndc[0];
        nextSoft[2] = ndc[1];
        std::memcpy(nextSoftProj, proj4, sizeof(nextSoftProj));
    }

    bool initialized = false;

    void init() {
        u_fogParams = bgfx::createUniform("u_fogParams", bgfx::UniformType::Vec4);
        u_fogColor = bgfx::createUniform("u_fogColor", bgfx::UniformType::Vec4);
        u_gsLod = bgfx::createUniform("u_gsLod", bgfx::UniformType::Vec4);
        u_gsAtest = bgfx::createUniform("u_gsAtest", bgfx::UniformType::Vec4);
        u_gsClip = bgfx::createUniform("u_gsClip", bgfx::UniformType::Vec4);
        u_gsAmpT = bgfx::createUniform("u_gsAmpT", bgfx::UniformType::Vec4);
        liveAmp = false;
        u_eyeTone = bgfx::createUniform("u_eyeTone", bgfx::UniformType::Vec4);
        std::memset(liveTone, 0, sizeof(liveTone));
        u_softParams = bgfx::createUniform("u_softParams", bgfx::UniformType::Vec4);
        u_softProj = bgfx::createUniform("u_softProj", bgfx::UniformType::Vec4);
        s_sceneDepth = bgfx::createUniform("s_sceneDepth", bgfx::UniformType::Sampler);
        const float far = 1.0f;
        noSceneDepth = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::R32F, BGFX_SAMPLER_POINT,
                                             bgfx::copy(&far, sizeof(far)));
        initialized = true;
    }

    void destroy() {
        if (bgfx::isValid(u_fogParams))
            bgfx::destroy(u_fogParams);
        if (bgfx::isValid(u_fogColor))
            bgfx::destroy(u_fogColor);
        if (bgfx::isValid(u_gsLod))
            bgfx::destroy(u_gsLod);
        if (bgfx::isValid(u_gsAtest))
            bgfx::destroy(u_gsAtest);
        if (bgfx::isValid(u_gsClip))
            bgfx::destroy(u_gsClip);
        if (bgfx::isValid(noSceneDepth))
            bgfx::destroy(noSceneDepth);
        noSceneDepth = BGFX_INVALID_HANDLE;
        for (bgfx::UniformHandle* u : {&u_softParams, &u_softProj, &s_sceneDepth, &u_gsAmpT, &u_eyeTone}) {
            if (bgfx::isValid(*u))
                bgfx::destroy(*u);
            *u = BGFX_INVALID_HANDLE;
        }
        u_gsClip = BGFX_INVALID_HANDLE;
        u_gsLod = BGFX_INVALID_HANDLE;
        u_gsAtest = BGFX_INVALID_HANDLE;
        u_fogParams = BGFX_INVALID_HANDLE;
        u_fogColor = BGFX_INVALID_HANDLE;
        initialized = false;
    }

    void setFogParamDefault() {
        params.mode = params.mode_def;
        params.farDist = params.far_def;
        params.farRate = params.farRate_def;
        params.colorR = params.colorR_def;
        params.colorB = params.colorB_def;

        params.mode_tgt = params.mode_def;
        params.far_tgt = params.far_def;
        params.farRate_tgt = params.farRate_def;
        params.colorR_tgt = params.colorR_def;
        params.colorB_tgt = params.colorB_def;

        params.nearDist = params.near_def;
        params.nearRate = params.nearRate_def;
        params.colorG = params.colorG_def;
        params.fogOffset = params.fogOffset_def;

        params.near_tgt = params.near_def;
        params.nearRate_tgt = params.nearRate_def;
        params.colorG_tgt = params.colorG_def;
        params.fogOffset_tgt = params.fogOffset_def;
    }

    void applyUniforms(bool fge) const { applyUniforms(getFogFactor0(), getFogFactor1(), fge); }

    // A draw that carries its own fog pair (the particle packet's data memory 25 .x / .w).
    void applyUniforms(float factor0, float factor1, bool fge, float fixedF = -1.0f) const {
        if (!initialized)
            return;

        float fogParamsVec[4] = {factor0, factor1, fge ? 1.0f : 0.0f, fixedF};
        bgfx::setUniform(u_fogParams, fogParamsVec);
        bgfx::setUniform(u_gsLod, nextLod);
        nextLod[0] = 0.0f;
        bgfx::setUniform(u_gsAtest, nextAtest);
        nextAtest[0] = 0.0f;
        bgfx::setUniform(u_gsClip, nextClip);
        appliedClip = nextClip[0];
        nextClip[0] = 0.0f;
        bgfx::setUniform(u_softParams, nextSoft);
        if (nextSoft[0] > 0.0f) {
            bgfx::setUniform(u_softProj, nextSoftProj);
            bgfx::setTexture(1, s_sceneDepth, nextSoftDepth);
        } else {
            bgfx::setTexture(1, s_sceneDepth, bgfx::isValid(nextSceneDepth) ? nextSceneDepth : noSceneDepth);
        }
        nextSoft[0] = 0.0f;
        nextSceneDepth = BGFX_INVALID_HANDLE;
        if (nextAmp != liveAmp || nextSkipClear != liveSkipClear) {
            const float amp[4] = {nextAmp ? 1.0f : 0.0f, nextSkipClear ? 1.0f : 0.0f, 0.0f, 0.0f};
            bgfx::setUniform(u_gsAmpT, amp);
            liveAmp = nextAmp;
            liveSkipClear = nextSkipClear;
        }
        nextAmp = false;
        nextSkipClear = false;
        if (std::memcmp(eyeTone, liveTone, sizeof(liveTone)) != 0) {
            bgfx::setUniform(u_eyeTone, eyeTone);
            std::memcpy(liveTone, eyeTone, sizeof(liveTone));
        }

        const ::manager::FogCellParams* const cur = fogCurrentParams();
        float fogColorVec[4] = {cur->colorR / 255.0f, cur->colorG / 255.0f, cur->colorB / 255.0f, 1.0f};
        bgfx::setUniform(u_fogColor, fogColorVec);
    }

    // The GS fog blend on one untextured vertex colour: C = (F*C + (255-F)*FOGCOL) / 255.
    static void blendVertex(uint8_t& r, uint8_t& g, uint8_t& b, uint32_t F, uint32_t fr, uint32_t fg, uint32_t fb) {
        r = static_cast<uint8_t>((F * r + (255u - F) * fr) / 255u);
        g = static_cast<uint8_t>((F * g + (255u - F) * fg) / 255u);
        b = static_cast<uint8_t>((F * b + (255u - F) * fb) / 255u);
    }

    // The fog colour fs_textured uses, as 0..255 integers.
    static void fogColor(uint32_t& r, uint32_t& g, uint32_t& b) {
        const ::manager::FogCellParams* const cur = fogCurrentParams();
        r = static_cast<uint32_t>(cur->colorR) & 0xFFu;
        g = static_cast<uint32_t>(cur->colorG) & 0xFFu;
        b = static_cast<uint32_t>(cur->colorB) & 0xFFu;
    }
};

// Global fog backend instance
inline FogBackend& getFogBackend() {
    static FogBackend instance;
    return instance;
}

}  // namespace manager

#include "fog_effect.h"

inline void fsEffectDefault();

namespace manager {}  // namespace manager

#include "../effects/fs_effect_manager.h"
#include "../render/screen_overlay_draw.h"
#include "../render/bg_color_lock.h"
#include "../render/fog_target_params.h"
#include "fog_col_man.h"
// === end transitional wrapper ===
