#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <bgfx/bgfx.h>
#include "sprite.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/render/render_backend.h"
#include "../../kernel/render/gs_path1_backend.h"
#include "../debug/loaded_textures.h"  // manager::loadedTextures() — real (w,h) of an uploaded texture
#include "../asset/nto_half_backend.h"
#include "text_menu_backend.h"
#include "title_polish_backend.h"
#include "sprite_remaster_backend.h"
#include "gameover_image_backend.h"
#include "map_art_backend.h"
#include "title_logo_backend.h"
#include "../tex/nto_header_struct.h"

#include <array>
#include <functional>
#include <vector>
#include <map>
#include <memory>
#include <bx/math.h>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdlib>
#include <SDL.h>

extern "C" float texLodScale;  // 0x4030FD50, texInit / texReset

namespace manager {

struct SpriteBackend {
    // The player HUD's HUD Size anchor x (gauge key 0, 3 in the other split view) from the last path-1 frame that drew
    // it, for the Time Attack countdown (keys 2, 5): within a frame the HUD's layer may come after the countdown's.
    std::shared_ptr<::kernel::GsVramBackend::HudBox> playerHudBox[2];
    float playerHudAx[2] = {0.0f, 0.0f};
    bool playerHudSeen[2] = {false, false};
    bool playerHudAnchorX(int timerKey, uint32_t frame, float w, float h, float& ax) {
        const int view = timerKey / 3;
        std::shared_ptr<::kernel::GsVramBackend::HudBox> now = ::kernel::getGsVramBackend().hudBox(timerKey - 2, frame);
        if (now != playerHudBox[view]) {
            float ay = 0.0f;
            playerHudSeen[view] = playerHudBox[view] && playerHudBox[view]->anchor(w, h, playerHudAx[view], ay);
            playerHudBox[view] = now;
        }
        ax = playerHudAx[view];
        return playerHudSeen[view];
    }

    bgfx::ProgramHandle colorProgram = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle texturedProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_texColor = BGFX_INVALID_HANDLE;
    // 0: sprites join view 0's DL-layer queue, in their packet's layer and chain position, as on
    // the GS. Another id draws them immediately on that view, over view 0 (the AOM_BLOOM overlay).
    bgfx::ViewId viewId = 0;
    // With viewId set: a sprite drawn inside a GS packet marks that packet host drawn, as view 0's queue does, so
    // the GS does not draw it a second time (the photo panel's overlay).
    bool markHostPacket = false;
    // With viewId set: each draw's submission is also kept here, to submit again on a display frame that runs no GP
    // pass (the photo album, link/bridges/photo_album.h).
    std::vector<std::function<void()>>* recordTo = nullptr;
    // Sets the fog uniforms for one textured draw (FogBackend::applyUniforms, bound by graphInit):
    // fs_textured reads them, and without its own set a sprite reads the last 3D draw's. Every
    // sprite PRIM the game writes (0x146, 0x156, 0x16, 0x116, 0x1C, 0x11C, 0x54) has FGE clear.
    void (*applyDrawFog)() = nullptr;
    void (*setDrawAmp)(bool on) = nullptr;  // u_gsAmpT for the next applyDrawFog

    uint32_t screenWidth = 640;
    uint32_t screenHeight = 448;
    bool initialized = false;
    // Non-zero while a caller's draws stay out of auto fit's HUD rule (HudGroup, TileGroup): they keep
    // the plain 4:3-centred place, as full-width quads keep their side fill. Every sprite-menu draw sets
    // it (aomcc_spriteMenu_execDraw), and the save pages' bar (gamecore/ui/save_pages_backend.h); a
    // menu would otherwise move with its own cursor, dimmed rows and popups.
    int autofitExempt = 0;
    // Non-zero while a caller's draws reach the window's sides past the 4:3 frame (scissored to the
    // window's width, not the frame's): the Options menu's background beside a wide window.
    int sideReach = 0;
    int mapMarks = 0;  // MapMarks alive
    // The marks on a map that itself fills a wide window's sides: at their place on it wherever that is, neither moved
    // as the HUD nor cut at the 4:3 frame.
    struct MapMarks {
        SpriteBackend& sb;
        explicit MapMarks(SpriteBackend& s) : sb(s) {
            ++sb.autofitExempt;
            ++sb.sideReach;
            ++sb.mapMarks;
        }
        ~MapMarks() {
            --sb.autofitExempt;
            --sb.sideReach;
            --sb.mapMarks;
        }
        MapMarks(const MapMarks&) = delete;
    };
    // While sideReach: a quad outside the PS2's draw screen (spriteDrawSprite's `corner`, GS pixels, 2048 the middle)
    // that shows beside the 4:3 frame.
    bool inSides(const float* corner) const {
        const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
        if (sideReach == 0 || viewId != 0 || !gsv.presentOwn || !gsv.wideFrame())
            return false;
        float x0 = 1e30f, x1 = -1e30f;
        for (int i = 0; i < 4; ++i) {
            const float x = corner[3 * i], y = corner[3 * i + 1];
            if (!(x >= 0.0f && x < 4096.0f && y >= 0.0f && y < 4096.0f))  // spriteIsVertexOutOfRange
                return false;
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
        }
        const float reach = gsv.displayW() * (0.5f + gsv.wideFrac());
        return x1 > 2048.0f - reach && x0 < 2048.0f + reach;
    }
    // Display pixels a caller's quads move across after the game's own off-screen test, which drops a sprite wholly
    // left of the 4:3 frame (menu_widgets_backend.h drawWindow).
    float quadShiftX = 0.0f;

    void init(bgfx::ProgramHandle color, bgfx::ProgramHandle tex, bgfx::UniformHandle sampler) {
        colorProgram = color;
        texturedProgram = tex;
        s_texColor = sampler;
        initialized = true;
    }

    void setScreenSize(uint32_t w, uint32_t h) {
        screenWidth = w;
        screenHeight = h;
    }

    // A separate sprite view (viewId != 0) takes the vertices in window clip space as they are.
    void beginFrame() {
        if (!initialized || viewId == 0)
            return;
        const bgfx::Stats* st = bgfx::getStats();
        bgfx::setViewRect(viewId, 0, 0, static_cast<uint16_t>(st->width), static_cast<uint16_t>(st->height));
        bgfx::setViewClear(viewId, BGFX_CLEAR_NONE);
        bgfx::setViewTransform(viewId, nullptr, nullptr);
    }

    static constexpr uint64_t kNoGsClamp = ~0ull;
    // The CLAMP_1 the caller last wrote into its open GS register list, or kNoGsClamp. The list state
    // is the GsReglist gsRegListState points at: +0x08 the list's GIF tag, +0x0C the write cursor,
    // +0x1C nonzero while gsReg drops writes; each gsReg after the tag is one (data, address) qword pair.
    static uint64_t packetClamp() {
        namespace pm = ::kernel::ps2mem;
        const uint32_t dls = gsRegListState();
        if (dls == 0)
            return kNoGsClamp;
        const ::kernel::GsReglist* const rec = pm::ps2ptr<const ::kernel::GsReglist>(dls);
        if (rec->dropWrites != 0)
            return kNoGsClamp;
        const uint32_t tag = rec->gifTagAddr;
        const uint32_t cur = rec->packetPtr;
        if (tag == 0 || cur <= tag || ((cur - tag) & 15u) != 0 || cur - tag > 0x10000u)
            return kNoGsClamp;
        for (uint32_t p = cur - 16u; p > tag; p -= 16u)
            if ((*pm::ps2ptr<uint64_t>(p + 8u) & 0xFFu) == 0x08u)
                return *pm::ps2ptr<uint64_t>(p);
        return kNoGsClamp;
    }
    // CHOICE (auto fit side fill): kPaperScale is the pause map's own paper scale (MAP_BG, 64 texels
    // per 83.2 display pixels); kPaperStretch the magnification above which a CLAMP image is
    // treated as such a paper (the load screen's MAP_BG is at 16; no other full-width image above 1).
    static constexpr float kPaperScale = 1.3f;
    static constexpr float kPaperStretch = 8.0f;

    // Auto fit: the quads of one DL layer in the
    // current frame, full-width ones aside, as display x0, x1, y0, y1 (draw); image: the layer also
    // holds a full-width textured quad, so its other quads reach the window's sides too.
    struct HudGroup {
        std::vector<std::array<float, 4>> rects;
        std::vector<int> gauges;  // aom_hudElementNow for each quad
        bool image = false;
        bool done = false;
        std::vector<float> shifts;
        // The PS2 pixels quad `i` moves by. A gauge that has a side (GsVramBackend::gaugeSide) moves to it, however
        // long its bar is. The other quads whose boxes come within kHudGap of each other form one element, unless they
        // belong to two gauges. When every such element of the layer is a corner element (cornerShift) each moves to
        // its own side, otherwise they all stay.
        float shift(size_t i, float w, float h, float e) {
            if (i < gauges.size())
                if (const int side = ::kernel::GsVramBackend::gaugeSide(gauges[i]); side != 0)
                    return side * e;
            if (!done) {
                done = true;
                const size_t n = rects.size();
                std::vector<bool> sided(n);
                for (size_t k = 0; k < n; ++k)
                    sided[k] = ::kernel::GsVramBackend::gaugeSide(gauges[k]) != 0;
                std::vector<size_t> root(n);
                for (size_t k = 0; k < n; ++k)
                    root[k] = k;
                auto find = [&root](size_t k) {
                    while (root[k] != k)
                        k = root[k] = root[root[k]];
                    return k;
                };
                for (size_t a = 0; a < n; ++a)
                    for (size_t b = a + 1; b < n; ++b)
                        if (!sided[a] && !sided[b] && (gauges[a] == gauges[b] || gauges[a] < 0 || gauges[b] < 0) &&
                            rects[a][0] <= rects[b][1] + kHudGap && rects[b][0] <= rects[a][1] + kHudGap &&
                            rects[a][2] <= rects[b][3] + kHudGap && rects[b][2] <= rects[a][3] + kHudGap)
                            root[find(a)] = find(b);
                std::vector<std::array<float, 4>> box(n, {1e30f, -1e30f, 1e30f, -1e30f});
                for (size_t k = 0; k < n; ++k) {
                    std::array<float, 4>& c = box[find(k)];
                    c = {std::min(c[0], rects[k][0]), std::max(c[1], rects[k][1]), std::min(c[2], rects[k][2]),
                         std::max(c[3], rects[k][3])};
                }
                shifts.assign(n, 0.0f);
                bool all = true;
                for (size_t k = 0; k < n && all; ++k) {
                    if (sided[k])
                        continue;
                    const std::array<float, 4>& c = box[find(k)];
                    shifts[k] = ::kernel::GsPath1Backend::cornerShift(c[0], c[1], c[2], c[3], w, h, e);
                    all = shifts[k] != 0.0f;
                }
                if (!all)
                    shifts.assign(n, 0.0f);
            }
            return i < shifts.size() ? shifts[i] : 0.0f;
        }
    };
    // CHOICE (auto fit HUD): the gap, in display pixels, below which two quads of a layer are one
    // element. The status HUD's parts overlap; the title's menu lies 22 pixels from its copyright.
    static constexpr float kHudGap = 8.0f;
    std::map<int32_t, std::shared_ptr<HudGroup>> hudGroups;
    uint32_t hudFrame = ~0u;
    std::shared_ptr<HudGroup> hudGroup(int32_t layer) {
        const uint32_t f = ::kernel::getGsPath1Backend().frameNo;
        if (f != hudFrame) {
            hudGroups.clear();
            hudFrame = f;
        }
        std::shared_ptr<HudGroup>& g = hudGroups[layer];
        if (!g)
            g = std::make_shared<HudGroup>();
        return g;
    }

    // Auto fit, the tile rule: the axis-aligned
    // textured quads of one DL layer and one texture in the current frame, as display x0, x1, y0, y1.
    struct TileGroup {
        std::vector<std::array<float, 4>> rects;
        bool done = false;
        std::vector<std::pair<std::array<float, 4>, float>> inRow;
        // The width of the row `r` belongs to, a row of abutting tiles (one y extent) that runs from
        // the frame's left edge to its right edge; 0 when it belongs to none.
        float rowWidth(const std::array<float, 4>& r, float w) {
            if (!done) {
                done = true;
                std::vector<std::array<float, 4>> t = rects;
                std::sort(t.begin(), t.end(), [](const std::array<float, 4>& a, const std::array<float, 4>& b) {
                    return a[2] != b[2] ? a[2] < b[2] : (a[3] != b[3] ? a[3] < b[3] : a[0] < b[0]);
                });
                t.erase(std::unique(t.begin(), t.end()), t.end());
                for (size_t i = 0; i < t.size();) {
                    size_t j = i + 1;
                    bool chain = t[i][0] <= 0.5f;
                    for (; j < t.size() && t[j][2] == t[i][2] && t[j][3] == t[i][3]; ++j)
                        chain = chain && std::fabs(t[j][0] - t[j - 1][1]) <= 0.5f;
                    if (chain && j - i >= 2 && t[j - 1][1] >= w - 0.5f)
                        for (size_t k = i; k < j; ++k)
                            inRow.emplace_back(t[k], t[j - 1][1] - t[i][0]);
                    i = j;
                }
            }
            for (const auto& e : inRow)
                if (e.first == r)
                    return e.second;
            return 0.0f;
        }
    };
    std::map<uint64_t, std::shared_ptr<TileGroup>> tileGroups;
    uint32_t tileFrame = ~0u;
    std::shared_ptr<TileGroup> tileGroup(int32_t layer, uint16_t texIdx) {
        const uint32_t f = ::kernel::getGsPath1Backend().frameNo;
        if (f != tileFrame) {
            tileGroups.clear();
            tileFrame = f;
        }
        std::shared_ptr<TileGroup>& g =
            tileGroups[(static_cast<uint64_t>(static_cast<uint32_t>(layer)) << 16) | texIdx];
        if (!g)
            g = std::make_shared<TileGroup>();
        return g;
    }

    // gsClamp: the CLAMP the caller wrote for this draw. With it, the texture is sampled with the
    // filter the GS takes from the bound TEX1; without it, point-sampled.
    void draw(const Sprite& spr, bgfx::TextureHandle tex, const float* cornersXY = nullptr,
              uint64_t gsClamp = kNoGsClamp) {
        if (!initialized)
            return;
        // AOM_HIDE_2D (dev): nothing is drawn, and the packet still counts as host drawn so the GS does not draw the
        // game's own quad in its place.
        if (AOM_DBG_ON(Hide2d)) {
            if (viewId == 0 || markHostPacket)
                ::kernel::getGsPath1Backend().queueHostDraw([] {});
            return;
        }
        const int hudKey = aom_hudElementNow();
        if (hudKey >= 0 && ::kernel::getGsVramBackend().hideHud)
            return;
        uint32_t samplerFlags = (gsClamp != kNoGsClamp && bgfx::isValid(tex))
                                    ? gsSamplerFlags(static_cast<uint32_t>(spr.texture), gsClamp)
                                    : UINT32_MAX;
        float atlasW = 0.0f, atlasH = 0.0f;
        if (bgfx::isValid(tex)) {
            for (const auto& e : manager::loadedTextures())
                if (e.handle.idx == tex.idx) {
                    atlasW = static_cast<float>(e.w);
                    atlasH = static_cast<float>(e.h);
                    break;
                }
        }

        // CLAMP WMS 3 (REGION_REPEAT): the GS reads texel u as (u & MINU) | MAXU, which the host sampler
        // cannot. An axis-aligned ST quad is drawn as one quad per MINU + 1 texels of u instead, each
        // sampling that period at MAXU. The HUD bars stretch an 81-texel centre over MINU 63 this way.
        if (gsClamp != kNoGsClamp && (gsClamp & 3) == 3 && spr.isSTMode() && cornersXY == nullptr &&
            spr.rotation == 0.0f && atlasW > 0.0f && spr.texWidth > 0.0f && spr.scaleX > 0.0f) {
            const uint32_t minu = static_cast<uint32_t>(gsClamp >> 4) & 0x3FFu;
            const uint32_t maxu = static_cast<uint32_t>(gsClamp >> 14) & 0x3FFu;
            const float period = static_cast<float>(minu + 1);
            const float ua = spr.s0 * atlasW, ub = spr.s1 * atlasW;
            if ((minu & (minu + 1)) == 0 && (maxu & minu) == 0 && ua < ub && (ub - ua) <= 64.0f * period) {
                const float x0 = spr.posX - spr.texWidth * spr.scaleX * 0.5f;
                const float xPerU = spr.texWidth * spr.scaleX / (ub - ua);
                // UPGRADED: sprite_remaster -- the half texel at each end of a period holds the period's edge texel, so
                // the filter never reads the texel past the period (a dark line at each join of the HUD bars' glow).
                const float edge = spriteremaster::periodEdges(spr, atlasH) ? 0.5f : 0.0f;
                for (float n = std::floor(ua / period); n * period < ub; n += 1.0f) {
                    const float lo = n * period, hi = lo + period;
                    const float a = std::max(ua, lo), b = std::min(ub, hi);
                    const float cut[4] = {a, std::max(a, std::min(b, lo + edge)), std::min(b, std::max(a, hi - edge)),
                                          b};
                    for (int p = 0; p < 3; ++p) {
                        if (!(cut[p] < cut[p + 1]))
                            continue;
                        const float ta = std::clamp(cut[p], lo + edge, hi - edge);
                        const float tb = std::clamp(cut[p + 1], lo + edge, hi - edge);
                        const float xa = x0 + (cut[p] - ua) * xPerU, xb = x0 + (cut[p + 1] - ua) * xPerU;
                        Sprite seg = spr;
                        seg.posX = (xa + xb) * 0.5f;
                        seg.texWidth = (xb - xa) / spr.scaleX;
                        seg.s0 = (ta - lo + static_cast<float>(maxu)) / atlasW;
                        seg.s1 = (tb - lo + static_cast<float>(maxu)) / atlasW;
                        draw(seg, tex, nullptr, gsClamp & ~3ull);
                    }
                }
                return;
            }
        }

        // UPGRADED: sprite_remaster -- a life bar glow end is drawn as three quads whose outer half texels hold the
        // part's edge texel, so the filter does not blend in the texel beside the part (a gap at the glow's joins).
        if (cornersXY == nullptr && spr.rotation == 0.0f && spr.scaleX > 0.0f && atlasH > 0.0f && spr.u0 < spr.u1 &&
            bgfx::isValid(tex) && spriteremaster::holdEdges(spr, atlasW)) {
            const float ua = static_cast<float>(spr.u0), ub = static_cast<float>(spr.u1);
            const float w = (spr.texWidth > 0.0f ? spr.texWidth : ub - ua) * spr.scaleX;
            const float x0 = spr.posX - w * 0.5f, xPerU = w / (ub - ua);
            const float cut[4] = {ua, ua + 0.5f, ub - 0.5f, ub};
            const float at[4] = {ua + 0.5f, ua + 0.5f, ub - 0.5f, ub - 0.5f};
            for (int p = 0; p < 3; ++p) {
                const float xa = x0 + (cut[p] - ua) * xPerU, xb = x0 + (cut[p + 1] - ua) * xPerU;
                Sprite seg = spr;
                seg.setSTMode(true);
                seg.posX = (xa + xb) * 0.5f;
                seg.texWidth = (xb - xa) / spr.scaleX;
                seg.s0 = at[p] / atlasW;
                seg.s1 = at[p + 1] / atlasW;
                seg.t0 = static_cast<float>(spr.v0) / atlasH;
                seg.t1 = static_cast<float>(spr.v1) / atlasH;
                draw(seg, tex, nullptr, gsClamp);
            }
            return;
        }

        float pxW = spr.texWidth, pxH = spr.texHeight;
        if (pxW <= 0.0f)
            pxW = std::abs(static_cast<float>(spr.u1 - spr.u0));
        if (pxH <= 0.0f)
            pxH = std::abs(static_cast<float>(spr.v1 - spr.v0));

        // Compute quad corners with rotation and scale
        float hw = pxW * spr.scaleX * 0.5f;
        float hh = pxH * spr.scaleY * 0.5f;

        // Rotation (from spriteDrawSprite decompilation)
        float cosR = std::cos(spr.rotation);
        float sinR = std::sin(spr.rotation);

        // 4 corners relative to center: TL, TR, BR, BL
        float cx[4] = {-hw, +hw, +hw, -hw};
        float cy[4] = {-hh, -hh, +hh, +hh};

        // Apply rotation and translate to sprite position
        float px[4], py[4];
        for (int i = 0; i < 4; i++) {
            px[i] = spr.posX + cx[i] * cosR - cy[i] * sinR;
            py[i] = spr.posY + cx[i] * sinR + cy[i] * cosR;
        }
        if (cornersXY != nullptr) {
            for (int i = 0; i < 4; i++) {
                px[i] = cornersXY[2 * i];
                py[i] = cornersXY[2 * i + 1];
            }
        }
        for (float& x : px)
            x += quadShiftX;

        // Texture coordinates (ST or UV mode).
        float u0, v0, u1, v1;
        if (spr.isSTMode()) {
            u0 = spr.s0;
            v0 = spr.t0;
            u1 = spr.s1;
            v1 = spr.t1;
        } else {
            float nW = (atlasW > 0.0f) ? atlasW : std::max(pxW, 1.0f);
            float nH = (atlasH > 0.0f) ? atlasH : std::max(pxH, 1.0f);
            u0 = static_cast<float>(spr.u0) / nW;
            v0 = static_cast<float>(spr.v0) / nH;
            u1 = static_cast<float>(spr.u1) / nW;
            v1 = static_cast<float>(spr.v1) / nH;
        }

        // A remastered quad's [sprite-quad] line logs the page's UVs, so the log reads the same either way.
        const float pageU0 = u0, pageV0 = v0, pageU1 = u1, pageV1 = v1;
        const titlelogo::Draw logo =
            bgfx::isValid(tex) ? titlelogo::replace(spr, atlasW, atlasH, tex, px, py, u0, v0, u1, v1, samplerFlags)
                               : titlelogo::Draw::AsIs;
        if (logo == titlelogo::Draw::Nothing) {
            // The packet still counts as host drawn, so the GS does not draw the game's own quad.
            if (viewId == 0 || markHostPacket)
                ::kernel::getGsPath1Backend().queueHostDraw([] {});
            return;
        }
        const bool remastered =
            logo == titlelogo::Draw::Replaced ||
            (bgfx::isValid(tex) && spriteremaster::swap(spr, atlasW, atlasH, tex, u0, v0, u1, v1, samplerFlags));
        if (bgfx::isValid(tex) && !remastered)
            mapart::swap(static_cast<uint32_t>(spr.texture), mapMarks != 0, tex, samplerFlags);

        // options_ui: the title cursor's plain arrow, and the copyright note's place for the title's bottom line.
        std::shared_ptr<bool> noteReplaced;
        if (bgfx::isValid(tex) && !spr.isSTMode()) {
            noteReplaced = titlepolish::noteCopyright(spr, py);
            if (!remastered)
                titlepolish::plainArrow(spr, atlasW, atlasH, tex, u0, v0, u1, v1);
        }

        float effFade = spr.fade;
        uint8_t r = spr.red;
        uint8_t g = spr.green;
        uint8_t b = spr.blue;
        // spriteDrawSprite writes the low byte of cvt.w.s (retail 0x40228B64), so a negative alpha wraps.
        const float alpha = spr.alpha * effFade;
        const float gsA = alpha < 0.0f ? static_cast<float>(::vu0::ps2_cvt_w_s(alpha) & 0xFF) : std::min(alpha, 255.0f);
        uint8_t a = static_cast<uint8_t>(bgfx::isValid(tex) ? gsA : std::min(gsA * 2.0f, 255.0f));

        if (a == 0)
            return;

        uint32_t abgr = (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);

        {  // unconditional (was env AOM_FRONTEND)
            static int gdbg = 0;
            if (gdbg++ < 24) {
                float minx = std::min(std::min(px[0], px[1]), std::min(px[2], px[3]));
                float maxx = std::max(std::max(px[0], px[1]), std::max(px[2], px[3]));
                float miny = std::min(std::min(py[0], py[1]), std::min(py[2], py[3]));
                float maxy = std::max(std::max(py[0], py[1]), std::max(py[2], py[3]));
                AOM_DBG_LOG(
                    "[sprite-quad] pos=(%.1f,%.1f) tex=(%.1f,%.1f) atlas=(%.0fx%.0f) scale=(%.2f,%.2f) rot=%.3f "
                    "| QUAD x=%.1f y=%.1f w=%.1f h=%.1f | UV u0=%.4f v0=%.4f u1=%.4f v1=%.4f "
                    "| texU=(%d..%d) texV=(%d..%d) stMode=%d",
                    spr.posX, spr.posY, (float)spr.texWidth, spr.texHeight, atlasW, atlasH, spr.scaleX, spr.scaleY,
                    spr.rotation, minx, miny, maxx - minx, maxy - miny, remastered ? pageU0 : u0,
                    remastered ? pageV0 : v0, remastered ? pageU1 : u1, remastered ? pageV1 : v1, spr.u0, spr.u1,
                    spr.v0, spr.v1, (int)spr.isSTMode());
            }
        }

        float vx, vy, vw, vh, winW, winH;
        if (!::kernel::GsPath1Backend::displayRect(vx, vy, vw, vh, winW, winH))
            return;
        const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
        const float fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
        const float fbH = static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
        const float orgX = 2048.0f - static_cast<float>(gsv.displayOffset & 0xFFFF) / 16.0f;
        const float orgY = 2048.0f - static_cast<float>((gsv.displayOffset >> 32) & 0xFFFF) / 16.0f;
        const float ndcZ = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        // UPGRADED: gameover_images -- a game_over_bg_* backdrop takes its re-rendered image: a wide one widens the
        // quad about its centre, its middle where the texture was; a square one replaces the texture in place.
        if (bgfx::isValid(tex) && px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3] &&
            std::fabs(u0) < 0.01f && std::fabs(v0) < 0.01f && std::fabs(u1 - 1.0f) < 0.01f &&
            std::fabs(v1 - 1.0f) < 0.01f) {
            const float qx0 = std::min(px[0], px[1]), qx1 = std::max(px[0], px[1]);
            const float qy0 = std::min(py[0], py[2]), qy1 = std::max(py[0], py[2]);
            const bool backdrop = qx0 + orgX < 0.0f && qx1 + orgX > fbW && qy0 + orgY <= 0.0f && qy1 + orgY >= fbH;
            const gameoverart::Image* art =
                backdrop && gameOverImage(static_cast<uint32_t>(spr.texture))
                    ? gameoverart::forName(spriteremaster::ntoNameAddr(static_cast<uint32_t>(spr.texture)))
                    : nullptr;
            if (art) {
                const float aspect = static_cast<float>(art->w) / static_cast<float>(art->h);
                const float shown = ((qx1 - qx0) / fbW * vw) / ((qy1 - qy0) / fbH * vh);
                const float widen = aspect > 1.01f && shown > 0.0f ? aspect / shown : 1.0f;
                const float c = (px[0] + px[1]) * 0.5f, half = (px[1] - px[0]) * 0.5f * widen;
                px[0] = px[3] = c - half;
                px[1] = px[2] = c + half;
                static uint16_t s_logged = UINT16_MAX;
                if (s_logged != art->handle.idx) {
                    s_logged = art->handle.idx;
                    AOM_DBG_LOG("[gameover] re-rendered %ux%u over quad x=%.1f..%.1f y=%.1f..%.1f (frame %.0fx%.0f), "
                                "widened %.3f",
                                art->w, art->h, qx0 + orgX, qx1 + orgX, qy0 + orgY, qy1 + orgY, fbW, fbH, widen);
                }
                tex = art->handle;
                samplerFlags = UINT32_MAX;
                atlasW = static_cast<float>(art->w);
                atlasH = static_cast<float>(art->h);
            }
        }
        std::array<render::Vertex, 6> quad{};
        auto vertex = [&](float x, float y, float u, float vt) {
            render::Vertex o{};
            o.x = (vx + (x + orgX) / fbW * vw) / winW * 2.0f - 1.0f;
            o.y = 1.0f - (vy + (y + orgY) / fbH * vh) / winH * 2.0f;
            o.z = ndcZ;
            o.nx = 0;
            o.ny = 0;
            o.nz = 1.0f;
            o.u = u;
            o.v = vt;
            o.color = abgr;
            return o;
        };
        auto setVert = [&](int idx, float x, float y, float u, float vt) {
            quad[static_cast<size_t>(idx)] = vertex(x, y, u, vt);
        };
        // Auto fit: an untextured quad spanning the
        // display reaches its sides; the others move with their element of the DL layer when the
        // layer replays (HudGroup::shift).
        std::shared_ptr<HudGroup> group;
        size_t groupIdx = 0;
        std::shared_ptr<TileGroup> tile;
        std::array<float, 4> tileRect{};
        // hud_size: the gauge's box; the quad scales about its anchor at submit.
        std::shared_ptr<::kernel::GsVramBackend::HudBox> hudBox =
            viewId == 0 ? ::kernel::getGsVramBackend().hudBox(hudKey, ::kernel::getGsPath1Backend().frameNo) : nullptr;
        // hud_size, the Time Attack countdown (playtest #89): it scales across about the player HUD's anchor, as one of
        // its elements, so its right edge follows the HUD's.
        float playerAx = 0.0f;
        const bool withPlayerHud = hudBox && (hudKey == 2 || hudKey == 5) &&
                                   playerHudAnchorX(hudKey, ::kernel::getGsPath1Backend().frameNo, fbW, fbH, playerAx);
        // The flash reaches past the bar: in the box it would move and scale the gauge while it shows.
        if (hudBox && !spriteremaster::barGlow(spr))
            hudBox->add(std::min(std::min(px[0], px[1]), std::min(px[2], px[3])) + orgX,
                        std::max(std::max(px[0], px[1]), std::max(px[2], px[3])) + orgX,
                        std::min(std::min(py[0], py[1]), std::min(py[2], py[3])) + orgY,
                        std::max(std::max(py[0], py[1]), std::max(py[2], py[3])) + orgY);
        float sideE = 0.0f, cornerE = 0.0f;  // cornerE: what a corner element moves (hud_position)
        bool sides = false, fill = false;
        // A gauge's quad is no backdrop: a health bar's can be as wide as the 4:3 frame.
        const bool sided = ::kernel::GsVramBackend::gaugeSide(hudKey) != 0;
        if (viewId == 0 && gsv.presentOwn && gsv.wideFrame()) {
            sideE = gsv.frame43X() * fbW / gsv.frame43W();
            cornerE = gsv.hudCornerShift() * fbW / gsv.frame43W();
            const float x0 = std::min(std::min(px[0], px[1]), std::min(px[2], px[3]));
            const float x1 = std::max(std::max(px[0], px[1]), std::max(px[2], px[3]));
            if (x1 - x0 < fbW - 1.0f || sided) {
                if (autofitExempt == 0) {
                    group = hudGroup(::kernel::iosDlGetLayer());
                    groupIdx = group->rects.size();
                    group->gauges.push_back(hudKey);
                    group->rects.push_back({x0 + orgX, x1 + orgX,
                                            std::min(std::min(py[0], py[1]), std::min(py[2], py[3])) + orgY,
                                            std::max(std::max(py[0], py[1]), std::max(py[2], py[3])) + orgY});
                    if (bgfx::isValid(tex) && !sided && px[0] == px[3] && px[1] == px[2] && py[0] == py[1] &&
                        py[2] == py[3]) {
                        tile = tileGroup(::kernel::iosDlGetLayer(), tex.idx);
                        tileRect = {x0 + orgX, x1 + orgX, std::min(py[0], py[2]) + orgY, std::max(py[0], py[2]) + orgY};
                        tile->rects.push_back(tileRect);
                    }
                }
            } else if (!bgfx::isValid(tex)) {
                const float c = (x0 + x1) * 0.5f, s = (fbW + 2.0f * sideE) / fbW;
                for (int i = 0; i < 4; i++)
                    px[i] = c + (px[i] - c) * s;
                sides = true;
            } else {
                fill = true;
                hudGroup(::kernel::iosDlGetLayer())->image = true;
            }
        } else if (viewId == 0 && gsv.presentOwn && gsv.cropX() > 0.0f) {
            // coop split: the corner elements move in from the display's hidden sides (cropX).
            sideE = cornerE = gsv.hudSideExtra() * fbW / gsv.frame43W();
            const float x0 = std::min(std::min(px[0], px[1]), std::min(px[2], px[3]));
            const float x1 = std::max(std::max(px[0], px[1]), std::max(px[2], px[3]));
            if ((x1 - x0 < fbW - 1.0f || sided) && autofitExempt == 0) {
                group = hudGroup(::kernel::iosDlGetLayer());
                groupIdx = group->rects.size();
                group->gauges.push_back(hudKey);
                group->rects.push_back({x0 + orgX, x1 + orgX,
                                        std::min(std::min(py[0], py[1]), std::min(py[2], py[3])) + orgY,
                                        std::max(std::max(py[0], py[1]), std::max(py[2], py[3])) + orgY});
            }
        }

        // Auto fit: a textured quad spanning the
        // display fills the window's sides with its own plane, as far as the quad reaches unless its
        // texture repeats across. A CLAMP texture stretched past kPaperStretch display pixels per texel
        // (the load screen's 64x64 paper) is instead repeated over the whole of each side at
        // kPaperScale pixels per texel, a tile edge at each 4:3 frame edge and at the frame's top.
        // fillQuad: left side, right side.
        std::array<render::Vertex, 12> fillQuad{};
        int fillN = 0;
        std::array<render::Vertex, 12> flatQuad{};  // the game-over background's black past its own edge
        int flatN = 0;
        uint32_t fillSampler = samplerFlags;
        if (fill) {
            // A quad that shows part of its texture along an axis (a cell of an atlas: the controller alert's screen
            // dim, 15x8 texels of controller_alert_uk) keeps its plane on that cell's own texels along it, and is
            // neither a repeating texture continued across the sides nor paper: either would show the whole atlas.
            const bool repeatU = gsClamp != kNoGsClamp && (gsClamp & 3) == 0;
            const float cellU0 = std::min(u0, u1), cellU1 = std::max(u0, u1);
            const float cellV0 = std::min(v0, v1), cellV1 = std::max(v0, v1);
            const bool partU = atlasW > 0.0f && cellU1 - cellU0 < 1.0f - 2.0f / atlasW;
            const bool partV = atlasH > 0.0f && cellV1 - cellV0 < 1.0f - 2.0f / atlasH;
            const bool tilesU = repeatU && !partU;
            const float ex1 = px[1] - px[0], ey1 = py[1] - py[0], ex2 = px[2] - px[0], ey2 = py[2] - py[0];
            const float det = ex1 * ey2 - ex2 * ey1;
            if (std::fabs(det) > 1e-6f) {
                // Corners 0, 1, 2 hold (u0, v0), (u1, v0), (u1, v1).
                const float dux = (u1 - u0) * (ey2 - ey1) / det, duy = (u1 - u0) * (ex1 - ex2) / det;
                const float dvx = -(v1 - v0) * ey1 / det, dvy = (v1 - v0) * ex1 / det;
                const float x0 = std::min(std::min(px[0], px[1]), std::min(px[2], px[3]));
                const float x1 = std::max(std::max(px[0], px[1]), std::max(px[2], px[3]));
                const float y0 = std::min(std::min(py[0], py[1]), std::min(py[2], py[3]));
                const float y1 = std::max(std::max(py[0], py[1]), std::max(py[2], py[3]));
                const bool paper = gsClamp != kNoGsClamp && (gsClamp & 3) != 0 && ((gsClamp >> 2) & 3) != 0 && !partU &&
                                   !partV && duy == 0.0f && dvx == 0.0f && atlasW > 0.0f && atlasH > 0.0f &&
                                   std::fabs(dux) * atlasW * kPaperStretch <= 1.0f &&
                                   std::fabs(dvy) * atlasH * kPaperStretch <= 1.0f;
                if (paper)
                    fillSampler = gsSamplerFlags(static_cast<uint32_t>(spr.texture), gsClamp & ~0xFull);
                // A backdrop: a CLAMP image over the whole display that runs past both 4:3 edges. CHOICE: it
                // reaches the window edges, its edge texels clamped, instead of leaving a band of the unblended
                // scene between its edge and the window's. The game-over background (GO_BG_sizeaffect, a
                // game_over_bg_* texture) stops at its own edge instead, and black fills on to the window edge
                // (user choice); its alpha and blend are the image's, so it fades with it.
                const bool backdrop = x0 + orgX < 0.0f && x1 + orgX > fbW && y0 + orgY <= 0.0f && y1 + orgY >= fbH;
                const bool gameOver =
                    backdrop && !tilesU && !paper && gameOverImage(static_cast<uint32_t>(spr.texture));
                const bool toEdge = tilesU || paper || (backdrop && !gameOver);
                // Half a texel in from the cell's edges, so filtering reads none of the next cell.
                auto inCell = [](float t, float lo, float hi, float texels) {
                    const float h = 0.5f / texels;
                    return hi - lo > 2.0f * h ? std::clamp(t, lo + h, hi - h) : (lo + hi) * 0.5f;
                };
                if (gameOver) {
                    // colorProgram takes the vertex alpha as it is; fs_textured doubles it (GS 0x80 = 1.0), so
                    // the black is drawn at the strength of the image's full texels, which its edges are.
                    const uint32_t black = std::min(2u * (abgr >> 24), 255u) << 24;
                    const float flat[2][2] = {{-sideE - orgX, x0}, {x1, fbW + sideE - orgX}};
                    for (int s = 0; s < 2; ++s) {
                        if (flat[s][1] <= flat[s][0])
                            continue;
                        const float cx[6] = {flat[s][0], flat[s][1], flat[s][1], flat[s][0], flat[s][1], flat[s][0]};
                        const float cy[6] = {y0, y0, y1, y0, y1, y1};
                        for (int i = 0; i < 6; ++i) {
                            render::Vertex o = vertex(cx[i], cy[i], 0.0f, 0.0f);
                            o.color = black;
                            flatQuad[static_cast<size_t>(flatN++)] = o;
                        }
                    }
                }
                const float span[2][2] = {{toEdge ? -sideE - orgX : std::max(-sideE - orgX, x0), -orgX},
                                          {fbW - orgX, toEdge ? fbW + sideE - orgX : std::min(fbW + sideE - orgX, x1)}};
                for (int s = 0; s < 2; ++s) {
                    const float* sp = span[s];
                    if (sp[1] <= sp[0])
                        continue;
                    const float cx[6] = {sp[0], sp[1], sp[1], sp[0], sp[1], sp[0]};
                    const float cy[6] = {y0, y0, y1, y0, y1, y1};
                    const float edge = s == 0 ? -orgX : fbW - orgX;
                    for (int i = 0; i < 6; ++i) {
                        float u = u0 + dux * (cx[i] - px[0]) + duy * (cy[i] - py[0]);
                        float v = v0 + dvx * (cx[i] - px[0]) + dvy * (cy[i] - py[0]);
                        if (partU)
                            u = inCell(u, cellU0, cellU1, atlasW);
                        if (partV && !tilesU)
                            v = inCell(v, cellV0, cellV1, atlasH);
                        fillQuad[static_cast<size_t>(fillN++)] =
                            paper ? vertex(cx[i], cy[i], (cx[i] - edge) / (kPaperScale * atlasW),
                                           (cy[i] + orgY) / (kPaperScale * atlasH))
                                  : vertex(cx[i], cy[i], u, v);
                    }
                }
            }
        }

        setVert(0, px[0], py[0], u0, v0);
        setVert(1, px[1], py[1], u1, v0);
        setVert(2, px[2], py[2], u1, v1);
        setVert(3, px[0], py[0], u0, v0);
        setVert(4, px[2], py[2], u1, v1);
        setVert(5, px[3], py[3], u0, v1);

        // Font-drawn menu text: the cell's texture and quad are replaced at submit.
        std::shared_ptr<textmenu::CellSwap> textSwap;
        if (bgfx::isValid(tex) && !spr.isSTMode())
            textSwap = textmenu::cellSwap(spr, px, py, vw / fbW / winW * 2.0f,
                                          (vx + orgX * vw / fbW) / winW * 2.0f - 1.0f, -vh / fbH / winH * 2.0f,
                                          1.0f - (vy + orgY * vh / fbH) / winH * 2.0f, vw / fbW, vh / fbH);

        uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | mapSpriteBlend(spr);
        // ADD / REVSUB with GS alpha above 0x80: fs_textured writes Cs x As and the blend takes factor ONE.
        bool amp = false;
        if (bgfx::isValid(tex) &&
            (spr.blendMode() == ::manager::kSpriteBlendAdd || spr.blendMode() == ::manager::kSpriteBlendSubtract)) {
            amp = ntohalf::isHalf(tex);
            for (const render::Vertex& v : quad)
                amp = amp || (v.color >> 24) > 0x80u;
            if (amp)
                state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                        ntohalf::ampBlend(spr.blendMode() == ::manager::kSpriteBlendSubtract);
        }
        const uint16_t sx = static_cast<uint16_t>(vx), sy = static_cast<uint16_t>(vy);
        const uint16_t sw = static_cast<uint16_t>(vw), sh = static_cast<uint16_t>(vh);
        const uint16_t fullW = static_cast<uint16_t>(winW);
        const float ndcPerPx = vw / fbW / winW * 2.0f;
        // hud_size: a display pixel's NDC, as vertex() maps it: x0, per x, y0, per y.
        const std::array<float, 4> hudNdc = {vx / winW * 2.0f - 1.0f, ndcPerPx, 1.0f - vy / winH * 2.0f,
                                             -vh / fbH / winH * 2.0f};
        // Display pixels to the target's: a view of its own draws over the window, where the display is presented at
        // another place and size (GsVramBackend::overlayRect), and a scissor is in the target's pixels.
        uint16_t ox = 0, oy = 0, ow = fullW, oh = static_cast<uint16_t>(winH);
        if (viewId != 0)
            gsv.overlayRect(ox, oy, ow, oh);
        auto scissor = [ox, oy, kx = ow / winW, ky = oh / winH](int x0, int y0, int x1, int y1) {
            const long l = std::lround(x0 * kx), t = std::lround(y0 * ky);
            bgfx::setScissor(static_cast<uint16_t>(ox + l), static_cast<uint16_t>(oy + t),
                             static_cast<uint16_t>(std::lround(x1 * kx) - l),
                             static_cast<uint16_t>(std::lround(y1 * ky) - t));
        };
        // clip: the view holds the game camera, so the quad (already in clip space) takes the
        // path-1 clip-space programs instead of cancelling the camera with its inverse.
        // tileW: the width of the tile row the quad is in (0: none); the row repeats at that period
        // over the window's sides.
        auto submit = [this, quad0 = quad, state, tex0 = tex, sampler0 = samplerFlags, sx, sy, sw, sh, group, groupIdx,
                       sideE, cornerE, hudBox, withPlayerHud, playerAx, hudNdc, sides, fbW, fbH, fullW, ndcPerPx,
                       fillQuad, fillN, fillSampler, tileRect, flatQuad, flatN, textSwap, noteReplaced, amp,
                       reach = sideReach > 0, scissor](bgfx::ViewId view, bool clip, float tileW) {
            std::array<render::Vertex, 6> quad = quad0;
            bgfx::TextureHandle tex = tex0;
            uint32_t samplerFlags = sampler0;
            if (textSwap && !textSwap->apply(tex, quad, samplerFlags))
                return;
            if (noteReplaced && *noteReplaced)
                return;
            if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
                return;
            const float shift = group ? group->shift(groupIdx, fbW, fbH, cornerE) : 0.0f;
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
            std::memcpy(tvb.data, quad.data(), sizeof(quad));
            float hax = 0.0f, hay = 0.0f;
            if (hudBox && hudBox->anchor(fbW, fbH, hax, hay)) {
                if (withPlayerHud && (playerAx > 0.5f * fbW) == (hax > 0.5f * fbW))
                    hax = playerAx;
                const float k = ::kernel::getGsVramBackend().hudScale(*hudBox, hax);
                const float ax = hudNdc[0] + hax * hudNdc[1], ay = hudNdc[2] + hay * hudNdc[3];
                render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
                for (int i = 0; i < 6; ++i) {
                    v[i].x = ax + (v[i].x - ax) * k;
                    v[i].y = ay + (v[i].y - ay) * k;
                }
            }
            if (shift != 0.0f) {
                render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
                for (int i = 0; i < 6; ++i)
                    v[i].x += shift * ndcPerPx;
            }
            float mtx[16];
            bx::mtxIdentity(mtx);
            bgfx::setTransform(mtx);
            if (reach || sides || hudBox || shift != 0.0f || (group && group->image))
                scissor(0, sy, fullW, sy + sh);
            else
                scissor(sx, sy, sx + sw, sy + sh);
            bgfx::setVertexBuffer(0, &tvb);
            bgfx::setState(state);
            const auto& p1 = ::kernel::getGsPath1Backend();
            AOM_DBG_DRAW(view, state, 6);
            if (bgfx::isValid(tex)) {
                bgfx::setTexture(0, s_texColor, tex, samplerFlags);
                if (setDrawAmp)
                    setDrawAmp(amp);
                if (applyDrawFog)
                    applyDrawFog();
                bgfx::submit(view, clip ? p1.clipTexturedProgram : texturedProgram);
            } else {
                bgfx::submit(view, clip ? p1.clipColorProgram : colorProgram);
            }
            // One more textured draw of `vv` (n vertices) moved by `dx` display pixels, scissored to
            // host columns [x0, x1).
            auto again = [&](const render::Vertex* vv, uint32_t n, float dx, uint16_t x0, uint16_t x1,
                             uint32_t sampler) {
                if (n == 0 || x1 <= x0 || bgfx::getAvailTransientVertexBuffer(n, render::Vertex::layout) < n)
                    return;
                bgfx::allocTransientVertexBuffer(&tvb, n, render::Vertex::layout);
                std::memcpy(tvb.data, vv, n * sizeof(render::Vertex));
                render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
                for (uint32_t i = 0; i < n; ++i)
                    v[i].x += dx * ndcPerPx;
                bgfx::setTransform(mtx);
                scissor(x0, sy, x1, sy + sh);
                bgfx::setVertexBuffer(0, &tvb);
                bgfx::setState(state);
                bgfx::setTexture(0, s_texColor, tex, sampler);
                if (setDrawAmp)
                    setDrawAmp(amp);
                if (applyDrawFog)
                    applyDrawFog();
                AOM_DBG_DRAW(view, state, n);
                bgfx::submit(view, clip ? p1.clipTexturedProgram : texturedProgram);
            };
            const uint16_t right = static_cast<uint16_t>(sx + sw);
            if (flatN > 0 &&
                bgfx::getAvailTransientVertexBuffer(static_cast<uint32_t>(flatN), render::Vertex::layout) >=
                    static_cast<uint32_t>(flatN)) {
                bgfx::allocTransientVertexBuffer(&tvb, static_cast<uint32_t>(flatN), render::Vertex::layout);
                std::memcpy(tvb.data, flatQuad.data(), static_cast<size_t>(flatN) * sizeof(render::Vertex));
                bgfx::setTransform(mtx);
                scissor(0, sy, fullW, sy + sh);
                bgfx::setVertexBuffer(0, &tvb);
                bgfx::setState(state);
                AOM_DBG_DRAW(view, state, static_cast<uint32_t>(flatN));
                bgfx::submit(view, clip ? p1.clipColorProgram : colorProgram);
            }
            again(fillQuad.data(), static_cast<uint32_t>(fillN), 0.0f, 0, sx, fillSampler);
            again(fillQuad.data(), static_cast<uint32_t>(fillN), 0.0f, right, fullW, fillSampler);
            if (tileW > 0.0f) {
                for (float d = tileW; tileRect[1] - d > -sideE; d += tileW)
                    again(quad.data(), 6, -d, 0, sx, samplerFlags);
                for (float d = tileW; tileRect[0] + d < fbW + sideE; d += tileW)
                    again(quad.data(), 6, d, right, fullW, samplerFlags);
            }
        };
        if (viewId == 0) {
            // This quad is the primitive the caller is also writing into its open GS packet.
            // Drawn into the frame buffer the GS holds at the packet's place in layer order.
            // A tile's row is known once its layer's quads all are, when the layer replays.
            ::kernel::getGsPath1Backend().queueHostDraw([submit, tile, tileRect, fbW]() {
                const bgfx::ViewId v = ::kernel::getGsVramBackend().modelView();
                if (v != ::kernel::GsVramBackend::kNoView)
                    submit(v, true, tile ? tile->rowWidth(tileRect, fbW) : 0.0f);
            });
        } else {
            if (markHostPacket)
                ::kernel::getGsPath1Backend().queueHostDraw([] {});
            submit(viewId, false, 0.0f);
            if (recordTo != nullptr)
                recordTo->push_back([submit, view = viewId] { submit(view, false, 0.0f); });
        }
    }

private:
    // A texture object whose name (as texSearchMopByName reads it, 0x4022CD88) starts game_over_bg_:
    // the game-over screen's backgrounds (default and one per colossus).
    static bool gameOverImage(uint32_t texObj) {
        namespace pm = ::kernel::ps2mem;
        const uint32_t name = spriteremaster::ntoNameAddr(texObj);
        if (name == 0)
            return false;
        static const char kPrefix[] = "game_over_bg_";
        return pm::isMapped(name, sizeof(kPrefix) - 1) &&
               std::memcmp(pm::ps2ptr<const char>(name), kPrefix, sizeof(kPrefix) - 1) == 0;
    }

    // TEX1 as retail texTransResolve builds it from the texture's NTO2 header (0x4022B2C8..B2FC):
    // MMAG +0x74, MMIN +0x78, K = cvt.w.s(+0x90), scaled by texLodScale only when the texture record
    // *(h+0x0C) has +0x20 == 1. A sprite's RGBAQ carries Q = 1.0, so LOD = K: MMAG when K <= 0, MMIN's
    // filter above it.
    static uint32_t gsSamplerFlags(uint32_t texObj, uint64_t clamp) {
        uint64_t tex1 = 0;
        if (texObj >= 0x100000u && ::kernel::ps2mem::isMapped(texObj + 0x20u, 4)) {
            const uint32_t h = ::kernel::ps2mem::ps2ptr<const ::manager::TexObject>(texObj)->ntoHeader;
            if (h >= 0x100000u && ::kernel::ps2mem::isMapped(h + 0x74u, 0x24)) {
                const ::manager::NtoHeader* const nh = ::kernel::ps2mem::ps2ptr<const ::manager::NtoHeader>(h);
                const float lodK = static_cast<float>(nh->lodK);
                const uint32_t rec = ::kernel::ps2mem::isMapped(h + 0x0Cu, 4) ? nh->clutRecord : 0u;
                const bool scaled = ::kernel::ps2mem::isMapped(rec + 0x20u, 4) &&
                                    ::kernel::ps2mem::ps2ptr<const ::manager::TexClutRecord>(rec)->scaleLod == 1;
                const int32_t k =
                    scaled ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(lodK, texLodScale)) : ::vu0::ps2_cvt_w_s(lodK);
                const int32_t k12 = static_cast<int32_t>(static_cast<uint32_t>(k) << 20) >> 20;
                const uint32_t mmag = static_cast<uint32_t>(nh->mmag) & 1;
                const uint32_t mmin = static_cast<uint32_t>(nh->mmin) & 7;
                const bool linear = k12 > 0 ? (mmin == 1 || mmin == 4 || mmin == 5) : mmag != 0;
                tex1 = linear ? 0x20 : 0;
            }
        }
        return ::kernel::GsVramBackend::samplerFlags(tex1, clamp);
    }

    uint64_t mapSpriteBlend(const Sprite& spr) const {
        switch (spr.blendMode()) {
        case ::manager::kSpriteBlendAlpha:
            return BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
        case ::manager::kSpriteBlendAdd:
            return BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE);
        case ::manager::kSpriteBlendSubtract:
            return BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE) |
                   BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB);
        case ::manager::kSpriteBlendDestAlpha:
        case ::manager::kSpriteBlendDestAlpha5:
        case ::manager::kSpriteBlendDestAlpha6:
            return BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_DST_ALPHA, BGFX_STATE_BLEND_INV_DST_ALPHA);
        default:
            // Mode 0 and the out-of-range arm both fall to `daddu s4,zero,zero`, which clears
            // PRIM bit 6 (ABE) instead of programming ALPHA_1: the quad writes opaque.
            return 0;
        }
    }
};

// Global sprite backend instance
inline SpriteBackend& getSpriteBackend() {
    static SpriteBackend instance;
    return instance;
}

}  // namespace manager
