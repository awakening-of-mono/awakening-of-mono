#pragma once
// The on-screen touch pad's pictures (kernel/pad/touch_pad_backend.h), drawn on the backbuffer after everything the
// game draws, at window resolution. Interface Style picks the button art: the game's icon set or the redrawn one.
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/pad/touch_pad_backend.h"
#include "../../kernel/render/gs_vram_backend.h"
#include "../../kernel/render/imgui_bgfx_backend.h"
#include "menu_widgets_backend.h"
#include "sprite_remaster_backend.h"
#include "sprite_remaster_buttons_backend.h"
#include "text_menu_backend.h"

namespace manager {
namespace touchdraw {

namespace tp = ::kernel::touchpad;

struct Tex {
    bgfx::TextureHandle tex = BGFX_INVALID_HANDLE;
    int w = 0, h = 0;
};
struct State {
    std::unordered_map<std::string, Tex> made;
    std::uint32_t epoch = 0;
    bool hd = false;
    float shown[tp::kButtons] = {};  // 0..1, how far each button has faded in
    float stick = 0.0f;
    std::uint64_t last = 0;
    bgfx::VertexLayout layout;
    bgfx::UniformHandle sampler = BGFX_INVALID_HANDLE;
};
inline State& state() {
    static State s;
    return s;
}

inline Tex make(const TextIcon& ic) {
    Tex t;
    if (ic.w <= 0 || ic.h <= 0)
        return t;
    t.w = ic.w;
    t.h = ic.h;
    t.tex = bgfx::createTexture2D(static_cast<std::uint16_t>(ic.w), static_cast<std::uint16_t>(ic.h), false, 1,
                                  bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                  bgfx::copy(ic.rgba.data(), static_cast<std::uint32_t>(ic.rgba.size())));
    return t;
}

// The picture for a key, made once. Nothing is kept for one that cannot be made yet (the art is not loaded).
inline Tex cached(const std::string& key, const std::function<bool(TextIcon&)>& paint) {
    State& s = state();
    const auto it = s.made.find(key);
    if (it != s.made.end())
        return it->second;
    if (s.made.size() > 120) {  // sizes left behind by the editor
        for (const auto& kv : s.made)
            spriteremaster::retire(kv.second.tex);
        s.made.clear();
    }
    TextIcon ic;
    if (!paint(ic))
        return {};
    return s.made[key] = make(ic);
}

struct Rgba {
    float r = 0, g = 0, b = 0, a = 0;  // straight, 0..255 and 0..1
};
inline void put(TextIcon& ic, int x, int y, const Rgba& c) {
    std::uint8_t* const d = &ic.rgba[(static_cast<std::size_t>(y) * ic.w + x) * 4];
    d[0] = static_cast<std::uint8_t>(std::clamp(c.r, 0.0f, 255.0f) + 0.5f);
    d[1] = static_cast<std::uint8_t>(std::clamp(c.g, 0.0f, 255.0f) + 0.5f);
    d[2] = static_cast<std::uint8_t>(std::clamp(c.b, 0.0f, 255.0f) + 0.5f);
    d[3] = static_cast<std::uint8_t>(std::clamp(c.a, 0.0f, 1.0f) * 255.0f + 0.5f);
}
inline Rgba over(const Rgba& top, const Rgba& under) {
    Rgba o;
    o.a = top.a + under.a * (1.0f - top.a);
    if (o.a <= 0.0f)
        return {top.r, top.g, top.b, 0.0f};
    const float t = top.a / o.a;
    o.r = top.r * t + under.r * (1 - t);
    o.g = top.g * t + under.g * (1 - t);
    o.b = top.b * t + under.b * (1 - t);
    return o;
}
inline void blank(TextIcon& ic, int w, int h) {
    ic.w = std::max(1, w);
    ic.h = std::max(1, h);
    ic.rgba.assign(static_cast<std::size_t>(ic.w) * ic.h * 4, 0);
}

// src at w x h pixels, bilinear up and averaged down, in premultiplied colour.
inline void resized(const TextIcon& src, int w, int h, std::vector<Rgba>& out) {
    out.assign(static_cast<std::size_t>(w) * h, Rgba{});
    const float fx = static_cast<float>(src.w) / w, fy = static_cast<float>(src.h) / h;
    const int n = std::clamp(static_cast<int>(std::ceil(std::max(fx, fy))), 1, 8);
    auto at = [&](int x, int y) -> Rgba {
        if (x < 0 || y < 0 || x >= src.w || y >= src.h)
            return {};
        const std::uint8_t* p = &src.rgba[(static_cast<std::size_t>(y) * src.w + x) * 4];
        const float a = p[3] / 255.0f;
        return {p[0] * a, p[1] * a, p[2] * a, a};
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            Rgba sum;
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const float sx = (x + (i + 0.5f) / n) * fx - 0.5f, sy = (y + (j + 0.5f) / n) * fy - 0.5f;
                    const int ix = static_cast<int>(std::floor(sx)), iy = static_cast<int>(std::floor(sy));
                    const float tx = sx - ix, ty = sy - iy;
                    const float k[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
                    const Rgba c[4] = {at(ix, iy), at(ix + 1, iy), at(ix, iy + 1), at(ix + 1, iy + 1)};
                    for (int q = 0; q < 4; ++q) {
                        sum.r += c[q].r * k[q];
                        sum.g += c[q].g * k[q];
                        sum.b += c[q].b * k[q];
                        sum.a += c[q].a * k[q];
                    }
                }
            Rgba& d = out[static_cast<std::size_t>(y) * w + x];
            d.a = sum.a / static_cast<float>(n * n);
            if (sum.a > 0.0f)
                d = {sum.r / sum.a, sum.g / sum.a, sum.b / sum.a, d.a};
        }
}

// A cell of the game's icon set.
inline bool iconCell(int u, int v, int w, int h, TextIcon& out) {
    const NtoTexture* t = textmenu::residentPixels(textmenu::residentForHash(textmenu::kButtonIconSet));
    if (!t || t->width < static_cast<std::uint32_t>(u + w) || t->height < static_cast<std::uint32_t>(v + h))
        return false;
    blank(out, w, h);
    for (int y = 0; y < h; ++y)
        std::memcpy(&out.rgba[static_cast<std::size_t>(y) * w * 4],
                    &t->rgba[(static_cast<std::size_t>(v + y) * t->width + u) * 4], static_cast<std::size_t>(w) * 4);
    return true;
}

// L3 and R3: the icon set draws the letters beside the stick; the pad lays them on it.
inline bool stickCell(int u, TextIcon& out) {
    TextIcon stick, letters;
    if (!iconCell(u, 59, 18, 17, stick) || !iconCell(u + 18, 59, 18, 17, letters))
        return false;
    out = stick;
    for (int y = 0; y < 17; ++y)
        for (int x = 0; x < 18; ++x) {
            const std::uint8_t* l = &letters.rgba[(static_cast<std::size_t>(y) * 18 + x) * 4];
            const std::uint8_t* s = &stick.rgba[(static_cast<std::size_t>(y) * 18 + x) * 4];
            put(out, x, y,
                over({static_cast<float>(l[0]), static_cast<float>(l[1]), static_cast<float>(l[2]), l[3] / 255.0f},
                     {static_cast<float>(s[0]), static_cast<float>(s[1]), static_cast<float>(s[2]), s[3] / 255.0f}));
        }
    return true;
}

// arm: the D-pad arm held, 0..3 up, right, down, left; -1 none.
inline bool originalArt(int b, int arm, TextIcon& out) {
    switch (b) {
    case tp::kL1:
        return iconCell(0, 0, 29, 20, out);
    case tp::kL2:
        return iconCell(29, 0, 29, 20, out);
    case tp::kR1:
        return iconCell(58, 0, 29, 20, out);
    case tp::kR2:
        return iconCell(87, 0, 29, 20, out);
    case tp::kTriangle:
        return iconCell(0, 20, 20, 19, out);
    case tp::kCircle:
        return iconCell(20, 20, 20, 19, out);
    case tp::kCross:
        return iconCell(40, 20, 20, 19, out);
    case tp::kSquare:
        return iconCell(60, 20, 20, 19, out);
    case tp::kStart:
        return iconCell(98, 20, 20, 19, out);
    case tp::kSelect:
        return iconCell(0, 39, 20, 20, out);
    case tp::kL3:
        return stickCell(0, out);
    case tp::kR3:
        return stickCell(36, out);
    default:
        return iconCell(20 + 18 * (arm + 1), 39, 18, 19, out);
    }
}

inline bool hdArt(int b, int arm, int scale, TextIcon& out) {
    const TextPack* sans = textPack(textmenu::kShared);
    if (!sans)
        return false;
    if (b == tp::kDpad) {
        static const char* const kArm[4] = {"DPAD_UP", "DPAD_RIGHT", "DPAD_DOWN", "DPAD_LEFT"};
        if (arm >= 0)
            return spriteremaster::buttonPicture(kArm[arm], sans->font, out, scale);
        // No arm held: the top half of the picture whose bottom arm is held, over the bottom half of its opposite.
        TextIcon up;
        if (!spriteremaster::buttonPicture("DPAD_UP", sans->font, up, scale) ||
            !spriteremaster::buttonPicture("DPAD_DOWN", sans->font, out, scale) || up.rgba.size() != out.rgba.size())
            return false;
        const std::size_t half = static_cast<std::size_t>(out.h / 2) * out.w * 4;
        std::memcpy(&out.rgba[half], &up.rgba[half], out.rgba.size() - half);
        return true;
    }
    if (b == tp::kL3 || b == tp::kR3) {
        std::vector<spriteremaster::ButtonLayer> layers;
        for (const spriteremaster::ButtonPicture& p : spriteremaster::kButtonPictures)
            if (std::string(p.token) == "ANALOG")
                layers.assign(p.layers, p.layers + p.n);
        if (layers.empty())
            return false;
        const spriteremaster::ButtonLabel text{
            b == tp::kL3 ? "L3" : "R3", 12.41f, 9.0f, 13.0f, true, 0.0f, 1.0f, 0.0f, 0, 0.0f, 0.0f};
        const spriteremaster::ButtonRingSet none{nullptr, nullptr, 0};
        layers.push_back({none, none, none, &text, 0xFFFFFF, 1.0f});
        return spriteremaster::paintPicture(layers.data(), layers.size(), 18.0f, 17.0f, sans->font, out, scale);
    }
    static const char* const kToken[tp::kButtons] = {"L2", "L1", "",         "",       "SELECT", "START", "",
                                                     "R2", "R1", "TRIANGLE", "SQUARE", "CIRCLE", "CROSS"};
    return spriteremaster::buttonPicture(kToken[b], sans->font, out, scale);
}

// A button at w x h pixels with its soft shadow, bright (1.5 times) while held. pad: the margin the shadow needs.
inline Tex buttonTex(int b, int arm, int w, int h, bool bright, int pad, float k) {
    const std::string key = std::string(tp::kDefs[b].key) + "|" + std::to_string(arm) + "|" + std::to_string(w) + "x" +
                            std::to_string(h) + (bright ? "b" : "");
    return cached(key, [&](TextIcon& ic) {
        TextIcon src;
        const int scale = std::clamp(static_cast<int>(std::ceil(w * 10.0f / tp::kDefs[b].artW)), 1, 24);
        if (!(state().hd && hdArt(b, arm, scale, src)) && !originalArt(b, arm, src))
            return false;
        std::vector<Rgba> art;
        resized(src, w, h, art);
        blank(ic, w + 2 * pad, h + 2 * pad);
        const std::size_t n = static_cast<std::size_t>(ic.w) * ic.h;
        std::vector<float> sh(n, 0.0f), tmp(n);
        const int drop = static_cast<int>(std::lround(2.0f * k)), r = std::max(1, static_cast<int>(std::lround(k)));
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                sh[static_cast<std::size_t>(std::min(ic.h - 1, y + pad + drop)) * ic.w + x + pad] =
                    art[static_cast<std::size_t>(y) * w + x].a;
        for (int pass = 0; pass < 4; ++pass) {
            const int dx = pass & 1 ? 0 : 1, dy = 1 - dx;
            for (int y = 0; y < ic.h; ++y)
                for (int x = 0; x < ic.w; ++x) {
                    float s = 0.0f;
                    for (int q = -r; q <= r; ++q) {
                        const int xx = x + q * dx, yy = y + q * dy;
                        if (xx >= 0 && yy >= 0 && xx < ic.w && yy < ic.h)
                            s += sh[static_cast<std::size_t>(yy) * ic.w + xx];
                    }
                    tmp[static_cast<std::size_t>(y) * ic.w + x] = s / static_cast<float>(2 * r + 1);
                }
            sh.swap(tmp);
        }
        const float gain = bright ? 1.5f : 1.0f;
        for (int y = 0; y < ic.h; ++y)
            for (int x = 0; x < ic.w; ++x) {
                Rgba c{0, 0, 0, 0.6f * sh[static_cast<std::size_t>(y) * ic.w + x]};
                const int ax = x - pad, ay = y - pad;
                if (ax >= 0 && ay >= 0 && ax < w && ay < h) {
                    Rgba a = art[static_cast<std::size_t>(ay) * w + ax];
                    a.r *= gain;
                    a.g *= gain;
                    a.b *= gain;
                    c = over(a, c);
                }
                put(ic, x, y, c);
            }
        return true;
    });
}

inline float coverage(float d) {
    return std::clamp(0.5f - d, 0.0f, 1.0f);
}
inline float roundBox(float x, float y, float hw, float hh, float r) {
    const float qx = std::fabs(x) - hw + r, qy = std::fabs(y) - hh + r;
    return std::min(std::max(qx, qy), 0.0f) + std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) - r;
}

// A rounded box w x h pixels (a circle when r is half of them), its line inside the edge. dash: a dashed line's on
// and off lengths.
struct BoxLook {
    float w, h, r, line;
    Rgba fill, edge;
    float on = 0.0f, off = 0.0f;
};
inline Tex boxTex(const std::string& name, const BoxLook& l) {
    const std::string key = name + std::to_string(static_cast<int>(std::lround(l.w))) + "x" +
                            std::to_string(static_cast<int>(std::lround(l.h)));
    return cached(key, [&](TextIcon& ic) {
        blank(ic, static_cast<int>(std::ceil(l.w)) + 2, static_cast<int>(std::ceil(l.h)) + 2);
        const bool round = l.r * 2.0f >= std::max(l.w, l.h) - 0.5f;
        for (int y = 0; y < ic.h; ++y)
            for (int x = 0; x < ic.w; ++x) {
                const float px = x + 0.5f - ic.w * 0.5f, py = y + 0.5f - ic.h * 0.5f;
                const float d = roundBox(px, py, l.w * 0.5f, l.h * 0.5f, l.r);
                float edge = coverage(d) * coverage(-(d + l.line));
                if (l.on > 0.0f) {
                    const bool flat = std::fabs(py) * l.w > std::fabs(px) * l.h;
                    const float along = round  ? (std::atan2(py, px) + 3.14159265f) * l.r
                                        : flat ? px + l.w * 0.5f
                                               : py + l.h * 0.5f;
                    const float full = round ? 6.2831853f * l.r : flat ? l.w : l.h;
                    const float n = std::max(1.0f, std::round(full / (l.on + l.off)));
                    if (std::fmod(along, full / n) > full / n * l.on / (l.on + l.off))
                        edge = 0.0f;
                }
                Rgba f = l.fill, e = l.edge;
                f.a *= coverage(d + (l.on > 0.0f ? 0.0f : l.line * 0.5f));
                e.a *= edge;
                put(ic, x, y, over(e, f));
            }
        return true;
    });
}

// The padlock, h pixels tall in a 20 x 23 box; shut or with its shackle swung open.
inline Tex lockTex(int h, bool shut) {
    return cached("lock" + std::to_string(h) + (shut ? "s" : "o"), [&](TextIcon& ic) {
        blank(ic, h * 20 / 23, h);
        const float s = 23.0f / static_cast<float>(h);
        for (int y = 0; y < ic.h; ++y)
            for (int x = 0; x < ic.w; ++x) {
                const float px = (x + 0.5f) * s, py = (y + 0.5f) * s;
                const float body = roundBox(px - 10.0f, py - 15.75f, 7.5f, 5.75f, 2.0f);
                auto post = [&](float at) { return std::hypot(px - at, py - std::clamp(py, 6.5f, 10.0f)); };
                const float ax = px - 10.0f, ay = py - 6.5f;
                const bool bow = ay <= 0.0f && (shut || std::atan2(-ay, ax) >= 0.34f);
                float d = std::min(bow ? std::fabs(std::hypot(ax, ay) - 4.5f) : 1e9f, post(5.5f));
                d = std::min(d, shut ? post(14.5f) : std::hypot(px - 14.24f, py - 5.0f));
                const float a = std::max(coverage(body / s), coverage((d - 1.1f) / s));
                put(ic, x, y, {242, 242, 242, a});
            }
        return true;
    });
}

inline Tex lineTex(const std::string& text, float em) {
    return cached("text" + text + "|" + std::to_string(static_cast<int>(std::lround(em))), [&](TextIcon& ic) {
        const TextPack* p = textPack(menuui::menuTextLanguage());
        if (!p)
            return false;
        const TextLine t = textRasterizeLine(p->menuFont.empty() ? p->font : p->menuFont, text, em);
        if (!t.r.valid())
            return false;
        ic.w = t.r.w;
        ic.h = t.r.h;
        ic.rgba = t.r.rgba;
        return true;
    });
}

struct Vert {
    float x, y, u, v;
    std::uint32_t color;
};
inline void quad(const Tex& t, float cx, float cy, float alpha) {
    if (!bgfx::isValid(t.tex) || alpha <= 0.004f)
        return;
    State& s = state();
    if (bgfx::getAvailTransientVertexBuffer(6, s.layout) < 6)
        return;
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, s.layout);
    Vert* const v = reinterpret_cast<Vert*>(tvb.data);
    const float x0 = std::round(cx - t.w * 0.5f), y0 = std::round(cy - t.h * 0.5f);
    const std::uint32_t c = (static_cast<std::uint32_t>(std::min(1.0f, alpha) * 255.0f + 0.5f) << 24) | 0xFFFFFFu;
    static const float kAt[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i)
        v[i] = {x0 + kAt[i][0] * t.w, y0 + kAt[i][1] * t.h, kAt[i][0], kAt[i][1], c};
    constexpr bgfx::ViewId kView = ::kernel::GsVramBackend::kHostCursor;
    const std::uint64_t st =
        BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
    bgfx::setTexture(0, s.sampler, t.tex);
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(st);
    AOM_DBG_DRAW(kView, st, 6);
    bgfx::submit(kView, imguiBgfxProgram());
}

}  // namespace touchdraw

// Once a display frame, just before the menu pointer.
inline void touchPadDraw() {
    using namespace touchdraw;
    if (!(tp::feed().active || tp::pad().editing) || AOM_DBG_ON(Hide2d) || !bgfx::isValid(imguiBgfxProgram()))
        return;
    tp::Pad& p = tp::pad();
    ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    if (!gsv.active || gsv.winW == 0 || gsv.winH == 0 || p.winW <= 0 || p.winH <= 0)
        return;
    State& s = state();
    if (!bgfx::isValid(s.sampler)) {
        s.sampler = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);
        s.layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
    }
    const std::uint32_t epoch = spriteremaster::epoch();
    if (epoch != s.epoch) {
        for (const auto& kv : s.made)
            spriteremaster::retire(kv.second.tex);
        s.made.clear();
        s.epoch = epoch;
    }
    s.hd = spriteremaster::enabled();

    const std::uint64_t t = SDL_GetPerformanceCounter();
    const float dt = std::min(
        0.1f, static_cast<float>(static_cast<double>(t - s.last) / static_cast<double>(SDL_GetPerformanceFrequency())));
    s.last = t;
    const float fade = dt * 1000.0f / static_cast<float>(tp::kFadeMs);
    const bool all = p.editing || SDL_GetTicks() - p.lastTouch < tp::kHideMs;
    const float op = static_cast<float>(p.layout.opacity) / 100.0f;
    const float wx = static_cast<float>(gsv.winW) / static_cast<float>(p.winW),
                wy = static_cast<float>(gsv.winH) / static_cast<float>(p.winH);
    const float k = tp::area().k, kp = k * wy;

    constexpr bgfx::ViewId kView = ::kernel::GsVramBackend::kHostCursor;
    bgfx::setViewFrameBuffer(kView, BGFX_INVALID_HANDLE);
    bgfx::setViewRect(kView, 0, 0, gsv.winW, gsv.winH);
    bgfx::setViewClear(kView, BGFX_CLEAR_NONE);
    bgfx::setViewMode(kView, bgfx::ViewMode::Sequential);
    float ortho[16];
    bx::mtxOrtho(ortho, 0.0f, static_cast<float>(gsv.winW), static_cast<float>(gsv.winH), 0.0f, 0.0f, 1.0f, 0.0f,
                 bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(kView, nullptr, ortho);

    const Rgba line{242, 242, 242, 0.75f}, dark{18, 18, 18, 0.3f};

    // The stick, in play and in the editor.
    const tp::Finger* const stick = tp::fingerAs(tp::Role::Stick);
    const bool stickPlace = p.editing || stick || !tp::menuUp();
    s.stick = std::clamp(s.stick + (stickPlace && (all || stick) ? fade : -fade), 0.0f, 1.0f);
    if (s.stick > 0.0f && stickPlace) {
        const tp::Area a = tp::area();
        float cx = a.x + tp::kStickRestX * k, cy = a.y + a.h - (tp::kFrameH - tp::kStickRestY) * k, dx = 0, dy = 0;
        if (stick) {
            cx = stick->x0;
            cy = stick->y0;
            dx = stick->x - stick->x0;
            dy = stick->y - stick->y0;
            const float m = std::hypot(dx, dy), most = tp::kStickTravel * k;
            if (m > most) {
                dx *= most / m;
                dy *= most / m;
            }
        }
        const float alpha = s.stick * (stick ? 0.9f : op * 0.6f);
        quad(boxTex("ring", {176 * kp, 176 * kp, 88 * kp, 3 * kp, dark, line}), cx * wx, cy * wy, alpha);
        quad(boxTex("knob", {84 * kp, 84 * kp, 42 * kp, 3 * kp, {64, 64, 64, 1}, {128, 128, 128, 1}}), (cx + dx) * wx,
             (cy + dy) * wy, alpha);
    }

    // The aim: where the finger began and where it is.
    const int attack = tp::buttonOfAction(::kernel::bindings::kAttack);
    if (const tp::Finger* f = tp::fingerOn(attack); f && p.host.aiming && !p.editing) {
        quad(boxTex("aim", {184 * kp, 184 * kp, 92 * kp, 2.5f * kp, {}, {242, 242, 242, 0.5f}, 7 * kp, 9 * kp}),
             f->x0 * wx, f->y0 * wy, 1.0f);
        quad(boxTex("finger", {60 * kp, 60 * kp, 30 * kp, 0.0f, {242, 242, 242, 0.35f}, {}}), f->x * wx, f->y * wy,
             1.0f);
    }

    // Grab's slide, under the buttons it passes.
    const int grab = tp::buttonOfAction(::kernel::bindings::kGrab);
    if (grab >= 0 && !p.editing && p.host.freePlay && (tp::fingerOn(grab) || p.locked == grab)) {
        const bool locked = p.locked == grab;
        const tp::Box home = tp::homeBox(grab);
        const float side = tp::lockSide(grab), slot = home.cx + side * tp::kLockSlide * k;
        const float drop = tp::lockDrop(grab), y = (home.cy + drop) * wy;
        const bool atLock = locked || drop != 0.0f;  // on another row the lock place stands alone
        const float width = atLock ? 194.0f : 344.0f;
        const float outer = slot + side * tp::kLockReach * k;  // the end the padlock is at
        const float cx = outer - side * width * 0.5f * k;
        quad(boxTex(atLock ? "trackl" : "track",
                    {width * kp, tp::kLockH * kp, 56 * kp, 2.5f * kp, {18, 18, 18, 0.45f}, {242, 242, 242, 0.7f}}),
             cx * wx, y, 1.0f);
        const bool shut = locked || tp::lockSlideOf(grab) >= tp::kLockAt / tp::kLockSlide;
        quad(lockTex(std::max(8, static_cast<int>(std::lround(46.0f * kp))), shut), (outer - side * 34.0f * k) * wx, y,
             1.0f);
    }

    const int margin = static_cast<int>(std::ceil(6.0f * kp));
    for (int b = 0; b < tp::kButtons; ++b) {
        const bool held = !p.editing && (tp::fingerOn(b) || p.linger[b] || p.locked == b);
        s.shown[b] = std::clamp(s.shown[b] + ((all || held) && !p.aside[b] ? fade : -fade), 0.0f, 1.0f);
        if (held)
            s.shown[b] = 1.0f;
        if (s.shown[b] <= 0.0f)
            continue;
        const tp::Box r = tp::boxOf(b);
        int arm = -1;
        if (b == tp::kDpad && held)
            arm = p.dpadBits & ::kernel::PadButton::UP      ? 0
                  : p.dpadBits & ::kernel::PadButton::RIGHT ? 1
                  : p.dpadBits & ::kernel::PadButton::DOWN  ? 2
                  : p.dpadBits & ::kernel::PadButton::LEFT  ? 3
                                                            : -1;
        quad(buttonTex(b, arm, std::max(4, static_cast<int>(std::lround(r.w * wx))),
                       std::max(4, static_cast<int>(std::lround(r.h * wy))), held, margin, kp),
             r.cx * wx, r.cy * wy, s.shown[b] * (held ? 1.0f : op));
    }

    // The editor's chosen button: a dashed outline and its size box.
    std::fill(std::begin(p.sizeBox), std::end(p.sizeBox), 0.0f);
    if (p.editing && p.selected >= 0) {
        const tp::Box r = tp::homeBox(p.selected);
        const float ow = r.w + 13.0f * k, oh = r.h + 13.0f * k;
        quad(boxTex("select", {ow * wx, oh * wy, 0.0f, 2.5f * kp, {}, {242, 242, 242, 0.75f}, 8 * kp, 5 * kp}),
             r.cx * wx, r.cy * wy, 1.0f);
        const tp::Area a = tp::area();
        const float bw = 220.0f * k, bh = 64.0f * k;
        const float cx = std::clamp(r.cx, a.x + bw * 0.5f + 15.0f * k, a.x + a.w - bw * 0.5f - 15.0f * k);
        float top = r.cy + r.h * 0.5f + 14.0f * k;
        if (top + bh > a.y + a.h - 10.0f * k)
            top = r.cy - r.h * 0.5f - 14.0f * k - bh;
        const float box[4] = {cx - bw * 0.5f, top, cx + bw * 0.5f, top + bh};
        std::copy(box, box + 4, p.sizeBox);
        const float cy = (top + bh * 0.5f) * wy;
        quad(boxTex("sizebox", {bw * wx, bh * wy, 6 * kp, 2 * kp, {18, 18, 18, 0.85f}, {225, 225, 225, 0.8f}}), cx * wx,
             cy, 1.0f);
        const Rgba ink{242, 242, 242, 1.0f};
        const Tex bar = boxTex("bar", {20 * kp, 3 * kp, 0.0f, 0.0f, ink, {}});
        quad(bar, (cx - 77.0f * k) * wx, cy, 1.0f);
        quad(lineTex(std::to_string(p.layout.at[p.selected].size) + "%", 28 * kp), cx * wx, cy, 1.0f);
        quad(bar, (cx + 77.0f * k) * wx, cy, 1.0f);
        quad(boxTex("post", {3 * kp, 20 * kp, 0.0f, 0.0f, ink, {}}), (cx + 77.0f * k) * wx, cy, 1.0f);
    }
}

}  // namespace manager
