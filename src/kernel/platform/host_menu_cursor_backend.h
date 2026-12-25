#pragma once
// menu_mouse_cursor (PC upgrade): a white triangle pointer over the menus that take the host mouse
// (hostMenuWantsMouse), drawn on the backbuffer at window resolution after the present, at the
// pointer's position read just before bgfx::frame. The system pointer is hidden while such a menu is
// up; with the mouse captured, a debug tool holding it, or no menu, the system pointer is left as is.
// Shown once the mouse moves; hidden on a pad button, a stick past PAD_DEADZONE or a key (PadSystem::
// takePadUsed), and after the mouse rests 5 seconds.
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../pad/pad.h"
#include "../render/gs_vram_backend.h"
#include "../render/render_backend.h"
#include "host_menu_mouse_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {

struct HostMenuCursor {
    static constexpr bgfx::ViewId kView = GsVramBackend::kHostCursor;
    static constexpr uint32_t kRestMs = 5000;

    bool allowed = false;  // set by the host frame: the mouse free and no debug tool holding it
    bool active = false;   // the mouse moved since the pad or keyboard was last used
    bool osHidden = false;
    uint32_t movedAt = 0;
    int lastX = INT_MIN, lastY = INT_MIN;

    int height = 0, texW = 0, texH = 0, tipX = 0, tipY = 0;
    bgfx::TextureHandle arrow = BGFX_INVALID_HANDLE, shadow = BGFX_INVALID_HANDLE;

    // menu_mouse_cursor (empty: on), re-read after each SettingsBackend::save().
    static bool enabled() {
        static bool on = true;
        static uint32_t seen = ~0u;
        if (seen != settingsGeneration()) {
            seen = settingsGeneration();
            const char* v = setting("AOM_MENU_MOUSE_CURSOR");
            on = !(v && *v) || std::atoi(v) != 0;
        }
        return on;
    }

    // The pointer in window pixels now: the system's position (not the last event pump's), or the
    // scripted one.
    static bool pointerNow(SDL_Window* window, int& x, int& y) {
        const HostMenuMouse& m = hostMenuMouse();
        if (::aom::dbg::mouseScriptActive()) {
            x = m.x;
            y = m.y;
            return m.valid;
        }
        if (!window || SDL_GetMouseFocus() != window)
            return false;
        int gx = 0, gy = 0, wx = 0, wy = 0, ww = 0, wh = 0;
        SDL_GetGlobalMouseState(&gx, &gy);
        SDL_GetWindowPosition(window, &wx, &wy);
        SDL_GetWindowSize(window, &ww, &wh);
        x = gx - wx;
        y = gy - wy;
        if (x < 0 || y < 0 || x >= ww || y >= wh)
            SDL_GetMouseState(&x, &y);
        return ww > 0 && wh > 0;
    }

    // A pointer triangle in units of its height h: the tip (the hotspot) at the top left, the left edge
    // straight down, the third corner down and right at 45 degrees.
    static float coverage(float px, float py) {
        return px >= 0.0f && py <= 1.0f && py >= px && py <= 1.0f - 0.4286f * px ? 1.0f : 0.0f;
    }

    // Two textures for a pointer h pixels tall: the arrow's coverage (drawn with a screen blend, so
    // white over the picture at that coverage) and 1 - the shadow's (drawn with a multiply blend).
    void build(int h) {
        if (bgfx::isValid(arrow))
            bgfx::destroy(arrow);
        if (bgfx::isValid(shadow))
            bgfx::destroy(shadow);
        height = h;
        const float H = static_cast<float>(h);
        const float offX = std::max(1.0f, 0.04f * H), offY = std::max(1.0f, 0.09f * H);
        const int blur = std::max(1, static_cast<int>(std::lround(0.05f * H)));
        const int pad = static_cast<int>(std::ceil(std::max(offX, offY))) + 3 * blur + 2;
        tipX = tipY = pad;
        texW = static_cast<int>(std::ceil(0.7f * H)) + 2 * pad;
        texH = static_cast<int>(std::ceil(H)) + 2 * pad;
        const size_t n = static_cast<size_t>(texW) * texH;
        std::vector<float> cov(n, 0.0f), sh(n, 0.0f);
        constexpr int kSub = 4;
        auto sample = [&](float ox, float oy, int x, int y) {
            float c = 0.0f;
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx)
                    c += coverage((x - pad - ox + (sx + 0.5f) / kSub) / H, (y - pad - oy + (sy + 0.5f) / kSub) / H);
            return c / (kSub * kSub);
        };
        for (int y = 0; y < texH; ++y)
            for (int x = 0; x < texW; ++x) {
                cov[static_cast<size_t>(y) * texW + x] = sample(0.0f, 0.0f, x, y);
                sh[static_cast<size_t>(y) * texW + x] = sample(offX, offY, x, y);
            }
        std::vector<float> tmp(n);
        for (int pass = 0; pass < 3; ++pass) {
            for (int y = 0; y < texH; ++y)
                for (int x = 0; x < texW; ++x) {
                    float s = 0.0f;
                    for (int k = -blur; k <= blur; ++k)
                        s += sh[static_cast<size_t>(y) * texW + std::clamp(x + k, 0, texW - 1)];
                    tmp[static_cast<size_t>(y) * texW + x] = s / (2 * blur + 1);
                }
            for (int y = 0; y < texH; ++y)
                for (int x = 0; x < texW; ++x) {
                    float s = 0.0f;
                    for (int k = -blur; k <= blur; ++k)
                        s += tmp[static_cast<size_t>(std::clamp(y + k, 0, texH - 1)) * texW + x];
                    sh[static_cast<size_t>(y) * texW + x] = s / (2 * blur + 1);
                }
        }
        std::vector<uint8_t> a(n * 4), s(n * 4);
        for (size_t i = 0; i < n; ++i) {
            const uint8_t c = static_cast<uint8_t>(std::lround(255.0f * cov[i]));
            const uint8_t d = static_cast<uint8_t>(std::lround(255.0f * (1.0f - 0.6f * sh[i])));
            a[i * 4 + 0] = a[i * 4 + 1] = a[i * 4 + 2] = c;
            s[i * 4 + 0] = s[i * 4 + 1] = s[i * 4 + 2] = d;
            a[i * 4 + 3] = s[i * 4 + 3] = 0xFF;
        }
        const uint64_t flags = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_POINT;
        arrow = bgfx::createTexture2D(static_cast<uint16_t>(texW), static_cast<uint16_t>(texH), false, 1,
                                      bgfx::TextureFormat::RGBA8, flags,
                                      bgfx::copy(a.data(), static_cast<uint32_t>(a.size())));
        shadow = bgfx::createTexture2D(static_cast<uint16_t>(texW), static_cast<uint16_t>(texH), false, 1,
                                       bgfx::TextureFormat::RGBA8, flags,
                                       bgfx::copy(s.data(), static_cast<uint32_t>(s.size())));
    }

    // Once a frame, the last submission before bgfx::frame.
    void submit(SDL_Window* window) {
        const bool menu = enabled() && allowed && hostMenuWantsMouse();
        int x = 0, y = 0;
        const bool have = pointerNow(window, x, y);
        const uint32_t now = SDL_GetTicks();
        if (have && (x != lastX || y != lastY)) {
            if (lastX != INT_MIN) {
                active = true;
                movedAt = now;
            }
            lastX = x;
            lastY = y;
        }
        if (::kernel::getPadSystem().takePadUsed() || now - movedAt > kRestMs)
            active = false;
        if (menu != osHidden) {
            SDL_ShowCursor(menu ? SDL_DISABLE : SDL_ENABLE);
            osHidden = menu;
        }
        if (!menu || !have || !active || AOM_DBG_ON(Hide2d))
            return;

        GsVramBackend& gsv = getGsVramBackend();
        int ww = 0, wh = 0;
        if (window)
            SDL_GetWindowSize(window, &ww, &wh);
        if (!gsv.active || !bgfx::isValid(gsv.blitProgram) || gsv.winW == 0 || gsv.winH == 0 || ww <= 0 || wh <= 0)
            return;
        uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
        gsv.presentRect(rx, ry, rw, rh);
        // A desktop pointer's height: 24/960 of the picture.
        const int h = std::clamp(static_cast<int>(std::lround((rh ? rh : gsv.winH) * 24.0f / 960.0f)), 12, 128);
        if (h != height || !bgfx::isValid(arrow))
            build(h);
        if (bgfx::getAvailTransientVertexBuffer(12, ::render::Vertex::layout) < 12)
            return;

        const float bx = std::floor(static_cast<float>(x) * gsv.winW / ww) - tipX;
        const float by = std::floor(static_cast<float>(y) * gsv.winH / wh) - tipY;
        bgfx::setViewFrameBuffer(kView, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(kView, 0, 0, gsv.winW, gsv.winH);
        bgfx::setViewClear(kView, BGFX_CLEAR_NONE);
        bgfx::setViewMode(kView, bgfx::ViewMode::Sequential);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, static_cast<float>(gsv.winW), static_cast<float>(gsv.winH), 0.0f, 0.0f, 1.0f, 0.0f,
                     bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(kView, nullptr, ortho);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        auto quad = [&](bgfx::TextureHandle tex, uint64_t blend) {
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
            auto* v = reinterpret_cast<::render::Vertex*>(tvb.data);
            auto put = [&](int i, float u, float t) {
                v[i] = ::render::Vertex{};
                v[i].x = bx + u * texW;
                v[i].y = by + t * texH;
                v[i].u = u;
                v[i].v = flipV ? 1.0f - t : t;
                v[i].color = 0xFFFFFFFFu;
            };
            put(0, 0, 0);
            put(1, 1, 0);
            put(2, 1, 1);
            put(3, 0, 0);
            put(4, 1, 1);
            put(5, 0, 1);
            const float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            bgfx::setUniform(gsv.u_blitColor, one);
            bgfx::setTexture(0, gsv.s_blitTex, tex);
            bgfx::setVertexBuffer(0, &tvb);
            const uint64_t state = BGFX_STATE_WRITE_RGB | blend;
            bgfx::setState(state);
            AOM_DBG_DRAW(kView, state, 6);
            bgfx::submit(kView, gsv.blitProgram);
        };
        quad(shadow, BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_SRC_COLOR));
        quad(arrow, BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_INV_DST_COLOR, BGFX_STATE_BLEND_ONE));
    }
};

inline HostMenuCursor& hostMenuCursor() {
    static HostMenuCursor c;
    return c;
}

}  // namespace platform
}  // namespace kernel
