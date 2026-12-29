// Co-op player markers (PC upgrade, setting player_markers; no PS2 equivalent, user 2026-11-15): each split half
// marks every other player with the menu option arrow in that player's colour. The local source fills the player
// list from the co-op player objects; the renderer draws only from that list, through the half's camera context.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <SDL.h>
#include "coop_down.h"
#include "net_puppet.h"
#include "../../gamecore/boss/coop_colossus_target_backend.h"
#include "../../gamecore/ui/boss_rush_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/player_markers_backend.h"
#include "../../kernel/render/gs_path1_backend.h"
#include "../../manager/camera/camera_context_struct.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/sprite_remaster_backend.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace manager {
inline CameraContext* iosgluGetCameraContext();  // render/gl_state.h
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId,
                                       int32_t flags);  // motion/motion_frame_info.h
}

namespace gamecore {

inline float getDemoBarFade();  // demo/demo_bar.h

namespace playerMarkers {

namespace coop = ::kernel::platform::coop;
namespace mk = ::kernel::platform::markers;
namespace mui = ::manager::menuui;

// CHOICE, measured on screen: units from the head joint (at the eyes) up to the top of the hair. The layout
// position is at the waist, 0.3 units under the head joint, not at the feet.
inline constexpr float kHeadTop = 0.15f;

inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_PLAYER_MARKERS");
        return v && *v && *v != '0';
    }();
    return on;
}

// The player's head joint in world space, as the water check reads it (SCRGetCharNodePos on
// SkelFocusDef_PLAYER_HEAD); false when the character has no such node.
inline bool headJoint(std::uint32_t obj, float* out) {
    const std::int32_t node = static_cast<std::int32_t>(::kernel::xff_import::importedRecordField(
        "SkelFocusDef_PLAYER_HEAD", offsetof(::manager::SkelFocusDef, focusNode)));
    if (node == 0 || ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)) == nullptr)
        return false;
    alignas(16) float quat[4], pos[4];
    ::manager::GetMotionNodeQuaternionPos(quat, pos, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(obj)),
                                          node, 1);
    out[0] = pos[0];
    out[1] = pos[1];
    out[2] = pos[2];
    return std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]);
}

// The local co-op source: one entry per player slot, from the registered player objects.
inline void fillLocal(mk::List& l) {
    l.entries.clear();
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        mk::Entry e;
        e.id = p;
        e.rgb = mk::inkOf(aom_netInkOf(p));
        // Online: the remote player's network slot, until the session's nicknames reach the game.
        if (coop::isRemote(p))
            if (const int slot = net_puppet::netSlotOf(p); slot >= 0)
                e.label = "P" + std::to_string(slot + 1);
        const std::uint32_t obj = coop::downPlayerObject(p);
        if (obj != 0 && coopObjPos(obj, e.pos) && headJoint(obj, e.head)) {
            e.head[1] += kHeadTop;
            e.state = coop::isDown(p) ? mk::State::Downed : mk::State::Alive;
        }
        l.entries.push_back(std::move(e));
    }
}

inline const mk::List& refreshed() {
    mk::List& l = mk::list();
    const std::uint32_t frame = ::kernel::getGsPath1Backend().frameNo;
    if (l.frame != frame) {
        if (mk::source() != nullptr)
            mk::source()(l);
        else
            fillLocal(l);
        l.frame = frame;
    }
    return l;
}

// A world point through the live camera context's view-clip-screen matrix (as spriteweaponsight projects its
// reticle): sprite coordinates (the display's centre at 0) and w; w <= 0 behind the camera.
struct Projected {
    float x = 0.0f, y = 0.0f, w = 0.0f;
};
inline bool project(const float* p, Projected& out) {
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    if (ctx == nullptr)
        return false;
    const float* const m = ctx->matrix660;
    float v[4];
    for (int i = 0; i < 4; ++i)
        v[i] = m[i] * p[0] + m[4 + i] * p[1] + m[8 + i] * p[2] + m[12 + i];
    out.w = v[3];
    const float w = std::abs(v[3]) < 1e-6f ? 1e-6f : v[3];
    out.x = v[0] / w - 2048.0f;
    out.y = v[1] / w - 2048.0f;
    return true;
}

// Sizes in host pixels at a 960-line window, scaled with the window's height.
inline constexpr float kRefLines = 960.0f;
inline constexpr float kTexelPx = 2.4f;  // the arrow's 7 x 9 texels: about 17 x 22 px
inline constexpr float kEdgeInsetPx = 28.0f;
inline constexpr float kHeadGapPx = 4.0f;  // between the head point and the arrow's tip
inline constexpr float kLabelPx = 19.0f;
inline constexpr float kLabelGapPx = 4.0f;
inline constexpr float kAlpha = 0.9f;
inline constexpr std::uint32_t kShadowInk = 0x1B1B1Bu;
inline constexpr std::uint32_t kLabelInk = 0xF2F2F2u;
// CHOICE: the head arrow's distance fade, in units from the viewer: full size and opacity to kNear, kFarScale and
// kFarAlpha of them from kFar; none within kBesideIn, full again from kBesideOut (the revive range is 2.5; the
// waist-to-head-joint span is 0.3).
inline constexpr float kNear = 8.0f, kFar = 60.0f, kFarScale = 0.6f, kFarAlpha = 0.5f;
inline constexpr float kBesideIn = 1.0f, kBesideOut = 2.0f;
inline constexpr float kBlinkPeriod = 1.0f;
// Shape_arrow_1dcef97f's canvas is 15 x 14 texels; the arrow's box 4..11 x 2..11 points along +x, its tip at 11.
inline constexpr float kCanvasW = 15.0f, kCanvasH = 14.0f, kPivotX = 7.5f, kPivotY = 6.5f, kTipX = 11.0f;

// The half being drawn: host pixels about the display's centre.
struct Frame {
    mui::DisplayMap dm;
    float k = 1.0f;                    // host pixels per reference pixel
    float halfW = 0.0f, halfH = 0.0f;  // the shown columns and lines each side of the centre
};

inline bool frameOf(Frame& f) {
    if (!mui::displayMap(f.dm))
        return false;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    const float side = gsv.frame43W() > 0.0f ? gsv.hudSideExtra() * f.dm.fbW / gsv.frame43W() : 0.0f;
    f.k = f.dm.vh / kRefLines;
    f.halfW = (f.dm.fbW * 0.5f + side) * f.dm.sx();
    f.halfH = f.dm.fbH * 0.5f * f.dm.sy();
    return f.k > 0.0f;
}

// The arrow's centre at (x, y), pointing at angle a (radians, y down), over its drop shadow.
inline void drawArrow(const Frame& f, bgfx::TextureHandle tex, float x, float y, float a, float scale,
                      std::uint32_t rgb, float alpha) {
    const float t = kTexelPx * f.k * scale;
    const float c = std::cos(a), s = std::sin(a);
    const float ux[4] = {0.0f, kCanvasW, kCanvasW, 0.0f}, uy[4] = {0.0f, 0.0f, kCanvasH, kCanvasH};
    const float shadow = std::max(1.0f, std::round(f.k));
    for (int pass = 0; pass < 2; ++pass) {
        const float o = pass == 0 ? shadow : 0.0f;
        const std::uint32_t ink = pass == 0 ? kShadowInk : rgb;
        float quad[8];
        for (int i = 0; i < 4; ++i) {
            const float lx = (ux[i] - kPivotX) * t, ly = (uy[i] - kPivotY) * t;
            quad[2 * i] = (x + o + lx * c - ly * s) / f.dm.sx();
            quad[2 * i + 1] = (y + o + lx * s + ly * c) / f.dm.sy();
        }
        ::manager::Sprite spr = mui::quadSprite(alpha);
        spr.red = static_cast<std::uint8_t>(((ink >> 16) & 0xFFu) * 128u / 255u);
        spr.green = static_cast<std::uint8_t>(((ink >> 8) & 0xFFu) * 128u / 255u);
        spr.blue = static_cast<std::uint8_t>((ink & 0xFFu) * 128u / 255u);
        ++::manager::getSpriteBackend().autofitExempt;
        ::kernel::iosDlPushLayer(static_cast<std::int32_t>(mui::DrawCtx{}.dl) + 25);
        ::manager::getSpriteBackend().draw(spr, tex, quad);
        ::kernel::iosDlPopLayer();
        --::manager::getSpriteBackend().autofitExempt;
    }
}

enum class Side { Head, Left, Right, Top, Bottom };

// The label beside the arrow centred at (x, y): above a head arrow, on the inner side of an edge arrow.
inline void drawLabel(const Frame& f, const std::string& label, float x, float y, Side side, float scale, float alpha) {
    if (label.empty())
        return;
    const mui::DrawCtx ctx;
    const float lineH = kLabelPx * f.dm.fbH / kRefLines;
    const float arrow = (kTipX - kPivotX + 1.0f) * kTexelPx * f.k * scale;
    const float gap = kLabelGapPx * f.k, textH = kLabelPx * f.k * 1.5f;
    mui::Align align = mui::Align::Centre;
    float tx = x, ty = y;
    switch (side) {
    case Side::Head:
    case Side::Bottom:
        ty = y - arrow - gap - textH * 0.5f;
        break;
    case Side::Top:
        ty = y + arrow + gap + textH * 0.5f;
        break;
    case Side::Left:
        tx = x + arrow + gap;
        align = mui::Align::Left;
        break;
    case Side::Right:
        tx = x - arrow - gap;
        align = mui::Align::Right;
        break;
    }
    const float o = std::max(1.0f, std::round(f.k));
    mui::drawText(label, (tx + o) / f.dm.sx(), (ty + o) / f.dm.sy(), lineH, kShadowInk, align, alpha, ctx);
    mui::drawText(label, tx / f.dm.sx(), ty / f.dm.sy(), lineH, kLabelInk, align, alpha, ctx);
}

// Each viewer's blink clock, stepped on that viewer's own pass.
inline float (&blinkClocks()) [mk::kMaxMarkers] {
    static float s[mk::kMaxMarkers] = {};
    return s;
}

// One line the first time a viewer's half shows an entry each way.
inline void noteDrawn(int viewer, int id, int kind, float x, float y) {
    static std::uint64_t s_seen = 0;
    static const char* const kKinds[3] = {"above the head", "on the edge", "behind (bottom edge)"};
    const std::uint64_t bit = 1ull << ((viewer & 3) * 16 + (id & 3) * 4 + kind);
    if ((s_seen & bit) != 0)
        return;
    s_seen |= bit;
    SDL_Log("[player-markers] frame %u: player %d's half marks player %d %s at (%.0f, %.0f) px from its centre",
            ::kernel::getGsPath1Backend().frameNo, viewer + 1, id + 1, kKinds[kind], x, y);
}

inline float smooth01(float a, float b, float v) {
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// The half of `viewer`, whose camera context is live: every other shown entry's arrow.
inline void draw(const mk::List& l, int viewer) {
    Frame f;
    if (!frameOf(f))
        return;
    const bgfx::TextureHandle tex =
        ::manager::spriteremaster::pieceFor(::manager::spriteremaster::Shape_arrow_1dcef97f);
    if (!bgfx::isValid(tex))
        return;
    float& clock = blinkClocks()[std::clamp(viewer, 0, mk::kMaxMarkers - 1)];
    if (!coop::view().otherView)
        clock = std::fmod(clock + gcGlobal()->gameDelta * coop::hudDtScale(), kBlinkPeriod);
    const bool blinkShown = clock < kBlinkPeriod * 0.5f;
    const mk::Entry* self = nullptr;
    for (const mk::Entry& e : l.entries)
        if (e.id == viewer && e.state != mk::State::Hidden)
            self = &e;
    const float ex = f.halfW - kEdgeInsetPx * f.k, ey = f.halfH - kEdgeInsetPx * f.k;
    constexpr float kDown = 1.5707964f;
    for (const mk::Entry& e : l.entries) {
        if (e.id == viewer || e.state == mk::State::Hidden || (e.state == mk::State::Downed && !blinkShown))
            continue;
        Projected h;
        if (!project(e.head, h))
            continue;
        if (diag()) {
            // AOM_DIAG_PLAYER_MARKERS: the layout position in the entry's colour and the head point white.
            Projected p;
            project(e.pos, p);
            const mui::DrawCtx ctx;
            const auto dot = [&](const Projected& q, std::uint32_t rgb) {
                if (q.w > 0.0f)
                    mui::drawFill(q.x - 2.0f, q.y - 2.0f, q.x + 2.0f, q.y + 2.0f, rgb, 1.0f, ctx);
            };
            dot(p, e.rgb);
            dot(h, 0xFFFFFFu);
            static std::uint32_t s_n[mk::kMaxMarkers] = {};
            if (s_n[viewer & 3]++ % 30u == 0u)
                SDL_Log("[player-markers] diag frame %u viewer %d player %d: pos (%.2f, %.2f, %.2f) head (%.2f, %.2f, "
                        "%.2f) -> screen y pos %.1f head %.1f (w %.2f), %.2f from the viewer",
                        ::kernel::getGsPath1Backend().frameNo, viewer + 1, e.id + 1, e.pos[0], e.pos[1], e.pos[2],
                        e.head[0], e.head[1], e.head[2], p.y, h.y, h.w,
                        self ? std::sqrt((e.pos[0] - self->pos[0]) * (e.pos[0] - self->pos[0]) +
                                         (e.pos[1] - self->pos[1]) * (e.pos[1] - self->pos[1]) +
                                         (e.pos[2] - self->pos[2]) * (e.pos[2] - self->pos[2]))
                             : -1.0f);
        }
        const float px = h.x * f.dm.sx(), py = h.y * f.dm.sy();
        if (h.w > 0.0f && std::abs(px) <= ex && std::abs(py) <= ey) {
            float d = kNear;
            if (self != nullptr) {
                const float dx = e.pos[0] - self->pos[0], dy = e.pos[1] - self->pos[1], dz = e.pos[2] - self->pos[2];
                d = std::sqrt(dx * dx + dy * dy + dz * dz);
            }
            const float far = std::clamp((d - kNear) / (kFar - kNear), 0.0f, 1.0f);
            const float scale = 1.0f + (kFarScale - 1.0f) * far;
            const float alpha = kAlpha * (1.0f + (kFarAlpha - 1.0f) * far) * smooth01(kBesideIn, kBesideOut, d);
            if (alpha <= 0.01f)
                continue;
            const float y = py - kHeadGapPx * f.k - (kTipX - kPivotX) * kTexelPx * f.k * scale;
            drawArrow(f, tex, px, y, kDown, scale, e.rgb, alpha);
            noteDrawn(viewer, e.id, 0, px, y);
            drawLabel(f, e.label, px, y, Side::Head, scale, alpha);
            continue;
        }
        float x, y, a;
        Side side;
        if (h.w <= 0.0f) {
            x = std::clamp(-px, -ex, ex);
            y = ey;
            a = kDown;
            side = Side::Bottom;
        } else {
            const float tx = px != 0.0f ? ex / std::abs(px) : 1e9f, ty = py != 0.0f ? ey / std::abs(py) : 1e9f;
            const float t = std::min(tx, ty);
            x = px * t;
            y = py * t;
            a = std::atan2(py, px);
            side = tx <= ty ? (px < 0.0f ? Side::Left : Side::Right) : (py < 0.0f ? Side::Top : Side::Bottom);
        }
        drawArrow(f, tex, x, y, a, 1.0f, e.rgb, kAlpha);
        noteDrawn(viewer, e.id, h.w <= 0.0f ? 2 : 1, x, y);
        drawLabel(f, e.label, x, y, side, 1.0f, kAlpha);
    }
}

inline bool shown() {
    return mk::enabled() && ::kernel::platform::coopOn() && (coop::view().split || coop::localPlayers() < 2) &&
           gcGlobal()->pauseGame == 0 && getDemoBarFade() >= 0.99f && ::gameflowState() == 0 &&
           bossRush::resultsFrames() < 0 && bossRush::pictureFrames() < 0;
}

}  // namespace playerMarkers

// aom_coopDownHud, once per half in that half's view player's context.
inline void aom_playerMarkersHud() {
    namespace pm = playerMarkers;
    if (!pm::shown())
        return;
    const ::kernel::platform::coop::ViewCameraScope camera;
    pm::draw(pm::refreshed(), ::kernel::platform::coop::viewPlayer());
}

}  // namespace gamecore
