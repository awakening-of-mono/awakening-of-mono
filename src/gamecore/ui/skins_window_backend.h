#pragma once
// The Skins window (PC upgrade, setting skins): Agro's
// coat and the rider's look, from a host row of the pause list, laid out as the grouped Item menu
// (ui/item_menu_backend.h). Only earned skins are rows; a group with only its default is not shown, and the entry
// shows only once something is earned. A coat goes through the coat writer (link/bridges/agro_coat.h); a look is
// riderLookChoice, in force once the pause closes (link/bridges/skins_live_look.h), and kept in the save's
// character.dat record.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <SDL.h>

#include "../../kernel/io/skins_backend.h"
#include "../../kernel/platform/horse_colour_backend.h"
#include "../../kernel/platform/net_online_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "pause_save_ui_backend.h"
#include "colossus_records_backend.h"
#include "skins_record_backend.h"

namespace gamecore {

inline bool aom_skinsCoatEarned(int c);  // link/bridges/agro_coat.h
inline int aom_skinsCoatShown();
inline bool aom_skinsCoatChoose(int c);
inline int aom_coopMenuPlayer();  // link/bridges/coop_second_pair.h
inline bool aom_coopSecondFromPack();
inline std::string coopCharacter(int player);  // link/bridges/coop_character.h
inline void aom_coopSecondLookPrepare();
inline bool aom_netInHub();  // link/bridges/net_world.h

namespace skinsWindow {

namespace mui = ::manager::menuui;
using itemMenu::kGlyph;
using itemMenu::kGlyphGap;
using itemMenu::kGroupGap;
using itemMenu::kPitch;

enum Group { kEnter, kCharacter, kAgro, kRider };
// agro_coat::Coat's order.
constexpr int kNormal = 0, kBrown = 1, kWhite = 2, kIco = 3;
inline const char* const kCoatRow[] = {"skins_coat_normal", "skins_coat_brown", "skins_coat_white", "skins_coat_ico"};
inline const char* const kCoatLine[] = {"skins_line_coat_normal", "skins_line_coat_brown", "skins_line_coat_white",
                                        "skins_line_coat_ico"};
inline const char* const kCoatEarn[] = {nullptr, "skins_earn_coat_brown", "skins_earn_coat_white",
                                        "skins_earn_coat_ico"};
// The looks, story first; the code names are kernel::kRiderLooks'.
inline const char* const kLookCode[] = {"", "clean", "corrupted"};

struct Row {
    Group group = kAgro;
    int value = 0;  // a coat, or a look's index in kLookCode
    bool ticked = false;
    std::string name, line, earn;
};

struct Page {
    bool open = false, ready = false;
    void (*closed)() = nullptr;
    float t = 0.0f, closeAt = -1.0f;
    int sel = 0;
    mui::MenuInputReader reader;
    std::vector<Row> rows;
    std::vector<mui::MouseRow> rects;
};
inline Page& page() {
    static Page p;
    return p;
}

inline std::string text(const std::string& key) {
    return pauseSaveText::text(key.c_str());
}

// The rider rows are player 2's own: P2's pause in a co-op pair of two characters (P2 from the P2 pack), whose look
// is riderLookChoiceP2.
inline bool secondRider() {
    return aom_coopMenuPlayer() == 1 && aom_coopSecondFromPack();
}

inline std::string& lookChoice() {
    return secondRider() ? ::kernel::riderLookChoiceP2() : ::kernel::riderLookChoice();
}

// The rider rows' character's key (skins_record's) and whether the lines say she.
inline std::string character() {
    return skins_record::keyOf(secondRider() ? coopCharacter(1) : ::kernel::nicoOverlay().character);
}
inline bool she() {
    return character() != "wander";
}

inline bool lookEarned(int look) {
    const std::string c = character();
    return look == 0 || (look == 1 ? skins_record::untouchedUnlocked(c) : skins_record::possessedUnlocked(c));
}

// Online Agro has colours in place of coats: every player sees them, whatever a save has earned.
inline bool online() {
    return ::kernel::platform::onlineOn() && aom_coopMenuPlayer() == 0;
}
inline bool agroShown() {
    return online() || aom_skinsCoatEarned(kBrown) || aom_skinsCoatEarned(kWhite) || aom_skinsCoatEarned(kIco);
}
inline bool riderShown() {
    return lookEarned(1) || lookEarned(2);
}

inline int lookInForce() {
    const std::string& c = lookChoice();
    for (int k = 1; k < 3; ++k)
        if (c == kLookCode[k])
            return k;
    return 0;
}

inline std::vector<Row> buildRows() {
    std::vector<Row> rows;
    if (aom_netInHub()) {
        Row r;
        r.group = kEnter;
        r.name = text("online_hub_enter");
        r.line = text("online_hub_line");
        rows.push_back(std::move(r));
    }
    if (online() && ::kernel::net::onlineMonoReady()) {
        static const char* const kNames[] = {"wander", "mono"};
        for (int c = 0; c < 2; ++c) {
            Row r;
            r.group = kCharacter;
            r.value = c;
            r.ticked = ::kernel::net::onlineLook().character == c;
            r.name = characterName(kNames[c]);
            r.line = text("online_character_line");
            rows.push_back(std::move(r));
        }
    }
    if (online()) {
        const int shown = ::kernel::net::onlineLook().horseColour;
        for (int c = 0; c < ::kernel::platform::kHorseColourCount; ++c) {
            Row r;
            r.group = kAgro;
            r.value = c;
            r.ticked = shown == c;
            r.name = text(std::string("horse_colour_") + ::kernel::platform::kHorseColours[c].key);
            r.line = text("horse_colour_line");
            rows.push_back(std::move(r));
        }
    } else if (agroShown()) {
        const int shown = aom_skinsCoatShown();
        for (int c = kNormal; c <= kIco; ++c) {
            if (!aom_skinsCoatEarned(c))
                continue;
            Row r;
            r.group = kAgro;
            r.value = c;
            r.ticked = shown == c;
            r.name = text(kCoatRow[c]);
            r.line = text(kCoatLine[c]);
            if (kCoatEarn[c] != nullptr)
                r.earn = text(kCoatEarn[c]);
            rows.push_back(std::move(r));
        }
    }
    if (riderShown()) {
        const std::string g = she() ? "_she" : "_he";
        const int inForce = lookInForce();
        for (int k = 0; k < 3; ++k) {
            if (!lookEarned(k))
                continue;
            Row r;
            r.group = kRider;
            r.value = k;
            r.ticked = inForce == k;
            r.name = text(k == 0 ? std::string("skins_look_story") : "skins_look_" + std::string(kLookCode[k]) + g);
            r.line = text(k == 2 ? std::string("skins_line_corrupted")
                                 : "skins_line_" + std::string(k == 0 ? "story" : "clean") + g);
            if (k > 0)
                r.earn = text(k == 1 ? "skins_earn_clean" : "skins_earn_corrupted");
            rows.push_back(std::move(r));
        }
    }
    return rows;
}

inline std::string groupHead(Group g) {
    return g == kEnter       ? text("online_hub_title")
           : g == kCharacter ? text("ng_character")
           : g == kAgro      ? text("skins_group_agro")
                             : characterName(character());
}

// The row's pick: a coat through the coat writer, a look as the chosen look, its folder built or started now. A look
// comes into force once the pause closes, riding and climbing included (link/bridges/skins_live_look.h), and is the
// next save's.
inline void decide(const Row& r) {
    mui::playSound("SeList_decide");
    if (r.ticked)
        return;
    if (r.group == kEnter) {
        ::kernel::net::onlineEnterWorld();
        page().closeAt = page().t;
        return;
    }
    if (r.group == kCharacter) {
        ::kernel::net::OnlineLook look = ::kernel::net::onlineLook();
        look.character = static_cast<std::uint8_t>(r.value);
        ::kernel::net::onlineChooseLook(look);
        return;
    }
    if (r.group == kAgro && online()) {
        ::kernel::net::OnlineLook look = ::kernel::net::onlineLook();
        look.horseColour = static_cast<std::uint8_t>(r.value);
        ::kernel::net::onlineNoteLook(look);
        return;
    }
    if (r.group == kAgro) {
        aom_skinsCoatChoose(r.value);
        SDL_Log("[skins] window: coat %d chosen", r.value);
        return;
    }
    const std::string look = kLookCode[r.value];
    if (secondRider()) {
        ::kernel::riderLookChoiceP2() = look;
        ::kernel::platform::SettingsBackend::get().save("rider_look_p2", look.empty() ? std::string("story") : look);
        aom_coopSecondLookPrepare();
        SDL_Log("[skins] window: player 2's rider look %s chosen for %s (pause), in force in play",
                look.empty() ? "story" : look.c_str(), character().c_str());
        return;
    }
    ::kernel::riderLookChoice() = look;
    ::kernel::platform::SettingsBackend::get().save("rider_look", look.empty() ? std::string("story") : look);
    ::kernel::riderLookPrepare();
    SDL_Log("[skins] window: rider look %s chosen for %s", look.empty() ? "story" : look.c_str(), character().c_str());
}

inline void input(Page& p) {
    const mui::MenuInput in = p.reader.poll(false);
    p.t += records::frameStep();
    if (p.closeAt >= 0.0f) {
        if (p.t - p.closeAt < records::kPopOut)
            return;
        p.open = false;
        if (p.closed != nullptr)
            p.closed();
        return;
    }
    p.rows = buildRows();
    if (p.rows.empty()) {
        p.closeAt = p.t;
        return;
    }
    p.sel = std::clamp(p.sel, 0, static_cast<int>(p.rows.size()) - 1);
    if (!p.ready) {
        p.ready = p.t >= records::kPopIn || in.back || in.confirm;
        return;
    }
    int hover = -1;
    for (std::size_t k = 0; k < p.rects.size(); ++k) {
        const mui::MouseRow& rc = p.rects[k];
        ::kernel::touchpad::menuItem(rc.x0, rc.y0, rc.x1, rc.y1);
        if (in.mouseX >= rc.x0 && in.mouseX <= rc.x1 && in.mouseY >= rc.y0 && in.mouseY <= rc.y1)
            hover = static_cast<int>(k);
    }
    if (in.mouseValid && in.mouseMoved && hover >= 0 && hover != p.sel) {
        p.sel = hover;
        mui::playSound("SeList_cursor");
    }
    auto& m = ::kernel::platform::hostMenuMouse();
    int dir = in.up ? -1 : in.down ? 1 : 0;
    if (m.wheel != 0 && hover >= 0) {
        dir = m.wheel > 0 ? -1 : 1;
        m.wheel += m.wheel > 0 ? -1 : 1;
    }
    if (dir != 0) {
        const int n = static_cast<int>(p.rows.size());
        p.sel = (p.sel + n + dir) % n;
        mui::playSound("SeList_cursor");
    }
    if (in.confirm || (in.mousePressed && hover >= 0 && hover == p.sel)) {
        decide(p.rows[static_cast<std::size_t>(p.sel)]);
        p.rows = buildRows();
        return;
    }
    if (in.back || m.rightPressed) {
        mui::playSound("SeList_cancel");
        p.closeAt = p.t;
    }
}

// The Item menu's layout: the list window, then the panel to its right with the row's line and, in the quote ink,
// how it was earned.
inline void draw(Page& p, const mui::DrawCtx& base, std::uint32_t ink) {
    using namespace itemMenu;
    if (p.rows.empty())
        return;
    const records::PopMotion motion = records::popMotion(p.t, p.closeAt);
    if (motion.alpha <= 0.0f)
        return;
    mui::DrawCtx ctx = base;
    ctx.alpha *= motion.alpha;
    ctx.windowBacked = true;  // opaque over the pause list behind
    const std::string lang = mui::menuTextLanguage();

    float nameW = 0.0f, headW = 0.0f, panelOuterMax = 0.0f;
    for (const Row& r : p.rows)
        nameW = std::max(nameW, mui::textWidth(r.name, kRowLine, lang));
    for (const Group g : {kEnter, kCharacter, kAgro, kRider})
        headW = std::max(headW, mui::textWidth(groupHead(g), kHeadLine, lang));
    const float rowLeft = kPopupListCursorRoom + kGlyph + kGlyphGap;
    const float listW = std::ceil(2.0f * kPopupMarginX + std::max(rowLeft + nameW, headW));
    float textCap = std::min(kPanelMaxText, kDisplayW - listW - kPanelGap - 2.0f * kPopupMarginX);
    textCap = std::max(textCap, kPanelMinText);
    // The panel hugs its lines: a block wider than the cap wraps into balanced lines narrower than the cap, and once
    // the line wraps the earn line wraps to its width, so neither leaves the other a gap.
    auto panelTextW = [&](const Row& r) {
        const float lineW = mui::textBlockWidth(r.line, textCap, kEffectLine, lang);
        const bool wrapped = mui::textWidth(r.line, kEffectLine, lang) > lineW;
        const float earnCap = wrapped ? std::max(lineW, kPanelMinText) : textCap;
        const float earnW = r.earn.empty() ? 0.0f : mui::textBlockWidth(r.earn, earnCap, kQuoteLine, lang);
        return std::clamp(std::max(lineW, earnW), kPanelMinText, textCap);
    };
    for (const Row& r : p.rows)
        panelOuterMax = std::max(panelOuterMax, panelTextW(r) + 2.0f * kPopupMarginX);

    float listH = 2.0f * kPopupMarginY;
    int last = -1;
    for (const Row& r : p.rows) {
        if (r.group != last) {
            listH += kPitch + (last < 0 ? 0.0f : kGroupGap);
            last = r.group;
        }
        listH += kPitch;
    }
    const float x0 = -std::min(kDisplayW, listW + kPanelGap + panelOuterMax) * 0.5f;
    const float y0 = std::max(kTop, std::min(pausePageTop(), pauseSaveUi::kLegendY - kLegendClear - listH));
    const float x1 = x0 + listW, y1 = y0 + listH;
    mui::drawWindow(x0, y0, x1, y1, ctx.window, ink, ctx);

    float fade = 1.0f;
    const float rest = mui::popupRowFades(ctx.window, 1, 0, &fade);
    const float selectedAlpha = mui::selectedRowFade(fade, rest);
    const float restAlpha = rest >= 0.0f && rest < 1.0f ? rest : 0.5f;

    p.rects.assign(p.rows.size(), mui::MouseRow{});
    const float glyphX = x0 + kPopupMarginX + kPopupListCursorRoom;
    float y = y0 + kPopupMarginY;
    last = -1;
    for (std::size_t k = 0; k < p.rows.size(); ++k) {
        const Row& r = p.rows[k];
        if (r.group != last) {
            y += last < 0 ? 0.0f : kGroupGap;
            mui::drawText(groupHead(r.group), x0 + kPopupMarginX, y + kPitch * 0.5f, kHeadLine, ink, mui::Align::Left,
                          0.7f, ctx, lang);
            y += kPitch;
            last = r.group;
        }
        const float mid = y + kPitch * 0.5f;
        const bool selected = static_cast<int>(k) == p.sel;
        const float a = selected ? selectedAlpha : restAlpha;
        drawGlyph(r.ticked ? kRadioOn : kRadioOff, glyphX, mid, kGlyph, a, ctx);
        mui::drawText(r.name, glyphX + kGlyph + kGlyphGap, mid, kRowLine, ink, mui::Align::Left, a, ctx, lang);
        if (selected && ctx.cursor)
            ctx.cursor(glyphX - mui::kPopupListCursorX, mid, 1.0f, false, 1.0f);
        p.rects[k] = {x0 + kPopupMarginX, y, x1 - kPopupMarginX, y + kPitch};
        y += kPitch;
    }

    const Row& s = p.rows[static_cast<std::size_t>(std::clamp(p.sel, 0, static_cast<int>(p.rows.size()) - 1))];
    const float textW = panelTextW(s);
    const float hL = mui::textBlockHeight(s.line, textW, kEffectLine, lang);
    const float hE = s.earn.empty() ? 0.0f : mui::textBlockHeight(s.earn, textW, kQuoteLine, lang);
    const float panelX = x1 + kPanelGap;
    const float panelH = 2.0f * kPopupMarginY + hL + (hE > 0.0f ? kPanelBlockGap + hE : 0.0f);
    mui::drawWindow(panelX, y0, panelX + textW + 2.0f * kPopupMarginX, y0 + panelH, ctx.window, ink, ctx);
    const float tx = panelX + kPopupMarginX;
    float ty = y0 + kPopupMarginY;
    mui::drawTextBlock(s.line, tx, ty, textW, hL, kEffectLine, ink, 1.0f, ctx, lang);
    if (hE > 0.0f) {
        ty += hL + kPanelBlockGap;
        mui::drawTextBlock(s.earn, tx, ty, textW, hE, kQuoteLine, kQuoteInk, 1.0f, ctx, lang);
    }
    mui::drawLegend({pauseSaveUi::confirmItem(), pauseSaveUi::backItem()}, pauseSaveUi::kLegendY, ink, ctx);
}

// The pause menu the window was opened from, and its work word the window's end sets (as the Records page's).
struct PauseHost {
    std::uint32_t obj = 0, cls = 0;
    std::uintptr_t done = 0;
};
inline PauseHost& pauseHost() {
    static PauseHost h;
    return h;
}
inline void pauseClosed() {
    PauseHost& h = pauseHost();
    if (h.done != 0)
        *reinterpret_cast<std::uint32_t*>(h.done) = 1;
    h = PauseHost{};
}

}  // namespace skinsWindow

// The Skins entry: skins on and a skin earned past the defaults.
// Name invented: not in the binary
inline bool skinsWindowOffered() {
    return ::kernel::platform::skins() && (skinsWindow::agroShown() || skinsWindow::riderShown());
}

// The title list is up: the looks the character in play has earned are built, so a save's look is ready at its load.
// Name invented: not in the binary
inline void skinsWindowAtTitle() {
    if (!::kernel::platform::skins())
        return;
    for (int k = 1; k < 3; ++k)
        if (skinsWindow::lookEarned(k))
            ::kernel::skinsCacheEnsure(skinsWindow::kLookCode[k]);
}

// Opens the window; `closed` runs when it is left.
// Name invented: not in the binary
inline void skinsWindowOpen(void (*closed)()) {
    using namespace skinsWindow;
    Page& p = page();
    p.open = true;
    p.ready = false;
    p.closed = closed;
    p.t = 0.0f;
    p.closeAt = -1.0f;
    p.rows = buildRows();
    p.rects.clear();
    p.sel = 0;
    for (std::size_t k = 0; k < p.rows.size(); ++k)
        if (p.rows[k].ticked) {
            p.sel = static_cast<int>(k);
            break;
        }
    // Every earned look is built while the window is up, so a pick in the pause is ready when the pause closes.
    for (int k = 1; k < 3; ++k)
        if (lookEarned(k) && !secondRider())
            ::kernel::riderLookPrepare(kLookCode[k]);
    p.reader.poll(true);
    mui::playSound("SeList_decide");
    SDL_Log("[skins] window open: %zu rows, character %s", p.rows.size(), character().c_str());
}

// Name invented: not in the binary
inline bool skinsWindowIsOpen() {
    return skinsWindow::page().open;
}

// Name invented: not in the binary
inline void skinsWindowInput() {
    skinsWindow::Page& p = skinsWindow::page();
    if (p.open)
        skinsWindow::input(p);
}

// Name invented: not in the binary
inline void skinsWindowDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                            std::uint32_t ink) {
    skinsWindow::Page& p = skinsWindow::page();
    if (!p.open)
        return;
    ::manager::menuui::DrawCtx ctx = base;
    ctx.window = win;
    skinsWindow::draw(p, ctx, ink);
}

// Decide on the pause list's Skins: the window over the shown pause list, as the Item page.
// Name invented: not in the binary
inline void skinsWindowOpenPause(std::uint32_t obj, std::uint32_t cls, std::uintptr_t done) {
    skinsWindow::pauseHost() = {obj, cls, done};
    skinsWindowOpen(&skinsWindow::pauseClosed);
}

// Once per pause-script frame (pauseListDraw): the window's input and draw while the pause has it open.
// Name invented: not in the binary
inline void skinsWindowPauseFrame() {
    using namespace skinsWindow;
    const PauseHost h = pauseHost();
    if (h.obj == 0 || !page().open)
        return;
    skinsWindowInput();
    if (!page().open)
        return;
    const std::uint32_t layer = pauseSaveUi::pauseListLayer(h.obj, h.cls);
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    skinsWindowDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(h.cls),
                    mui::partInk(it.n > 0 ? it.entry[0] : 0u, 0xFFFFFFu));
}

}  // namespace gamecore
