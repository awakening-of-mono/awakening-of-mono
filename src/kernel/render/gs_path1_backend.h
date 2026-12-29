#pragma once

#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../debug/debug_hooks_backend.h"
#include "gif_interp_backend.h"
#include "gs_vram_backend.h"
#include "photo_image_backend.h"
#include "../platform/settings_backend.h"
#include "render_backend.h"
#include "dl_backend.h"
#include "gs_reglist_struct.h"
#include "../memory/ps2_memory.h"

// Font-drawn captions (link/bridges/draw_dispatch.h): the texture handle index to draw a caption
// strip of texObj's page row with, hostW x hostH host pixels; *ink scales the vertex colour.
// plateW x plateH > 0: the strip's art has a plate of that many texels, hostW x hostH is the plate,
// and the text is set inside it. bgfx::kInvalidHandle: draw the original strip.
extern "C" uint16_t aom_captionTextHost(int32_t texObj, int32_t row, float hostW, float hostH, float maxW, float maxH,
                                        int32_t plateW, int32_t plateH, float* ink, float* drawW, float* drawH);
// The strips the game's live caption tables show next (same file), each as aom_captionTextHost draws it: the first
// rasters not made yet are started. size gives a strip's host size by its yOffset.
struct CaptionStripSize {
    float hostW, hostH, maxW, maxH;
};
extern "C" void aom_captionsAheadHost(bool (*size)(void* self, int32_t yOffset, CaptionStripSize* out), void* self);
// Font-drawn staff roll (same file): the texture handle index for the staff-roll line `drawn`, whose
// glyphs span gx0..gx1 from top gy (frame-buffer pixels, cells `cell` pixels), at `scale` host pixels
// per frame-buffer pixel; box = x, y, w, h of the quad in frame-buffer pixels. bgfx::kInvalidHandle:
// draw the glyphs.
// Photo mode's HUD (link/bridges/photo_view.h): whether the running thread draws a gauge or a caption.
extern "C" bool aom_photoHudSourceNow();
extern "C" uint16_t aom_staffRollTextHost(int32_t texObj, const char* drawn, float gx0, float gx1, float gy, float cell,
                                          float scale, float* box);
// Whether texObj is the staff roll's glyph atlas.
extern "C" bool aom_staffRollAtlasHost(int32_t texObj);

namespace kernel {

struct GsPath1Backend;
inline GsPath1Backend& getGsPath1Backend();

struct GsPath1Backend {
    gsp1::Interp interp;
    gslm::LocalMemory localMemory;
    std::vector<gsp1::Batch> batches;
    // Caption strips: each texTransRequest packet's chain target and texture object, and the
    // texture object and TEX0_1 the last such packet kicked left.
    std::unordered_map<uint32_t, int32_t> texTransTarget;
    uint32_t lastChainTarget = 0;
    int32_t kickedTexObj = 0;
    uint64_t kickedTex0 = 0;
    // Host textures of uploaded GS textures, by decode key; dropped when unused for a while.
    struct UploadTex {
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        uint32_t lastFrame = 0;
    };
    std::unordered_map<uint64_t, UploadTex> uploadTex;
    uint32_t frameNo = 0;
    std::unordered_set<uint32_t> hostDrawn;
    std::unordered_map<uint32_t, std::vector<std::function<void()>>> pendingHost;
    std::function<void(int32_t, std::function<void()>)> sink;  // GsMeshBackend::queueLayered
    std::vector<render::Vertex> submitVerts;
    // Everything one submitBatch draw sets besides its vertices (all bytes compared: built zeroed).
    struct DrawKey {
        uint16_t view, program, tex0, tex1;
        uint32_t tex0Flags, tex1Flags;
        uint64_t state;
        uint32_t rgba;
        uint16_t scissor[4];
        uint8_t haveScissor, haze, pad[2];
        float u[6][4];  // u_gsTex .. u_gsGrid; a haze plane: u_hazeRamp, u_hazeProj, u_hazeNdc
    };
    static_assert(sizeof(DrawKey) == 136, "DrawKey has no padding");
    // AOM_DRAW_MERGE=0: each submitBatch draw is its own submit. Otherwise consecutive kick draws with the same
    // DrawKey are one submit of their vertices in order (a Sequential view runs its draws in submit order). The
    // open draw is submitted before anything else in a kick draws, and at the kick's end; in the layered replay
    // (layeredOpen) it stays open into the next queued kick, and GsMeshBackend::submitDraw submits it before any
    // other draw.
    struct OpenDraw {
        bool open = false;
        DrawKey key;
        std::vector<render::Vertex> v;
        std::vector<uint32_t> parts;  // each draw's vertex count, for a transient buffer too small for the whole
    } openDraw;
    int kickDepth = 0;
    bool layeredOpen = false;  // GsMeshBackend::submitLayered's draw loop is running
    bool queuingKick = false;  // chain() is handing a kick to the sink
    static bool mergeDraws() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_DRAW_MERGE");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // vs_gsclip / vs_gsclip_tex: primitives already in the target's clip space bypass the view's
    // camera. Cancelling it with its inverse moved them by up to a few pixels as the camera moved.
    bgfx::ProgramHandle clipColorProgram = BGFX_INVALID_HANDLE;  // fs_color: view-0 sprites
    bgfx::ProgramHandle clipTexProgram = BGFX_INVALID_HANDLE;    // fs_gstex: every path-1 primitive
    // fs_gstex reading the destination from the bound target (OpenGL ES framebuffer fetch), when the device has it.
    bgfx::ProgramHandle clipTexFetchProgram = BGFX_INVALID_HANDLE;
    // fs_gstex_plain: a primitive that reads no destination (AOM_GSTEX_PLAIN=0: fs_gstex for every primitive).
    bgfx::ProgramHandle clipTexPlainProgram = BGFX_INVALID_HANDLE;
    // fs_gstex_plain without the GS-grid filter and the alpha test (render::createGsPlainLeanProgram): [0]
    // fs_gstex_plain_tex for a textured primitive, [1] fs_gstex_plain_col for an untextured one.
    bgfx::ProgramHandle plainLeanProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    // AOM_GSTEX_PLAIN_LEAN=0: every such primitive with fs_gstex_plain. The variants are made either way, so the
    // programs made after them keep their handles (bgfx sorts a view that is not sequential by program).
    static bool plainLean() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_GSTEX_PLAIN_LEAN");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // The destination readers' variants (render::createGsReadProgram): [0] fs_gstex_rdate, [1] fs_gstex_rblend;
    // readProgram reads a copy of the target, readFetchProgram the bound target.
    bgfx::ProgramHandle readProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    bgfx::ProgramHandle readFetchProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    // AOM_GSTEX_READERS=0: every destination reader with fs_gstex. The variants are made either way, so the programs
    // made after them keep their handles (bgfx sorts a view that is not sequential by program).
    static bool readVariants() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_GSTEX_READERS");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // AOM_GSTEX_ADD_HI=0: a display draw of Cs * As + Cd whose As can pass 0x80 reads its target (submit).
    static bool addHiNoRead() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_GSTEX_ADD_HI");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    bgfx::ProgramHandle clipTexturedProgram = BGFX_INVALID_HANDLE;  // fs_textured: view-0 sprites
    bgfx::UniformHandle s_texColor = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_dstColor = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsTex = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsPrim = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsTest = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsBlend = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsFix = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsGrid = BGFX_INVALID_HANDLE;
    float view0[16] = {}, proj0[16] = {};
    bool haveView0 = false;
    // FRAME_1 the root display context leaves on the GS: the buffer the screen is drawn into.
    // Primitives drawn into any other buffer go to that region of GsVramBackend.
    uint64_t displayFrame = 0, displayScissor = 0;
    bool haveDisplayFrame = false;

    // Census (AOM_DIAG_GSPATH1).
    struct LayerStat {
        uint32_t chains = 0, kicks = 0, drawn = 0, textured = 0, vu = 0;
    };
    std::unordered_map<int32_t, LayerStat> stats;
    std::unordered_map<uint32_t, uint32_t> primSeen;   // (attr|type) -> kicks
    std::unordered_map<uint64_t, uint32_t> frameSeen;  // FRAME register -> batches
    uint32_t frames = 0, skippedTextured = 0, skippedFrame = 0, skippedHost = 0, skippedDepth = 0, skippedDst = 0;
    uint32_t hostQueued = 0, hostUnchained = 0;

    void init() {
        interp.lm = &localMemory;
        localMemory.clock = &getGsVramBackend().writeClock;
        interp.readable = [](uint32_t a, uint32_t n) { return ps2mem::isMapped(a, n); };
        // A TEX0 reads what last wrote its pages: a render target (drawn on the host, or kicked
        // earlier in the chain being interpreted), or a transfer made after it.
        interp.wantsUpload = [](uint64_t tex0, uint64_t drawnAt) {
            const GsVramBackend& v = getGsVramBackend();
            if (!v.active)
                return false;
            uint64_t drawn = 0;
            if (!bgfx::isValid(v.textureFor(tex0, &drawn).handle) && drawnAt == 0)
                return true;
            return getGsPath1Backend().localMemory.lastWrite(tex0) > std::max(drawn, drawnAt);
        };
        g_gsPath1ChainHook = [](uint32_t target, int32_t layer) {
            getGsPath1Backend().chain(ps2mem::fromMasked(target), layer);
        };
        ::render::g_gsFrameCopyHook = [](uint64_t frame, uint64_t scissor) {
            getGsVramBackend().requestFrameCopy(frame, scissor);
        };
    }

    // The game's clip matrix (ctx+0x1E0, calculate_clip_matrix) as the host projection. Its clip z
    // runs -w..w and VU1 cuts at -w (view depth 0.05); a renderer with 0..1 depth cuts at z = 0,
    // view depth 0.1, so it takes z' = (z + w) / 2.
    static void hostProjOfClip(const float* clip, float out[16]) {
        std::memcpy(out, clip, 16 * sizeof(float));
        if (bgfx::getCaps()->homogeneousDepth)
            return;
        for (int r = 0; r < 4; ++r)
            out[r * 4 + 2] = 0.5f * (clip[r * 4 + 2] + clip[r * 4 + 3]);
    }

    void setView0(const float* view, const float* proj) {
        for (int i = 0; i < 16; ++i) {
            view0[i] = view[i];
            proj0[i] = proj[i];
        }
        haveView0 = true;
        flareBlend.on = false;
        getGsVramBackend().setCamera(view, proj);
    }

    // frame_interpolation: solarFlareSunFlare draws its
    // haloes as rings around the sun's projection through the tick's camera (ctx+0x660). When view 0 holds a
    // blended camera (runtime::applyBlendedCamera, after setView0), the haloes move by that projection's
    // change; the rest of the flare (the ladders and the history) stays the tick's.
    struct FlareBlend {
        bool on = false, ready = false, shift = false;
        float view[16] = {}, proj[16] = {};
        float dx = 0.0f, dy = 0.0f;
        uint32_t halos = 0, moved = 0;  // AOM_DIAG_CAMINTERP
    } flareBlend;
    void blendFlareFrom(const float* tickView, const float* tickProj) {
        static const bool s_off = std::getenv("AOM_INTERP_NO_FLARE") != nullptr;
        if (s_off)
            return;
        std::memcpy(flareBlend.view, tickView, sizeof(flareBlend.view));
        std::memcpy(flareBlend.proj, tickProj, sizeof(flareBlend.proj));
        flareBlend.on = true;
        flareBlend.ready = false;
    }
    // A halo: an untextured triangle batch (the fan) with TEST_1 0x51001 into the display-wide record at
    // getFrameBufferSizeFBP. solarFlareBloomLadder draws only sprites there.
    static bool flareHalo(const GsVramBackend& vram, const gsp1::Batch& b) {
        return b.topo == gsp1::P_TRI && (b.prim & gsp1::PRIM_TME) == 0 && (b.test & 0x7FFFFull) == 0x51001ull &&
               static_cast<uint32_t>(b.frame & gsp1::FRAME_FBP_MASK) == vram.blurWorkFbp &&
               static_cast<float>(((b.frame >> gsp1::FRAME_FBW_SHIFT) & gsp1::FRAME_FBW_MASK) * 64) == vram.displayW();
    }
    // The sun point solarFlareSunFlare projects (the light direction at 40000, z made unit) in GS screen
    // pixels through view `v` and host projection `p` and the live context's screen matrix (ctx+0x460).
    static bool sunOnScreen(const float* v, const float* p, float out[2]) {
        const uint32_t ctx =
            *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(cell::manager::cameraContextArray));
        if (ctx < 0x10000u)
            return false;
        const float* scr = reinterpret_cast<const float*>(static_cast<uintptr_t>(ctx + 0x460u));
        const float* d = reinterpret_cast<const float*>(static_cast<uintptr_t>(cell::manager::shadowLightDir));
        const float z2 = 1.0f - d[0] * d[0] - d[1] * d[1];
        const float pt[4] = {d[0] * 40000.0f, d[1] * 40000.0f, std::sqrt(std::max(z2, 0.0f)) * 40000.0f, d[3]};
        float clip[16];
        std::memcpy(clip, p, sizeof(clip));
        if (!bgfx::getCaps()->homogeneousDepth)
            for (int r = 0; r < 4; ++r)
                clip[r * 4 + 2] = 2.0f * p[r * 4 + 2] - p[r * 4 + 3];
        float c[4], k[4], s[4];
        for (int j = 0; j < 4; ++j)
            c[j] = pt[0] * v[j] + pt[1] * v[4 + j] + pt[2] * v[8 + j] + pt[3] * v[12 + j];
        for (int j = 0; j < 4; ++j)
            k[j] = c[0] * clip[j] + c[1] * clip[4 + j] + c[2] * clip[8 + j] + c[3] * clip[12 + j];
        for (int j = 0; j < 4; ++j)
            s[j] = k[0] * scr[j] + k[1] * scr[4 + j] + k[2] * scr[8 + j] + k[3] * scr[12 + j];
        if (!(s[3] > 0.0f) || !(k[3] > 0.0f))
            return false;
        out[0] = s[0] / s[3];
        out[1] = s[1] / s[3];
        return std::isfinite(out[0]) && std::isfinite(out[1]);
    }
    // The haloes' move for this draw, worked out at the first halo the draw meets (inside the replay window,
    // so a P2 tick reads P2's context). False with nothing to move.
    bool flareShift(float& dx, float& dy) {
        FlareBlend& f = flareBlend;
        if (!f.ready) {
            f.ready = true;
            float st[2], sb[2];
            f.shift = sunOnScreen(f.view, f.proj, st) && sunOnScreen(view0, proj0, sb);
            f.dx = f.shift ? sb[0] - st[0] : 0.0f;
            f.dy = f.shift ? sb[1] - st[1] : 0.0f;
            f.shift = f.shift && (f.dx != 0.0f || f.dy != 0.0f);
        }
        dx = f.dx;
        dy = f.dy;
        return f.shift;
    }

    void setClipPrograms(bgfx::ProgramHandle color, bgfx::ProgramHandle tex, bgfx::ProgramHandle textured) {
        clipColorProgram = color;
        clipTexProgram = tex;
        clipTexturedProgram = textured;
        s_texColor = bgfx::createUniform("s_texColor", bgfx::UniformType::Sampler);
        s_dstColor = bgfx::createUniform("s_dstColor", bgfx::UniformType::Sampler);
        u_gsTex = bgfx::createUniform("u_gsTex", bgfx::UniformType::Vec4);
        u_gsPrim = bgfx::createUniform("u_gsPrim", bgfx::UniformType::Vec4);
        u_gsTest = bgfx::createUniform("u_gsTest", bgfx::UniformType::Vec4);
        u_gsBlend = bgfx::createUniform("u_gsBlend", bgfx::UniformType::Vec4);
        u_gsFix = bgfx::createUniform("u_gsFix", bgfx::UniformType::Vec4);
        u_gsGrid = bgfx::createUniform("u_gsGrid", bgfx::UniformType::Vec4);
        getGsVramBackend().copyDraw = [](bgfx::ViewId v, bgfx::TextureHandle src, float u0, float u1) {
            return getGsPath1Backend().drawTargetCopy(v, src, u0, u1);
        };
        getGsVramBackend().depthBack = [](bgfx::ViewId v, bgfx::TextureHandle src) {
            getGsPath1Backend().drawDepthBack(v, src);
        };
        getGsVramBackend().regionDepth = [](bgfx::ViewId v, int ri) {
            GsVramBackend& vram = getGsVramBackend();
            const uint64_t zbuf = vram.reg[GsVramBackend::R_ZBUF_1], xyoff = vram.reg[GsVramBackend::R_XYOFFSET_1];
            getGsPath1Backend().prepareRegion(v, ri, zbuf, xyoff, 0);
            getGsPath1Backend().markZAhead(ri, zbuf, xyoff);
        };
    }

    // GsVramBackend::sharedZ: region `ri` was drawn with Z writes over its copy of the display's depth.
    void markZAhead(int ri, uint64_t zbuf, uint64_t xyoff) {
        GsVramBackend& vram = getGsVramBackend();
        GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        if (vram.sharedZ(ri, zbuf, xyoff) && r.depthClock == vram.displayClock && !r.depthFarMark)
            r.zAhead = true;
    }
    // ...and the display takes that depth back, in display view `v`.
    void drawDepthBack(bgfx::ViewId v, bgfx::TextureHandle src) {
        if (!bgfx::isValid(depthProgram) || !bgfx::isValid(src))
            return;
        render::Vertex q[6];
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        targetQuad(q, 0.0f, 0, 0.0f, flipV ? 1.0f : 0.0f, 1.0f, flipV ? 0.0f : 1.0f);
        setFarMark(getGsVramBackend(), false);
        drawQuad(v, q, BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_ALWAYS, BGFX_STENCIL_NONE, depthProgram, src);
    }

    // A target copied 1:1 into the view's frame buffer: a DECAL + TCC quad, so the colour and the
    // stored alpha (A / 128) pass through fs_gstex unchanged. [u0, u1]: the span of `src` copied.
    bool drawTargetCopy(bgfx::ViewId v, bgfx::TextureHandle src, float u0 = 0.0f, float u1 = 1.0f) {
        if (!bgfx::isValid(clipTexProgram) || bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return false;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* q = reinterpret_cast<render::Vertex*>(tvb.data);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        auto put = [&](int i, float x, float y) {
            q[i] = render::Vertex{};
            q[i].x = x * 2.0f - 1.0f;
            q[i].y = 1.0f - y * 2.0f;
            q[i].z = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
            q[i].u = u0 + x * (u1 - u0);
            q[i].v = flipV ? 1.0f - y : y;
            q[i].color = 0xFFFFFFFFu;
        };
        put(0, 0, 0);
        put(1, 1, 0);
        put(2, 1, 1);
        put(3, 0, 0);
        put(4, 1, 1);
        put(5, 0, 1);
        const float uTex[4] = {1.0f, 1.0f, 0.0f, 0.0f};
        const float uPrim[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        const float uTest[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(u_gsTex, uTex);
        bgfx::setUniform(u_gsPrim, uPrim);
        bgfx::setUniform(u_gsTest, uTest);
        bgfx::setUniform(u_gsBlend, zero);
        bgfx::setUniform(u_gsFix, zero);
        bgfx::setTexture(0, s_texColor, src, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        bgfx::setTexture(1, s_dstColor, getGsVramBackend().whiteTexture(), BGFX_SAMPLER_POINT);
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
        AOM_DBG_DRAW(v, 0, 6);
        bgfx::submit(v, clipTexProgram);
        return true;
    }

    // Host glue for a backend that draws a primitive the game also puts in the open packet
    // (DLS+0x00 while DLS+0x0C != 0). Outside a packet the draw takes the current DL layer.
    void queueHostDraw(std::function<void()> fn) {
        ++hostQueued;
        const uint32_t dls = gsRegListState();
        const GsReglist* const rec = dls ? ps2mem::ps2ptr<const GsReglist>(dls) : nullptr;
        const uint32_t cursor = rec ? rec->packetPtr : 0;
        const uint32_t base = rec ? rec->dmaTagAddr : 0;
        if (cursor != 0 && base != 0) {
            hostDrawn.insert(base);
            pendingHost[base].push_back(std::move(fn));
        } else if (sink) {
            if (aom_photoHudSourceNow())
                hudDraws.push_back({iosDlGetLayer(), fn, nullptr});
            sink(iosDlGetLayer(), std::move(fn));
        } else {
            fn();
        }
    }

    // The model transform that cancels view 0's camera, so clip-space vertices pass through.
    void clipPassThrough(float out[16]) const {
        if (!haveView0) {
            bx::mtxIdentity(out);
            return;
        }
        float vp[16];
        bx::mtxMul(vp, view0, proj0);
        bx::mtxInverse(out, vp);
    }

    // Where the display's 4:3 frame lies in the target a host draw goes to: the display
    // framebuffer's 4:3 frame when GsVramBackend owns it, else the centred 4:3 rectangle of the window.
    static bool displayRect(float& vx, float& vy, float& vw, float& vh, float& winW, float& winH) {
        const GsVramBackend& vram = getGsVramBackend();
        if (vram.active && vram.presentOwn && vram.dispW && vram.dispH) {
            vx = vram.frame43X();
            vy = 0;
            vw = vram.frame43W();
            winW = static_cast<float>(vram.dispW);
            vh = winH = static_cast<float>(vram.dispH);
            return true;
        }
        const bgfx::Stats* st = bgfx::getStats();
        winW = static_cast<float>(st->width);
        winH = static_cast<float>(st->height);
        if (winW <= 0 || winH <= 0)
            return false;
        if (winW / winH > 4.0f / 3.0f) {
            vh = winH;
            vw = winH * 4.0f / 3.0f;
            vx = (winW - vw) * 0.5f;
            vy = 0;
        } else {
            vw = winW;
            vh = winW * 3.0f / 4.0f;
            vx = 0;
            vy = (winH - vh) * 0.5f;
        }
        return true;
    }

    // texTransRequest chains its packet, then names its texture object (aom_texTransRequestHost).
    void noteTexTrans(int32_t texObj) {
        if (texTransTarget.size() > 4096)
            texTransTarget.clear();
        if (lastChainTarget != 0)
            texTransTarget[lastChainTarget] = texObj;
    }

    // The packet's place in the layer. Host draws the packet stands for go first, as the GS would
    // reach the primitives they replace.
    void chain(uint32_t target, int32_t layer) {
        lastChainTarget = target;
        const bool host = hostDrawn.count(target) != 0;
        // 0x40033134: the root DC cell iosResetDC writes and iosSetRootDC chains.
        const bool root = target == reinterpret_cast<const uint32_t&>(::rootDC());
        const bool capture = sink && aom_photoHudSourceNow();
        if (host) {
            auto it = pendingHost.find(target);
            if (it != pendingHost.end()) {
                for (auto& fn : it->second) {
                    if (sink) {
                        if (capture)
                            hudDraws.push_back({layer, fn, nullptr});
                        sink(layer, std::move(fn));
                    } else {
                        fn();
                    }
                }
                pendingHost.erase(it);
            }
        }
        const int hudKey = aom_hudElementNow();
        GsVramBackend& vram = getGsVramBackend();
        if (hudKey >= 0 && vram.hideHud)
            return;
        std::shared_ptr<GsVramBackend::HudBox> box = vram.hudBox(hudKey, frameNo);
        std::function<void()> run;
        if (box) {
            run = [this, target, layer, host, root, box]() {
                hudSizeBox = box;
                kick(target, layer, host, root);
                hudSizeBox.reset();
            };
        } else {
            // Without a box the closure fits std::function's own storage (24 bytes in libc++): no allocation.
            run = [this, target, layer, host, root]() {
                hudSizeBox.reset();
                kick(target, layer, host, root);
                hudSizeBox.reset();
            };
        }
        if (capture) {
            auto rec = std::make_shared<HudKick>();
            rec->layer = layer;
            rec->host = host;
            rec->root = root;
            rec->box = box;
            hudDraws.push_back({layer, nullptr, rec});
            run = [this, run, rec]() {
                hudOut = rec.get();
                run();
                hudOut = nullptr;
            };
        }
        if (sink) {
            queuingKick = true;
            sink(layer, std::move(run));
            queuingKick = false;
        } else {
            run();
        }
    }

    // Auto fit: PS2 pixels the 2D display draws of the packet being kicked move by (submit).
    float hudShift = 0.0f;
    // hud_size: the gauge box of the packet being kicked, and the scale and anchor (display pixels) its
    // 2D display draws take; hudSizeK 1 for none.
    std::shared_ptr<GsVramBackend::HudBox> hudSizeBox;
    float hudSizeK = 1.0f, hudSizeAx = 0.0f, hudSizeAy = 0.0f;

    // frame_interpolation: the GS state a
    // tick's layered replay starts from, put back before each replay of that tick; the caption
    // targets its kicks consumed stay in texTransKicked for those replays.
    struct TickRegs {
        uint64_t reg[0x64];
        float qReg;
        gsp1::Vertex cur;
        gsp1::Vertex queue[3];
        int qn;
        uint64_t displayFrame, displayScissor;
        bool haveDisplayFrame;
        float hudShift;
        int32_t kickedTexObj;
        uint64_t kickedTex0;
        std::unordered_map<uint32_t, uint64_t> drawnAt;
    };
    bool holdingTick = false, replayingTick = false;
    // AOM_DIAG_TICK_REPLAY: a replay's CPU time in its path-1 chains (interpretation) and their submits, ms.
    double profChain = 0.0, profSubmit = 0.0;
    uint32_t profKickMisses = 0;
    std::unordered_map<uint32_t, int32_t> texTransKicked;
    // The held tick's kicks in replay order: each one's batches, the GS registers its chain left and
    // the write clock (which its transfers and kicks advance) before and after it. Nothing a chain reads
    // changes while the tick is held, so a replay takes them instead of interpreting the chain again;
    // local memory and the interpreter's other state stay as the tick left them, as only chains read them.
    struct KickRecord {
        uint32_t target = 0;
        std::vector<gsp1::Batch> batches;
        uint64_t reg[0x64];
        bool wrote[0x64];
        uint64_t clockBefore = 0, clockAfter = 0;
    };
    std::vector<KickRecord> tickKicks;  // entries from tickKickCount on keep their storage for the next tick
    size_t tickKickCount = 0, replayKick = 0;

    // Photo mode's HUD: the draws the gauge and caption threads (aom_photoHudSourceNow) queued in the last tick, each
    // host draw as it was queued and each kick as the batches and GS registers it decoded, so a photo frame, which runs
    // no script thread, draws them again as they were (replayHud). Cleared at each tick's frameBegin.
    struct HudKick {
        KickRecord k;
        int32_t layer = 0;
        bool host = false, root = false, done = false;
        int32_t texObj = 0;
        uint64_t tex0 = 0;
        std::shared_ptr<GsVramBackend::HudBox> box;
    };
    struct HudDraw {
        int32_t layer;
        std::function<void()> fn;
        std::shared_ptr<HudKick> kick;
    };
    std::vector<HudDraw> hudDraws;
    HudKick* hudOut = nullptr;
    const HudKick* hudIn = nullptr;
    void replayHud() {
        if (!sink)
            return;
        for (const HudDraw& d : hudDraws) {
            if (d.fn) {
                sink(d.layer, d.fn);
            } else if (d.kick && d.kick->done) {
                std::shared_ptr<HudKick> k = d.kick;
                sink(d.layer, [this, k]() {
                    hudIn = k.get();
                    hudSizeBox = k->box;
                    kick(k->k.target, k->layer, k->host, k->root);
                    hudSizeBox.reset();
                    hudIn = nullptr;
                });
            }
        }
    }
    // A held tick's batch as submitBatch converted it to host vertices, with the values the conversion
    // read besides the batch (BatchKey). A replay whose values match submits the vertices again; the
    // rest of submitBatch (views, copies, region state, uniforms) still runs.
    static constexpr int kBatchKeyFloats = 14;
    struct BatchKey {
        float f[kBatchKeyFloats];
        uint32_t hazeZ;
        uint8_t useZ, hazeOn, extend, pad;
        GsVramBackend::DepthMap depth;
    };
    struct BatchVerts {
        BatchKey key;
        bool valid = false;
        bool dropped = false;  // the tick's frame was dropped: the first replay that draws fills it
        std::vector<render::Vertex> v;
        float all[4];
        // A destination reader: each primitive's first vertex (then the end) and host rectangle.
        std::vector<uint32_t> start;
        std::vector<std::array<float, 4>> rect;
    };
    std::vector<BatchVerts> batchVerts;
    size_t batchVertsCount = 0;
    // A frame whose draws bgfx drops (GsVramBackend::frameDropped) converts and submits no vertices: textures, views,
    // region state and clocks go on as in a drawn one. AOM_QUIET_KICKS=1 (measurement): it does.
    static bool dropsVertices() {
        static const bool s_submit = std::getenv("AOM_QUIET_KICKS") != nullptr;
        return getGsVramBackend().frameDropped && !s_submit;
    }
    // The batch's kept vertices: on a replay the tick's when `key` matches (hit), on the tick's pass a
    // new entry to fill; else nullptr. A batch the tick converts twice keeps its first conversion.
    BatchVerts* keptVerts(const gsp1::Batch& b, const BatchKey& key, bool& hit) {
        hit = false;
        if (!holdingTick || !cacheKicks())
            return nullptr;
        if (replayingTick) {
            if (b.hostSlot.v >= batchVertsCount)
                return nullptr;
            BatchVerts& e = batchVerts[b.hostSlot.v];
            hit = e.valid && std::memcmp(&e.key, &key, sizeof(key)) == 0;
            if (hit || !e.dropped || dropsVertices())
                return hit ? &e : nullptr;
            e.dropped = false;
            return emptyVerts(e, key);
        }
        if (b.hostSlot.v != ~0u)
            return nullptr;
        if (batchVertsCount == batchVerts.size())
            batchVerts.emplace_back();
        b.hostSlot.v = static_cast<uint32_t>(batchVertsCount);
        BatchVerts& e = batchVerts[batchVertsCount++];
        e.dropped = dropsVertices();
        return emptyVerts(e, key);
    }
    static BatchVerts* emptyVerts(BatchVerts& e, const BatchKey& key) {
        e.key = key;
        e.valid = false;
        e.v.clear();
        e.start.clear();
        e.rect.clear();
        return &e;
    }
    // coop_split_render = full: the other half's held kicks and batches, swapped in with its queue
    // (GsMeshBackend::useSlot), and its GS local memory: each half resolves and uploads its own textures, and a
    // half's kept kicks upload nothing when replayed, so one memory would hold the other half's last uploads. sharedKicked: the caption targets a kick of either half consumed this frame, for the
    // same packet kicked in the other half.
    struct KickSlot {
        std::vector<KickRecord> tickKicks;
        size_t tickKickCount = 0, replayKick = 0;
        std::vector<BatchVerts> batchVerts;
        size_t batchVertsCount = 0;
        std::unordered_map<uint32_t, int32_t> texTransKicked;
        gslm::LocalMemory localMemory;
    };
    KickSlot parkedKicks;
    bool twoHalves = false;  // set per frame by runtime::frameBegin
    std::unordered_map<uint32_t, int32_t> sharedKicked;
    void swapTickSlot() {
        std::swap(tickKicks, parkedKicks.tickKicks);
        std::swap(tickKickCount, parkedKicks.tickKickCount);
        std::swap(replayKick, parkedKicks.replayKick);
        std::swap(batchVerts, parkedKicks.batchVerts);
        std::swap(batchVertsCount, parkedKicks.batchVertsCount);
        std::swap(texTransKicked, parkedKicks.texTransKicked);
        std::swap(localMemory, parkedKicks.localMemory);
        localMemory.clock = parkedKicks.localMemory.clock = &getGsVramBackend().writeClock;
        interp.digestByGen.clear();
        interp.lastUpload = {};
    }
    // AOM_TICK_REPLAY_CACHE=0: replays interpret their chains again, from the interpreter state and
    // local memory the tick started from (an A/B switch for the kick records).
    static bool cacheKicks() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_TICK_REPLAY_CACHE");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    void saveTickRegs(TickRegs& t) {
        t.displayFrame = displayFrame;
        t.displayScissor = displayScissor;
        t.haveDisplayFrame = haveDisplayFrame;
        t.hudShift = hudShift;
        t.kickedTexObj = kickedTexObj;
        t.kickedTex0 = kickedTex0;
        texTransKicked.clear();
        tickKickCount = 0;
        batchVertsCount = 0;
        if (cacheKicks())
            return;
        std::memcpy(t.reg, interp.reg, sizeof(interp.reg));
        t.qReg = interp.qReg;
        t.cur = interp.cur;
        for (int i = 0; i < 3; ++i)
            t.queue[i] = interp.queue[i];
        t.qn = interp.qn;
        t.drawnAt = interp.drawnAt;
        // GS local memory: a replay's transfers and the texture reads between them see what the tick's did.
        localMemory.snapshot();
    }
    void restoreTickRegs(const TickRegs& t) {
        replayKick = 0;
        displayFrame = t.displayFrame;
        displayScissor = t.displayScissor;
        haveDisplayFrame = t.haveDisplayFrame;
        hudShift = t.hudShift;
        kickedTexObj = t.kickedTexObj;
        kickedTex0 = t.kickedTex0;
        if (cacheKicks())
            return;
        std::memcpy(interp.reg, t.reg, sizeof(interp.reg));
        interp.qReg = t.qReg;
        interp.cur = t.cur;
        for (int i = 0; i < 3; ++i)
            interp.queue[i] = t.queue[i];
        interp.qn = t.qn;
        interp.drawnAt = t.drawnAt;
        localMemory.restoreSnapshot();
    }
    // Auto fit: the PS2 pixels a 2D element with
    // display box [x0, x1] x [y0, y1] moves by. A corner element, one reaching into exactly one
    // horizontal and exactly one vertical outer quarter of the w x h 4:3 frame, moves by e toward
    // its horizontal side; any other element stays.
    static float cornerShift(float x0, float x1, float y0, float y1, float w, float h, float e) {
        const bool left = x0 < 0.25f * w, right = x1 > 0.75f * w;
        const bool top = y0 < 0.25f * h, bottom = y1 > 0.75f * h;
        if (left == right || top == bottom)
            return 0.0f;
        return right ? e : -e;
    }

    // A packet's 2D display draws (no ZTE, or ZTST ALWAYS), full-width primitives aside, are one
    // element (cornerShift); a packet holding a depth-tested display draw is not anchored.
    static float packetAnchor(const std::vector<gsp1::Batch>& batches) {
        const GsVramBackend& vram = getGsVramBackend();
        if (!vram.presentOwn || (!vram.wideFrame() && vram.cropX() == 0.0f))
            return 0.0f;
        const float w = vram.displayW();
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
        for (const auto& b : batches) {
            if (!vram.isDisplay(b.frame))
                continue;
            if (((b.test >> 16) & 1) != 0 && ((b.test >> 17) & 3) != 1)
                return 0.0f;
            const size_t per = b.topo == gsp1::P_POINT ? 1u : (b.topo == gsp1::P_TRI ? 3u : 2u);
            for (size_t i = 0; i + per <= b.verts.size(); i += per) {
                float p0 = 1e30f, p1 = -1e30f, q0 = 1e30f, q1 = -1e30f;
                for (size_t k = i; k < i + per; ++k) {
                    p0 = std::min(p0, b.verts[k].x);
                    p1 = std::max(p1, b.verts[k].x);
                    q0 = std::min(q0, b.verts[k].y);
                    q1 = std::max(q1, b.verts[k].y);
                }
                if (p1 - p0 >= w - 1.0f && b.topo != gsp1::P_POINT)
                    continue;
                x0 = std::min(x0, p0);
                x1 = std::max(x1, p1);
                y0 = std::min(y0, q0);
                y1 = std::max(y1, q1);
            }
        }
        if (x1 < x0)
            return 0.0f;
        return cornerShift(x0, x1, y0, y1, w, vram.displayH(), vram.hudCornerShift() * w / vram.frame43W());
    }

    // The DMAC and GS running one chained packet, at its place in the layered replay: its
    // primitives are drawn and the registers it leaves apply to the VU1 geometry after it.
    void kick(uint32_t target, int32_t layer, bool host, bool root) {
        hazeRunCount = 0;
        const gsp1::Counters before = interp.cnt;
        static const bool s_profReplay = std::getenv("AOM_DIAG_TICK_REPLAY") != nullptr;
        const bool profReplay = replayingTick && s_profReplay;
        const uint64_t profT0 = profReplay ? SDL_GetPerformanceCounter() : 0;
#if AOM_DEBUG_TOOLS
        const uint64_t hostT0 = aom::dbg::hostProf().on ? SDL_GetPerformanceCounter() : 0;
#endif
        GsVramBackend& vram = getGsVramBackend();
        const KickRecord* rec = nullptr;
        if (hudIn != nullptr) {
            rec = &hudIn->k;
        } else if (replayingTick && cacheKicks()) {
            if (replayKick < tickKickCount && tickKicks[replayKick].target == target)
                rec = &tickKicks[replayKick];
            else
                ++profKickMisses;
            ++replayKick;
        }
        if (rec) {
            std::memcpy(interp.reg, rec->reg, sizeof(interp.reg));
            std::memcpy(interp.wrote, rec->wrote, sizeof(interp.wrote));
            vram.writeClock = vram.writeClock == rec->clockBefore
                                  ? rec->clockAfter
                                  : vram.writeClock + (rec->clockAfter - rec->clockBefore);
        } else {
            interp.recycle(batches);
            interp.out = &batches;
            interp.suppressKicks = host;
            const uint64_t clockBefore = vram.writeClock;
            interp.runChain(target);
            if (holdingTick && !replayingTick && cacheKicks()) {
                if (tickKickCount == tickKicks.size())
                    tickKicks.emplace_back();
                KickRecord& k = tickKicks[tickKickCount++];
                k.target = target;
                k.batches.swap(batches);
                std::memcpy(k.reg, interp.reg, sizeof(k.reg));
                std::memcpy(k.wrote, interp.wrote, sizeof(k.wrote));
                k.clockBefore = clockBefore;
                k.clockAfter = vram.writeClock;
                rec = &k;
            }
        }
        const std::vector<gsp1::Batch>& kb = rec ? rec->batches : batches;
        const uint64_t profT1 = profReplay ? SDL_GetPerformanceCounter() : 0;
#if AOM_DEBUG_TOOLS
        const uint64_t hostT1 = hostT0 ? SDL_GetPerformanceCounter() : 0;
        if (hostT0)
            aom::dbg::hostProfAdd(aom::dbg::HostSec::P1Interp, hostT1 - hostT0);
#endif
        if (hudIn != nullptr) {
            kickedTexObj = hudIn->texObj;
            kickedTex0 = hudIn->tex0;
        } else if (const auto tt = texTransTarget.find(target); tt != texTransTarget.end()) {
            kickedTexObj = tt->second;
            kickedTex0 = interp.reg[gsp1::R_TEX0_1];
            if (holdingTick)
                texTransKicked[target] = tt->second;
            if (twoHalves)
                sharedKicked[target] = tt->second;
            texTransTarget.erase(tt);
        } else if (const auto tk = texTransKicked.find(target); replayingTick && tk != texTransKicked.end()) {
            kickedTexObj = tk->second;
            kickedTex0 = interp.reg[gsp1::R_TEX0_1];
        } else if (const auto sk = sharedKicked.find(target); !replayingTick && sk != sharedKicked.end()) {
            kickedTexObj = sk->second;
            kickedTex0 = interp.reg[gsp1::R_TEX0_1];
            if (holdingTick)
                texTransKicked[target] = sk->second;
        }
        if (hudOut != nullptr) {
            hudOut->k.target = target;
            hudOut->k.batches = kb;
            std::memcpy(hudOut->k.reg, interp.reg, sizeof(hudOut->k.reg));
            std::memcpy(hudOut->k.wrote, interp.wrote, sizeof(hudOut->k.wrote));
            hudOut->texObj = kickedTexObj;
            hudOut->tex0 = kickedTex0;
            hudOut->done = true;
        }
        if (root) {
            displayFrame = interp.reg[gsp1::R_FRAME_1];
            displayScissor = interp.reg[gsp1::R_SCISSOR_1];
            haveDisplayFrame = true;
            getGsVramBackend().setDisplay(displayFrame, interp.reg[gsp1::R_XYOFFSET_1], displayScissor,
                                          interp.reg[gsp1::R_ZBUF_1]);
        }
        const bool diag = AOM_DBG_ON(DiagGsPath1);
        if (diag) {
            LayerStat& s = stats[layer];
            ++s.chains;
            s.kicks += interp.cnt.kicks - before.kicks;
            s.vu += interp.cnt.vuCmds - before.vuCmds;
            if (host)
                skippedHost += interp.cnt.kicks - before.kicks;
        }
        // A staff-roll line scrolls through the display: never a corner element (packetAnchor).
        std::vector<StaffRollPass> rollPasses;
        int rollCell = 0;
        const bool rollLine = kickedTexObj != 0 && staffRollSpell(kb, kickedTex0, rollCell, rollPasses) &&
                              aom_staffRollAtlasHost(kickedTexObj);
        hudShift = haveDisplayFrame && sink && !rollLine ? packetAnchor(kb) : 0.0f;
        hudSizeK = 1.0f;
        if (hudSizeBox && haveDisplayFrame && sink) {
            GsVramBackend& vram = getGsVramBackend();
            for (const auto& b : kb)
                if (vram.isDisplay(b.frame))
                    for (const auto& v : b.verts)
                        hudSizeBox->add(v.x, v.x, v.y, v.y);
            if (hudSizeBox->anchor(vram.displayW(), vram.displayH(), hudSizeAx, hudSizeAy))
                hudSizeK = vram.hudSize / 100.0f;
        }
        const bool credits = sink && haveDisplayFrame && staffRollText(kb);
        ++kickDepth;
        for (const auto& b : kb) {
            if (diag) {
                primSeen[b.prim] += static_cast<uint32_t>(b.verts.size());
                ++frameSeen[b.frame];
            }
            if (!haveDisplayFrame) {
                ++skippedFrame;
                continue;
            }
            if (diag) {
                if (b.prim & gsp1::PRIM_TME)
                    ++stats[layer].textured;
                stats[layer].drawn += static_cast<uint32_t>(b.verts.size());
            }
            if (sink && !credits && !captionText(b)) {
                float dx = 0.0f, dy = 0.0f;
                if (flareBlend.on && flareHalo(vram, b)) {
                    ++flareBlend.halos;
                    if (flareShift(dx, dy)) {
                        ++flareBlend.moved;
                        gsp1::Batch m = b;
                        for (gsp1::Vertex& v : m.verts) {
                            v.x += dx;
                            v.y += dy;
                        }
                        submit(m);
                        continue;
                    }
                }
                submit(b);
            }
        }
        --kickDepth;
        if (!layeredOpen)
            flushOpenDraw();
#if AOM_DEBUG_TOOLS
        if (hostT0)
            aom::dbg::hostProfAdd(aom::dbg::HostSec::P1Submit, SDL_GetPerformanceCounter() - hostT1);
#endif
        if (sink) {
            GsVramBackend& v = getGsVramBackend();
            for (uint8_t r = 0; r < 0x64; ++r)
                if (interp.wrote[r])
                    v.reg[r] = interp.reg[r];
        }
        if (profReplay) {
            const double f = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
            profChain += static_cast<double>(profT1 - profT0) * f;
            profSubmit += static_cast<double>(SDL_GetPerformanceCounter() - profT1) * f;
        }
    }

    // Cv = (A - B) * C / 128 + D (GS ALPHA) as bgfx blend state; the frame buffer alpha takes As
    // unblended, as the GS writes it. Returns false when the equation has no fixed-function form:
    // C = Ad, or a FIX above 0x80 (a factor above 1.0); the shader blends those (submit).
    static bool blendState(uint64_t alpha, uint64_t& state, uint32_t& rgba) {
        const int A = static_cast<int>(alpha & 3), B = static_cast<int>((alpha >> 2) & 3);
        const int C = static_cast<int>((alpha >> 4) & 3), D = static_cast<int>((alpha >> 6) & 3);
        const uint32_t fix = static_cast<uint32_t>((alpha >> gsp1::ALPHA_FIX_SHIFT) & gsp1::ALPHA_FIX_MASK);
        if (C == 1 || C == 3 || (C == 2 && fix > 0x80))
            return false;
        // Coefficients of Cs and Cd in units of C (c) and 1 (k): coef = c*C + k.
        int cs_c = (A == 0) - (B == 0), cs_k = (D == 0);
        int cd_c = (A == 1) - (B == 1), cd_k = (D == 1);
        // bgfx's GL renderer skips glBlendColor for a factor equal to its per-frame cache, which starts
        // at 0 and takes every draw's rgba, so a factor of 0 or an rgba without a factor reads a stale
        // blend colour there: rgba only with a factor, and FIX 0 as ZERO / ONE.
        const uint32_t fa = (fix * 255u + 64u) / 128u;
        const bool zeroFix = C == 2 && fa == 0;
        auto factor = [&](int c, int k, uint64_t& f, bool& neg) -> bool {
            neg = false;
            if (c == 0 && k == 0) {
                f = BGFX_STATE_BLEND_ZERO;
                return true;
            }
            if (c == 0 && k == 1) {
                f = BGFX_STATE_BLEND_ONE;
                return true;
            }
            const uint64_t cf = C == 0    ? BGFX_STATE_BLEND_SRC_ALPHA
                                : zeroFix ? BGFX_STATE_BLEND_ZERO
                                          : BGFX_STATE_BLEND_FACTOR;
            const uint64_t icf = C == 0    ? BGFX_STATE_BLEND_INV_SRC_ALPHA
                                 : zeroFix ? BGFX_STATE_BLEND_ONE
                                           : BGFX_STATE_BLEND_INV_FACTOR;
            if (c == 1 && k == 0) {
                f = cf;
                return true;
            }
            if (c == -1 && k == 0) {
                f = cf;
                neg = true;
                return true;
            }
            if (c == -1 && k == 1) {
                f = icf;
                return true;
            }
            return false;
        };
        uint64_t fs, fd;
        bool ns, nd;
        if (!factor(cs_c, cs_k, fs, ns) || !factor(cd_c, cd_k, fd, nd))
            return false;
        if (ns && nd)
            return false;
        uint64_t eq = BGFX_STATE_BLEND_EQUATION_ADD;
        if (ns)
            eq = BGFX_STATE_BLEND_EQUATION_REVSUB;
        if (nd)
            eq = BGFX_STATE_BLEND_EQUATION_SUB;
        state |= BGFX_STATE_BLEND_FUNC_SEPARATE(fs, fd, BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO) |
                 BGFX_STATE_BLEND_EQUATION_SEPARATE(eq, BGFX_STATE_BLEND_EQUATION_ADD);
        const bool usesFactor = C == 2 && !zeroFix && (cs_c != 0 || cd_c != 0);
        rgba = usesFactor ? (fa << 24) | (fa << 16) | (fa << 8) | fa : 0u;
        return true;
    }

    // A whole-target quad in the target's device coordinates; uv from (u0, v0) to (u1, v1).
    static void targetQuad(render::Vertex q[6], float z, uint32_t color, float u0, float v0, float u1, float v1) {
        auto put = [&](int i, float x, float y, float u, float v) {
            q[i] = render::Vertex{};
            q[i].x = x;
            q[i].y = y;
            q[i].z = z;
            q[i].u = u;
            q[i].v = v;
            q[i].color = color;
        };
        put(0, -1.0f, 1.0f, u0, v0);
        put(1, 1.0f, 1.0f, u1, v0);
        put(2, 1.0f, -1.0f, u1, v1);
        put(3, -1.0f, 1.0f, u0, v0);
        put(4, 1.0f, -1.0f, u1, v1);
        put(5, -1.0f, -1.0f, u0, v1);
    }
    // False when the transient buffer has no room for it.
    bool drawQuad(bgfx::ViewId view, const render::Vertex q[6], uint64_t state, uint32_t stencil,
                  bgfx::ProgramHandle program, bgfx::TextureHandle tex) {
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return false;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        std::memcpy(tvb.data, q, 6 * sizeof(render::Vertex));
        bgfx::setVertexBuffer(0, &tvb);
        if (bgfx::isValid(tex))
            bgfx::setTexture(0, s_texColor, tex, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        bgfx::setState(state);
        bgfx::setStencil(stencil);
        AOM_DBG_DRAW(view, state, 6);
        bgfx::submit(view, program);
        return true;
    }

    // AOM_NATIVE_PASSES=0: the whole-target quads as first built.
    // Otherwise the same pictures with fewer of them: a region takes the display's depth only for a draw that
    // tests or writes Z, and a run of counts into one view takes its sum quads once, the bit quads only over the
    // pixels the count's faces reached.
    static bool nativePasses() {
        static const bool on = [] {
            const char* v = std::getenv("AOM_NATIVE_PASSES");
            return !(v && std::strcmp(v, "0") == 0);
        }();
        return on;
    }

    // A region's GS Z buffer on the host is its own depth attachment. One whose ZBUF names the
    // display's Z buffer (the shadow DC and the boss-effect target share the root's ZBP) takes the
    // display's depth before its first Z-tested primitive of the frame, and again whenever the
    // display has been drawn since; the first pass of the frame also zeroes its stencil for the
    // wrapping sums.
    bgfx::ProgramHandle depthProgram = BGFX_INVALID_HANDLE;  // vs_gsclip_tex + fs_gsdepth
    // fs_gsdepth's far_tint terms (GsVramBackend::FarMark), for the next depth copy.
    bgfx::UniformHandle u_farMark = BGFX_INVALID_HANDLE, u_farMarkRing = BGFX_INVALID_HANDLE,
                        u_farMarkNdc = BGFX_INVALID_HANDLE, u_farMarkInv = BGFX_INVALID_HANDLE;
    // The solar flare's glare mask and sun haloes (solarFlareBloomLadder, solarFlareSunFlare):
    // TEST_1 0x51001 into the display-wide record at getFrameBufferSizeFBP. The shadow DC is 256 wide and
    // the boss effect tests that record ALWAYS, so neither takes the far mark.
    static bool flareDepth(const GsVramBackend& vram, int ri, uint64_t test) {
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        return (test & 0x7FFFFull) == 0x51001ull && r.fbp == vram.blurWorkFbp &&
               static_cast<float>(r.w) == vram.displayW();
    }
    void setFarMark(const GsVramBackend& vram, bool mark) {
        if (!bgfx::isValid(u_farMark)) {
            u_farMark = bgfx::createUniform("u_farMark", bgfx::UniformType::Vec4);
            u_farMarkRing = bgfx::createUniform("u_farMarkRing", bgfx::UniformType::Vec4);
            u_farMarkNdc = bgfx::createUniform("u_farMarkNdc", bgfx::UniformType::Vec4);
            u_farMarkInv = bgfx::createUniform("u_farMarkInv", bgfx::UniformType::Mat4);
        }
        const bool on = mark;
        const float off[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        const bgfx::Caps* caps = bgfx::getCaps();
        const float ndc[4] = {caps->originBottomLeft ? 1.0f : -1.0f, caps->homogeneousDepth ? 1.0f : 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(u_farMark, on ? vram.farMark.params : off);
        bgfx::setUniform(u_farMarkRing, vram.farMark.ring);
        bgfx::setUniform(u_farMarkNdc, ndc);
        bgfx::setUniform(u_farMarkInv, vram.farMark.vpInv);
    }
    // The region and its framebuffer whose stencil prepareRegion last zeroed, the replay it did so in, and the host
    // pixels the count faces may have changed since (an empty rectangle: none).
    struct CountStencil {
        uint32_t replay = ~0u;
        uint16_t fb = bgfx::kInvalidHandle;
        float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    };
    std::unordered_map<int, CountStencil> countStencil;
    // AOM_COUNT_ZERO=0: drawCountSum's black quad over the whole target.
    static bool countZeroOn() {
        static const bool on = [] {
            const char* v = std::getenv("AOM_COUNT_ZERO");
            return !(v && std::strcmp(v, "0") == 0);
        }();
        return on;
    }
    // A count region since draws wrote RGB 0 over every pixel of it (shadowReset's clear) with nothing but counts and
    // their sums drawn into it after them (every view into a region moves its drawClock): `mask`'s channels hold 0
    // outside `dirty` (host pixels x0, y0, x1, y1; empty: everywhere). The black quad changes nothing where they do.
    struct CountZero {
        uint32_t replay = ~0u, gen = 0, drops = 0;
        uint64_t clock = 0;  // the region's drawClock after the last draw the chain took
        uint64_t mask = 0;   // BGFX_STATE_WRITE_R / _G / _B
        bool whole = false;  // the zero draws cover every pixel
        uint8_t n = 0;       // their rectangles until they do
        uint16_t rc[16][4] = {};
        float dirty[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    };
    std::unordered_map<int, CountZero> countZero;
    uint32_t keyedDrops = 0;  // submitKeyed draws the transient buffer had no room for
    CountZero* countZeroOf(int ri) {
        const GsVramBackend& vram = getGsVramBackend();
        const auto it = countZero.find(ri);
        if (it == countZero.end())
            return nullptr;
        CountZero& z = it->second;
        return z.whole && z.replay == vram.replayNo && z.gen == vram.regions[static_cast<size_t>(ri)].gen &&
                       z.drops == keyedDrops
                   ? &z
                   : nullptr;
    }
    // An untextured sprite draw into region `ri` (its drawClock `clock0` before the draw's view) that wrote RGB 0 to
    // `mask`'s channels of every pixel its sprites `v` (six vertices each) cover inside scissor `sc` (x, y, w, h;
    // nullptr: none), with no test that can leave one out.
    void noteZeroDraw(int ri, uint64_t clock0, uint64_t mask, const render::Vertex* v, uint32_t n, const uint16_t* sc) {
        const GsVramBackend& vram = getGsVramBackend();
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        CountZero& z = countZero[ri];
        if (z.replay != vram.replayNo || z.gen != r.gen || z.drops != keyedDrops || z.clock != clock0) {
            z = CountZero{};
            z.replay = vram.replayNo;
            z.gen = r.gen;
            z.drops = keyedDrops;
            z.mask = mask;
        }
        z.clock = r.drawClock;
        if (z.whole)
            return;
        z.mask &= mask;
        for (uint32_t i = 0; i + 6 <= n && z.n < 16; i += 6) {
            float b[4] = {v[i].x, v[i].y, v[i].x, v[i].y};
            for (uint32_t j = i + 1; j < i + 6; ++j) {
                b[0] = std::min(b[0], v[j].x);
                b[1] = std::min(b[1], v[j].y);
                b[2] = std::max(b[2], v[j].x);
                b[3] = std::max(b[3], v[j].y);
            }
            // Two triangles of three corners each whose shared corners are opposite: the whole rectangle.
            int corner[6];
            bool rect = b[0] < b[2] && b[1] < b[3];
            for (uint32_t j = 0; j < 6 && rect; ++j) {
                rect = (v[i + j].x == b[0] || v[i + j].x == b[2]) && (v[i + j].y == b[1] || v[i + j].y == b[3]);
                corner[j] = (v[i + j].x == b[2] ? 1 : 0) | (v[i + j].y == b[3] ? 2 : 0);
            }
            if (!rect)
                continue;
            const int t1 = (1 << corner[0]) | (1 << corner[1]) | (1 << corner[2]);
            const int t2 = (1 << corner[3]) | (1 << corner[4]) | (1 << corner[5]);
            const int shared = t1 & t2;
            if (corner[0] == corner[1] || corner[1] == corner[2] || corner[0] == corner[2] || corner[3] == corner[4] ||
                corner[4] == corner[5] || corner[3] == corner[5] || (t1 | t2) != 15 ||
                (shared != ((1 << 0) | (1 << 3)) && shared != ((1 << 1) | (1 << 2))))
                continue;
            // A pixel counts only when its centre lies a quarter pixel inside (GsVramBackend::twinCleared).
            const float px0 = (b[0] + 1.0f) * 0.5f * r.pw, px1 = (b[2] + 1.0f) * 0.5f * r.pw;
            const float py0 = (1.0f - b[3]) * 0.5f * r.ph, py1 = (1.0f - b[1]) * 0.5f * r.ph;
            int x0 = std::max(0, static_cast<int>(std::ceil(px0 - 0.25f)));
            int y0 = std::max(0, static_cast<int>(std::ceil(py0 - 0.25f)));
            int x1 = std::min<int>(r.pw, static_cast<int>(std::floor(px1 - 0.75f)) + 1);
            int y1 = std::min<int>(r.ph, static_cast<int>(std::floor(py1 - 0.75f)) + 1);
            if (sc != nullptr) {
                x0 = std::max<int>(x0, sc[0]);
                y0 = std::max<int>(y0, sc[1]);
                x1 = std::min<int>(x1, sc[0] + sc[2]);
                y1 = std::min<int>(y1, sc[1] + sc[3]);
            }
            if (x1 <= x0 || y1 <= y0)
                continue;
            const uint16_t q[4] = {static_cast<uint16_t>(x0), static_cast<uint16_t>(y0), static_cast<uint16_t>(x1),
                                   static_cast<uint16_t>(y1)};
            std::memcpy(z.rc[z.n++], q, sizeof(q));
        }
        if (z.mask == 0 || z.n == 0)
            return;
        // The rectangles cover the target when every cell of the grid their edges make lies in one of them.
        int xs[34], ys[34], nx = 0, ny = 0;
        xs[nx++] = 0;
        xs[nx++] = r.pw;
        ys[ny++] = 0;
        ys[ny++] = r.ph;
        for (int i = 0; i < z.n; ++i) {
            xs[nx++] = z.rc[i][0];
            xs[nx++] = z.rc[i][2];
            ys[ny++] = z.rc[i][1];
            ys[ny++] = z.rc[i][3];
        }
        std::sort(xs, xs + nx);
        std::sort(ys, ys + ny);
        for (int i = 0; i + 1 < nx; ++i)
            for (int j = 0; j + 1 < ny; ++j) {
                if (xs[i] == xs[i + 1] || ys[j] == ys[j + 1])
                    continue;
                bool in = false;
                for (int k = 0; k < z.n && !in; ++k)
                    in = z.rc[k][0] <= xs[i] && z.rc[k][2] >= xs[i + 1] && z.rc[k][1] <= ys[j] &&
                         z.rc[k][3] >= ys[j + 1];
                if (!in)
                    return;
            }
        z.whole = true;
    }
    // A count's view into region `ri` (its drawClock `clock0` before it): the faces write no colour, so the chain holds
    // when nothing else drew into the region since its last draw.
    void countZeroChain(int ri, uint64_t clock0) {
        CountZero* const z = countZeroOf(ri);
        if (z != nullptr && z->clock == clock0)
            z->clock = getGsVramBackend().regions[static_cast<size_t>(ri)].drawClock;
        else if (const auto it = countZero.find(ri); it != countZero.end())
            it->second.replay = ~0u;
    }
    void noteStencilZeroed(int ri) {
        const GsVramBackend& vram = getGsVramBackend();
        CountStencil& s = countStencil[ri];
        s = CountStencil{};
        s.replay = vram.replayNo;
        s.fb = vram.regions[static_cast<size_t>(ri)].fb.idx;
    }
    // `depthFree`: the draw neither tests nor writes Z (nativePasses), so a stale copy can wait for one that does.
    void prepareRegion(bgfx::ViewId view, int ri, uint64_t zbuf, uint64_t xyoff, uint64_t test,
                       bool depthFree = false) {
        GsVramBackend& vram = getGsVramBackend();
        GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        const bool first = r.countReplay != vram.replayNo;
        // The display's Z as it stands: a region whose draws it has not taken yet holds it.
        const int ahead = vram.sharesDisplayZ(zbuf) ? vram.zAheadOf(ri) : -1;
        const bgfx::TextureHandle depth =
            ahead >= 0 ? bgfx::getTexture(vram.regions[static_cast<size_t>(ahead)].fb, 1) : vram.displayDepth();
        const bool shared = vram.sharesDisplayZ(zbuf) && bgfx::isValid(depthProgram) && bgfx::isValid(depth);
        const bool mark = vram.farMark.replay == vram.replayNo && flareDepth(vram, ri, test);
        if (!first && (!shared || (ahead < 0 && r.depthClock == vram.displayClock && r.depthFarMark == mark)))
            return;
        // A copy from a region holding Z ahead also hands that Z over to a region sharing the display's (below).
        if (!first && depthFree && (ahead < 0 || !vram.sharedZ(ri, zbuf, xyoff)))
            return;
        flushOpenDraw();
        r.countReplay = vram.replayNo;
        const uint32_t zero = BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF) |
                              BGFX_STENCIL_OP_FAIL_S_REPLACE | BGFX_STENCIL_OP_FAIL_Z_REPLACE |
                              BGFX_STENCIL_OP_PASS_Z_REPLACE;
        render::Vertex q[6];
        float vx, vy, vw, vh, winW, winH;
        if (shared && displayRect(vx, vy, vw, vh, winW, winH)) {
            // Region pixel p is display pixel p + (XYOFFSET - display XYOFFSET) / 16.
            const float dx =
                (static_cast<float>(xyoff & 0xFFFF) - static_cast<float>(vram.displayOffset & 0xFFFF)) / 16.0f;
            const float dy =
                (static_cast<float>((xyoff >> 32) & 0xFFFF) - static_cast<float>((vram.displayOffset >> 32) & 0xFFFF)) /
                16.0f;
            const float dw = vram.displayW(), dh = vram.displayH();
            // A wide region's host pixels span its sides as well (auto fit).
            const float ex = GsVramBackend::regionExtra(r);
            const float u0 = (vx + (dx - ex) / dw * vw) / winW, u1 = (vx + (dx + r.w + ex) / dw * vw) / winW;
            float v0 = (vy + dy / dh * vh) / winH, v1 = (vy + (dy + r.h) / dh * vh) / winH;
            if (bgfx::getCaps()->originBottomLeft) {
                v0 = 1.0f - v0;
                v1 = 1.0f - v1;
            }
            targetQuad(q, 0.0f, 0, u0, v0, u1, v1);
            setFarMark(vram, mark);
            if (drawQuad(view, q, BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_ALWAYS, first ? zero : BGFX_STENCIL_NONE,
                         depthProgram, depth) &&
                first)
                noteStencilZeroed(ri);
            r.depthClock = vram.displayClock;
            r.depthFarMark = mark;
            if (ahead >= 0 && !mark && vram.sharedZ(ri, zbuf, xyoff)) {
                vram.regions[static_cast<size_t>(ahead)].zAhead = false;
                r.zAhead = true;
            }
            return;
        }
        if (!first)
            return;
        targetQuad(q, 0.0f, 0, 0.0f, 0.0f, 1.0f, 1.0f);
        if (drawQuad(view, q, BGFX_STATE_DEPTH_TEST_ALWAYS, zero, clipColorProgram, BGFX_INVALID_HANDLE))
            noteStencilZeroed(ri);
    }

    uint32_t skippedCount = 0;
    static bool wrapsSum(const gsp1::Batch& b) {
        return (b.prim & (gsp1::PRIM_ABE | gsp1::PRIM_TME)) == gsp1::PRIM_ABE && b.topo == gsp1::P_TRI &&
               (b.colclamp & 1) == 0 && (b.alpha & 0xFF) == 0x68 &&
               ((b.alpha >> gsp1::ALPHA_FIX_SHIFT) & gsp1::ALPHA_FIX_MASK) == 0x80;
    }
    std::vector<render::Vertex> countInc, countDec;  // submitCount's faces (storage kept between calls)
    void submitCount(const gsp1::Batch& b) {
        GsVramBackend& vram = getGsVramBackend();
        if (!vram.active || !bgfx::isValid(clipColorProgram))
            return;
        const bool zte = ((b.test >> 16) & 1) != 0;
        const uint32_t ztst = static_cast<uint32_t>((b.test >> 17) & 3);
        if (zte && ztst == gsp1::ZTST_NEVER)
            return;
        GsVramBackend::DepthMap depth{};
        const bool useZ = zte && vram.depthMap(depth);
        if (zte && ztst >= 2 && !useZ) {
            ++skippedDepth;
            return;
        }
        const uint64_t depthTest =
            !useZ ? 0
                  : (ztst == gsp1::ZTST_ALWAYS
                         ? BGFX_STATE_DEPTH_TEST_ALWAYS
                         : (ztst == gsp1::ZTST_GEQUAL ? BGFX_STATE_DEPTH_TEST_LEQUAL : BGFX_STATE_DEPTH_TEST_LESS));
        const uint32_t fbmsk = static_cast<uint32_t>(b.frame >> 32);
        uint64_t colorMask = 0;
        if ((fbmsk & 0x000000FFu) != 0x000000FFu)
            colorMask |= BGFX_STATE_WRITE_R;
        if ((fbmsk & 0x0000FF00u) != 0x0000FF00u)
            colorMask |= BGFX_STATE_WRITE_G;
        if ((fbmsk & 0x00FF0000u) != 0x00FF0000u)
            colorMask |= BGFX_STATE_WRITE_B;
        if (colorMask == 0)
            return;
        const bool ate = (b.test & 1) != 0;
        const uint32_t atst = ate ? static_cast<uint32_t>((b.test >> 1) & 7) : 1u;
        const uint32_t aref = static_cast<uint32_t>((b.test >> gsp1::TEST_AREF_SHIFT) & gsp1::TEST_AREF_MASK);
        const uint32_t afail = static_cast<uint32_t>((b.test >> 12) & 3);

        const int ri = vram.regionFor(b.frame, b.scissor);
        const uint64_t clock0 = vram.regions[static_cast<size_t>(ri)].drawClock;
        const bgfx::ViewId view = vram.viewFor(b.frame, b.xyoffset, b.scissor, nullptr, true);
        if (view == GsVramBackend::kNoView)
            return;
        // A sum after another count into the same view and channels, with nothing drawn between them, replaces it.
        const bool native = nativePasses();
        if (countResolve.pending &&
            (!native || countResolve.view != view || countResolve.region != ri || countResolve.colorMask != colorMask))
            flushCountResolve();
        countResolve.pending = false;
        countZeroChain(ri, clock0);
        if (useZ)
            prepareRegion(view, ri, b.zbuf, b.xyoffset, b.test);
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        const float fbW = static_cast<float>(r.w), fbH = static_cast<float>(r.h);
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        // A wide region's w PS2 pixels are its centre; its sides hold ex more on each (auto fit).
        const float ex = GsVramBackend::regionExtra(r);

        // A held tick's replay with the same target and depth map takes the faces the tick converted.
        BatchKey key;
        std::memset(&key, 0, sizeof(key));
        key.f[0] = fbW;
        key.f[1] = fbH;
        key.f[2] = ex;
        key.useZ = useZ ? 1 : 0;
        key.pad = 1;  // a count's faces, not submitBatch's vertices
        if (useZ)
            key.depth = depth;
        bool hit = false;
        BatchVerts* const kept = keptVerts(b, key, hit);
        if (dropsVertices())
            return;
        std::vector<render::Vertex>& inc = countInc;
        std::vector<render::Vertex>& dec = countDec;
        inc.clear();
        dec.clear();
        // depth() of recent Z values: a count's triangles come from strips, so most of their vertices repeat one.
        uint32_t memoZ[4] = {};
        float memoDepth[4] = {};
        bool memoSet[4] = {};
        for (size_t i = 0; !hit && i + 3 <= b.verts.size(); i += 3) {
            const gsp1::Vertex& k = b.verts[i + 2];  // flat: the kicking vertex
            bool pass = true;
            switch (atst) {
            case gsp1::ATST_NEVER:
                pass = false;
                break;
            case gsp1::ATST_LESS:
                pass = k.a < aref;
                break;
            case gsp1::ATST_LEQUAL:
                pass = k.a <= aref;
                break;
            case gsp1::ATST_EQUAL:
                pass = k.a == aref;
                break;
            case gsp1::ATST_GEQUAL:
                pass = k.a >= aref;
                break;
            case gsp1::ATST_GREATER:
                pass = k.a > aref;
                break;
            case gsp1::ATST_NOTEQUAL:
                pass = k.a != aref;
                break;
            default:
                break;
            }
            if (!pass && afail != gsp1::AFAIL_FB_ONLY && afail != gsp1::AFAIL_RGB_ONLY)
                continue;  // KEEP / ZB_ONLY: no colour
            std::vector<render::Vertex>* dst = nullptr;
            if (k.r == 1 && k.g == 1 && k.b == 1)
                dst = &inc;
            else if (k.r == 255 && k.g == 255 && k.b == 255)
                dst = &dec;
            if (!dst) {
                ++skippedCount;
                continue;
            }
            for (size_t j = i; j < i + 3; ++j) {
                render::Vertex o{};
                o.x = (b.verts[j].x + ex) / (fbW + 2.0f * ex) * 2.0f - 1.0f;
                o.y = 1.0f - b.verts[j].y / fbH * 2.0f;
                o.z = ndcNear;
                if (useZ) {
                    const uint32_t z = b.verts[j].z;
                    const uint32_t h = (z ^ (z >> 9)) & 3u;
                    if (!memoSet[h] || memoZ[h] != z) {
                        memoSet[h] = true;
                        memoZ[h] = z;
                        memoDepth[h] = depth(z);
                    }
                    o.z = memoDepth[h];
                }
                dst->push_back(o);
            }
        }
        if (kept && !hit) {
            kept->v = inc;
            kept->v.insert(kept->v.end(), dec.begin(), dec.end());
            kept->start.assign(1, static_cast<uint32_t>(inc.size()));
            kept->valid = true;
        }
        const uint64_t sc = b.scissor;
        // Scissor in the region's host pixels; on a wide region a full-width one takes the sides too.
        const float kx = static_cast<float>(r.pw - 2 * r.mx) / fbW, ky = static_cast<float>(r.ph) / fbH;
        const uint32_t gx0 = static_cast<uint32_t>(sc & gsp1::SCISSOR_MASK),
                       gx1 = static_cast<uint32_t>((sc >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK);
        const uint32_t gy0 = static_cast<uint32_t>((sc >> gsp1::SCISSOR_SCAY0_SHIFT) & gsp1::SCISSOR_MASK),
                       gy1 = static_cast<uint32_t>((sc >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK);
        const bool wideFull0 = r.mx != 0 && gx0 <= 8, wideFull1 = r.mx != 0 && gx1 + 1 + 8 >= fbW;
        const uint16_t sx0 = static_cast<uint16_t>(wideFull0 ? 0.0f : r.mx + gx0 * kx);
        const uint16_t sx1 = static_cast<uint16_t>(wideFull1 ? static_cast<float>(r.pw) : r.mx + (gx1 + 1) * kx);
        const uint16_t sy0 = static_cast<uint16_t>(gy0 * ky), sy1 = static_cast<uint16_t>((gy1 + 1) * ky);
        auto faces = [&](const render::Vertex* vv, uint32_t n, uint32_t op) {
            if (n == 0 || bgfx::getAvailTransientVertexBuffer(n, render::Vertex::layout) < n)
                return;
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, n, render::Vertex::layout);
            std::memcpy(tvb.data, vv, n * sizeof(render::Vertex));
            if (gx1 >= gx0 && gy1 >= gy0)
                bgfx::setScissor(sx0, sy0, static_cast<uint16_t>(sx1 - sx0), static_cast<uint16_t>(sy1 - sy0));
            bgfx::setVertexBuffer(0, &tvb);
            bgfx::setState(depthTest);
            bgfx::setStencil(BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP |
                             BGFX_STENCIL_OP_FAIL_Z_KEEP | op);
            AOM_DBG_DRAW(view, depthTest, n);
            bgfx::submit(view, clipColorProgram);
        };
        const render::Vertex* const fv = hit ? kept->v.data() : nullptr;
        const uint32_t nInc = hit ? kept->start[0] : static_cast<uint32_t>(inc.size());
        const uint32_t nDec = hit ? static_cast<uint32_t>(kept->v.size()) - nInc : static_cast<uint32_t>(dec.size());
        if (hit) {
            faces(fv, nInc, BGFX_STENCIL_OP_PASS_Z_INCR);
            faces(fv + nInc, nDec, BGFX_STENCIL_OP_PASS_Z_DECR);
        } else {
            faces(inc.data(), nInc, BGFX_STENCIL_OP_PASS_Z_INCR);
            faces(dec.data(), nDec, BGFX_STENCIL_OP_PASS_Z_DECR);
        }
        // The host pixels these faces may change the stencil in: their bounds, inside their scissor.
        if (auto it = countStencil.find(ri); native && it != countStencil.end() && it->second.replay == vram.replayNo) {
            float* rc = it->second.rect;
            const render::Vertex* const sets[2] = {hit ? fv : inc.data(), hit ? fv + nInc : dec.data()};
            const uint32_t counts[2] = {nInc, nDec};
            for (int s = 0; s < 2; ++s)
                for (uint32_t i = 0; i + 3 <= counts[s]; i += 3) {
                    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
                    for (uint32_t k = i; k < i + 3; ++k) {
                        const float px = (sets[s][k].x + 1.0f) * 0.5f * r.pw;
                        const float py = (1.0f - sets[s][k].y) * 0.5f * r.ph;
                        x0 = std::min(x0, px);
                        x1 = std::max(x1, px);
                        y0 = std::min(y0, py);
                        y1 = std::max(y1, py);
                    }
                    float f[4] = {std::floor(x0) - 1.0f, std::floor(y0) - 1.0f, std::ceil(x1) + 1.0f,
                                  std::ceil(y1) + 1.0f};
                    if (gx1 >= gx0 && gy1 >= gy0) {
                        f[0] = std::max(f[0], static_cast<float>(sx0));
                        f[1] = std::max(f[1], static_cast<float>(sy0));
                        f[2] = std::min(f[2], static_cast<float>(sx1));
                        f[3] = std::min(f[3], static_cast<float>(sy1));
                    }
                    if (f[2] <= f[0] || f[3] <= f[1])
                        continue;
                    if (rc[2] <= rc[0] || rc[3] <= rc[1]) {
                        std::memcpy(rc, f, sizeof(f));
                        continue;
                    }
                    rc[0] = std::min(rc[0], f[0]);
                    rc[1] = std::min(rc[1], f[1]);
                    rc[2] = std::max(rc[2], f[2]);
                    rc[3] = std::max(rc[3], f[3]);
                }
        }
        if (native) {
            countResolve.pending = true;
            countResolve.view = view;
            countResolve.region = ri;
            countResolve.colorMask = colorMask;
            return;
        }
        drawCountSum(view, ri, colorMask, false);
    }

    // submitCount's RGB in `view`: black, then each stencil bit added where it is set. `clip`: the bit quads only over
    // the pixels count faces reached since prepareRegion zeroed the stencil (outside them every bit is clear).
    void drawCountSum(bgfx::ViewId view, int ri, uint64_t colorMask, bool clip) {
        GsVramBackend& vram = getGsVramBackend();
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        render::Vertex q[6];
        targetQuad(q, ndcNear, 0xFF000000u, 0.0f, 0.0f, 1.0f, 1.0f);
        // A clipped sum of the chain's channels draws the quad only where the chain does not prove them black.
        CountZero* z = countZeroOn() ? countZeroOf(ri) : nullptr;
        if (!clip || z == nullptr || (colorMask & ~z->mask) != 0) {
            drawQuad(view, q, colorMask, BGFX_STENCIL_NONE, clipColorProgram, BGFX_INVALID_HANDLE);
        } else if (z->dirty[2] > z->dirty[0] && z->dirty[3] > z->dirty[1]) {
            if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6) {
                z->replay = ~0u;
                z = nullptr;
            } else {
                bgfx::setScissor(static_cast<uint16_t>(z->dirty[0]), static_cast<uint16_t>(z->dirty[1]),
                                 static_cast<uint16_t>(z->dirty[2] - z->dirty[0]),
                                 static_cast<uint16_t>(z->dirty[3] - z->dirty[1]));
                drawQuad(view, q, colorMask, BGFX_STENCIL_NONE, clipColorProgram, BGFX_INVALID_HANDLE);
            }
        }
        uint16_t sc[4] = {0, 0, r.pw, r.ph};
        if (clip) {
            const auto it = countStencil.find(ri);
            if (it == countStencil.end() || it->second.replay != vram.replayNo || it->second.fb != r.fb.idx)
                clip = false;
            else {
                const float* rc = it->second.rect;
                if (rc[2] <= rc[0] || rc[3] <= rc[1])
                    return;
                const float x0 = std::clamp(rc[0], 0.0f, static_cast<float>(r.pw));
                const float y0 = std::clamp(rc[1], 0.0f, static_cast<float>(r.ph));
                const float x1 = std::clamp(rc[2], 0.0f, static_cast<float>(r.pw));
                const float y1 = std::clamp(rc[3], 0.0f, static_cast<float>(r.ph));
                if (x1 <= x0 || y1 <= y0)
                    return;
                sc[0] = static_cast<uint16_t>(x0);
                sc[1] = static_cast<uint16_t>(y0);
                sc[2] = static_cast<uint16_t>(x1 - x0);
                sc[3] = static_cast<uint16_t>(y1 - y0);
            }
        }
        // The sum's channels are black outside `sc`, where no bit quad adds; the chain's other channels keep `dirty`.
        if (z != nullptr) {
            float* d = z->dirty;
            const bool keep = (z->mask & ~colorMask) != 0 && d[2] > d[0] && d[3] > d[1];
            d[0] = keep ? std::min<float>(d[0], sc[0]) : sc[0];
            d[1] = keep ? std::min<float>(d[1], sc[1]) : sc[1];
            d[2] = keep ? std::max<float>(d[2], sc[0] + sc[2]) : static_cast<float>(sc[0] + sc[2]);
            d[3] = keep ? std::max<float>(d[3], sc[1] + sc[3]) : static_cast<float>(sc[1] + sc[3]);
        }
        for (uint32_t bit = 0; bit < 8; ++bit) {
            const uint32_t c = 1u << bit;
            targetQuad(q, ndcNear, (c << 16) | (c << 8) | c, 0.0f, 0.0f, 1.0f, 1.0f);
            if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
                return;
            if (clip)
                bgfx::setScissor(sc[0], sc[1], sc[2], sc[3]);
            drawQuad(view, q, colorMask | BGFX_STATE_BLEND_ADD,
                     BGFX_STENCIL_TEST_NOTEQUAL | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(c) |
                         BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP,
                     clipColorProgram, BGFX_INVALID_HANDLE);
        }
    }
    // nativePasses: the sum of the last count, drawn before anything else reaches its view (flushOpenDraw).
    struct CountResolve {
        bool pending = false;
        bgfx::ViewId view = 0;
        int region = -1;
        uint64_t colorMask = 0;
    } countResolve;
    void flushCountResolve() {
        if (!countResolve.pending)
            return;
        countResolve.pending = false;
        drawCountSum(countResolve.view, countResolve.region, countResolve.colorMask, true);
    }
    // flushOpenDraw before a draw that may be a count (a shadow caster's): a pending sum is submitCount's to replace
    // or draw, and any other draw flushes it.
    void flushBeforeCount() {
        if (openDraw.open || !nativePasses())
            flushOpenDraw();
    }

    // ---- PC enhancement: smooth cast shadows ----
    // shadowDraw blurs its mask by resampling it through 256- and 128-texel GS grids (phases 1-3)
    // and stretches the result over the screen (phase 4). At a high resolution each grid cell spans
    // many host pixels and shows as faint blocks. When on, phase 1 takes the count's coverage at the
    // host scale, phases 2 and 3 become one separable kernel at rec1's host scale -- the chain's
    // kernel averaged over the grids' sub-texel phase, so the same width and the same mean darkness
    // -- and phase 4 reads rec1 through the host's bilinear filter. Off: the GS-grid chain.
    bool smoothShadows = true;                                // AOM_SMOOTH_SHADOWS=0, or the debug menu
    bgfx::ProgramHandle shadowProgram = BGFX_INVALID_HANDLE;  // vs_gsclip_tex + fs_gsshadow
    bgfx::UniformHandle u_ssMode = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_ssStep = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_ssWeight = BGFX_INVALID_HANDLE;
    static constexpr uint32_t kShadowTempTag = 0x10000;
    static constexpr int kShadowTaps = 127;
    struct ShadowChain {
        uint32_t replay = ~0u;
        int rec1 = -1, rec2 = -1;
        float step1[2] = {}, phase1[2] = {};  // phase 1: count texels per rec1 pixel, sample phase
        bool hDone = false, vDone = false;
        int taps[2] = {};
        float weight[2][kShadowTaps] = {};
    } shadowChain;
    struct ShadowKernelCache {
        float key[5] = {-9.0f, -9.0f, -9.0f, -9.0f, -9.0f};
        int taps = 0;
        float weight[kShadowTaps] = {};
    } shadowKernels[2];

    // ---- PC enhancement: shadow distance fade ----
    // When on, ShadowVolumeBackend hands every caster's prisms here in place of the count, once, each whole: its
    // near corners and its extrusion. They are drawn once, front faces against the scene's depth as the count
    // would test them (a prism that holds the eye has none: it is drawn again, every face, with no depth test),
    // and fs_gsfadeprism finds where the receiver under each pixel lies in a prism: `t` below its
    // caster, over the chain's fade length. Its strength is 1 - smoothstep(0, 1, t) in steps of 1 / kFadeSteps,
    // full at the caster and the floor from the fade length on; the target keeps the largest, the nearest
    // caster's. That is written just before shadowDraw reads the count, into the display alpha that read leaves,
    // so it goes through the same blur chain and depth planes. Off: nothing below runs.
    // shadow_soft takes the same path: with the fade off the
    // strength is full inside the prisms, and softRun widens each edge by its penumbra before the composite.
    static constexpr int kFadeSteps = 16;
    static constexpr uint32_t kFadeCoverTag = 0x10010;
    static constexpr uint32_t kFadeSoftTag = 0x10011;
    // One prism for vs_gsfadeprism: near corners a, b, c and the extrusion d in homogeneous GS coordinates
    // (x, y, w), wound as fadeRecord's even prisms; a[3] is its chain's fade length over its extrusion, b[3] the
    // extrusion's camera-space length times the projection's x scale.
    struct FadePrism {
        float a[4], b[4], c[4], d[4];
        static const bgfx::VertexLayout& layout() {
            static const bgfx::VertexLayout l = [] {
                bgfx::VertexLayout v;
                v.begin()
                    .add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::TexCoord6, 4, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::TexCoord5, 4, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::TexCoord4, 4, bgfx::AttribType::Float)
                    .end();
                return v;
            }();
            return l;
        }
    };
    struct ShadowFade {
        bool on = true;                                          // AOM_SHADOW_DISTANCE_FADE
        float distance = 3.54f, floor = 0.0f;                    // AOM_SHADOW_FADE_DISTANCE / _FLOOR
        float distanceCharacters = 4.0f;                         // AOM_SHADOW_FADE_DISTANCE_CHARACTERS
        bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;       // vs_gsclip_tex + fs_gsfade
        bgfx::ProgramHandle prismProgram = BGFX_INVALID_HANDLE;  // vs_gsfadeprism + fs_gsfadeprism
        bgfx::UniformHandle u_mode = BGFX_INVALID_HANDLE, u_map = BGFX_INVALID_HANDLE, u_depth = BGFX_INVALID_HANDLE,
                            u_pix = BGFX_INVALID_HANDLE, u_w = BGFX_INVALID_HANDLE, u_step = BGFX_INVALID_HANDLE,
                            s_depth = BGFX_INVALID_HANDLE;
        uint32_t replay = ~0u;  // the replay the prisms below were collected in
        uint64_t zbuf = 0, xyoffset = 0;
        uint64_t depthTest = 0;
        int count = -1;
        std::vector<FadePrism> prisms, eyePrisms;
        // Not the transient pool: drawn from it, the display stopped updating while a colossus was in view.
        bgfx::DynamicVertexBufferHandle prismVb = BGFX_INVALID_HANDLE, eyeVb = BGFX_INVALID_HANDLE;
        uint32_t prismCapacity = 0, eyeCapacity = 0;
        bgfx::VertexBufferHandle corners = BGFX_INVALID_HANDLE;  // a prism's 24 corners: weights of a, b, c; far
        // shadowDraw's count read is tiled: a batch per 64-pixel strip, each writing its strip's alpha. The
        // prisms run at the first strip; the result goes in before the first batch after the last one.
        uint32_t ranReplay = ~0u;
        bool composite = false;
        uint64_t maskFrame = 0, maskXyoffset = 0, maskScissor = 0;
        float maskAlpha = 0.0f;  // the frame-buffer alpha the read writes at full coverage
        int cover = -1;          // the region the composite reads
        bool soft = true;        // AOM_SHADOW_SOFT
        float softness = 4.5f;   // AOM_SHADOW_SOFTNESS: the light's apparent diameter, degrees
        // vs_gsclip_tex + fs_gssoftdown, fs_gssoftblur, fs_gssoftup, made the first time soft runs: a program made
        // at boot moves the handles of every program made after it, and bgfx orders a view's draws by handle.
        bgfx::ProgramHandle (*softMake[3])() = {nullptr, nullptr, nullptr};
        bgfx::ProgramHandle softProgram[3] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
        bgfx::UniformHandle u_soft = BGFX_INVALID_HANDLE, u_softPass = BGFX_INVALID_HANDLE,
                            s_softLo = BGFX_INVALID_HANDLE;
        bgfx::FrameBufferHandle softLo[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};  // 1/F of the target
        uint16_t softW = 0, softH = 0;
    } fade;

    void setFadeProgram(bgfx::ProgramHandle p, bgfx::ProgramHandle prism) {
        fade.program = p;
        fade.prismProgram = prism;
        fade.u_mode = bgfx::createUniform("u_fadeMode", bgfx::UniformType::Vec4);
        fade.u_map = bgfx::createUniform("u_fadeMap", bgfx::UniformType::Vec4);
        fade.u_depth = bgfx::createUniform("u_fadeDepth", bgfx::UniformType::Vec4);
        fade.u_pix = bgfx::createUniform("u_fadePix", bgfx::UniformType::Vec4);
        fade.u_w = bgfx::createUniform("u_fadeW", bgfx::UniformType::Vec4);
        fade.u_step = bgfx::createUniform("u_fadeStep", bgfx::UniformType::Vec4);
        fade.s_depth = bgfx::createUniform("s_fadeDepth", bgfx::UniformType::Sampler);
        fade.u_soft = bgfx::createUniform("u_fadeSoft", bgfx::UniformType::Vec4);
        // The volume program's triangle strip over an even prism's corners, each triangle wound as fadeRecord's.
        static const int kSlot[10] = {0, 1, 0, 1, 2, 1, 2, 0, 2, 0};
        static const bool kFar[10] = {false, false, true, true, true, false, false, false, true, true};
        float corner[24][5] = {};
        for (int t = 0; t < 8; ++t) {
            int idx[3] = {t, t + 1, t + 2};
            if ((t & 1) == 0)
                std::swap(idx[0], idx[1]);
            for (int j = 0; j < 3; ++j) {
                float* c = corner[t * 3 + j];
                c[kSlot[idx[j]]] = 1.0f;
                c[3] = kFar[idx[j]] ? 1.0f : 0.0f;
            }
        }
        bgfx::VertexLayout cl;
        cl.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .end();
        fade.corners = bgfx::createVertexBuffer(bgfx::copy(corner, sizeof(corner)), cl);
        readSettings();
    }
    void setSoftPrograms(bgfx::ProgramHandle (*down)(), bgfx::ProgramHandle (*blur)(), bgfx::ProgramHandle (*up)()) {
        fade.softMake[0] = down;
        fade.softMake[1] = blur;
        fade.softMake[2] = up;
    }
    bool softReady() {
        if (!bgfx::isValid(fade.softProgram[0]) && fade.softMake[0] != nullptr) {
            for (int i = 0; i < 3; ++i)
                fade.softProgram[i] = fade.softMake[i]();
            fade.u_softPass = bgfx::createUniform("u_softPass", bgfx::UniformType::Vec4);
            fade.s_softLo = bgfx::createUniform("s_softLo", bgfx::UniformType::Sampler);
        }
        return bgfx::isValid(fade.softProgram[0]) && bgfx::isValid(fade.softProgram[1]) &&
               bgfx::isValid(fade.softProgram[2]);
    }

    // A chain's prisms, at its layer position, with the batch's registers in `b`. getShadowDebug's view (not
    // the wrapping sum) is not drawn from them; the faithful prisms are not kept for it.
    void fadeCollect(const gsp1::Batch& b, const std::vector<FadePrism>& pr) {
        GsVramBackend& vram = getGsVramBackend();
        if (!bgfx::isValid(clipTexProgram) || !haveView0 || vram.isDisplay(b.frame) || !vram.active || !wrapsSum(b) ||
            !bgfx::isValid(fade.program) || !bgfx::isValid(fade.prismProgram))
            return;
        const int ri = vram.regionFor(b.frame, b.scissor);
        // shadowDraw's count read looks for a region counted this replay. With no prisms its RGB stays
        // as shadowReset left it, so once is enough: each call redraws 9 whole-target quads.
        if (vram.regions[static_cast<size_t>(ri)].countReplay != vram.replayNo)
            submitCount(b);
        if (fade.replay != vram.replayNo) {
            fade.replay = vram.replayNo;
            fade.prisms.clear();
            fade.eyePrisms.clear();
        }
        // x and y less XYOFFSET * w, so the region's pixels stay small numbers. A prism with no volume holds no
        // receiver.
        const float ox = static_cast<float>(b.xyoffset & 0xFFFF) / 16.0f;
        const float oy = static_cast<float>((b.xyoffset >> 32) & 0xFFFF) / 16.0f;
        for (const FadePrism& from : pr) {
            FadePrism p = from;
            for (float* c : {p.a, p.b, p.c, p.d}) {
                c[0] -= ox * c[2];
                c[1] -= oy * c[2];
            }
            double e1[3], e2[3], d[3];
            for (int l = 0; l < 3; ++l) {
                e1[l] = static_cast<double>(p.b[l]) - p.a[l];
                e2[l] = static_cast<double>(p.c[l]) - p.a[l];
                d[l] = p.d[l];
            }
            const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                                 e1[0] * e2[1] - e1[1] * e2[0]};
            const double det = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
            const double size =
                std::sqrt((n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
            if (!(std::fabs(det) > 1e-6 * size && p.a[3] > 0.0f))
                continue;
            fade.prisms.push_back(p);
            // The eye is the origin of (x, y, w): its (a, b, t) is M^-1 (-A), as fs_gsfadeprism finds a receiver's.
            const double r0[3] = {e2[1] * d[2] - e2[2] * d[1], e2[2] * d[0] - e2[0] * d[2],
                                  e2[0] * d[1] - e2[1] * d[0]};
            const double r1[3] = {d[1] * e1[2] - d[2] * e1[1], d[2] * e1[0] - d[0] * e1[2],
                                  d[0] * e1[1] - d[1] * e1[0]};
            const double q[3] = {-static_cast<double>(p.a[0]), -static_cast<double>(p.a[1]),
                                 -static_cast<double>(p.a[2])};
            const double a = (r0[0] * q[0] + r0[1] * q[1] + r0[2] * q[2]) / det;
            const double bb = (r1[0] * q[0] + r1[1] * q[1] + r1[2] * q[2]) / det;
            const double t = (n[0] * q[0] + n[1] * q[1] + n[2] * q[2]) / det;
            constexpr double kE = 1e-3;
            if (a >= -kE && bb >= -kE && a + bb <= 1.0 + kE && t >= -kE && t <= 1.0 + kE)
                fade.eyePrisms.push_back(p);
        }
        const uint32_t ztst = static_cast<uint32_t>((b.test >> 17) & 3);
        fade.depthTest = ztst == gsp1::ZTST_ALWAYS   ? BGFX_STATE_DEPTH_TEST_ALWAYS
                         : ztst == gsp1::ZTST_GEQUAL ? BGFX_STATE_DEPTH_TEST_LEQUAL
                                                     : BGFX_STATE_DEPTH_TEST_LESS;
        fade.zbuf = b.zbuf;
        fade.xyoffset = b.xyoffset;
        fade.count = ri;
    }

    // The prisms in one draw into a host target's alpha, which the target keeps the largest of.
    void fadeRun(const gsp1::Batch& m) {
        fade.composite = false;
        GsVramBackend& vram = getGsVramBackend();
        fade.ranReplay = vram.replayNo;
        fade.maskFrame = m.frame;
        fade.maskXyoffset = m.xyoffset;
        fade.maskScissor = m.scissor;
        const float ta0 = static_cast<float>(m.texa & gsp1::TEXA_TA0_MASK);
        const float va = m.verts.size() >= 2 ? static_cast<float>(m.verts[1].a) : 0.0f;
        fade.maskAlpha = std::min(ta0 * va / 128.0f, 255.0f) / 128.0f;
        const uint32_t total = static_cast<uint32_t>(fade.prisms.size());
        GsVramBackend::DepthMap depth{};
        // ZTST ALWAYS counts no prism (its faces cancel): nothing to fade.
        if (fade.replay != vram.replayNo || fade.count < 0 || total == 0 || !vram.enhanceRoom(2) ||
            !bgfx::isValid(fade.corners) || fade.depthTest == BGFX_STATE_DEPTH_TEST_ALWAYS || !vram.depthMap(depth))
            return;
        const bool soft = fade.soft && vram.enhanceRoom(6) && softReady();
        const uint32_t eyes = static_cast<uint32_t>(fade.eyePrisms.size());
        auto upload = [](bgfx::DynamicVertexBufferHandle& vb, uint32_t& capacity, const std::vector<FadePrism>& p) {
            const uint32_t n = static_cast<uint32_t>(p.size());
            if (n > capacity) {
                if (bgfx::isValid(vb))
                    bgfx::destroy(vb);
                capacity = n * 2;
                vb = bgfx::createDynamicVertexBuffer(capacity, FadePrism::layout());
            }
            if (n > 0)
                bgfx::update(vb, 0, bgfx::copy(p.data(), n * sizeof(FadePrism)));
        };
        upload(fade.prismVb, fade.prismCapacity, fade.prisms);
        upload(fade.eyeVb, fade.eyeCapacity, fade.eyePrisms);
        GsVramBackend::EnhanceScope scope(vram);
        const int cover = vram.hostRegion(kFadeCoverTag, fade.count);
        const int softOut = soft ? vram.hostRegion(kFadeSoftTag, fade.count) : -1;
        const bgfx::ViewId v = vram.hostView(cover);
        if (v == GsVramBackend::kNoView)
            return;
        prepareRegion(v, cover, fade.zbuf, fade.xyoffset, 0);
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        render::Vertex q[6];
        targetQuad(q, ndcNear, 0u, 0.0f, 0.0f, 1.0f, 1.0f);
        const uint64_t writes = soft ? BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A : BGFX_STATE_WRITE_A;
        drawQuad(v, q, writes | BGFX_STATE_DEPTH_TEST_ALWAYS, BGFX_STENCIL_NONE, clipColorProgram, BGFX_INVALID_HANDLE);
        // The depth prepareRegion left, copied as the next view starts, for fs_gsfadeprism to read.
        const bgfx::ViewId pv = vram.hostView(cover);
        if (pv == GsVramBackend::kNoView)
            return;
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(cover)];
        const bgfx::TextureHandle copy = vram.depthCopy(r.pw, r.ph);
        bgfx::blit(pv, copy, 0, 0, bgfx::getTexture(r.fb, 1));
        // GS pixels less XYOFFSET to the region's NDC, as submitCount maps them, and a fragment back to them.
        const float fbW = static_cast<float>(r.w), fbH = static_cast<float>(r.h), ex = GsVramBackend::regionExtra(r);
        const float kx = 2.0f / (fbW + 2.0f * ex);
        const bgfx::Caps* caps = bgfx::getCaps();
        const float map[4] = {kx, ex * kx - 1.0f, -2.0f / fbH, 1.0f};
        const float pix[4] = {(fbW + 2.0f * ex) / r.pw, -ex, (caps->originBottomLeft ? -fbH : fbH) / r.ph,
                              caps->originBottomLeft ? fbH : 0.0f};
        const float depthTerms[4] = {vram.proj[10], vram.proj[11], vram.proj[14], vram.proj[15]};
        const float wTerms[4] = {static_cast<float>(depth.m11), static_cast<float>(depth.m15),
                                 caps->homogeneousDepth ? 2.0f : 1.0f, caps->homogeneousDepth ? -1.0f : 0.0f};
        // The strengths in alpha units: kFull at full strength, the floor's share last. With the fade off (soft
        // alone) the floor is the whole strength.
        constexpr uint32_t kFull = 240;
        const float floor = fade.on ? fade.floor : 1.0f;
        const uint32_t step = static_cast<uint32_t>(std::lround(kFull * (1.0f - floor) / kFadeSteps));
        const uint32_t floorWeight = kFull > step * kFadeSteps ? kFull - step * kFadeSteps : 0;
        const float stepTerms[4] = {step / 255.0f, floorWeight / 255.0f, 1e-4f, 0.0f};
        // The penumbra's half-width: the target is reduced F times to about 360 lines for the blur, and the cap
        // (4% of the height) stays within fs_gssoftblur's 15 taps a side there.
        const int softF = std::clamp(static_cast<int>(std::lround(r.ph / 360.0)), 1, 8);
        const float softCap = std::min(0.04f * r.ph, 15.0f * softF);
        const float hostPerGs = r.pw / (fbW + 2.0f * ex);
        const float softTerms[4] = {soft ? std::tan(fade.softness * 0.5f * 3.14159265f / 180.0f) * hostPerGs : 0.0f,
                                    1.0f / softCap, 0.0f, 0.0f};
        auto bind = [&](bgfx::DynamicVertexBufferHandle vb, uint32_t n) {
            bgfx::setUniform(fade.u_map, map);
            bgfx::setUniform(fade.u_pix, pix);
            bgfx::setUniform(fade.u_depth, depthTerms);
            bgfx::setUniform(fade.u_w, wTerms);
            bgfx::setUniform(fade.u_step, stepTerms);
            bgfx::setUniform(fade.u_soft, softTerms);
            bgfx::setTexture(0, fade.s_depth, copy, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::setVertexBuffer(0, fade.corners);
            bgfx::setInstanceDataBuffer(vb, 0, n);
        };
        bind(fade.prismVb, total);
        // Front faces only (the ones the count adds 1 for), with the count's depth test: a receiver inside a prism
        // has one of its front faces nearer, and the prisms' long reach below the ground costs nothing. The corners
        // are in the same NDC on every renderer and bgfx's cull modes mean the same NDC winding on each (GL too).
        const uint64_t blend = writes | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE) |
                               BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MAX);
        const uint64_t state = fade.depthTest | BGFX_STATE_CULL_CCW | blend;
        bgfx::setState(state);
        AOM_DBG_DRAW(pv, state, total * 24);
        bgfx::submit(pv, fade.prismProgram);
        // A prism that holds the eye shows no front face, but each pixel's ray leaves it through a face beyond any
        // receiver inside it: drawn whole with no depth test, fs_gsfadeprism still decides which receivers it holds.
        if (eyes > 0) {
            bind(fade.eyeVb, eyes);
            const uint64_t eyeState = BGFX_STATE_DEPTH_TEST_ALWAYS | blend;
            bgfx::setState(eyeState);
            AOM_DBG_DRAW(pv, eyeState, eyes * 24);
            bgfx::submit(pv, fade.prismProgram);
        }
        int box[4];
        const bool boxed = soft && softScissorOn() && softBound(r, depth, floorWeight == 0, box);
        fade.cover = soft && softRun(cover, softOut, copy, depthTerms, wTerms, softF, softCap, boxed ? box : nullptr)
                         ? softOut
                         : cover;
        fade.maskAlpha *= 255.0f / kFull;
        fade.composite = true;
    }

    // AOM_SOFT_SCISSOR=0: down, the blurs and up over their whole targets.
    static bool softScissorOn() {
        static const bool on = [] {
            const char* v = std::getenv("AOM_SOFT_SCISSOR");
            return !(v && std::strcmp(v, "0") == 0);
        }();
        return on;
    }

    // Host pixels [box[0], box[2]) x [box[1], box[3]) of region `r` holding every pixel the prism pass gives a
    // strength. Such a pixel's receiver lies in a prism (fs_gsfadeprism's side tolerance added; `cut`: only up to the
    // fade length, where the strength has reached a floor of 0) at a w the depth copy can hold, and the pixel is where
    // the receiver projects: each prism clipped to that w range, projected, two pixels' margin. False: no bound.
    bool softBound(const GsVramBackend::Region& r, const GsVramBackend::DepthMap& m, bool cut, int box[4]) const {
        double w[2] = {0.0, 0.0};
        {
            const double ndc[2] = {m.lo, 1.0};
            double d[2];
            for (int i = 0; i < 2; ++i) {
                const double den = ndc[i] * m.p11 - m.p10;
                if (!(std::fabs(den) > 0.0) || den * (ndc[1 - i] * m.p11 - m.p10) <= 0.0)
                    return false;
                d[i] = std::max((m.p14 - ndc[i] * m.p15) / den, 0.0);
            }
            for (int i = 0; i < 2; ++i)
                w[i] = m.m11 * d[i] + m.m15;
            if (w[0] > w[1])
                std::swap(w[0], w[1]);
            w[0] *= 1.0 - 1e-3;
            w[1] *= 1.0 + 1e-3;
            if (!std::isfinite(w[0]) || !std::isfinite(w[1]) || !(w[1] > 0.0))
                return false;
        }
        const double ex = GsVramBackend::regionExtra(r), kx = r.pw / (r.w + 2.0 * ex),
                     ky = static_cast<double>(r.ph) / r.h;
        double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
        auto add = [&](const double q[3]) {
            if (!(q[2] > 0.0))
                return false;
            const double x = (q[0] / q[2] + ex) * kx, y = q[1] / q[2] * ky;
            if (!std::isfinite(x) || !std::isfinite(y))
                return false;
            lo[0] = std::min(lo[0], x);
            hi[0] = std::max(hi[0], x);
            lo[1] = std::min(lo[1], y);
            hi[1] = std::max(hi[1], y);
            return true;
        };
        // 1% beyond the shader's side tolerance (1e-4) and the prism's ends, for its float arithmetic.
        constexpr double kE = 0.01;
        static constexpr double kAB[3][2] = {{-kE, -kE}, {1.0 + 2.0 * kE, -kE}, {-kE, 1.0 + 2.0 * kE}};
        static constexpr int kEdge[9][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 3}, {0, 3}, {1, 4}, {2, 5}};
        for (const FadePrism& p : fade.prisms) {
            const double len = cut ? std::min(1.0, static_cast<double>(p.a[3])) : 1.0,
                         t[2] = {-kE * len, len + kE * len};
            double v[6][3];
            for (int k = 0; k < 3; ++k)
                for (int l = 0; l < 3; ++l) {
                    const double s = p.a[l] + kAB[k][0] * (static_cast<double>(p.b[l]) - p.a[l]) +
                                     kAB[k][1] * (static_cast<double>(p.c[l]) - p.a[l]);
                    v[k][l] = s + t[0] * p.d[l];
                    v[k + 3][l] = s + t[1] * p.d[l];
                }
            for (const double* q : v)
                if (q[2] >= w[0] && q[2] <= w[1] && !add(q))
                    return false;
            for (const int* e : kEdge) {
                const double *a = v[e[0]], *b = v[e[1]];
                for (const double W : w)
                    if ((a[2] - W) * (b[2] - W) < 0.0) {
                        const double s = (W - a[2]) / (b[2] - a[2]);
                        const double q[3] = {a[0] + s * (b[0] - a[0]), a[1] + s * (b[1] - a[1]), W};
                        if (!add(q))
                            return false;
                    }
            }
        }
        if (lo[0] > hi[0]) {
            box[0] = box[1] = 0;
            box[2] = box[3] = 1;
            return true;
        }
        const double size[2] = {static_cast<double>(r.pw), static_cast<double>(r.ph)};
        for (int i = 0; i < 2; ++i) {
            box[i] = static_cast<int>(std::clamp(std::floor(lo[i]) - 2.0, 0.0, size[i] - 1.0));
            box[i + 2] = static_cast<int>(std::clamp(std::ceil(hi[i]) + 2.0, box[i] + 1.0, size[i]));
        }
        return true;
    }

    // shadow_soft: the prism pass's target (red the penumbra's nearness, alpha the strength) reduced F times, blurred
    // across then down with each texel's own half-width, and back at full size into region `out`. The passes run
    // straight after the prism pass, while `depth` still holds the depth it read. False when a view ran out.
    // box (softBound, or nullptr): outside it the prism target's strength is 0, and so is every strength down and the
    // blurs make beyond the blurs' reach of it. Up writes 0 where its pixel and the four texels it reads have none. So
    // each target is cleared and its pass runs only where a value can differ from that, over the texels a later pass
    // reads.
    bool softRun(int cover, int out, bgfx::TextureHandle depth, const float depthTerms[4], const float wTerms[4], int F,
                 float cap, const int* box) {
        GsVramBackend& vram = getGsVramBackend();
        const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(cover)];
        const uint16_t lw = static_cast<uint16_t>((r.pw + F - 1) / F), lh = static_cast<uint16_t>((r.ph + F - 1) / F);
        if (lw != fade.softW || lh != fade.softH || !bgfx::isValid(fade.softLo[0])) {
            for (bgfx::FrameBufferHandle& fb : fade.softLo) {
                if (bgfx::isValid(fb))
                    bgfx::destroy(fb);
                fb = bgfx::createFrameBuffer(lw, lh, bgfx::TextureFormat::RGBA8,
                                             BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP |
                                                 BGFX_SAMPLER_V_CLAMP);
            }
            fade.softW = lw;
            fade.softH = lh;
        }
        const uint64_t sampler = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        const uint64_t writes = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        render::Vertex q[6];
        targetQuad(q, ndcNear, 0u, 0.0f, 0.0f, 1.0f, 1.0f);
        auto loView = [&](int k) {
            const bgfx::ViewId lv = vram.ptclSeg(aom::dbg::kVkHostPass, static_cast<uint32_t>(lw) * lh);
            if (lv != GsVramBackend::kNoView)
                vram.ptclOrthoView(lv, fade.softLo[k], lw, lh);
            return lv;
        };
        // Per axis, the texels [lo[i], lo[i + 2]) down and the blurs run over and the pixels [up[i], up[i + 2]) up
        // runs over: the texels whose samples meet box, widened by the blurs' 15 taps; the pixels that read those
        // (texels floor(p) and floor(p) + 1 at p = (x + 0.5) / k - 0.5), and box; the texels those pixels read. Two
        // texels' or pixels' margin at each step, for rounding and OpenGL's rows counted from the bottom.
        int lo[4] = {0, 0, lw, lh}, up[4] = {0, 0, r.pw, r.ph};
        if (box != nullptr) {
            const int N[2] = {r.pw, r.ph}, n[2] = {lw, lh};
            for (int i = 0; i < 2; ++i) {
                const double k = static_cast<double>(N[i]) / n[i];
                const int s0 = std::max(static_cast<int>(std::floor(box[i] / k)) - 17, 0);
                const int s1 = std::min(static_cast<int>(std::ceil(box[i + 2] / k)) + 17, n[i]);
                up[i] = std::clamp(std::min(static_cast<int>(std::floor((s0 - 0.5) * k)) - 2, box[i]), 0, N[i]);
                up[i + 2] =
                    std::clamp(std::max(static_cast<int>(std::ceil((s1 + 0.5) * k)) + 2, box[i + 2]), up[i], N[i]);
                lo[i] = std::clamp(std::min(static_cast<int>(std::floor(up[i] / k)) - 2, s0), 0, n[i]);
                lo[i + 2] = std::clamp(std::max(static_cast<int>(std::ceil(up[i + 2] / k)) + 2, s1), lo[i], n[i]);
            }
        }
        const bool loAll = lo[0] == 0 && lo[1] == 0 && lo[2] == lw && lo[3] == lh;
        const bool upAll = up[0] == 0 && up[1] == 0 && up[2] == r.pw && up[3] == r.ph;
        // A pass over rectangle c (x0, y0, x1, y1) of its target, the rest of which is cleared to 0.
        auto pass = [&](bgfx::ViewId v, const int* c, bool all, bgfx::ProgramHandle program) {
            if (!all) {
                bgfx::setViewClear(v, BGFX_CLEAR_COLOR, 0);
                bgfx::setScissor(static_cast<uint16_t>(c[0]), static_cast<uint16_t>(c[1]),
                                 static_cast<uint16_t>(c[2] - c[0]), static_cast<uint16_t>(c[3] - c[1]));
            }
            if (!drawQuad(v, q, writes, BGFX_STENCIL_NONE, program, BGFX_INVALID_HANDLE) && !all)
                bgfx::setScissor(UINT16_MAX);
        };
        const float capLo = cap / static_cast<float>(F);
        const bgfx::ViewId down = loView(0);
        if (down == GsVramBackend::kNoView)
            return false;
        const float downTerms[4] = {static_cast<float>(F), 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(fade.u_depth, depthTerms);
        bgfx::setUniform(fade.u_w, wTerms);
        bgfx::setUniform(fade.u_softPass, downTerms);
        bgfx::setTexture(0, s_texColor, r.color, sampler);
        bgfx::setTexture(1, fade.s_depth, depth, sampler);
        pass(down, lo, loAll, fade.softProgram[0]);
        for (int axis = 0; axis < 2; ++axis) {
            const bgfx::ViewId bv = loView(axis == 0 ? 1 : 0);
            if (bv == GsVramBackend::kNoView)
                return false;
            const float blurTerms[4] = {axis == 0 ? 1.0f / lw : 0.0f, axis == 0 ? 0.0f : 1.0f / lh, capLo, 0.0f};
            bgfx::setUniform(fade.u_softPass, blurTerms);
            bgfx::setTexture(0, s_texColor, bgfx::getTexture(fade.softLo[axis == 0 ? 0 : 1]), sampler);
            pass(bv, lo, loAll, fade.softProgram[1]);
        }
        const bgfx::ViewId upView = vram.hostView(out);
        if (upView == GsVramBackend::kNoView)
            return false;
        const float upTerms[4] = {static_cast<float>(F), cap, static_cast<float>(lw), static_cast<float>(lh)};
        bgfx::setUniform(fade.u_depth, depthTerms);
        bgfx::setUniform(fade.u_w, wTerms);
        bgfx::setUniform(fade.u_softPass, upTerms);
        bgfx::setTexture(0, s_texColor, r.color, sampler);
        bgfx::setTexture(1, fade.s_depth, depth, sampler);
        bgfx::setTexture(2, fade.s_softLo, bgfx::getTexture(fade.softLo[0]), sampler);
        pass(upView, up, upAll, fade.softProgram[2]);
        return true;
    }

    // One strip of the count read, on the display.
    static bool fadeCountRead(const gsp1::Batch& b) {
        return (b.prim & gsp1::PRIM_TME) != 0 && ((b.tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK) == 1 &&
               ((b.texa >> gsp1::TEXA_AEM_SHIFT) & 1) != 0 && getGsVramBackend().isDisplay(b.frame);
    }

    // After the count read wrote the display alpha: the prisms' strength, the larger of the two, in the
    // alpha that read writes at full coverage.
    void fadeComposite() {
        fade.composite = false;
        GsVramBackend& vram = getGsVramBackend();
        float vx, vy, vw, vh, winW, winH;
        if (fade.ranReplay != vram.replayNo || !displayRect(vx, vy, vw, vh, winW, winH) || winW <= 0.0f || winH <= 0.0f)
            return;
        const bgfx::ViewId view = vram.viewFor(fade.maskFrame, fade.maskXyoffset, fade.maskScissor, nullptr, false);
        if (view == GsVramBackend::kNoView)
            return;
        const GsVramBackend::Region& c = vram.regions[static_cast<size_t>(fade.cover)];
        const float side = c.mx ? static_cast<float>(c.mx) * vw / static_cast<float>(c.pw - 2 * c.mx) : 0.0f;
        const float x0 = (vx - side) / winW * 2.0f - 1.0f, x1 = (vx + vw + side) / winW * 2.0f - 1.0f;
        const float y0 = 1.0f - vy / winH * 2.0f, y1 = 1.0f - (vy + vh) / winH * 2.0f;
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        render::Vertex q[6];
        targetQuad(q, ndcNear, 0xFFFFFFFFu, 0.0f, flipV ? 1.0f : 0.0f, 1.0f, flipV ? 0.0f : 1.0f);
        for (render::Vertex& v : q) {
            v.x = v.x < 0.0f ? x0 : x1;
            v.y = v.y > 0.0f ? y0 : y1;
        }
        const float mode[4] = {fade.maskAlpha, 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(fade.u_mode, mode);
        vram.twinColorFill(c);
        bgfx::setTexture(0, s_texColor, c.color, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        drawQuad(view, q,
                 BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE) |
                     BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MAX),
                 BGFX_STENCIL_NONE, fade.program, BGFX_INVALID_HANDLE);
    }

    // ---- PC enhancement: smooth depth haze ----
    // zFog writes the blend weight of bgDraw's blurred capture as divide + 1 alpha planes at fixed
    // view depths, so the weight steps at each plane. When on, a plane of such a run whose alpha
    // differs from the plane before it is drawn at the previous plane's depth by fs_gshaze, which
    // ramps the alpha from the previous plane's value to its own over the depth between them. Off:
    // nothing below runs.
    bool smoothDepthHaze = true;                            // AOM_SMOOTH_DEPTH_HAZE=0, or the debug menu
    bgfx::ProgramHandle hazeProgram = BGFX_INVALID_HANDLE;  // vs_gsclip_tex + fs_gshaze
    bgfx::UniformHandle s_hazeDepth = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_hazeRamp = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_hazeProj = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_hazeNdc = BGFX_INVALID_HANDLE;
    // The last plane of the current run, per SCISSOR_1: with the tiled flag (0x40035338) set,
    // spriteNoTexFast draws each zFog plane as 64-pixel-wide scissor strips, one batch each, so the
    // plane before a strip is the previous plane's strip with the same scissor.
    struct HazeRun {
        uint64_t scissor = 0;
        uint32_t z = 0;
        uint8_t a = 0;
    };
    static constexpr int kHazeRuns = 32;
    HazeRun hazeRuns[kHazeRuns];
    int hazeRunCount = 0;
    struct HazePlane {
        bool on = false;
        uint32_t zLo = 0;  // the previous plane's GS Z: the plane is drawn there
        float ramp[4] = {};
    } hazePlane;                   // the plane submit() is drawing as a ramp
    bool hazeInner = false;        // submitHaze is drawing one of its sprites
    bool photoHazeScaled = false;  // submitBatch is drawing a zFog plane with photo mode's fog strength

    void setHazeProgram(bgfx::ProgramHandle p) {
        hazeProgram = p;
        s_hazeDepth = bgfx::createUniform("s_hazeDepth", bgfx::UniformType::Sampler);
        u_hazeRamp = bgfx::createUniform("u_hazeRamp", bgfx::UniformType::Vec4);
        u_hazeProj = bgfx::createUniform("u_hazeProj", bgfx::UniformType::Vec4);
        u_hazeNdc = bgfx::createUniform("u_hazeNdc", bgfx::UniformType::Vec4);
        readSettings();
    }

    // smoothShadows and smoothDepthHaze from the settings; endFrame re-reads them after a
    // SettingsBackend::save().
    uint32_t settingsSeen = ~0u;
    void readSettings() {
        settingsSeen = ::kernel::platform::settingsGeneration();
        const char* e = ::kernel::platform::setting("AOM_SMOOTH_SHADOWS");
        smoothShadows = !(e && std::strcmp(e, "0") == 0);
        e = ::kernel::platform::setting("AOM_SMOOTH_DEPTH_HAZE");
        smoothDepthHaze = !(e && std::strcmp(e, "0") == 0);
        fade.on = ::kernel::platform::shadowDistanceFadeOn();
        auto number = [](const char* env, float fallback, float lo, float hi) {
            const char* v = ::kernel::platform::setting(env);
            const float f = v && *v ? std::strtof(v, nullptr) : fallback;
            return std::isfinite(f) ? std::clamp(f, lo, hi) : fallback;
        };
        fade.distance = number("AOM_SHADOW_FADE_DISTANCE", 3.54f, 0.01f, 4.0f);
        fade.distanceCharacters = number("AOM_SHADOW_FADE_DISTANCE_CHARACTERS", 4.0f, 0.01f, 8.0f);
        fade.floor = number("AOM_SHADOW_FADE_FLOOR", 0.0f, 0.0f, 1.0f);
        e = ::kernel::platform::setting("AOM_SHADOW_SOFT");
        fade.soft = !(e && *e && std::atoi(e) == 0);
        fade.softness = number("AOM_SHADOW_SOFTNESS", 4.5f, 0.1f, 10.0f);
    }

    // zFog's plane: an untextured blended sprite batch of RGB 0 that writes only where the scene is
    // deeper (ZTE, ZTST GEQUAL, ATST NEVER with AFAIL FB_ONLY, no DATE) with ALPHA Cs * As + Cd.
    static bool hazeShaped(const gsp1::Batch& b) {
        if (b.topo != gsp1::P_SPRITE || (b.prim & gsp1::PRIM_TME) != 0 || (b.prim & gsp1::PRIM_ABE) == 0 ||
            (b.alpha & 0xFF) != 0x48 || (b.test & 0x7700F) != 0x51001 || b.verts.empty() || (b.verts.size() & 1) != 0)
            return false;
        for (const auto& v : b.verts)
            if (v.r != 0 || v.g != 0 || v.b != 0)
                return false;
        return true;
    }

    // Each sprite of a zFog-shaped batch on its own: a plane farther than the run's last one with a
    // different alpha is a ramp from the last one (submit, hazePlane), any other is drawn as it is.
    void submitHaze(const gsp1::Batch& b, const GsVramBackend::Tex* texOverride) {
        gsp1::Batch one = b;
        GsVramBackend::DepthMap depth{};
        const bool haveZ = getGsVramBackend().depthMap(depth);
        HazeRun* run = nullptr;
        for (int k = 0; k < hazeRunCount && !run; ++k)
            if (hazeRuns[k].scissor == b.scissor)
                run = &hazeRuns[k];
        if (!run && hazeRunCount < kHazeRuns) {
            run = &hazeRuns[hazeRunCount++];
            *run = HazeRun{b.scissor, 0, 0};
        }
        for (size_t i = 0; i + 2 <= b.verts.size(); i += 2) {
            const gsp1::Vertex& v = b.verts[i + 1];
            one.verts.assign(b.verts.begin() + static_cast<std::ptrdiff_t>(i),
                             b.verts.begin() + static_cast<std::ptrdiff_t>(i + 2));
            hazePlane.on = false;
            if (haveZ && run && v.z < run->z && v.a != run->a) {
                const double dLo = depth.viewDepth(run->z), dHi = depth.viewDepth(v.z);
                if (dLo > 0.0 && dHi > dLo) {
                    hazePlane.on = true;
                    hazePlane.zLo = run->z;
                    hazePlane.ramp[0] = static_cast<float>(dLo);
                    hazePlane.ramp[1] = static_cast<float>(dHi);
                    hazePlane.ramp[2] = static_cast<float>(run->a);
                    hazePlane.ramp[3] = static_cast<float>(v.a);
                }
            }
            hazeInner = true;
            submit(one, texOverride);
            hazeInner = false;
            hazePlane.on = false;
            if (run) {
                run->z = v.z;
                run->a = v.a;
            }
        }
    }

    void setShadowProgram(bgfx::ProgramHandle p) {
        shadowProgram = p;
        u_ssMode = bgfx::createUniform("u_ssMode", bgfx::UniformType::Vec4);
        u_ssStep = bgfx::createUniform("u_ssStep", bgfx::UniformType::Vec4);
        u_ssWeight = bgfx::createUniform("u_ssWeight", bgfx::UniformType::Vec4, 128);
        readSettings();
    }

    // The texel along u a vertex samples (FST UV, or STQ at the TEX0 width), as submit's put reads it.
    static float texelU(const gsp1::Batch& b, const gsp1::Vertex& v) {
        if (b.prim & gsp1::PRIM_FST)
            return v.u / 16.0f;
        return v.s / v.q * static_cast<float>(1u << ((b.tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK));
    }
    // A sprite or triangle of `b` spans a target `w` wide and the whole of `tex` across.
    static bool copiesWhole(const gsp1::Batch& b, const GsVramBackend::Tex& tex, float w) {
        const size_t per = b.topo == gsp1::P_SPRITE ? 2u : (b.topo == gsp1::P_TRI ? 3u : 0u);
        for (size_t i = 0; per != 0 && i + per <= b.verts.size(); i += per) {
            float x0 = 1e30f, x1 = -1e30f, u0 = 1e30f, u1 = -1e30f;
            for (size_t k = i; k < i + per; ++k) {
                x0 = std::min(x0, b.verts[k].x);
                x1 = std::max(x1, b.verts[k].x);
                u0 = std::min(u0, texelU(b, b.verts[k]));
                u1 = std::max(u1, texelU(b, b.verts[k]));
            }
            if (x1 - x0 >= w - 1.0f && u1 - u0 >= tex.w - 2.0f)
                return true;
        }
        return false;
    }
    // The sprites of `b` together span a target `w` wide and the whole of `tex` across, each one a
    // copy at the source's scale (the pond's rippled reflection copy: rows of 64-pixel tiles).
    static bool tilesWhole(const gsp1::Batch& b, const GsVramBackend::Tex& tex, float w) {
        if (b.topo != gsp1::P_SPRITE || b.verts.size() < 4 || w <= 0.0f)
            return false;
        const float k = tex.w / w;
        float x0 = 1e30f, x1 = -1e30f, u0 = 1e30f, u1 = -1e30f;
        for (size_t i = 0; i + 2 <= b.verts.size(); i += 2) {
            const float a = b.verts[i].x, c = b.verts[i + 1].x;
            const float ua = texelU(b, b.verts[i]), uc = texelU(b, b.verts[i + 1]);
            if (c - a < 1.0f || std::fabs((uc - ua) / (c - a) - k) > 0.1f * k)
                return false;
            x0 = std::min(x0, a);
            x1 = std::max(x1, c);
            u0 = std::min(u0, ua);
            u1 = std::max(u1, uc);
        }
        return x1 - x0 >= w - 1.0f && u1 - u0 >= tex.w - 2.0f;
    }

    // An FST sprite's source texels per target pixel, and the fractional texel position its pixels
    // sample bilinearly (-1 when it differs from pixel to pixel).
    static bool spriteStep(const gsp1::Batch& b, float step[2], float phase[2]) {
        if (b.topo != gsp1::P_SPRITE || (b.prim & gsp1::PRIM_FST) == 0 || b.verts.size() < 2)
            return false;
        const gsp1::Vertex& p0 = b.verts[0];
        const gsp1::Vertex& p1 = b.verts[1];
        const float x0[2] = {p0.x, p0.y}, x1[2] = {p1.x, p1.y};
        const float u0[2] = {p0.u / 16.0f, p0.v / 16.0f}, u1[2] = {p1.u / 16.0f, p1.v / 16.0f};
        for (int k = 0; k < 2; ++k) {
            if (x1[k] <= x0[k])
                return false;
            step[k] = (u1[k] - u0[k]) / (x1[k] - x0[k]);
            const float p = u0[k] + (std::ceil(x0[k]) - x0[k]) * step[k] - 0.5f;
            phase[k] = std::fabs(step[k] - std::round(step[k])) < 1e-3f ? p - std::floor(p) : -1.0f;
        }
        return true;
    }

    // One axis of the chain's kernel in rec1 texels, sampled at `h` rec1 texels per host pixel.
    // A bilinear read at a fixed phase f is two taps (1 - f at -f, f at 1 - f, mean 0); at a phase
    // that varies it averages to a tent one source texel wide. Phase 3 magnifies rec2 (a tent of one
    // rec2 texel) and phase 4 magnifies rec1 (a tent of one rec1 texel).
    static int shadowKernel(float s1, float f1, float s2, float f2, float h, float* out) {
        constexpr float d = 1.0f / 256.0f;
        auto read = [&](float unit, float phase) {
            std::vector<float> k;
            if (phase < 0.0f) {
                const int n = static_cast<int>(std::ceil(unit / d));
                for (int i = -n; i <= n; ++i)
                    k.push_back(std::max(0.0f, 1.0f - std::fabs(i * d) / unit));
            } else {
                const int a = static_cast<int>(std::lround(phase * unit / d));
                const int c = static_cast<int>(std::lround((1.0f - phase) * unit / d));
                const int n = std::max(a, c);
                k.assign(static_cast<size_t>(2 * n + 1), 0.0f);
                k[static_cast<size_t>(n - a)] += 1.0f - phase;
                k[static_cast<size_t>(n + c)] += phase;
            }
            return k;
        };
        auto conv = [](const std::vector<float>& a, const std::vector<float>& b) {
            std::vector<float> c(a.size() + b.size() - 1, 0.0f);
            for (size_t i = 0; i < a.size(); ++i)
                if (a[i] != 0.0f)
                    for (size_t j = 0; j < b.size(); ++j)
                        c[i + j] += a[i] * b[j];
            return c;
        };
        std::vector<float> k = conv(conv(read(1.0f / s1, f1), read(1.0f, f2)), read(s2, -1.0f));
        k = conv(k, read(1.0f, -1.0f));
        const int mid = static_cast<int>(k.size() / 2);
        int r = static_cast<int>(std::ceil(mid * d / h + 0.5f));
        r = std::min(r, (kShadowTaps - 1) / 2);
        const int n = 2 * r + 1;
        std::fill(out, out + n, 0.0f);
        float sum = 0.0f;
        for (int i = 0; i < static_cast<int>(k.size()); ++i) {
            const int t = static_cast<int>(std::lround((i - mid) * d / h)) + r;
            if (t >= 0 && t < n) {
                out[t] += k[static_cast<size_t>(i)];
                sum += k[static_cast<size_t>(i)];
            }
        }
        for (int i = 0; i < n; ++i)
            out[i] /= sum;
        return n;
    }

    // A full-target pass of fs_gsshadow into `view`.
    void shadowPass(bgfx::ViewId view, bgfx::TextureHandle src, const float mode[4], const float step[4],
                    const float* weight, int taps) {
        render::Vertex q[6];
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        targetQuad(q, bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f, 0xFFFFFFFFu, 0.0f, flipV ? 1.0f : 0.0f, 1.0f,
                   flipV ? 0.0f : 1.0f);
        float w[128 * 4] = {};
        for (int i = 0; i < taps && i < 128; ++i)
            w[i * 4] = weight[i];
        bgfx::setUniform(u_ssMode, mode);
        bgfx::setUniform(u_ssStep, step);
        bgfx::setUniform(u_ssWeight, w, 128);
        drawQuad(view, q, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, BGFX_STENCIL_NONE, shadowProgram, src);
    }

    // shadowDraw's chain under smoothShadows. True when the batch was drawn here (or needs no draw).
    bool smoothShadow(const gsp1::Batch& b, int texRegion, const GsVramBackend::Tex& tex, bool toDisplay, uint32_t psm,
                      bool& gsGrid) {
        GsVramBackend& vram = getGsVramBackend();
        ShadowChain& c = shadowChain;
        if (!bgfx::isValid(shadowProgram) || texRegion < 0 || b.upload)
            return false;
        float step[2], phase[2];
        if (toDisplay) {
            // Retail shadowDraw's first pass reads the count 1:1 over the display; read at the host
            // scale, the mask keeps the display's resolution instead of the GS grid's.
            if (psm == 1 && ((b.texa >> 15) & 1) != 0 &&
                vram.regions[static_cast<size_t>(texRegion)].countReplay == vram.replayNo)
                gsGrid = false;
            // Phase 4: rec1 is smooth at the host scale; the host's bilinear filter magnifies it.
            if (c.replay == vram.replayNo && c.vDone && texRegion == c.rec1)
                gsGrid = false;
            return false;
        }
        if (!spriteStep(b, step, phase))
            return false;
        const int ri = vram.regionFor(b.frame, b.scissor);
        const GsVramBackend::Region& src = vram.regions[static_cast<size_t>(texRegion)];
        if (psm == 1 && ((b.texa >> 15) & 1) != 0 && src.countReplay == vram.replayNo) {
            // Phase 1: the count's coverage over each rec1 host pixel.
            if (c.replay != vram.replayNo || c.rec1 != ri) {
                if (!vram.enhanceRoom(3))
                    return false;
                c = ShadowChain{};
                c.replay = vram.replayNo;
                c.rec1 = ri;
                c.step1[0] = step[0];
                c.step1[1] = step[1];
                c.phase1[0] = phase[0];
                c.phase1[1] = phase[1];
            }
            const bgfx::ViewId view = vram.viewFor(b.frame, b.xyoffset, b.scissor, nullptr, false);
            if (view == GsVramBackend::kNoView)
                return true;
            const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
            const float fbW = r.w, fbH = r.h;
            const bool flipV = bgfx::getCaps()->originBottomLeft;
            const float z = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
            std::vector<render::Vertex> vv;
            for (size_t i = 0; i + 2 <= b.verts.size(); i += 2) {
                const gsp1::Vertex& p0 = b.verts[i];
                const gsp1::Vertex& p1 = b.verts[i + 1];
                const uint32_t col = (static_cast<uint32_t>(p1.a) << 24) | (static_cast<uint32_t>(p1.b) << 16) |
                                     (static_cast<uint32_t>(p1.g) << 8) | p1.r;
                auto put = [&](float x, float y, float u, float v) {
                    render::Vertex o{};
                    o.x = x / fbW * 2.0f - 1.0f;
                    o.y = 1.0f - y / fbH * 2.0f;
                    o.z = z;
                    o.nz = 1.0f;
                    o.u = u / 16.0f / tex.w;
                    o.v = flipV ? 1.0f - v / 16.0f / tex.h : v / 16.0f / tex.h;
                    o.color = col;
                    vv.push_back(o);
                };
                put(p0.x, p0.y, p0.u, p0.v);
                put(p1.x, p0.y, p1.u, p0.v);
                put(p1.x, p1.y, p1.u, p1.v);
                put(p0.x, p0.y, p0.u, p0.v);
                put(p1.x, p1.y, p1.u, p1.v);
                put(p0.x, p1.y, p0.u, p1.v);
            }
            const uint32_t n = static_cast<uint32_t>(vv.size());
            if (n == 0 || bgfx::getAvailTransientVertexBuffer(n, render::Vertex::layout) < n)
                return true;
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, n, render::Vertex::layout);
            std::memcpy(tvb.data, vv.data(), n * sizeof(render::Vertex));
            const uint64_t sc = b.scissor;
            const float kx = r.pw / fbW, ky = r.ph / fbH;
            const float sx0 = std::ceil((sc & gsp1::SCISSOR_MASK) * kx - 0.5f);
            const float sx1 = std::ceil((((sc >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1) * kx - 0.5f);
            const float sy0 = std::ceil(((sc >> gsp1::SCISSOR_SCAY0_SHIFT) & gsp1::SCISSOR_MASK) * ky - 0.5f);
            const float sy1 = std::ceil((((sc >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1) * ky - 0.5f);
            if (sx1 > sx0 && sy1 > sy0)
                bgfx::setScissor(static_cast<uint16_t>(sx0), static_cast<uint16_t>(sy0),
                                 static_cast<uint16_t>(sx1 - sx0), static_cast<uint16_t>(sy1 - sy0));
            const float mode[4] = {0.0f, static_cast<float>(b.texa & gsp1::TEXA_TA0_MASK), static_cast<float>(src.pw),
                                   static_cast<float>(src.ph)};
            const float zero[4] = {};
            bgfx::setUniform(u_ssMode, mode);
            bgfx::setUniform(u_ssStep, zero);
            bgfx::setVertexBuffer(0, &tvb);
            bgfx::setTexture(0, s_texColor, tex.handle,
                             BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
            AOM_DBG_DRAW(view, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, n);
            bgfx::submit(view, shadowProgram);
            const float all[4] = {0.0f, 0.0f, static_cast<float>(r.pw), static_cast<float>(r.ph)};
            vram.noteDrawn(all);
            return true;
        }
        if (c.replay != vram.replayNo)
            return false;
        if (texRegion == c.rec1 && ri != c.rec1 && (c.rec2 < 0 || c.rec2 == ri)) {
            // Phase 2: the horizontal kernel, rec1 -> a host target; rec2 is not drawn.
            if (c.hDone)
                return true;
            if (!vram.enhanceRoom(2))
                return false;
            const GsVramBackend::Region& r1 = vram.regions[static_cast<size_t>(c.rec1)];
            for (int k = 0; k < 2; ++k) {
                // A wide rec1's w texels span its centre, not its sides (auto fit).
                const float h =
                    k == 0 ? static_cast<float>(r1.w) / (r1.pw - 2 * r1.mx) : static_cast<float>(r1.h) / r1.ph;
                ShadowKernelCache& kc = shadowKernels[k];
                const float key[5] = {c.step1[k], c.phase1[k], step[k], phase[k], h};
                if (std::memcmp(key, kc.key, sizeof(key)) != 0) {
                    std::memcpy(kc.key, key, sizeof(key));
                    kc.taps = shadowKernel(key[0], key[1], key[2], key[3], key[4], kc.weight);
                    if (AOM_DBG_ON(DiagGsvram))
                        SDL_Log("[gs-vram] smooth shadow axis %d: step1 %.4f phase1 %.4f step2 %.4f phase2 %.4f "
                                "host %.4f -> %d taps",
                                k, key[0], key[1], key[2], key[3], key[4], kc.taps);
                }
                c.taps[k] = kc.taps;
                std::memcpy(c.weight[k], kc.weight, sizeof(kc.weight));
            }
            const int temp = vram.hostRegion(kShadowTempTag, c.rec1);
            const bgfx::ViewId view = vram.hostView(temp);
            if (view == GsVramBackend::kNoView)
                return false;
            const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(c.rec1)];
            const float mode[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            const float st[4] = {1.0f / r.pw, 0.0f, static_cast<float>(c.taps[0]), 0.0f};
            vram.twinColorFill(r);
            shadowPass(view, r.color, mode, st, c.weight[0], c.taps[0]);
            c.rec2 = ri;
            c.hDone = true;
            return true;
        }
        if (c.hDone && texRegion == c.rec2 && ri == c.rec1) {
            // Phase 3: the vertical kernel, the host target -> rec1.
            if (c.vDone)
                return true;
            const int temp = vram.hostRegion(kShadowTempTag, c.rec1);
            const bgfx::ViewId view = vram.viewFor(b.frame, b.xyoffset, b.scissor, nullptr, false);
            if (view == GsVramBackend::kNoView)
                return true;
            const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(temp)];
            const float mode[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            const float st[4] = {0.0f, 1.0f / r.ph, static_cast<float>(c.taps[1]), 0.0f};
            vram.twinColorFill(r);
            shadowPass(view, r.color, mode, st, c.weight[1], c.taps[1]);
            const float all[4] = {0.0f, 0.0f, static_cast<float>(r.pw), static_cast<float>(r.ph)};
            vram.noteDrawn(all);
            c.vDone = true;
            return true;
        }
        return false;
    }

    static constexpr size_t kExactBlendPrims = 16;

    // The backdrop plate in a caption strip's art (hints and alerts: a translucent dark box behind
    // the text), read once per decoded page and row: the most common texel, when it fills at least
    // 60% of its bounding box, covers an eighth of the strip and is at least half opaque. The
    // calligraphic captions' glow is faint (GS alpha ~0x0E) and scattered, so it never qualifies.
    struct CaptionPlate {
        bool valid = false;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // texels in the 512x64 strip, exclusive end
        uint32_t rgba = 0;                   // decoded RGBA8, GS alpha 0x80 -> 0xFF
    };
    std::unordered_map<uint64_t, CaptionPlate> captionPlates;

    const CaptionPlate& captionPlate(const gslm::Decoded& d, int32_t row) {
        const uint64_t key = d.key ^ (static_cast<uint64_t>(row) * 0x9E3779B97F4A7C15ull);
        const auto it = captionPlates.find(key);
        if (it != captionPlates.end())
            return it->second;
        if (captionPlates.size() >= 256)
            captionPlates.clear();
        CaptionPlate& p = captionPlates[key];
        const int y0 = row * 64;
        if (d.w < 512 || y0 < 0 || static_cast<uint32_t>(y0 + 64) > d.h || d.rgba.empty())
            return p;
        std::unordered_map<uint32_t, int> count;
        for (int y = y0; y < y0 + 64; ++y)
            for (int x = 0; x < 512; ++x) {
                const uint32_t c = d.rgba[static_cast<size_t>(y) * d.w + x];
                if ((c >> 24) != 0)
                    ++count[c];
            }
        uint32_t best = 0;
        int n = 0;
        for (const auto& kv : count)
            if (kv.second > n) {
                n = kv.second;
                best = kv.first;
            }
        if (n == 0 || (best >> 24) < 0x80)
            return p;
        int bx0 = 512, by0 = 64, bx1 = -1, by1 = -1;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 512; ++x)
                if (d.rgba[static_cast<size_t>(y0 + y) * d.w + x] == best) {
                    bx0 = std::min(bx0, x);
                    by0 = std::min(by0, y);
                    bx1 = std::max(bx1, x);
                    by1 = std::max(by1, y);
                }
        const int area = (bx1 - bx0 + 1) * (by1 - by0 + 1);
        if (n * 10 < area * 6 || area * 8 < 512 * 64)
            return p;
        p.valid = true;
        p.x0 = bx0;
        p.y0 = by0;
        p.x1 = bx1 + 1;
        p.y1 = by1 + 1;
        p.rgba = best;
        if (AOM_DBG_ON(DiagText))
            SDL_Log("[text-probe] caption plate row %d: texels %d,%d..%d,%d rgba %08x (%d of %d)", row, p.x0, p.y0,
                    p.x1, p.y1, best, n, area);
        return p;
    }

    // The host size of a caption strip drawn over x0..x1, y0..y1 of the frame buffer.
    bool captionStripSize(float x0, float y0, float x1, float y1, float& vw, float& vh, float& fbW, float& fbH,
                          float& crop, CaptionStripSize& out) const {
        float vx, vy, pw, ph;
        if (!displayRect(vx, vy, vw, vh, pw, ph))
            return false;
        fbW = static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
        fbH = static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
        const float cx = (x0 + x1) * 0.5f;
        // While split cuts the display (cropX), only its shown columns hold the text.
        crop = getGsVramBackend().cropX() / vw * fbW;
        out.hostW = (x1 - x0) / fbW * vw;
        out.hostH = (y1 - y0) / fbH * vh;
        out.maxW = 2.0f * std::max(0.0f, std::min(cx - crop, fbW - crop - cx)) / fbW * vw;
        out.maxH = std::max(0.0f, std::min(y1, fbH)) / fbH * vh;
        return true;
    }

    // Once a frame, before the tick: the coming subtitles are rasterised on a worker, so none waits for its raster.
    void captionsAhead() {
        if (!haveDisplayFrame)
            return;
        aom_captionsAheadHost(
            [](void* self, int32_t yOffset, CaptionStripSize* out) {
                // st_dispcaption's sprite: 512 x 64, centred across, its bottom edge yOffset above the screen's.
                const auto& s = *static_cast<const GsPath1Backend*>(self);
                float vw, vh, fbW, fbH, crop;
                const uint64_t sc = s.displayScissor;
                const float half = (((sc >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1) * 0.5f;
                const float y1 =
                    static_cast<float>(((sc >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1) - yOffset;
                return s.captionStripSize(half - 256.0f, y1 - 64.0f, half + 256.0f, y1, vw, vh, fbW, fbH, crop, *out);
            },
            this);
    }

    // A caption strip (st_dispcaption: one FST sprite, u 0..512 and v 64*row..+64 of the texture
    // the last texTransRequest packet left in TEX0_1) drawn from the font texture instead, when
    // aom_captionTextHost has one. Position, fade and blending stay the game's.
    bool captionText(const gsp1::Batch& b) {
        if (kickedTexObj == 0 || b.topo != gsp1::P_SPRITE || b.verts.size() != 2 ||
            (b.prim & (gsp1::PRIM_FST | gsp1::PRIM_TME)) != (gsp1::PRIM_FST | gsp1::PRIM_TME) || b.tex0 != kickedTex0 ||
            !haveDisplayFrame || !getGsVramBackend().isDisplay(b.frame))
            return false;
        const gsp1::Vertex& p0 = b.verts[0];
        const gsp1::Vertex& p1 = b.verts[1];
        if (p0.u != 8 || p1.u != 0x2008 || p0.v < 8 || (p0.v - 8) % 1024 != 0 || p1.v != p0.v + 1024)
            return false;
        const int32_t row = (p0.v - 8) / 1024;
        float vw, vh, fbW, fbH, crop;
        CaptionStripSize strip;
        if (p1.x <= p0.x || p1.y <= p0.y || !captionStripSize(p0.x, p0.y, p1.x, p1.y, vw, vh, fbW, fbH, crop, strip))
            return false;
        const float hostW = strip.hostW, hostH = strip.hostH, maxW = strip.maxW, maxH = strip.maxH;
        const float cx = (p0.x + p1.x) * 0.5f;
        float ink = 1.0f, drawW = hostW, drawH = hostH;
        const CaptionPlate* plate = nullptr;
        if (b.upload) {
            const CaptionPlate& cp = captionPlate(*b.upload, row);
            if (cp.valid)
                plate = &cp;
        }
        if (plate) {
            // The plate as a flat quad (the art's texel colour modulated by the game's vertex colour),
            // then the text set inside it.
            const float sx = (p1.x - p0.x) / 512.0f, sy = (p1.y - p0.y) / 64.0f;
            float x0 = p0.x + plate->x0 * sx, x1 = p0.x + plate->x1 * sx;
            float y0 = p0.y + plate->y0 * sy;
            const float y1 = p0.y + plate->y1 * sy;
            const float plateHostW = (x1 - x0) / fbW * vw, plateHostH = (y1 - y0) / fbH * vh;
            const float pcx = (x0 + x1) * 0.5f;
            const float plateMaxW = 2.0f * std::max(0.0f, std::min(pcx - crop, fbW - crop - pcx)) / fbW * vw;
            const float plateMaxH = std::max(0.0f, std::min(y1, fbH)) / fbH * vh;
            flushOpenDraw();
            const bgfx::TextureHandle h{aom_captionTextHost(kickedTexObj, row, plateHostW, plateHostH, plateMaxW,
                                                            plateMaxH, plate->x1 - plate->x0, plate->y1 - plate->y0,
                                                            &ink, &drawW, &drawH)};
            if (!bgfx::isValid(h))
                return false;
            if (drawW != plateHostW || drawH != plateHostH) {
                // hint_size: the plate and its text scaled about the plate's centre and bottom edge.
                const float w = drawW / vw * fbW;
                x0 = pcx - w * 0.5f;
                x1 = pcx + w * 0.5f;
                y0 = y1 - drawH / vh * fbH;
            }
            const uint32_t pc = plate->rgba;
            const uint32_t pa = (pc >> 24) >= 0xFF ? 0x80u : (pc >> 24) / 2;
            gsp1::Batch q = b;
            q.prim = static_cast<uint16_t>(q.prim & ~gsp1::PRIM_TME);
            q.verts[0].x = x0;
            q.verts[0].y = y0;
            q.verts[1].x = x1;
            q.verts[1].y = y1;
            for (gsp1::Vertex& v : q.verts) {
                v.r = static_cast<uint8_t>(std::min(255u, (pc & 0xFF) * v.r / 0x80));
                v.g = static_cast<uint8_t>(std::min(255u, ((pc >> 8) & 0xFF) * v.g / 0x80));
                v.b = static_cast<uint8_t>(std::min(255u, ((pc >> 16) & 0xFF) * v.b / 0x80));
                v.a = static_cast<uint8_t>(pa * v.a / 0x80);
            }
            submit(q);
            gsp1::Batch c = b;
            c.verts[0].x = x0;
            c.verts[0].y = y0;
            c.verts[1].x = x1;
            c.verts[1].y = y1;
            c.verts[0].v = 8;
            c.verts[1].v = 1024 + 8;
            c.tex1 = 0x20;
            c.clamp = 0x5;
            for (gsp1::Vertex& v : c.verts) {
                v.r = static_cast<uint8_t>(v.r * ink + 0.5f);
                v.g = static_cast<uint8_t>(v.g * ink + 0.5f);
                v.b = static_cast<uint8_t>(v.b * ink + 0.5f);
            }
            GsVramBackend::Tex t;
            t.handle = h;
            t.w = 512.0f;
            t.h = 64.0f;
            t.uploaded = true;
            submit(c, &t);
            return true;
        }
        flushOpenDraw();
        const bgfx::TextureHandle h{
            aom_captionTextHost(kickedTexObj, row, hostW, hostH, maxW, maxH, 0, 0, &ink, &drawW, &drawH)};
        if (!bgfx::isValid(h))
            return false;
        gsp1::Batch c = b;
        if (drawW != hostW || drawH != hostH) {
            // subtitle_size / hint_size: the same centre and bottom edge, the font texture's size.
            const float w = drawW / vw * fbW, hgt = drawH / vh * fbH;
            c.verts[0].x = cx - w * 0.5f;
            c.verts[1].x = cx + w * 0.5f;
            c.verts[0].y = p1.y - hgt;
        }
        c.tex1 = 0x20;  // MMAG LINEAR: the font texture is at host resolution
        c.clamp = 0x5;  // CLAMP, CLAMP
        for (gsp1::Vertex& v : c.verts) {
            v.v = static_cast<uint16_t>(v.v - row * 1024);
            v.r = static_cast<uint8_t>(v.r * ink + 0.5f);
            v.g = static_cast<uint8_t>(v.g * ink + 0.5f);
            v.b = static_cast<uint8_t>(v.b * ink + 0.5f);
        }
        GsVramBackend::Tex t;
        t.handle = h;
        t.w = 512.0f;
        t.h = 64.0f;
        t.uploaded = true;
        submit(c, &t);
        return true;
    }

    // One pass of a staff-roll line (renderTextWithAlignment / renderCharacterSprite): the
    // string its glyph sprites spell (cell (c & 15, c >> 4) of a 16x16-cell atlas; a gap is a space)
    // and the run they cover. Batches [first, last) share the ALPHA of the pass.
    struct StaffRollPass {
        size_t first = 0, last = 0;
        std::string text;
        float x0 = 0, x1 = 0, y0 = 0;
    };
    // The passes of a packet that is nothing but glyph sprites from a square atlas in TEX0 `tex0`
    // (`cell` = its side / 16): false for any other packet.
    static bool staffRollSpell(const std::vector<gsp1::Batch>& bs, uint64_t tex0, int& cell,
                               std::vector<StaffRollPass>& passes) {
        passes.clear();
        const int tw = 1 << ((tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK),
                  th = 1 << ((tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK);
        if (bs.empty() || tw != th || tw < 16)
            return false;
        cell = tw / 16;
        for (size_t i = 0; i < bs.size(); ++i) {
            const gsp1::Batch& b = bs[i];
            if (b.topo != gsp1::P_SPRITE ||
                (b.prim & (gsp1::PRIM_FST | gsp1::PRIM_TME)) != (gsp1::PRIM_FST | gsp1::PRIM_TME) || b.tex0 != tex0 ||
                b.verts.empty() || b.verts.size() % 2 != 0)
                return false;
            if (passes.empty() || b.alpha != bs[passes.back().first].alpha)
                passes.push_back(StaffRollPass{i, i});
            StaffRollPass& p = passes.back();
            p.last = i + 1;
            for (size_t k = 0; k < b.verts.size(); k += 2) {
                const gsp1::Vertex& a = b.verts[k];
                const gsp1::Vertex& z = b.verts[k + 1];
                if ((a.u & 15) != 8 || (a.v & 15) != 8 || z.v != a.v + cell * 16)
                    return false;
                const int u = (a.u - 8) >> 4, v = (a.v - 8) >> 4;
                if (u % cell != 0 || v % cell != 0)
                    return false;
                const int c = (v / cell) * 16 + u / cell;
                if (c < 0x21 || c > 0x7A)
                    return false;
                if (p.text.empty()) {
                    p.x0 = a.x;
                    p.y0 = a.y;
                } else if (a.y != p.y0 || a.x < p.x1 - 0.01f) {
                    return false;
                } else if (a.x > p.x1 + 0.01f) {
                    p.text += ' ';
                }
                p.text += static_cast<char>(c);
                p.x1 = z.x;
            }
        }
        if (passes.size() > 2)
            return false;
        for (const StaffRollPass& p : passes)
            if (p.text != passes[0].text)
                return false;
        return true;
    }

    // A staff-roll line (one packet of glyph sprites from the texture the last texTransRequest
    // packet named, an optional shadow pass then the main pass) drawn as one quad of font text per
    // pass, when aom_staffRollTextHost has the line. Position, alpha and blending stay the game's.
    bool staffRollText(const std::vector<gsp1::Batch>& bs) {
        std::vector<StaffRollPass> passes;
        int cell = 0;
        if (kickedTexObj == 0 || !staffRollSpell(bs, kickedTex0, cell, passes))
            return false;
        for (const gsp1::Batch& b : bs)
            if (!getGsVramBackend().isDisplay(b.frame))
                return false;
        float vx, vy, vw, vh, pw, ph;
        if (!displayRect(vx, vy, vw, vh, pw, ph))
            return false;
        const float fbH = static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
        const float scale = vh / fbH;
        gsp1::Batch quads[2];
        GsVramBackend::Tex texs[2];
        for (size_t i = 0; i < passes.size(); ++i) {
            const StaffRollPass& p = passes[i];
            float box[4];
            const bgfx::TextureHandle h{aom_staffRollTextHost(kickedTexObj, p.text.c_str(), p.x0, p.x1, p.y0,
                                                              static_cast<float>(cell), scale, box)};
            if (!bgfx::isValid(h))
                return false;
            gsp1::Batch& c = quads[i];
            c = bs[p.first];
            c.verts.assign(bs[p.first].verts.begin(), bs[p.first].verts.begin() + 2);
            c.verts[0].x = box[0];
            c.verts[0].y = box[1];
            c.verts[0].u = 8;
            c.verts[0].v = 8;
            c.verts[1].x = box[0] + box[2];
            c.verts[1].y = box[1] + box[3];
            c.verts[1].u = static_cast<uint16_t>(box[2] * 16.0f + 8.0f);
            c.verts[1].v = static_cast<uint16_t>(box[3] * 16.0f + 8.0f);
            c.tex1 = 0x20;  // MMAG LINEAR: the font texture is at host resolution
            c.clamp = 0x5;  // CLAMP, CLAMP
            texs[i].handle = h;
            texs[i].w = box[2];
            texs[i].h = box[3];
            texs[i].uploaded = true;
        }
        for (size_t i = 0; i < passes.size(); ++i)
            submit(quads[i], &texs[i]);
        return true;
    }

    // A GS primitive batch, drawn with the GS's per-pixel pipeline: alpha test (with AFAIL), DATE,
    // Z test and write (GS Z as host depth, GsVramBackend::depthOf), blend, and the channel masks.
    // texOverride: the texture instead of the one TEX0 names (captionText).
    void submit(const gsp1::Batch& b, const GsVramBackend::Tex* texOverride = nullptr) {
        if (fade.composite && !fadeCountRead(b)) {
            flushOpenDraw();
            fadeComposite();
        }
        submitBatch(b, texOverride);
    }

    // One submitBatch draw: false when the transient buffer has no room for it.
    bool submitKeyed(const DrawKey& k, const render::Vertex* vd, uint32_t n) {
        if (bgfx::getAvailTransientVertexBuffer(n, render::Vertex::layout) < n) {
            ++keyedDrops;
            return false;
        }
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, n, render::Vertex::layout);
        std::memcpy(tvb.data, vd, n * sizeof(render::Vertex));
        if (k.haveScissor)
            bgfx::setScissor(k.scissor[0], k.scissor[1], k.scissor[2], k.scissor[3]);
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setState(k.state, k.rgba);
        if (k.haze) {
            bgfx::setUniform(u_hazeRamp, k.u[0]);
            bgfx::setUniform(u_hazeProj, k.u[1]);
            bgfx::setUniform(u_hazeNdc, k.u[2]);
            bgfx::setTexture(0, s_hazeDepth, bgfx::TextureHandle{k.tex0}, k.tex0Flags);
        } else {
            bgfx::setUniform(u_gsTex, k.u[0]);
            bgfx::setUniform(u_gsPrim, k.u[1]);
            bgfx::setUniform(u_gsTest, k.u[2]);
            bgfx::setUniform(u_gsBlend, k.u[3]);
            bgfx::setUniform(u_gsFix, k.u[4]);
            bgfx::setUniform(u_gsGrid, k.u[5]);
            bgfx::setTexture(0, s_texColor, bgfx::TextureHandle{k.tex0}, k.tex0Flags);
            bgfx::setTexture(1, s_dstColor, bgfx::TextureHandle{k.tex1}, k.tex1Flags);
        }
#if AOM_DEBUG_TOOLS
        if (aom::dbg::DrawDump* const dd = aom::dbg::drawDump()) {
            dd->suppress = true;
            AOM_DBG_DRAW(k.view, k.state, n);
            dd->suppress = false;
            aom::dbg::drawDumpPath1(k.view, &k, sizeof(k), vd, n, sizeof(render::Vertex));
        } else {
            AOM_DBG_DRAW(k.view, k.state, n);
        }
#endif
        bgfx::submit(k.view, bgfx::ProgramHandle{k.program});
        twinCover(k, vd, n);
        return true;
    }

    // AOM_TWIN_LEAN: a draw of fs_gstex_plain_tex / _col (no alpha test, no destination read) with no blend, every
    // channel written and no depth test but ALWAYS writes every pixel its sprites cover inside its scissor: each group
    // of six vertices whose positions take two x and two y values is one sprite (GsVramBackend::twinCleared).
    void twinCover(const DrawKey& k, const render::Vertex* vd, uint32_t n) {
        constexpr uint64_t kAll = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        const uint64_t dt = k.state & BGFX_STATE_DEPTH_TEST_MASK;
        if (k.haze || n == 0 || n % 6 != 0 || (k.state & kAll) != kAll || (k.state & BGFX_STATE_BLEND_MASK) != 0 ||
            (k.state & BGFX_STATE_CULL_MASK) != 0 || (dt != 0 && dt != BGFX_STATE_DEPTH_TEST_ALWAYS) ||
            (k.program != plainLeanProgram[0].idx && k.program != plainLeanProgram[1].idx) ||
            GsVramBackend::twinLeanLevel() < 2)
            return;
        GsVramBackend::Region* const r = getGsVramBackend().twinWaiting(k.view);
        if (r == nullptr)
            return;
        for (uint32_t i = 0; i < n; i += 6) {
            float b[4] = {vd[i].x, vd[i].y, vd[i].x, vd[i].y};
            for (uint32_t j = i + 1; j < i + 6; ++j) {
                b[0] = std::min(b[0], vd[j].x);
                b[1] = std::min(b[1], vd[j].y);
                b[2] = std::max(b[2], vd[j].x);
                b[3] = std::max(b[3], vd[j].y);
            }
            // Two triangles of three corners each whose shared corners are opposite: the whole rectangle.
            int corner[6];
            bool rect = b[0] < b[2] && b[1] < b[3];
            for (uint32_t j = 0; j < 6 && rect; ++j) {
                const render::Vertex& v = vd[i + j];
                rect = (v.x == b[0] || v.x == b[2]) && (v.y == b[1] || v.y == b[3]);
                corner[j] = (v.x == b[2] ? 1 : 0) | (v.y == b[3] ? 2 : 0);
            }
            if (!rect)
                continue;
            const int t1 = (1 << corner[0]) | (1 << corner[1]) | (1 << corner[2]);
            const int t2 = (1 << corner[3]) | (1 << corner[4]) | (1 << corner[5]);
            const int shared = t1 & t2;
            const bool diagonal = shared == ((1 << 0) | (1 << 3)) || shared == ((1 << 1) | (1 << 2));
            if (corner[0] != corner[1] && corner[1] != corner[2] && corner[0] != corner[2] && corner[3] != corner[4] &&
                corner[4] != corner[5] && corner[3] != corner[5] && (t1 | t2) == 15 && diagonal)
                getGsVramBackend().twinCleared(*r, b, k.haveScissor ? k.scissor : nullptr);
        }
    }

    // The open draw (OpenDraw), submitted. Called before anything else in a kick may draw into its view.
    void flushOpenDraw() {
        flushCountResolve();
        OpenDraw& o = openDraw;
        if (!o.open)
            return;
        o.open = false;
        if (submitKeyed(o.key, o.v.data(), static_cast<uint32_t>(o.v.size())))
            return;
        // No room for the whole: each draw on its own, as without the merge.
        size_t at = 0;
        for (const uint32_t n : o.parts) {
            submitKeyed(o.key, o.v.data() + at, n);
            at += n;
        }
    }

    // A submitBatch draw: added to the open draw when its key matches, else submitted, or opened inside a kick.
    // `alone`: submitted on its own whatever its key.
    bool drawKeyed(const DrawKey& k, const render::Vertex* vd, uint32_t n, bool alone) {
        OpenDraw& o = openDraw;
        if (kickDepth > 0 && mergeDraws() && !alone) {
            if (!o.open || std::memcmp(&o.key, &k, sizeof(k)) != 0) {
                flushOpenDraw();
                o.open = true;
                o.key = k;
                o.v.clear();
                o.parts.clear();
            }
            o.v.insert(o.v.end(), vd, vd + n);
            o.parts.push_back(n);
            return true;
        }
        flushOpenDraw();
        return submitKeyed(k, vd, n);
    }

    void submitBatch(const gsp1::Batch& b, const GsVramBackend::Tex* texOverride) {
        if (!bgfx::isValid(clipTexProgram) || !haveView0 || b.verts.empty())
            return;
        // Photo mode's fog strength: each zFog plane's alpha, the weight bgDraw gives the blurred background.
        const PhotoImage& photo = photoImage();
        if (photo.frame && photo.fog != 1.0f && !hazeInner && !photoHazeScaled && hazeShaped(b)) {
            gsp1::Batch scaled = b;
            for (gsp1::Vertex& v : scaled.verts)
                v.a = static_cast<uint8_t>(std::min(128L, std::lround(v.a * photo.fog)));
            photoHazeScaled = true;
            submitBatch(scaled, texOverride);
            photoHazeScaled = false;
            return;
        }
        if (smoothDepthHaze && !hazeInner) {
            if (bgfx::isValid(hazeProgram) && hazeShaped(b)) {
                submitHaze(b, texOverride);
                return;
            }
            hazeRunCount = 0;
        }
        GsVramBackend& vram = getGsVramBackend();
        const bool toDisplay = vram.isDisplay(b.frame);
        if (!toDisplay && !vram.active)
            return;
        if (!toDisplay && wrapsSum(b)) {
            flushBeforeCount();
            submitCount(b);
            return;
        }

        const bool textured = (b.prim & gsp1::PRIM_TME) != 0;
        GsVramBackend::Tex tex;
        int texRegion = -1;
        if (textured) {
            tex = texOverride ? *texOverride
                  : b.upload  ? uploadTexture(*b.upload)
                              : vram.textureFor(b.tex0, nullptr, &texRegion);
            if (!bgfx::isValid(tex.handle)) {
                ++skippedTextured;
                return;
            }
        }

        // Frame pixels -> NDC. The display is the 4:3 rect the sprite backend presents the frame
        // buffer in; a region is its own FBW*64 x height pixels at the display's host scale, between
        // its sides when it is wide.
        float vw, vh, vx, vy, pw, ph, fbW, fbH;
        bool wideTarget = false;
        bool tiled = false;  // tilesWhole: the tiles at the target's edges reach its sides
        if (toDisplay) {
            if (!displayRect(vx, vy, vw, vh, pw, ph) || pw <= 0 || ph <= 0)
                return;
            // The displayed frame is the root DC's scissor rectangle (512x448 in this game).
            fbW = static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
            fbH = static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
            wideTarget = vram.presentOwn && vram.wideFrame();
        } else {
            const int ri = vram.regionFor(b.frame, b.scissor);
            // Auto fit: a whole wide source copied over the whole region makes the region wide.
            if (textured && tex.us < 1.0f && vram.wideFrame())
                tiled = tilesWhole(b, tex, vram.regions[static_cast<size_t>(ri)].w);
            if (textured && tex.us < 1.0f && vram.regions[static_cast<size_t>(ri)].mx == 0 && vram.wideFrame() &&
                (tiled || copiesWhole(b, tex, vram.regions[static_cast<size_t>(ri)].w)))
                vram.widen(ri);
            if (textured && !texOverride && !b.upload)
                tex = vram.displayForRegion(tex, ri);
            const GsVramBackend::Region& r = vram.regions[static_cast<size_t>(ri)];
            fbW = static_cast<float>(r.w);
            fbH = static_cast<float>(r.h);
            pw = static_cast<float>(r.pw);
            vw = static_cast<float>(r.pw - 2 * r.mx);
            vh = ph = static_cast<float>(r.ph);
            vx = static_cast<float>(r.mx);
            vy = 0;
            wideTarget = r.mx != 0;
        }
        // Auto fit: PS2 pixels the target adds on each side.
        const float sideE = wideTarget ? vx * fbW / vw : 0.0f;
        const uint32_t psm = static_cast<uint32_t>((b.tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        // A region is held at the host's scale, so a bilinear read that must see GS texels filters on
        // the GS grid: a PSMCT24 read with TEXA.AEM (alpha per texel before filtering: shadowDraw's
        // count read) and any read of a region such a read filled (shadowDraw's blur is its grids).
        bool gsGrid = false;
        if (textured && texRegion >= 0 && ((b.tex1 >> 5) & 1) != 0) {
            gsGrid = (psm == 1 && ((b.texa >> 15) & 1) != 0) ||
                     vram.regions[static_cast<size_t>(texRegion)].gridReplay == vram.replayNo;
        }
        if (textured && !toDisplay)
            vram.regions[static_cast<size_t>(vram.regionFor(b.frame, b.scissor))].gridReplay =
                gsGrid ? vram.replayNo : ~0u;
        if ((fade.on || fade.soft) && fade.ranReplay != vram.replayNo && toDisplay && texRegion >= 0 && psm == 1 &&
            ((b.texa >> 15) & 1) != 0 && vram.regions[static_cast<size_t>(texRegion)].countReplay == vram.replayNo) {
            flushOpenDraw();
            fadeRun(b);
        }
        if (gsGrid && smoothShadows) {
            flushOpenDraw();
            if (smoothShadow(b, texRegion, tex, toDisplay, psm, gsGrid))
                return;
        }

        // TEST: ZTE / ZTST, ATE / ATST / AREF / AFAIL, DATE / DATM. ZBUF.ZMSK. FRAME.FBMSK.
        const bool zte = ((b.test >> 16) & 1) != 0;
        const uint32_t ztst = static_cast<uint32_t>((b.test >> 17) & 3);
        if (zte && ztst == gsp1::ZTST_NEVER)
            return;  // NEVER: no pixel passes
        const bool zmsk = ((b.zbuf >> 32) & 1) != 0;
        const bool ate = (b.test & 1) != 0;
        const uint32_t atst = ate ? static_cast<uint32_t>((b.test >> 1) & 7) : 1u;
        const uint32_t aref = static_cast<uint32_t>((b.test >> gsp1::TEST_AREF_SHIFT) & gsp1::TEST_AREF_MASK);
        const uint32_t afail = static_cast<uint32_t>((b.test >> 12) & 3);
        const uint32_t date = ((b.test >> 14) & 1) ? (((b.test >> 15) & 1) ? 2u : 1u) : 0u;
        const uint32_t fbmsk = static_cast<uint32_t>(b.frame >> 32);
        uint64_t colorMask = 0;
        if ((fbmsk & 0x000000FFu) != 0x000000FFu)
            colorMask |= BGFX_STATE_WRITE_R;
        if ((fbmsk & 0x0000FF00u) != 0x0000FF00u)
            colorMask |= BGFX_STATE_WRITE_G;
        if ((fbmsk & 0x00FF0000u) != 0x00FF0000u)
            colorMask |= BGFX_STATE_WRITE_B;
        const uint64_t alphaMask = (fbmsk & 0xFF000000u) != 0xFF000000u ? BGFX_STATE_WRITE_A : 0;

        // Z: the host depth of every vertex's GS Z; the test in host order (larger GS Z nearer).
        GsVramBackend::DepthMap depth{};
        const bool useZ = zte && vram.depthMap(depth);
        uint64_t depthTest = 0;
        if (useZ) {
            switch (ztst) {
            case gsp1::ZTST_ALWAYS:
                depthTest = BGFX_STATE_DEPTH_TEST_ALWAYS;
                break;
            case gsp1::ZTST_GEQUAL:
                depthTest = BGFX_STATE_DEPTH_TEST_LEQUAL;
                break;
            default:
                depthTest = BGFX_STATE_DEPTH_TEST_LESS;
                break;
            }
        } else if (zte && ztst >= 2) {
            ++skippedDepth;  // no camera to place GS Z
            return;
        }

        uint64_t blend = 0;
        uint32_t blendRgba = 0;
        bool shaderBlend = false;
        float truncMode = 0.0f;
        if (b.prim & gsp1::PRIM_ABE) {
            shaderBlend = !blendState(b.alpha, blend, blendRgba) || (b.colclamp & 1) == 0;
            const int A = static_cast<int>(b.alpha & 3), B = static_cast<int>((b.alpha >> 2) & 3);
            const int C = static_cast<int>((b.alpha >> 4) & 3), D = static_cast<int>((b.alpha >> 6) & 3);
            bool hiAs = false;
            if (!shaderBlend && C == 0) {
                // C = As above 0x80 is a factor above 1.0, which a UNORM blend factor clamps. As is the
                // vertex alpha untextured or under TCC 0, At under DECAL, At x Av >> 7 under MODULATE.
                const bool tcc = ((b.tex0 >> 34) & 1) != 0, decal = ((b.tex0 >> 35) & 3) == 1;
                const bool texHi = textured && tcc && texOverride == nullptr && b.upload && !b.upload->alphaHi.empty();
                const bool vertAs = !textured || !tcc || !decal;
                hiAs = texHi;
                for (const auto& v : b.verts)
                    hiAs = hiAs || (vertAs && v.a > 0x80);
                shaderBlend = hiAs;
            }
            // Cs * As + Cd with As above 0x80 needs no read: the shader's Cs * As >> 7 past 255 is clamped to 255 by
            // the RGBA8 target before ONE / ONE adds Cd, and COLCLAMP clamps the sum to 255 either way. The display
            // only: a region reader skips prepareRegion.
            if (hiAs && toDisplay && !hazePlane.on && A == 0 && B == 2 && D == 1 && addHiNoRead())
                shaderBlend = false;
            if (!shaderBlend && A == 0 && B == 2 && D == 1) {
                blend =
                    BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE,
                                                   BGFX_STATE_BLEND_ZERO) |
                    BGFX_STATE_BLEND_EQUATION_SEPARATE(BGFX_STATE_BLEND_EQUATION_ADD, BGFX_STATE_BLEND_EQUATION_ADD);
                blendRgba = 0;
                truncMode = 1.0f;
            } else if (!toDisplay && b.verts.size() <= kExactBlendPrims * (b.topo == gsp1::P_TRI ? 3u : 2u)) {
                shaderBlend = true;
            }
            if (shaderBlend) {
                blend = 0;
                blendRgba = 0;
                truncMode = 0.0f;
            }
        }
        const bool readsDst = date != 0 || shaderBlend;
        // A smooth depth-haze plane: decided once its depth copy is in hand (the !readsDst branch).
        bool hazeOn = false;
        bgfx::TextureHandle hazeDepth = BGFX_INVALID_HANDLE;

        // Pixel passes. ATST ALWAYS: one pass, every write. Otherwise the pixels that pass the
        // alpha test take every write and those that fail take AFAIL's (KEEP: none, FB_ONLY: RGBA,
        // ZB_ONLY: Z, RGB_ONLY: RGB).
        struct Pass {
            bool failing;
            uint64_t writes;
        };
        Pass passes[2];
        int npass = 0;
        const uint64_t zWrite = (useZ && !zmsk) ? BGFX_STATE_WRITE_Z : 0;
        if (atst != gsp1::ATST_NEVER)
            passes[npass++] = Pass{false, colorMask | alphaMask | zWrite};
        if (atst != gsp1::ATST_ALWAYS) {
            uint64_t w = 0;
            switch (afail) {
            case gsp1::AFAIL_FB_ONLY:
                w = colorMask | alphaMask;
                break;
            case gsp1::AFAIL_ZB_ONLY:
                w = zWrite;
                break;
            case gsp1::AFAIL_RGB_ONLY:
                w = colorMask;
                break;
            default:
                break;
            }
            if (w)
                passes[npass++] = Pass{true, w};
        }
        if (npass == 0)
            return;
        // The view's no-Z (GsVramBackend::viewFor): the draw's passes write no Z (ATST NEVER with AFAIL FB_ONLY too).
        bool passesWriteZ = false;
        for (int k = 0; k < npass; ++k)
            passesWriteZ = passesWriteZ || (passes[k].writes & BGFX_STATE_WRITE_Z) != 0;
        const bool viewNoZ =
            GsVramBackend::ptclNoZ() && (zWrite == 0 || (GsVramBackend::ptclNoZDraws() && !passesWriteZ));

        const uint64_t prim = 0;

        const int per = b.topo == gsp1::P_POINT ? 1 : (b.topo == gsp1::P_TRI ? 3 : 2);
        const float ndcNear = bgfx::getCaps()->homogeneousDepth ? 0.0f : 0.5f;
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float tw = static_cast<float>(1u << ((b.tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK));
        const float th = static_cast<float>(1u << ((b.tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK));
        // PRIM FGE: C = (F*C + (255-F)*FOGCOL) / 255 with the vertex's F and the FOGCOL register.
        const bool fge = (b.prim & gsp1::PRIM_FGE) != 0 && !textured;
        const uint32_t fcR = static_cast<uint32_t>(b.fogcol & 0xFF);
        const uint32_t fcG = static_cast<uint32_t>((b.fogcol >> 8) & 0xFF);
        const uint32_t fcB = static_cast<uint32_t>((b.fogcol >> 16) & 0xFF);
        auto put = [&](std::vector<render::Vertex>& out, const gsp1::Vertex& c, const gsp1::Vertex& t, float x,
                       float y) {
            render::Vertex o{};
            o.x = (vx + x / fbW * vw) / pw * 2.0f - 1.0f;
            o.y = 1.0f - (vy + y / fbH * vh) / ph * 2.0f;
            o.z = ndcNear;
            if (useZ)
                o.z = depth(hazeOn ? hazePlane.zLo : c.z);
            o.nz = 1.0f;
            if (textured) {
                float u, v;
                if (b.prim & gsp1::PRIM_FST) {
                    u = t.u / 16.0f;
                    v = t.v / 16.0f;
                }  // FST: UV texels
                else {
                    u = t.s / t.q * tw;
                    v = t.t / t.q * th;
                }  // STQ
                o.u = tex.u0 + u / tex.w * tex.us;
                o.v = flipV && !tex.uploaded ? 1.0f - v / tex.h : v / tex.h;
            }
            uint32_t r = c.r, g = c.g, bl = c.b;
            if (fge) {
                const uint32_t F = c.fog;
                r = (F * r + (255u - F) * fcR) / 255u;
                g = (F * g + (255u - F) * fcG) / 255u;
                bl = (F * bl + (255u - F) * fcB) / 255u;
            }
            o.color = (static_cast<uint32_t>(c.a) << 24) | (bl << 16) | (g << 8) | r;
            out.push_back(o);
        };
        auto onPlane = [&](render::Vertex* o, const float (*at)[2], const float (*to)[2], int n) {
            const float ex1 = at[1][0] - at[0][0], ey1 = at[1][1] - at[0][1];
            const float ex2 = at[2][0] - at[0][0], ey2 = at[2][1] - at[0][1];
            const float det = ex1 * ey2 - ex2 * ey1;
            auto attrs = [](const render::Vertex& v, float a[7]) {
                a[0] = v.u;
                a[1] = v.v;
                a[2] = v.z;
                for (int ch = 0; ch < 4; ++ch)
                    a[3 + ch] = static_cast<float>((v.color >> (8 * ch)) & 0xFF);
            };
            float a0[7], a1[7], a2[7], gx[7] = {}, gy[7] = {};
            attrs(o[0], a0);
            attrs(o[1], a1);
            attrs(o[2], a2);
            if (std::fabs(det) > 1e-6f) {
                for (int i = 0; i < 7; ++i) {
                    const float d1 = a1[i] - a0[i], d2 = a2[i] - a0[i];
                    gx[i] = (d1 * ey2 - d2 * ey1) / det;
                    gy[i] = (ex1 * d2 - ex2 * d1) / det;
                }
            }
            for (int k = 0; k < n; ++k) {
                const float mx = to[k][0] - at[k][0] - 0.5f, my = to[k][1] - at[k][1] - 0.5f;
                float a[7];
                attrs(o[k], a);
                for (int i = 0; i < 7; ++i)
                    a[i] += gx[i] * mx + gy[i] * my;
                o[k].x = (vx + to[k][0] / fbW * vw) / pw * 2.0f - 1.0f;
                o[k].y = 1.0f - (vy + to[k][1] / fbH * vh) / ph * 2.0f;
                o[k].u = a[0];
                o[k].v = a[1];
                if (useZ)
                    o[k].z = a[2];
                uint32_t col = 0;
                for (int ch = 0; ch < 4; ++ch)
                    col |= static_cast<uint32_t>(std::clamp(std::lround(a[3 + ch]), 0L, 255L)) << (8 * ch);
                o[k].color = col;
            }
        };
        // Auto fit: a primitive spanning the whole
        // target reaches the target's sides, its attributes re-evaluated on its own plane, when it
        // is untextured or reads a wide source; a 2D draw of an edge-anchored packet moves by
        // hudShift (kick).
        const bool extendOk = wideTarget && (!textured || tex.us < 1.0f);
        const float hud = toDisplay && (!zte || ztst == gsp1::ZTST_ALWAYS) ? hudShift : 0.0f;
        auto fullWidth = [&](const gsp1::Vertex* p, int n, float& c) {
            float x0 = 1e30f, x1 = -1e30f;
            for (int k = 0; k < n; ++k) {
                x0 = std::min(x0, p[k].x);
                x1 = std::max(x1, p[k].x);
            }
            c = (x0 + x1) * 0.5f;
            return x1 - x0 >= fbW - 1.0f;
        };
        auto sideX = [&](float x, float c) {
            float X = c + (x - c) * ((fbW + 2.0f * sideE) / fbW);
            if (X > -sideE && X < 1.0f - sideE)
                X = -sideE;
            if (X < fbW + sideE && X > fbW + sideE - 1.0f)
                X = fbW + sideE;
            return X;
        };
        // One primitive's vertices and its host-pixel rectangle.
        auto build = [&](const gsp1::Vertex* p, std::vector<render::Vertex>& out, float rect[4]) {
            const size_t first = out.size();
            float c = 0.0f;
            const bool full = (b.topo == gsp1::P_SPRITE || b.topo == gsp1::P_TRI) && (extendOk || hud != 0.0f) &&
                              fullWidth(p, b.topo == gsp1::P_SPRITE ? 2 : 3, c);
            const bool extend = full && extendOk;
            if (b.topo == gsp1::P_SPRITE) {
                const float x0 = p[0].x, y0 = p[0].y, x1 = p[1].x, y1 = p[1].y;
                gsp1::Vertex t01 = p[0];
                t01.u = p[1].u;
                t01.s = p[1].s;  // (x1, y0)
                gsp1::Vertex t10 = p[0];
                t10.v = p[1].v;
                t10.t = p[1].t;  // (x0, y1)
                put(out, p[1], p[0], x0, y0);
                put(out, p[1], t01, x1, y0);
                put(out, p[1], p[1], x1, y1);
                put(out, p[1], p[0], x0, y0);
                put(out, p[1], p[1], x1, y1);
                put(out, p[1], t10, x0, y1);
                const float cy0 = std::ceil(y0), cy1 = std::ceil(y1);
                float cx0 = extend ? sideX(x0, c) : std::ceil(x0), cx1 = extend ? sideX(x1, c) : std::ceil(x1);
                if (!extend && tiled && extendOk) {
                    if (x0 <= 0.5f)
                        cx0 = -sideE;
                    if (x1 >= fbW - 0.5f)
                        cx1 = fbW + sideE;
                }
                const float at[6][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y0}, {x1, y1}, {x0, y1}};
                const float to[6][2] = {{cx0, cy0}, {cx1, cy0}, {cx1, cy1}, {cx0, cy0}, {cx1, cy1}, {cx0, cy1}};
                onPlane(&out[first], at, to, 6);
            } else if (b.topo == gsp1::P_TRI) {
                for (int k = 0; k < per; ++k)
                    put(out, p[k], p[k], p[k].x, p[k].y);
                const float at[3][2] = {{p[0].x, p[0].y}, {p[1].x, p[1].y}, {p[2].x, p[2].y}};
                if (extend) {
                    const float to[3][2] = {
                        {sideX(p[0].x, c), p[0].y}, {sideX(p[1].x, c), p[1].y}, {sideX(p[2].x, c), p[2].y}};
                    onPlane(&out[first], at, to, 3);
                } else {
                    onPlane(&out[first], at, at, 3);
                }
            } else if (b.topo == gsp1::P_POINT) {
                // The GS writes one pixel for a point: that GS pixel's square, not one host pixel.
                const float x0 = p[0].x, y0 = p[0].y, x1 = x0 + 1.0f, y1 = y0 + 1.0f;
                put(out, p[0], p[0], x0, y0);
                put(out, p[0], p[0], x1, y0);
                put(out, p[0], p[0], x1, y1);
                put(out, p[0], p[0], x0, y0);
                put(out, p[0], p[0], x1, y1);
                put(out, p[0], p[0], x0, y1);
            } else {
                // The GS steps a line along its major axis one pixel per step, so it is one GS
                // pixel across the minor axis: a band that wide, not a one-host-pixel line.
                const bool xMajor = std::fabs(p[1].x - p[0].x) >= std::fabs(p[1].y - p[0].y);
                const float ox = xMajor ? 0.0f : 0.5f, oy = xMajor ? 0.5f : 0.0f;
                const float cx0 = p[0].x + 0.5f, cy0 = p[0].y + 0.5f, cx1 = p[1].x + 0.5f, cy1 = p[1].y + 0.5f;
                put(out, p[0], p[0], cx0 - ox, cy0 - oy);
                put(out, p[1], p[1], cx1 - ox, cy1 - oy);
                put(out, p[1], p[1], cx1 + ox, cy1 + oy);
                put(out, p[0], p[0], cx0 - ox, cy0 - oy);
                put(out, p[1], p[1], cx1 + ox, cy1 + oy);
                put(out, p[0], p[0], cx0 + ox, cy0 + oy);
            }
            if (hudSizeK != 1.0f && toDisplay && (!zte || ztst == 1)) {
                const float ax = (vx + hudSizeAx / fbW * vw) / pw * 2.0f - 1.0f;
                const float ay = 1.0f - (vy + hudSizeAy / fbH * vh) / ph * 2.0f;
                for (size_t i = first; i < out.size(); ++i) {
                    out[i].x = ax + (out[i].x - ax) * hudSizeK;
                    out[i].y = ay + (out[i].y - ay) * hudSizeK;
                }
            }
            if (hud != 0.0f && !full) {
                const float dx = hud / fbW * vw / pw * 2.0f;
                for (size_t i = first; i < out.size(); ++i)
                    out[i].x += dx;
            }
            rect[0] = rect[1] = 1e30f;
            rect[2] = rect[3] = -1e30f;
            for (size_t i = first; i < out.size(); ++i) {
                const float hx = (out[i].x + 1.0f) * 0.5f * pw, hy = (1.0f - out[i].y) * 0.5f * ph;
                rect[0] = std::min(rect[0], std::floor(hx) - 1.0f);
                rect[1] = std::min(rect[1], std::floor(hy) - 1.0f);
                rect[2] = std::max(rect[2], std::ceil(hx) + 1.0f);
                rect[3] = std::max(rect[3], std::ceil(hy) + 1.0f);
            }
        };

        const uint64_t sc = b.scissor;
        const float sx0 = static_cast<float>(sc & gsp1::SCISSOR_MASK),
                    sx1 = static_cast<float>((sc >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK);
        const float sy0 = static_cast<float>((sc >> gsp1::SCISSOR_SCAY0_SHIFT) & gsp1::SCISSOR_MASK),
                    sy1 = static_cast<float>((sc >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK);
        const bool haveScissor = sx1 >= sx0 && sy1 >= sy0;
        // Host pixels whose centre lies in the scissor, so the 64-pixel SCISSOR_1 columns of a
        // tiled spriteTexFast (0x40017ECC..0x40017EF0) tile the target with no gap or overlap
        // when a column edge falls between host pixels (a 1844-wide display: 230.5 per column).
        // On a wide target a scissor edge at the target's edge reaches the target's side; an
        // edge-anchored packet's scissor moves with it. A packet moved inward while split (hud < 0)
        // starts left of the target; the edge is held at 0, as setScissor takes unsigned pixels.
        const bool side0 = wideTarget && sx0 <= 0.0f, side1 = wideTarget && sx1 + 1.0f >= fbW;
        const float px0 = side0 ? 0.0f : std::max(0.0f, std::ceil(vx + (sx0 + hud) / fbW * vw - 0.5f));
        const float px1 = side1 ? pw : std::ceil(vx + (sx1 + 1 + hud) / fbW * vw - 0.5f);
        const float py0 = std::ceil(vy + sy0 / fbH * vh - 0.5f), py1 = std::ceil(vy + (sy1 + 1) / fbH * vh - 0.5f);

        const float uTex[4] = {
            static_cast<float>((b.tex0 >> 34) & 1),            // TCC
            ((b.tex0 >> 35) & 3) == 1 ? 1.0f : 0.0f,           // TFX DECAL
            psm == 1 && !b.upload ? 1.0f : 0.0f,               // PSMCT24 target
            static_cast<float>(b.texa & gsp1::TEXA_TA0_MASK),  // TEXA.TA0
        };
        const float uBlend[4] = {
            static_cast<float>(b.alpha & 3),
            static_cast<float>((b.alpha >> 2) & 3),
            static_cast<float>((b.alpha >> 4) & 3),
            static_cast<float>((b.alpha >> 6) & 3),
        };
        const float uFix[4] = {static_cast<float>((b.alpha >> gsp1::ALPHA_FIX_SHIFT) & gsp1::ALPHA_FIX_MASK),
                               static_cast<float>(b.colclamp & 1), gsGrid ? tex.w : 0.0f, gsGrid ? tex.h : 0.0f};
        const float uGrid[4] = {tex.u0, 0.0f, tex.us, 1.0f};

        // Framebuffer fetch (OpenGL ES) or an input attachment (Vulkan): a destination reader reads its own pixel of
        // the bound target, in the target's view.
        const bool fetchDst = readsDst && bgfx::isValid(clipTexFetchProgram) && vram.readsInPass(b.frame);
        // A reader variant leaves out the GS-grid filter and the alpha test, which never discards under ATST NEVER
        // (drawn as its AFAIL pass) or ALWAYS; fs_gstex_rblend has the blend (Cs - Cd) * As + Cd.
        const bool readLean = readsDst && readVariants() && textured && !gsGrid &&
                              (atst == gsp1::ATST_NEVER || atst == gsp1::ATST_ALWAYS);
        const int readVariant = !readLean                                              ? -1
                                : date != 0 && !shaderBlend                            ? 0
                                : date == 0 && shaderBlend && (b.alpha & 0xFF) == 0x44 ? 1
                                                                                       : -1;
        const bgfx::ProgramHandle readVariantProgram =
            readVariant < 0 ? bgfx::ProgramHandle{bgfx::kInvalidHandle}
                            : (fetchDst ? readFetchProgram : readProgram)[static_cast<size_t>(readVariant)];
        // A primitive that reads no destination draws with fs_gstex_plain, or without its GS-grid filter and alpha
        // test when it needs neither (the same test as the readers'): fs_gstex_plain_tex or fs_gstex_plain_col.
        const bgfx::ProgramHandle plainProgram = plainLean() && !gsGrid &&
                                                         (atst == gsp1::ATST_NEVER || atst == gsp1::ATST_ALWAYS) &&
                                                         bgfx::isValid(plainLeanProgram[textured ? 0 : 1])
                                                     ? plainLeanProgram[textured ? 0 : 1]
                                                     : clipTexPlainProgram;
        const bgfx::ProgramHandle texProgram = bgfx::isValid(readVariantProgram)                 ? readVariantProgram
                                               : fetchDst                                        ? clipTexFetchProgram
                                               : readsDst || !bgfx::isValid(clipTexPlainProgram) ? clipTexProgram
                                                                                                 : plainProgram;
        // A destination reader in its target's view sees the primitives drawn before it inside one draw only with
        // OpenGL ES's framebuffer fetch; a Vulkan input attachment orders reads between draws (a barrier before each).
        const bool alone = fetchDst && bgfx::getRendererType() != bgfx::RendererType::OpenGLES;
        // Draw `vv` (whole primitives, already in the target's device coordinates, vs_gsclip_tex)
        // into `view`, reading `dst` when the primitive needs it.
        auto draw = [&](bgfx::ViewId view, const render::Vertex* vd, uint32_t n, bgfx::TextureHandle dst) {
            for (int k = 0; k < npass; ++k) {
                uint64_t state = passes[k].writes | prim | blend;
                if (useZ)
                    state |= depthTest;
                DrawKey key;
                std::memset(&key, 0, sizeof(key));
                key.view = view;
                key.state = state;
                key.rgba = blendRgba;
                if (haveScissor) {
                    key.haveScissor = 1;
                    key.scissor[0] = static_cast<uint16_t>(px0);
                    key.scissor[1] = static_cast<uint16_t>(py0);
                    key.scissor[2] = static_cast<uint16_t>(px1 - px0);
                    key.scissor[3] = static_cast<uint16_t>(py1 - py0);
                }
                if (hazeOn) {
                    float proj4[4], ndc[2];
                    vram.softTerms(proj4, ndc);
                    const float uNdc[4] = {ndc[0], ndc[1], 0.0f, 0.0f};
                    key.haze = 1;
                    key.program = hazeProgram.idx;
                    std::memcpy(key.u[0], hazePlane.ramp, sizeof(key.u[0]));
                    std::memcpy(key.u[1], proj4, sizeof(key.u[1]));
                    std::memcpy(key.u[2], uNdc, sizeof(key.u[2]));
                    key.tex0 = hazeDepth.idx;
                    key.tex0Flags = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
                    key.tex1 = bgfx::kInvalidHandle;
                    if (!drawKeyed(key, vd, n, alone))
                        return;
                    continue;
                }
                const float uPrim[4] = {
                    textured ? 1.0f : 0.0f,
                    ((b.texa >> 15) & 1) ? 1.0f : 0.0f,  // TEXA.AEM
                    static_cast<float>(date),
                    shaderBlend ? 1.0f : 0.0f,
                };
                const float uTest[4] = {static_cast<float>(atst), static_cast<float>(aref),
                                        passes[k].failing ? 1.0f : 0.0f, truncMode};
                key.program = texProgram.idx;
                std::memcpy(key.u[0], uTex, sizeof(key.u[0]));
                std::memcpy(key.u[1], uPrim, sizeof(key.u[1]));
                std::memcpy(key.u[2], uTest, sizeof(key.u[2]));
                std::memcpy(key.u[3], uBlend, sizeof(key.u[3]));
                std::memcpy(key.u[4], uFix, sizeof(key.u[4]));
                std::memcpy(key.u[5], uGrid, sizeof(key.u[5]));
                key.tex0 = (textured ? tex.handle : vram.whiteTexture()).idx;
                key.tex0Flags = textured ? GsVramBackend::samplerFlags(b.tex1, b.clamp) : 0;
                key.tex1 = (bgfx::isValid(dst) ? dst : vram.whiteTexture()).idx;
                key.tex1Flags = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
                if (!drawKeyed(key, vd, n, alone))
                    return;
            }
        };

        // Everything build() reads besides the batch: a held tick's replay with the same values submits
        // the vertices the tick converted (keptVerts).
        auto batchKey = [&]() {
            BatchKey k;
            std::memset(&k, 0, sizeof(k));
            const float f[kBatchKeyFloats] = {vx,  vy,    vw,  vh,     pw,     ph,    fbW,
                                              fbH, sideE, hud, tex.u0, tex.us, tex.w, tex.h};
            std::memcpy(k.f, f, sizeof(f));
            k.hazeZ = hazeOn ? hazePlane.zLo : 0u;
            k.useZ = useZ ? 1 : 0;
            k.hazeOn = hazeOn ? 1 : 0;
            k.extend = extendOk ? 1 : 0;
            if (useZ)
                k.depth = depth;
            return k;
        };
        std::vector<render::Vertex>& vv = submitVerts;
        vv.clear();
        vv.reserve(b.verts.size() * 3);
        if (!readsDst) {
            const bool hazeWanted = hazePlane.on && useZ && alphaMask != 0;
            bool hit = false;
            BatchVerts* kept = nullptr;
            float all[4] = {1e30f, 1e30f, -1e30f, -1e30f};
            // A smooth haze plane's vertices depend on its view (hazeOn); the others' are built before it.
            auto vertices = [&]() {
                kept = keptVerts(b, batchKey(), hit);
                if (hit) {
                    std::memcpy(all, kept->all, sizeof(all));
                    return;
                }
                if (dropsVertices())
                    return;
                for (size_t i = 0; i + per <= b.verts.size(); i += per) {
                    float r[4];
                    build(&b.verts[i], vv, r);
                    all[0] = std::min(all[0], r[0]);
                    all[1] = std::min(all[1], r[1]);
                    all[2] = std::max(all[2], r[2]);
                    all[3] = std::max(all[3], r[3]);
                }
                if (kept) {
                    kept->v = vv;
                    std::memcpy(kept->all, all, sizeof(all));
                    kept->valid = true;
                }
            };
            if (!hazeWanted)
                vertices();
            const bool noZ = zWrite == 0 && GsVramBackend::ptclNoZ();
            vram.ptclKeepRun = !hazeWanted && toDisplay && noZ && vram.particleKeepsRun(all, pw, ph);
            // AOM_TWIN_LEAN: whether the draw reads its target's colour (a blend) or depth (a depth test).
            vram.hintNoColorRead = !hazeWanted && blend == 0;
            vram.hintNoDepthRead = !hazeWanted && (!useZ || depthTest == BGFX_STATE_DEPTH_TEST_ALWAYS);
            // countZero: an untextured sprite draw of fs_gstex_plain_col (no alpha test, no destination read) with no
            // blend, no depth test but ALWAYS and one pass writing colour may write RGB 0 over all its sprites.
            const int zeroRegion = !toDisplay && !hazeWanted && countZeroOn() && nativePasses() && !textured &&
                                           b.topo == gsp1::P_SPRITE && blend == 0 && npass == 1 &&
                                           (passes[0].writes & BGFX_STATE_WRITE_RGB) != 0 &&
                                           (!useZ || depthTest == BGFX_STATE_DEPTH_TEST_ALWAYS) &&
                                           texProgram.idx == plainLeanProgram[1].idx
                                       ? vram.regionFor(b.frame, b.scissor)
                                       : -1;
            const uint64_t zeroClock0 = zeroRegion >= 0 ? vram.regions[static_cast<size_t>(zeroRegion)].drawClock : 0;
            const bgfx::ViewId view =
                hazeWanted
                    ? vram.hazeView(b.frame, b.xyoffset, b.scissor, hazeDepth, viewNoZ && GsVramBackend::ptclNoZDraws())
                    : vram.viewFor(b.frame, b.xyoffset, b.scissor, nullptr, false, false, nullptr, nullptr, viewNoZ);
            vram.ptclKeepRun = false;
            vram.hintNoColorRead = vram.hintNoDepthRead = false;
            if (view == GsVramBackend::kNoView)
                return;
            if (hazeWanted && bgfx::isValid(hazeDepth)) {
                // RGB stays Cs * As + Cd = Cd; the alpha written is the ramp.
                hazeOn = true;
                blend = 0;
                blendRgba = 0;
                npass = 1;
                passes[0] = Pass{false, alphaMask};
            }
            if (!toDisplay && useZ) {
                const int ri = vram.regionFor(b.frame, b.scissor);
                bool passWritesZ = false;
                for (int k = 0; k < npass; ++k)
                    passWritesZ = passWritesZ || (passes[k].writes & BGFX_STATE_WRITE_Z) != 0;
                prepareRegion(view, ri, b.zbuf, b.xyoffset, b.test,
                              nativePasses() && ztst == gsp1::ZTST_ALWAYS && !passWritesZ && !hazeOn);
                if (zWrite != 0 && !hazeOn)
                    markZAhead(ri, b.zbuf, b.xyoffset);
            }
            if (hazeWanted)
                vertices();
            const std::vector<render::Vertex>& out = hit ? kept->v : vv;
            if (out.empty())
                return;
            const uint32_t drops0 = keyedDrops;
            draw(view, out.data(), static_cast<uint32_t>(out.size()), BGFX_INVALID_HANDLE);
            if (zeroRegion >= 0 && keyedDrops == drops0 &&
                std::all_of(out.begin(), out.end(),
                            [](const render::Vertex& o) { return (o.color & 0xFFFFFFu) == 0; })) {
                const uint16_t zsc[4] = {static_cast<uint16_t>(px0), static_cast<uint16_t>(py0),
                                         static_cast<uint16_t>(px1 - px0), static_cast<uint16_t>(py1 - py0)};
                noteZeroDraw(zeroRegion, zeroClock0, passes[0].writes & BGFX_STATE_WRITE_RGB, out.data(),
                             static_cast<uint32_t>(out.size()), haveScissor ? zsc : nullptr);
            }
            vram.noteDrawn(all);
            return;
        }
        // Destination readers: each primitive sees the target as the primitives before it left it.
        bool hit = false;
        BatchVerts* const kept = keptVerts(b, batchKey(), hit);
        size_t primNo = 0;
        for (size_t i = 0; i + per <= b.verts.size(); i += per, ++primNo) {
            const render::Vertex* pv = nullptr;
            uint32_t pn = 0;
            float r[4] = {1e30f, 1e30f, -1e30f, -1e30f};
            if (hit) {
                pv = kept->v.data() + kept->start[primNo];
                pn = kept->start[primNo + 1] - kept->start[primNo];
                std::memcpy(r, kept->rect[primNo].data(), sizeof(r));
            } else if (!dropsVertices()) {
                vv.clear();
                build(&b.verts[i], vv, r);
                if (kept) {
                    kept->start.push_back(static_cast<uint32_t>(kept->v.size()));
                    kept->v.insert(kept->v.end(), vv.begin(), vv.end());
                    kept->rect.push_back({r[0], r[1], r[2], r[3]});
                }
                pv = vv.data();
                pn = static_cast<uint32_t>(vv.size());
            }
            if (haveScissor) {
                r[0] = std::max(r[0], px0);
                r[1] = std::max(r[1], py0);
                r[2] = std::min(r[2], px1);
                r[3] = std::min(r[3], py1);
            }
            bgfx::TextureHandle copy = BGFX_INVALID_HANDLE;
            const bgfx::ViewId view = !fetchDst ? vram.viewWithCopy(b.frame, b.xyoffset, b.scissor, r, copy, viewNoZ)
                                      : vram.replaying ? vram.viewFor(b.frame, b.xyoffset, b.scissor, nullptr, false,
                                                                      false, nullptr, nullptr, viewNoZ)
                                                       : GsVramBackend::kNoView;
            if (view == GsVramBackend::kNoView || (!fetchDst && !bgfx::isValid(copy))) {
                ++skippedDst;
                return;
            }
            if (pn == 0)
                return;
#if AOM_DEBUG_TOOLS
            aom::dbg::drawDumpDstPrim();
#endif
            draw(view, pv, pn, copy);
            vram.noteDrawn(r);
        }
        if (kept && !hit) {
            kept->start.push_back(static_cast<uint32_t>(kept->v.size()));
            kept->valid = true;
        }
    }

    GsVramBackend::Tex uploadTexture(const gslm::Decoded& d) {
        GsVramBackend::Tex t;
        UploadTex& u = uploadTex[d.key];
        if (!bgfx::isValid(u.h) && d.w && d.h && d.alphaHi.size() == d.rgba.size()) {
            // GS alpha above 0x80: RGBA16F, alpha A / 128 there (fs_gstex reads alpha x 128 either way).
            std::vector<uint16_t> h(d.rgba.size() * 4);
            for (size_t i = 0; i < d.rgba.size(); ++i) {
                const uint32_t c = d.rgba[i], a = d.alphaHi[i];
                for (int k = 0; k < 3; ++k)
                    h[i * 4 + k] = bx::halfFromFloat(static_cast<float>((c >> (8 * k)) & 0xFF) / 255.0f);
                h[i * 4 + 3] = bx::halfFromFloat(a <= 0x80 ? static_cast<float>(c >> 24) / 255.0f
                                                           : static_cast<float>(a) / 128.0f);
            }
            u.h = bgfx::createTexture2D(static_cast<uint16_t>(d.w), static_cast<uint16_t>(d.h), false, 1,
                                        bgfx::TextureFormat::RGBA16F, BGFX_SAMPLER_NONE,
                                        bgfx::copy(h.data(), static_cast<uint32_t>(h.size() * 2)));
        } else if (!bgfx::isValid(u.h) && d.w && d.h)
            u.h = bgfx::createTexture2D(static_cast<uint16_t>(d.w), static_cast<uint16_t>(d.h), false, 1,
                                        bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE,
                                        bgfx::copy(d.rgba.data(), static_cast<uint32_t>(d.rgba.size() * 4)));
        u.lastFrame = frameNo;
        t.handle = u.h;
        t.w = static_cast<float>(d.w);
        t.h = static_cast<float>(d.h);
        t.uploaded = true;
        return t;
    }

    // AOM_GSLM_DUMP=<file>: one line per frame of digests of the GS local memory, its CLUT, page
    // generations and write clocks, and of every texture decoded from it (A/B equality of host changes).
    void dumpLocalMemory() {
        static std::FILE* const s_f = [] {
            const char* p = std::getenv("AOM_GSLM_DUMP");
            return p ? std::fopen(p, "w") : nullptr;
        }();
        if (!s_f)
            return;
        interp.digestDecodes = true;
        auto h64 = [](const void* p, size_t n) {
            const uint8_t* b = static_cast<const uint8_t*>(p);
            uint64_t h = 0x9E3779B97F4A7C15ull ^ n;
            for (size_t i = 0; i + 8 <= n; i += 8) {
                uint64_t v;
                std::memcpy(&v, b + i, 8);
                h = (h ^ v) * 0x100000001B3ull;
                h ^= h >> 29;
            }
            return h;
        };
        const gslm::LocalMemory& m = localMemory;
        std::fprintf(s_f,
                     "%u w=%016llx clut=%016llx cbp=%u,%u gen=%016llx pclk=%016llx mut=%llu xfers=%u px=%u uns=%u "
                     "clk=%llu dec=%u/%u dech=%016llx\n",
                     frameNo, static_cast<unsigned long long>(h64(m.w.data(), m.w.size() * 4)),
                     static_cast<unsigned long long>(h64(m.clut, sizeof(m.clut))), m.cbp0, m.cbp1,
                     static_cast<unsigned long long>(h64(m.pageGen.data(), m.pageGen.size() * 4)),
                     static_cast<unsigned long long>(h64(m.pageClock.data(), m.pageClock.size() * 8)),
                     static_cast<unsigned long long>(m.mut), m.transfers, m.pixelsWritten, m.unsupported,
                     static_cast<unsigned long long>(m.clock ? *m.clock : 0), interp.cnt.decodes,
                     interp.cnt.decodedPixels, static_cast<unsigned long long>(interp.decodeDigest));
        std::fflush(s_f);
    }

    void endFrame() {
        if (settingsSeen != ::kernel::platform::settingsGeneration())
            readSettings();
        ++frameNo;
        for (auto it = uploadTex.begin(); it != uploadTex.end();) {
            if (frameNo - it->second.lastFrame > 120) {
                if (bgfx::isValid(it->second.h))
                    bgfx::destroy(it->second.h);
                it = uploadTex.erase(it);
            } else {
                ++it;
            }
        }
        // A packet opened but never chained never reaches the GS.
        for (const auto& p : pendingHost)
            hostUnchained += static_cast<uint32_t>(p.second.size());
        pendingHost.clear();
        hostDrawn.clear();
        sharedKicked.clear();
        dumpLocalMemory();
        if (!AOM_DBG_ON(DiagGsPath1))
            return;
        ++frames;
        if (frames % 300 != 0)
            return;
        for (const auto& s : stats)
            SDL_Log("[gs-path1] layer=%d chains=%u kicks=%u drawnVerts=%u textured=%u vuCmds=%u", s.first,
                    s.second.chains, s.second.kicks, s.second.drawn, s.second.textured, s.second.vu);
        for (const auto& p : primSeen)
            SDL_Log("[gs-path1] prim=0x%03X verts=%u", p.first, p.second);
        for (const auto& f : frameSeen)
            SDL_Log("[gs-path1] FRAME=0x%016llX batches=%u", static_cast<unsigned long long>(f.first), f.second);
        SDL_Log("[gs-path1] displayFrame=%llx", static_cast<unsigned long long>(displayFrame));
        SDL_Log("[gs-path1] frames=%u skipped textured=%u depth=%u dst=%u frame=%u hostDrawn=%u aborted=%u "
                "hostDraws=%u unchained=%u",
                frames, skippedTextured, skippedDepth, skippedDst, skippedFrame, skippedHost, interp.cnt.aborted,
                hostQueued, hostUnchained);
        SDL_Log("[gs-path1] image transfers=%u pixels=%u unsupported=%u upload textures=%u decodes=%u decodedPixels=%u",
                localMemory.transfers, localMemory.pixelsWritten, localMemory.unsupported,
                static_cast<unsigned>(uploadTex.size()), interp.cnt.decodes, interp.cnt.decodedPixels);
        stats.clear();
        primSeen.clear();
        frameSeen.clear();
    }
};

inline GsPath1Backend& getGsPath1Backend() {
    static GsPath1Backend instance;
    return instance;
}

}  // namespace kernel
