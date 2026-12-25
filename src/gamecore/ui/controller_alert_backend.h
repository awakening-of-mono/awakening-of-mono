#pragma once
// The controller alert's host side (controller_alert.h). Its PS2 message (which names the
// DUALSHOCK 2 and controller port 1) is replaced by platform-neutral font text in the game's own window,
// sized to the text; with coop the alert also covers player 2's port while player 2 is in play, and the
// message lists the players whose controller is missing.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/text_menu_backend.h"
#include "pause_save_ui_backend.h"

namespace kernel {
int32_t iosPadChkConnect(int32_t padId);
}

namespace gamecore {

namespace controllerAlert {

using ::kernel::ps2mem::ps2ptr;

inline bool playerInPlay(int player) {
    return player == 0 || (::kernel::platform::coopOn() && ::kernel::platform::coop::playerObject(player) != 0u);
}

// A local player's port without a pad. A remote player's pad is on its own machine, never missing here.
inline bool playerMissing(int player) {
    namespace coop = ::kernel::platform::coop;
    return player < coop::kLocalPlayers && coop::isLocal(player) && playerInPlay(player) &&
           ::kernel::iosPadChkConnect(player) == 0;
}

inline std::string playerName(int player) {
    std::string s = pauseSaveText::text("alert_pad_player");
    const std::size_t at = s.find("{n}");
    if (at != std::string::npos)
        s.replace(at, 3, std::string(1, static_cast<char>('1' + player)));
    return s;
}

// The alert's one layer while it is drawn (state 1..5); 0 otherwise.
inline std::uint32_t shownLayer(std::uint32_t menuCls) {
    if (menuCls == 0)
        return 0;
    const std::uint32_t layer = *ps2ptr<std::uint32_t>(menuCls);
    return layer != 0 && (ps2ptr<::manager::SpriteMenuLayer>(layer)->state & ::manager::kSpriteLayerStateMask) != 0
               ? layer
               : 0u;
}

constexpr std::uint32_t kBgPart = 0x7ffd885au;  // "OPTIONS_BG_sizeaffect": the screen dim behind the window

// The part records hidden for one class DRAW (flag 0x800, which spriteMenuDrawLayer skips) and their flags.
struct Hidden {
    static constexpr int kMax = 64;
    int n = 0;
    std::uint32_t rec[kMax] = {};
    std::uint32_t flags[kMax] = {};
    std::uint32_t layer = 0;
    std::uint32_t titleInk = 0xFF9096u, bodyInk = 0xFFFFFFu;
    float cx = 0.0f, cy = -5.0f;  // the game's window centre, layer space
};
inline Hidden& hidden() {
    static Hidden h;
    return h;
}

// A part record's tint as the art's white letters show it (128 = 1.0, clamped).
inline std::uint32_t tintInk(std::uint32_t rec) {
    auto c = [&](std::uint32_t off) {
        const float v = *ps2ptr<float>(rec + off) * 255.0f / 128.0f;
        return static_cast<std::uint32_t>(std::clamp(std::lround(v), 0L, 255L));
    };
    return (c(60) << 16) | (c(64) << 8) | c(68);
}

// The alert's sprite-menu class, resident in play: host popups in play take its window parts.
inline std::uint32_t& menuClass() {
    static std::uint32_t c = 0;
    return c;
}

}  // namespace controllerAlert

// The alert's connection test: port 0 alone in single player (iosPadChkConnect(0), as the binary), and
// port 1 too while player 2 is in play.
// Name invented: not in the binary
inline int32_t controllerAlertConnected() {
    for (int p = 0; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (controllerAlert::playerMissing(p))
            return 0;
    return 1;
}

// Before the alert's class DRAW, with the menu font loaded: hides the layer's message and
// window parts (the screen dim stays), keeping the window's centre and the message's two inks.
// Name invented: not in the binary
inline void controllerAlertHide(std::uint32_t menuCls) {
    namespace ca = controllerAlert;
    namespace mui = ::manager::menuui;
    using ca::ps2ptr;
    ca::Hidden& h = ca::hidden();
    h.n = 0;
    h.layer = 0;
    ca::menuClass() = menuCls;
    const std::uint32_t layer = ca::shownLayer(menuCls);
    if (layer == 0 || !mui::windowParts(menuCls).ok() ||
        mui::textWidth(pauseSaveText::text("alert_pad_title"), ::manager::textRoleLine(::manager::TextRole::Body)) <=
            0.0f)
        return;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) { return *ps2ptr<float>(a); };
    const mui::WindowParts win = mui::windowParts(menuCls);
    const std::uint32_t tl = W(win.e[0]), br = W(win.e[8]);
    h.cx = (F(tl + 0x1C) + F(br + 0x1C)) * 0.5f;
    h.cy = (F(tl + 0x20) + F(br + 0x20)) * 0.5f;
    bool title = false, body = false;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask) &&
                             h.n < ca::Hidden::kMax;
         ++i) {
        const std::uint32_t rec = W(W(layer + 4) + static_cast<std::uint32_t>(i) * 28u);
        if (W(rec + 4) == ca::kBgPart || (W(rec + 16) & ::manager::kMenuPartHidden) != 0)
            continue;
        const bool frame = std::find(std::begin(win.e), std::end(win.e),
                                     W(layer + 4) + static_cast<std::uint32_t>(i) * 28u) != std::end(win.e);
        if (!frame) {
            const bool pink = F(rec + 60) != F(rec + 64);
            if (pink && !title) {
                h.titleInk = ca::tintInk(rec);
                title = true;
            } else if (!pink && !body) {
                h.bodyInk = ca::tintInk(rec);
                body = true;
            }
        }
        h.rec[h.n] = rec;
        h.flags[h.n] = W(rec + 16);
        ++h.n;
        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags = W(rec + 16) | ::manager::kMenuPartHidden;
    }
    h.layer = layer;
}

// After the alert's class DRAW: puts the hidden parts back and draws the message in the game's window, the
// title in the art's title ink and the rest in its body ink, each line centred, the window around them.
// With coop, while the layer is shown the screen stays whole (the split view counts the alert as a frame no
// player is driven, as it does a pause, and comes back kSplitSettleFrames after it), and the message names
// the players whose port reads disconnected; when the message was not hidden they are a line under the game's.
// Name invented: not in the binary
inline void controllerAlertLabel(std::uint32_t menuCls) {
    namespace ca = controllerAlert;
    namespace mui = ::manager::menuui;
    using ca::ps2ptr;
    ca::Hidden& h = ca::hidden();
    for (int k = 0; k < h.n; ++k)
        ps2ptr<::manager::SpriteMenuPartsDef>(h.rec[k])->flags = h.flags[k];
    h.n = 0;
    const std::uint32_t layer = ca::shownLayer(menuCls);
    if (layer == 0)
        return;
    const std::uint32_t st = ps2ptr<::manager::SpriteMenuLayer>(layer)->state & ::manager::kSpriteLayerStateMask;
    const bool coop = ::kernel::platform::coopOn();
    if (coop) {  // to the end of its fade-out too: layer +8 bits 0..3: 1..3 shown, 4 and 5 hiding
        ::kernel::platform::coop::view().hold = 2;
        ::kernel::platform::coop::view().holdPicture = true;
        ::kernel::GsVramBackend::picture().skipStore = true;
    }
    std::vector<std::string> players;
    for (int p = 0; coop && p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (ca::playerMissing(p))
            players.push_back(ca::playerName(p));
    mui::DrawCtx ctx;
    ctx.dl = (ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPriorityShift) &
             ::manager::kSpriteLayerPriorityMask;
    constexpr float kLineH = ::manager::textRoleLine(::manager::TextRole::Body);
    if (h.layer != layer) {
        if (!coop || st >= ::manager::kSpriteLayerFadeOutRequest)
            return;
        float y = 92.0f;
        for (const std::string& name : players) {
            mui::drawText(name, 0.0f, y, kLineH, 0xFFFFFFu, mui::Align::Centre, 1.0f, ctx);
            y += kLineH * 1.4f;
        }
        return;
    }
    h.layer = 0;
    ctx.alpha = std::clamp(ps2ptr<::manager::SpriteMenuLayer>(layer)->fade, 0.0f, 1.0f);
    ctx.window = mui::windowParts(menuCls);
    // Co-op names the players under the title; two missing ask for both controllers.
    const bool list = coop && !players.empty();
    const std::string titleText = pauseSaveText::text(list ? "alert_pad_title_players" : "alert_pad_title");
    const std::string bodyText =
        pauseSaveText::text(players.size() > 1 ? "alert_pad_reconnect_all" : "alert_pad_reconnect");
    std::vector<mui::PopupRow> rows;
    auto row = [&](const std::string& l) {
        mui::PopupRow r{l};
        r.ink = h.bodyInk;
        rows.push_back(r);
    };
    for (const std::string& l : players)
        row(l);
    const std::vector<std::string> body = mui::wrapBalanced(bodyText, mui::kPopupMaxTextW, mui::kPopupBodyLine);
    for (const std::string& l : body)
        row(l);
    if (list)
        rows[players.size()].gap = 6.0f;
    mui::PopupContent at;
    at.placed = true;
    at.cx = ps2ptr<::manager::SpriteMenuLayer>(layer)->posX + h.cx;
    at.cy = ps2ptr<::manager::SpriteMenuLayer>(layer)->posY + savePageLayerYOff(layer) + h.cy;
    mui::drawPopup(titleText, rows, -1, h.titleInk, ctx, mui::kPopupGameBottom, at);
}

}  // namespace gamecore
