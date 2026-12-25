#pragma once
// Colossus eye glow (PC upgrade, setting eye_glow): on, variant 4 with Tune's defaults; off, variant 0. The F1
// Render > Eye glow tuning window (debug/ui/eye_glow_ui.h) overrides the variant and the values live. Variants:
//   0 faithful (the eye is lit per vertex like the body)
//   1 unlit: the eye surface skips the light loop (its vertex colour, 0x80, so the texel itself)
//   2 unlit + a soft additive card around each eye
//   3 unlit + bloom: the eye pixels alone, blurred at a quarter of the display and added back
//   4 unlit + card + bloom
//   5 unlit + bloom whose strength pulses
// The game's eye colour (the boss_eye CLUT texScaleClut scales, black while SCRConditionPlayerInSight is 0)
// drives all of them, so a colossus that cannot see the player keeps dark eyes. Dormin's eyes (hn_dormin_eye02, lit
// and additive on the PS2 as a colossus's) glow with them.
// possessed_eye_glow (PC upgrade): the possessed player's eyes in the ending glow as a colossus's do. Wander's
// LV16 head draws p_eye_LV16_mip; Mono's converted LV16 head copies its texels and CLUT into her p_eye.
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "../asset/nto_live_backend.h"
#include "../lighting/fog_backend.h"
#include "../asset/model_renderer.h"
#include "../../kernel/render/gs_vram_backend.h"
#include "../../shaders/embedded_shaders.h"
#include "../../kernel/platform/settings_backend.h"

namespace manager::eyeglow {

constexpr int kOnVariant = 4;
// The tuning window's variant; -1 follows the setting.
inline int& debugVariant() {
    static int v = -1;
    return v;
}
inline int variant() {
    return debugVariant() >= 0 ? debugVariant() : (::kernel::platform::eyeGlowOn() ? kOnVariant : 0);
}
// strength scales the halo colour and the bloom gain together; tint multiplies both.
struct Tune {
    float strength = 0.18f;
    float tint[3] = {1.0f, 1.0f, 1.0f};
    float haloSize = 0.5f, haloPull = 0.0f, haloStrength = 0.699f;
    bool haloDepth = true;
    float bloomGain = 3.38f, bloomCore = 0.21f, bloomWidth = 1.15f;
    float pulsePeriod = 100.0f, pulseDepth = 0.45f;
    float eyeBrightness = 1.0f, eyeContrast = 1.0f;  // the eye surface itself, every variant
};
inline Tune& tune() {
    static Tune t;
    return t;
}
// fs_modeltex's u_eyeTone for an eye draw (on) or any other (off): x 0 leaves the shader's path untouched.
inline void tone(bool on) {
    const Tune& t = tune();
    const bool any = on && (t.eyeBrightness != 1.0f || t.eyeContrast != 1.0f);
    float* u = getFogBackend().eyeTone;
    u[0] = any ? std::max(t.eyeBrightness, 1e-4f) : 0.0f;
    u[1] = any ? t.eyeContrast : 0.0f;
}
inline bool unlit() {
    return variant() >= 1;
}
inline bool halo() {
    return variant() == 2 || variant() == 4;
}
inline bool bloom() {
    return variant() >= 3 && variant() != 2;
}

// The NTO2's name as texSearchMopByName reads it (GsMeshBackend::ntoName).
inline std::string ntoTexName(uint32_t nto) {
    if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto + 0x18u, 8))
        return {};
    const uint32_t fmt = ntolive::rd32(nto + 0x1Cu) & 0x3F;
    const uint32_t off =
        (fmt == 0x13 || fmt == 0x1b) ? 0x400u : ((fmt == 0x14 || fmt == 0x24 || fmt == 0x2c) ? 0x40u : 0u);
    const uint32_t at = nto + ntolive::rd32(nto + 0x18u) + off;
    std::string n;
    for (uint32_t k = 0; k < 32 && ::kernel::ps2mem::isMapped(at + k, 1); ++k) {
        const char c = *::kernel::ps2mem::ps2ptr<const char>(at + k);
        if (c == 0)
            break;
        n.push_back(c);
    }
    return n;
}

// What isEye found a texture to be, by NTO2 header address.
enum class EyeKind : uint8_t { None, Colossus, Possessed };
inline std::map<uint32_t, EyeKind>& eyeByNto() {
    static std::map<uint32_t, EyeKind> m;
    return m;
}
// A heap range linked free (aomcc_heapBlockFreed): the address can next hold another texture.
inline void dropRange(uint32_t lo, uint32_t hi) {
    std::map<uint32_t, EyeKind>& m = eyeByNto();
    m.erase(m.lower_bound(lo), m.lower_bound(hi));
}
// A garbage move of the NTO2 block (garbageNtoCallBack): the answer follows it.
inline void moveTexture(uint32_t oldNto, uint32_t newNto) {
    std::map<uint32_t, EyeKind>& m = eyeByNto();
    auto n = m.extract(oldNto);
    m.erase(newNto);
    if (!n.empty() && newNto != 0) {
        n.key() = newNto;
        m.insert(std::move(n));
    }
}

// FNV-1a of the 16-colour CLUT of tex_p_eye_LV16_mip (retail group 5); Wander's p_eye reads 0x820FE4E7.
constexpr uint32_t kPossessedEyeClut = 0xED10D1DEu;
inline uint32_t clutFnv(uint32_t nto) {
    const size_t bytes = ntolive::clutBytes(ntolive::rd32(nto + 0x1Cu) & 0x3F);
    const uint8_t* c = ntolive::clut(nto, bytes);
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; c && i < bytes; ++i)
        h = (h ^ c[i]) * 0x01000193u;
    return h;
}

inline EyeKind eyeKind(uint32_t nto) {
    std::map<uint32_t, EyeKind>& cache = eyeByNto();
    auto it = cache.find(nto);
    if (it != cache.end())
        return it->second;
    const std::string n = ntoTexName(nto);
    const uint32_t fnv = n.find("eye") != std::string::npos ? clutFnv(nto) : 0;
    EyeKind kind = EyeKind::None;
    if (n.rfind("boss_eye", 0) == 0 || n == "hn_dormin_eye02")
        kind = EyeKind::Colossus;
    else if (n == "p_eye_LV16_mip" || (n == "p_eye" && fnv == kPossessedEyeClut))
        kind = EyeKind::Possessed;
    static const bool logOn = std::getenv("AOM_EYE_GLOW_LOG") != nullptr;
    if (logOn && n.find("eye") != std::string::npos)
        SDL_Log("[eye-glow] texture nto=0x%08x '%s' clut %08x kind=%d", nto, n.c_str(), fnv, static_cast<int>(kind));
    cache[nto] = kind;
    return kind;
}

inline bool isEye(uint32_t nto) {
    if (nto == 0)
        return false;
    const EyeKind kind = eyeKind(nto);
    // UPGRADED: possessed_eye_glow -- the possessed player's eyes in the ending draw as a colossus's (eye_glow)
    return kind == EyeKind::Colossus || (kind == EyeKind::Possessed && ::kernel::platform::possessedEyeGlowOn());
}

// The brightest CLUT entry's RGB times its alpha (ALPHA 0x48 adds Cs As): the colour the eye adds at most.
inline void colour(uint32_t nto, float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    const uint32_t psm = ntolive::rd32(nto + 0x1Cu) & 0x3F;
    const size_t bytes = ntolive::clutBytes(psm);
    const uint8_t* c = ntolive::clut(nto, bytes);
    if (!c)
        return;
    float best = -1.0f;
    for (size_t i = 0; i + 3 < bytes; i += 4) {
        const float a = std::min(static_cast<float>(c[i + 3]), 128.0f) / 128.0f;
        const float r = c[i] / 255.0f * a, g = c[i + 1] / 255.0f * a, b = c[i + 2] / 255.0f * a;
        if (r + g + b > best) {
            best = r + g + b;
            rgb[0] = r;
            rgb[1] = g;
            rgb[2] = b;
        }
    }
}

// What the probe reads: the last drawn eye's world centre and normal (cluster mean), and its colour.
struct Seen {
    bool valid = false;
    float pos[3] = {}, nrm[3] = {}, rgb[3] = {};
    int clusters = 0;
    uint32_t frame = 0;
};
inline Seen& seen() {
    static Seen s;
    return s;
}

// 100..106 and 150 are BloomBackend's, which only the debug Bloom channel runs; the other set takes the last eight ids
// the frame's segments would reach (GsVramBackend::segView).
struct Views {
    bgfx::ViewId mask, down, blurFirst, composite, halo;  // blurFirst: four views
};
constexpr bgfx::ViewId kLastViews = ::kernel::GsVramBackend::kMaxViews - 8;
constexpr Views kViews[2] = {
    {100, 101, 102, 106, 150},
    {kLastViews, kLastViews + 1, kLastViews + 2, kLastViews + 6, kLastViews + 7},
};

// The mask and halo layers of one segment view a frame.
struct Layers {
    bgfx::TextureHandle maskTex = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle maskFb = BGFX_INVALID_HANDLE, qa = BGFX_INVALID_HANDLE, qb = BGFX_INVALID_HANDLE,
                            qc = BGFX_INVALID_HANDLE;
    uint16_t w = 0, h = 0, qw = 0, qh = 0;
    bgfx::ViewId maskSeg = UINT16_MAX;  // the segment view whose transform the mask took this frame
    // Mask pixels (x0, y0, x1, y1) holding every pixel this frame's mask draws can write (maskBound); maskAll: unknown.
    float maskBox[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    bool maskAll = false;
    bool maskUsed = false, haloUsed = false, prepared = false;
    bgfx::TextureHandle haloTex = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle haloFb = BGFX_INVALID_HANDLE;
    // The mask and halo frame buffers on each depth they test against: the display's twin swaps two every picture.
    struct DepthFbs {
        bgfx::TextureHandle depth = BGFX_INVALID_HANDLE;
        bgfx::FrameBufferHandle mask = BGFX_INVALID_HANDLE, halo = BGFX_INVALID_HANDLE;
        uint32_t used = 0;
    };
    DepthFbs fbs[2];
    uint32_t fbClock = 0;
    // Where the layers land on the display, as fractions of its width: a region's 4:3 part on the display's
    // 4:3 frame, its auto-fit margins beside it (full-width sprites reading it are extended to the sides).
    float x0 = 0.0f, x1 = 1.0f;
    // And of its height, from the top: a region grown past the display's PS2 lines (a taller scissor drew into it)
    // shows only its top lines, one display line per region line.
    float y1 = 1.0f;
};
struct State {
    bool init = false;
    bgfx::ProgramHandle haloProg = BGFX_INVALID_HANDLE, blurProg = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_eyeHalo = BGFX_INVALID_HANDLE, u_eyeHaloColor = BGFX_INVALID_HANDLE,
                        u_eyeBlur = BGFX_INVALID_HANDLE;
    // [0] eyes drawn into a region (a colossus's), [1] into the display (the possessed player's): with one set, a
    // player kept at the possessed look took it from the colossus.
    Layers sets[2];
    uint32_t frames = 0;
    uint32_t nNoSeg = 0, nRegion = 0, nOther = 0, nMask = 0, nPost = 0, nPostUsed = 0;  // probe counters
    int lastTarget = 0;
};
inline State& st() {
    static State s;
    return s;
}
// The layers of an eye drawn in segment view `segView`, or nullptr without a segment.
inline Layers* layersOf(bgfx::ViewId segView) {
    const ::kernel::GsVramBackend::Seg* sg = ::kernel::getGsVramBackend().segOf(segView);
    return sg == nullptr ? nullptr : &st().sets[sg->target == -1 ? 1 : 0];
}
inline const Views& viewsOf(const Layers& l) {
    return kViews[&l - st().sets];
}

inline void post(std::vector<bgfx::ViewId>& order);

inline void ensureInit() {
    State& s = st();
    if (s.init)
        return;
    s.init = true;
    s.haloProg = ::render::createEyeHaloProgram();
    s.blurProg = ::render::createEyeBlurProgram();
    s.u_eyeHalo = bgfx::createUniform("u_eyeHalo", bgfx::UniformType::Vec4);
    s.u_eyeHaloColor = bgfx::createUniform("u_eyeHaloColor", bgfx::UniformType::Vec4);
    s.u_eyeBlur = bgfx::createUniform("u_eyeBlur", bgfx::UniformType::Vec4);
    ::kernel::getGsVramBackend().eyeGlowPost = &post;
}

// The targets for an eye drawn in segment view `segView`: the mask and halo layers share that target's depth.
inline bool prepare(bgfx::ViewId segView) {
    ensureInit();
    State& g = st();
    ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
    const ::kernel::GsVramBackend::Seg* sg = gv.segOf(segView);
    if (sg == nullptr) {
        ++g.nNoSeg;
        return false;
    }
    if (sg->target != -1) {
        ++g.nRegion;
        g.lastTarget = sg->target;
        if (sg->target < 0 || static_cast<size_t>(sg->target) >= gv.regions.size())
            return false;
    }
    Layers& s = *layersOf(segView);
    if (s.prepared) {
        if (s.maskSeg != segView)
            ++g.nOther;
        return s.maskSeg == segView;
    }
    const Views& views = viewsOf(s);
    if (views.mask == kLastViews && !gv.enhanceRoom(8))
        return false;
    ++g.nMask;
    s.maskAll = false;
    s.maskBox[0] = s.maskBox[1] = 1e30f;
    s.maskBox[2] = s.maskBox[3] = -1e30f;
    // The scene's 3D draws into a region (the frame the display shows), or the display itself.
    bgfx::TextureHandle depth = gv.displayDepth();
    uint16_t tw = gv.dispW, th = gv.dispH;
    s.x0 = 0.0f;
    s.x1 = 1.0f;
    s.y1 = 1.0f;
    if (sg->target >= 0) {
        const ::kernel::GsVramBackend::Region& r = gv.regions[static_cast<size_t>(sg->target)];
        depth = bgfx::isValid(r.fb) ? bgfx::getTexture(r.fb, 1) : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
        tw = r.pw;
        th = r.ph;
        if (r.pw > 2 * r.mx && gv.dispW > 0) {
            const float half = 0.5f * r.pw * gv.frame43W() / static_cast<float>(r.pw - 2 * r.mx) / gv.dispW;
            s.x0 = 0.5f - half;
            s.x1 = 0.5f + half;
        }
        if (r.h > 0 && gv.displayH() > 0.0f)
            s.y1 = r.h / gv.displayH();
    }
    if (!bgfx::isValid(depth) || tw == 0 || th == 0)
        return false;
    if (s.w != tw || s.h != th) {
        for (Layers::DepthFbs& e : s.fbs) {
            for (bgfx::FrameBufferHandle fb : {e.mask, e.halo})
                if (bgfx::isValid(fb))
                    bgfx::destroy(fb);
            e = Layers::DepthFbs{};
        }
        if (bgfx::isValid(s.maskTex))
            bgfx::destroy(s.maskTex);
        if (bgfx::isValid(s.qa))
            bgfx::destroy(s.qa);
        if (bgfx::isValid(s.qb))
            bgfx::destroy(s.qb);
        if (bgfx::isValid(s.qc))
            bgfx::destroy(s.qc);
        if (bgfx::isValid(s.haloTex))
            bgfx::destroy(s.haloTex);
        s.w = tw;
        s.h = th;
        SDL_Log("[eye-glow] mask %ux%u (target %d, display %ux%u, x %.3f..%.3f, y 0..%.3f)", tw, th, sg->target,
                gv.dispW, gv.dispH, s.x0, s.x1, s.y1);
        s.qw = static_cast<uint16_t>(std::max(1, s.w / 4));
        s.qh = static_cast<uint16_t>(std::max(1, s.h / 4));
        s.maskTex = bgfx::createTexture2D(s.w, s.h, false, 1, bgfx::TextureFormat::RGBA8,
                                          BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        s.haloTex = bgfx::createTexture2D(s.w, s.h, false, 1, bgfx::TextureFormat::RGBA8,
                                          BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        const uint64_t f = BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        s.qa = bgfx::createFrameBuffer(s.qw, s.qh, bgfx::TextureFormat::RGBA16F, f);
        s.qb = bgfx::createFrameBuffer(s.qw, s.qh, bgfx::TextureFormat::RGBA16F, f);
        s.qc = bgfx::createFrameBuffer(s.qw, s.qh, bgfx::TextureFormat::RGBA16F, f);
    }
    Layers::DepthFbs* fbs = nullptr;
    for (Layers::DepthFbs& e : s.fbs)
        if (e.depth.idx == depth.idx && bgfx::isValid(e.mask))
            fbs = &e;
    if (fbs == nullptr) {
        fbs = s.fbs[0].used <= s.fbs[1].used ? &s.fbs[0] : &s.fbs[1];
        for (bgfx::FrameBufferHandle fb : {fbs->mask, fbs->halo})
            if (bgfx::isValid(fb))
                bgfx::destroy(fb);
        fbs->depth = depth;
        const bgfx::TextureHandle att[2] = {s.maskTex, depth};
        fbs->mask = bgfx::createFrameBuffer(2, att, false);
        const bgfx::TextureHandle hatt[2] = {s.haloTex, depth};
        fbs->halo = bgfx::createFrameBuffer(2, hatt, false);
    }
    fbs->used = ++s.fbClock;
    s.maskFb = fbs->mask;
    s.haloFb = fbs->halo;
    s.prepared = true;
    s.maskSeg = segView;
    for (const bgfx::ViewId v : {views.mask, views.halo}) {
        bgfx::resetView(v);
        bgfx::setViewFrameBuffer(v, v == views.mask ? s.maskFb : s.haloFb);
        bgfx::setViewRect(v, 0, 0, s.w, s.h);
        bgfx::setViewClear(v, BGFX_CLEAR_COLOR, 0x000000ff, 1.0f, 0);
        bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
        bgfx::setViewTransform(v, sg->vmat, sg->pmat);
    }
    return true;
}

// AOM_EYE_MASK_SCISSOR=0: the mask's reduction over the whole layer.
inline bool maskScissorOn() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_EYE_MASK_SCISSOR");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on;
}

// Widens maskBox to the pixels surface `i` of `mr` (skin slot `skinSlot`) drawn through model matrix `mtx` into the
// mask can write: the corners of the boxes of the vertices its passes 1 and 2 draw (ModelRenderer::drawBox) through
// the segment's view and projection (vs_modeltex and vs_modellit place a vertex at u_modelViewProj * position), with
// two pixels' margin. A corner not well in front of the eye leaves the bound unknown.
inline void maskBound(Layers& s, const ModelRenderer& mr, size_t i, int skinSlot, const float* mtx) {
    const ::kernel::GsVramBackend::Seg* sg = ::kernel::getGsVramBackend().segOf(s.maskSeg);
    const bool two = mr.hasPass2(i);
    const DrawBox box[2] = {mr.drawBox(i, 1, skinSlot), two ? mr.drawBox(i, 2, skinSlot) : DrawBox{}};
    if (s.maskAll || !maskScissorOn() || sg == nullptr || mtx == nullptr || !box[0].ok || (two && !box[1].ok)) {
        s.maskAll = true;
        return;
    }
    double mv[16], mvp[16];  // row vectors: clip = (x, y, z, 1) * mtx * vmat * pmat
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            mv[r * 4 + c] = 0.0;
            for (int k = 0; k < 4; ++k)
                mv[r * 4 + c] += static_cast<double>(mtx[r * 4 + k]) * sg->vmat[k * 4 + c];
        }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            mvp[r * 4 + c] = 0.0;
            for (int k = 0; k < 4; ++k)
                mvp[r * 4 + c] += mv[r * 4 + k] * sg->pmat[k * 4 + c];
        }
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (int b = 0; b < (two ? 2 : 1); ++b)
        for (int corner = 0; corner < 8; ++corner) {
            const double p[4] = {(corner & 1) ? box[b].hi[0] : box[b].lo[0], (corner & 2) ? box[b].hi[1] : box[b].lo[1],
                                 (corner & 4) ? box[b].hi[2] : box[b].lo[2], 1.0};
            double c[4] = {0.0, 0.0, 0.0, 0.0}, aw = 0.0;
            for (int j = 0; j < 4; ++j) {
                for (int k = 0; k < 4; ++k)
                    c[k] += p[j] * mvp[j * 4 + k];
                aw += std::fabs(p[j] * mvp[j * 4 + 3]);
            }
            if (!(c[3] > 1e-4 * aw) || !std::isfinite(c[0] / c[3]) || !std::isfinite(c[1] / c[3])) {
                s.maskAll = true;
                return;
            }
            const double x = (c[0] / c[3] + 1.0) * 0.5 * s.w, y = (1.0 - c[1] / c[3]) * 0.5 * s.h;
            lo[0] = std::min(lo[0], x);
            hi[0] = std::max(hi[0], x);
            lo[1] = std::min(lo[1], y);
            hi[1] = std::max(hi[1], y);
        }
    s.maskBox[0] = std::min(s.maskBox[0], static_cast<float>(std::clamp(lo[0] - 2.0, 0.0, static_cast<double>(s.w))));
    s.maskBox[1] = std::min(s.maskBox[1], static_cast<float>(std::clamp(lo[1] - 2.0, 0.0, static_cast<double>(s.h))));
    s.maskBox[2] = std::max(s.maskBox[2], static_cast<float>(std::clamp(hi[0] + 2.0, 0.0, static_cast<double>(s.w))));
    s.maskBox[3] = std::max(s.maskBox[3], static_cast<float>(std::clamp(hi[1] + 2.0, 0.0, static_cast<double>(s.h))));
}

// The layer surface `i` of `mr` (skin slot `skinSlot`, model matrix `mtx`) is drawn into again for the bloom, or
// kNoView.
inline bgfx::ViewId maskView(bgfx::ViewId segView, const ModelRenderer& mr, size_t i, int skinSlot, const float* mtx) {
    if (!prepare(segView))
        return ::kernel::GsVramBackend::kNoView;
    Layers& l = *layersOf(segView);
    l.maskUsed = true;
    maskBound(l, mr, i, skinSlot, mtx);
    return viewsOf(l).mask;
}

// The layer the halo cards draw into (added to the display unblurred), or kNoView.
inline bgfx::ViewId haloView(bgfx::ViewId segView) {
    if (!prepare(segView))
        return ::kernel::GsVramBackend::kNoView;
    Layers& l = *layersOf(segView);
    l.haloUsed = true;
    return viewsOf(l).halo;
}

// Each eye of surface `rs`: a card `size` times its radius across, drawn in `view` after the eye. `cen` holds the
// drawn eye's centres (eyeCentres); nullptr takes them from the bind pose (a rigid eye).
inline void submitHalo(const RenderSurface& rs, const std::vector<float>* cen, const float* mtx, bgfx::ViewId view,
                       const float rgb[3], float strength) {
    ensureInit();
    State& s = st();
    static std::vector<float> rigidCen;
    if (cen == nullptr && rs.eyeClusters > 0) {
        std::vector<float> bind(rs.srcVerts.size() * 6);
        for (size_t k = 0; k < rs.srcVerts.size(); ++k) {
            const MeshVertex& v = rs.srcVerts[k];
            const float p[6] = {v.px, v.py, v.pz, v.nx, v.ny, v.nz};
            std::memcpy(bind.data() + k * 6, p, sizeof(p));
        }
        eyeCentres(rs, bind.data(), 6, rigidCen);
        cen = &rigidCen;
    }
    if (cen == nullptr || !bgfx::isValid(s.haloProg))
        return;
    for (size_t c = 0; c + 6 < cen->size() + 0; c += 7) {
        const float* e = cen->data() + c;
        if (bgfx::getAvailTransientVertexBuffer(6, ::render::Vertex::layout) < 6)
            return;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
        ::render::Vertex* q = reinterpret_cast<::render::Vertex*>(tvb.data);
        const float k[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
        for (int j = 0; j < 6; ++j) {
            q[j] = ::render::Vertex{};
            q[j].x = e[0];
            q[j].y = e[1];
            q[j].z = e[2];
            q[j].u = k[j][0];
            q[j].v = k[j][1];
            q[j].color = 0xFFFFFFFFu;
        }
        const float r = std::max(e[3], 0.05f);
        const Tune& t = tune();
        const float hp[4] = {r * t.haloSize, r * t.haloPull, 0.0f, 0.0f};
        const float gk = strength * t.strength * t.haloStrength;
        const float col[4] = {rgb[0] * gk * t.tint[0], rgb[1] * gk * t.tint[1], rgb[2] * gk * t.tint[2], 1.0f};
        static int logged = 0;
        if (logged < 4) {
            ++logged;
            SDL_Log("[eye-glow] halo cluster r=%.3f centre=(%.2f,%.2f,%.2f)", r, e[0], e[1], e[2]);
        }
        bgfx::setTransform(mtx);
        bgfx::setUniform(s.u_eyeHalo, hp);
        bgfx::setUniform(s.u_eyeHaloColor, col);
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD |
                       (tune().haloDepth ? BGFX_STATE_DEPTH_TEST_LEQUAL : BGFX_STATE_DEPTH_TEST_ALWAYS));
        bgfx::submit(view, s.haloProg);
    }
}

// The whole source over [x0, x1] of the target's width and [0, y1] of its height.
inline void quad(bgfx::ViewId v, bgfx::FrameBufferHandle fb, uint16_t w, uint16_t h, float x0 = 0.0f, float x1 = 1.0f,
                 float y1 = 1.0f) {
    bgfx::resetView(v);
    bgfx::setViewFrameBuffer(v, fb);
    bgfx::setViewRect(v, 0, 0, w, h);
    bgfx::setViewClear(v, BGFX_CLEAR_NONE);
    bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
    float ortho[16];
    bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(v, nullptr, ortho);
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
    ::render::Vertex* q = reinterpret_cast<::render::Vertex*>(tvb.data);
    const bool flipV = bgfx::getCaps()->originBottomLeft;
    const float c[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i) {
        q[i] = ::render::Vertex{};
        q[i].x = x0 + c[i][0] * (x1 - x0);
        q[i].y = c[i][1] * y1;
        q[i].u = c[i][0];
        q[i].v = flipV ? 1.0f - c[i][1] : c[i][1];
        q[i].color = 0xFFFFFFFFu;
    }
    bgfx::setVertexBuffer(0, &tvb);
}

// Bloom strength this frame (variant 5 pulses, its period in presented frames).
inline float bloomGain() {
    const Tune& t = tune();
    const float g = t.bloomGain * t.strength;
    if (variant() != 5 || t.pulsePeriod < 1.0f)
        return g;
    const float phase = std::fmod(static_cast<float>(st().frames), t.pulsePeriod) / t.pulsePeriod;
    return g * (1.0f + t.pulseDepth * std::sin(6.2831853f * phase));
}

// The mask and halo run right after the eye's segment view, against the depth the eye was drawn with (a region
// takes the display's depth again later in the frame). The sum is added to the display right after the first
// display segment that follows the eye (the region's copy to the display), so what the game draws over the
// picture later (letterbox, hint boxes, HUD, fades, menus) covers the glow as it covers the eye.
inline void postLayers(Layers& s, std::vector<bgfx::ViewId>& order) {
    const Views& vw = viewsOf(s);
    const bool mask = s.maskUsed, haloL = s.haloUsed;
    s.maskUsed = s.haloUsed = s.prepared = false;
    ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
    if ((!mask && !haloL) || bgfx::getAvailTransientVertexBuffer(6 * 8, ::render::Vertex::layout) < 6 * 8)
        return;
    std::vector<bgfx::ViewId> views;
    const uint64_t lin = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    const float one[4] = {1, 1, 1, 1};
    if (haloL) {
        views.push_back(vw.halo);
        quad(vw.composite, gv.dispFb, gv.dispW, gv.dispH, s.x0, s.x1, s.y1);
        bgfx::setUniform(gv.u_blitColor, one);
        bgfx::setTexture(0, gv.s_blitTex, s.haloTex, lin);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD);
        bgfx::submit(vw.composite, gv.blitProgram);
    }
    if (mask) {
        ++st().nPostUsed;
        views.push_back(vw.mask);
        // Mask -> quarter (area filter). Where no mask draw reaches, the mask holds its (0, 0, 0, 1) clear, which
        // the filter turns into (0, 0, 0, 1): that is cleared and the filter runs over the quarter pixels whose
        // footprint (4 mask pixels and the filter's spill) meets maskBox.
        quad(vw.down, s.qa, s.qw, s.qh);
        if (!s.maskAll) {
            const float fx = static_cast<float>(s.qw) / s.w, fy = static_cast<float>(s.qh) / s.h;
            const int x0 = std::clamp(static_cast<int>(std::floor(s.maskBox[0] * fx)) - 2, 0, s.qw - 1);
            const int y0 = std::clamp(static_cast<int>(std::floor(s.maskBox[1] * fy)) - 2, 0, s.qh - 1);
            const int x1 =
                std::clamp(static_cast<int>(std::ceil(s.maskBox[2] * fx)) + 2, x0 + 1, static_cast<int>(s.qw));
            const int y1 =
                std::clamp(static_cast<int>(std::ceil(s.maskBox[3] * fy)) + 2, y0 + 1, static_cast<int>(s.qh));
            bgfx::setViewClear(vw.down, BGFX_CLEAR_COLOR, 0x000000ff, 1.0f, 0);
            bgfx::setScissor(static_cast<uint16_t>(x0), static_cast<uint16_t>(y0), static_cast<uint16_t>(x1 - x0),
                             static_cast<uint16_t>(y1 - y0));
        }
        const float area[4] = {static_cast<float>(s.w), static_cast<float>(s.h),
                               std::clamp(static_cast<float>(s.w) / s.qw, 1.0f, 4.0f),
                               std::clamp(static_cast<float>(s.h) / s.qh, 1.0f, 4.0f)};
        bgfx::setUniform(gv.u_downscale, area);
        bgfx::setUniform(gv.u_blitColor, one);
        bgfx::setTexture(0, gv.s_blitTex, s.maskTex, lin);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
        bgfx::submit(vw.down, gv.downscaleProgram);
        views.push_back(vw.down);
        // Two separable Gaussians: a narrow one left in qa, a wider one of it in qc.
        bgfx::ViewId v = vw.blurFirst;
        for (int pass = 0; pass < 2; ++pass) {
            const float step = pass == 0 ? 1.0f : tune().bloomWidth;
            for (int axis = 0; axis < 2; ++axis) {
                const bool toB = axis == 0;
                const bgfx::FrameBufferHandle dst = toB ? s.qb : (pass == 0 ? s.qa : s.qc);
                quad(v, dst, s.qw, s.qh);
                const float b[4] = {axis == 0 ? step / s.qw : 0.0f, axis == 1 ? step / s.qh : 0.0f, 0, 0};
                bgfx::setUniform(st().u_eyeBlur, b);
                bgfx::setUniform(gv.u_blitColor, one);
                bgfx::setTexture(0, gv.s_blitTex, bgfx::getTexture(toB ? s.qa : s.qb), lin);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
                bgfx::submit(v, st().blurProg);
                views.push_back(v);
                ++v;
            }
        }
        const float g = bloomGain();
        const float* tn = tune().tint;
        const float c = g * tune().bloomCore;
        const float gain[4] = {g * tn[0], g * tn[1], g * tn[2], 1.0f};
        const float half[4] = {c * tn[0], c * tn[1], c * tn[2], 1.0f};
        quad(vw.composite, gv.dispFb, gv.dispW, gv.dispH, s.x0, s.x1, s.y1);
        bgfx::setUniform(gv.u_blitColor, half);
        bgfx::setTexture(0, gv.s_blitTex, bgfx::getTexture(s.qa), lin);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD);
        bgfx::submit(vw.composite, gv.blitProgram);
        quad(vw.composite, gv.dispFb, gv.dispW, gv.dispH, s.x0, s.x1, s.y1);
        bgfx::setUniform(gv.u_blitColor, gain);
        bgfx::setTexture(0, gv.s_blitTex, bgfx::getTexture(s.qc), lin);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD);
        bgfx::submit(vw.composite, gv.blitProgram);
    }
    bgfx::ViewId shown = s.maskSeg;
    for (size_t k = 0, eye = gv.segs.size(); k < gv.segs.size(); ++k) {
        if (gv.segs[k].id == s.maskSeg) {
            if (gv.segs[k].target == -1)
                break;  // the eye drew into the display itself
            eye = k;
        } else if (k > eye && gv.segs[k].target == -1) {
            shown = gv.segs[k].id;
            break;
        }
    }
    auto at = std::find(order.begin(), order.end(), s.maskSeg);
    at = order.insert(at == order.end() ? at : at + 1, views.begin(), views.end()) +
         static_cast<std::ptrdiff_t>(views.size());
    // After the layers' views as well: an eye drawn into the display itself is shown by its own segment, before them,
    // where the composite would add the layers as the picture before left them.
    const auto sh = std::find(order.begin(), order.end(), shown);
    order.insert(sh == order.end() || sh < at ? at : sh + 1, vw.composite);
}
inline void post(std::vector<bgfx::ViewId>& order) {
    State& s = st();
    ++s.frames;
    ++s.nPost;
    for (Layers& l : s.sets)
        postLayers(l, order);
}

}  // namespace manager::eyeglow
