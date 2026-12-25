#pragma once
// The title menu's bottom line (PC upgrade, setting options_ui): AOM_TITLE_CREDIT (CMakeLists.txt), the version, the
// author and a short copyright, in place of the game's copyright note: in the note's face (the shared pack's font),
// size and colour, on its baseline, fading with it, its right end the mirror of the menu rows' left edge. The note's
// cells draw only in a pass whose line could not be drawn.
#include <algorithm>
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include <cstdint>
#include <memory>

#include "../../kernel/platform/version_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/title_polish_backend.h"

namespace gamecore {

// Before the title's sprite-menu draw: collect the note's cells.
// Name invented: not in the binary
inline void titleVersionBegin() {
    ::manager::titlepolish::NoteSeen& n = ::manager::titlepolish::noteSeen();
    n.serial = 0;
    n.open = ::manager::titlepolish::enabled();
    n.replaced = std::make_shared<bool>(false);
}

// The line's right end, sprite x (0 is the middle of the 4:3 picture, -256 its left edge): the title rows' letters
// start at -221.3, and the pen ends 1.1 after the last letter's ink.
inline constexpr float kTitleLineRight = 221.3f + 1.1f;

// After it: the line in the place of the note the draw recorded, on the display list of the menu's layer
// (its 0x44-byte record).
// Name invented: not in the binary
inline void titleVersionDraw(std::uint32_t layer) {
    namespace mui = ::manager::menuui;
    namespace tp = ::manager::titlepolish;
    tp::NoteSeen& n = tp::noteSeen();
    const bool seen = n.open && n.serial != 0;
    n.open = false;
    if (!seen || n.alpha <= 0.0f || n.texH <= 0)
        return;
    const ::manager::TextPack* pack = ::manager::textPack(::manager::textmenu::kShared);
    if (!pack)
        return;
    const auto cap = pack->capLine.find(tp::kCopyrightPage);
    const std::string& font = pack->menuFont.empty() ? pack->font : pack->menuFont;
    const float capRatio = ::manager::textLineCapRatio(font), ascent = ::manager::textAscentRatio(font);
    if (cap == pack->capLine.end() || capRatio <= 0.0f || ascent <= 0.0f)
        return;
    const float perTexel = (n.y1 - n.y0) / static_cast<float>(n.texH);
    const float lineH = cap->second.first * perTexel * capRatio;
    const float baseline = n.y0 + cap->second.second * perTexel;
    auto clampByte = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.0f, 255.0f)); };
    static std::uint32_t s_art = 0xFFFFFF, s_page = 0;
    const std::uint32_t page = ::manager::textmenu::residentForHash(tp::kCopyrightPage);
    if (page != s_page) {
        s_page = page;
        s_art = ::manager::textmenu::inkOf(page, 0, 1, 128, 14);
    }
    const std::uint32_t art = s_art;
    const std::uint32_t ink = (clampByte(((art >> 16) & 0xFF) * n.r / 128.0f) << 16) |
                              (clampByte(((art >> 8) & 0xFF) * n.g / 128.0f) << 8) |
                              clampByte((art & 0xFF) * n.b / 128.0f);
    mui::DrawCtx ctx;
    ctx.dl = layer != 0 ? (::kernel::ps2mem::ps2ptr<const ::manager::SpriteMenuLayer>(layer)->state >>
                           ::manager::kSpriteLayerPriorityShift) &
                              ::manager::kSpriteLayerPriorityMask
                        : 4u;
    const float y = baseline + lineH * 0.5f - lineH * ascent;
    *n.replaced = mui::drawText(AOM_TITLE_CREDIT, kTitleLineRight, y, lineH, ink, mui::Align::Right,
                                std::min(n.alpha, 1.0f), ctx, ::manager::textmenu::kShared) > 0.0f;
}

}  // namespace gamecore
