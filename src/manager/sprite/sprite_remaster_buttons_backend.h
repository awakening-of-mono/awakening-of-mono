#pragma once
// UI sprite remaster, button pictures (PC upgrade, setting sprite_remaster):
// the picture tokens (textmenu::iconSource, the keycaps and the mouse) drawn from the approved preview's layers at
// twice the display's scale, labels in the shared pack's font.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "sprite_remaster_backend.h"
#include "text_font_backend.h"

namespace manager {
namespace spriteremaster {

struct ButtonRingSet {
    const float* pts;  // x, y pairs, texels from the picture's top left
    const uint16_t* rings;
    uint16_t n;
};

// One line of text, laid out as SVG's <text> in a group of matrix(1 0 0 d 0 f): x the middle (or the start) of its
// advance, y its baseline, em its font-size, length its textLength (0: its own), rim a stroke painted under it.
struct ButtonLabel {
    const char* text;
    float em, x, y;
    bool middle;
    float length, d, f;
    uint32_t rimRgb;
    float rimAlpha, rimWidth;
};

// Painted over the layers before it: fill (nonzero) less minus, within clip (none when empty); or a label.
struct ButtonLayer {
    ButtonRingSet fill, minus, clip;
    const ButtonLabel* label;
    uint32_t rgb;
    float alpha;
};

struct ButtonPicture {
    const char* token;
    float w, h;  // texels
    const ButtonLayer* layers;
    uint16_t n;
};

#include "sprite_remaster_buttons.inc"

// Pixels per texel of a button picture: twice the display's scale, as the host's own button pictures are drawn at
// twice the art's texel size. 0: no display yet.
inline int buttonScale() {
    return 2 * displayScale();
}

struct Crossing {
    float x;
    int dir;
};

inline void crossingsAt(const ButtonRingSet& s, float y, std::vector<Crossing>& out) {
    out.clear();
    const float* q = s.pts;
    for (uint16_t r = 0; r < s.n; q += 2 * s.rings[r], ++r)
        for (uint16_t i = 0, j = static_cast<uint16_t>(s.rings[r] - 1); i < s.rings[r]; j = i++) {
            const float ax = q[2 * j], ay = q[2 * j + 1], bx = q[2 * i], by = q[2 * i + 1];
            if (ay <= y && by > y)
                out.push_back({ax + (y - ay) * (bx - ax) / (by - ay), 1});
            else if (by <= y && ay > y)
                out.push_back({ax + (y - ay) * (bx - ax) / (by - ay), -1});
        }
    std::sort(out.begin(), out.end(), [](const Crossing& a, const Crossing& b) { return a.x < b.x; });
}

// Walks one sub-row's samples left to right: inside(x) for ascending x.
struct RowWalk {
    const std::vector<Crossing>& c;
    size_t i = 0;
    int wind = 0;
    bool inside(float x) {
        while (i < c.size() && c[i].x < x)
            wind += c[i++].dir;
        return wind != 0;
    }
};

// A layer of rings, 4x4 samples a pixel, by scanline.
inline void paintRings(Canvas& c, const ButtonLayer& L) {
    if (L.fill.n == 0)
        return;
    size_t np = 0;
    for (uint16_t r = 0; r < L.fill.n; ++r)
        np += L.fill.rings[r];
    float lx = 1e9f, ly = 1e9f, hx = -1e9f, hy = -1e9f;
    for (size_t i = 0; i < np; ++i) {
        lx = std::min(lx, L.fill.pts[2 * i]);
        hx = std::max(hx, L.fill.pts[2 * i]);
        ly = std::min(ly, L.fill.pts[2 * i + 1]);
        hy = std::max(hy, L.fill.pts[2 * i + 1]);
    }
    const float K = static_cast<float>(c.k);
    const int x0 = std::max(0, static_cast<int>(std::floor(lx * K))),
              x1 = std::min(c.w, static_cast<int>(std::ceil(hx * K)) + 1);
    const int y0 = std::max(0, static_cast<int>(std::floor(ly * K))),
              y1 = std::min(c.h, static_cast<int>(std::ceil(hy * K)) + 1);
    if (x0 >= x1 || y0 >= y1)
        return;
    const int bw = x1 - x0;
    std::vector<uint8_t> count(static_cast<size_t>(bw) * (y1 - y0), 0);
    std::vector<Crossing> cf, cm, cc;
    for (int sy = y0 * kSub; sy < y1 * kSub; ++sy) {
        const float y = (sy + 0.5f) / (kSub * K);
        crossingsAt(L.fill, y, cf);
        if (cf.empty())
            continue;
        if (L.minus.n)
            crossingsAt(L.minus, y, cm);
        if (L.clip.n)
            crossingsAt(L.clip, y, cc);
        RowWalk wf{cf}, wm{cm}, wc{cc};
        uint8_t* row = &count[static_cast<size_t>(sy / kSub - y0) * bw];
        for (int sx = x0 * kSub; sx < x1 * kSub; ++sx) {
            const float x = (sx + 0.5f) / (kSub * K);
            const bool f = wf.inside(x);
            const bool m = L.minus.n && wm.inside(x);
            const bool k = !L.clip.n || wc.inside(x);
            if (f && !m && k)
                ++row[sx / kSub - x0];
        }
    }
    const float src[3] = {static_cast<float>((L.rgb >> 16) & 0xFF), static_cast<float>((L.rgb >> 8) & 0xFF),
                          static_cast<float>(L.rgb & 0xFF)};
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const int n = count[static_cast<size_t>(y - y0) * bw + (x - x0)];
            if (n != 0)
                blend(&c.rgba[(static_cast<size_t>(y) * c.w + x) * 4], src, L.alpha * n / (kSub * kSub));
        }
}

// Bilinear sample of an alpha plane (W x H) at pixel position (x, y), 0 outside.
inline float sampleAlpha(const std::vector<float>& a, int W, int H, float x, float y) {
    x -= 0.5f;
    y -= 0.5f;
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const float fx = x - ix, fy = y - iy;
    auto at = [&](int px, int py) {
        return px < 0 || py < 0 || px >= W || py >= H ? 0.0f : a[static_cast<size_t>(py) * W + px];
    };
    return (at(ix, iy) * (1 - fx) + at(ix + 1, iy) * fx) * (1 - fy) +
           (at(ix, iy + 1) * (1 - fx) + at(ix + 1, iy + 1) * fx) * fy;
}

inline bool paintLabel(Canvas& c, const ButtonLayer& layer, const std::string& font) {
    const ButtonLabel& L = *layer.label;
    const float K = static_cast<float>(c.k);
    const TextLine t = textRasterizeLine(font, L.text, L.em * K);
    if (!t.r.valid() || t.advance <= 0)
        return false;
    const int W = t.r.w, H = t.r.h;
    std::vector<float> fill(static_cast<size_t>(W) * H);
    for (size_t i = 0; i < fill.size(); ++i)
        fill[i] = t.r.rgba[i * 4 + 3] / 255.0f;
    const float adv = t.advance / K;
    const float stretch = L.length > 0 ? L.length / adv : 1.0f;
    const float start = L.middle ? L.x - adv * stretch * 0.5f : L.x;
    auto paintPlane = [&](const std::vector<float>& a, uint32_t rgb, float alpha) {
        const float src[3] = {static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF),
                              static_cast<float>(rgb & 0xFF)};
        for (int py = 0; py < c.h; ++py)
            for (int px = 0; px < c.w; ++px) {
                const float X = (px + 0.5f) / K, Y = (py + 0.5f) / K;
                const float lx = start + (X - start) / stretch, ly = (Y - L.f) / L.d;
                const float s = sampleAlpha(a, W, H, t.penX + (lx - start) * K, t.baseline + (ly - L.y) * K);
                if (s > 0.0f)
                    blend(&c.rgba[(static_cast<size_t>(py) * c.w + px) * 4], src, alpha * std::min(1.0f, s));
            }
    };
    if (L.rimWidth > 0 && L.rimAlpha > 0) {
        // The stroke, half of it outside the letters: their coverage grown by half its width.
        const float r = L.rimWidth * 0.5f * K;
        const int R = static_cast<int>(std::ceil(r)) + 1;
        std::vector<float> rim(fill.size(), 0.0f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float m = 0;
                for (int dy = -R; dy <= R; ++dy)
                    for (int dx = -R; dx <= R; ++dx) {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= W || yy >= H)
                            continue;
                        const float v = fill[static_cast<size_t>(yy) * W + xx];
                        if (v > 0)
                            m = std::max(m, v * std::clamp(r + 0.5f - std::sqrt(float(dx * dx + dy * dy)), 0.0f, 1.0f));
                    }
                rim[static_cast<size_t>(y) * W + x] = m;
            }
        paintPlane(rim, L.rimRgb, L.rimAlpha);
    }
    paintPlane(fill, layer.rgb, layer.alpha);
    return true;
}

// scale: pixels per texel, 0 for buttonScale.
inline bool paintPicture(const ButtonLayer* layers, size_t n, float w, float h, const std::string& font, TextIcon& out,
                         int scale = 0) {
    const int K = scale > 0 ? scale : buttonScale();
    if (K <= 0)
        return false;
    Canvas c(0, 0, K);
    c.w = static_cast<int>(std::lround(w * K));
    c.h = static_cast<int>(std::lround(h * K));
    c.rgba.assign(static_cast<size_t>(c.w) * c.h * 4, 0);
    for (size_t i = 0; i < n; ++i) {
        if (!layers[i].label)
            paintRings(c, layers[i]);
        else if (!paintLabel(c, layers[i], font))
            return false;
    }
    bleedEdges(c);
    out.w = c.w;
    out.h = c.h;
    out.rgba = std::move(c.rgba);
    return true;
}

// A table picture by token ("CROSS", "XB_A", "MOUSE_L", ...); false when it has none or there is no display yet.
// scale: pixels per texel, 0 for buttonScale.
inline bool buttonPicture(const std::string& token, const std::string& font, TextIcon& out, int scale = 0) {
    for (const ButtonPicture& p : kButtonPictures)
        if (token == p.token)
            return paintPicture(p.layers, p.n, p.w, p.h, font, out, scale);
    return false;
}

// A keycap w texels wide and 20 tall (make_preview.py key_svg): its face swept 2 texels down and right for the dark
// side, lit along the top and left, the label white at a 9-texel cap.
inline bool keycapPicture(const std::string& label, float w, const std::string& font, TextIcon& out) {
    const float fw = w - 4, fh = 16, rx = 3;
    std::vector<float> face;
    const float corners[4][3] = {
        {1 + fw - rx, 1 + rx, -90}, {1 + fw - rx, 1 + fh - rx, 0}, {1 + rx, 1 + fh - rx, 90}, {1 + rx, 1 + rx, 180}};
    for (const float* a : corners)
        for (int k = 0; k <= 8; ++k) {
            const float t = (a[2] + 90.0f * k / 8) * 3.14159265f / 180.0f;
            face.push_back(a[0] + rx * std::cos(t));
            face.push_back(a[1] + rx * std::sin(t));
        }
    const uint16_t n = static_cast<uint16_t>(face.size() / 2);
    auto shifted = [&](float d) {
        std::vector<float> v = face;
        for (float& x : v)
            x += d;
        return v;
    };
    std::vector<std::vector<float>> sweep;
    for (int k = 1; k <= 8; ++k)
        sweep.push_back(shifted(k / 4.0f));
    const std::vector<float> lit = shifted(1.0f);
    const uint16_t rings[1] = {n};
    const ButtonRingSet none{nullptr, nullptr, 0};
    const float cap = 9.0f, flat = 0.92f, cy = 9.0f;
    const ButtonLabel text{label.c_str(),
                           std::round(cap / 0.725f * 100) / 100,
                           1 + fw / 2,
                           cy + cap / 2,
                           true,
                           0.0f,
                           flat,
                           cy * (1 - flat),
                           0,
                           0.0f,
                           0.0f};
    std::vector<ButtonLayer> layers;
    for (const std::vector<float>& s : sweep)
        layers.push_back({{s.data(), rings, 1}, none, none, nullptr, 0x1B1B1B, 1.0f});
    layers.push_back({{face.data(), rings, 1}, none, none, nullptr, 0x404040, 1.0f});
    layers.push_back({{face.data(), rings, 1}, {lit.data(), rings, 1}, none, nullptr, 0x808080, 1.0f});
    layers.push_back({none, none, none, &text, 0xFFFFFF, 1.0f});
    return paintPicture(layers.data(), layers.size(), w, 20.0f, font, out);
}

}  // namespace spriteremaster
}  // namespace manager
