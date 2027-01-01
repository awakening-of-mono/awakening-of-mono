#pragma once

#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "../platform/settings_backend.h"

#include "../../debug/debug_hooks_backend.h"
#include "../../debug/view_kinds.h"
#include "../../shaders/embedded_shaders.h"
#include "camera_interp_backend.h"
#include "post_aa_backend.h"
#include "render_backend.h"
#include "gs_hw_fields.h"

// hide_hud / hud_size: the gauge the running thread draws, -1 for none; hidden while hide_hud is on
// (link/bridges/hide_hud.h).
extern "C" int aom_hudElementNow();
extern "C" bool aom_hudHiddenNow();

namespace kernel {

struct GsVramBackend {
    enum : uint8_t {
        R_TEX0_1 = 0x06,
        R_TEX0_2 = 0x07,
        R_CLAMP_1 = 0x08,
        R_CLAMP_2 = 0x09,
        R_TEX1_1 = 0x14,
        R_TEX1_2 = 0x15,
        R_XYOFFSET_1 = 0x18,
        R_XYOFFSET_2 = 0x19,
        R_TEXA = 0x3B,
        R_SCISSOR_1 = 0x40,
        R_SCISSOR_2 = 0x41,
        R_ALPHA_1 = 0x42,
        R_ALPHA_2 = 0x43,
        R_TEST_1 = 0x47,
        R_TEST_2 = 0x48,
        R_FRAME_1 = 0x4C,
        R_FRAME_2 = 0x4D,
        R_ZBUF_1 = 0x4E,
        R_ZBUF_2 = 0x4F,
    };
    static constexpr bgfx::ViewId kSegFirst = 30, kSegLast = 98, kPresent = 99;
    static constexpr bgfx::ViewId kNoView = UINT16_MAX;
    // The menu pointer (platform/host_menu_cursor_backend.h): ordered after every view but ImGui's.
    static constexpr bgfx::ViewId kHostCursor = 1;
    static constexpr uint32_t kMaxViews = BGFX_CONFIG_MAX_VIEWS;
    static_assert(kMaxViews >= 512, "CMakeLists.txt sets BGFX_CONFIG_MAX_VIEWS to 512");
    // Segment n (n >= 1; segment 0 is view 0) draws in view 30 + n - 1 up to 98, then in 110..149,
    // 151..199, 201..253, 3..29 and 256.., the ids BloomBackend (100.., 150), the model preview (200),
    // the menu pointer (1), photo mode's panel and album with the debug rects (2), the debug lines (254) and ImGui
    // (255) leave free.
    static constexpr size_t kSegCount = (kSegLast - kSegFirst + 1) + 40 + 49 + 53 + 27 + (kMaxViews - 256);
    static bgfx::ViewId segView(size_t n) {
        size_t k = n - 1;
        if (k <= static_cast<size_t>(kSegLast - kSegFirst))
            return static_cast<bgfx::ViewId>(kSegFirst + k);
        k -= kSegLast - kSegFirst + 1;
        if (k < 40)
            return static_cast<bgfx::ViewId>(110 + k);
        k -= 40;
        if (k < 49)
            return static_cast<bgfx::ViewId>(151 + k);
        k -= 49;
        if (k < 53)
            return static_cast<bgfx::ViewId>(201 + k);
        k -= 53;
        if (k < 27)
            return static_cast<bgfx::ViewId>(3 + k);
        k -= 27;
        if (k < kMaxViews - 256)
            return static_cast<bgfx::ViewId>(256 + k);
        return kNoView;
    }
    // A PC enhancement's extra views (soft particles, depth haze, fog order crossfade) are taken only
    // while the views the frame's other draws still need stay free after them, as many as they took
    // last frame past this point plus kEnhanceMargin: past the budget a draw is dropped, and the draws
    // a frame loses first are its last layers (screen effects, cinema bars, fades).
    static constexpr size_t kEnhanceMargin = 16;
    size_t enhanceSegs = 0;   // this frame's segments opened inside a closed EnhanceScope
    size_t enhanceFrom = 0;   // the first segment of the open outermost one
    size_t faithfulLast = 0;  // last frame's other segments, plus one per dropped draw
    int enhanceDepth = 0;
    size_t faithfulLeft() const {
        const size_t sofar = segs.size() - enhanceSegs - (enhanceDepth > 0 ? segs.size() - enhanceFrom : 0);
        return faithfulLast > sofar ? faithfulLast - sofar : 0;
    }
    bool enhanceRoom(size_t views) const {
        return segView(segs.size() + views + faithfulLeft() + kEnhanceMargin) != kNoView;
    }
    // The segments opened while one is alive count as an enhancement's.
    struct EnhanceScope {
        GsVramBackend& v;
        explicit EnhanceScope(GsVramBackend& b) : v(b) {
            if (v.enhanceDepth++ == 0)
                v.enhanceFrom = v.segs.size();
        }
        ~EnhanceScope() {
            if (--v.enhanceDepth == 0)
                v.enhanceSegs += v.segs.size() - v.enhanceFrom;
        }
        EnhanceScope(const EnhanceScope&) = delete;
        EnhanceScope& operator=(const EnhanceScope&) = delete;
    };

    struct Region {
        uint32_t fbp = 0, fbw = 0;
        uint16_t w = 0, h = 0;    // PS2 pixels
        uint16_t pw = 0, ph = 0;  // host pixels
        // Auto fit: a wide region holds its w PS2 pixels in host [mx, pw - mx] and the display's
        // proportion of extra picture on each side.
        uint16_t mx = 0;
        bgfx::FrameBufferHandle meshFb = BGFX_INVALID_HANDLE;  // its 4:3 centre for VU1 models (meshTexture)
        uint64_t meshClock = 0;
        bgfx::FrameBufferHandle fb = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle color = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle copy = BGFX_INVALID_HANDLE;
        bgfx::FrameBufferHandle copyFb = BGFX_INVALID_HANDLE;
        bool written = false;
        uint64_t drawClock = 0;      // writeClock at the last draw into it
        uint32_t countReplay = ~0u;  // replay whose wrapping-sum stencil this region holds
        uint64_t depthClock = 0;     // displayClock when it last took the display's depth
        bool depthFarMark = false;   // and whether that copy took far_tint's mark (FarMark)
        bool zAhead = false;         // its depth holds GS Z the display's depth has not taken (sharedZ)
        uint32_t gridReplay = ~0u;   // replay in which a GS-grid read (GsPath1Backend::submit) filled it
        bool ps2Res = false;         // blurPs2Res: a PSMCT24 render target held at one host pixel per PS2 pixel
        uint32_t gen = 0;            // regionGen when its target was made
        // frame_interpolation: its colour and depth before tick savedTick first drew into it (saveForTick).
        bgfx::TextureHandle saveColor = BGFX_INVALID_HANDLE, saveDepth = BGFX_INVALID_HANDLE;
        uint32_t savedTick = ~0u;
        uint32_t readFirstTick = ~0u;  // AOM_REUSE_PROBE: the held tick that read it before drawing into it
        // AOM_HOLD_TWIN: the target a blended picture draws into instead (twinRegion); twinOn while swapped in.
        bgfx::FrameBufferHandle twinFb = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle twinColor = BGFX_INVALID_HANDLE;
        uint16_t twinW = 0, twinH = 0;
        bool twinOn = false;
        uint32_t twinStamp = 0;  // the blended picture that last drew into the twin
        // AOM_TWIN_LEAN: the twin's colour / depth does not hold the live target's yet (twinRegion left it for
        // twinColorFill / twinDepthFill); `cleared`: what draws reading none of it wrote whole since (twinCleared).
        mutable bool twinColorStale = false;
        bool twinDepthStale = false;
        // commitTwins: the live colour / depth still waits for its copy of the twin's (beginReplay). A dropped frame
        // (frameDropped) would lose the copy, so it waits for the next frame that draws.
        bool fillColor = false, fillDepth = false;
        uint8_t clearedN = 0;
        uint16_t cleared[8][4] = {};
        struct Clocks {
            bool written;
            uint64_t drawClock, depthClock;
            bool depthFarMark;
            uint32_t countReplay, gridReplay;
        } saveClocks{};
    };
    std::vector<Region> regions;
    // One clock for render-target draws and local-memory transfers (LocalMemory::pageClock).
    uint64_t writeClock = 0;
    uint32_t regionGen = 0;  // region targets made
    // Bumped by every view resolved onto the display: a region sharing the display's Z buffer whose
    // copy predates it no longer holds the GS Z it would test against.
    uint64_t displayClock = 0;

    // The display: the root DC's FRAME_1 / XYOFFSET_1 / SCISSOR_1 (512x448 at FBP 0 in this game).
    uint64_t displayFrame = 0x80000, displayOffset = 0x0000720000007000ull;
    uint64_t displayScissor = 0x01BF000001FF0000ull;
    bgfx::FrameBufferHandle ownFb = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle ownTex = BGFX_INVALID_HANDLE;
    uint16_t ownW = 0, ownH = 0;
    bgfx::FrameBufferHandle dispFb = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle dispTex = BGFX_INVALID_HANDLE;
    uint16_t dispW = 0, dispH = 0;
    bool presentOwn = false;
    bgfx::TextureHandle dispCopy = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle dispCopyFb = BGFX_INVALID_HANDLE;
    uint16_t dispCopyW = 0, dispCopyH = 0;

    // Vulkan with the input-attachment program (createGsClipTexFetchProgram, runtime::graphInit): the display's and the regions' colour is also an input
    // attachment, so a destination reader reads its own pixel of the bound target (GsPath1Backend::clipTexFetchProgram).
    // The texture flag is tools/patches/bgfx_vk_input_attachment.patch's kAomTextureInputAttachment.
    static constexpr uint64_t kTextureInputAttachment = UINT64_C(0x0002000000000000);
    bool inputAttach = false;
    uint64_t targetColorFlags() const {
        return BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST | (inputAttach ? kTextureInputAttachment : 0);
    }
    // A destination reader of the target FRAME / SCISSOR names can read it in its own view: always with OpenGL ES
    // framebuffer fetch; on Vulkan unless it is the display drawn into another's framebuffer (the debug bloom's).
    bool readsInPass(uint64_t frame) const { return !inputAttach || !isDisplay(frame) || presentOwn; }

    // PCRTC BGCOLOR (0x120000E0, R | G<<8 | B<<16): the CRTC output outside the DISPLAY
    // rectangle, i.e. the window around the 4:3 image. View 0 clears to it every frame.
    // UNRECOVERABLE: the in-game value. No KERNEL/MANAGER/GAMECORE code stores to the register
    // (the upload leaf 0x400146F8 skips the record's +48 BGCOLOR slot); the loader's
    // sceGsPutDispEnv stores 0 (SCPS 0x001145D8), then KERNEL resets the GS, and the reset value
    // is in no image. Choice: 0. Tie-breaker: the only value ever stored, and the game's own
    // record at boot (0x40033190).
    uint64_t bgColor = 0;
    uint32_t bgColorRgba() const {
        return (static_cast<uint32_t>(bgColor & 0xFF) << 24) | (static_cast<uint32_t>((bgColor >> 8) & 0xFF) << 16) |
               (static_cast<uint32_t>((bgColor >> 16) & 0xFF) << 8) | 0xFFu;
    }

    float view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float proj[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    uint64_t reg[0x64] = {};

    struct Seg {
        bgfx::ViewId id;
        int target;  // -1 = display, else index into regions
        uint64_t xyoff;
        float sm[4];  // screen map (screenMapOf) of the draws in this view
        float vpInv[16];
        // The copy of the target drawn just before this view (viewWithCopy), and the host pixels drawn since:
        // a draw outside `dirty` still finds the target's current pixels in the copy.
        bool haveCopy = false;
        float dirty[4] = {0, 0, 0, 0};
        bool haveDepth = false;              // depthCopy holds the target's depth as this view starts (softView)
        uint8_t kind = 0;                    // aom::dbg::ViewKind, for AOM_FRAME_TIMING_VIEWS
        uint32_t px = 0;                     // host pixels a copy view writes
        float vmat[16] = {}, pmat[16] = {};  // eye glow: the view's transform
        // A mod water body's mirrored draws (GsMeshBackend::reflectSurface): its plane, box and clip flag; the
        // scissor of its box at the plane, empty when the box is off this view.
        bool mirrorOn = false;
        float mirror[6] = {};
        uint16_t mirrorScissor[4] = {};
        bool mirrorEmpty = false;
        float mirrorRaw[4] = {};  // the box's host pixel extent before the clamp (diagnostics)
        bool mirrorWhole = false;
    };
    std::vector<Seg> segs;
    // The views mirrorView scissored this picture: bgfx keeps a view's scissor until it is set again, and the next
    // picture may give the id to another segment, so beginReplay clears them.
    std::vector<bgfx::ViewId> mirrorScissored;
    size_t cur = 0;
    bool replaying = false;
    float noReplayInv[16] = {};
    uint32_t viewsExhausted = 0;

    bgfx::ProgramHandle blitProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_blitColor = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_blitTex = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle downscaleProgram = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle downscaleRgbaProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_downscale = BGFX_INVALID_HANDLE;

    void init(bgfx::ProgramHandle blit) {
        blitProgram = blit;
        u_blitColor = bgfx::createUniform("u_blitColor", bgfx::UniformType::Vec4);
        s_blitTex = bgfx::createUniform("s_blitTex", bgfx::UniformType::Sampler);
        if (bgfx::getRendererType() != bgfx::RendererType::Noop || noopActive()) {
            downscaleProgram = ::render::createDownscaleProgram();
            downscaleRgbaProgram = ::render::createDownscaleRgbaProgram();
            u_downscale = bgfx::createUniform("u_downscale", bgfx::UniformType::Vec4);
        }
        reg[R_FRAME_1] = reg[R_FRAME_2] = displayFrame;
        reg[R_XYOFFSET_1] = reg[R_XYOFFSET_2] = displayOffset;
        reg[R_SCISSOR_1] = reg[R_SCISSOR_2] = displayScissor;
        readSettings();
    }

    // The PC-enhancement flags from the settings; beginFrame re-reads them after a SettingsBackend::save().
    uint32_t settingsSeen = ~0u;
    void readSettings() {
        settingsSeen = ::kernel::platform::settingsGeneration();
        auto flag = [](const char* env) {
            const char* e = ::kernel::platform::setting(env);
            return !(e && std::strcmp(e, "0") == 0);
        };
        scaledFlicker = flag("AOM_SCALED_FLICKER");
        softParticles = flag("AOM_SOFT_PARTICLES");
        const char* pr = ::kernel::platform::setting("AOM_PARTICLE_RESOLUTION");
        particleHalf = !(pr && std::strcmp(pr, "full") == 0);
        fogOrderCrossfade = flag("AOM_FOG_ORDER_CROSSFADE");
        const char* xf = ::kernel::platform::setting("AOM_FOG_ORDER_CROSSFADE");
        const int n = xf ? std::atoi(xf) : 0;
        fogOrderCrossfadeFrames = n >= 2 ? std::min(n, kFogOrderCrossfadeMax) : kFogOrderCrossfadeDefault;
        const char* xq = ::kernel::platform::setting("AOM_FOG_ORDER_CROSSFADE_QUALITY");
        fogOrderCrossfadeFast = xq && std::strcmp(xq, "fast") == 0;
        blurPs2Res = flag("AOM_BLUR_PS2_RES");
        const char* es = ::kernel::platform::setting("AOM_EFFECTS_SCALE");
        const float ev = es ? std::strtof(es, nullptr) : 0.0f;
        effectsCap = std::isfinite(ev) && ev >= 1.0f ? std::min(ev, 8.0f) : 0.0f;
        const char* rs = ::kernel::platform::setting("AOM_REMINISCENCE_SMOOTH");
        filmSmooth = rs != nullptr && std::strcmp(rs, "1") == 0;
        const char* hp = ::kernel::platform::setting("AOM_HUD_POSITION");
        hudPosition = hp && *hp ? std::clamp(std::atoi(hp), 0, 100) : 100;
        const char* hh = ::kernel::platform::setting("AOM_HIDE_HUD");
        hideHud = hh != nullptr && std::strcmp(hh, "1") == 0;
        const char* hs = ::kernel::platform::setting("AOM_HUD_SIZE");
        hudSize = hs && *hs ? std::clamp(std::atoi(hs), kHudSizeMin, kHudSizeMax) : 100;
    }

    // PC enhancement (hud_position): how far toward the window's sides, in percent, auto fit moves the
    // corner HUD; 100 (default) at the sides, 0 where the 4:3 frame has it.
    int hudPosition = 100;
    // PC enhancement (hide_hud): the player and boss gauges are not drawn (link/bridges/hide_hud.h).
    bool hideHud = false;
    // hide_hud / hud_size: inside a draw they leave alone (popups, markers drawn from the HUD's thread).
    static int& hudExempt() {
        static int n = 0;
        return n;
    }
    struct HudExemptScope {
        HudExemptScope() { ++hudExempt(); }
        ~HudExemptScope() { --hudExempt(); }
    };

    // PC enhancement (hud_size): each gauge (aom_hudElementNow) drawn at hudSize percent about its anchor,
    // the corner or edge of the display its box reaches into (the centre on an axis it reaches neither
    // or both ends of), so it stays where hud_position puts it. 100: drawn as it is.
    static constexpr int kHudSizeMin = 50, kHudSizeMax = 150;
    int hudSize = 100;
    // The side a gauge belongs to however long it is: 1 the player's (bottom right, its bar grows to the left), -1 the
    // colossus's (top left); 0 the countdown and no gauge, placed by their box.
    static int gaugeSide(int key) {
        if (key < 0)
            return 0;
        return key % 3 == 0 ? 1 : (key % 3 == 1 ? -1 : 0);
    }
    // A gauge's box this frame, in display pixels before the auto-fit shift; every draw of it extends it.
    struct HudBox {
        int side = 0;  // gaugeSide
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
        void add(float a0, float a1, float b0, float b1) {
            x0 = std::min(x0, a0);
            x1 = std::max(x1, a1);
            y0 = std::min(y0, b0);
            y1 = std::max(y1, b1);
        }
        // The anchor in a w x h display; false while the box is empty.
        bool anchor(float w, float h, float& ax, float& ay) const {
            if (x1 < x0 || y1 < y0)
                return false;
            if (side != 0) {
                ax = side > 0 ? x1 : x0;
                ay = side > 0 ? std::min(y1, h) : y0;  // a large grip circle ends below the screen
                return true;
            }
            auto pick = [](float a0, float a1, float n) {
                const bool lo = a0 < 0.25f * n, hi = a1 > 0.75f * n;
                return lo == hi ? (a0 + a1) * 0.5f : (lo ? a0 : a1);
            };
            ax = pick(x0, x1, w);
            ay = pick(y0, y1, h);
            return true;
        }
    };
    static constexpr int kHudKeys = 8;
    std::shared_ptr<HudBox> hudBoxes[kHudKeys];
    uint32_t hudBoxFrame = ~0u;
    // The scale gauge box `b`, anchored at `ax`, draws at: hudSize percent, less where its far end would pass the edge of
    // the shown picture (a long health bar at a large size, or in a split screen half).
    float hudScale(const HudBox& b, float ax) const {
        const float k = hudSize / 100.0f;
        if (b.side == 0)
            return k;
        const float w = displayW(), perPx = w / frame43W();
        const float room = (b.side > 0 ? ax : w - ax) + (hudCornerShift() + hudSideExtra()) * perPx - kHudEdge;
        const float len = b.side > 0 ? ax - b.x0 : b.x1 - ax;
        return len > 0.0f && room > 0.0f ? std::min(k, room / len) : k;
    }
    static constexpr float kHudEdge = 8.0f;  // CHOICE: display pixels kept free at that edge
    // The box of gauge `key` in path-1 frame `frame`, or none for no gauge and where every gauge draws at 100% (split
    // screen can make it smaller, hudScale).
    std::shared_ptr<HudBox> hudBox(int key, uint32_t frame) {
        if ((hudSize == 100 && cropX() == 0.0f) || key < 0 || key >= kHudKeys)
            return nullptr;
        if (frame != hudBoxFrame) {
            hudBoxFrame = frame;
            for (auto& b : hudBoxes)
                b.reset();
        }
        if (!hudBoxes[key]) {
            hudBoxes[key] = std::make_shared<HudBox>();
            hudBoxes[key]->side = gaugeSide(key);
        }
        return hudBoxes[key];
    }

    // PC enhancement (AOM_BLUR_PS2_RES=0 or the debug menu turns it off). screenBlur's work buffer
    // is the PSMCT24 target at getFrameBufferSizeFBP (FRAME_1 0x01000000, 0x4020F674), at the size
    // the game sets (256 or 512 square); the shadow and reflection passes there are PSMCT32. At the
    // host scale its copies of the frame are sharp and show as ghost outlines; held at the PS2's
    // own pixel count they are soft, as on the console. Off: every region takes the host scale.
    bool blurPs2Res = true;

    // PC enhancement (reminiscence_smooth): Reminiscence Mode's film overlay (FILM_NOISE_TIMEATTACK, DL
    // layer 22) has grain textures the PS2 magnifies nearest (TEX1 MMAG 0) into blocks of several pixels;
    // on, they are magnified bilinear. Off: as the PS2 draws them.
    bool filmSmooth = false;
    uint32_t blurWorkFbp = ~0u;  // getFrameBufferSizeFBP, set each frame by the runtime

    static uint32_t fbpOf(uint64_t frame) { return static_cast<uint32_t>(frame & gsp1::FRAME_FBP_MASK); }
    static uint32_t fbwOf(uint64_t frame) {
        return static_cast<uint32_t>((frame >> gsp1::FRAME_FBW_SHIFT) & gsp1::FRAME_FBW_MASK);
    }
    bool isDisplay(uint64_t frame) const {
        return ((frame ^ displayFrame) & ((gsp1::FRAME_FBW_MASK << gsp1::FRAME_FBW_SHIFT) | gsp1::FRAME_FBP_MASK)) == 0;
    }

    // Display pixels: the root DC's scissor extent.
    float displayW() const {
        return static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
    }
    float displayH() const {
        return static_cast<float>(((displayScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
    }

    void setCamera(const float* v, const float* p) {
        std::memcpy(view, v, sizeof(view));
        std::memcpy(proj, p, sizeof(proj));
    }

    bool active = false;
    float scaleX = 1.0f, scaleY = 1.0f;  // host pixels per PS2 pixel of a region
    uint16_t winW = 0, winH = 0;

    // PC enhancement (AOM_AUTOFIT=0 or the debug menu turns it off). A window wider than 4:3 is
    // filled: the PS2 display keeps its 4:3 frame at the centre (frame43X / frame43W) and the
    // display runs on past its 512 pixels at both sides, where the clip screen runtime widens
    // (autoFitCamera) projects the 3D view.
    // autoFitSetting is the saved choice; autoFit() is what this frame draws.
    static bool& autoFitSetting() {
        static bool on = [] {
            const char* e = ::kernel::platform::setting("AOM_AUTOFIT");
            return e == nullptr || std::strcmp(e, "0") != 0;
        }();
        return on;
    }
    static bool autoFit() { return autoFitSetting() && !(reminiscence43() && reminiscenceOn()); }
    // PC enhancement (reminiscence_43): while Reminiscence Mode runs (gstatKaisouMode, copied each frame
    // by runtime frameBegin) the picture is the PS2's 4:3 frame with bars, as with auto fit off.
    static bool& reminiscence43() {
        static bool on = [] {
            const char* e = ::kernel::platform::setting("AOM_REMINISCENCE_43");
            return e == nullptr || std::strcmp(e, "0") != 0;
        }();
        return on;
    }
    static bool& reminiscenceOn() {
        static bool on = false;
        return on;
    }
    // Live: every reader takes autoFit() each frame, and autoFitCamera gives the game's clip screens back.
    static void setAutoFit(bool on) {
        autoFitSetting() = on;
        ::kernel::platform::SettingsBackend::get().saveFlag("autofit", on);
    }
    // The main camera's clip-screen width over the game's (runtime autoFitCamera); 1 at 4:3.
    static float& autoFitScale() {
        static float k = 1.0f;
        return k;
    }

    // PC enhancement (the debug menu, or AOM_RENDER_RES=WxH at boot). The frame renders as if the
    // window were renderW x renderH and present() scales it into the window; 0 x 0 (Auto) renders
    // at the window's size. Ignored by the Noop renderer, so headless runs are unchanged.
    struct RenderSize {
        uint32_t w = 0, h = 0;
    };
    static RenderSize& renderSize() {
        static RenderSize r = [] {
            RenderSize s;
            unsigned w = 0, h = 0;
            if (const char* e = ::kernel::platform::setting("AOM_RENDER_RES"))
                if (std::sscanf(e, "%ux%u", &w, &h) == 2 && w >= 64 && h >= 64 && w <= 4096 && h <= 4096) {
                    s.w = w;
                    s.h = h;
                }
            return s;
        }();
        return r;
    }

    // The factor above 1 fitDisplay last applied (1 at or below 100 %); regions keep the scale they
    // have without it, so the blur, DOF and glare passes run at the same resolution and only the
    // display gains samples.
    static float& supersampleApplied() {
        static float k = 1.0f;
        return k;
    }

    // PC enhancement (render_scale, the menu's Render Scale). The 3D view draws at this percent of
    // its base size (render_res when set, else the window's), and present() scales it into the
    // window: up with a linear filter below 100, down with the area filter (fs_downscale) above.
    // The PS2 draws without anti-aliasing; at the host scale a silhouette or a sub-pixel sliver
    // (the OP2 bridge deck's lit top face) shows as a stepped, dotted line, which 200 smooths.
    // Without a render_scale value, supersample = 2 reads as 200, so older settings files keep
    // their look. Changed live (setRenderScale).
    static constexpr int kRenderScaleMin = 50, kRenderScaleMax = 200;
    static constexpr int kRenderScaleNotches[] = {50, 60, 70, 80, 90, 100, 125, 150, 175, 200};
    static constexpr uint32_t kRenderMaxSide = 4096;
    static int clampRenderScale(int pct) { return std::clamp(pct, kRenderScaleMin, kRenderScaleMax); }
    static int& renderScale() {
        static int pct = [] {
            if (const char* e = ::kernel::platform::setting("AOM_RENDER_SCALE"); e && *e)
                return clampRenderScale(std::atoi(e));
            const char* s = ::kernel::platform::setting("AOM_SUPERSAMPLE");
            return (s && std::atoi(s) >= 2) ? 200 : 100;
        }();
        return pct;
    }
    static void setRenderScale(int pct) {
        renderScale() = clampRenderScale(pct);
        ::kernel::platform::SettingsBackend::get().save("render_scale", std::to_string(renderScale()));
    }

    // Photo mode's Save Photo (photo_save_backend.h): above 0, this frame's draw scale over the base size in place of
    // render_scale, up to photoCaptureMaxSide a side; the regions keep their scale (beginFrame).
    static float& photoCaptureScale() {
        static float k = 0.0f;
        return k;
    }
    static uint32_t& photoCaptureMaxSide() {
        static uint32_t n = kRenderMaxSide;
        return n;
    }

    // The 3D view's draw size for a ww x wh window (fitDisplay): the menu's "Drawing at WxH for a
    // WxH window". The headless Noop renderer draws at the window's size.
    static void drawSizeFor(uint32_t ww, uint32_t wh, uint32_t& drawW, uint32_t& drawH) {
        fitDisplay(ww, wh, drawW, drawH);
    }

    // The display's host size in a winW x winH window: the largest 4:3 rectangle, or with auto fit
    // the whole of a window wider than 4:3. While split, a half narrower than 4:3 takes the 4:3
    // display of its full height, of which present() shows the centre `visibleW` columns (*visW).
    static void fitDisplay(uint32_t ww, uint32_t wh, uint32_t& w, uint32_t& h, uint32_t* visW = nullptr) {
        if (visW)
            *visW = 0;
        const RenderSize& rs = renderSize();
        const bool host = bgfx::getRendererType() != bgfx::RendererType::Noop;
        if (rs.w != 0 && rs.h != 0 && host) {
            ww = rs.w;
            wh = rs.h;
        }
        if (split().on)
            ww = std::max<uint32_t>(1, ww / 2);
        supersampleApplied() = 1.0f;
        const float capture = host ? photoCaptureScale() : 0.0f;
        const float maxSide = static_cast<float>(capture > 0.0f ? photoCaptureMaxSide() : kRenderMaxSide);
        if (const int pct = renderScale();
            (capture > 0.0f ? capture != 1.0f : pct != 100) && host && ww > 0 && wh > 0) {
            float k = capture > 0.0f ? capture : static_cast<float>(pct) / 100.0f;
            if (k > 1.0f) {
                k = std::max(1.0f, std::min({k, maxSide / ww, maxSide / wh}));
                supersampleApplied() = k;
            } else {
                // Never below the PS2's own 512 x 448: the regions' scale is at least 1 (beginFrame),
                // and a display smaller than them is untested.
                k = std::max(k, std::min(1.0f, std::max(448.0f / wh, 512.0f / ww)));
            }
            ww = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(ww * k)));
            wh = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(wh * k)));
        }
        if (static_cast<uint64_t>(ww) * 3 > static_cast<uint64_t>(wh) * 4) {
            h = wh;
            w = autoFit() ? ww : wh * 4 / 3;
        } else if (split().on && static_cast<uint64_t>(ww) * 3 + 3 < static_cast<uint64_t>(wh) * 4) {
            h = wh;
            w = std::min<uint32_t>(kRenderMaxSide, wh * 4 / 3);
            if (visW)
                *visW = std::min(ww, w);
        } else {
            w = ww;
            h = ww * 3 / 4;
        }
        if (w == 0)
            w = 1;
        if (h == 0)
            h = 1;
    }

    // The 4:3 frame of the PS2 display inside the display framebuffer, in host pixels.
    bool wideFrame() const { return static_cast<uint32_t>(dispW) * 3 > static_cast<uint32_t>(dispH) * 4 + 3; }
    float frame43W() const { return wideFrame() ? dispH * 4.0f / 3.0f : static_cast<float>(dispW); }
    float frame43X() const { return (dispW - frame43W()) * 0.5f; }
    // The display's extra picture on each side over its 4:3 frame width; 0 unless wideFrame().
    float wideFrac() const { return wideFrame() ? frame43X() / frame43W() : 0.0f; }
    // While split (fitDisplay): the display columns present() shows, 0 for all of them.
    uint32_t visibleW = 0;
    // The display columns hidden on each side of the shown ones; 0 unless split cuts the display.
    float cropX() const {
        return split().on && presentOwn && visibleW != 0 && visibleW < dispW ? (dispW - visibleW) * 0.5f : 0.0f;
    }
    // Auto fit and split: the host pixels a corner element of the HUD moves outward (cornerShift);
    // negative while split cuts the display, so the element stays in the shown columns.
    float hudSideExtra() const {
        if (!presentOwn)
            return 0.0f;
        if (wideFrame())
            return frame43X();
        return -cropX();
    }
    // hud_position: hudSideExtra for the corner elements themselves, the wide frame's share scaled to
    // hudPosition percent (0: where 4:3 puts them); fills and tiles still take hudSideExtra.
    float hudCornerShift() const {
        return wideFrame() && presentOwn ? frame43X() * hudPosition / 100.0f : hudSideExtra();
    }
    // PS2 pixels a region adds on each side of its w.
    static float regionExtra(const Region& r) {
        return r.mx ? static_cast<float>(r.mx) * r.w / static_cast<float>(r.pw - 2 * r.mx) : 0.0f;
    }

    // AOM_GSVRAM_NOOP=1 (measurement): the GS targets, views and copies on bgfx's Noop renderer as well, so a
    // headless run submits what a GPU renderer would (host CPU timing, AOM_DRAW_DUMP). Gates never set it.
    static bool noopActive() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_GSVRAM_NOOP");
            return v && v[0] == '1';
        }();
        return s_on;
    }

    // w x h: the display's host size (fitDisplay), inside a ww x wh backbuffer.
    void beginFrame(uint16_t w, uint16_t h, uint16_t ww, uint16_t wh, bgfx::FrameBufferHandle ext,
                    bgfx::TextureHandle extTex) {
        if (settingsSeen != ::kernel::platform::settingsGeneration())
            readSettings();
        active = bgfx::getRendererType() != bgfx::RendererType::Noop || noopActive();
        if (!active || w == 0 || h == 0)
            return;
        winW = ww;
        winH = wh;
        // Regions take the display's scale rounded down to a quarter, so every 4th PS2 pixel of a
        // region lands on a host pixel: at 3.6 the 64-pixel tiles of the blur and DOF passes fell
        // on half host pixels and left one-pixel seams.
        const float w43 =
            static_cast<uint32_t>(w) * 3 > static_cast<uint32_t>(h) * 4 + 3 ? h * 4.0f / 3.0f : static_cast<float>(w);
        const float ss = supersampleApplied();
        float sx = std::max(1.0f, std::floor(w43 / ss / displayW() * 4.0f) / 4.0f);
        float sy = std::max(1.0f, std::floor(static_cast<float>(h) / ss / displayH() * 4.0f) / 4.0f);
        if (const float cap = effectsCap; cap > 0.0f) {
            sx = std::min(sx, cap);
            sy = std::min(sy, cap);
        }
        // A Save Photo frame that resizes the display only: the display-sized regions are made again at the new size
        // below, the others (the glare's feedback among them) kept, so the photo's glare is the one on screen.
        std::vector<size_t> resized;
        if (photoResize && sx == scaleX && sy == scaleY && dispW != 0 && (w != dispW || h != dispH)) {
            for (size_t i = 0; i < regions.size(); ++i)
                if (displaySized(regions[i].w, regions[i].h))
                    resized.push_back(i);
            dropPlayerTargets();
        } else if (sx != scaleX || sy != scaleY || (dispW != 0 && (w != dispW || h != dispH))) {
            for (Region& r : regions) {
                dropTwin(r);
                if (bgfx::isValid(r.fb))
                    bgfx::destroy(r.fb);
                if (bgfx::isValid(r.copyFb))
                    bgfx::destroy(r.copyFb);
                destroyMeshCopy(r);
            }
            regions.clear();
            dropPlayerTargets();
            for (const DepthCopy& d : depthCopies)
                bgfx::destroy(d.tex);
            depthCopies.clear();
            scaleX = sx;
            scaleY = sy;
        }
        if (bgfx::isValid(ext)) {
            dispFb = ext;
            dispTex = extTex;
            presentOwn = false;
        } else {
            if (!bgfx::isValid(ownFb) || ownW != w || ownH != h) {
                if (bgfx::isValid(ownFb))
                    bgfx::destroy(ownFb);
                const bgfx::TextureHandle t[2] = {
                    bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
                                          targetColorFlags() | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP),
                    bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::D24S8,
                                          BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST),
                };
                ownFb = bgfx::createFrameBuffer(2, t, true);
                ownTex = t[0];
                ownW = w;
                ownH = h;
            }
            dispFb = ownFb;
            dispTex = ownTex;
            presentOwn = true;
        }
        dispW = w;
        dispH = h;
        for (const size_t i : resized) {
            Region& r = regions[i];
            dropTwin(r);
            if (bgfx::isValid(r.fb))
                bgfx::destroy(r.fb);
            if (bgfx::isValid(r.copyFb))
                bgfx::destroy(r.copyFb);
            destroyMeshCopy(r);
            r.copyFb = BGFX_INVALID_HANDLE;
            r.copy = BGFX_INVALID_HANDLE;
            create(r, r.w, r.h, r.ps2Res ? 1.0f : regionScaleX(r.w, r.h), r.ps2Res ? 1.0f : regionScaleY(r.w, r.h),
                   r.mx || displaySized(r.w, r.h) ? wideFrac() : 0.0f);
        }
        if (photoResize && !resized.empty())
            SDL_Log("[photo-save] display %ux%u: %zu display-sized regions made again, %zu kept", w, h, resized.size(),
                    regions.size() - resized.size());
        bgfx::setViewFrameBuffer(0, dispFb);
    }
    // Set by photo_save_backend.h around a frame whose display size it changes.
    bool photoResize = false;

    // Root DC chained: the display buffer is whatever it leaves on the GS.
    uint64_t displayZbuf = 0;
    void setDisplay(uint64_t frame, uint64_t xyoff, uint64_t scissor, uint64_t zbuf) {
        displayFrame = frame;
        displayOffset = xyoff;
        displayScissor = scissor;
        displayZbuf = zbuf;
    }
    // A region whose ZBUF names the display's Z buffer: its Z tests see the display's depth.
    bool sharesDisplayZ(uint64_t zbuf) const { return ((zbuf ^ displayZbuf) & gsp1::ZBUF_ZBP_MASK) == 0; }
    bgfx::TextureHandle displayDepth() const {
        return bgfx::isValid(dispFb) ? bgfx::getTexture(dispFb, 1) : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
    }
    // The GS has one Z buffer per ZBP: a region drawn over the display's own pixels with the display's
    // ZBUF writes the display's Z (bossDeathEffectBegin's target: its creatures hide what layers 9..20
    // draw behind them). Such a region takes the display's depth before it is drawn
    // (GsPath1Backend::prepareRegion) and, zAhead, holds Z the display's depth has not taken; the next
    // display view takes it back (depthBack) before anything else draws there.
    bool sharedZ(int ri, uint64_t zbuf, uint64_t xyoff) const {
        if (ri < 0 || !sharesDisplayZ(zbuf) || xyoff != displayOffset || dispW == 0)
            return false;
        const Region& r = regions[static_cast<size_t>(ri)];
        return r.pw == dispW && r.ph == dispH && r.w == static_cast<uint16_t>(displayW());
    }
    // The region other than `ri` whose depth is ahead of the display's, or -1.
    int zAheadOf(int ri) const {
        for (size_t i = 0; i < regions.size(); ++i)
            if (regions[i].zAhead && static_cast<int>(i) != ri)
                return static_cast<int>(i);
        return -1;
    }
    void (*depthBack)(bgfx::ViewId v, bgfx::TextureHandle src) = nullptr;
    void (*regionDepth)(bgfx::ViewId v, int ri) = nullptr;  // prepareRegion for a model draw
    // True when it wrote the display's depth.
    bool takeAheadZ(bgfx::ViewId v) {
        bool wrote = false;
        for (Region& r : regions) {
            if (!r.zAhead)
                continue;
            r.zAhead = false;
            if (depthBack != nullptr && bgfx::isValid(r.fb)) {
                depthBack(v, bgfx::getTexture(r.fb, 1));
                wrote = true;
            }
        }
        return wrote;
    }
    bool zAheadAny() const {
        for (const Region& r : regions)
            if (r.zAhead)
                return true;
        return false;
    }

    int regionFor(uint64_t frame, uint64_t scissor, bool frameCopy = false) {
        const uint32_t fbp = fbpOf(frame), fbw = fbwOf(frame);
        const bool ps2 = blurPs2Res && !frameCopy && fbp == blurWorkFbp &&
                         ((frame >> gsp1::FRAME_PSM_SHIFT) & gsp1::FRAME_PSM_MASK) == 1;
        const uint16_t w = static_cast<uint16_t>(fbw ? fbw * 64 : 64);
        uint16_t h = static_cast<uint16_t>(((scissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1);
        if (h > 2048)
            h = 2048;
        for (size_t i = 0; i < regions.size(); ++i) {
            Region& r = regions[i];
            if (r.fbp != fbp || r.fbw != fbw || r.ps2Res != ps2)
                continue;
            if (h > r.h) {  // a taller scissor than any seen: grow the region
                dropTwin(r);
                if (bgfx::isValid(r.fb))
                    bgfx::destroy(r.fb);
                if (bgfx::isValid(r.copyFb))
                    bgfx::destroy(r.copyFb);
                destroyMeshCopy(r);
                r.copyFb = BGFX_INVALID_HANDLE;
                r.copy = BGFX_INVALID_HANDLE;
                create(r, w, h, ps2 ? 1.0f : regionScaleX(w, h), ps2 ? 1.0f : regionScaleY(w, h),
                       r.mx || displaySized(w, h) ? wideFrac() : 0.0f);
            }
            return static_cast<int>(i);
        }
        Region r;
        r.fbp = fbp;
        r.fbw = fbw;
        r.ps2Res = ps2;
        create(r, w, h, ps2 ? 1.0f : regionScaleX(w, h), ps2 ? 1.0f : regionScaleY(w, h),
               displaySized(w, h) ? wideFrac() : 0.0f);
        regions.push_back(r);
        if (AOM_DBG_ON(DiagGsvram))
            SDL_Log("[gs-vram] region FBP=0x%03x FBW=%u -> %ux%u (host %ux%u)", fbp, fbw, w, h, r.pw, r.ph);
        return static_cast<int>(regions.size() - 1);
    }

    bool displaySized(uint16_t w, uint16_t h) const {
        return dispW != 0 && dispH != 0 && w == static_cast<uint16_t>(displayW()) &&
               h >= static_cast<uint16_t>(displayH());
    }
    float regionScaleX(uint16_t w, uint16_t h) const {
        const float k = displaySized(w, h) ? frame43W() / displayW() : scaleX;
        return effectsCap > 0.0f ? std::min(k, effectsCap) : k;
    }
    float regionScaleY(uint16_t w, uint16_t h) const {
        const float k = displaySized(w, h) ? dispH / displayH() : scaleY;
        return effectsCap > 0.0f ? std::min(k, effectsCap) : k;
    }

    // PC enhancement (effects_scale): the offscreen GS frame buffers (the blur, depth-of-field,
    // glare, shadow and reflection work buffers, and the display copies they read) hold at most
    // this many host pixels per PS2 pixel; the display keeps the full resolution. 0 (empty): the
    // display's scale, as without the setting.
    float effectsCap = 0.0f;

    // `frac`: wide (Region::mx) with that extra over the frame width on each side.
    void create(Region& r, uint16_t w, uint16_t h, float sx, float sy, float frac = 0.0f) {
        const uint16_t pw = static_cast<uint16_t>(std::min(4096.0f, std::max(1.0f, std::round(w * sx))));
        const uint16_t ph = static_cast<uint16_t>(std::min(4096.0f, std::max(1.0f, std::round(h * sy))));
        const uint16_t mx =
            frac > 0.0f ? static_cast<uint16_t>(std::min(std::round(pw * frac), (4096.0f - pw) * 0.5f)) : 0;
        createExact(r, w, h, static_cast<uint16_t>(pw + 2 * mx), ph, mx);
    }
    void createExact(Region& r, uint16_t w, uint16_t h, uint16_t pw, uint16_t ph, uint16_t mx) {
        const bgfx::TextureHandle t[2] = {
            bgfx::createTexture2D(pw, ph, false, 1, bgfx::TextureFormat::RGBA8, targetColorFlags()),
            bgfx::createTexture2D(pw, ph, false, 1, bgfx::TextureFormat::D24S8,
                                  BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST),
        };
        r.fb = bgfx::createFrameBuffer(2, t, true);
        r.color = t[0];
        r.gen = ++regionGen;
        r.w = w;
        r.h = h;
        r.pw = pw;
        r.ph = ph;
        r.mx = mx;
    }

    // Region `ri` made wide at the display's proportion (it starts empty).
    void widen(int ri) {
        Region& r = regions[static_cast<size_t>(ri)];
        const float frac = wideFrac();
        if (r.mx || frac <= 0.0f)
            return;
        dropTwin(r);
        if (bgfx::isValid(r.fb))
            bgfx::destroy(r.fb);
        if (bgfx::isValid(r.copyFb))
            bgfx::destroy(r.copyFb);
        r.copyFb = BGFX_INVALID_HANDLE;
        r.copy = BGFX_INVALID_HANDLE;
        destroyMeshCopy(r);
        create(r, r.w, r.h, static_cast<float>(r.pw) / r.w, static_cast<float>(r.ph) / r.h, frac);
        r.written = false;
    }

    // ---- replay ---------------------------------------------------------------------------

    // iosCopyFrameBuffer (RETAIL KERNEL 0x40015300) runs at the top of the GP frame, before the display
    // list it transfers: the display as the last replay left it, drawn into FRAME `frame` through
    // SCISSOR `scissor`, in a view ordered before view 0.
    bool frameCopyPending = false;
    uint64_t frameCopyFrame = 0, frameCopyScissor = 0;
    bgfx::ViewId frameCopyView = kNoView;
    void requestFrameCopy(uint64_t frame, uint64_t scissor) {
        frameCopyPending = true;
        frameCopyFrame = frame;
        frameCopyScissor = scissor;
    }
    void drawFrameCopy() {
        frameCopyView = kNoView;
        if (!frameCopyPending)
            return;
        frameCopyPending = false;
        // coop split: the last frame in the display is the other half's; this player's is its half texture.
        bgfx::TextureHandle src = dispTex;
        bool fromHalf = false;
        if (split().on && presentOwn) {
            const int p = split().player & 1;
            src = halfWritten[p] && halfW == dispW && halfH == dispH ? halfTex[p]
                                                                     : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
            // A replay of a held tick reads the half its tick read: the tick's storeHalf has replaced it since.
            // AOM_INTERP_NO_HALF_SAVE (debug control): the replay reads the live half.
            static const bool s_noHalfSave = std::getenv("AOM_INTERP_NO_HALF_SAVE") != nullptr;
            if (tickReplay && !s_noHalfSave)
                src = halfSaved && halfSaveW == dispW && halfSaveH == dispH ? halfSave
                                                                            : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
            fromHalf = true;
        }
        if (copyDraw == nullptr || !bgfx::isValid(src) || segView(segs.size()) == kNoView)
            return;
        // The region is the PS2 display buffer the scissor spans; the picture is stretched onto it, as
        // retail's sprite maps the whole draw buffer onto the whole display (416 lines onto 512 in PAL).
        const int ri = regionFor(frameCopyFrame, frameCopyScissor, true);
        if (wideFrame())
            widen(ri);
        Region& r = regions[static_cast<size_t>(ri)];
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkFrameCopy;
        cs.px = static_cast<uint32_t>(r.pw) * r.ph;
        segs.push_back(cs);
        if (r.mx) {
            // Auto fit: the region's sides take the display's sides.
            const float k = static_cast<float>(r.pw - 2 * r.mx) / r.w, ex = regionExtra(r);
            const float sc = static_cast<float>(frameCopyScissor & gsp1::SCISSOR_MASK);
            const float sc1 =
                static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1.0f;
            const float y0 = static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAY0_SHIFT) & gsp1::SCISSOR_MASK);
            const float y1 =
                static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1.0f;
            const float sy = static_cast<float>(r.ph) / r.h;
            // A copy inset from the sides (preview's scissor x 2..509). On a wide region an inset of up to 8 pixels
            // takes the whole width: stale sides, or stale inset columns now inside the picture at the
            // 4:3 edges, show wherever the copy is blended back (boss 16's motion blur).
            const std::int32_t hx0 = sc <= 8.0f ? 0 : std::lround(r.mx + sc * k);
            const std::int32_t hx1 =
                sc1 >= r.w - 8.0f ? r.pw : std::min<std::int32_t>(r.pw, std::lround(r.mx + sc1 * k));
            const std::int32_t hy0 = std::lround(y0 * sy), hy1 = std::min<std::int32_t>(r.ph, std::lround(y1 * sy));
            if (hx1 <= hx0 || hy1 <= hy0)
                return;
            frameCopyView = cs.id;
            const bool covered = hx0 == 0 && hy0 == 0 && hx1 >= r.pw && hy1 >= r.ph;
            saveForTick(ri, true, covered);
            saveDisplayForTick(fromHalf ? src : bgfx::TextureHandle(BGFX_INVALID_HANDLE));
            bgfx::setScissor(static_cast<uint16_t>(hx0), static_cast<uint16_t>(hy0), static_cast<uint16_t>(hx1 - hx0),
                             static_cast<uint16_t>(hy1 - hy0));
            const float d = displayW() / r.w, fw = frame43W() / displayW();
            frameCopyDrawn(r, cs.id,
                           drawCopy(cs.id, r.fb, r.pw, r.ph, src, (frame43X() - ex * d * fw) / dispW,
                                    (frame43X() + (r.w + ex) * d * fw) / dispW),
                           covered);
            r.written = true;
            r.drawClock = ++writeClock;
            return;
        }
        const float sx = static_cast<float>(r.pw) / r.w, sy = static_cast<float>(r.ph) / r.h;
        const float x0 = static_cast<float>(frameCopyScissor & gsp1::SCISSOR_MASK);
        const float x1 =
            static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAX1_SHIFT) & gsp1::SCISSOR_MASK) + 1.0f;
        const float y0 = static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAY0_SHIFT) & gsp1::SCISSOR_MASK);
        const float y1 =
            static_cast<float>((frameCopyScissor >> gsp1::SCISSOR_SCAY1_SHIFT) & gsp1::SCISSOR_MASK) + 1.0f;
        const uint16_t hx0 = static_cast<uint16_t>(std::lround(x0 * sx)),
                       hy0 = static_cast<uint16_t>(std::lround(y0 * sy));
        const uint16_t hx1 = static_cast<uint16_t>(std::min<std::int32_t>(r.pw, std::lround(x1 * sx)));
        const uint16_t hy1 = static_cast<uint16_t>(std::min<std::int32_t>(r.ph, std::lround(y1 * sy)));
        if (hx1 <= hx0 || hy1 <= hy0)
            return;
        frameCopyView = cs.id;
        const bool covered = hx0 == 0 && hy0 == 0 && hx1 >= r.pw && hy1 >= r.ph;
        saveForTick(ri, true, covered);
        saveDisplayForTick(fromHalf ? src : bgfx::TextureHandle(BGFX_INVALID_HANDLE));
        bgfx::setScissor(hx0, hy0, static_cast<uint16_t>(hx1 - hx0), static_cast<uint16_t>(hy1 - hy0));
        // The region holds the PS2 display, so it takes the display's 4:3 frame.
        frameCopyDrawn(r, cs.id,
                       drawCopy(cs.id, r.fb, r.pw, r.ph, src, frame43X() / dispW, (frame43X() + frame43W()) / dispW),
                       covered);
        r.written = true;
        r.drawClock = ++writeClock;
    }

    // frame_interpolation: a GP pass that is not its display frame's last draws the GS targets but
    // not the backbuffer.
    bool quiet = false;
    // Its bgfx frame drops every draw and blit (runtime::notePass).
    bool frameDropped = false;
    // What a tick's layered replay changes and a replay of that tick starts from again.
    struct TickRegs {
        uint64_t reg[0x64];
        uint64_t displayFrame, displayOffset, displayScissor, displayZbuf;
        size_t faithfulLast;
    };
    void saveTickRegs(TickRegs& t) const {
        std::memcpy(t.reg, reg, sizeof(reg));
        t.displayFrame = displayFrame;
        t.displayOffset = displayOffset;
        t.displayScissor = displayScissor;
        t.displayZbuf = displayZbuf;
        t.faithfulLast = faithfulLast;
    }
    void restoreTickRegs(const TickRegs& t) {
        std::memcpy(reg, t.reg, sizeof(reg));
        setDisplay(t.displayFrame, t.displayOffset, t.displayScissor, t.displayZbuf);
        faithfulLast = t.faithfulLast;
    }
    // A tick that is held for replays (holdTick) keeps each region's colour and depth as they stood
    // before the tick's first draw into it, and, when the tick has a frame copy, the display it copies;
    // a replay of the tick (tickReplay) starts from them and draws the frame copy again, so a target the
    // tick reads before it draws it (a feedback trail, the frame copy) gives the tick's picture again and
    // the next tick reads every target as the tick left it.
    // Both are blits in the view that runs first, so they run before any draw of the frame and add no
    // view: the replay's views and their order are the tick's.
    bool holdTick = false, tickReplay = false;
    uint32_t tickNo = 0;
    uint64_t tickWriteClock = 0, tickDisplayClock = 0;  // before the tick's frame copy
    struct TickCopy {
        bool pending = false;
        uint64_t frame = 0, scissor = 0;
    } tickCopy;
    bgfx::ViewId tickFirstView = 0;  // the tick's first view in order: its frame copy, else view 0
    bgfx::TextureHandle dispSaveColor = BGFX_INVALID_HANDLE, dispSaveDepth = BGFX_INVALID_HANDLE;
    uint16_t dispSaveW = 0, dispSaveH = 0;
    bool dispSaved = false;
    // Split: the half texture the tick's frame copy read (halfSaved: the tick's copy had one).
    bgfx::TextureHandle halfSave = BGFX_INVALID_HANDLE;
    uint16_t halfSaveW = 0, halfSaveH = 0;
    bool halfSaved = false;
    bgfx::ViewId firstView() const { return frameCopyView != kNoView ? frameCopyView : 0; }
    static void saveTexture(bgfx::TextureHandle& t, uint16_t w, uint16_t h, bgfx::TextureFormat::Enum f) {
        if (!bgfx::isValid(t))
            t = bgfx::createTexture2D(w, h, false, 1, f, BGFX_TEXTURE_BLIT_DST);
    }

    // Hold twins, on unless AOM_HOLD_TWIN=0: a held tick's
    // pictures drawn through a
    // blended camera draw into twin targets, each copied from its live target before the picture's first draw into
    // it (the display, when the tick has a frame copy, once the copy has read it). The live targets keep the tick's
    // start, so the tick's own picture (alpha 1: a replay or restoreHeldTickPicture) draws into them with nothing put
    // back: a copy a target for each blended picture instead of a save for the tick and a restore for each replay.
    static bool holdTwinWanted() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_HOLD_TWIN");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    bool twinAllowed = false;     // set by the runtime before each GP pass (runtime::holdTwinAllowed)
    bool pictureBlended = false;  // set by GsMeshBackend::submitLayered before each picture
    bool twinTick = false;        // the held tick's blended pictures draw into twins
    bool twinPicture = false;     // the picture being drawn does
    bool tickStartLive = false;   // the live targets still hold the tick's start
    bool tickOwnShown = false;    // the live display holds the tick's own picture, presented last
    uint32_t twinCopies = 0, twinLost = 0, twinCommits = 0;
    bgfx::FrameBufferHandle twinDispFb = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle twinDispTex = BGFX_INVALID_HANDLE;
    uint16_t twinDispW = 0, twinDispH = 0;
    bool dispTwinOn = false;
    uint32_t twinPictureNo = 0, dispTwinStamp = 0;
    // The last picture drawn was blended and drew into twins: the next tick's first picture takes them as the live
    // targets (commitTwins), so the targets it reads are the ones the last picture left, as when it drew into them.
    bool twinLast = false;
    // A colour and depth pair made as the regions' (createExact) and the display's (beginFrame).
    bgfx::FrameBufferHandle twinTarget(uint16_t w, uint16_t h, uint64_t colorSampler,
                                       bgfx::TextureHandle& color) const {
        const bgfx::TextureHandle t[2] = {
            bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8, targetColorFlags() | colorSampler),
            bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST),
        };
        color = t[0];
        return bgfx::createFrameBuffer(2, t, true);
    }
    // AOM_TWIN_LEAN: a twin takes only the copies its picture can see.
    // Every copy runs in the picture's first view, before any draw, whenever it is asked for, and every view drawing
    // into or reading a twin comes after the one that made it, so a copy can wait until something may read it.
    // - The display's are left out while view 0 clears its colour and depth over the whole display (the frame copy,
    //   the one view before view 0, reads the live display, and nothing uses the display's stencil).
    // - The frame copy's region takes no colour copy when the copy draws over all of it, and its depth only once
    //   something draws into the region or reads its depth (twinDepthFill), or a commit makes the twin live.
    // - 2 (default): a region first drawn by path-1 draws that read none of its colour (GsPath1Backend's writeOnly
    //   hint) takes its colour copy only when something reads it or the picture ends, and none once draws writing
    //   every pixel whole have covered it (twinCleared: the game clears its targets in strips).
    // 1: the display and the frame copy only; 0: every twin copies its colour and depth when made.
    static int twinLeanLevel() {
        static const int s_level = [] {
            const char* v = std::getenv("AOM_TWIN_LEAN");
            return v && v[0] == '0' ? 0 : v && v[0] == '1' ? 1 : 2;
        }();
        return s_level;
    }
    static bool twinLeanWanted() { return twinLeanLevel() > 0; }
    // For the next viewFor: its draw reads none of its target's colour / depth (GsPath1Backend::submitBatch).
    bool hintNoColorRead = false, hintNoDepthRead = false;
    // The runtime set view 0 to clear colour and depth over (0, 0, w, h) this frame; 0 x 0 after a resize.
    uint16_t view0ClearW = 0, view0ClearH = 0;
    void noteView0Clear(uint16_t w, uint16_t h) {
        view0ClearW = w;
        view0ClearH = h;
    }
    // The region's twin, swapped in when the picture first draws into it. `frameCopy`: the frame copy's region, whose
    // copy then draws into it (`covered`: over all of it); `noColorRead` / `noDepthRead`: the draw reads none of it.
    void twinRegion(Region& r, bool frameCopy = false, bool covered = false, bool noColorRead = false,
                    bool noDepthRead = false) {
        if (r.twinOn) {
            if (!noColorRead)
                twinColorFill(r);
            if (!noDepthRead)
                twinDepthFill(r);
            return;
        }
        if (!bgfx::isValid(r.twinFb) || r.twinW != r.pw || r.twinH != r.ph) {
            if (bgfx::isValid(r.twinFb))
                bgfx::destroy(r.twinFb);
            r.twinFb = twinTarget(r.pw, r.ph, 0, r.twinColor);
            r.twinW = r.pw;
            r.twinH = r.ph;
        }
        const int lean = twinLeanLevel();
        r.twinColorStale = lean > 0 && ((frameCopy && covered) || (noColorRead && lean > 1));
        r.twinDepthStale = lean > 0 && frameCopy;
        r.clearedN = 0;
        if (!r.twinColorStale)
            bgfx::blit(firstView(), r.twinColor, 0, 0, r.color);
        if (!r.twinDepthStale)
            bgfx::blit(firstView(), bgfx::getTexture(r.twinFb, 1), 0, 0, bgfx::getTexture(r.fb, 1));
        std::swap(r.fb, r.twinFb);
        std::swap(r.color, r.twinColor);
        r.twinOn = true;
        ++twinCopies;
        ++probe.twins;
        probe.twinPx += static_cast<uint64_t>(r.pw) * r.ph;
    }
    // After the frame copy into `r` in view `v`: drawn over all of it, the twin needs no colour copy, and the view
    // clears the colour first, so a tiler need not load what the copy overwrites (a copy that runs in the view comes
    // after its clear).
    void frameCopyDrawn(Region& r, bgfx::ViewId v, bool drew, bool covered) {
        if (drew && covered && twinLeanWanted()) {
            r.twinColorStale = false;
            bgfx::setViewClear(v, BGFX_CLEAR_COLOR, 0);
        }
        twinColorFill(r);
    }
    // The live target's colour / depth into the twin of `r`, before anything in the picture can use it: the copy runs
    // in the picture's first view, before any draw.
    void twinColorFill(const Region& r) const {
        if (!r.twinOn || !r.twinColorStale)
            return;
        r.twinColorStale = false;
        bgfx::blit(firstView(), r.color, 0, 0, r.twinColor);
    }
    void twinDepthFill(Region& r) {
        if (!r.twinOn || !r.twinDepthStale)
            return;
        r.twinDepthStale = false;
        bgfx::blit(firstView(), bgfx::getTexture(r.fb, 1), 0, 0, bgfx::getTexture(r.twinFb, 1));
    }
    // The region view `v` draws into when its twin's colour copy waits (twinRegion), else nullptr.
    Region* twinWaiting(bgfx::ViewId v) {
        const Seg* const s = segOf(v);
        if (s == nullptr || s->target < 0 || static_cast<size_t>(s->target) >= regions.size())
            return nullptr;
        Region& r = regions[static_cast<size_t>(s->target)];
        return r.twinOn && r.twinColorStale && r.clearedN < 8 ? &r : nullptr;
    }
    // A draw into `r` that read none of its colour wrote every channel of every pixel of the axis-aligned rectangle
    // `ndc` (x0, y0, x1, y1 in its device coordinates) inside scissor `sc` (x, y, w, h; nullptr: none). Once such
    // draws cover a twin whose colour copy waits, the copy is not needed. A pixel counts only when its centre lies a
    // quarter pixel inside the rectangle, so the rasteriser's edge rules cannot leave it out.
    void twinCleared(Region& r, const float ndc[4], const uint16_t* sc) {
        if (!r.twinOn || !r.twinColorStale || r.clearedN == 8)
            return;
        const float px0 = (ndc[0] + 1.0f) * 0.5f * r.pw, px1 = (ndc[2] + 1.0f) * 0.5f * r.pw;
        const float py0 = (1.0f - ndc[3]) * 0.5f * r.ph, py1 = (1.0f - ndc[1]) * 0.5f * r.ph;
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
            return;
        const uint16_t rc[4] = {static_cast<uint16_t>(x0), static_cast<uint16_t>(y0), static_cast<uint16_t>(x1),
                                static_cast<uint16_t>(y1)};
        std::memcpy(r.cleared[r.clearedN++], rc, sizeof(rc));
        // The rectangles cover the region when every cell of the grid their edges make lies in one of them.
        int xs[18], ys[18], nx = 0, ny = 0;
        xs[nx++] = 0;
        xs[nx++] = r.pw;
        ys[ny++] = 0;
        ys[ny++] = r.ph;
        for (int i = 0; i < r.clearedN; ++i) {
            xs[nx++] = r.cleared[i][0];
            xs[nx++] = r.cleared[i][2];
            ys[ny++] = r.cleared[i][1];
            ys[ny++] = r.cleared[i][3];
        }
        std::sort(xs, xs + nx);
        std::sort(ys, ys + ny);
        for (int i = 0; i + 1 < nx; ++i)
            for (int j = 0; j + 1 < ny; ++j) {
                if (xs[i] == xs[i + 1] || ys[j] == ys[j + 1])
                    continue;
                bool in = false;
                for (int k = 0; k < r.clearedN && !in; ++k)
                    in = r.cleared[k][0] <= xs[i] && r.cleared[k][2] >= xs[i + 1] && r.cleared[k][1] <= ys[j] &&
                         r.cleared[k][3] >= ys[j + 1];
                if (!in)
                    return;
            }
        r.twinColorStale = false;
    }
    static void untwin(Region& r) {
        if (!r.twinOn)
            return;
        std::swap(r.fb, r.twinFb);
        std::swap(r.color, r.twinColor);
        r.twinOn = false;
        r.meshClock = 0;  // its 4:3 copy is made again from the live colour
    }
    // Before a region's target is made again.
    static void dropTwin(Region& r) {
        untwin(r);
        if (bgfx::isValid(r.twinFb))
            bgfx::destroy(r.twinFb);
        r.twinFb = BGFX_INVALID_HANDLE;
        r.twinColor = BGFX_INVALID_HANDLE;
        r.twinW = r.twinH = 0;
        r.twinColorStale = r.twinDepthStale = r.fillColor = r.fillDepth = false;
    }
    void twinDisplay() {
        if (dispTwinOn || !presentOwn || !bgfx::isValid(dispTex) || !bgfx::isValid(displayDepth()))
            return;
        if (!bgfx::isValid(twinDispFb) || twinDispW != dispW || twinDispH != dispH) {
            if (bgfx::isValid(twinDispFb))
                bgfx::destroy(twinDispFb);
            twinDispFb = twinTarget(dispW, dispH, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, twinDispTex);
            twinDispW = dispW;
            twinDispH = dispH;
        }
        if (!twinLeanWanted() || view0ClearW < dispW || view0ClearH < dispH) {
            bgfx::blit(frameCopyView, twinDispTex, 0, 0, dispTex);
            bgfx::blit(frameCopyView, bgfx::getTexture(twinDispFb, 1), 0, 0, displayDepth());
        }
        std::swap(dispFb, twinDispFb);
        std::swap(dispTex, twinDispTex);
        bgfx::setViewFrameBuffer(0, dispFb);
        dispTwinOn = true;
        ++twinCopies;
        ++probe.twins;
        probe.twinPx += static_cast<uint64_t>(dispW) * dispH;
    }
    void untwinAll() {
        ++twinPictureNo;
        for (Region& r : regions) {
            if (r.twinOn)
                r.twinStamp = twinPictureNo;
            untwin(r);
        }
        // View 0 keeps the twin until this picture's frame is submitted; the next picture sets it again (beginReplay).
        if (dispTwinOn) {
            std::swap(dispFb, twinDispFb);
            std::swap(dispTex, twinDispTex);
            dispTwinOn = false;
            dispTwinStamp = twinPictureNo;
        }
    }
    // The copies a commit left waiting. The frame copy comes before beginReplay's own call, and its region's twin or
    // save reads them (saveForTick). A blended picture is never in a dropped frame, so none waits at the next commit.
    void fillLive(Region& r) {
        if (frameDropped)
            return;
        if (r.fillColor)
            bgfx::blit(firstView(), r.color, 0, 0, r.twinColor);
        if (r.fillDepth)
            bgfx::blit(firstView(), bgfx::getTexture(r.fb, 1), 0, 0, bgfx::getTexture(r.twinFb, 1));
        r.fillColor = r.fillDepth = false;
    }
    void commitTwins() {
        if (!twinLast)
            return;
        twinLast = false;
        ++twinCommits;
        for (Region& r : regions)
            if (r.twinStamp == twinPictureNo && bgfx::isValid(r.twinFb) && r.twinW == r.pw && r.twinH == r.ph) {
                std::swap(r.fb, r.twinFb);
                std::swap(r.color, r.twinColor);
                r.meshClock = 0;
                r.fillColor = r.twinColorStale;
                r.fillDepth = r.twinDepthStale;
                r.twinColorStale = r.twinDepthStale = false;
            }
        if (dispTwinStamp == twinPictureNo && presentOwn && dispFb.idx == ownFb.idx && twinDispW == ownW &&
            twinDispH == ownH) {
            std::swap(ownFb, twinDispFb);
            std::swap(ownTex, twinDispTex);
            dispFb = ownFb;
            dispTex = ownTex;
        }
    }
    // A picture of a twin tick whose live targets no longer hold its start: nothing can put them back.
    uint32_t twinLostWarned = 0;
    void noteTwinLost() {
        ++twinLost;
        if (twinLost == 1 || twinLost - twinLostWarned >= 600) {
            twinLostWarned = twinLost;
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                        "[hold-twin] %u held-tick pictures drawn after the tick's own picture, from its targets",
                        twinLost);
        }
    }

    void saveForTick(int ri, bool frameCopy = false, bool covered = false, bool noColorRead = false,
                     bool noDepthRead = false) {
        if (ri < 0)
            return;
        fillLive(regions[static_cast<size_t>(ri)]);
        if (twinPicture)
            twinRegion(regions[static_cast<size_t>(ri)], frameCopy, covered, noColorRead, noDepthRead);
        if (!holdTick || tickReplay)
            return;
        Region& r = regions[static_cast<size_t>(ri)];
        if (r.savedTick == tickNo)
            return;
        r.savedTick = tickNo;
        r.saveClocks = {r.written, r.drawClock, r.depthClock, r.depthFarMark, r.countReplay, r.gridReplay};
        if (twinTick)
            return;
        saveTexture(r.saveColor, r.pw, r.ph, bgfx::TextureFormat::RGBA8);
        saveTexture(r.saveDepth, r.pw, r.ph, bgfx::TextureFormat::D24S8);
        ++probe.saves;
        probe.savePx += static_cast<uint64_t>(r.pw) * r.ph;
        bgfx::blit(firstView(), r.saveColor, 0, 0, r.color);
        bgfx::blit(firstView(), r.saveDepth, 0, 0, bgfx::getTexture(r.fb, 1));
    }
    // The display the tick's frame copy reads, and the depth the blits before view 0 read; under split,
    // `half`, the half texture the copy reads instead.
    void saveDisplayForTick(bgfx::TextureHandle half) {
        if (twinPicture) {
            twinDisplay();
            return;
        }
        if (!holdTick || tickReplay)
            return;
        if (bgfx::isValid(half)) {
            if (halfSaveW != dispW || halfSaveH != dispH) {
                if (bgfx::isValid(halfSave))
                    bgfx::destroy(halfSave);
                halfSave = BGFX_INVALID_HANDLE;
                halfSaveW = dispW;
                halfSaveH = dispH;
            }
            if (!bgfx::isValid(halfSave))
                halfSave = bgfx::createTexture2D(dispW, dispH, false, 1, bgfx::TextureFormat::RGBA8,
                                                 BGFX_TEXTURE_BLIT_DST | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::blit(frameCopyView, halfSave, 0, 0, half);
            halfSaved = true;
        }
        if (!bgfx::isValid(dispTex) || !bgfx::isValid(displayDepth()))
            return;
        if (dispSaveW != dispW || dispSaveH != dispH) {
            if (bgfx::isValid(dispSaveColor))
                bgfx::destroy(dispSaveColor);
            if (bgfx::isValid(dispSaveDepth))
                bgfx::destroy(dispSaveDepth);
            dispSaveColor = dispSaveDepth = BGFX_INVALID_HANDLE;
            dispSaveW = dispW;
            dispSaveH = dispH;
        }
        saveTexture(dispSaveColor, dispW, dispH, bgfx::TextureFormat::RGBA8);
        saveTexture(dispSaveDepth, dispW, dispH, bgfx::TextureFormat::D24S8);
        bgfx::blit(frameCopyView, dispSaveColor, 0, 0, dispTex);
        bgfx::blit(frameCopyView, dispSaveDepth, 0, 0, displayDepth());
        dispSaved = true;
        ++probe.saves;
        probe.savePx += static_cast<uint64_t>(dispW) * dispH;
    }
    void restoreForTick() {
        for (Region& r : regions) {
            if (r.savedTick != tickNo || (!twinTick && !bgfx::isValid(r.saveColor)))
                continue;
            if (!twinTick) {
                bgfx::blit(tickFirstView, r.color, 0, 0, r.saveColor);
                bgfx::blit(tickFirstView, bgfx::getTexture(r.fb, 1), 0, 0, r.saveDepth);
                ++probe.restores;
                probe.restorePx += static_cast<uint64_t>(r.pw) * r.ph;
            }
            r.written = r.saveClocks.written;
            r.drawClock = r.saveClocks.drawClock;
            r.depthClock = r.saveClocks.depthClock;
            r.depthFarMark = r.saveClocks.depthFarMark;
            r.countReplay = r.saveClocks.countReplay;
            r.gridReplay = r.saveClocks.gridReplay;
            r.meshClock = 0;  // its 4:3 copy is made again from the restored colour
        }
        if (!twinTick && dispSaved && dispSaveW == dispW && dispSaveH == dispH) {
            bgfx::blit(tickFirstView, dispTex, 0, 0, dispSaveColor);
            bgfx::blit(tickFirstView, displayDepth(), 0, 0, dispSaveDepth);
            ++probe.restores;
            probe.restorePx += static_cast<uint64_t>(dispW) * dispH;
        }
        writeClock = tickWriteClock;
        displayClock = tickDisplayClock;
        frameCopyPending = tickCopy.pending;
        frameCopyFrame = tickCopy.frame;
        frameCopyScissor = tickCopy.scissor;
    }

    uint32_t replayNo = 0, passNo = 0;  // pictures, and of them the GP passes' own
    void beginReplay() {
        ++replayNo;
        if (!tickReplay)
            ++passNo;
        segs.clear();
        for (const bgfx::ViewId id : mirrorScissored)
            bgfx::setViewScissor(id);
        mirrorScissored.clear();
        for (Region& r : regions)
            r.zAhead = false;
        enhanceSegs = 0;
        ptcl.open = false;
        ptcl.layer = kPtclLayerOff;
        ++displayDepthGen;
        dumpLast = -1;
        dumpTick();
        readScreenMatrix();
        probeBegin();
        if (!active) {
            frameCopyPending = false;
            return;
        }
        Seg s{};
        s.id = 0;
        s.target = -1;
        s.kind = aom::dbg::kVkDisplay;
        s.xyoff = displayOffset;
        std::memcpy(s.sm, kIdentMap, sizeof(s.sm));
        vpInverse(view, proj, s.vpInv);
        segs.push_back(s);
        targetsFor(split().on ? split().player & 1 : 0);
        if (!tickReplay)
            commitTwins();
        if (holdTwinWanted())
            bgfx::setViewFrameBuffer(0, dispFb);
        if (tickReplay) {
            twinPicture = twinTick && pictureBlended;
            if (twinTick && !tickStartLive)
                noteTwinLost();
            restoreForTick();
            if (twinTick && !twinPicture)
                tickStartLive = false;
        } else if (holdTick) {
            ++tickNo;
            tickWriteClock = writeClock;
            tickDisplayClock = displayClock;
            tickCopy = {frameCopyPending, frameCopyFrame, frameCopyScissor};
            dispSaved = halfSaved = false;
            twinTick = holdTwinWanted() && twinAllowed && presentOwn && !split().on;
            twinPicture = twinTick && pictureBlended;
            tickStartLive = twinPicture;
            tickOwnShown = false;
        } else {
            twinTick = twinPicture = false;
        }
        drawFrameCopy();
        for (Region& r : regions)
            fillLive(r);
        if (holdTick && !tickReplay)
            tickFirstView = firstView();
        cur = 0;
        replaying = true;
    }

    // A draw's screen coordinate is sm[0] * (display screen x) + sm[1], sm[2] * (display y) + sm[3].
    static constexpr float kIdentMap[4] = {1.0f, 0.0f, 1.0f, 0.0f};

    // The screen map of a VU1 projection P (a camera packet's 960..963) against the display's,
    // ctx+0x4A0 = VC x CS: inverse(ctx+0x4A0) x P = CS^-1 x CS_P. False when P is the display's.
    bool screenMapOf(const float* P, float sm[4]) const {
        const uint32_t ctx =
            *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(cell::manager::cameraContextArray));
        if (ctx < 0x10000u || P == nullptr)
            return false;
        const float* D = reinterpret_cast<const float*>(static_cast<uintptr_t>(ctx + 0x4A0u));
        float inv[16], k[16];
        bx::mtxInverse(inv, D);
        bx::mtxMul(k, inv, P);
        const float m[4] = {k[0], k[12], k[5], k[13]};
        bool ident = true;
        for (int i = 0; i < 4; ++i) {
            if (!std::isfinite(m[i]))
                return false;
            if (std::fabs(m[i] - kIdentMap[i]) > (i & 1 ? 5.0e-2f : 1.0e-3f))
                ident = false;
        }
        if (ident || m[0] == 0.0f || m[2] == 0.0f)
            return false;
        std::memcpy(sm, m, sizeof(m));
        return true;
    }

    // Auto fit: the display screen x (GS pixels, XYOFFSET included) at the display's left and right
    // edges. False unless the display is wider than 4:3.
    bool shownScreenX(float out[2]) const {
        if (!autoFit() || !wideFrame())
            return false;
        const float cx = static_cast<float>(displayOffset & 0xFFFF) / 16.0f + 0.5f * displayW();
        const float half = 0.5f * displayW() * dispW / frame43W();
        out[0] = cx - half;
        out[1] = cx + half;
        return true;
    }

    // NDC of a w x h (PS2 pixels) target at XYOFFSET `xyoff` = a * display NDC + b, per axis, for
    // draws whose screen map is `sm`.
    void cropFor(float crop[16], uint64_t xyoff, float w, float h, const float sm[4]) const {
        const float dw = displayW(), dh = displayH();
        const float ox = static_cast<float>(xyoff & 0xFFFF) / 16.0f;
        const float oy = static_cast<float>((xyoff >> 32) & 0xFFFF) / 16.0f;
        const float dox = static_cast<float>(displayOffset & 0xFFFF) / 16.0f;
        const float doy = static_cast<float>((displayOffset >> 32) & 0xFFFF) / 16.0f;
        const float ax = sm[0] * dw / w, bx_ = 2.0f * (sm[0] * (dox + 0.5f * dw) + sm[1] - ox) / w - 1.0f;
        const float ay = sm[2] * dh / h, by_ = 1.0f - 2.0f * (sm[2] * (doy + 0.5f * dh) + sm[3] - oy) / h;
        const float c[16] = {ax, 0, 0, 0, 0, ay, 0, 0, 0, 0, 1, 0, bx_, by_, 0, 1};
        std::memcpy(crop, c, sizeof(c));
    }

    // `noZ`: the draw writes no Z, so a depth copy the view holds stays current (softView).
    bgfx::ViewId viewFor(uint64_t frame, uint64_t xyoff, uint64_t scissor, const float** vpInv = nullptr,
                         bool whole = true, bool fresh = false, const float* sm = nullptr,
                         const float* mirror = nullptr, bool noZ = false) {
        const bool noColorRead = hintNoColorRead, noDepthRead = hintNoDepthRead;
        hintNoColorRead = hintNoDepthRead = false;
        if (!replaying) {
            if (vpInv) {
                vpInverse(view, proj, noReplayInv);
                *vpInv = noReplayInv;
            }
            return 0;
        }
        if (!ptclKeepRun)
            particleFlush();
        if (sm == nullptr)
            sm = kIdentMap;
        const int target = isDisplay(frame) ? -1 : regionFor(frame, scissor);
        if (target < 0)
            ++displayClock;
        if (target < 0 && !noZ)
            ++displayDepthGen;
        if (dumpArmed && target != dumpLast) {
            if (dumpLast != kCopyTarget)
                dumpTarget(dumpLast);
            dumpLast = target;
        }
        Seg& c = segs[cur];
        if (!fresh && c.target == target && (target < 0 || c.xyoff == xyoff) &&
            std::memcmp(c.sm, sm, sizeof(c.sm)) == 0 && c.mirrorOn == (mirror != nullptr) &&
            (mirror == nullptr || std::memcmp(c.mirror, mirror, sizeof(c.mirror)) == 0)) {
            if (vpInv)
                *vpInv = c.vpInv;
            if (target >= 0) {
                Region& r = regions[static_cast<size_t>(target)];
                r.written = true;
                r.drawClock = ++writeClock;
                if (whole)
                    r.gridReplay = ~0u;
                if (!noColorRead)
                    twinColorFill(r);
                if (!noDepthRead)
                    twinDepthFill(r);
            }
            if (whole)
                c.haveCopy = false;
            if (!noZ)
                c.haveDepth = false;
            return c.id;
        }
        if (target >= 0)
            saveForTick(target, false, false, noColorRead, noDepthRead);
        const size_t n = segs.size();
        if (segView(n) == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        Seg s{};
        s.id = segView(n);
        s.target = target;
        s.kind = target < 0                                    ? aom::dbg::kVkDisplay
                 : regions[static_cast<size_t>(target)].ps2Res ? aom::dbg::kVkRegionPs2
                                                               : aom::dbg::kVkRegion;
        s.xyoff = xyoff;
        std::memcpy(s.sm, sm, sizeof(s.sm));
        float p[16];
        std::memcpy(p, proj, sizeof(p));
        if (target < 0) {
            bgfx::setViewFrameBuffer(s.id, dispFb);
            bgfx::setViewRect(s.id, 0, 0, dispW, dispH);
            if (std::memcmp(sm, kIdentMap, sizeof(s.sm)) != 0) {
                float crop[16];
                cropFor(crop, displayOffset, displayW(), displayH(), sm);
                crop[12] *= frame43W() / dispW;  // display NDC spans the framebuffer, not the 4:3 frame
                bx::mtxMul(p, proj, crop);
            }
        } else {
            Region& r = regions[static_cast<size_t>(target)];
            r.written = true;
            r.drawClock = ++writeClock;
            if (whole)
                r.gridReplay = ~0u;
            bgfx::setViewFrameBuffer(s.id, r.fb);
            bgfx::setViewRect(s.id, 0, 0, r.pw, r.ph);
            float crop[16];
            cropFor(crop, xyoff, r.w, r.h, sm);
            if (r.mx) {
                // Display NDC spans the auto-fit display, the region's NDC its own sides as well.
                const float a = static_cast<float>(r.pw - 2 * r.mx) / r.pw;
                crop[0] *= a * dispW / frame43W();
                crop[12] *= a;
            }
            bx::mtxMul(p, proj, crop);
        }
        bgfx::setViewClear(s.id, BGFX_CLEAR_NONE);
        bgfx::setViewMode(s.id, bgfx::ViewMode::Sequential);
        if (mirror != nullptr) {
            std::memcpy(s.mirror, mirror, sizeof(s.mirror));
            s.mirrorOn = true;
            const uint16_t W = target < 0 ? dispW : regions[static_cast<size_t>(target)].pw;
            const uint16_t H = target < 0 ? dispH : regions[static_cast<size_t>(target)].ph;
            const float gsW = target < 0 ? displayW() : regions[static_cast<size_t>(target)].w;
            mirrorView(s, view, p, W, H, gsW > 0.0f ? W / gsW : 1.0f);
            mirrorScissored.push_back(s.id);
        } else {
            bgfx::setViewTransform(s.id, view, p);
        }
        vpInverse(view, p, s.vpInv);
        std::memcpy(s.vmat, view, sizeof(s.vmat));
        std::memcpy(s.pmat, p, sizeof(s.pmat));
        segs.push_back(s);
        cur = segs.size() - 1;
        if (target < 0 && takeAheadZ(s.id))
            ++displayDepthGen;
        if (vpInv)
            *vpInv = segs[cur].vpInv;
        return segs[cur].id;
    }

    // A host-only target of `like`'s sizes, tagged `tag` (above any FBP, so no FRAME or TEX0 finds it).
    int hostRegion(uint32_t tag, int like) {
        const Region l = regions[static_cast<size_t>(like)];
        for (size_t i = 0; i < regions.size(); ++i) {
            Region& r = regions[i];
            if (r.fbp != tag)
                continue;
            if (r.w != l.w || r.h != l.h || r.pw != l.pw || r.ph != l.ph || r.mx != l.mx) {
                dropTwin(r);
                if (bgfx::isValid(r.fb))
                    bgfx::destroy(r.fb);
                createExact(r, l.w, l.h, l.pw, l.ph, l.mx);
            }
            return static_cast<int>(i);
        }
        Region r;
        r.fbp = tag;
        r.fbw = l.fbw;
        createExact(r, l.w, l.h, l.pw, l.ph, l.mx);
        regions.push_back(r);
        return static_cast<int>(regions.size() - 1);
    }

    // A new view drawing into region `target` with no GS FRAME of its own (a host pass).
    bgfx::ViewId hostView(int target) {
        if (!replaying)
            return kNoView;
        particleFlush();
        saveForTick(target);
        const size_t n = segs.size();
        if (segView(n) == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        Region& r = regions[static_cast<size_t>(target)];
        r.written = true;
        r.drawClock = ++writeClock;
        Seg s{};
        s.id = segView(n);
        s.target = target;
        s.kind = aom::dbg::kVkHostPass;
        s.xyoff = 0;
        std::memcpy(s.sm, kIdentMap, sizeof(s.sm));
        bgfx::setViewFrameBuffer(s.id, r.fb);
        bgfx::setViewRect(s.id, 0, 0, r.pw, r.ph);
        bgfx::setViewClear(s.id, BGFX_CLEAR_NONE);
        bgfx::setViewMode(s.id, bgfx::ViewMode::Sequential);
        bgfx::setViewTransform(s.id, view, proj);
        vpInverse(view, proj, s.vpInv);
        segs.push_back(s);
        cur = segs.size() - 1;
        return s.id;
    }

    // A 1x1 texture for a sampler a primitive declares but does not read.
    bgfx::TextureHandle white = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle whiteTexture() {
        if (!bgfx::isValid(white)) {
            const uint32_t px = 0xFFFFFFFFu;
            white = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(&px, 4));
        }
        return white;
    }

    double zM10 = 0, zM11 = 0, zM14 = 0, zM15 = 0;
    bool haveZ = false;

    void readScreenMatrix() {
        haveZ = false;
        const uint32_t ctx =
            *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(cell::manager::cameraContextArray));
        if (ctx < 0x10000u)
            return;
        const float* m = reinterpret_cast<const float*>(static_cast<uintptr_t>(ctx + 0x4A0u));
        zM10 = m[10];
        zM11 = m[11];
        zM14 = m[14];
        zM15 = m[15];
        haveZ = std::isfinite(zM10) && std::isfinite(zM11) && std::isfinite(zM14) && std::isfinite(zM15) &&
                (zM11 != 0.0 || zM15 != 0.0) && (zM10 * zM15 - zM11 * zM14) != 0.0;
    }

    // Host NDC depth of GS Z `z`, with the frame's terms read once for a batch of vertices.
    struct DepthMap {
        double m10, m11, m14, m15, p10, p11, p14, p15, lo;
        // The view depth of GS Z `z` (<= 0: none).
        double viewDepth(uint32_t z) const {
            const double Z = static_cast<double>(z);
            const double den = Z * m11 - m10;
            return den != 0.0 ? (m14 - Z * m15) / den : -1.0;
        }
        float operator()(uint32_t z) const {
            const double Z = static_cast<double>(z);
            const double hi = 1.0;
            const double den = Z * m11 - m10;
            const double d = den != 0.0 ? (m14 - Z * m15) / den : -1.0;
            double ndc = 1.0;
            if (d > 0.0) {
                const double hw = p11 * d + p15;
                if (hw > 0.0)
                    ndc = (p10 * d + p14) / hw;
            }
            return static_cast<float>(std::min(std::max(ndc, lo), hi));
        }
    };
    // False when the frame has no camera to relate the two.
    bool depthMap(DepthMap& m) const {
        if (!haveZ)
            return false;
        m = DepthMap{zM10,
                     zM11,
                     zM14,
                     zM15,
                     static_cast<double>(proj[10]),
                     static_cast<double>(proj[11]),
                     static_cast<double>(proj[14]),
                     static_cast<double>(proj[15]),
                     bgfx::getCaps()->homogeneousDepth ? -1.0 : 0.0};
        return true;
    }
    bool depthOf(uint32_t z, float& out) const {
        DepthMap m;
        if (!depthMap(m))
            return false;
        out = m(z);
        return true;
    }
    // u_gsZ of a model draw (vs_modellit / vs_modeltex / fs_modeltex): [0] = M10, M11, M14, M15 of
    // the VU1 projection P (nullptr: ctx+0x4A0); [1] = (x, y, z, 1) with (x Z + y) / (z Z + 1) the
    // host window depth DepthMap gives integer GS Z Z. All zero without a camera.
    void gsZTerms(const float* P, float out[8]) const {
        std::memset(out, 0, 8 * sizeof(float));
        if (!haveZ)
            return;
        const double m10 = P ? P[10] : zM10, m11 = P ? P[11] : zM11, m14 = P ? P[14] : zM14, m15 = P ? P[15] : zM15;
        // ndc = (p10 d + p14) / (p11 d + p15) with d = (m14 - Z m15) / (Z m11 - m10).
        const double p10 = proj[10], p11 = proj[11], p14 = proj[14], p15 = proj[15];
        double a = p14 * m11 - p10 * m15, b = p10 * m14 - p14 * m10;
        const double c = p15 * m11 - p11 * m15, e = p11 * m14 - p15 * m10;
        if (bgfx::getCaps()->homogeneousDepth) {
            a = 0.5 * a + 0.5 * c;
            b = 0.5 * b + 0.5 * e;
        }
        if (e == 0.0 || !std::isfinite(a / e) || !std::isfinite(b / e) || !std::isfinite(c / e))
            return;
        out[0] = static_cast<float>(m10);
        out[1] = static_cast<float>(m11);
        out[2] = static_cast<float>(m14);
        out[3] = static_cast<float>(m15);
        out[4] = static_cast<float>(a / e);
        out[5] = static_cast<float>(b / e);
        out[6] = static_cast<float>(c / e);
        out[7] = 1.0f;
    }

    // far_tint: where the solar flare's glare mask takes the display's depth (GsPath1Backend::prepareRegion,
    // flareDepth), a pixel of the stage past the PS2's streamed reach reads as nothing drawn, as the PS2's
    // background there did, fading in over one cell. Set by the display's model draws of this replay
    // (GsMeshBackend::noteFarMark).
    struct FarMark {
        uint32_t replay = ~0u;
        float params[4] = {};  // x 1, y 1 / cell size, zw the grid origin
        float ring[4] = {};    // the reach in grid cells: x in [x, y), z in [z, w)
        float vpInv[16] = {};  // display NDC and depth -> world
    } farMark;
    void noteFarMark(const float* params, const float* ring) {
        if (!replaying || cur >= segs.size() || segs[cur].target != -1)
            return;
        farMark.replay = replayNo;
        std::memcpy(farMark.params, params, sizeof(farMark.params));
        std::memcpy(farMark.ring, ring, sizeof(farMark.ring));
        std::memcpy(farMark.vpInv, segs[cur].vpInv, sizeof(farMark.vpInv));
    }

    // ---- destination copies ----------------------------------------------------------------
    int targetOf(uint64_t frame, uint64_t scissor) { return isDisplay(frame) ? -1 : regionFor(frame, scissor); }

    static constexpr int kCopyTarget = -2;
    bgfx::ViewId viewWithCopy(uint64_t frame, uint64_t xyoff, uint64_t scissor, const float rect[4],
                              bgfx::TextureHandle& copy, bool noZ = false) {
        copy = BGFX_INVALID_HANDLE;
        if (!replaying || copyDraw == nullptr)
            return kNoView;
        particleFlush();
        const int target = targetOf(frame, scissor);
        bgfx::TextureHandle src = BGFX_INVALID_HANDLE;
        uint16_t w = 0, h = 0;
        bgfx::TextureHandle* slot = nullptr;
        bgfx::FrameBufferHandle* slotFb = nullptr;
        if (target < 0) {
            src = dispTex;
            w = dispW;
            h = dispH;
            slot = &dispCopy;
            slotFb = &dispCopyFb;
            if (bgfx::isValid(dispCopyFb) && (dispCopyW != w || dispCopyH != h)) {
                bgfx::destroy(dispCopyFb);
                dispCopyFb = BGFX_INVALID_HANDLE;
            }
            dispCopyW = w;
            dispCopyH = h;
        } else {
            Region& r = regions[static_cast<size_t>(target)];
            twinColorFill(r);
            src = r.color;
            w = r.pw;
            h = r.ph;
            slot = &r.copy;
            slotFb = &r.copyFb;
        }
        if (!bgfx::isValid(src) || w == 0 || h == 0)
            return kNoView;
        if (!bgfx::isValid(*slotFb)) {
            *slot = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
                                          BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP |
                                              BGFX_SAMPLER_V_CLAMP);
            *slotFb = bgfx::createFrameBuffer(1, slot, true);
        }
        const Seg& c = segs[cur];
        const bool same =
            c.target == target && (target < 0 || c.xyoff == xyoff) && std::memcmp(c.sm, kIdentMap, sizeof(c.sm)) == 0;
        const bool overlaps =
            rect[0] < c.dirty[2] && c.dirty[0] < rect[2] && rect[1] < c.dirty[3] && c.dirty[1] < rect[3];
        if (same && c.haveCopy && !overlaps) {
            copy = *slot;
            return c.id;
        }
        if (segView(segs.size()) == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        // The copy is still current outside the pixels drawn since it was made: copy only those again.
        std::int32_t rx0 = 0, ry0 = 0, rx1 = w, ry1 = h;
        if (same && c.haveCopy && c.dirty[2] > c.dirty[0] && c.dirty[3] > c.dirty[1]) {
            rx0 = std::max(0, static_cast<std::int32_t>(std::floor(c.dirty[0])));
            ry0 = std::max(0, static_cast<std::int32_t>(std::floor(c.dirty[1])));
            rx1 = std::min(static_cast<std::int32_t>(w), static_cast<std::int32_t>(std::ceil(c.dirty[2])));
            ry1 = std::min(static_cast<std::int32_t>(h), static_cast<std::int32_t>(std::ceil(c.dirty[3])));
        }
        const bool partial = rx1 > rx0 && ry1 > ry0 && (rx1 - rx0 < w || ry1 - ry0 < h);
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkDestCopy;
        cs.px = partial ? static_cast<uint32_t>((rx1 - rx0) * (ry1 - ry0)) : static_cast<uint32_t>(w) * h;
        segs.push_back(cs);
        cur = segs.size() - 1;
        if (partial)
            bgfx::setScissor(static_cast<uint16_t>(rx0), static_cast<uint16_t>(ry0), static_cast<uint16_t>(rx1 - rx0),
                             static_cast<uint16_t>(ry1 - ry0));
        drawCopy(cs.id, *slotFb, w, h, src);
        const bgfx::ViewId v = viewFor(frame, xyoff, scissor, nullptr, false, true, nullptr, nullptr, noZ);
        if (v == kNoView)
            return v;
        segs[cur].haveCopy = true;
        std::memset(segs[cur].dirty, 0, sizeof(segs[cur].dirty));
        copy = *slot;
        return v;
    }

    // `src` drawn 1:1, alpha included, into `fb` (w x h) in view `v`. The draw itself is
    // GsPath1Backend's (fs_gstex, DECAL + TCC): fs_blit writes a constant alpha.
    // [u0, u1]: the horizontal span of `src` drawn. False when nothing was drawn.
    bool (*copyDraw)(bgfx::ViewId v, bgfx::TextureHandle src, float u0, float u1) = nullptr;
    // Eye glow (manager/geometry/eye_glow_backend.h): the bloom passes over the finished display,
    // their views appended to `order`.
    void (*eyeGlowPost)(std::vector<bgfx::ViewId>& order) = nullptr;
    // The segment drawing in view `v` this frame, or nullptr.
    const Seg* segOf(bgfx::ViewId v) const {
        for (const Seg& sg : segs)
            if (sg.id == v)
                return &sg;
        return nullptr;
    }
    bool drawCopy(bgfx::ViewId v, bgfx::FrameBufferHandle fb, uint16_t w, uint16_t h, bgfx::TextureHandle src,
                  float u0 = 0.0f, float u1 = 1.0f) {
        bgfx::setViewFrameBuffer(v, fb);
        bgfx::setViewRect(v, 0, 0, w, h);
        bgfx::setViewClear(v, BGFX_CLEAR_NONE);
        bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
        return copyDraw != nullptr && copyDraw(v, src, u0, u1);
    }

    // `src` (srcW x srcH texels, horizontal span [u0, u1]) filtered down onto the whole of `fb`
    // (fs_downscale_rgba).
    void drawReducedCopy(bgfx::ViewId v, bgfx::FrameBufferHandle fb, uint16_t w, uint16_t h, bgfx::TextureHandle src,
                         uint16_t srcW, uint16_t srcH, float u0, float u1) {
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return;
        bgfx::setViewFrameBuffer(v, fb);
        bgfx::setViewRect(v, 0, 0, w, h);
        bgfx::setViewClear(v, BGFX_CLEAR_NONE);
        bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(v, nullptr, ortho);
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* q = reinterpret_cast<render::Vertex*>(tvb.data);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float c[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 6; ++i) {
            q[i] = render::Vertex{};
            q[i].x = c[i][0];
            q[i].y = c[i][1];
            q[i].u = u0 + c[i][0] * (u1 - u0);
            q[i].v = flipV ? 1.0f - c[i][1] : c[i][1];
            q[i].color = 0xFFFFFFFFu;
        }
        const float area[4] = {static_cast<float>(srcW), static_cast<float>(srcH),
                               std::clamp((u1 - u0) * srcW / w, 1.0f, 4.0f),
                               std::clamp(static_cast<float>(srcH) / h, 1.0f, 4.0f)};
        bgfx::setUniform(u_downscale, area);
        bgfx::setTexture(0, s_blitTex, src, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
        AOM_DBG_DRAW(v, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, 6);
        bgfx::submit(v, downscaleRgbaProgram);
    }

    // A path-1 draw into the current view covered `rect` (host pixels of its target).
    void noteDrawn(const float rect[4]) {
        if (!replaying || segs.empty())
            return;
        Seg& c = segs[cur];
        if (c.dirty[2] <= c.dirty[0] || c.dirty[3] <= c.dirty[1]) {
            std::memcpy(c.dirty, rect, sizeof(c.dirty));
            return;
        }
        c.dirty[0] = std::min(c.dirty[0], rect[0]);
        c.dirty[1] = std::min(c.dirty[1], rect[1]);
        c.dirty[2] = std::max(c.dirty[2], rect[2]);
        c.dirty[3] = std::max(c.dirty[3], rect[3]);
    }

    // The view the VU1 geometry of the current layer position draws into (context 1), projected
    // through the camera packet's P (VU1 960..963) when one is given.
    bgfx::ViewId modelView(const float** vpInv = nullptr, const float* P = nullptr, bool noZ = false) {
        float sm[4];
        const bool mapped = screenMapOf(P, sm);
        const bgfx::ViewId v = viewFor(reg[R_FRAME_1], reg[R_XYOFFSET_1], reg[R_SCISSOR_1], vpInv, true, false,
                                       mapped ? sm : nullptr, nullptr, noZ);
        texLodBiasNow() = texLodBiasFor(v);
        if (v != kNoView && replaying && regionDepth != nullptr && !isDisplay(reg[R_FRAME_1])) {
            const int ri = regionFor(reg[R_FRAME_1], reg[R_SCISSOR_1]);
            if (sharedZ(ri, reg[R_ZBUF_1], reg[R_XYOFFSET_1]))
                regionDepth(v, ri);
        }
        return v;
    }
    // A mod water body's mirrored draws: modelView in a view of the body's own. `mirror` = the plane's height, its
    // box (x0, z0, x1, z1) and 1 to clip at the plane. The view's scissor is the box at the plane's height through
    // the view's transform; with the clip, the projection's z row is the plane (an oblique near plane), so what the
    // mirror lifts above the plane is clipped. The surfaces' depth stays the GS Z fs_modeltex writes, not this z.
    bgfx::ViewId modelViewMirror(const float* P, const float mirror[6]) {
        float sm[4];
        const bool mapped = screenMapOf(P, sm);
        const bgfx::ViewId v = viewFor(reg[R_FRAME_1], reg[R_XYOFFSET_1], reg[R_SCISSOR_1], nullptr, true, false,
                                       mapped ? sm : nullptr, mirror);
        texLodBiasNow() = texLodBiasFor(v);
        if (v != kNoView && replaying && regionDepth != nullptr && !isDisplay(reg[R_FRAME_1])) {
            const int ri = regionFor(reg[R_FRAME_1], reg[R_SCISSOR_1]);
            if (sharedZ(ri, reg[R_ZBUF_1], reg[R_XYOFFSET_1]))
                regionDepth(v, ri);
        }
        return v;
    }
    const Seg* currentSeg() const { return replaying && cur < segs.size() ? &segs[cur] : nullptr; }
    // Whether a world box (lo, hi) projects wholly off mirror view s's scissor, through the transform mirrorView
    // took it with: none of its draw's pixels then lands. False when a corner lies behind the eye (unbounded).
    bool mirrorBoxOff(const Seg& s, const float lo[3], const float hi[3]) const {
        if (!s.mirrorOn)
            return false;
        if (s.mirrorEmpty)
            return true;
        const uint16_t W = s.target < 0 ? dispW : regions[static_cast<size_t>(s.target)].pw;
        const uint16_t H = s.target < 0 ? dispH : regions[static_cast<size_t>(s.target)].ph;
        float vp[16];
        bx::mtxMul(vp, s.vmat, s.pmat);
        float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
        for (int k = 0; k < 8; ++k) {
            const float q[3] = {(k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2]};
            float c[4];
            for (int j = 0; j < 4; ++j)
                c[j] = q[0] * vp[j] + q[1] * vp[4 + j] + q[2] * vp[8 + j] + vp[12 + j];
            if (!(c[3] > 1e-3f))
                return false;
            const float px = (0.5f + 0.5f * c[0] / c[3]) * W, py = (0.5f - 0.5f * c[1] / c[3]) * H;
            x0 = std::min(x0, px);
            x1 = std::max(x1, px);
            y0 = std::min(y0, py);
            y1 = std::max(y1, py);
        }
        constexpr float kMargin = 2.0f;  // host pixels: rasterisation at the box's edge
        const float sx0 = s.mirrorScissor[0], sy0 = s.mirrorScissor[1];
        const float sx1 = sx0 + s.mirrorScissor[2], sy1 = sy0 + s.mirrorScissor[3];
        return x1 + kMargin < sx0 || x0 - kMargin > sx1 || y1 + kMargin < sy0 || y0 - kMargin > sy1;
    }
    static void mirrorView(Seg& s, const float* view, const float* p, uint16_t W, uint16_t H, float hostPerGs) {
        float vp[16];
        bx::mtxMul(vp, view, p);
        float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
        bool whole = false;
        for (int k = 0; k < 4 && !whole; ++k) {
            const float q[3] = {(k & 1) ? s.mirror[3] : s.mirror[1], s.mirror[0], (k & 2) ? s.mirror[4] : s.mirror[2]};
            float c[4];
            for (int j = 0; j < 4; ++j)
                c[j] = q[0] * vp[j] + q[1] * vp[4 + j] + q[2] * vp[8 + j] + vp[12 + j];
            if (!(c[3] > 1e-3f)) {
                whole = true;  // a corner behind the eye: the box's screen extent is unbounded
                break;
            }
            const float px = (0.5f + 0.5f * c[0] / c[3]) * W, py = (0.5f - 0.5f * c[1] / c[3]) * H;
            lo[0] = std::min(lo[0], px);
            hi[0] = std::max(hi[0], px);
            lo[1] = std::min(lo[1], py);
            hi[1] = std::max(hi[1], py);
        }
        // The layer 15 surface samples the target waved: a few GS pixels past the box still read it.
        const float pad = 3.0f * hostPerGs;
        const float x0 = whole ? 0.0f : std::clamp(std::floor(lo[0] - pad), 0.0f, static_cast<float>(W));
        const float y0 = whole ? 0.0f : std::clamp(std::floor(lo[1] - pad), 0.0f, static_cast<float>(H));
        const float x1 = whole ? W : std::clamp(std::ceil(hi[0] + pad), 0.0f, static_cast<float>(W));
        const float y1 = whole ? H : std::clamp(std::ceil(hi[1] + pad), 0.0f, static_cast<float>(H));
        s.mirrorEmpty = !(x1 > x0 && y1 > y0);
        s.mirrorRaw[0] = lo[0];
        s.mirrorRaw[1] = lo[1];
        s.mirrorRaw[2] = hi[0];
        s.mirrorRaw[3] = hi[1];
        s.mirrorWhole = whole;
        s.mirrorScissor[0] = static_cast<uint16_t>(x0);
        s.mirrorScissor[1] = static_cast<uint16_t>(y0);
        s.mirrorScissor[2] = static_cast<uint16_t>(s.mirrorEmpty ? 0.0f : x1 - x0);
        s.mirrorScissor[3] = static_cast<uint16_t>(s.mirrorEmpty ? 0.0f : y1 - y0);
        bgfx::setViewScissor(s.id, s.mirrorScissor[0], s.mirrorScissor[1], s.mirrorScissor[2], s.mirrorScissor[3]);
        float pc[16];
        std::memcpy(pc, p, sizeof(pc));
        if (s.mirror[5] > 0.5f) {
            // The plane y = h, kept below: f = h - y >= 0, through the view's inverse into view space. z = e f
            // ([0, w] depth) or 2 e f - w ([-w, w]); e small, so the far side (e f <= w) never clips in reach.
            constexpr float e = 1.0f / 1024.0f;
            float inv[16];
            bx::mtxInverse(inv, view);
            const bool homog = bgfx::getCaps()->homogeneousDepth;
            for (int r = 0; r < 4; ++r) {
                const float f = -inv[r * 4 + 1] + (r == 3 ? s.mirror[0] : 0.0f) * inv[r * 4 + 3];
                pc[r * 4 + 2] = homog ? 2.0f * e * f - p[r * 4 + 3] : e * f;
            }
        }
        bgfx::setViewTransform(s.id, view, pc);
    }

    // ---- PC enhancement: texture filtering ----
    // The GS level depends on depth alone, so at more host lines than PS2 lines a surface takes a
    // coarser mip than its pixels need. texture_filter = 1 lowers the level by log2 of the target's
    // host lines per PS2 line (never raises it); texture_lod_bias adds to either mode.
    // texture_anisotropy (2..16, only with texture_filter = 1) averages up to that many taps of the
    // same level along a pixel's long footprint, on a TEX1 that filters linearly. Empty: off.
    // Read again after a settings save, so the Options menu's change shows on the next draw.
    struct TexFilter {
        bool hostRes = false;
        float bias = 0.0f;
        int aniso = 0;
    };
    static const TexFilter& texFilter() {
        static TexFilter t;
        static uint32_t gen = ~0u;
        if (gen == ::kernel::platform::settingsGeneration())
            return t;
        gen = ::kernel::platform::settingsGeneration();
        t = [] {
            TexFilter f;
            if (const char* e = ::kernel::platform::setting("AOM_TEXTURE_FILTER"))
                f.hostRes = std::atoi(e) == 1;
            if (const char* e = ::kernel::platform::setting("AOM_TEXTURE_LOD_BIAS")) {
                const float b = std::strtof(e, nullptr);
                if (std::isfinite(b))
                    f.bias = std::clamp(b, -4.0f, 4.0f);
            }
            if (const char* e = ::kernel::platform::setting("AOM_TEXTURE_ANISOTROPY")) {
                const int n = std::atoi(e);
                if (f.hostRes && (n == 2 || n == 4 || n == 8 || n == 16))
                    f.aniso = n;
            }
            return f;
        }();
        return t;
    }
    // u_gsLod.x for a TEX1: 1, or with texture_anisotropy the taps when MMAG is bilinear and MMIN
    // linear (1, 4, 5). Point filters stay as they are.
    static float lodTaps(uint64_t tex1) {
        const int n = texFilter().aniso;
        const uint32_t mmin = static_cast<uint32_t>((tex1 >> 6) & 7);
        if (n == 0 || ((tex1 >> 5) & 1) == 0 || (mmin != 1 && mmin != 4 && mmin != 5))
            return 1.0f;
        return static_cast<float>(n);
    }
    // The level bias of the target the last modelView() chose, for lodParams.
    static float& texLodBiasNow() {
        static float b = 0.0f;
        return b;
    }
    float texLodBiasFor(bgfx::ViewId v) {
        const TexFilter& tf = texFilter();
        float b = tf.bias;
        if (tf.hostRes && v != kNoView) {
            const int t = replaying ? targetOf(reg[R_FRAME_1], reg[R_SCISSOR_1]) : -1;
            float lines = 1.0f;
            if (t < 0)
                lines = dispH / displayH();
            else if (static_cast<size_t>(t) < regions.size() && regions[static_cast<size_t>(t)].h != 0)
                lines = static_cast<float>(regions[static_cast<size_t>(t)].ph) / regions[static_cast<size_t>(t)].h;
            if (lines > 1.0f)
                b -= std::log2(lines);
        }
        return b;
    }

    // ---- PC enhancement: soft particles ----
    // A blended card that does not write Z reads the depth its target held before it, and fades
    // where it nears that depth instead of being cut by the Z test. AOM_SOFT_PARTICLES=0, or the
    // debug menu, turns it off; nothing below runs then.
    bool softParticles = true;
    struct DepthCopy {
        uint16_t w = 0, h = 0;
        bgfx::TextureHandle tex = BGFX_INVALID_HANDLE;
    };
    std::vector<DepthCopy> depthCopies;
    bgfx::TextureHandle depthCopy(uint16_t w, uint16_t h) {
        for (const DepthCopy& d : depthCopies)
            if (d.w == w && d.h == h)
                return d.tex;
        DepthCopy d;
        d.w = w;
        d.h = h;
        d.tex = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::D24S8,
                                      BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST | BGFX_SAMPLER_POINT |
                                          BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        depthCopies.push_back(d);
        return d.tex;
    }

    // modelView() for a soft card: `depth` is a copy of the target's depth taken after every draw
    // before this one (a view of its own whose blit runs first), or invalid when there is none.
    bgfx::ViewId softView(bgfx::TextureHandle& depth) {
        depth = BGFX_INVALID_HANDLE;
        if (!replaying || !softParticles || segs.empty())
            return modelView();
        particleFlush();
        const uint64_t frame = reg[R_FRAME_1], xyoff = reg[R_XYOFFSET_1], scissor = reg[R_SCISSOR_1];
        const int target = targetOf(frame, scissor);
        bgfx::TextureHandle src = BGFX_INVALID_HANDLE;
        uint16_t w = 0, h = 0;
        if (target < 0) {
            src = displayDepth();
            w = dispW;
            h = dispH;
        } else {
            Region& r = regions[static_cast<size_t>(target)];
            twinDepthFill(r);
            if (bgfx::isValid(r.fb))
                src = bgfx::getTexture(r.fb, 1);
            w = r.pw;
            h = r.ph;
        }
        if (!bgfx::isValid(src) || w == 0 || h == 0)
            return modelView();
        const bgfx::TextureHandle copy = depthCopy(w, h);
        const Seg& c = segs[cur];
        if (c.haveDepth && c.target == target && (target < 0 || c.xyoff == xyoff) &&
            std::memcmp(c.sm, kIdentMap, sizeof(c.sm)) == 0) {
            const bgfx::ViewId v = modelView();
            segs[cur].haveDepth = true;
            depth = copy;
            return v;
        }
        if (!enhanceRoom(2))
            return modelView();
        EnhanceScope scope(*this);
        if (segView(segs.size()) == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkSoftDepth;
        cs.px = static_cast<uint32_t>(w) * h;
        segs.push_back(cs);
        cur = segs.size() - 1;
        bgfx::setViewClear(cs.id, BGFX_CLEAR_NONE);
        bgfx::blit(cs.id, copy, 0, 0, src);
        const bgfx::ViewId v = viewFor(frame, xyoff, scissor, nullptr, true, true);
        if (v == kNoView)
            return v;
        segs[cur].haveDepth = true;
        depth = copy;
        return v;
    }

    // viewFor() for a smooth depth-haze plane (GsPath1Backend, smooth_depth_haze): as softView, for
    // a path-1 target. `depth` is invalid when there is no copy; the view is then viewFor's, with `noZ`. With the copy
    // the plane writes alpha only.
    bgfx::ViewId hazeView(uint64_t frame, uint64_t xyoff, uint64_t scissor, bgfx::TextureHandle& depth, bool noZ) {
        depth = BGFX_INVALID_HANDLE;
        const bool planeNoZ = ptclNoZDraws();
        if (!replaying || segs.empty())
            return viewFor(frame, xyoff, scissor, nullptr, false, false, nullptr, nullptr, noZ);
        particleFlush();
        const int target = isDisplay(frame) ? -1 : regionFor(frame, scissor);
        bgfx::TextureHandle src = BGFX_INVALID_HANDLE;
        uint16_t w = 0, h = 0;
        if (target < 0) {
            src = displayDepth();
            w = dispW;
            h = dispH;
        } else {
            Region& r = regions[static_cast<size_t>(target)];
            twinDepthFill(r);
            if (bgfx::isValid(r.fb))
                src = bgfx::getTexture(r.fb, 1);
            w = r.pw;
            h = r.ph;
        }
        if (!bgfx::isValid(src) || w == 0 || h == 0)
            return viewFor(frame, xyoff, scissor, nullptr, false, false, nullptr, nullptr, noZ);
        const bgfx::TextureHandle copy = depthCopy(w, h);
        const Seg& c = segs[cur];
        if (c.haveDepth && c.target == target && (target < 0 || c.xyoff == xyoff) &&
            std::memcmp(c.sm, kIdentMap, sizeof(c.sm)) == 0) {
            const bgfx::ViewId v = viewFor(frame, xyoff, scissor, nullptr, false, false, nullptr, nullptr, planeNoZ);
            segs[cur].haveDepth = true;
            depth = copy;
            return v;
        }
        if (!enhanceRoom(2))
            return viewFor(frame, xyoff, scissor, nullptr, false, false, nullptr, nullptr, noZ);
        EnhanceScope scope(*this);
        if (segView(segs.size()) == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkHazeDepth;
        cs.px = static_cast<uint32_t>(w) * h;
        segs.push_back(cs);
        cur = segs.size() - 1;
        bgfx::setViewClear(cs.id, BGFX_CLEAR_NONE);
        bgfx::blit(cs.id, copy, 0, 0, src);
        const bgfx::ViewId v = viewFor(frame, xyoff, scissor, nullptr, false, true, nullptr, nullptr, planeNoZ);
        if (v == kNoView)
            return v;
        segs[cur].haveDepth = true;
        depth = copy;
        return v;
    }

    // u_softProj of a soft draw: the host projection's z and w terms (p10, p11, p14, p15), and with
    // `ndc` (a, b) mapping a depth texel d to NDC z = a d + b.
    // ---- PC enhancement: fog order crossfade ----
    // When the depth sort of the particle geodisps reorders a layer's emitters, GsMeshBackend keeps
    // the target as the new order drew it, puts back the copy taken before the layer's first geodisp
    // draw, replays an earlier order over it and mixes the kept picture back in, once per earlier
    // order still showing.
    // AOM_FOG_ORDER_CROSSFADE=0, or the debug menu, turns it off; nothing below runs then, nor on
    // a frame outside a fade. 1 is the default length; N >= 2 fades over N frames.
    static constexpr int kFogOrderCrossfadeDefault = 24, kFogOrderCrossfadeMax = 120;
    bool fogOrderCrossfade = true;
    int fogOrderCrossfadeFrames = kFogOrderCrossfadeDefault;
    bool fogOrderCrossfadeFast = false;  // fog_order_crossfade_quality = fast (GsMeshBackend::xfadeQuality)
    bgfx::FrameBufferHandle xfBefore = BGFX_INVALID_HANDLE, xfNew = BGFX_INVALID_HANDLE;
    uint16_t xfW = 0, xfH = 0;
    int xfTarget = 0;
    bgfx::TextureHandle xfColor() const {
        if (xfTarget < 0)
            return dispTex;
        twinColorFill(regions[static_cast<size_t>(xfTarget)]);
        return regions[static_cast<size_t>(xfTarget)].color;
    }

    // The target's colour drawn into `fb` in a view of its own.
    bool xfadeCopy(bgfx::FrameBufferHandle fb) {
        particleFlush();
        if (segView(segs.size()) == kNoView) {
            ++viewsExhausted;
            return false;
        }
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkXfade;
        cs.px = static_cast<uint32_t>(xfW) * xfH;
        segs.push_back(cs);
        cur = segs.size() - 1;
        drawCopy(cs.id, fb, xfW, xfH, xfColor());
        return true;
    }

    // The model target as it stands before the fading layer's first geodisp draw, into xfBefore. `particles`:
    // every draw of the span is a particle card; on the display under particle_resolution = half its orders are
    // mixed in the particle buffers instead (ptclLayerBegin), with no copy.
    bool xfadeBegin(bool particles = false) {
        if (!replaying || segs.empty() || copyDraw == nullptr || !enhanceRoom(1))
            return false;
        xfTarget = targetOf(reg[R_FRAME_1], reg[R_SCISSOR_1]);
        const uint16_t w = xfTarget < 0 ? dispW : regions[static_cast<size_t>(xfTarget)].pw;
        const uint16_t h = xfTarget < 0 ? dispH : regions[static_cast<size_t>(xfTarget)].ph;
        if (!bgfx::isValid(xfColor()) || w == 0 || h == 0)
            return false;
        if (!bgfx::isValid(xfBefore) || xfW != w || xfH != h) {
            for (bgfx::FrameBufferHandle* f : {&xfBefore, &xfNew}) {
                if (bgfx::isValid(*f))
                    bgfx::destroy(*f);
                *f = bgfx::createFrameBuffer(w, h, bgfx::TextureFormat::RGBA8,
                                             BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP |
                                                 BGFX_SAMPLER_V_CLAMP);
            }
            xfW = w;
            xfH = h;
        }
        static const bool layersOff = ptclEnvOff("AOM_PTCL_LAYER");
        if (particles && xfTarget < 0 && particleHalf && !layersOff && ptclLayerBegin())
            return true;
        return xfadeCopy(xfBefore);
    }

    // The target (the new order) saved into xfNew, then a fresh model view that puts xfBefore back:
    // the old order replays next, into the target and against its own depth. `replayViews`: the
    // views the replay and its composite will take.
    bool xfadeRestore(size_t replayViews) {
        if (targetOf(reg[R_FRAME_1], reg[R_SCISSOR_1]) != xfTarget || !enhanceRoom(2 + replayViews) ||
            !xfadeCopy(xfNew))
            return false;
        const bgfx::ViewId v = viewFor(reg[R_FRAME_1], reg[R_XYOFFSET_1], reg[R_SCISSOR_1], nullptr, true, true,
                                       nullptr, nullptr, ptclNoZ());
        if (v == kNoView)
            return false;
        copyDraw(v, bgfx::getTexture(xfBefore), 0.0f, 1.0f);
        return true;
    }

    // xfNew blended over the target at alpha `a`.
    void xfadeComposite(float a) {
        particleFlush();
        if (segView(segs.size()) == kNoView || !bgfx::isValid(blitProgram) ||
            bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return;
        if (xfTarget >= 0)
            saveForTick(xfTarget);
        Seg s{};
        s.id = segView(segs.size());
        s.target = kCopyTarget;
        s.kind = aom::dbg::kVkXfade;
        s.px = static_cast<uint32_t>(xfW) * xfH;
        segs.push_back(s);
        cur = segs.size() - 1;
        if (xfTarget < 0) {
            ++displayClock;
            bgfx::setViewFrameBuffer(s.id, dispFb);
        } else {
            Region& r = regions[static_cast<size_t>(xfTarget)];
            r.written = true;
            r.drawClock = ++writeClock;
            bgfx::setViewFrameBuffer(s.id, r.fb);
        }
        bgfx::setViewRect(s.id, 0, 0, xfW, xfH);
        bgfx::setViewClear(s.id, BGFX_CLEAR_NONE);
        bgfx::setViewMode(s.id, bgfx::ViewMode::Sequential);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(s.id, nullptr, ortho);
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float c[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 6; ++i) {
            v[i] = render::Vertex{};
            v[i].x = c[i][0];
            v[i].y = c[i][1];
            v[i].u = c[i][0];
            v[i].v = flipV ? 1.0f - c[i][1] : c[i][1];
            v[i].color = 0xFFFFFFFFu;
        }
        const float col[4] = {1.0f, 1.0f, 1.0f, a};
        bgfx::setUniform(u_blitColor, col);
        bgfx::setTexture(0, s_blitTex, bgfx::getTexture(xfNew),
                         BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        bgfx::setVertexBuffer(0, &tvb);
        const uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ALPHA;
        bgfx::setState(state);
        AOM_DBG_DRAW(s.id, state, 6);
        bgfx::submit(s.id, blitProgram);
    }

    void softTerms(float proj4[4], float ndc[2]) const {
        proj4[0] = proj[10];
        proj4[1] = proj[11];
        proj4[2] = proj[14];
        proj4[3] = proj[15];
        const bool hom = bgfx::getCaps()->homogeneousDepth;
        ndc[0] = hom ? 2.0f : 1.0f;
        ndc[1] = hom ? -1.0f : 0.0f;
    }

    // ---- PC enhancement: particle resolution ----
    // particle_resolution = half: the particle cards a run of draws puts on the display go into a buffer of
    // half its width and height, laid over the display when the run ends, before anything else draws there
    // or reads it. Every card blend is d' = s Fs + d Fd, one Fd for all four channels, so a run leaves
    // d T + K: the buffer's K (RGBA16F) starts at 0 and T (R16F) at 1, and each card blends into both
    // (fs_ptclhalf). The cards test the scene's depth reduced to the buffer (nearest of 2 x 2); the
    // composite (fs_ptclcomp), drawn in the display's own frame buffer over the screen rectangle the run's cards
    // cover, takes at an edge the buffer texel nearest the display pixel's depth. A layer in a fog order
    // crossfade (GsMeshBackend::xfadeMix) draws each order it shows into a buffer of its own; they are mixed by
    // the orders' shares at the buffers' size (fs_ptclmix) and laid over the display once.
    // Empty or full: nothing below runs.
    bool particleHalf = false;
    static constexpr uint8_t kPtclPalK = 14, kPtclPalT = 15;
    static constexpr float kPtclSameSurface = 0.1f;  // relative view-depth difference taken as one surface
    static constexpr int kPtclSlots = 5;             // the orders a crossfade shows at most
    static constexpr int kPtclBufs = 7;              // buffers: one an order, or with AOM_PTCL_BLOCKS one a block
    static constexpr bgfx::ViewId kPtclDrop = kNoView - 1;
    static constexpr float kPtclMargin = 4.0f;  // display pixels the upsample reaches past a card
    static constexpr int kPtclCardRects = 32;
    enum PtclLayer : uint8_t { kPtclLayerOff, kPtclLayerOn, kPtclLayerBroken };
    // Measurement switches, environment only: AOM_PTCL_LAYER=0 a crossfading layer's orders composited one by one
    // over copies as with full, AOM_PTCL_RECT=0 the composite over the whole display, AOM_PTCL_FETCH=0 no
    // framebuffer fetch in the composite, AOM_PTCL_NOZ=0 the depth reduced again after a path-1 display draw that
    // writes no Z, AOM_PTCL_NOZ_DRAWS=0 the same after a model surface, screen pass, smooth haze plane or path-1 draw
    // that may write Z but whose passes do not, AOM_PTCL_KEEP=0 every path-1 display draw ends the open run.
    static bool ptclEnvOff(const char* name) {
        const char* v = std::getenv(name);
        return v && std::strcmp(v, "0") == 0;
    }
    static bool ptclNoZ() {
        static const bool off = ptclEnvOff("AOM_PTCL_NOZ");
        return !off;
    }
    static bool ptclNoZDraws() {
        static const bool off = ptclEnvOff("AOM_PTCL_NOZ_DRAWS");
        return !off;
    }
    // AOM_PTCL_CARD_LEAN=0: every half-size card with fs_ptclhalf. fs_ptclhalf_lean is made either way, so the
    // programs made after it keep their handles (bgfx sorts a view that is not sequential by program).
    static bool ptclCardLean() {
        static const bool off = ptclEnvOff("AOM_PTCL_CARD_LEAN");
        return !off;
    }
    // AOM_PTCL_COMP_LEAN=0: every composite pass with fs_ptclcomp's whole code. The one-mode programs
    // (fs_ptclcomp_fetch, _t, _k) are made either way (the handles stay the same).
    static bool ptclCompLean() {
        static const bool off = ptclEnvOff("AOM_PTCL_COMP_LEAN");
        return !off;
    }
    // A path-1 draw onto the display that writes no Z and reaches none of the pixels the open run's composite may
    // change (`all`: its rectangle in a w x h target) gives the same picture before or after the run's cards drawn
    // so far, so the run stays open across it and the cards after it join the same composite. A crossfading
    // layer's run does not: the earlier orders' replays draw it again.
    bool ptclKeepRun = false;
    bool particleKeepsRun(const float all[4], float w, float h) const {
        static const bool off = ptclEnvOff("AOM_PTCL_KEEP");
        if (off || !particleHalf || !ptcl.open || ptcl.layer == kPtclLayerOn || w != dispW || h != dispH || zAheadAny())
            return false;
        for (int i = 0; i < ptcl.cardCount; ++i) {
            const float* r = ptcl.cards[i];
            if (all[0] < std::ceil(r[2] + kPtclMargin) && std::floor(r[0] - kPtclMargin) < all[2] &&
                all[1] < std::ceil(r[3] + kPtclMargin) && std::floor(r[1] - kPtclMargin) < all[3])
                return false;
        }
        return true;
    }
    struct PtclFb {
        bgfx::FrameBufferHandle fb = BGFX_INVALID_HANDLE;
        // With ptcl.earlyZ the frame buffer shares the reduced depth's D32F and owns none of its attachments: K and T.
        bgfx::TextureHandle k = BGFX_INVALID_HANDLE, t = BGFX_INVALID_HANDLE;
    };
    struct ParticleBuffer {
        bool checked = false, supported = false;
        bool fetch = false;  // the composite reads the display's colour and depth in place (OpenGL ES)
        // The reduced depth is also a depth attachment of the particle buffers (D32F, 1e-6 farther), so a Z-tested
        // card's fragments behind the scene are rejected before its shader runs; the shader's own test still decides.
        // AOM_PTCL_EARLY_Z=0: off. fs_ptcldepth_z is made either way.
        bool earlyZ = false;
        bgfx::ProgramHandle depthZ = BGFX_INVALID_HANDLE;
        uint16_t w = 0, h = 0;
        PtclFb slot[kPtclBufs];  // K + T of each order (or block) a crossfading layer shows; slot 0 for any other run
        PtclFb mix;              // the slots mixed
        // The reduced depth, R32F, and without fetch the display's depth in its 2 x 2 texels per buffer texel.
        bgfx::FrameBufferHandle depthFb = BGFX_INVALID_HANDLE;
        bgfx::ProgramHandle card = BGFX_INVALID_HANDLE, depth = BGFX_INVALID_HANDLE, comp = BGFX_INVALID_HANDLE;
        bgfx::ProgramHandle compFetch = BGFX_INVALID_HANDLE, mixProg = BGFX_INVALID_HANDLE;
        bgfx::ProgramHandle cardLean = BGFX_INVALID_HANDLE;  // fs_ptclhalf_lean (render::createParticleHalfLeanProgram)
        bgfx::ProgramHandle compFetchLean = BGFX_INVALID_HANDLE;  // compFetch from fs_ptclcomp_fetch (mode 3 only)
        // fs_ptclcomp_t (mode 0) and fs_ptclcomp_k (modes 1, 2): the composite without fetch, one mode a program.
        bgfx::ProgramHandle compT = BGFX_INVALID_HANDLE, compK = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclZ = BGFX_INVALID_HANDLE, u_ptclSize = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclComp = BGFX_INVALID_HANDLE, u_ptclProj = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclNdc = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclMixA = BGFX_INVALID_HANDLE, u_ptclMixB = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle s_ptclK = BGFX_INVALID_HANDLE, s_ptclT = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle s_ptclLow = BGFX_INVALID_HANDLE, s_ptclFull = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle s_ptclZ = BGFX_INVALID_HANDLE, s_ptclDst = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle s_mix[2 * kPtclBufs] = {};
        bgfx::ProgramHandle blockProg = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclBlkSeq = BGFX_INVALID_HANDLE, u_ptclBlkShare = BGFX_INVALID_HANDLE;
        bgfx::UniformHandle u_ptclBlkUsed = BGFX_INVALID_HANDLE;
        bool open = false;  // a buffer's view takes cards
        bgfx::ViewId view = kNoView;
        bool revsub = false;        // a card of the run subtracts: K can be negative
        uint64_t depthGen = ~0ull;  // displayDepthGen the reduced depth was made at
        float vm[16] = {}, pm[16] = {};
        bool haveTransform = false;  // vm, pm hold the run's display transform
        float rect[4] = {};          // display pixels (x0, y0, x1, y1, top left origin) the run's cards cover
        // The cards' own rectangles (the last one taking in the rest when they outnumber it), for particleKeepsRun.
        float cards[kPtclCardRects][4] = {};
        int cardCount = 0;
        uint8_t layer = kPtclLayerOff;
        int at = 0;      // the order (or block) a crossfading layer draws now
        int blocks = 0;  // > 0: the layer's blocks each in a slot of its own (ptclBlocksBegin)
        bool used[kPtclBufs] = {};
        float share[kPtclSlots] = {};
    } ptcl;
    // Bumped by every view onto the display whose draws may write Z.
    uint64_t displayDepthGen = 0;
    uint32_t ptclBreaks = 0;       // crossfading layers a draw ended before their orders were mixed (AOM_SEG_TRACE)
    uint32_t ptclBlockLayers = 0;  // crossfading layers drawn once, in blocks (AOM_PTCL_BLOCKS; AOM_SEG_TRACE)

    bool particleBufferReady() {
        if (!ptcl.checked) {
            ptcl.checked = true;
            const bgfx::Caps* c = bgfx::getCaps();
            const uint16_t rt = BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER;
            ptcl.supported =
                (bgfx::getRendererType() != bgfx::RendererType::Noop || noopActive()) && bgfx::isValid(blitProgram) &&
                c->limits.maxFBAttachments >= 2 && (c->formats[bgfx::TextureFormat::RGBA16F] & rt) &&
                (c->formats[bgfx::TextureFormat::R16F] & rt) && (c->formats[bgfx::TextureFormat::R32F] & rt);
            if (ptcl.supported) {
                ptcl.card = ::render::createParticleHalfProgram();
                ptcl.cardLean = ::render::createParticleHalfLeanProgram();
                ptcl.depth = ::render::createParticleDepthProgram();
                ptcl.depthZ = ::render::createParticleDepthProgram(true);
                ptcl.comp = ::render::createParticleCompositeProgram();
                ptcl.compT = ::render::createParticleCompositeModeProgram(false);
                ptcl.compK = ::render::createParticleCompositeModeProgram(true);
                ptcl.mixProg = ::render::createParticleMixProgram();
                if (!ptclEnvOff("AOM_PTCL_FETCH")) {
                    ptcl.compFetch = ::render::createParticleCompositeFetchProgram();
                    ptcl.compFetchLean = ::render::createParticleCompositeFetchProgram(true);
                }
                ptcl.fetch = bgfx::isValid(ptcl.compFetch);
                ptcl.u_ptclZ = bgfx::createUniform("u_ptclZ", bgfx::UniformType::Vec4);
                ptcl.u_ptclSize = bgfx::createUniform("u_ptclSize", bgfx::UniformType::Vec4);
                ptcl.u_ptclComp = bgfx::createUniform("u_ptclComp", bgfx::UniformType::Vec4);
                ptcl.u_ptclProj = bgfx::createUniform("u_ptclProj", bgfx::UniformType::Vec4);
                ptcl.u_ptclNdc = bgfx::createUniform("u_ptclNdc", bgfx::UniformType::Vec4);
                ptcl.u_ptclMixA = bgfx::createUniform("u_ptclMixA", bgfx::UniformType::Vec4);
                ptcl.u_ptclMixB = bgfx::createUniform("u_ptclMixB", bgfx::UniformType::Vec4);
                ptcl.s_ptclK = bgfx::createUniform("s_ptclK", bgfx::UniformType::Sampler);
                ptcl.s_ptclT = bgfx::createUniform("s_ptclT", bgfx::UniformType::Sampler);
                ptcl.s_ptclLow = bgfx::createUniform("s_ptclLow", bgfx::UniformType::Sampler);
                ptcl.s_ptclFull = bgfx::createUniform("s_ptclFull", bgfx::UniformType::Sampler);
                ptcl.s_ptclZ = bgfx::createUniform("s_ptclZ", bgfx::UniformType::Sampler);
                ptcl.s_ptclDst = bgfx::createUniform("s_ptclDst", bgfx::UniformType::Sampler);
                for (int i = 0; i < (ptclBlocksWanted() ? kPtclBufs : kPtclSlots); ++i) {
                    const std::string n = std::to_string(i);
                    ptcl.s_mix[2 * i] = bgfx::createUniform(("s_ptclK" + n).c_str(), bgfx::UniformType::Sampler);
                    ptcl.s_mix[2 * i + 1] = bgfx::createUniform(("s_ptclT" + n).c_str(), bgfx::UniformType::Sampler);
                }
                if (ptclBlocksWanted() && c->limits.maxTextureSamplers >= 2 * kPtclBufs) {
                    ptcl.blockProg = ::render::createParticleBlockProgram();
                    ptcl.u_ptclBlkSeq =
                        bgfx::createUniform("u_ptclBlkSeq", bgfx::UniformType::Vec4, kPtclBufs * kPtclSlots);
                    ptcl.u_ptclBlkShare = bgfx::createUniform("u_ptclBlkShare", bgfx::UniformType::Vec4, 2);
                    ptcl.u_ptclBlkUsed = bgfx::createUniform("u_ptclBlkUsed", bgfx::UniformType::Vec4, 2);
                }
                bgfx::setPaletteColor(kPtclPalK, 0.0f, 0.0f, 0.0f, 0.0f);
                bgfx::setPaletteColor(kPtclPalT, 1.0f, 1.0f, 1.0f, 1.0f);
                ptcl.supported = bgfx::isValid(ptcl.card) && bgfx::isValid(ptcl.depth) && bgfx::isValid(ptcl.comp) &&
                                 bgfx::isValid(ptcl.mixProg) &&
                                 (ptcl.fetch || (c->formats[bgfx::TextureFormat::RGBA32F] & rt));
                ptcl.earlyZ = !ptclEnvOff("AOM_PTCL_EARLY_Z") && bgfx::isValid(ptcl.depthZ) &&
                              (c->formats[bgfx::TextureFormat::D32F] & rt) != 0;
            }
            SDL_Log("[particle-res] reduced particle buffer %s%s%s%s",
                    ptcl.supported ? "available" : "not available here",
                    ptcl.supported && ptcl.fetch ? ", composite with framebuffer fetch" : "",
                    ptcl.supported && bgfx::isValid(ptcl.blockProg) ? ", crossfading layers drawn once" : "",
                    ptcl.supported && bgfx::isValid(ptcl.cardLean) && ptclCardLean() ? ", lean cards" : "");
        }
        if (!ptcl.supported || !bgfx::isValid(dispFb) || !bgfx::isValid(displayDepth()) || dispW < 2 || dispH < 2)
            return false;
        const uint16_t w = static_cast<uint16_t>((dispW + 1) / 2), h = static_cast<uint16_t>((dispH + 1) / 2);
        if (ptcl.w != w || ptcl.h != h || !bgfx::isValid(ptcl.depthFb)) {
            for (int i = 0; i <= kPtclBufs; ++i) {
                PtclFb& s = i < kPtclBufs ? ptcl.slot[i] : ptcl.mix;
                if (bgfx::isValid(s.fb)) {
                    bgfx::destroy(s.fb);
                    s.fb = BGFX_INVALID_HANDLE;
                }
                for (bgfx::TextureHandle* t : {&s.k, &s.t})
                    if (bgfx::isValid(*t)) {
                        bgfx::destroy(*t);
                        *t = BGFX_INVALID_HANDLE;
                    }
            }
            if (bgfx::isValid(ptcl.depthFb))
                bgfx::destroy(ptcl.depthFb);
            const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
            // With earlyZ the reduced depth is also a D32F attachment, the last, which the particle buffers share.
            bgfx::TextureHandle dt[3] = {
                bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::R32F, flags),
                BGFX_INVALID_HANDLE,
                BGFX_INVALID_HANDLE,
            };
            uint8_t n = 1;
            if (!ptcl.fetch)
                dt[n++] = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA32F, flags);
            if (ptcl.earlyZ)
                dt[n++] = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT);
            ptcl.depthFb = bgfx::createFrameBuffer(n, dt, true);
            ptcl.w = w;
            ptcl.h = h;
            ptcl.depthGen = ~0ull;
        }
        return true;
    }
    // K + T of a buffer, made when first drawn; with earlyZ a slot's also has the reduced depth's D32F.
    bgfx::FrameBufferHandle ptclFb(PtclFb& s) const {
        if (!bgfx::isValid(s.fb) && ptcl.earlyZ && &s != &ptcl.mix) {
            const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
            s.k = bgfx::createTexture2D(ptcl.w, ptcl.h, false, 1, bgfx::TextureFormat::RGBA16F, flags);
            s.t = bgfx::createTexture2D(ptcl.w, ptcl.h, false, 1, bgfx::TextureFormat::R16F, flags);
            const bgfx::TextureHandle kt[3] = {s.k, s.t, bgfx::getTexture(ptcl.depthFb, ptcl.fetch ? 1 : 2)};
            s.fb = bgfx::createFrameBuffer(3, kt, false);
        }
        if (!bgfx::isValid(s.fb)) {
            const uint64_t flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
            const bgfx::TextureHandle kt[2] = {
                bgfx::createTexture2D(ptcl.w, ptcl.h, false, 1, bgfx::TextureFormat::RGBA16F, flags),
                bgfx::createTexture2D(ptcl.w, ptcl.h, false, 1, bgfx::TextureFormat::R16F, flags),
            };
            s.fb = bgfx::createFrameBuffer(2, kt, true);
        }
        return s.fb;
    }

    // A whole-target quad in the current ortho view (as xfadeComposite's).
    static bool ptclQuad() {
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return false;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float c[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 6; ++i) {
            v[i] = render::Vertex{};
            v[i].x = c[i][0];
            v[i].y = c[i][1];
            v[i].u = c[i][0];
            v[i].v = flipV ? 1.0f - c[i][1] : c[i][1];
            v[i].color = 0xFFFFFFFFu;
        }
        bgfx::setVertexBuffer(0, &tvb);
        return true;
    }
    void ptclOrthoView(bgfx::ViewId v, bgfx::FrameBufferHandle fb, uint16_t w, uint16_t h) {
        bgfx::setViewFrameBuffer(v, fb);
        bgfx::setViewRect(v, 0, 0, w, h);
        bgfx::setViewClear(v, BGFX_CLEAR_NONE);
        bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(v, nullptr, ortho);
    }
    bgfx::ViewId ptclSeg(uint8_t kind, uint32_t px) {
        const bgfx::ViewId v = segView(segs.size());
        if (v == kNoView) {
            ++viewsExhausted;
            return kNoView;
        }
        Seg s{};
        s.id = v;
        s.target = kCopyTarget;
        s.kind = kind;
        s.px = px;
        segs.push_back(s);
        cur = segs.size() - 1;
        return v;
    }
    // The run's rectangle scaled by `s` and widened by `m`, clamped to [0, w] x [0, h]: x, y, width, height.
    void ptclScissor(float s, float m, uint16_t w, uint16_t h, uint16_t out[4]) const {
        out[0] = out[1] = out[2] = out[3] = 0;
        if (ptcl.rect[2] < ptcl.rect[0] || ptcl.rect[3] < ptcl.rect[1])
            return;
        const float fw = w, fh = h;
        const float x0 = std::clamp(std::floor(ptcl.rect[0] * s - m), 0.0f, fw);
        const float y0 = std::clamp(std::floor(ptcl.rect[1] * s - m), 0.0f, fh);
        const float x1 = std::clamp(std::ceil(ptcl.rect[2] * s + m), x0, fw);
        const float y1 = std::clamp(std::ceil(ptcl.rect[3] * s + m), y0, fh);
        out[0] = static_cast<uint16_t>(x0);
        out[1] = static_cast<uint16_t>(y0);
        out[2] = static_cast<uint16_t>(x1 - x0);
        out[3] = static_cast<uint16_t>(y1 - y0);
    }

    // The display pixels a card's `n` vertices (positions `stride` bytes apart) cover through the run's transform,
    // added to the run's rectangle; false when the card is wholly outside the view and draws nothing. A triangle
    // with a vertex behind the eye is bounded by its part in front of the near plane, where the GPU clips it.
    std::vector<float> ptclClip;  // the card's clip-space vertices (storage kept between calls)
    bool ptclCardRect(const float* pos, size_t stride, uint32_t n) {
        float vp[16];
        bx::mtxMul(vp, ptcl.vm, ptcl.pm);
        uint32_t all = 0x1F;
        bool behind = false;
        float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
        ptclClip.resize(static_cast<size_t>(n) * 4);
        for (uint32_t i = 0; i < n; ++i) {
            const float* p = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(pos) + i * stride);
            float* c = &ptclClip[static_cast<size_t>(i) * 4];
            for (int j = 0; j < 4; ++j)
                c[j] = p[0] * vp[j] + p[1] * vp[4 + j] + p[2] * vp[8 + j] + vp[12 + j];
            uint32_t out = 0;
            if (c[0] < -c[3])
                out |= 1;
            if (c[0] > c[3])
                out |= 2;
            if (c[1] < -c[3])
                out |= 4;
            if (c[1] > c[3])
                out |= 8;
            if (c[3] <= 1e-6f)
                out |= 16;
            all &= out;
        }
        static const bool rectsOff = ptclEnvOff("AOM_PTCL_RECT");
        if (!rectsOff && (n == 0 || all != 0))
            return false;
        auto add = [&](const float* c) {
            if (c[3] <= 1e-6f) {
                behind = true;
                return;
            }
            const float sx = (c[0] / c[3] * 0.5f + 0.5f) * dispW, sy = (0.5f - c[1] / c[3] * 0.5f) * dispH;
            x0 = std::min(x0, sx);
            y0 = std::min(y0, sy);
            x1 = std::max(x1, sx);
            y1 = std::max(y1, sy);
        };
        // Signed distance to the near plane (z = -w with OpenGL's depth range, else z = 0), a little behind it so a
        // sliver the GPU still draws there stays inside.
        const bool hom = bgfx::getCaps()->homogeneousDepth;
        auto nearDist = [hom](const float* c) {
            return (hom ? c[2] + c[3] : c[2]) + 1.0e-4f * (std::fabs(c[2]) + std::fabs(c[3]));
        };
        for (uint32_t t = 0; t < n && !behind;) {
            const uint32_t k = n - t >= 3 ? 3 : n - t;
            const float* v[3] = {};
            bool front = true;
            for (uint32_t i = 0; i < k; ++i) {
                v[i] = &ptclClip[static_cast<size_t>(t + i) * 4];
                front = front && v[i][3] > 1e-6f;
            }
            if (front || k < 3) {
                for (uint32_t i = 0; i < k; ++i)
                    add(v[i]);
            } else {
                for (int i = 0; i < 3; ++i) {
                    const float *a = v[i], *b = v[(i + 1) % 3];
                    const float da = nearDist(a), db = nearDist(b);
                    if (da >= 0.0f)
                        add(a);
                    if ((da < 0.0f) != (db < 0.0f)) {
                        const float s = da / (da - db);
                        float q[4];
                        for (int j = 0; j < 4; ++j)
                            q[j] = a[j] + (b[j] - a[j]) * s;
                        add(q);
                    }
                }
            }
            t += k;
        }
        if (behind || rectsOff) {
            x0 = y0 = 0.0f;
            x1 = dispW;
            y1 = dispH;
        }
        if (x1 < x0 || y1 < y0)
            return true;  // every triangle lies behind the near plane: nothing is drawn
        ptcl.rect[0] = std::min(ptcl.rect[0], x0);
        ptcl.rect[1] = std::min(ptcl.rect[1], y0);
        ptcl.rect[2] = std::max(ptcl.rect[2], x1);
        ptcl.rect[3] = std::max(ptcl.rect[3], y1);
        const float r[4] = {x0, y0, x1, y1};
        if (ptcl.cardCount < kPtclCardRects) {
            std::memcpy(ptcl.cards[ptcl.cardCount++], r, sizeof(r));
        } else {
            float* last = ptcl.cards[kPtclCardRects - 1];
            last[0] = std::min(last[0], x0);
            last[1] = std::min(last[1], y0);
            last[2] = std::max(last[2], x1);
            last[3] = std::max(last[3], y1);
        }
        return true;
    }
    void ptclRectReset() {
        ptcl.rect[0] = ptcl.rect[1] = 1e30f;
        ptcl.rect[2] = ptcl.rect[3] = -1e30f;
        ptcl.cardCount = 0;
    }

    // The view a particle card drawn through the context-1 registers goes to under particle_resolution =
    // half; kNoView: the card is drawn as it is; kPtclDrop: it is outside the view and not drawn at all.
    // `depth`: the reduced depth it reads (stage 1). `revsub`: its blend subtracts. `pos`: its vertices' positions,
    // `stride` bytes apart.
    bgfx::ViewId particleView(bgfx::TextureHandle& depth, bool revsub, const float* pos, size_t stride, uint32_t n) {
        depth = BGFX_INVALID_HANDLE;
        if (!particleHalf || !replaying || segs.empty() || !isDisplay(reg[R_FRAME_1]))
            return kNoView;
        if (ptcl.open) {
            if (!ptclCardRect(pos, stride, n))
                return kPtclDrop;
            ++displayClock;
        } else {
            if (!particleBufferReady() || !enhanceRoom(4))
                return kNoView;
            if (ptcl.layer != kPtclLayerOn || !ptcl.haveTransform) {
                // The display's own view first, as a card drawn there takes it (its depth taken back from a region).
                if (modelView(nullptr, nullptr, true) == kNoView || segs[cur].target != -1)
                    return kNoView;
                // View 0 (segment 0) has the camera runtime.h gives it; the others the transform viewFor gave them.
                std::memcpy(ptcl.vm, cur == 0 ? view : segs[cur].vmat, sizeof(ptcl.vm));
                std::memcpy(ptcl.pm, cur == 0 ? proj : segs[cur].pmat, sizeof(ptcl.pm));
                ptcl.haveTransform = true;
                if (ptcl.layer != kPtclLayerOn) {
                    ptclRectReset();
                    ptcl.revsub = false;
                }
            }
            if (!ptclCardRect(pos, stride, n))
                return kPtclDrop;
            EnhanceScope scope(*this);
            if (ptcl.depthGen != displayDepthGen) {
                const bgfx::ViewId dv = ptclSeg(aom::dbg::kVkPtclDepth, static_cast<uint32_t>(ptcl.w) * ptcl.h);
                if (dv == kNoView)
                    return kNoView;
                ptclOrthoView(dv, ptcl.depthFb, ptcl.w, ptcl.h);
                bgfx::setViewClear(dv, ptcl.earlyZ ? BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH : BGFX_CLEAR_COLOR, 0);
                if (ptclQuad()) {
                    const float tap[4] = {0.5f / dispW, 0.5f / dispH, 0.0f, 0.0f};
                    bgfx::setUniform(ptcl.u_ptclSize, tap);
                    bgfx::setTexture(0, s_blitTex, displayDepth(),
                                     BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
                    const uint64_t st = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                                        (ptcl.earlyZ ? BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_ALWAYS : 0);
                    bgfx::setState(st);
                    AOM_DBG_DRAW(dv, st, 6);
                    bgfx::submit(dv, ptcl.earlyZ ? ptcl.depthZ : ptcl.depth);
                }
                ptcl.depthGen = displayDepthGen;
            }
            const int slot = ptcl.layer == kPtclLayerOn ? ptcl.at : 0;
            const bgfx::ViewId pv = ptclSeg(aom::dbg::kVkPtcl, static_cast<uint32_t>(ptcl.w) * ptcl.h);
            if (pv == kNoView)
                return kNoView;
            bgfx::setViewFrameBuffer(pv, ptclFb(ptcl.slot[slot]));
            bgfx::setViewRect(pv, 0, 0, ptcl.w, ptcl.h);
            if (ptcl.layer == kPtclLayerOn && ptcl.used[slot])
                bgfx::setViewClear(pv, BGFX_CLEAR_NONE);  // a block drawn on after its view was closed
            else
                bgfx::setViewClear(pv, BGFX_CLEAR_COLOR, 1.0f, 0, kPtclPalK, kPtclPalT);
            bgfx::setViewMode(pv, bgfx::ViewMode::Sequential);
            bgfx::setViewTransform(pv, ptcl.vm, ptcl.pm);
            ++displayClock;
            ptcl.open = true;
            ptcl.view = pv;
            if (ptcl.layer == kPtclLayerOn)
                ptcl.used[slot] = true;
        }
        ptcl.revsub = ptcl.revsub || revsub;
        depth = bgfx::getTexture(ptcl.depthFb, 0);
        return ptcl.view;
    }
    // The hardware depth test of a card drawn into particleView's view (ParticleBuffer::earlyZ).
    uint64_t particleCardDepthTest(bool zTest) const { return ptcl.earlyZ && zTest ? BGFX_STATE_DEPTH_TEST_LEQUAL : 0; }
    // u_ptclZ of the card about to be submitted to particleView's view.
    void particleCard(bool zTest) const {
        const float z[4] = {zTest ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(ptcl.u_ptclZ, z);
    }

    // The open run laid over the display. In a crossfading layer, which another draw onto the display ends before its
    // orders are mixed: the crossfade's copies take over, or the orders mixed so far are shown.
    void particleFlush() {
        if (ptcl.layer == kPtclLayerOn) {
            bool pending = ptcl.open;
            for (int i = 0; i <= ptcl.at; ++i)
                pending = pending || ptcl.used[i];
            if (!pending)
                return;
            ptcl.open = false;
            ++ptclBreaks;
            if (ptcl.at == 0 || ptcl.blocks > 0) {
                // A draw in the current order reaches the display: it still holds the picture before the span, so the
                // crossfade's copies take over from here (GsMeshBackend::xfadeMix then runs as with full). The current
                // order so far is slot 0, or with blocks blocks 0..at in turn.
                ptcl.layer = kPtclLayerOff;
                ptcl.haveTransform = false;
                bool copied;
                {
                    EnhanceScope scope(*this);
                    copied = xfadeCopy(xfBefore);
                }
                if (ptcl.blocks > 0) {
                    int8_t seq[kPtclSlots][kPtclBufs];
                    std::memset(seq, -1, sizeof(seq));
                    for (int b = 0; b <= ptcl.at; ++b)
                        seq[0][b] = static_cast<int8_t>(b);
                    const float one = 1.0f;
                    ptcl.blocks = ptcl.at + 1;
                    ptclBlockMix(seq, &one, 1);
                    ptcl.blocks = 0;
                } else if (ptcl.used[0]) {
                    ptclComposite(ptcl.slot[0].fb);
                }
                if (!copied)
                    ptcl.layer = kPtclLayerBroken;
                return;
            }
            // In an earlier order's replay: the orders mixed so far are shown, as when a replay stops short.
            ptcl.layer = kPtclLayerBroken;
            ptclLayerMix(ptcl.at - 1);
            return;
        }
        if (!ptcl.open)
            return;
        ptcl.open = false;
        ptclComposite(ptcl.slot[0].fb);
    }

    // A fading fog layer on the display (GsMeshBackend::xfadeMix) starts: its cards in the current order go to
    // slot 0, each earlier order's to a slot of its own (ptclLayerNext), and ptclLayerEnd mixes and lays them
    // over the display once.
    bool ptclLayerBegin() {
        particleFlush();
        if (!particleHalf || !particleBufferReady() || !enhanceRoom(4 + kPtclSlots))
            return false;
        ptcl.layer = kPtclLayerOn;
        ptcl.at = 0;
        ptcl.blocks = 0;
        ptcl.haveTransform = false;
        ptcl.revsub = false;
        ptclRectReset();
        for (int i = 0; i < kPtclBufs; ++i)
            ptcl.used[i] = false;
        for (int i = 0; i < kPtclSlots; ++i)
            ptcl.share[i] = i == 0 ? 1.0f : 0.0f;
        return true;
    }
    bool ptclLayerActive() const { return ptcl.layer != kPtclLayerOff; }
    bool ptclLayerBroken() const { return ptcl.layer == kPtclLayerBroken; }
    // The next order's cards go to a slot of their own; false when there is none or no room for its views.
    bool ptclLayerNext() {
        if (ptcl.layer != kPtclLayerOn || ptcl.at + 1 >= kPtclSlots || !enhanceRoom(3))
            return false;
        ptcl.open = false;
        ++ptcl.at;
        ptcl.used[ptcl.at] = false;
        return true;
    }
    // The order just drawn mixed in as xfadeComposite(a) would: the picture so far at a, it at 1 - a.
    void ptclLayerShare(float a) {
        for (int i = 0; i < ptcl.at; ++i)
            ptcl.share[i] *= a;
        ptcl.share[ptcl.at] = 1.0f - a;
    }
    void ptclLayerEnd() {
        const bool on = ptcl.layer == kPtclLayerOn;
        ptcl.layer = kPtclLayerOff;
        ptcl.haveTransform = false;
        ptcl.blocks = 0;
        if (!on)
            return;  // broken: an open run of the cards after the break is flushed as any other
        ptcl.open = false;
        ptclLayerMix(ptcl.at);
    }
    // Slots 0..last mixed by their shares and laid over the display.
    void ptclLayerMix(int last) {
        int list[kPtclSlots], n = 0;
        float none = 0.0f;
        for (int i = 0; i <= last; ++i) {
            if (ptcl.share[i] <= 0.0f)
                continue;
            if (ptcl.used[i])
                list[n++] = i;
            else
                none += ptcl.share[i];
        }
        if (n == 0)
            return;
        if (n == 1 && none == 0.0f) {
            ptclComposite(ptcl.slot[list[0]].fb);
            return;
        }
        EnhanceScope scope(*this);
        const bgfx::ViewId v = ptclSeg(aom::dbg::kVkPtclMix, static_cast<uint32_t>(ptcl.w) * ptcl.h);
        if (v == kNoView || !ptclQuad())
            return;
        ptclOrthoView(v, ptclFb(ptcl.mix), ptcl.w, ptcl.h);
        bgfx::setViewClear(v, BGFX_CLEAR_COLOR, 1.0f, 0, kPtclPalK, kPtclPalT);
        float sh[8] = {};
        const uint32_t pt = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        for (int i = 0; i < kPtclSlots; ++i) {
            const bgfx::FrameBufferHandle fb = ptcl.slot[list[i < n ? i : 0]].fb;
            sh[i] = i < n ? ptcl.share[list[i]] : 0.0f;
            bgfx::setTexture(static_cast<uint8_t>(2 * i), ptcl.s_mix[2 * i], bgfx::getTexture(fb, 0), pt);
            bgfx::setTexture(static_cast<uint8_t>(2 * i + 1), ptcl.s_mix[2 * i + 1], bgfx::getTexture(fb, 1), pt);
        }
        sh[5] = none;
        bgfx::setUniform(ptcl.u_ptclMixA, sh);
        const float b[4] = {sh[4], sh[5], 0.0f, 0.0f};
        bgfx::setUniform(ptcl.u_ptclMixB, b);
        uint16_t sc[4];
        ptclScissor(0.5f, 0.5f * kPtclMargin + 1.0f, ptcl.w, ptcl.h, sc);
        bgfx::setScissor(sc[0], sc[1], sc[2], sc[3]);
        const uint64_t st = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        bgfx::setState(st);
        AOM_DBG_DRAW(v, st, 6);
        bgfx::submit(v, ptcl.mixProg);
        ptclComposite(ptcl.mix.fb);
    }

    // Blocks (unless AOM_PTCL_BLOCKS=0):
    // a fading layer is drawn once instead of once an order. GsMeshBackend::xfBlocksPlan splits its
    // geodisps into blocks that every order shown draws together, in the same order; each block's cards go to a slot
    // of their own (ptclBlockAt), and fs_ptclblock composes each order from the blocks and mixes the orders by their
    // shares. An order's picture is affine in the picture before it, so this is the replays' picture.
    static bool ptclBlocksWanted() {
        static const bool on = [] {
            const char* v = std::getenv("AOM_PTCL_BLOCKS");
            return !(v && std::strcmp(v, "0") == 0);
        }();
        return on;
    }
    // After ptclLayerBegin: the layer's `n` blocks take slots 0..n-1.
    bool ptclBlocksBegin(int n) {
        if (ptcl.layer != kPtclLayerOn || !bgfx::isValid(ptcl.blockProg) || n < 2 || n > kPtclBufs ||
            !enhanceRoom(static_cast<size_t>(n) + 4))
            return false;
        ptcl.blocks = n;
        ptcl.at = 0;
        ++ptclBlockLayers;
        return true;
    }
    bool ptclBlocksOn() const { return ptcl.layer == kPtclLayerOn && ptcl.blocks > 0; }
    // The next card goes to block `b`.
    void ptclBlockAt(int b) {
        if (!ptclBlocksOn() || b == ptcl.at || b < 0 || b >= ptcl.blocks)
            return;
        ptcl.open = false;
        ptcl.at = b;
    }
    // The orders' pictures (seq[o]: the blocks in order o's order, -1 after the last) mixed by `share` and laid over
    // the display; the layer ends.
    void ptclBlocksEnd(const int8_t (*seq)[kPtclBufs], const float* share, int orders) {
        const bool on = ptclBlocksOn();
        ptcl.open = false;
        if (on)
            ptclBlockMix(seq, share, orders);
        ptcl.layer = kPtclLayerOff;
        ptcl.haveTransform = false;
        ptcl.blocks = 0;
    }
    void ptclBlockMix(const int8_t (*seq)[kPtclBufs], const float* share, int orders) {
        int used = 0, first = -1;
        for (int b = 0; b < ptcl.blocks; ++b)
            if (ptcl.used[b]) {
                ++used;
                if (first < 0)
                    first = b;
            }
        if (used == 0)
            return;
        if (used == 1 && orders == 1) {
            ptclComposite(ptcl.slot[first].fb);
            return;
        }
        EnhanceScope scope(*this);
        const bgfx::ViewId v = ptclSeg(aom::dbg::kVkPtclMix, static_cast<uint32_t>(ptcl.w) * ptcl.h);
        if (v == kNoView || !ptclQuad())
            return;
        ptclOrthoView(v, ptclFb(ptcl.mix), ptcl.w, ptcl.h);
        bgfx::setViewClear(v, BGFX_CLEAR_COLOR, 1.0f, 0, kPtclPalK, kPtclPalT);
        float sq[4 * kPtclBufs * kPtclSlots] = {};
        for (int o = 0; o < kPtclSlots; ++o)
            for (int i = 0; i < kPtclBufs; ++i)
                sq[4 * (kPtclBufs * o + i)] = o < orders ? static_cast<float>(seq[o][i]) : -1.0f;
        float sh[8] = {};
        for (int o = 0; o < orders && o < kPtclSlots; ++o)
            sh[o] = share[o];
        sh[5] = static_cast<float>(std::min(orders, kPtclSlots));
        float u[8] = {};
        const uint32_t pt = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        for (int b = 0; b < kPtclBufs; ++b) {
            const bool drawn = b < ptcl.blocks && ptcl.used[b];
            u[b] = drawn ? 1.0f : 0.0f;
            const bgfx::FrameBufferHandle fb = ptcl.slot[drawn ? b : first].fb;
            bgfx::setTexture(static_cast<uint8_t>(2 * b), ptcl.s_mix[2 * b], bgfx::getTexture(fb, 0), pt);
            bgfx::setTexture(static_cast<uint8_t>(2 * b + 1), ptcl.s_mix[2 * b + 1], bgfx::getTexture(fb, 1), pt);
        }
        bgfx::setUniform(ptcl.u_ptclBlkSeq, sq, kPtclBufs * kPtclSlots);
        bgfx::setUniform(ptcl.u_ptclBlkShare, sh, 2);
        bgfx::setUniform(ptcl.u_ptclBlkUsed, u, 2);
        uint16_t sc[4];
        ptclScissor(0.5f, 0.5f * kPtclMargin + 1.0f, ptcl.w, ptcl.h, sc);
        bgfx::setScissor(sc[0], sc[1], sc[2], sc[3]);
        const uint64_t st = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        bgfx::setState(st);
        AOM_DBG_DRAW(v, st, 6);
        bgfx::submit(v, ptcl.blockProg);
        ptclComposite(ptcl.mix.fb);
    }

    // Buffer `fb` laid over the display, in the display's frame buffer, inside the run's rectangle: with fetch
    // picture * T + K in one pass, else picture * T, then + K (and - K's negative part).
    void ptclComposite(bgfx::FrameBufferHandle fb) {
        uint16_t sc[4];
        ptclScissor(1.0f, kPtclMargin, dispW, dispH, sc);
        if (!bgfx::isValid(fb) || sc[2] == 0 || sc[3] == 0)
            return;
        EnhanceScope scope(*this);
        const bgfx::ViewId v = ptclSeg(aom::dbg::kVkPtclComp, static_cast<uint32_t>(sc[2]) * sc[3]);
        if (v == kNoView)
            return;
        ++displayClock;
        ptclOrthoView(v, dispFb, dispW, dispH);
        const float size[4] = {static_cast<float>(ptcl.w), static_cast<float>(ptcl.h), 1.0f / ptcl.w, 1.0f / ptcl.h};
        float proj4[4], ndc[2];
        softTerms(proj4, ndc);
        const float ndc4[4] = {ndc[0], ndc[1], 0.0f, 0.0f};
        const uint32_t pt = BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        const uint32_t lin = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;  // fs_ptclcomp filters K and T in one tap
        const bgfx::TextureHandle k = bgfx::getTexture(fb, 0);
        const uint64_t base = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        const uint64_t states[4] = {
            base | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_SRC_COLOR),
            base | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE),
            base | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE) |
                BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB),
            base,
        };
        const int first = ptcl.fetch ? 3 : 0, last = ptcl.fetch ? 3 : (ptcl.revsub ? 2 : 1);
        for (int mode = first; mode <= last; ++mode) {
            if (!ptclQuad())
                return;
            const float comp[4] = {static_cast<float>(mode), kPtclSameSurface, static_cast<float>(dispW),
                                   static_cast<float>(dispH)};
            bgfx::setUniform(ptcl.u_ptclSize, size);
            bgfx::setUniform(ptcl.u_ptclComp, comp);
            bgfx::setUniform(ptcl.u_ptclProj, proj4);
            bgfx::setUniform(ptcl.u_ptclNdc, ndc4);
            bgfx::setTexture(0, ptcl.s_ptclK, k, lin);
            bgfx::setTexture(1, ptcl.s_ptclT, bgfx::getTexture(fb, 1), lin);
            bgfx::setTexture(2, ptcl.s_ptclLow, bgfx::getTexture(ptcl.depthFb, 0), pt);
            // Stages 3-5 a mode does not read hold the buffer: the display's own textures are bound to this view.
            bgfx::setTexture(3, ptcl.s_ptclFull, ptcl.fetch ? k : bgfx::getTexture(ptcl.depthFb, 1), pt);
            bgfx::setTexture(4, ptcl.s_ptclZ, k, pt);
            bgfx::setTexture(5, ptcl.s_ptclDst, k, pt);
            bgfx::setScissor(sc[0], sc[1], sc[2], sc[3]);
            bgfx::setState(states[mode]);
            AOM_DBG_DRAW(v, states[mode], 6);
            const bgfx::ProgramHandle lean = !ptclCompLean() ? bgfx::ProgramHandle{bgfx::kInvalidHandle}
                                             : mode == 3     ? ptcl.compFetchLean
                                             : mode == 0     ? ptcl.compT
                                                             : ptcl.compK;
            bgfx::submit(v, bgfx::isValid(lean) ? lean : mode == 3 ? ptcl.compFetch : ptcl.comp);
        }
    }

    struct Tex {
        bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
        float w = 0, h = 0;    // PS2 pixels the texture spans
        float u0 = 0, us = 1;  // texture u of PS2 u / w: u0 + us * (u / w) (the display's 4:3 frame)
        // Made from memory, its first row on top (a GS upload, a font caption), where a render target's rows run
        // bottom up on an originBottomLeft renderer: never flipped in v.
        bool uploaded = false;
    };

    // TEX0 -> the region that was rendered at that address, if any.
    // `drawClock`: the writeClock of the target's last draw (the display: always current).
    Tex textureFor(uint64_t tex0, uint64_t* drawClock = nullptr, int* region = nullptr) const {
        Tex t;
        if (region)
            *region = -1;
        const uint32_t tbp = static_cast<uint32_t>(tex0 & gsp1::TEX0_TBP0_MASK);
        const uint32_t tbw = static_cast<uint32_t>((tex0 >> gsp1::TEX0_TBW_SHIFT) & gsp1::TEX0_TBW_MASK);
        if ((tbp & 31) != 0)
            return t;
        const uint32_t page = tbp >> 5;
        if (page == fbpOf(displayFrame) && tbw == fbwOf(displayFrame) && bgfx::isValid(dispTex)) {
            t.handle = dispTex;
            t.w = displayW();
            t.h = displayH();
            t.u0 = frame43X() / dispW;
            t.us = frame43W() / dispW;
            if (drawClock)
                *drawClock = UINT64_MAX;
            return t;
        }
        // blurPs2Res: a PSMCT24 read takes the region of the address drawn last, as the GS reads what
        // was written there last; bgDraw reads bgEnd's PSMCT32 copy at the blur's address as PSMCT24.
        const bool ps2Read = blurPs2Res && ((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK) == 1;
        int pick = -1;
        for (size_t i = 0; i < regions.size(); ++i) {
            const Region& r = regions[i];
            if (r.fbp != page || r.fbw != tbw || !r.written || (r.ps2Res && !ps2Read))
                continue;
            if (pick < 0 || r.drawClock > regions[static_cast<size_t>(pick)].drawClock)
                pick = static_cast<int>(i);
            if (!ps2Read)
                break;
        }
        if (pick >= 0) {
            const Region& r = regions[static_cast<size_t>(pick)];
            if (probe.on && holdTick && !tickReplay && replaying && r.savedTick != tickNo)
                const_cast<Region&>(r).readFirstTick = tickNo;
            twinColorFill(r);
            t.handle = r.color;
            t.w = r.w;
            t.h = r.h;
            if (r.mx) {
                t.u0 = static_cast<float>(r.mx) / r.pw;
                t.us = static_cast<float>(r.pw - 2 * r.mx) / r.pw;
            }
            if (drawClock)
                *drawClock = r.drawClock;
            if (region)
                *region = pick;
        }
        return t;
    }

    static void destroyMeshCopy(Region& r) {
        if (bgfx::isValid(r.meshFb))
            bgfx::destroy(r.meshFb);
        r.meshFb = BGFX_INVALID_HANDLE;
        r.meshClock = 0;
        if (bgfx::isValid(r.saveColor))
            bgfx::destroy(r.saveColor);
        if (bgfx::isValid(r.saveDepth))
            bgfx::destroy(r.saveDepth);
        r.saveColor = BGFX_INVALID_HANDLE;
        r.saveDepth = BGFX_INVALID_HANDLE;
        r.savedTick = ~0u;
    }
    // textureFor for a VU1 model, whose own texture coordinates span a region's w: a wide region
    // reads as a copy of its 4:3 centre, refreshed when the region has been drawn since.
    Tex meshTexture(uint64_t tex0) {
        particleFlush();
        int ri = -1;
        const Tex t = textureFor(tex0, nullptr, &ri);
        if (ri < 0 || regions[static_cast<size_t>(ri)].mx == 0 || !replaying || copyDraw == nullptr)
            return t;
        Region& r = regions[static_cast<size_t>(ri)];
        const uint16_t w = static_cast<uint16_t>(r.pw - 2 * r.mx);
        if (!bgfx::isValid(r.meshFb)) {
            r.meshFb = bgfx::createFrameBuffer(w, r.ph, bgfx::TextureFormat::RGBA8,
                                               BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            r.meshClock = 0;
        }
        if (r.meshClock != r.drawClock) {
            if (segView(segs.size()) == kNoView) {
                ++viewsExhausted;
                return Tex{};
            }
            Seg cs{};
            cs.id = segView(segs.size());
            cs.target = kCopyTarget;
            cs.kind = aom::dbg::kVkMeshCopy;
            cs.px = static_cast<uint32_t>(w) * r.ph;
            segs.push_back(cs);
            cur = segs.size() - 1;
            twinColorFill(r);
            drawCopy(cs.id, r.meshFb, w, r.ph, r.color, t.u0, t.u0 + t.us);
            r.meshClock = r.drawClock;
        }
        Tex n;
        n.handle = bgfx::getTexture(r.meshFb);
        n.w = t.w;
        n.h = t.h;
        return n;
    }

    // effects_scale: a draw into a region narrower than the display (the depth-of-field and glare
    // buffers' half-size copies) reads the display filtered down to the region's scale, from a copy
    // made in a view of its own and kept until the display is drawn again. Read directly, the
    // display held 2-3 times finer than its reader is sampled 5 host pixels apart and the far
    // scenery those passes blur shows its stair steps. A same-size reader at the host scale (the
    // camera blur with blur_ps2_res off) reads the display directly.
    bgfx::FrameBufferHandle dispSmallFb = BGFX_INVALID_HANDLE;
    uint16_t dispSmallW = 0, dispSmallH = 0;
    uint32_t dispSmallReplay = ~0u;
    uint64_t dispSmallClock = 0;
    size_t dispSmallSeg = 0;
    Tex displayForRegion(const Tex& t, int ri) {
        particleFlush();
        if (ri < 0 || t.handle.idx != dispTex.idx || !replaying || !bgfx::isValid(downscaleRgbaProgram))
            return t;
        const Region& r = regions[static_cast<size_t>(ri)];
        if (r.ps2Res)
            return displayAtPs2Res(t);
        if (effectsCap <= 0.0f || r.w >= displayW() || static_cast<float>(r.ph) / r.h >= dispH / displayH() * 0.99f)
            return t;
        const float kx = std::min(1.0f, static_cast<float>(r.pw - 2 * r.mx) / r.w / (frame43W() / displayW()));
        const float ky = std::min(1.0f, static_cast<float>(r.ph) / r.h / (dispH / displayH()));
        const uint16_t w = static_cast<uint16_t>(std::max(1L, std::lround(dispW * kx)));
        const uint16_t h = static_cast<uint16_t>(std::max(1L, std::lround(dispH * ky)));
        bool fresh = dispSmallReplay == replayNo && dispSmallClock == displayClock && dispSmallW == w &&
                     dispSmallH == h && bgfx::isValid(dispSmallFb);
        for (size_t i = dispSmallSeg + 1; fresh && i < segs.size(); ++i)
            fresh = segs[i].target != -1;
        if (!fresh) {
            if (!bgfx::isValid(dispSmallFb) || dispSmallW != w || dispSmallH != h) {
                if (bgfx::isValid(dispSmallFb))
                    bgfx::destroy(dispSmallFb);
                dispSmallFb = bgfx::createFrameBuffer(w, h, bgfx::TextureFormat::RGBA8,
                                                      BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
                dispSmallW = w;
                dispSmallH = h;
            }
            if (segView(segs.size()) == kNoView) {
                ++viewsExhausted;
                return t;
            }
            Seg cs{};
            cs.id = segView(segs.size());
            cs.target = kCopyTarget;
            cs.kind = aom::dbg::kVkFrameCopy;
            cs.px = static_cast<uint32_t>(w) * h;
            segs.push_back(cs);
            cur = segs.size() - 1;
            drawReducedCopy(cs.id, dispSmallFb, w, h, dispTex, dispW, dispH, 0.0f, 1.0f);
            dispSmallReplay = replayNo;
            dispSmallClock = displayClock;
            dispSmallSeg = cur;
        }
        Tex n = t;
        n.handle = bgfx::getTexture(dispSmallFb);
        return n;
    }

    // blur_ps2_res: a region held at the PS2's pixel count (the camera blur's work buffer) reads the
    // display filtered down to the PS2's own pixel count, so its bilinear copy averages what the GS's
    // does. Read directly, the full-scale display is sampled 4-10 host pixels apart and the copies of
    // a 256-square buffer (a colossus's stomp) show as blocks of aliased detail. Past a 4:1
    // reduction it goes through a copy at twice the PS2 count first.
    bgfx::FrameBufferHandle dispPs2Fb = BGFX_INVALID_HANDLE, dispPs2MidFb = BGFX_INVALID_HANDLE;
    uint16_t dispPs2W = 0, dispPs2H = 0, dispPs2MidW = 0, dispPs2MidH = 0;
    uint32_t dispPs2Replay = ~0u;
    uint64_t dispPs2Clock = 0;
    size_t dispPs2Seg = 0;
    Tex displayAtPs2Res(const Tex& t) {
        particleFlush();
        const uint16_t w = static_cast<uint16_t>(std::max(1L, std::lround(dispW * displayW() / frame43W())));
        const uint16_t h = static_cast<uint16_t>(displayH());
        if (w >= dispW && h >= dispH)
            return t;
        bool fresh = dispPs2Replay == replayNo && dispPs2Clock == displayClock && dispPs2W == w && dispPs2H == h &&
                     bgfx::isValid(dispPs2Fb);
        for (size_t i = dispPs2Seg + 1; fresh && i < segs.size(); ++i)
            fresh = segs[i].target != -1;
        if (!fresh) {
            const auto fit = [](bgfx::FrameBufferHandle& fb, uint16_t& fw, uint16_t& fh, uint16_t nw, uint16_t nh) {
                if (bgfx::isValid(fb) && fw == nw && fh == nh)
                    return;
                if (bgfx::isValid(fb))
                    bgfx::destroy(fb);
                fb = bgfx::createFrameBuffer(nw, nh, bgfx::TextureFormat::RGBA8,
                                             BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
                fw = nw;
                fh = nh;
            };
            const bool twoStep = dispW > 4 * w || dispH > 4 * h;
            if (segView(segs.size() + (twoStep ? 1 : 0)) == kNoView) {
                ++viewsExhausted;
                return t;
            }
            fit(dispPs2Fb, dispPs2W, dispPs2H, w, h);
            bgfx::TextureHandle src = dispTex;
            uint16_t sw = dispW, sh = dispH;
            const auto pass = [&](bgfx::FrameBufferHandle fb, uint16_t fw, uint16_t fh) {
                Seg cs{};
                cs.id = segView(segs.size());
                cs.target = kCopyTarget;
                cs.kind = aom::dbg::kVkFrameCopy;
                cs.px = static_cast<uint32_t>(fw) * fh;
                segs.push_back(cs);
                cur = segs.size() - 1;
                drawReducedCopy(cs.id, fb, fw, fh, src, sw, sh, 0.0f, 1.0f);
                src = bgfx::getTexture(fb);
                sw = fw;
                sh = fh;
            };
            if (twoStep) {
                fit(dispPs2MidFb, dispPs2MidW, dispPs2MidH, std::min<uint16_t>(dispW, static_cast<uint16_t>(2 * w)),
                    std::min<uint16_t>(dispH, static_cast<uint16_t>(2 * h)));
                pass(dispPs2MidFb, dispPs2MidW, dispPs2MidH);
            }
            pass(dispPs2Fb, w, h);
            dispPs2Replay = replayNo;
            dispPs2Clock = displayClock;
            dispPs2Seg = cur;
        }
        Tex n = t;
        n.handle = bgfx::getTexture(dispPs2Fb);
        return n;
    }

    // TEX1 (MMAG) and CLAMP (WMS/WMT) as bgfx sampler flags.
    static uint32_t samplerFlags(uint64_t tex1, uint64_t clamp) {
        uint32_t f = 0;
        if (((tex1 >> 5) & 1) == 0)
            f |= BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT;
        const uint32_t wms = static_cast<uint32_t>(clamp & 3), wmt = static_cast<uint32_t>((clamp >> 2) & 3);
        if (wms == 1 || wms == 2)
            f |= BGFX_SAMPLER_U_CLAMP;
        if (wmt == 1 || wmt == 2)
            f |= BGFX_SAMPLER_V_CLAMP;
        return f;
    }

    // A draw whose shader selects the level itself (fs_textured with u_gsLod): at LOD 0 the host
    // sampler magnifies with MMAG, above it minifies with MMIN's filter and mip mode.
    static uint32_t samplerFlagsLod(uint64_t tex1, uint64_t clamp) {
        uint32_t f = samplerFlags(0x20, clamp);
        const uint32_t mmin = static_cast<uint32_t>((tex1 >> 6) & 7);
        if (((tex1 >> 5) & 1) == 0)
            f |= BGFX_SAMPLER_MAG_POINT;
        if (mmin == 0 || mmin == 2 || mmin == 3)
            f |= BGFX_SAMPLER_MIN_POINT;
        if (mmin == 2 || mmin == 4)
            f |= BGFX_SAMPLER_MIP_POINT;
        return f;
    }

    // u_gsLod for TEX1 with LCM 0: (lodTaps, K / 16, 2^L, MXL), K plus the texture-filter bias.
    static void lodParams(uint64_t tex1, float out[4]) {
        const int32_t k = static_cast<int32_t>(static_cast<uint32_t>(tex1 >> 32) << 20) >> 20;
        out[0] = lodTaps(tex1);
        out[1] = static_cast<float>(k) / 16.0f + texLodBiasNow();
        out[2] = static_cast<float>(1u << ((tex1 >> 19) & 3));
        out[3] = static_cast<float>((tex1 >> 2) & 7);
    }

    // ---- diagnostic: AOM_GSVRAM_DUMP (armed by frame_hooks with a shot's prefix) ---------------
    // Every target as the replay leaves it for another target, and at the end of the replay, as
    // <prefix>_<seq>_<fbp>.ppm (RGB) and .pgm (GS alpha, A / 128 stored, written as A). AOM_GSVRAM_DUMP=layers: also
    // the display as each display-list layer leaves it, as <prefix>_<seq>_layer<NN>_...
    struct Dump {
        bgfx::FrameBufferHandle fb = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle rt = BGFX_INVALID_HANDLE, rb = BGFX_INVALID_HANDLE;
        uint16_t w = 0, h = 0;
        char name[640] = {};
        std::vector<uint8_t> px;
        int wait = -1;
    };
    std::vector<Dump> dumps;
    char dumpPrefix[600] = {};
    bool dumpArmed = false;
    int dumpLast = -1;
    uint32_t dumpSeq = 0;
    bool dumpLayers = false;
    int64_t dumpLayer = -1;
    void armDump(const char* prefix) {
        std::snprintf(dumpPrefix, sizeof(dumpPrefix), "%s", prefix);
        dumpArmed = true;
        dumpSeq = 0;
        const char* const mode = std::getenv("AOM_GSVRAM_DUMP");
        dumpLayers = mode != nullptr && std::strcmp(mode, "layers") == 0;
        dumpLayer = -1;
    }
    // submitLayered, before each draw of `layer` with the open path-1 draw flushed: true when a layer ended here.
    bool dumpLayerEnds(int64_t layer) const { return dumpArmed && dumpLayers && replaying && layer != dumpLayer; }
    void dumpLayerAt(int64_t layer) {
        if (dumpLayer >= 0) {
            dumpTarget(-1, static_cast<int>(dumpLayer));
            // The next draw opens a view of its own, after the copy.
            if (segs.back().target == kCopyTarget)
                cur = segs.size() - 1;
        }
        dumpLayer = layer;
    }
    void dumpTarget(int target, int layer = -1) {
        particleFlush();
        if (copyDraw == nullptr || segView(segs.size()) == kNoView)
            return;
        bgfx::TextureHandle src = dispTex;
        uint16_t w = dispW, h = dispH;
        uint32_t fbp = fbpOf(displayFrame);
        if (target >= 0) {
            const Region& r = regions[static_cast<size_t>(target)];
            twinColorFill(r);
            src = r.color;
            w = r.pw;
            h = r.ph;
            fbp = r.fbp;
        }
        if (!bgfx::isValid(src) || w == 0 || h == 0)
            return;
        Dump d;
        d.w = w;
        d.h = h;
        char tag[24] = "";
        if (layer >= 0)
            std::snprintf(tag, sizeof(tag), "layer%02d_", layer);
        std::snprintf(d.name, sizeof(d.name), "%s_%02u_%sfbp%03x_%ux%u", dumpPrefix, dumpSeq++, tag, fbp, w, h);
        d.rt = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
        d.fb = bgfx::createFrameBuffer(1, &d.rt, false);
        Seg cs{};
        cs.id = segView(segs.size());
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkDump;
        segs.push_back(cs);
        drawCopy(cs.id, d.fb, w, h, src);
        d.wait = -2;
        dumps.push_back(std::move(d));
    }
    // Once per frame: blit the frame-N copies to read-back textures in a later frame, write them
    // when the read has landed.
    void dumpTick() {
        for (Dump& d : dumps) {
            if (d.wait == -2) {
                d.wait = -1;
                continue;
            }
            if (d.wait == -1) {
                d.rb = bgfx::createTexture2D(d.w, d.h, false, 1, bgfx::TextureFormat::RGBA8,
                                             BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
                bgfx::blit(0, d.rb, 0, 0, d.rt);
                d.px.assign(static_cast<size_t>(d.w) * d.h * 4, 0);
                bgfx::readTexture(d.rb, d.px.data());
                d.wait = 6;
                continue;
            }
            if (d.wait > 0 && --d.wait == 0) {
                char path[700];
                std::snprintf(path, sizeof(path), "%s.ppm", d.name);
                if (FILE* f = std::fopen(path, "wb")) {
                    std::fprintf(f, "P6\n%u %u\n255\n", d.w, d.h);
                    for (size_t i = 0; i < d.px.size(); i += 4)
                        std::fwrite(&d.px[i], 1, 3, f);
                    std::fclose(f);
                }
                std::snprintf(path, sizeof(path), "%s.pgm", d.name);
                if (FILE* f = std::fopen(path, "wb")) {
                    std::fprintf(f, "P5\n%u %u\n255\n", d.w, d.h);
                    for (size_t i = 3; i < d.px.size(); i += 4) {
                        const uint8_t a = static_cast<uint8_t>((d.px[i] * 128u + 127u) / 255u);
                        std::fwrite(&a, 1, 1, f);
                    }
                    std::fclose(f);
                }
                SDL_Log("[gs-dump] wrote %s", d.name);
                bgfx::destroy(d.fb);
                bgfx::destroy(d.rt);
                bgfx::destroy(d.rb);
                d.wait = 0;
                d.px.clear();
            }
        }
        dumps.erase(std::remove_if(dumps.begin(), dumps.end(), [](const Dump& d) { return d.wait == 0; }), dumps.end());
    }

    // ---- measurement: AOM_REUSE_PROBE=1 ----
    // A picture drawn through a blended camera (an in-between picture) against its tick's own picture (alpha 1):
    // its particle cards' distance in display pixels from where the tick draws them, as drawn (moved), after a
    // rotation-only warp of the picture (rot), and after a warp at each card's own depth (own: the cards' own
    // motion and turn); the camera's turn and move and the parallax a rotation warp leaves at view depths 2, 8 and
    // 32; the paired rigid objects' own motion; the views by kind of both kinds of picture, and the tick-hold blits.
    struct ReuseProbe {
        bool on = false, inBetween = false;
        float vpA[16] = {}, vpB[16] = {}, viewB[16] = {}, projB[16] = {}, eyeA[3] = {};
        float picMax[3] = {}, objMax = 0.0f;
        bool picCards = false, picObjs = false;
        double sum[3] = {};
        uint64_t verts = 0;
        uint32_t pics = 0, tickPics = 0, cardPics = 0, objPics = 0;
        static constexpr int kBins = 8;  // a picture's largest distance: <= 0.25, 0.5, 1, 2, 4, 8, 16 px, more
        uint32_t hist[3][kBins] = {}, objHist[kBins] = {};
        double turn = 0.0, move = 0.0, par[3] = {};
        float turnMax = 0.0f, moveMax = 0.0f, parMax[3] = {};
        uint32_t kinds[2][aom::dbg::kVkCount] = {};
        uint64_t savePx = 0, restorePx = 0;
        double fillPx = 0.0;  // display pixels the in-between pictures' cards cover
        uint32_t twins = 0;   // AOM_HOLD_TWIN copies into twin targets
        uint64_t twinPx = 0;
        double fillBin[kBins] = {};  // the same, by the largest distance (moved) of the card batch they belong to
        uint64_t vertBin[kBins] = {};
        // Regions a held tick's own draw saved, of them those it read before drawing into them, and their pixels.
        uint32_t heldRegions = 0, readFirst = 0;
        uint64_t heldPx = 0, readFirstPx = 0;
        uint32_t saves = 0, restores = 0;
        static int bin(float d) {
            const float lim[kBins - 1] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f};
            for (int i = 0; i < kBins - 1; ++i)
                if (d <= lim[i])
                    return i;
            return kBins - 1;
        }
    } probe;
    static bool reuseProbeOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_REUSE_PROBE");
            return v && v[0] == '1';
        }();
        return s_on;
    }
    // World point p through the row-vector view-projection vp (w = 1, or 0 for a direction) to display pixels.
    bool probeScreen(const float* vp, const float* p, float w, float out[2]) const {
        float c[4];
        for (int j = 0; j < 4; ++j)
            c[j] = p[0] * vp[j] + p[1] * vp[4 + j] + p[2] * vp[8 + j] + w * vp[12 + j];
        if (c[3] <= 1.0e-4f)
            return false;
        out[0] = (c[0] / c[3] * 0.5f + 0.5f) * dispW;
        out[1] = (0.5f - c[1] / c[3] * 0.5f) * dispH;
        return out[0] > -0.1f * dispW && out[0] < 1.1f * dispW && out[1] > -0.1f * dispH && out[1] < 1.1f * dispH;
    }
    void probeBegin() {
        probe.on = reuseProbeOn();
        if (!probe.on)
            return;
        const CameraInterp& ci = cameraInterp();
        const CameraKey& k = ci.cur[ci.heldView];
        probe.inBetween = ci.keyed && k.valid && std::memcmp(view, k.view, sizeof(view)) != 0;
        probe.picMax[0] = probe.picMax[1] = probe.picMax[2] = probe.objMax = 0.0f;
        probe.picCards = probe.picObjs = false;
        if (!probe.inBetween)
            return;
        bx::mtxMul(probe.vpA, view, proj);
        bx::mtxMul(probe.vpB, k.view, k.proj);
        std::memcpy(probe.viewB, k.view, sizeof(probe.viewB));
        std::memcpy(probe.projB, k.proj, sizeof(probe.projB));
        CameraInterp::eyeOf(view, probe.eyeA);
        const float t[3] = {k.eye[0] - probe.eyeA[0], k.eye[1] - probe.eyeA[1], k.eye[2] - probe.eyeA[2]};
        const float tx = t[0] * k.view[0] + t[1] * k.view[4] + t[2] * k.view[8];
        const float ty = t[0] * k.view[1] + t[1] * k.view[5] + t[2] * k.view[9];
        const float turnDeg = CameraInterp::turnDeg(view, k.view);
        const float moved = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
        probe.turn += turnDeg;
        probe.move += moved;
        probe.turnMax = std::max(probe.turnMax, turnDeg);
        probe.moveMax = std::max(probe.moveMax, moved);
        const float f = std::fabs(k.proj[5]) * 0.5f * dispH, lat = std::sqrt(tx * tx + ty * ty);
        const float z[3] = {2.0f, 8.0f, 32.0f};
        for (int i = 0; i < 3; ++i) {
            const float p = f * lat / z[i];
            probe.par[i] += p;
            probe.parMax[i] = std::max(probe.parMax[i], p);
        }
    }
    // Card vertices `a` as this picture draws them and `b` as the tick does, `n` each, `stride` bytes apart.
    void probeCards(const float* a, const float* b, size_t stride, uint32_t n) {
        if (!probe.on || !probe.inBetween)
            return;
        float batchMax = 0.0f;
        for (uint32_t i = 0; i < n; ++i) {
            const float* pa = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(a) + i * stride);
            const float* pb = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(b) + i * stride);
            float sa[2], sb[2], sr[2], so[2];
            if (!probeScreen(probe.vpB, pb, 1.0f, sb) || !probeScreen(probe.vpA, pa, 1.0f, sa))
                continue;
            const float dir[3] = {pa[0] - probe.eyeA[0], pa[1] - probe.eyeA[1], pa[2] - probe.eyeA[2]};
            const bool rotOk = probeScreen(probe.vpB, dir, 0.0f, sr);
            probeScreen(probe.vpB, pa, 1.0f, so);
            const float d[3] = {std::hypot(sb[0] - sa[0], sb[1] - sa[1]),
                                rotOk ? std::hypot(sb[0] - sr[0], sb[1] - sr[1]) : 1.0e3f,
                                std::hypot(sb[0] - so[0], sb[1] - so[1])};
            for (int k = 0; k < 3; ++k) {
                probe.sum[k] += d[k];
                probe.picMax[k] = std::max(probe.picMax[k], d[k]);
            }
            ++probe.verts;
            ++probe.vertBin[ReuseProbe::bin(d[0])];
            batchMax = std::max(batchMax, d[0]);
            probe.picCards = true;
        }
        double batchFill = 0.0;
        // The cards' screen area in this picture (each triangle clamped to the display), for the fill a reuse saves.
        for (uint32_t i = 0; i + 2 < n; i += 3) {
            float s[3][2];
            bool ok = true;
            for (int k = 0; k < 3; ++k) {
                const float* pa =
                    reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(a) + (i + k) * stride);
                ok = probeScreen(probe.vpA, pa, 1.0f, s[k]) && ok;
            }
            if (!ok)
                continue;
            const float area =
                0.5f * std::fabs((s[1][0] - s[0][0]) * (s[2][1] - s[0][1]) - (s[2][0] - s[0][0]) * (s[1][1] - s[0][1]));
            batchFill += std::min(area, static_cast<float>(dispW) * dispH);
        }
        probe.fillPx += batchFill;
        probe.fillBin[ReuseProbe::bin(batchMax)] += batchFill;
    }
    // A paired rigid object's position at this picture's alpha (`a`) and at the tick (`b`), world space.
    void probeObject(const float* a, const float* b) {
        if (!probe.on || !probe.inBetween)
            return;
        float sa[2], sb[2];
        if (!probeScreen(probe.vpB, b, 1.0f, sb) || !probeScreen(probe.vpB, a, 1.0f, sa))
            return;
        probe.objMax = std::max(probe.objMax, std::hypot(sb[0] - sa[0], sb[1] - sa[1]));
        probe.picObjs = true;
    }
    void probeEnd() {
        if (!probe.on)
            return;
        if (holdTick && !tickReplay)
            for (const Region& r : regions) {
                if (r.savedTick != tickNo)
                    continue;
                ++probe.heldRegions;
                probe.heldPx += static_cast<uint64_t>(r.pw) * r.ph;
                if (r.readFirstTick == tickNo) {
                    ++probe.readFirst;
                    probe.readFirstPx += static_cast<uint64_t>(r.pw) * r.ph;
                }
            }
        for (const Seg& sg : segs)
            ++probe.kinds[probe.inBetween ? 1 : 0][sg.kind < aom::dbg::kVkCount ? sg.kind : 0];
        if (!probe.inBetween) {
            ++probe.tickPics;
            return;
        }
        ++probe.pics;
        if (probe.picCards) {
            ++probe.cardPics;
            for (int k = 0; k < 3; ++k)
                ++probe.hist[k][ReuseProbe::bin(probe.picMax[k])];
        }
        if (probe.picObjs) {
            ++probe.objPics;
            ++probe.objHist[ReuseProbe::bin(probe.objMax)];
        }
        if (probe.pics % 120 != 0)
            return;
        auto hist = [](const uint32_t* h) {
            std::string s;
            char b[16];
            for (int i = 0; i < ReuseProbe::kBins; ++i) {
                std::snprintf(b, sizeof(b), "%s%u", i ? "/" : "", h[i]);
                s += b;
            }
            return s;
        };
        const double n = probe.pics, nv = probe.verts ? static_cast<double>(probe.verts) : 1.0;
        SDL_Log("[reuse-probe] replay=%u pass=%u inbetween=%u tick=%u turn=%.3f/%.3f deg move=%.4f/%.4f "
                "parallax(z=2,8,32)=%.2f/%.2f/%.2f max %.2f/%.2f/%.2f px",
                replayNo, passNo, probe.pics, probe.tickPics, probe.turn / n, probe.turnMax, probe.move / n,
                probe.moveMax, probe.par[0] / n, probe.par[1] / n, probe.par[2] / n, probe.parMax[0], probe.parMax[1],
                probe.parMax[2]);
        SDL_Log("[reuse-probe] cards: pictures=%u verts=%llu mean moved/rot/own=%.2f/%.2f/%.2f px; picture max "
                "<=0.25/0.5/1/2/4/8/16/more: moved %s rot %s own %s; rigid objects pictures=%u own %s",
                probe.cardPics, static_cast<unsigned long long>(probe.verts), probe.sum[0] / nv, probe.sum[1] / nv,
                probe.sum[2] / nv, hist(probe.hist[0]).c_str(), hist(probe.hist[1]).c_str(),
                hist(probe.hist[2]).c_str(), probe.objPics, hist(probe.objHist).c_str());
        std::string kl;
        for (int k = 1; k < aom::dbg::kVkCount; ++k) {
            if (probe.kinds[0][k] == 0 && probe.kinds[1][k] == 0)
                continue;
            char b[64];
            std::snprintf(b, sizeof(b), " %s=%.2f/%.2f", aom::dbg::viewKindName(k),
                          probe.tickPics ? static_cast<double>(probe.kinds[0][k]) / probe.tickPics : 0.0,
                          static_cast<double>(probe.kinds[1][k]) / n);
            kl += b;
        }
        SDL_Log("[reuse-probe] views per picture tick/in-between:%s; tick hold: saves %u (%.2f Mpx), restores %u "
                "(%.2f Mpx), twin copies %u (%.2f Mpx), twin lost %u commits %u; card fill %.3f Mpx per in-between "
                "picture (display pixels)",
                kl.c_str(), probe.saves, static_cast<double>(probe.savePx) / 1.0e6, probe.restores,
                static_cast<double>(probe.restorePx) / 1.0e6, probe.twins, static_cast<double>(probe.twinPx) / 1.0e6,
                twinLost, twinCommits, probe.fillPx / n / 1.0e6);
        std::string fb, vb;
        for (int i = 0; i < ReuseProbe::kBins; ++i) {
            char b[32];
            std::snprintf(b, sizeof(b), "%s%.3f", i ? "/" : "", probe.fillBin[i] / n / 1.0e6);
            fb += b;
            std::snprintf(b, sizeof(b), "%s%llu", i ? "/" : "", static_cast<unsigned long long>(probe.vertBin[i]));
            vb += b;
        }
        SDL_Log("[reuse-probe] card fill Mpx per in-between picture by its batch's largest move <=0.25/0.5/1/2/4/8/16/"
                "more: %s; vertices by move: %s; held regions %u (%.2f Mpx), read before drawn %u (%.2f Mpx)",
                fb.c_str(), vb.c_str(), probe.heldRegions, static_cast<double>(probe.heldPx) / 1.0e6, probe.readFirst,
                static_cast<double>(probe.readFirstPx) / 1.0e6);
        const bool keepOn = probe.on;
        probe = ReuseProbe{};
        probe.on = keepOn;
    }

    void endReplay() {
        if (!replaying)
            return;
        particleFlush();
        if (dumpArmed) {
            if (dumpLast != -1)
                dumpTarget(dumpLast);
            dumpTarget(-1, dumpLayers ? static_cast<int>(dumpLayer) : -1);
            dumpArmed = false;
        }
        replaying = false;
        faithfulLast = segs.size() - enhanceSegs + viewsExhausted;
        probeEnd();
        std::vector<bgfx::ViewId> order;
        order.reserve(kMaxViews);
        if (frameCopyView != kNoView)
            order.push_back(frameCopyView);
        order.push_back(0);
        for (size_t i = 1; i < segs.size(); ++i)
            if (segs[i].id != frameCopyView)
                order.push_back(segs[i].id);
        if (!split().on)
            halfWritten[0] = halfWritten[1] = false;
        if (presentOwn && bgfx::isValid(blitProgram) && bgfx::isValid(dispTex)) {
            if (eyeGlowPost)
                eyeGlowPost(order);
            presentTex = picture().show && pictureHeld() ? dispTex : PostAa::apply(dispTex, dispW, dispH, order);
            if (split().on)
                storeHalf(order);
            if (!quiet) {
                present();
                order.push_back(kPresent);
            }
        }
        if (twinTick && !quiet)
            tickOwnShown = !twinPicture;
        if (twinPicture)
            untwinAll();
        twinLast = twinPicture;
        twinPicture = false;
        std::vector<bool> used(kMaxViews, false);
        for (const bgfx::ViewId v : order)
            used[v] = true;
        used[kHostCursor] = true;
        for (uint32_t v = 1; v < kMaxViews; ++v) {
            if (v == 255)
                order.push_back(kHostCursor);
            if (!used[v])
                order.push_back(static_cast<bgfx::ViewId>(v));
        }
        bgfx::setViewOrder(0, static_cast<uint16_t>(order.size()), order.data());
#if AOM_DEBUG_TOOLS
        for (const Seg& sg : segs)
            aom::dbg::viewKindSet(sg.id, sg.kind, sg.px);
        // AOM_SEG_TRACE=1: every 60th replay's views in order, as kind, target (-1 the display, -2 a copy) and draws
        // (9999: a view past 255, uncounted).
        // AOM_SEG_TRACE=split: also every replay whose particle runs split (3 or more composites, or a crossfading
        // layer a draw ended), to find those frames by content.
        static const char* const s_segTrace = std::getenv("AOM_SEG_TRACE");
        static const bool s_segSplit = s_segTrace && std::strcmp(s_segTrace, "split") == 0;
        static uint32_t s_lastBreaks = 0;
        bool split = false;
        if (s_segSplit) {
            size_t comps = 0;
            for (const Seg& sg : segs)
                comps += sg.kind == aom::dbg::kVkPtclComp ? 1 : 0;
            split = comps >= 3 || ptclBreaks != s_lastBreaks;
            s_lastBreaks = ptclBreaks;
        }
        if (s_segTrace && (replayNo % 60 == 0 || split)) {
            std::string line;
            char b[48];
            for (const Seg& sg : segs) {
                const unsigned d = sg.id < 256 ? aom::dbg::drawCounter().cur.draws[sg.id] : 9999u;
                std::snprintf(b, sizeof(b), " %s%d:%u", aom::dbg::viewKindName(sg.kind), sg.target, d);
                line += b;
            }
            if (holdTwinWanted()) {
                std::snprintf(b, sizeof(b), " twin_copies=%u twin_lost=%u", twinCopies, twinLost);
                line += b;
            }
            SDL_Log("[segtrace] r=%u n=%zu%s ptcl_breaks=%u ptcl_blocks=%u", replayNo, segs.size(), line.c_str(),
                    ptclBreaks, ptclBlockLayers);
        }
#endif
        if (viewsExhausted == 0)
            return;
        if (AOM_DBG_ON(DiagGsvram))
            SDL_Log("[gs-vram] %u draws dropped: more than %u target changes in a frame", viewsExhausted,
                    static_cast<unsigned>(kSegCount));
        droppedSinceWarn += viewsExhausted;
        ++dropFramesSinceWarn;
        viewsExhausted = 0;
        if (lastDropWarn == 0 || replayNo - lastDropWarn >= kDropWarnReplays) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                        "[gs-vram] %u draws dropped in %u frames: more than %u target changes in a frame",
                        droppedSinceWarn, dropFramesSinceWarn, static_cast<unsigned>(kSegCount));
            lastDropWarn = replayNo;
            droppedSinceWarn = 0;
            dropFramesSinceWarn = 0;
        }
    }
    // Dropped draws are always reported, at most once per kDropWarnReplays replayed frames (a frame
    // count, so a gate's log stays deterministic), with the count since the last report.
    static constexpr uint32_t kDropWarnReplays = 300;
    uint32_t lastDropWarn = 0, droppedSinceWarn = 0, dropFramesSinceWarn = 0;

    // PC enhancement (AOM_SCALED_FLICKER=0 or the debug menu turns it off). The game merges both read
    // circuits at ALP 0x80 with DISPLAY1 one line below DISPLAY2 (iosBuildScreenDCs): a one-line flicker
    // filter. At the host scale that line spans several host pixels and every edge shows a shifted
    // half-strength copy; when on, the circuits' offset is taken in host pixels instead.
    bool scaledFlicker = true;

    // PC upgrade (setting coop, split-screen view): the display is fitted to half the window, and each
    // frame's finished image is kept in its player's half texture; present() draws both halves.
    // Off unless the runtime sets it.
    struct Split {
        bool on = false;
        int player = 0;  // the half this frame renders: 0 left, 1 right
    };
    static Split& split() {
        static Split s;
        return s;
    }
    bgfx::FrameBufferHandle halfFb[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    bgfx::TextureHandle halfTex[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    uint16_t halfW = 0, halfH = 0;
    bool halfWritten[2] = {false, false};
    // The window rectangle (fractions) of each half, and the columns its texture hides on each side and its
    // 4:3 frame width: as the last split frame stored them.
    float halfRect[2][4] = {};
    float halfCrop = 0.0f, half43W = 0.0f;

    // PC upgrade (setting coop): the split picture a pause holds. pictureFrame takes the two half textures as
    // they stand when `want` comes on; while `show`, the replay draws them into the display under the sprite
    // layers, so what the game draws there (the pause map, the alert) lands once over both halves; while
    // split is back on behind it, present() shows them instead of the halves being rendered. Released when
    // `want` goes off and both halves have a new image.
    struct Picture {
        bool want = false;
        bool show = false;
        float fade = 0.0f;       // the map's fade: the picture's share is 1 - fade outside the display's rectangle
        bool skipStore = false;  // this frame draws what the picture must not hold (the alert's first frame)
    };
    static Picture& picture() {
        static Picture p;
        return p;
    }
    static constexpr int32_t kPictureLayer = 25;  // sprite layers are 25.. (spriteDrawSprite)
    bgfx::FrameBufferHandle heldFb[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    bgfx::TextureHandle heldTex[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    uint16_t heldW = 0, heldH = 0;
    float heldRect[2][4] = {};
    float heldCrop = 0.0f, held43W = 0.0f;
    bool pictureDrawn = false;
    bool pictureHeld() const { return bgfx::isValid(heldFb[0]) && bgfx::isValid(heldFb[1]); }
    void releasePicture() {
        for (int i = 0; i < 2; ++i) {
            if (bgfx::isValid(heldFb[i]))
                bgfx::destroy(heldFb[i]);
            heldFb[i] = BGFX_INVALID_HANDLE;
            heldTex[i] = BGFX_INVALID_HANDLE;
        }
    }
    // runtime::frameBegin, after split() and picture() are set for the frame.
    void pictureFrame() {
        Picture& p = picture();
        if (p.want && !pictureHeld() && halfWritten[0] && halfWritten[1]) {
            for (int i = 0; i < 2; ++i) {
                heldFb[i] = halfFb[i];
                heldTex[i] = halfTex[i];
                halfFb[i] = BGFX_INVALID_HANDLE;
                halfTex[i] = BGFX_INVALID_HANDLE;
                halfWritten[i] = false;
                std::memcpy(heldRect[i], halfRect[i], sizeof(heldRect[i]));
            }
            heldW = halfW;
            heldH = halfH;
            heldCrop = halfCrop;
            held43W = half43W;
            halfW = halfH = 0;
            SDL_Log("[coop-view] picture held (%ux%u each)", heldW, heldH);
        } else if (!p.want && pictureHeld() && (!split().on || (halfWritten[0] && halfWritten[1]))) {
            releasePicture();
            SDL_Log("[coop-view] picture released");
        }
        pictureDrawn = false;
    }
    // `tex` to the fractions [x0, x1) x [y0, y1) of view `v`, whose projection is the unit square.
    void pictureQuad(bgfx::ViewId v, bgfx::TextureHandle tex, float x0, float y0, float x1, float y1, float u0,
                     float us) {
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* q = reinterpret_cast<render::Vertex*>(tvb.data);
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        const float c[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 6; ++i) {
            q[i] = render::Vertex{};
            q[i].x = x0 + c[i][0] * (x1 - x0);
            q[i].y = y0 + c[i][1] * (y1 - y0);
            q[i].u = u0 + c[i][0] * us;
            q[i].v = flipV ? 1.0f - c[i][1] : c[i][1];
            q[i].color = 0xFFFFFFFFu;
        }
        const float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        bgfx::setUniform(u_blitColor, one);
        bgfx::setTexture(0, s_blitTex, tex, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        bgfx::setVertexBuffer(0, &tvb);
        const uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
        bgfx::setState(state);
        AOM_DBG_DRAW(v, state, 6);
        bgfx::submit(v, blitProgram);
    }
    // submitLayered, before the first draw of `layer` (INT32_MAX: at the end of the frame).
    void drawPictureAt(int32_t layer) {
        if (!picture().show || pictureDrawn || layer < kPictureLayer || !replaying || !pictureHeld() || !presentOwn ||
            !bgfx::isValid(blitProgram))
            return;
        particleFlush();
        pictureDrawn = true;
        const bgfx::ViewId v = segView(segs.size());
        if (v == kNoView)
            return;
        Seg cs{};
        cs.id = v;
        cs.target = kCopyTarget;
        cs.kind = aom::dbg::kVkFrameCopy;
        cs.px = static_cast<uint32_t>(dispW) * dispH;
        segs.push_back(cs);
        cur = segs.size() - 1;
        bgfx::setViewFrameBuffer(v, dispFb);
        bgfx::setViewRect(v, 0, 0, dispW, dispH);
        bgfx::setViewClear(v, BGFX_CLEAR_NONE);
        bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(v, nullptr, ortho);
        // Window fractions to the display: the display's own rectangle in the window.
        uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
        presentRectIn(0, winW, rx, ry, rw, rh);
        const float u0 = heldCrop / heldW, us = (heldW - 2.0f * heldCrop) / heldW;
        for (int i = 0; i < 2; ++i) {
            const float* const h = heldRect[i];
            pictureQuad(v, heldTex[i], (h[0] * winW - rx) / rw, (h[1] * winH - ry) / rh,
                        ((h[0] + h[2]) * winW - rx) / rw, ((h[1] + h[3]) * winH - ry) / rh, u0, us);
        }
    }

    // Photo mode's image pass (photo_image_backend.cpp), once a photo frame: in the replay, before the first of the
    // panel's layered draws [photoPanelFrom, photoPanelTo), or at the end of the frame when it drew none.
    bool photoImagePending = false;
    size_t photoPanelFrom = 0, photoPanelTo = 0;
    void (*photoImageDraw)(GsVramBackend& vram) = nullptr;
    // submitLayered, before layered draw `index` (SIZE_MAX: at the end of the frame).
    void drawPhotoImageAt(size_t index) {
        if (!photoImagePending || !replaying || photoImageDraw == nullptr ||
            (index != SIZE_MAX && (index < photoPanelFrom || index >= photoPanelTo)))
            return;
        photoImagePending = false;
        photoImageDraw(*this);
    }

    // While split, every region keeps one colour/depth target per player, so what a frame leaves in a
    // target for the next (the glare's rec5 feedback, the frame copy) is that player's own.
    // targetsPlayer: whose targets the regions hold; otherTargets[i]: the other player's for region i.
    struct OtherTarget {
        bgfx::FrameBufferHandle fb = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle color = BGFX_INVALID_HANDLE;
        uint16_t pw = 0, ph = 0;
        bool written = false;
        uint64_t drawClock = 0;
        bgfx::TextureHandle saveColor = BGFX_INVALID_HANDLE, saveDepth = BGFX_INVALID_HANDLE;
        uint32_t savedTick = ~0u;
        Region::Clocks saveClocks{};
    };
    std::vector<OtherTarget> otherTargets;
    // frame_interpolation: the other player's held-tick state (beginReplay, saveDisplayForTick), swapped with the
    // targets, so each half's replays start from its own tick.
    struct OtherTick {
        uint32_t tickNo = 0;
        uint64_t tickWriteClock = 0, tickDisplayClock = 0;
        TickCopy tickCopy;
        bgfx::ViewId tickFirstView = 0;
        bgfx::TextureHandle dispSaveColor = BGFX_INVALID_HANDLE, dispSaveDepth = BGFX_INVALID_HANDLE;
        uint16_t dispSaveW = 0, dispSaveH = 0;
        bool dispSaved = false;
        bgfx::TextureHandle halfSave = BGFX_INVALID_HANDLE;
        uint16_t halfSaveW = 0, halfSaveH = 0;
        bool halfSaved = false;
    } otherTick;
    void swapTickState() {
        OtherTick& o = otherTick;
        std::swap(tickNo, o.tickNo);
        std::swap(tickWriteClock, o.tickWriteClock);
        std::swap(tickDisplayClock, o.tickDisplayClock);
        std::swap(tickCopy, o.tickCopy);
        std::swap(tickFirstView, o.tickFirstView);
        std::swap(dispSaveColor, o.dispSaveColor);
        std::swap(dispSaveDepth, o.dispSaveDepth);
        std::swap(dispSaveW, o.dispSaveW);
        std::swap(dispSaveH, o.dispSaveH);
        std::swap(dispSaved, o.dispSaved);
        std::swap(halfSave, o.halfSave);
        std::swap(halfSaveW, o.halfSaveW);
        std::swap(halfSaveH, o.halfSaveH);
        std::swap(halfSaved, o.halfSaved);
    }
    int targetsPlayer = 0;
    void dropPlayerTargets() {
        for (OtherTarget& o : otherTargets)
            if (bgfx::isValid(o.fb))
                bgfx::destroy(o.fb);
        otherTargets.clear();
    }
    void targetsFor(int player) {
        if (player == targetsPlayer)
            return;
        targetsPlayer = player;
        swapTickState();
        otherTargets.resize(regions.size());
        for (size_t i = 0; i < regions.size(); ++i) {
            Region& r = regions[i];
            OtherTarget& o = otherTargets[i];
            if (bgfx::isValid(o.fb) && (o.pw != r.pw || o.ph != r.ph)) {
                bgfx::destroy(o.fb);
                for (bgfx::TextureHandle t : {o.saveColor, o.saveDepth})
                    if (bgfx::isValid(t))
                        bgfx::destroy(t);
                o = OtherTarget{};
            }
            if (!bgfx::isValid(o.fb)) {
                const bgfx::TextureHandle t[2] = {
                    bgfx::createTexture2D(r.pw, r.ph, false, 1, bgfx::TextureFormat::RGBA8, targetColorFlags()),
                    bgfx::createTexture2D(r.pw, r.ph, false, 1, bgfx::TextureFormat::D24S8,
                                          BGFX_TEXTURE_RT | BGFX_TEXTURE_BLIT_DST),
                };
                o.fb = bgfx::createFrameBuffer(2, t, true);
                o.color = t[0];
                o.pw = r.pw;
                o.ph = r.ph;
            }
            std::swap(r.fb, o.fb);
            std::swap(r.color, o.color);
            std::swap(r.written, o.written);
            std::swap(r.drawClock, o.drawClock);
            std::swap(r.saveColor, o.saveColor);
            std::swap(r.saveDepth, o.saveDepth);
            std::swap(r.savedTick, o.savedTick);
            std::swap(r.saveClocks, o.saveClocks);
            r.meshClock = 0;
        }
    }

    // The backbuffer columns [ax, ax + aw) a display half fills.
    void splitArea(int half, uint16_t& ax, uint16_t& aw) const {
        const uint16_t left = static_cast<uint16_t>(winW / 2);
        ax = half == 0 ? 0 : left;
        aw = half == 0 ? left : static_cast<uint16_t>(winW - left);
    }

    // presentTex into this frame's half texture: one view from the segment pool, after the replay's.
    void storeHalf(std::vector<bgfx::ViewId>& order) {
        if (halfW != dispW || halfH != dispH) {
            for (int i = 0; i < 2; ++i) {
                if (bgfx::isValid(halfFb[i]))
                    bgfx::destroy(halfFb[i]);
                halfTex[i] = bgfx::createTexture2D(dispW, dispH, false, 1, bgfx::TextureFormat::RGBA8,
                                                   BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
                halfFb[i] = bgfx::createFrameBuffer(1, &halfTex[i], true);
                halfWritten[i] = false;
            }
            halfW = dispW;
            halfH = dispH;
        }
        const int p = split().player & 1;
        const bgfx::ViewId v = segView(segs.size());
        if (v == kNoView || copyDraw == nullptr || !bgfx::isValid(presentTex) || picture().skipStore)
            return;
        drawCopy(v, halfFb[p], dispW, dispH, presentTex);
        order.push_back(v);
        halfWritten[p] = true;
        for (int i = 0; i < 2; ++i) {
            uint16_t ax = 0, aw = 0, rx = 0, ry = 0, rw = 0, rh = 0;
            splitArea(i, ax, aw);
            presentRectIn(ax, aw, rx, ry, rw, rh);
            halfRect[i][0] = static_cast<float>(rx) / winW;
            halfRect[i][1] = static_cast<float>(ry) / winH;
            halfRect[i][2] = static_cast<float>(rw) / winW;
            halfRect[i][3] = static_cast<float>(rh) / winH;
        }
        halfCrop = cropX();
        half43W = frame43W();
    }

    // The display pixel shown at backbuffer pixel (x, y): presentRectIn the other way round, while split in the half the
    // point lies in. False in the bars beside the picture, where (dx, dy) lies outside what the display shows.
    bool displayPixelAt(float x, float y, float& dx, float& dy) const {
        uint16_t ax = 0, aw = winW, rx = 0, ry = 0, rw = 0, rh = 0;
        if (split().on && presentOwn)
            splitArea(x < static_cast<float>(winW / 2) ? 0 : 1, ax, aw);
        presentRectIn(ax, aw, rx, ry, rw, rh);
        const float px = x - rx, py = y - ry;
        dx = cropX() + px * (dispW - 2.0f * cropX()) / rw;
        dy = py * dispH / rh;
        return px >= 0.0f && px < rw && py >= 0.0f && py < rh;
    }

    // Where the display framebuffer lands in the backbuffer: centred by present(), or at the origin
    // of the window-sized bloom target the composite copies 1:1.
    // A display rendered at a fixed renderSize() or a renderScale() other than 100 is scaled to the
    // largest rectangle of its shape in the window; otherwise that is the display itself (scale 1).
    // While split, the rectangle inside this frame's half.
    void presentRect(uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h) const {
        uint16_t ax = 0, aw = winW;
        if (split().on && presentOwn)
            splitArea(split().player & 1, ax, aw);
        presentRectIn(ax, aw, x, y, w, h);
    }
    // While split cuts the display (cropX), the rectangle of its shown columns.
    void presentRectIn(uint16_t ax, uint16_t aw, uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h) const {
        const uint16_t shownW = static_cast<uint16_t>(dispW - 2.0f * cropX());
        w = shownW;
        h = dispH;
        if (presentOwn && (shownW > aw || dispH > winH || (shownW != aw && dispH != winH))) {
            const float k = std::min(static_cast<float>(aw) / shownW, static_cast<float>(winH) / dispH);
            w = static_cast<uint16_t>(std::max(1.0f, std::round(shownW * k)));
            h = static_cast<uint16_t>(std::max(1.0f, std::round(dispH * k)));
        }
        x = presentOwn ? static_cast<uint16_t>(ax + (aw - w) / 2) : 0;
        y = presentOwn ? static_cast<uint16_t>((winH - h) / 2) : 0;
    }

    // Where the whole display lies in the window, for a view that draws over the presented picture: clip space and
    // display pixels (GsPath1Backend::displayRect) map onto this rectangle.
    void overlayRect(uint16_t& x, uint16_t& y, uint16_t& w, uint16_t& h) const {
        x = y = 0;
        w = winW;
        h = winH;
        if (active && presentOwn && dispW != 0 && dispH != 0)
            presentRectIn(0, winW, x, y, w, h);
    }

    // What present() reads: dispTex, or its antialiased copy (PostAa).
    bgfx::TextureHandle presentTex = BGFX_INVALID_HANDLE;
    // Display pacing (frame_interpolation): a display frame with no GP pass presents the last frame's
    // picture again; its textures keep their contents while no view draws into them.
    bool canPresentAgain() const {
        return active && presentOwn && bgfx::isValid(blitProgram) && bgfx::isValid(presentTex);
    }
    bool presentAgain() {
        if (!canPresentAgain())
            return false;
        present();
        return true;
    }
    // The display framebuffer to its centred rectangle of the backbuffer (presentRect), linear when
    // scaled up and area-filtered (fs_downscale) when scaled down. RGB only over an opaque clear: the CRTC output has no alpha, while the display buffer
    // keeps the GS frame alpha.
    void present() {
        bgfx::setViewFrameBuffer(kPresent, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(kPresent, 0, 0, winW, winH);
        bgfx::setViewClear(kPresent, BGFX_CLEAR_COLOR, bgColorRgba(), 1.0f, 0);
        float ortho[16];
        bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(kPresent, nullptr, ortho);
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return;
        const uint64_t* rec = crtcDispRecord(crtcFieldSelect() & 1);
        const uint64_t pmode = rec[0], disp2 = rec[3], disp1 = rec[5];
        const uint32_t dw = static_cast<uint32_t>((disp1 >> gsp1::DISPLAY_DW_SHIFT) & gsp1::DISPLAY_DW_MASK) + 1,
                       dh = static_cast<uint32_t>((disp1 >> gsp1::DISPLAY_DH_SHIFT) & gsp1::DISPLAY_DH_MASK) + 1;
        const bool merge = (pmode & 3) == 3 && ((pmode >> 5) & 1) != 0 && dw > 1 && dh > 1;
        const auto presentHeld = [&](float share) {
            for (int half = 0; half < 2; ++half) {
                const float* const h = heldRect[half];
                presentTexture(heldTex[half], heldW, heldH, heldCrop, held43W,
                               static_cast<uint16_t>(h[0] * winW + 0.5f), static_cast<uint16_t>(h[1] * winH + 0.5f),
                               static_cast<uint16_t>(h[2] * winW + 0.5f), static_cast<uint16_t>(h[3] * winH + 0.5f),
                               share, merge, pmode, disp1, disp2, dw, dh);
            }
        };
        if (!split().on) {
            uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
            presentRectIn(0, winW, rx, ry, rw, rh);
            if (picture().show && pictureHeld() && (rw != winW || rh != winH) && picture().fade < 1.0f)
                presentHeld(1.0f - picture().fade);
            presentArea(presentTex, 0, winW, merge, pmode, disp1, disp2, dw, dh);
            return;
        }
        if (pictureHeld()) {
            presentHeld(1.0f);
            return;
        }
        for (int half = 0; half < 2; ++half) {
            uint16_t ax = 0, aw = 0;
            splitArea(half, ax, aw);
            if (halfWritten[half])
                presentArea(halfTex[half], ax, aw, merge, pmode, disp1, disp2, dw, dh);
        }
    }

    // `tex` (the display's size) into backbuffer columns [ax, ax + aw): its shown columns (cropX).
    void presentArea(bgfx::TextureHandle tex, uint16_t ax, uint16_t aw, bool merge, uint64_t pmode, uint64_t disp1,
                     uint64_t disp2, uint32_t dw, uint32_t dh) {
        uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
        presentRectIn(ax, aw, rx, ry, rw, rh);
        presentTexture(tex, dispW, dispH, cropX(), frame43W(), rx, ry, rw, rh, 1.0f, merge, pmode, disp1, disp2, dw,
                       dh);
    }

    // `tex` (texW x texH, `crop` columns hidden on each side, `w43` its 4:3 frame width) into the backbuffer
    // rectangle (rx, ry, rw, rh), at `share` of its colour.
    void presentTexture(bgfx::TextureHandle tex, uint16_t texW, uint16_t texH, float crop, float w43, uint16_t rx,
                        uint16_t ry, uint16_t rw, uint16_t rh, float share, bool merge, uint64_t pmode, uint64_t disp1,
                        uint64_t disp2, uint32_t dw, uint32_t dh) {
        const float ox = static_cast<float>(rx) / winW, oy = static_cast<float>(ry) / winH;
        const float sw = static_cast<float>(rw) / winW, sh = static_cast<float>(rh) / winH;
        const float shownW = texW - 2.0f * crop;
        const float u0 = crop / texW, us = crop != 0.0f ? shownW / texW : 1.0f;
        const bool down = share == 1.0f && (rw < shownW || rh < texH) && bgfx::isValid(downscaleProgram) &&
                          bgfx::isValid(u_downscale);
        const float area[4] = {static_cast<float>(texW), static_cast<float>(texH), std::clamp(shownW / rw, 1.0f, 4.0f),
                               std::clamp(static_cast<float>(texH) / rh, 1.0f, 4.0f)};
        auto quad = [&](float dx, float dy, uint64_t state, uint32_t rgba) {
            if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
                return;
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
            render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
            const bool flipV = bgfx::getCaps()->originBottomLeft;
            auto put = [&](int i, float x, float y) {
                v[i] = render::Vertex{};
                v[i].x = ox + (x + dx) * sw;
                v[i].y = oy + (y + dy) * sh;
                v[i].z = 0.0f;
                v[i].u = u0 + x * us;
                v[i].v = flipV ? 1.0f - y : y;
                v[i].color = 0xFFFFFFFFu;
            };
            put(0, 0, 0);
            put(1, 1, 0);
            put(2, 1, 1);
            put(3, 0, 0);
            put(4, 1, 1);
            put(5, 0, 1);
            const float colour[4] = {share, share, share, 1.0f};
            bgfx::setUniform(u_blitColor, colour);
            if (down)
                bgfx::setUniform(u_downscale, area);
            bgfx::setTexture(0, s_blitTex, tex,
                             BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | (down ? BGFX_SAMPLER_POINT : 0u));
            bgfx::setVertexBuffer(0, &tvb);
            bgfx::setScissor(rx, ry, rw, rh);
            bgfx::setState(state, rgba);
            AOM_DBG_DRAW(kPresent, state, 6);
            bgfx::submit(kPresent, down ? downscaleProgram : blitProgram);
        };
        if (!merge) {
            quad(0.0f, 0.0f, BGFX_STATE_WRITE_RGB, 0);
            return;
        }
        const int32_t dx =
            static_cast<int32_t>(disp2 & gsp1::DISPLAY_DX_MASK) - static_cast<int32_t>(disp1 & gsp1::DISPLAY_DX_MASK);
        const int32_t dy = static_cast<int32_t>((disp2 >> gsp1::DISPLAY_DY_SHIFT) & gsp1::DISPLAY_DY_MASK) -
                           static_cast<int32_t>((disp1 >> gsp1::DISPLAY_DY_SHIFT) & gsp1::DISPLAY_DY_MASK);
        const uint32_t alp = static_cast<uint32_t>((pmode >> 8) & 0xFF);
        float fx = static_cast<float>(dx) / dw, fy = static_cast<float>(dy) / dh;
        if (scaledFlicker) {
            fx = fx * displayW() / texW;
            fy = fy * displayH() / texH;
        } else {
            fx = fx * w43 / texW;
        }
        if (crop != 0.0f)
            fx = fx * texW / shownW;
        quad(fx, fy, BGFX_STATE_WRITE_RGB, 0);
        if (alp != 0)
            quad(0.0f, 0.0f,
                 BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_FACTOR, BGFX_STATE_BLEND_INV_FACTOR),
                 alp * 0x01010101u);
    }

    static void vpInverse(const float* v, const float* p, float* out) {
        float vp[16];
        bx::mtxMul(vp, v, p);
        bx::mtxInverse(out, vp);
    }
};

inline GsVramBackend& getGsVramBackend() {
    static GsVramBackend instance;
    return instance;
}

}  // namespace kernel
