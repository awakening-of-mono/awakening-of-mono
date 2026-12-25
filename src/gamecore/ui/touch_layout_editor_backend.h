#pragma once
// Edit Layout, a page of the Options menu's Controls tab: the on-screen
// touch pad (kernel/pad/touch_pad_backend.h) over the game's picture, moved and resized by finger, and a window with
// the size and opacity of all of it.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "../../kernel/pad/touch_pad_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "options_ui_strings.h"

namespace gamecore {
namespace optionsUi {
inline std::string tr(const char* key);  // options_ui_backend.h
}
namespace touchedit {

namespace mui = ::manager::menuui;
namespace tp = ::kernel::touchpad;

// The approved picture's window, in sprite units (its 1600x900 frame's middle 1200 are the 640x448 screen).
constexpr float kX0 = -192.0f, kX1 = 192.0f, kY0 = -99.5f, kY1 = 84.5f;
constexpr float kTitleY = -77.5f, kMoveY = -57.5f, kSizeY = -40.5f, kAllY = -12.0f, kOpacityY = 22.0f, kButtonY = 56.5f;
constexpr float kLabelX = -173.0f, kBarX = -56.0f, kBarW = 171.0f, kValueX = 128.0f;
constexpr float kRestoreX = -44.0f, kDoneX = 85.0f, kRowHalf = 13.0f;
constexpr int kBlocks = 13;

struct State {
    bool open = false;
    int drag = -1;  // the bar held: 0 All Buttons, 1 Opacity
    float restoreHalf = 60.0f, doneHalf = 30.0f;
};
inline State& state() {
    static State s;
    return s;
}

inline void open() {
    tp::releaseAll("editor");
    tp::pad().editing = true;
    tp::pad().selected = -1;
    state() = State{};
    state().open = true;
}
inline void close() {
    if (!state().open)
        return;
    state().open = false;
    tp::releaseAll("editor");
    tp::pad().editing = false;
    tp::pad().selected = -1;
    tp::pad().lastTouch = SDL_GetTicks();
}

inline int lowest(int bar) {
    return bar == 0 ? tp::kAllSizeMin : tp::kOpacityMin;
}
inline int highest(int bar) {
    return bar == 0 ? tp::kAllSizeMax : tp::kOpacityMax;
}
inline int& value(int bar) {
    return bar == 0 ? tp::pad().layout.size : tp::pad().layout.opacity;
}

// One frame of input; true when the page is done.
inline bool input(const mui::MenuInput& in) {
    State& s = state();
    const float barY[2] = {kAllY, kOpacityY};
    for (const float y : barY)
        tp::menuItem(kBarX - 8.0f, y - kRowHalf, kBarX + kBarW + 8.0f, y + kRowHalf);
    tp::menuItem(kRestoreX - s.restoreHalf, kButtonY - kRowHalf, kRestoreX + s.restoreHalf, kButtonY + kRowHalf);
    tp::menuItem(kDoneX - s.doneHalf, kButtonY - kRowHalf, kDoneX + s.doneHalf, kButtonY + kRowHalf);
    if (in.back || in.start) {
        mui::playSound("SeList_cancel");
        return true;
    }
    if (in.mouseValid && in.mousePressed) {
        for (int k = 0; k < 2; ++k)
            if (std::fabs(in.mouseY - barY[k]) <= kRowHalf && in.mouseX >= kBarX - 8.0f &&
                in.mouseX <= kBarX + kBarW + 8.0f)
                s.drag = k;
        if (std::fabs(in.mouseY - kButtonY) <= kRowHalf) {
            if (std::fabs(in.mouseX - kDoneX) <= s.doneHalf) {
                mui::playSound("SeList_decide");
                return true;
            }
            if (std::fabs(in.mouseX - kRestoreX) <= s.restoreHalf) {
                tp::restoreLayout();
                mui::playSound("SeList_decide");
            }
        }
    }
    if (s.drag >= 0 && in.mouseDown) {
        const int lo = lowest(s.drag), hi = highest(s.drag);
        const float t = std::clamp((in.mouseX - kBarX) / kBarW, 0.0f, 1.0f);
        const int v = std::clamp(5 * static_cast<int>(std::lround((lo + t * (hi - lo)) / 5.0f)), lo, hi);
        if (v != value(s.drag)) {
            value(s.drag) = v;
            mui::playSound("SeList_cursor");
        }
    } else if (s.drag >= 0) {
        s.drag = -1;
        tp::saveLayout();
    }
    return false;
}

inline void draw(const mui::DrawCtx& base, std::uint32_t titleInk, std::uint32_t ink) {
    using ::manager::TextRole;
    State& s = state();
    mui::DrawCtx c = base;
    c.windowBacked = false;
    auto tr = [](const char* key) { return optionsUi::tr(key); };
    mui::drawWindow(kX0, kY0, kX1, kY1, c.window, ink, c);
    const float title = ::manager::textRoleLine(TextRole::Title), body = mui::kPopupBodyLine;
    mui::drawText(tr("title_touch_layout"), 0.0f, kTitleY, title, ink, mui::Align::Centre, 1.0f, c);
    mui::drawText(tr("touch_edit_move"), 0.0f, kMoveY, body, titleInk, mui::Align::Centre, 0.9f, c);
    mui::drawText(tr("touch_edit_size"), 0.0f, kSizeY, body, titleInk, mui::Align::Centre, 0.9f, c);
    const char* const label[2] = {"touch_edit_all", "touch_edit_opacity"};
    for (int k = 0; k < 2; ++k) {
        const float y = k == 0 ? kAllY : kOpacityY;
        const int lo = lowest(k), hi = highest(k), v = value(k);
        mui::drawText(tr(label[k]), kLabelX, y, title, ink, mui::Align::Left, 1.0f, c);
        mui::drawLevelBar(c.levelBar, kBarX, y, kBlocks, (v - lo) * (kBlocks - 1) / (hi - lo), 1.0f, 0.4f, c, kBarW);
        mui::drawText(std::to_string(v) + "%", kValueX, y, title, ink, mui::Align::Left, 1.0f, c);
    }
    const std::string restore = tr("legend_restore_defaults"), done = tr("touch_edit_done");
    s.restoreHalf = std::max(20.0f, mui::textWidth(restore, title) * 0.5f + 8.0f);
    s.doneHalf = std::max(20.0f, mui::textWidth(done, title) * 0.5f + 8.0f);
    mui::drawText(restore, kRestoreX, kButtonY, title, ink, mui::Align::Centre, 1.0f, c);
    mui::drawText(done, kDoneX, kButtonY, title, ink, mui::Align::Centre, 1.0f, c);
}

}  // namespace touchedit
}  // namespace gamecore
