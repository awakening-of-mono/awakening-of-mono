// The two-player popup (PC upgrade, setting coop): before a co-op session
// plays (Co-op New Game / Load Game, Boss Rush Co-op), each player takes a side with their own device. One window of
// three columns, Player 1 | the connected devices | Player 2, under a title naming the mode. A device in the middle
// moves into a free side with Left or Right; in a side it picks Character and Agro (Confirm opens a value, Left / Right
// change it, Confirm keeps it, Back restores it) and Start marks it Ready; Left / Right move it one column at any time
// (never into a taken side), which cancels Ready. Play starts when both sides are Ready. Drawn in the popups' look over
// the title with its lists and logo faded out, in the calling script fiber, a frame per scrRun, as title_options runs
// the options.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../gamecore/ui/new_game_popup_backend.h"
#include "../../gamecore/ui/pause_save_ui_backend.h"
#include "../../kernel/platform/coop_devices_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "coop_character.h"

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);  // 0x4028E148

namespace gamecore {

inline void scrRun();                                    // script/event_script.h
inline bool titleCoopJoinHideLists(std::uint32_t self);  // ui/title_coop_backend.h
inline void titleCoopJoinShowLogo(std::uint32_t self);
inline bool titleCoopJoinListsGone(std::uint32_t self);
inline void titleCoopJoinFrame(std::uint32_t self);
inline bool aom_skinsCoatEarned(int c);  // link/bridges/agro_coat.h
inline bool aom_skinsCoatChoose(int c);
inline void aom_skinsCardCoatsRescan();

namespace coop_join_detail {

namespace cj = ::kernel::platform::coop_join;
namespace mui = ::manager::menuui;
namespace ng = ngPopup;

constexpr std::uint32_t kTitleListLayer = cell::gamecore::titleMenuLayer;  // the title list's layer number (titlemenu)
constexpr std::uint32_t kTopDl = 15;                                     // the highest sprite priority: over the title
constexpr std::uint32_t kTitleWaitTime = cell::gamecore::titleWaitTime;  // the title's attract countdown (demo_title)

// The window's measures (the plan's preview): the title's gap above the column titles, the gaps between columns, the
// device line's gap above Character and Start's above it, a free side's tone.
constexpr float kTitleGap = 8.0f, kColGap = 6.0f, kDeviceGap = 8.0f, kStartGap = 6.0f, kLabelGap = 4.0f;
constexpr float kOff = 0.28f, kOffTitle = 0.45f;
// Three columns stand in the widest popup only with the arrows closer to their names and values than the one-player
// popup's, and the cursor's column narrower.
constexpr float kGap = 3.0f, kRoom = 10.0f;
// The widest the three columns may stand: the widest popup's text (the display is 512 wide); the middle column's
// names past it end in an ellipsis.
constexpr float kMaxContentW = mui::kPopupMaxTextW;
// HOST CHOICE: the longest the popup waits for the title's lists to fade out.
constexpr Uint32 kHideWaitMs = 600;

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}

inline std::uint32_t playerInk(int k) {
    return static_cast<std::uint32_t>(cj::kLed[k][0]) << 16 | static_cast<std::uint32_t>(cj::kLed[k][1]) << 8 |
           static_cast<std::uint32_t>(cj::kLed[k][2]);
}

// Never with the coop setting (dev override).
inline bool wanted() {
    const char* v = ::kernel::platform::setting("AOM_COOP");
    return v == nullptr || std::strcmp(v, "1") != 0;
}

// A connected device and what it has picked.
struct Dev {
    cj::Device d;
    int side = -1;  // 0 / 1: that player's column; -1: the middle
    int sel = 0;    // 0 Character, 1 Agro, 2 Start
    bool open = false, ready = false, picked = false;
    int was = 0;           // the open value before it opened
    int pick[2] = {0, 0};  // Character, Agro: indices into the values
};

struct Popup {
    std::vector<Dev> devs;
    std::vector<std::string> chars;  // characterChoices
    std::vector<int> coats;          // agro_coat::Coat numbers offered
    std::string title;
    bool shown = false;
    float t = 0.0f, closeAt = -1.0f;
    bool started = false;  // closing with play to start (else Back)
    Uint32 hiddenAt = 0;
    mui::MenuInputReader mouse;
    // The keyboard and mouse's hit boxes, this frame: its device line's arrows, its rows.
    struct Box {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    };
    Box moveL, moveR, row[3], valL, valR;
};
inline Popup& popup() {
    static Popup p;
    return p;
}

inline int sideTaken(int k) {
    const Popup& p = popup();
    for (std::size_t i = 0; i < p.devs.size(); ++i)
        if (p.devs[i].side == k)
            return static_cast<int>(i);
    return -1;
}
inline bool anyInColumn() {
    return sideTaken(0) >= 0 || sideTaken(1) >= 0;
}

inline std::string deviceName(const cj::Device& d) {
    if (d.kind == cj::Kind::Keyboard)
        return text("ng_keyboard_mouse");
    return d.name;
}

// The devices connected now, the keyboard and mouse first (one device, however many SDL merges), then each controller
// the join view opened, then the scripted pads; a device that has gone leaves the list, freeing its side.
inline void refreshDevices() {
    Popup& p = popup();
    std::vector<cj::Device> now;
    cj::Device kb;
    kb.kind = cj::Kind::Keyboard;
    now.push_back(kb);
    for (SDL_GameController* c : cj::state().open)
        if (SDL_GameControllerGetAttached(c))
            now.push_back(cj::controllerDevice(c));
    for (int port = 0; port < 2; ++port)
        if (::aom::dbg::padScriptUsesPort(port)) {
            cj::Device d;
            d.kind = cj::Kind::Script;
            d.scriptPort = port;
            d.name = port == 0 ? "AOM_PAD_SCRIPT" : "AOM_PAD_SCRIPT p2";
            now.push_back(d);
        }
    for (auto it = p.devs.begin(); it != p.devs.end();) {
        const bool here = std::any_of(now.begin(), now.end(), [&](const cj::Device& d) { return cj::same(d, it->d); });
        if (here) {
            ++it;
            continue;
        }
        SDL_Log("[coop-join] %s left the list%s", deviceName(it->d).c_str(), it->side >= 0 ? ", its side opens" : "");
        if (it->side >= 0)
            cj::release(it->side);
        it = p.devs.erase(it);
    }
    for (const cj::Device& d : now)
        if (std::none_of(p.devs.begin(), p.devs.end(), [&](const Dev& x) { return cj::same(x.d, d); })) {
            Dev x;
            x.d = d;
            p.devs.push_back(x);
        }
}

inline void take(Dev& d, int k) {
    Popup& p = popup();
    d.side = k;
    d.sel = 0;
    d.open = d.ready = false;
    if (!d.picked) {
        const std::string want = coopCharacter(k);
        const auto at = std::find(p.chars.begin(), p.chars.end(), want);
        d.pick[0] = at == p.chars.end() ? 0 : static_cast<int>(at - p.chars.begin());
        d.pick[1] = 0;
        d.picked = true;
    }
    cj::claim(k, d.d);
    mui::playSound("SeList_cursor");
}
inline void leave(Dev& d, const char* sound) {
    cj::release(d.side);
    d.side = -1;
    d.open = d.ready = false;
    mui::playSound(sound);
}

inline ng::Row charRow(const Dev* d) {
    const Popup& p = popup();
    ng::Row r{text("ng_character"), {}, d != nullptr ? d->pick[0] : 0};
    for (const std::string& c : p.chars)
        r.values.push_back(characterName(c));
    return r;
}
inline ng::Row coatRow(const Dev* d) {
    static const char* const kCoatKeys[4] = {"skins_coat_normal", "skins_coat_brown", "skins_coat_white",
                                             "skins_coat_ico"};
    const Popup& p = popup();
    ng::Row r{text("ng_agro"), {}, d != nullptr ? d->pick[1] : 0};
    for (const int c : p.coats)
        r.values.push_back(text(kCoatKeys[c]));
    return r;
}
inline int valueCount(int row) {
    const Popup& p = popup();
    return static_cast<int>(row == 0 ? p.chars.size() : p.coats.size());
}

inline void startPlay() {
    Popup& p = popup();
    for (int k = 0; k < 2; ++k) {
        const Dev& d = p.devs[static_cast<std::size_t>(sideTaken(k))];
        coopSetCharacter(k, p.chars[static_cast<std::size_t>(d.pick[0])]);
        const int coat = p.coats[static_cast<std::size_t>(d.pick[1])];
        if (!::kernel::platform::skins())
            continue;
        if (k == 0)
            aom_skinsCoatChoose(coat);
        else
            coop_detail::secondCoat() = coat;
    }
    SDL_Log("[coop-join] both ready: P1 %s coat %d, P2 %s coat %d", coopCharacter(0).c_str(),
            p.coats[static_cast<std::size_t>(p.devs[static_cast<std::size_t>(sideTaken(0))].pick[1])],
            coopCharacter(1).c_str(), coop_detail::secondCoat());
    p.started = true;
    p.closeAt = p.t;
}

// One press of one device.
inline void press(Dev& d, int dir, int vdir, bool confirm, bool back) {
    Popup& p = popup();
    if (d.side < 0) {
        if (dir != 0 && sideTaken(dir < 0 ? 0 : 1) < 0) {
            take(d, dir < 0 ? 0 : 1);
        } else if (back && !anyInColumn()) {
            mui::playSound("SeList_cancel");
            SDL_Log("[coop-join] popup left");
            p.closeAt = p.t;
        }
        return;
    }
    if (d.open) {
        if (dir != 0) {
            const int n = valueCount(d.sel);
            const int next = std::clamp(d.pick[d.sel] + dir, 0, std::max(0, n - 1));
            if (next != d.pick[d.sel]) {
                d.pick[d.sel] = next;
                mui::playSound("SeList_cursor");
            }
        } else if (confirm) {
            d.open = false;
            mui::playSound("SeList_decide");
            if (d.sel == 0)
                coopSetCharacter(d.side, p.chars[static_cast<std::size_t>(d.pick[0])]);
        } else if (back) {
            d.pick[d.sel] = d.was;
            d.open = false;
            mui::playSound("SeList_cancel");
        }
        return;
    }
    if (back) {
        if (d.ready) {
            d.ready = false;
            mui::playSound("SeList_cancel");
        } else {
            leave(d, "SeList_cancel");
        }
        return;
    }
    if (dir != 0) {
        if ((d.side == 0 && dir > 0) || (d.side == 1 && dir < 0))
            leave(d, "SeList_cursor");
        return;
    }
    if (d.ready)
        return;
    if (vdir != 0) {
        d.sel = (d.sel + vdir + 3) % 3;
        mui::playSound("SeList_cursor");
    } else if (confirm) {
        mui::playSound("SeList_decide");
        if (d.sel < 2) {
            d.open = true;
            d.was = d.pick[d.sel];
            return;
        }
        d.ready = true;
        const int a = sideTaken(0), b = sideTaken(1);
        if (a >= 0 && b >= 0 && p.devs[static_cast<std::size_t>(a)].ready && p.devs[static_cast<std::size_t>(b)].ready)
            startPlay();
    }
}

inline bool inBox(const Popup::Box& b, float x, float y) {
    return x >= b.x0 && x < b.x1 && y >= b.y0 && y < b.y1;
}

// The mouse is the keyboard's: a click on its device line's arrows moves it, on a row selects it, on an open value's
// arrow changes it, on Start confirms.
inline void click(float x, float y) {
    Popup& p = popup();
    Dev* kb = nullptr;
    for (Dev& d : p.devs)
        if (d.d.kind == cj::Kind::Keyboard)
            kb = &d;
    if (kb == nullptr)
        return;
    if (inBox(p.moveL, x, y)) {
        press(*kb, -1, 0, false, false);
        return;
    }
    if (inBox(p.moveR, x, y)) {
        press(*kb, 1, 0, false, false);
        return;
    }
    if (kb->side < 0)
        return;
    if (kb->open) {
        if (inBox(p.valL, x, y))
            press(*kb, -1, 0, false, false);
        else if (inBox(p.valR, x, y))
            press(*kb, 1, 0, false, false);
        else if (inBox(p.row[kb->sel], x, y))
            press(*kb, 0, 0, true, false);
        return;
    }
    if (kb->ready)
        return;
    for (int r = 0; r < 3; ++r)
        if (inBox(p.row[r], x, y)) {
            if (r == 2) {
                kb->sel = 2;
                press(*kb, 0, 0, true, false);
            } else if (kb->sel != r) {
                kb->sel = r;
                mui::playSound("SeList_cursor");
            }
            return;
        }
}

// name, ended in an ellipsis where it would run past room.
inline std::string ellipsize(const std::string& name, float room) {
    if (mui::textWidth(name, ng::kLine) <= room)
        return name;
    const std::string dots = mui::textWidth("\xE2\x80\xA6", ng::kLine) > 0.0f ? "\xE2\x80\xA6" : "...";
    std::string s = name;
    while (!s.empty() && mui::textWidth(s + dots, ng::kLine) > room) {
        std::size_t cut = s.size() - 1;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0u) == 0x80u)
            --cut;
        s.erase(cut);
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
    }
    return s + dots;
}

// A keyboard player and a controller player are in the columns: the legend shows both devices' keys.
inline bool keyboardAndPad() {
    const Popup& p = popup();
    bool kb = false, pad = false;
    for (const Dev& d : p.devs)
        if (d.side >= 0)
            (d.d.kind == cj::Kind::Keyboard ? kb : pad) = true;
    return kb && pad;
}

// Back on a keyboard here is Backspace (or Esc, platform/coop_devices_backend.h).
inline mui::LegendItem backItem() {
    return ng::backItem("KEY:" + std::to_string(SDL_SCANCODE_BACKSPACE), keyboardAndPad());
}

struct Metrics {
    float labelW = 0, valW = 0, cellW = 0, colW = 0, midW = 0, nameP = 0, nameM = 0, colH = 0, w = 0, h = 0;
    int midRows = 0;
};
inline Metrics metrics(const std::string& lang = mui::menuTextLanguage()) {
    const Popup& p = popup();
    Metrics m;
    const auto tr = [&lang](const char* key) { return pauseSaveText::text(key, lang); };
    const auto width = [&lang](const std::string& s) { return mui::textWidth(s, ng::kLine, lang); };
    static const char* const kCoatKeys[4] = {"skins_coat_normal", "skins_coat_brown", "skins_coat_white",
                                             "skins_coat_ico"};
    m.labelW = std::max(width(tr("ng_character")), width(tr("ng_agro")));
    float& valW = m.valW;
    for (const std::string& c : p.chars) {
        const std::string key = "title_char_name_" + c;
        const std::string shown = tr(key.c_str());
        valW = std::max(valW, width(shown == key ? c : shown));
    }
    for (const int c : p.coats)
        valW = std::max(valW, width(tr(kCoatKeys[c])));
    m.cellW = 2.0f * (ng::kArrowW + kGap) + valW;
    m.colW = kRoom + m.labelW + kLabelGap + m.cellW;
    for (const char* k : {"coop_join_player1", "coop_join_player2"})
        m.colW = std::max(m.colW, width(tr(k)));
    for (const char* k : {"ng_start", "ng_ready"})
        m.colW = std::max(m.colW, 2.0f * kRoom + width(tr(k)));
    const float arrows = 2.0f * (ng::kArrowW + kGap);
    m.nameP = m.colW - arrows;
    m.nameM = std::max(m.nameP + 16.0f, width(tr("ng_keyboard_mouse")));
    m.midW = std::min(m.nameM + arrows, kMaxContentW - 2.0f * (m.colW + kColGap));
    m.nameM = m.midW - arrows;
    m.colH = ng::kLine * 5.0f + kDeviceGap + kStartGap;
    int mid = 0;
    for (const Dev& d : p.devs)
        mid += d.side < 0 ? 1 : 0;
    m.midRows = mid;
    const float midH = ng::kLine * static_cast<float>(1 + mid);
    m.w = 2.0f * (m.colW + kColGap) + m.midW;
    m.h = ng::kTitleLine + kTitleGap + std::max(m.colH, midH);
    return m;
}

inline void drawDeviceLine(const std::string& name, float cx, float y, float room, bool left, bool right,
                           std::uint32_t ink, float a, const mui::DrawCtx& c, Popup::Box* boxL, Popup::Box* boxR) {
    const std::string shown = ellipsize(name, room);
    mui::drawText(shown, cx, y, ng::kLine, ink, mui::Align::Centre, a, c);
    const float half = room * 0.5f + kGap + ng::kArrowW * 0.5f;
    const auto& arrow = c.valueArrow ? c.valueArrow : c.cursor;
    if (left && arrow)
        arrow(cx - half, y, a, true, 1.0f);
    if (right && arrow)
        arrow(cx + half, y, a, false, 1.0f);
    if (boxL != nullptr && left)
        *boxL = {cx - half - ng::kArrowW, y - ng::kLine * 0.5f, cx - half + ng::kArrowW, y + ng::kLine * 0.5f};
    if (boxR != nullptr && right)
        *boxR = {cx + half - ng::kArrowW, y - ng::kLine * 0.5f, cx + half + ng::kArrowW, y + ng::kLine * 0.5f};
}

// The popups' draw context over the title: its window parts, the title list's cursor (its entry in *cursorOut) and
// value arrow, at `alpha`.
inline mui::DrawCtx drawCtx(std::uint32_t title, float alpha, std::uint32_t* cursorOut = nullptr) {
    using pauseSaveUi::W;
    const std::uint32_t cls =
        title != 0 ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(title))) : 0u;
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::int32_t n = cls != 0 ? static_cast<std::int32_t>(W(kTitleListLayer)) : -1;
    const std::uint32_t layer = n >= 0 ? clsObj->layers.addr + static_cast<std::uint32_t>(n) * 0x44u : 0u;
    const std::uint32_t cursor = pauseSaveUi::cursorEntry(layer);
    mui::DrawCtx c;
    c.dl = kTopDl;
    c.alpha = alpha;
    c.window = mui::windowParts(cls);
    c.cursor = [cursor, alpha](float x, float y, float a, bool flip, float scale) {
        mui::DrawCtx k;
        k.dl = kTopDl;
        k.alpha = alpha;
        mui::drawPart(cursor, x, y, a, k, flip ? -scale : scale, scale);
    };
    c.valueArrow = mui::valueTriangleFor(cursor, kTopDl, alpha);
    if (cursorOut != nullptr)
        *cursorOut = cursor;
    return c;
}

inline void draw(std::uint32_t title) {
    Popup& p = popup();
    const float alpha = p.shown ? records::popMotion(p.t, p.closeAt).alpha : 0.0f;
    if (alpha <= 0.0f)
        return;
    std::uint32_t cursor = 0;
    const mui::DrawCtx c = drawCtx(title, alpha, &cursor);
    const std::uint32_t ink = 0xFFFFFFu;
    const Metrics m = metrics();
    mui::PopupContent at;
    at.placed = true;
    at.cy = 0.0f;
    at.w = m.w;
    at.h = m.h;
    const mui::PopupLaid laid = mui::drawPopup({}, {}, -1, ink, c, mui::popupBottomAbove(mui::kLegendY), at);
    const float cx = (laid.content.x0 + laid.content.x1) * 0.5f;
    const float top = laid.content.y0;
    mui::drawText(p.title, cx, top + ng::kTitleLine * 0.5f, ng::kTitleLine, ink, mui::Align::Centre, 1.0f, c);
    const float y0 = top + ng::kTitleLine + kTitleGap + ng::kLine * 0.5f;  // the column titles' middle
    const float yDev = y0 + ng::kLine;
    const float yRow[3] = {yDev + kDeviceGap + ng::kLine, yDev + kDeviceGap + 2.0f * ng::kLine,
                           yDev + kDeviceGap + 3.0f * ng::kLine + kStartGap};
    const float left = cx - m.w * 0.5f;
    const float colX[3] = {left, left + m.colW + kColGap, left + m.colW + kColGap + m.midW + kColGap};
    p.moveL = p.moveR = p.valL = p.valR = Popup::Box{};
    for (Popup::Box& b : p.row)
        b = Popup::Box{};
    for (int k = 0; k < 2; ++k) {
        const float x = colX[k == 0 ? 0 : 2];
        const float ccx = x + m.colW * 0.5f;
        const int at = sideTaken(k);
        Dev* d = at >= 0 ? &p.devs[static_cast<std::size_t>(at)] : nullptr;
        const std::uint32_t pink = playerInk(k);
        const bool kb = d != nullptr && d->d.kind == cj::Kind::Keyboard;
        mui::drawText(text(k == 0 ? "coop_join_player1" : "coop_join_player2"), ccx, y0, ng::kLine, pink,
                      mui::Align::Centre, d != nullptr ? 1.0f : kOffTitle, c);
        if (d != nullptr)
            drawDeviceLine(deviceName(d->d), ccx, yDev, m.nameP, k == 1 && !d->open, k == 0 && !d->open, ink, 1.0f, c,
                           kb ? &p.moveL : nullptr, kb ? &p.moveR : nullptr);
        mui::DrawCtx tinted = c;
        tinted.cursor = [cursor, alpha, pink](float cx2, float cy2, float a, bool flip, float scale) {
            mui::DrawCtx t;
            t.dl = kTopDl;
            t.alpha = alpha;
            t.tint = pink;
            mui::drawPart(cursor, cx2, cy2, a, t, flip ? -scale : scale, scale);
        };
        const float labelX = x + kRoom;
        const float cellX = labelX + m.labelW + kLabelGap;
        for (int r = 0; r < 2; ++r) {
            ng::Row row = r == 0 ? charRow(d) : coatRow(d);
            const bool on = d != nullptr && d->sel == r && !d->ready;
            const bool lit = d != nullptr && (on || d->ready);
            const std::uint32_t rowInk = lit ? pink : ink;
            const float a = d == nullptr ? kOff : lit ? 1.0f : ng::kUnselected;
            mui::drawText(row.label, labelX, yRow[r], ng::kLine, rowInk, mui::Align::Left, a, c);
            const bool open = on && d->open;
            const ng::CellHit h =
                ng::drawValueCell(row, m.valW, cellX, yRow[r], rowInk, a, open, open ? tinted : c, kGap);
            if (on && tinted.cursor)
                tinted.cursor(labelX - mui::kPopupListCursorX, yRow[r], 1.0f, false, 1.0f);
            if (kb) {
                p.row[r] = {x, yRow[r] - ng::kLine * 0.5f, x + m.colW, yRow[r] + ng::kLine * 0.5f};
                if (open) {
                    p.valL = {h.lx0 - 2.0f, yRow[r] - ng::kLine * 0.5f, h.lx1 + 2.0f, yRow[r] + ng::kLine * 0.5f};
                    p.valR = {h.rx0 - 2.0f, yRow[r] - ng::kLine * 0.5f, h.rx1 + 2.0f, yRow[r] + ng::kLine * 0.5f};
                }
            }
        }
        const bool onStart = d != nullptr && d->sel == 2 && !d->ready;
        const bool startLit = d != nullptr && (onStart || d->ready);
        const std::string go = text(d != nullptr && d->ready ? "ng_ready" : "ng_start");
        mui::drawText(go, ccx, yRow[2], ng::kLine, startLit ? pink : ink, mui::Align::Centre,
                      d == nullptr ? kOff
                      : startLit   ? 1.0f
                                   : ng::kUnselected,
                      c);
        if (onStart && tinted.cursor)
            tinted.cursor(ccx - mui::textWidth(go, ng::kLine) * 0.5f - 10.0f, yRow[2], 1.0f, false, 1.0f);
        if (kb)
            p.row[2] = {x, yRow[2] - ng::kLine * 0.5f, x + m.colW, yRow[2] + ng::kLine * 0.5f};
    }
    float my = yDev;
    const float mcx = colX[1] + m.midW * 0.5f;
    for (const Dev& d : p.devs) {
        if (d.side >= 0)
            continue;
        const bool kb = d.d.kind == cj::Kind::Keyboard;
        drawDeviceLine(deviceName(d.d), mcx, my, m.nameM, sideTaken(0) < 0, sideTaken(1) < 0, ink, 1.0f, c,
                       kb ? &p.moveL : nullptr, kb ? &p.moveR : nullptr);
        my += ng::kLine;
    }
    bool anyOpen = false;
    for (const Dev& d : p.devs)
        anyOpen = anyOpen || (d.side >= 0 && d.open);
    const bool midAny = m.midRows > 0;
    std::vector<mui::LegendItem> items;
    const bool both = keyboardAndPad();
    const mui::LegendItem side = ng::directionItem(text("ng_choose_player"), false, both);
    if (anyOpen)
        items = {ng::confirmItem(both), backItem(), ng::directionItem(text("legend_change"), false, both)};
    else if (anyInColumn())
        items = {ng::confirmItem(both), backItem(), ng::directionItem(text("ng_choose"), true, both), side};
    else if (midAny)
        items = {side, backItem()};
    else
        items = {backItem()};
    mui::drawLegend(items, pauseSaveUi::kLegendY, ink, c);
    ng::logLegendWidths("coop-join", "KEY:" + std::to_string(SDL_SCANCODE_BACKSPACE), "ng_choose_player");
}

// The widths of the columns and values in each language, once (AOM_DIAG_COOP_JOIN=1 every open).
inline void logWidths() {
    static bool s_done = false;
    const char* e = std::getenv("AOM_DIAG_COOP_JOIN");
    if (s_done && (e == nullptr || *e == '0'))
        return;
    s_done = true;
    for (const char* lang : {"en", "fr", "de", "it", "es", "ja"}) {
        const Metrics m = metrics(lang);
        const float kbW = mui::textWidth(pauseSaveText::text("ng_keyboard_mouse", lang), ng::kLine, lang);
        SDL_Log("[coop-join] widths %s: label %.1f value cell %.1f column %.1f middle %.1f (names %.1f / %.1f, "
                "Keyboard & Mouse %.1f%s) content %.1f x %.1f",
                lang, m.labelW, m.cellW, m.colW, m.midW, m.nameP, m.nameM, kbW, kbW > m.nameM ? " ELLIPSIS" : "", m.w,
                m.h);
    }
}

// The popup until play starts (true) or it is left (false), in the title's fiber, which draws the title here.
// backKeepsHidden: Back returns to another popup, so the logo stays faded out.
inline bool run(std::uint32_t title, const char* route, const std::string& heading, bool backKeepsHidden = false) {
    SDL_Log("[coop-join] popup open (%s)", route);
    Popup& p = popup();
    p = Popup{};
    p.title = heading;
    p.chars = coopCharacterChoices();
    p.coats = {0};
    aom_skinsCardCoatsRescan();
    for (int c = 1; c < 4; ++c)
        if (::kernel::platform::skins() && aom_skinsCoatEarned(c))
            p.coats.push_back(c);
    coop_detail::secondCoat() = -1;
    titleCoopJoinHideLists(title);
    p.hiddenAt = SDL_GetTicks();
    cj::poll();  // a button still down from the choice that opened the popup counts as held
    p.mouse.poll(true);
    refreshDevices();
    logWidths();
    for (;;) {
        const std::vector<cj::Press> presses = cj::poll();
        refreshDevices();
        const mui::MenuInput in = p.mouse.poll(false);
        if (!p.shown && (titleCoopJoinListsGone(title) || SDL_GetTicks() - p.hiddenAt >= kHideWaitMs)) {
            p.shown = true;
            p.t = 0.0f;
        }
        if (p.shown)
            p.t += records::frameStep();
        if (p.closeAt >= 0.0f) {
            if (p.t - p.closeAt >= records::kPopOut) {
                if (p.started) {
                    aom_coopCharacterStart();
                    cj::start();
                    return true;
                }
                cj::reset("join left");
                if (!backKeepsHidden)
                    titleCoopJoinShowLogo(title);
                return false;
            }
        } else if (p.shown && p.t >= records::kPopIn) {
            for (const cj::Press& pr : presses) {
                for (Dev& d : p.devs)
                    if (cj::same(d.d, pr.dev)) {
                        press(d, pr.dir, pr.vdir, pr.confirm, pr.back);
                        break;
                    }
                if (p.closeAt >= 0.0f)
                    break;
            }
            if (p.closeAt < 0.0f && in.mousePressed)
                click(in.mouseX, in.mouseY);
        }
        *::kernel::ps2mem::ps2ptr<float>(kTitleWaitTime) = 30.0f;  // the title holds, as its lists hold it
        titleCoopJoinFrame(title);
        draw(title);
        scrRun();
    }
}

// The Co-op New Game's difficulty popup: a list of Normal and Hard, each
// with its rules on the right as Boss Rush's mode window shows them, in the popups' look and fade.
struct DifficultyPopup {
    int sel = 0;  // 0 Co-op Normal, 1 Co-op Hard; kept between opens
    bool shown = false;
    float t = 0.0f, closeAt = -1.0f;
    int result = -1;
    Uint32 hiddenAt = 0;
    mui::MenuInputReader reader;
    std::vector<mui::PopupLaid::Rect> rows;  // the entries' hit boxes, as last drawn
};
inline DifficultyPopup& difficultyPopup() {
    static DifficultyPopup d;
    return d;
}

inline void drawDifficulty(std::uint32_t title) {
    DifficultyPopup& d = difficultyPopup();
    const float alpha = d.shown ? records::popMotion(d.t, d.closeAt).alpha : 0.0f;
    if (alpha <= 0.0f)
        return;
    const mui::DrawCtx c = drawCtx(title, alpha);
    const std::uint32_t ink = 0xFFFFFFu;
    const ng::Rule asHard{text("coop_difficulty_rule"), false, false};
    const std::vector<ng::RuledEntry> entries = {
        {text("records_mode_normal"), {asHard}},
        {text("records_mode_hard"), {asHard, {text("coop_difficulty_hard_rule"), true, true}}}};
    ng::drawRuledList(text("title_coop"), entries, d.sel, 0.0f, c, ink, &d.rows);
    mui::drawLegend({ng::confirmItem(), ng::backItem(mui::inputToken(::kernel::platform::menuBackKey())),
                     ng::directionItem(text("ng_choose"), true)},
                    pauseSaveUi::kLegendY, ink, c);
}

// The popup until a difficulty is chosen (0 Normal, 1 Hard) or it is left (-1, the logo back), in the title's fiber.
inline int chooseDifficulty(std::uint32_t title) {
    DifficultyPopup& d = difficultyPopup();
    d.shown = false;
    d.t = 0.0f;
    d.closeAt = -1.0f;
    d.result = -1;
    d.rows.clear();
    titleCoopJoinHideLists(title);
    d.hiddenAt = SDL_GetTicks();
    d.reader.poll(true);
    SDL_Log("[coop-join] difficulty popup open (%s)", d.sel == 1 ? "hard" : "normal");
    for (;;) {
        const mui::MenuInput in = d.reader.poll(false);
        if (!d.shown && (titleCoopJoinListsGone(title) || SDL_GetTicks() - d.hiddenAt >= kHideWaitMs)) {
            d.shown = true;
            d.t = 0.0f;
        }
        if (d.shown)
            d.t += records::frameStep();
        if (d.closeAt >= 0.0f) {
            if (d.t - d.closeAt >= records::kPopOut) {
                SDL_Log("[coop-join] difficulty popup %s", d.result == 1   ? "chose hard"
                                                           : d.result == 0 ? "chose normal"
                                                                           : "left");
                if (d.result < 0)
                    titleCoopJoinShowLogo(title);
                return d.result;
            }
        } else if (d.shown && d.t < records::kPopIn) {
            if (in.up || in.down || in.confirm || in.back)
                d.t = records::kPopIn;
        } else if (d.shown) {
            bool picked = false;
            const int hover = ng::ruledListHover(in, d.rows, d.sel, picked);
            if (in.up || in.down) {
                d.sel = 1 - d.sel;
                mui::playSound("SeList_cursor");
            } else if (hover >= 0) {
                d.sel = hover;
                mui::playSound("SeList_cursor");
            } else if (in.confirm || picked) {
                mui::playSound("SeList_decide");
                d.result = d.sel;
                d.closeAt = d.t;
            } else if (in.back) {
                mui::playSound("SeList_cancel");
                d.result = -1;
                d.closeAt = d.t;
            }
        }
        *::kernel::ps2mem::ps2ptr<float>(kTitleWaitTime) = 30.0f;
        titleCoopJoinFrame(title);
        drawDifficulty(title);
        scrRun();
    }
}

}  // namespace coop_join_detail

// The Co-op list's New Game or Load Game, after the session began, in the title's fiber: New Game's difficulty popup,
// then the two-player popup, whose Back returns to the difficulty; a load's difficulty is its save's. False: it was
// left; the session has ended.
inline bool aom_coopJoin(std::uint32_t self, bool loading) {
    if (!coop_join_detail::wanted())
        return true;
    for (;;) {
        const int difficulty = loading ? -1 : coop_join_detail::chooseDifficulty(self);
        if (!loading && difficulty < 0)
            break;
        if (coop_join_detail::run(self, loading ? "load game" : "new game", coop_join_detail::text("title_coop"),
                                  !loading)) {
            if (!loading)
                ::kernel::platform::coopHardDifficulty() = difficulty == 1;
            coop_character_detail::state().joinPicks = loading;
            return true;
        }
        if (loading)
            break;
    }
    aom_coopSessionEnd("join left");
    return false;
}

// Boss Rush's Co-op, after the session began: the two-player popup headed Boss Rush. False: it was left; the session
// has ended.
// Name invented: not in the binary
inline bool aom_coopJoinBossRush(std::uint32_t self) {
    if (!coop_join_detail::wanted())
        return true;
    if (coop_join_detail::run(self, "boss rush", coop_join_detail::text("records_boss_rush")))
        return true;
    aom_coopSessionEnd("join left");
    return false;
}

}  // namespace gamecore
