#pragma once
// UI sprite remaster (PC upgrade, setting sprite_remaster): the
// cells of a table page are drawn from a canvas generated at the display's scale, in the approved shapes, instead of
// from the page's texels. Texture and UVs change; corners, vertex colour, blend, layer and scissor do not.
// AOM_DIAG_SPRITE_REMASTER=1 logs each table cell the first time it is drawn.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <functional>
#include <utility>
#include <vector>

#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/render/gs_path1_backend.h"
#include "../asset/nto_loader.h"
#include "../debug/loaded_textures.h"
#include "../tex/texture_upscale_backend.h"
#include "../tex/nto_header_struct.h"
#include "sprite.h"

namespace manager {
namespace textmenu {
inline const NtoTexture* residentPixels(uint32_t tex);  // defined in text_menu_backend.h
}
namespace spriteremaster {

inline uint32_t& epochCounter() {
    static uint32_t n = 0;
    return n;
}

// sprite_remaster (empty: on), re-read after each SettingsBackend::save().
inline bool enabled() {
    static bool on = true;
    static uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        const char* v = ::kernel::platform::setting("AOM_SPRITE_REMASTER");
        const bool now = !(v && std::strcmp(v, "0") == 0);
        if (now != on)
            ++epochCounter();
        on = now;
    }
    return on;
}

// Canvas pixels per art texel: one canvas pixel is at most one display pixel on either axis. 0: no display yet.
inline int displayScale() {
    float vx, vy, vw, vh, winW, winH;
    if (!::kernel::GsPath1Backend::displayRect(vx, vy, vw, vh, winW, winH))
        return 0;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    const float fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
    const float fbH = static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
    return std::max(1, static_cast<int>(std::ceil(std::max(vw / fbW, vh / fbH))));
}

struct Canvas {
    int w = 0, h = 0, k = 1;  // k: pixels per art texel
    std::vector<uint8_t> rgba;
    Canvas(int texelsW, int texelsH, int scale)
        : w(texelsW * scale), h(texelsH * scale), k(scale), rgba(static_cast<size_t>(w) * h * 4, 0) {}
};

constexpr int kSub = 4;

// Straight-alpha over: colour src[3] at opacity sa onto pixel d.
inline void blend(uint8_t* d, const float* src, float sa) {
    const float da = d[3] / 255.0f, ao = sa + da * (1.0f - sa);
    for (int i = 0; i < 3; ++i)
        d[i] = static_cast<uint8_t>((src[i] * sa + d[i] * da * (1.0f - sa)) / ao + 0.5f);
    d[3] = static_cast<uint8_t>(ao * 255.0f + 0.5f);
}

// `inside` (art texel coordinates) in the colour rgb at opacity alpha, over what the canvas holds, straight alpha,
// 4x4 samples a pixel, within pixels x0..x1, y0..y1 (default: all).
inline void paint(Canvas& c, const std::function<bool(float, float)>& inside, uint32_t rgb, float alpha = 1.0f,
                  int x0 = 0, int y0 = 0, int x1 = 1 << 30, int y1 = 1 << 30) {
    const float src[3] = {static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF),
                          static_cast<float>(rgb & 0xFF)};
    for (int y = std::max(0, y0); y < std::min(c.h, y1); ++y)
        for (int x = std::max(0, x0); x < std::min(c.w, x1); ++x) {
            int n = 0;
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx)
                    if (inside((x + (sx + 0.5f) / kSub) / c.k, (y + (sy + 0.5f) / kSub) / c.k))
                        ++n;
            if (n != 0)
                blend(&c.rgba[(static_cast<size_t>(y) * c.w + x) * 4], src, alpha * n / (kSub * kSub));
        }
}

// A clear pixel beside a painted one takes the painted colour, so bilinear filtering of the straight alpha does not
// darken the shape's edge.
inline void bleedEdges(Canvas& c) {
    const std::vector<uint8_t> src = c.rgba;
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x) {
            uint8_t* d = &c.rgba[(static_cast<size_t>(y) * c.w + x) * 4];
            if (d[3] != 0)
                continue;
            int sum[3] = {0, 0, 0}, n = 0;
            for (int ny = std::max(0, y - 1); ny <= std::min(c.h - 1, y + 1); ++ny)
                for (int nx = std::max(0, x - 1); nx <= std::min(c.w - 1, x + 1); ++nx) {
                    const uint8_t* s = &src[(static_cast<size_t>(ny) * c.w + nx) * 4];
                    if (s[3] == 0)
                        continue;
                    for (int i = 0; i < 3; ++i)
                        sum[i] += s[i];
                    ++n;
                }
            if (n == 0)
                continue;
            for (int i = 0; i < 3; ++i)
                d[i] = static_cast<uint8_t>(sum[i] / n);
        }
}

inline std::function<bool(float, float)> roundRect(float x0, float y0, float x1, float y1, float r) {
    return [=](float x, float y) {
        if (x < x0 || x > x1 || y < y0 || y > y1)
            return false;
        const float cx = std::clamp(x, x0 + r, x1 - r), cy = std::clamp(y, y0 + r, y1 - r);
        return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
    };
}

// tex_menu_window's 30x30 texels: the page's nine 10x10 cells cut one rounded window, whose only shadow is outside it
// on the right and bottom. Edge cells are invariant along their length, so they stretch without change.
inline void paintWindow(Canvas& c) {
    constexpr float W = 30.0f;
    const auto face = roundRect(0.0f, 0.0f, W - 1.0f, W - 1.0f, 3.5f);
    const auto shadow = roundRect(1.0f, 1.0f, W, W, 3.5f);
    const auto inner = roundRect(1.0f, 1.0f, W - 2.0f, W - 2.0f, 2.5f);
    paint(c, [&](float x, float y) { return shadow(x, y) && !face(x, y); }, 0x25251F);
    paint(c, roundRect(1.0f, 1.0f, W - 1.4f, W - 1.4f, 2.6f), 0x000000, 128.0f / 255.0f);
    paint(c, [&](float x, float y) { return face(x, y) && !inner(x, y); }, 0xA39E95);
}

enum class Rule : uint8_t { NonZero, EvenOdd };

// One layer of a shape (tools/build_sprite_remaster_shapes.py): rings of points filled by `rule` in one colour, or in
// a vertical gradient from gy0 to gy1 when `stops` is set, or, with `image` set, the cell's art a texel per square.
struct Prim {
    const float* pts;  // x, y pairs, texels from the cell's top left
    const uint16_t* rings;
    uint16_t nRings;
    Rule rule;
    uint32_t rgb;
    float alpha;
    const uint8_t* image;          // RGBA, the shape's w x h
    const float* stops = nullptr;  // offset, r, g, b, opacity per stop
    uint16_t nStops = 0;
    float gy0 = 0.0f, gy1 = 0.0f;
};

// An SVG linear gradient's colour and opacity at row y (texels), offsets measured from gy0 towards gy1.
inline uint32_t gradientAt(const Prim& p, float y, float& alpha) {
    const float t = std::clamp((y - p.gy0) / (p.gy1 - p.gy0), 0.0f, 1.0f);
    const float* a = p.stops;
    const float* b = p.stops;
    for (uint16_t i = 0; i < p.nStops; ++i) {
        b = p.stops + 5 * i;
        if (t <= b[0])
            break;
        a = b;
    }
    const float f = (t <= a[0] || b[0] <= a[0]) ? 0.0f : std::min(1.0f, (t - a[0]) / (b[0] - a[0]));
    alpha = a[4] + f * (b[4] - a[4]);
    uint32_t rgb = 0;
    for (int c = 0; c < 3; ++c)
        rgb = (rgb << 8) | static_cast<uint32_t>(a[1 + c] + f * (b[1 + c] - a[1 + c]) + 0.5f);
    return rgb;
}

struct Shape {
    uint16_t w, h;  // texels: the canvas covers the cell's rect
    const Prim* prims;
    uint16_t nPrims;
    void (*paint)(Canvas&);  // instead of prims
    uint8_t smooth = 0;      // 1: the page's resident art smoothed (smoothedPiece), not drawn
};

// `page`: the NTO header's own name, not its tex_ list name. u..h: a part's rect; cu..ch: the rect of the page the
// shape stands for, holding it. tile: u..h is one REGION_REPEAT period of a part, which SpriteBackend::draw cuts into
// a quad per period; the last of them stops short of the period's right edge.
struct Cell {
    const char* page;
    uint16_t u, v, w, h;
    uint16_t cu, cv, cw, ch;
    uint16_t shape;
    uint8_t tile;
};

#include "sprite_remaster_shapes.inc"
#include "sprite_remaster_cells.inc"

// Name invented: a host helper of paintShape.
// A prim's rings painted as paint() paints a shape: 4x4 samples a pixel, a sample inside by the rings' winding number,
// each edge tested with the same arithmetic. Along a sample row every step of an edge's test rounds monotonically, so
// the samples it counts are a prefix of the row, found by binary search, and the winding changes only at their ends.
inline void fillPrim(Canvas& c, const Prim& p, uint32_t rgb, float alpha, int x0, int y0, int x1, int y1) {
    const int xa = std::max(0, x0), xb = std::min(c.w, x1);
    if (xa >= xb)
        return;
    const float src[3] = {static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF),
                          static_cast<float>(rgb & 0xFF)};
    const size_t np = static_cast<size_t>(xb - xa);
    std::vector<float> xs(np * kSub);
    for (int x = xa; x < xb; ++x)
        for (int sx = 0; sx < kSub; ++sx)
            xs[static_cast<size_t>(x - xa) * kSub + sx] = (x + (sx + 0.5f) / kSub) / c.k;
    std::vector<std::pair<size_t, int>> ends;   // an edge's first sample it does not count, its direction
    std::vector<int> count(np), whole(np + 1);  // samples inside a pixel; whole pixels inside, as steps
    for (int y = std::max(0, y0); y < std::min(c.h, y1); ++y) {
        bool any = false;
        for (int sy = 0; sy < kSub; ++sy) {
            const float fy = (y + (sy + 0.5f) / kSub) / c.k;
            ends.clear();
            int wind = 0;
            const float* q = p.pts;
            for (uint16_t r = 0; r < p.nRings; q += 2 * p.rings[r], ++r)
                for (uint16_t i = 0, j = static_cast<uint16_t>(p.rings[r] - 1); i < p.rings[r]; j = i++) {
                    const float ax = q[2 * j], ay = q[2 * j + 1], bx = q[2 * i], by = q[2 * i + 1];
                    const int dir = (ay <= fy && by > fy) ? 1 : (by <= fy && ay > fy) ? -1 : 0;
                    if (dir == 0)
                        continue;
                    const float pq = (bx - ax) * (fy - ay), dy = by - ay;
                    const auto counts = [&](float x) {
                        const float side = pq - (x - ax) * dy;
                        return dir > 0 ? side > 0.0f : side < 0.0f;
                    };
                    const size_t t =
                        static_cast<size_t>(std::partition_point(xs.begin(), xs.end(), counts) - xs.begin());
                    if (t != 0) {
                        ends.emplace_back(t, dir);
                        wind += dir;
                    }
                }
            if (ends.empty())
                continue;
            any = true;
            std::sort(ends.begin(), ends.end());
            size_t from = 0;
            for (const std::pair<size_t, int>& e : ends) {
                if (e.first > from && (p.rule == Rule::NonZero ? wind != 0 : (wind & 1) != 0)) {
                    const size_t pa = from / kSub, pb = e.first / kSub;
                    if (pa == pb) {
                        count[pa] += static_cast<int>(e.first - from);
                    } else {
                        count[pa] += static_cast<int>(kSub - from % kSub);
                        whole[pa + 1] += kSub;
                        whole[pb] -= kSub;
                        if (pb < np)
                            count[pb] += static_cast<int>(e.first % kSub);
                    }
                }
                wind -= e.second;
                from = e.first;
            }
        }
        if (!any)
            continue;
        int run = 0;
        for (size_t i = 0; i < np; ++i) {
            run += whole[i];
            const int n = count[i] + run;
            whole[i] = count[i] = 0;
            if (n != 0)
                blend(&c.rgba[(static_cast<size_t>(y) * c.w + xa + static_cast<int>(i)) * 4], src,
                      alpha * n / (kSub * kSub));
        }
        whole[np] = 0;
    }
}

inline void paintShape(Canvas& c, const Shape& s) {
    if (s.paint) {
        s.paint(c);
        return;
    }
    for (const Prim* p = s.prims; p != s.prims + s.nPrims; ++p) {
        if (p->image) {
            for (int y = 0; y < c.h; ++y)
                for (int x = 0; x < c.w; ++x) {
                    const uint8_t* t = &p->image[(static_cast<size_t>(y / c.k) * s.w + x / c.k) * 4];
                    if (t[3] == 0)
                        continue;
                    const float src[3] = {static_cast<float>(t[0]), static_cast<float>(t[1]), static_cast<float>(t[2])};
                    blend(&c.rgba[(static_cast<size_t>(y) * c.w + x) * 4], src, t[3] / 255.0f);
                }
            continue;
        }
        size_t n = 0;
        for (uint16_t r = 0; r < p->nRings; ++r)
            n += p->rings[r];
        float lx = 1e9f, ly = 1e9f, hx = -1e9f, hy = -1e9f;
        for (size_t i = 0; i < n; ++i) {
            lx = std::min(lx, p->pts[2 * i]);
            hx = std::max(hx, p->pts[2 * i]);
            ly = std::min(ly, p->pts[2 * i + 1]);
            hy = std::max(hy, p->pts[2 * i + 1]);
        }
        const int px0 = static_cast<int>(std::floor(lx * c.k)), py0 = static_cast<int>(std::floor(ly * c.k));
        const int px1 = static_cast<int>(std::ceil(hx * c.k)) + 1, py1 = static_cast<int>(std::ceil(hy * c.k)) + 1;
        if (!p->stops) {
            fillPrim(c, *p, p->rgb, p->alpha, px0, py0, px1, py1);
            continue;
        }
        for (int y = std::max(0, py0); y < std::min(c.h, py1); ++y) {
            float a = 0.0f;
            const uint32_t rgb = gradientAt(*p, (y + 0.5f) / c.k, a);
            if (a * p->alpha > 0.0f)
                fillPrim(c, *p, rgb, a * p->alpha, px0, y, px1, y + 1);
        }
    }
}

inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_SPRITE_REMASTER");
        return v && *v && *v != '0';
    }();
    return on;
}

// The guest address of the texture object's name in its NTO2 header, or 0.
inline uint32_t ntoNameAddr(uint32_t texObj) {
    namespace pm = ::kernel::ps2mem;
    if (texObj < 0x100000u || !pm::isMapped(texObj + 0x20u, 4))
        return 0;
    const uint32_t h = pm::ps2ptr<const ::manager::TexObject>(texObj)->ntoHeader;
    if (h < 0x100000u || !pm::isMapped(h + 0x18u, 8))
        return 0;
    const uint32_t fmt = pm::ps2ptr<const ::manager::NtoHeader>(h)->format & ::manager::kNtoFormatPsmMask;
    const uint32_t off = (fmt == ::manager::kGsPsmT8 || fmt == ::manager::kGsPsmT8H) ? 0x400u
                         : (fmt == ::manager::kGsPsmT4 || fmt == ::manager::kGsPsmT4HL || fmt == ::manager::kGsPsmT4HH)
                             ? 0x40u
                             : 0u;
    return h + static_cast<uint32_t>(pm::ps2ptr<const ::manager::NtoHeader>(h)->clutOffset) + off;
}

// Name invented: a host helper of pageOf.
// Whether the header name at addr is `name`; the header's name may carry the file's ".nto".
inline bool namedAs(uint32_t addr, const char* name) {
    namespace pm = ::kernel::ps2mem;
    const size_t n = std::strlen(name);
    if (addr == 0 || !pm::isMapped(addr, static_cast<uint32_t>(n + 1)) ||
        std::memcmp(pm::ps2ptr<const char>(addr), name, n) != 0)
        return false;
    const char next = *pm::ps2ptr<const char>(addr + static_cast<uint32_t>(n));
    return next == '\0' || next == '.';
}

// The first of the texture's cells (kCells holds a page's cells together), or nullptr.
inline const Cell* pageOf(uint32_t texObj) {
    const uint32_t addr = ntoNameAddr(texObj);
    if (addr == 0)
        return nullptr;
    for (size_t i = 0; i < std::size(kCells); ++i)
        if ((i == 0 || std::strcmp(kCells[i].page, kCells[i - 1].page) != 0) && namedAs(addr, kCells[i].page))
            return &kCells[i];
    return nullptr;
}

struct Pieces {
    int k = 0;
    bgfx::TextureHandle made[std::size(kShapes)];
    std::vector<std::pair<uint32_t, bgfx::TextureHandle>> retired;  // the frame it was retired in, the handle
    Pieces() {
        for (bgfx::TextureHandle& h : made)
            h = BGFX_INVALID_HANDLE;
    }
};
inline Pieces& pieces() {
    static Pieces p;
    return p;
}

// Bumps when the setting or the display's scale changes: whoever caches generated pictures compares it. A retired
// canvas outlives the frame it was retired in, since draws queued that frame still hold its handle.
inline uint32_t epoch() {
    enabled();
    Pieces& p = pieces();
    const uint32_t frame = ::kernel::getGsPath1Backend().frameNo;
    if (!p.retired.empty())
        p.retired.erase(std::remove_if(p.retired.begin(), p.retired.end(),
                                       [frame](const std::pair<uint32_t, bgfx::TextureHandle>& e) {
                                           if (frame - e.first < 2u)
                                               return false;
                                           bgfx::destroy(e.second);
                                           return true;
                                       }),
                        p.retired.end());
    const int k = displayScale();
    if (k > 0 && k != p.k) {
        for (bgfx::TextureHandle& h : p.made) {
            if (bgfx::isValid(h))
                p.retired.emplace_back(frame, h);
            h = BGFX_INVALID_HANDLE;
        }
        p.k = k;
        ++epochCounter();
    }
    return epochCounter();
}

// A texture made from generated pictures that a cache drops at an epoch change: destroyed two frames on.
inline void retire(bgfx::TextureHandle h) {
    if (bgfx::isValid(h))
        pieces().retired.emplace_back(::kernel::getGsPath1Backend().frameNo, h);
}

inline bgfx::TextureHandle pieceFor(uint16_t shape) {
    epoch();
    Pieces& p = pieces();
    bgfx::TextureHandle& h = p.made[shape];
    if (!bgfx::isValid(h) && p.k > 0) {
        Canvas c(kShapes[shape].w, kShapes[shape].h, p.k);
        paintShape(c, kShapes[shape]);
        bleedEdges(c);
        h = bgfx::createTexture2D(static_cast<uint16_t>(c.w), static_cast<uint16_t>(c.h), false, 1,
                                  bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                  bgfx::copy(c.rgba.data(), static_cast<uint32_t>(c.rgba.size())));
    }
    return h;
}

// A smoothed cell's canvas (the title logo, make_preview.py's soft_up): its page's resident art scaled kSmoothScale
// times by Lanczos-3 on 8-bit premultiplied channels, the alpha remapped by (a - 0.36) / 0.28, and the TM sign the
// smoothing loses stamped back. Made once per resident picture, at a fixed scale whatever the display's.
inline bgfx::TextureHandle smoothedPiece(uint32_t texObj, const Cell& cell) {
    namespace tu = ::manager::texture_upscale;
    struct Made {
        const NtoTexture* src = nullptr;
        bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
    };
    static Made s_made[std::size(kCells)];
    const NtoTexture* const t = textmenu::residentPixels(texObj);
    if (!t || t->width < static_cast<uint32_t>(cell.cu + cell.cw) ||
        t->height < static_cast<uint32_t>(cell.cv + cell.ch))
        return BGFX_INVALID_HANDLE;
    Made& m = s_made[&cell - kCells];
    if (m.src == t && bgfx::isValid(m.handle))
        return m.handle;
    const size_t n = static_cast<size_t>(t->width) * t->height;
    std::vector<uint8_t> pre(n * 4), alpha(n * 4);
    for (size_t i = 0; i < n; ++i) {
        const double a = t->rgba[i * 4 + 3] / 255.0;
        for (int c = 0; c < 3; ++c)
            pre[i * 4 + c] = static_cast<uint8_t>(t->rgba[i * 4 + c] / 255.0 * a * 255.0);
        pre[i * 4 + 3] = alpha[i * 4] = alpha[i * 4 + 3] = static_cast<uint8_t>(a * 255.0);
    }
    // lanczosRgba8 snaps its alpha channel to the source's levels, so the alpha is scaled as a colour channel too.
    const std::vector<uint8_t> up =
        tu::lanczosRgba8(pre.data(), t->width, t->height, kSmoothScale, tu::Edge::Clamp, tu::Edge::Clamp);
    const std::vector<uint8_t> upA =
        tu::lanczosRgba8(alpha.data(), t->width, t->height, kSmoothScale, tu::Edge::Clamp, tu::Edge::Clamp);
    if (up.empty() || upA.empty())
        return BGFX_INVALID_HANDLE;
    const int pw = static_cast<int>(t->width) * kSmoothScale;
    const int x0 = cell.cu * kSmoothScale, y0 = cell.cv * kSmoothScale;
    const int w = cell.cw * kSmoothScale, h = cell.ch * kSmoothScale;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t s = (static_cast<size_t>(y0 + y) * pw + x0 + x) * 4;
            uint8_t* const d = &rgba[(static_cast<size_t>(y) * w + x) * 4];
            const double a = upA[s] / 255.0;
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(std::clamp(up[s + c] / 255.0 / std::max(a, 1e-3), 0.0, 1.0) * 255.0);
            d[3] = static_cast<uint8_t>(std::clamp((a - 0.36) / 0.28, 0.0, 1.0) * 255.0);
        }
    for (int y = std::max(kMarkClear[1], y0); y < std::min(kMarkClear[3], y0 + h); ++y)
        for (int x = std::max(kMarkClear[0], x0); x < std::min(kMarkClear[2], x0 + w); ++x)
            std::memset(&rgba[(static_cast<size_t>(y - y0) * w + x - x0) * 4], 0, 4);
    for (int y = 0; y < kMarkH; ++y)
        for (int x = 0; x < kMarkW; ++x) {
            const int px = kMarkAt[0] + x - x0, py = kMarkAt[1] + y - y0;
            if (px >= 0 && px < w && py >= 0 && py < h)
                std::memset(&rgba[(static_cast<size_t>(py) * w + px) * 4], kMark[y * kMarkW + x], 4);
        }
    retire(m.handle);
    m.src = t;
    m.handle = bgfx::createTexture2D(static_cast<uint16_t>(w), static_cast<uint16_t>(h), false, 1,
                                     bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                     bgfx::copy(rgba.data(), static_cast<uint32_t>(rgba.size())));
    return m.handle;
}

inline bool shownFromPack(bgfx::TextureHandle tex) {
    for (const LoadedTextureInfo& e : loadedTextures())
        if (e.handle.idx == tex.idx)
            return std::strcmp(e.source, "texture-pack") == 0;
    return false;
}

// Called by SpriteBackend::draw with a textured quad's normalised UVs and its page's size: a quad whose UV rect is a
// table part's rect, within a texel on each edge, takes that part's canvas (tex and the UVs replaced, linear and
// clamped); on a tile row the right edge may fall anywhere inside the period, and for a kLeftSlices shape anywhere
// inside the rect, the slice starting at its left edge. Any other quad on the page, a part sampling texels inside a
// canvas included, keeps the art.
inline bool swap(const Sprite& spr, float atlasW, float atlasH, bgfx::TextureHandle& tex, float& u0, float& v0,
                 float& u1, float& v1, uint32_t& sampler) {
    if (!enabled() || atlasW <= 0.0f || atlasH <= 0.0f)
        return false;
    const Cell* cell = pageOf(static_cast<uint32_t>(spr.texture));
    if (!cell || shownFromPack(tex))
        return false;
    constexpr float kTol = 1.0f;
    const float a0 = u0 * atlasW, a1 = u1 * atlasW, b0 = v0 * atlasH, b1 = v1 * atlasH;
    const float la = std::min(a0, a1), ha = std::max(a0, a1), lb = std::min(b0, b1), hb = std::max(b0, b1);
    const char* const name = cell->page;
    const Cell* const first = cell;
    for (; cell != std::end(kCells) && std::strcmp(cell->page, name) == 0; ++cell)
        if (std::abs(la - cell->u) <= kTol && std::abs(lb - cell->v) <= kTol &&
            std::abs(hb - (cell->v + cell->h)) <= kTol &&
            (cell->tile ||
                     std::find(std::begin(kLeftSlices), std::end(kLeftSlices), cell->shape) != std::end(kLeftSlices)
                 ? ha > la && ha <= cell->u + cell->w + kTol
                 : std::abs(ha - (cell->u + cell->w)) <= kTol))
            break;
    if (cell == std::end(kCells) || std::strcmp(cell->page, name) != 0) {
        if (diag())
            for (const Cell* c = first; c != cell; ++c)
                if (la >= c->cu && ha <= c->cu + c->cw && lb >= c->cv && hb <= c->cv + c->ch) {
                    static std::vector<std::pair<const char*, uint32_t>> kept;
                    const uint32_t key = (static_cast<uint32_t>(la) << 24) | (static_cast<uint32_t>(lb) << 16) |
                                         (static_cast<uint32_t>(ha - la) << 8) | static_cast<uint32_t>(hb - lb);
                    if (std::find(kept.begin(), kept.end(), std::make_pair(name, key)) == kept.end()) {
                        kept.emplace_back(name, key);
                        SDL_Log("[sprite-remaster] art kept %s %.1f,%.1f,%.1f,%.1f inside %d,%d,%d,%d", name, la, lb,
                                ha - la, hb - lb, c->cu, c->cv, c->cw, c->ch);
                    }
                    break;
                }
        return false;
    }
    const bgfx::TextureHandle piece =
        kShapes[cell->shape].smooth ? smoothedPiece(static_cast<uint32_t>(spr.texture), *cell) : pieceFor(cell->shape);
    if (!bgfx::isValid(piece))
        return false;
    if (diag()) {
        static bool seen[std::size(kCells)] = {};
        if (!seen[cell - kCells]) {
            seen[cell - kCells] = true;
            SDL_Log("[sprite-remaster] %s %d,%d,%d,%d shape %u k %d", cell->page, cell->u, cell->v, cell->w, cell->h,
                    cell->shape, pieces().k);
        }
    }
    // A tile row's quads come from spriteSetTextureCoordinateSTFromUV, whose ST carries the GS's half-texel offset:
    // without it the centre would sit half a texel above and left of the UV-mode ends. Its canvas is one period of a
    // periodic picture, so it repeats in u and a quad's start half a texel before the period wraps to its end.
    const float st = cell->tile && spr.isSTMode() ? 0.5f : 0.0f;
    u0 = (a0 - st - cell->cu) / cell->cw;
    u1 = (a1 - st - cell->cu) / cell->cw;
    v0 = (b0 - st - cell->cv) / cell->ch;
    v1 = (b1 - st - cell->cv) / cell->ch;
    tex = piece;
    sampler = cell->tile ? BGFX_SAMPLER_V_CLAMP : BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    return true;
}

// Name invented: a host helper of SpriteBackend::draw's REGION_REPEAT split.
// With the setting on, an art quad cut from a REGION_REPEAT period keeps its filter inside that period: true unless
// the quad is a tile row's, whose canvas repeats.
inline bool periodEdges(const Sprite& spr, float atlasH) {
    if (!enabled() || atlasH <= 0.0f)
        return false;
    const Cell* cell = pageOf(static_cast<uint32_t>(spr.texture));
    const float lb = std::min(spr.t0, spr.t1) * atlasH, hb = std::max(spr.t0, spr.t1) * atlasH;
    for (const Cell* c = cell; c && c != std::end(kCells) && std::strcmp(c->page, cell->page) == 0; ++c)
        if (c->tile && std::abs(lb - c->v) <= 1.0f && std::abs(hb - (c->v + c->h)) <= 1.0f)
            return false;
    return true;
}

// Name invented: a host helper of SpriteBackend::draw.
// With the setting on, a UV-mode art quad on a life bar's page (the glow ends) keeps its filter inside its own rect,
// so its edge does not blend in the texel beside the part: true unless the quad is a table part's, which takes a canvas.
inline bool holdEdges(const Sprite& spr, float atlasW) {
    if (!enabled() || spr.isSTMode() || atlasW <= 0.0f)
        return false;
    const uint32_t addr = ntoNameAddr(static_cast<uint32_t>(spr.texture));
    static constexpr const char* kBarPages[] = {"player_life_all3", "boss_life_all", "boss_life_glow"};
    if (std::none_of(std::begin(kBarPages), std::end(kBarPages), [addr](const char* n) { return namedAs(addr, n); }))
        return false;
    const Cell* cell = pageOf(static_cast<uint32_t>(spr.texture));
    const float la = std::min(spr.u0, spr.u1), ha = std::max(spr.u0, spr.u1);
    const float lb = std::min(spr.v0, spr.v1), hb = std::max(spr.v0, spr.v1);
    for (const Cell* c = cell; c && c != std::end(kCells) && std::strcmp(c->page, cell->page) == 0; ++c)
        if (!c->tile && std::abs(la - c->u) <= 1.0f && std::abs(ha - (c->u + c->w)) <= 1.0f &&
            std::abs(lb - c->v) <= 1.0f && std::abs(hb - (c->v + c->h)) <= 1.0f)
            return false;
    return ha - la > 1.0f;
}

// Name invented: a host helper of SpriteBackend::draw.
// A life bar's flash: a page of its own for the colossus's, the rows taller than the bar's 16 on the player's page.
inline bool barGlow(const Sprite& spr) {
    const uint32_t addr = ntoNameAddr(static_cast<uint32_t>(spr.texture));
    return namedAs(addr, "boss_life_glow") || (spr.texHeight > 16.0f && namedAs(addr, "player_life_all3"));
}

}  // namespace spriteremaster
}  // namespace manager
