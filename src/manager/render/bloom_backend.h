#pragma once

#include "../../debug/debug_hooks_backend.h"
#include <bgfx/bgfx.h>
#include <cstdint>
#include <SDL.h>

namespace manager {

struct BloomBackend {
    static constexpr bgfx::ViewId kViewBase = 100;       // grab/ladder/blur/upsample
    static constexpr bgfx::ViewId kViewComposite = 150;  // scene + bloom -> backbuffer

    static constexpr float kWeightCenter = 118.0f / 128.0f;  // eased solarFlareFeedbackAlpha (live)
    static constexpr float kWeightPm1 = 64.0f / 128.0f;      // 0x4030fcc0
    static constexpr float kWeightPm2 = 32.0f / 128.0f;      // 0x4030fcd0
    static constexpr float kWeightPm3 = 16.0f / 128.0f;      // 0x4030fce0

    bool initialized = false;
    bool active = false;                 // gate (solarFlareSw != 0)
    float intensityR = 175.0f / 128.0f;  // eased 0x4030fd10..1c (live frame values)
    float intensityG = 175.0f / 128.0f;
    float intensityB = 165.0f / 128.0f;
    float intensityA = 128.0f / 128.0f;  // composite source alpha (As) — live 128 = 1.0

    uint16_t m_w = 0, m_h = 0;
    bgfx::FrameBufferHandle m_sceneFB = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle m_sceneTex = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle m_rt256a = BGFX_INVALID_HANDLE, m_rt256b = BGFX_INVALID_HANDLE,
                            m_rt128a = BGFX_INVALID_HANDLE, m_rt128b = BGFX_INVALID_HANDLE,
                            m_rt64a = BGFX_INVALID_HANDLE, m_rt64b = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle m_blitProg = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_blitColor = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_blitTex = BGFX_INVALID_HANDLE;
    bgfx::VertexBufferHandle m_quadVb = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle m_quadIb = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout m_quadLayout;

    static bgfx::FrameBufferHandle makeRT(uint16_t s) {
        return bgfx::createFrameBuffer(s, s, bgfx::TextureFormat::RGBA8,
                                       BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    }

    void init(uint16_t w, uint16_t h, bgfx::ProgramHandle blitProg) {
        if (initialized)
            return;
        m_w = w;
        m_h = h;
        m_blitProg = blitProg;
        u_blitColor = bgfx::createUniform("u_blitColor", bgfx::UniformType::Vec4);
        s_blitTex = bgfx::createUniform("s_blitTex", bgfx::UniformType::Sampler);
        // Scene target at window size (the PS2 grabbed its 512x448 FB; our scene is
        // window-sized — the 256 grab resamples either way), with depth.
        bgfx::TextureHandle texs[2] = {
            bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
                                  BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST | BGFX_SAMPLER_U_CLAMP |
                                      BGFX_SAMPLER_V_CLAMP),
            bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST),
        };
        m_sceneFB = bgfx::createFrameBuffer(2, texs, true);
        m_sceneTex = texs[0];
        m_rt256a = makeRT(256);
        m_rt256b = makeRT(256);
        m_rt128a = makeRT(128);
        m_rt128b = makeRT(128);
        m_rt64a = makeRT(64);
        m_rt64b = makeRT(64);
        // Fullscreen quad (two tris), pos in NDC-ish [0..1] mapped via ortho per view.
        struct V {
            float x, y, z, u, v;
        };
        static const V verts[4] = {{0, 0, 0, 0, 0}, {1, 0, 0, 1, 0}, {0, 1, 0, 0, 1}, {1, 1, 0, 1, 1}};
        static const uint16_t idx[6] = {0, 1, 2, 1, 3, 2};
        m_quadLayout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .end();
        m_quadVb = bgfx::createVertexBuffer(bgfx::makeRef(verts, sizeof(verts)), m_quadLayout);
        m_quadIb = bgfx::createIndexBuffer(bgfx::makeRef(idx, sizeof(idx)));
        initialized = true;
        SDL_Log("[bloom] init %ux%u; chain 256/128/64x2; gate=%d", w, h, active ? 1 : 0);
    }

    void shutdown() {
        if (!initialized)
            return;
        for (auto fb : {m_sceneFB, m_rt256a, m_rt256b, m_rt128a, m_rt128b, m_rt64a, m_rt64b})
            if (bgfx::isValid(fb))
                bgfx::destroy(fb);
        if (bgfx::isValid(m_quadVb))
            bgfx::destroy(m_quadVb);
        if (bgfx::isValid(m_quadIb))
            bgfx::destroy(m_quadIb);
        if (bgfx::isValid(u_blitColor))
            bgfx::destroy(u_blitColor);
        if (bgfx::isValid(s_blitTex))
            bgfx::destroy(s_blitTex);
        initialized = false;
    }

    // Repoint view 0 into the scene FB (called from frameBegin when active).
    void beginFrame() {
        if (!initialized || !active)
            return;
        bgfx::setViewFrameBuffer(0, m_sceneFB);
    }

    // One weighted blit: draw `src` into the CURRENT view's target with uv offset
    // (in destination texels) and GS-style color/alpha; blend per `state`.
    void blit(bgfx::ViewId view, bgfx::TextureHandle src, float r, float g, float b, float a, uint64_t blend,
              float du = 0.0f, float dv = 0.0f, uint16_t dstSize = 0) {
        float ortho[16] = {2, 0, 0, 0, 0, -2, 0, 0, 0, 0, 1, 0, -1, 1, 0, 1};  // [0,1] -> NDC, y-down
        bgfx::setViewTransform(view, nullptr, ortho);
        float mtx[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        if (dstSize && (du != 0.0f || dv != 0.0f)) {
            mtx[12] = du / static_cast<float>(dstSize);
            mtx[13] = dv / static_cast<float>(dstSize);
        }
        bgfx::setTransform(mtx);
        bgfx::setVertexBuffer(0, m_quadVb);
        bgfx::setIndexBuffer(m_quadIb);
        bgfx::setTexture(0, s_blitTex, src);
        float c[4] = {r, g, b, a};
        bgfx::setUniform(u_blitColor, c);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | blend);
        AOM_DBG_DRAW(view, 0, 6);
        bgfx::submit(view, m_blitProg);
    }

    static bgfx::TextureHandle tex(bgfx::FrameBufferHandle fb) { return bgfx::getTexture(fb); }

    // The full chain (called once per frame after the scene is rendered into m_sceneFB).
    // Mirrors solarFlareBloomLadder mode 1: grab -> ladder -> 6x ping-pong cross-tap blur ->
    // upsample -> additive composite. Each GS sprite tap = one blended blit here.
    void submitPasses() {
        if (!initialized || !active)
            return;
        constexpr uint64_t kOpaque = 0;
        constexpr uint64_t kLerp = BGFX_STATE_BLEND_ALPHA;  // GS 0x44
        bgfx::ViewId v = kViewBase;
        auto pass = [&](bgfx::FrameBufferHandle dst, uint16_t size) {
            bgfx::setViewFrameBuffer(v, dst);
            bgfx::setViewRect(v, 0, 0, size, size);
            bgfx::setViewClear(v, 0);
            return v++;
        };
        // 1: grab + downsample ladder (LINEAR copies, weight 1.0 = 0x4030fcb0)
        blit(pass(m_rt256a, 256), m_sceneTex, 1, 1, 1, 1, kOpaque);
        blit(pass(m_rt128a, 128), tex(m_rt256a), 1, 1, 1, 1, kOpaque);
        blit(pass(m_rt64a, 64), tex(m_rt128a), 1, 1, 1, 1, kOpaque);
        // 2: gated 13-tap stage at 64 (decompile: center tap with the EASED weight
        // solarFlareFeedbackAlpha, then 12 cross taps +-1/+-2/+-3 px, all ALPHA 0x44 lerp).
        // GS draws into the same target it reads; bgfx needs the explicit ping-pong.
        {
            bgfx::ViewId pv = pass(m_rt64b, 64);
            bgfx::setViewClear(pv, BGFX_CLEAR_COLOR, 0x00000000);
            blit(pv, tex(m_rt64a), 1, 1, 1, kWeightCenter, kLerp);
            const float w_[3] = {kWeightPm1, kWeightPm2, kWeightPm3};
            for (int d = 1; d <= 3; d++) {
                blit(pv, tex(m_rt64a), 1, 1, 1, w_[d - 1], kLerp, (float)d, 0, 64);
                blit(pv, tex(m_rt64a), 1, 1, 1, w_[d - 1], kLerp, -(float)d, 0, 64);
                blit(pv, tex(m_rt64a), 1, 1, 1, w_[d - 1], kLerp, 0, (float)d, 64);
                blit(pv, tex(m_rt64a), 1, 1, 1, w_[d - 1], kLerp, 0, -(float)d, 64);
            }
        }
        // 3: upsample 64 -> 128
        blit(pass(m_rt128b, 128), tex(m_rt64b), 1, 1, 1, 1, kOpaque);
        // 4: ungated 12-tap cross stage at 128 (no center tap in the binary).
        {
            bgfx::ViewId pv = pass(m_rt128a, 128);
            blit(pv, tex(m_rt128b), 1, 1, 1, 1, kOpaque);  // canvas
            const float w_[3] = {kWeightPm1, kWeightPm2, kWeightPm3};
            for (int d = 1; d <= 3; d++) {
                blit(pv, tex(m_rt128b), 1, 1, 1, w_[d - 1], kLerp, (float)d, 0, 128);
                blit(pv, tex(m_rt128b), 1, 1, 1, w_[d - 1], kLerp, -(float)d, 0, 128);
                blit(pv, tex(m_rt128b), 1, 1, 1, w_[d - 1], kLerp, 0, (float)d, 128);
                blit(pv, tex(m_rt128b), 1, 1, 1, w_[d - 1], kLerp, 0, -(float)d, 128);
            }
        }
        // 5: upsample 128 -> 256
        blit(pass(m_rt256b, 256), tex(m_rt128a), 1, 1, 1, 1, kOpaque);
        submitComposite();
        static int s_logged = 0;
        if (s_logged < 2) {
            SDL_Log("[bloom] frame: grab+ladder+13tap@64+12tap@128+upsample+composite "
                    "(intensity %.2f/%.2f/%.2f As=%.2f) views %u..%u -> %u",
                    (double)intensityR, (double)intensityG, (double)intensityB, (double)intensityA, kViewBase,
                    static_cast<unsigned>(v - 1), kViewComposite);
            s_logged++;
        }
    }

    // 6: composite to the BACKBUFFER: scene copy, then bloom additive with the
    // eased RGBA quad 0x4030fd10..1c as the sprite color (TFX modulate; GS
    // ALPHA 0x48 Cs*As+Cd — premultiplied into rgb for the UNORM target).
    // Also a display frame with no GP pass (frame_interpolation), from the last frame's textures.
    void submitComposite() {
        if (!initialized || !active)
            return;
        constexpr uint64_t kOpaque = 0;
        const uint64_t kAdd = BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE);  // GS 0x48 (premult)
        bgfx::setViewFrameBuffer(kViewComposite, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(kViewComposite, 0, 0, m_w, m_h);
        bgfx::setViewClear(kViewComposite, 0);
        {
            float ortho[16] = {2, 0, 0, 0, 0, -2, 0, 0, 0, 0, 1, 0, -1, 1, 0, 1};
            bgfx::setViewTransform(kViewComposite, nullptr, ortho);
        }
        blit(kViewComposite, m_sceneTex, 1, 1, 1, 1, kOpaque);
        blit(kViewComposite, tex(m_rt256b), intensityR * intensityA, intensityG * intensityA, intensityB * intensityA,
             1.0f, kAdd);
    }
};

inline BloomBackend& getBloomBackend() {
    static BloomBackend instance;
    return instance;
}

}  // namespace manager
