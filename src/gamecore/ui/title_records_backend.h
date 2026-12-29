#pragma once
// The host rows under Bonus Material's list (PC upgrades): Records (setting colossus_records),
// Stats (setting stats), Achievements, Mods while the title's main list has no Mods
// row and, once the game has been cleared, Boss Rush (setting boss_rush).
// Skins is in the pause list only. A start that turned every mod off after a failed one shows its notice here, and the
// updater its windows (ui/update_ui_backend.h).
// TITLE_LAYOUT3 (Making of Movie, Ico Trailer, Gallery) grows its rows upwards as the title list grows its Co-op row
// (ui/title_coop_backend.h): its rows are drawn a pitch higher per host row, the host rows take the places down to
// Gallery's. On a host row the menu's own selection is Gallery's, whose lit state and cursor are drawn on the host row
// instead; Gallery's decide then opens the Records page (ui/colossus_records_backend.h) or Boss Rush's Normal / Hard /
// Co-op choice with the list hidden, and Back returns to the list on the row. Normal or Hard there opens the New Game
// popup headed Boss Rush without Difficulty, Co-op the two-player popup; Back from either returns to the choice, the
// choice and the popup fading one out before the other in. A finished Boss Rush shows its result
// over the title, its list hidden as under the choice; a complete run's is a table against the mode's
// best, the logo hidden.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/photo_album_entry_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/sprite_menu_mouse_backend.h"
#include "boss_rush_backend.h"
#include "colossus_records_backend.h"
#include "menu_fade_backend.h"
#include "mods_page_backend.h"
#include "pause_save_ui_backend.h"
#include "skins_window_backend.h"
#include "stats_ui_backend.h"
#include "title_character_backend.h"
#include "title_coop_backend.h"
#include "title_prepare_backend.h"
#include "update_ui_backend.h"

namespace manager {
inline int32_t spriteMenuCursorPos(float* out, std::uint32_t layer,
                                   std::uint32_t cursor);  // sprite/sprite_menu_retail_engine.h
inline int32_t mcGetGameClearFlag();                       // save/mc_game_clear_flag.h
}  // namespace manager

namespace gamecore {

namespace titleRecords {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using pauseSaveUi::F;
using pauseSaveUi::W;
using Rows = titleCoop::Rows;

constexpr std::uint32_t kBonusState = cell::gamecore::titleBonusState;

enum class Host { Records, Stats, Achievements, Mods, BossRush };
constexpr int kMaxHost = 5;

struct State {
    std::uint32_t self = 0, cls = 0;
    bool selected = false;  // the cursor is on a host row
    int sel = -1;           // the cursor's slot in the drawn order; -1 before the first frame on the list
    pauseSaveUi::RowAnim rec[kMaxHost], proxy;  // the host rows' selection anims and Gallery's
    std::uint32_t animsFor = 0;
    int movedN = 0;
    std::uint32_t movedRec[16] = {};
    float movedY[16] = {};
    std::uint32_t hiddenRec = 0, hiddenFlags = 0, fadeEntry = 0;
    float fadeWas = 0.0f;
    Rows rows;        // LAYOUT3's rows as laid out, taken before the draw moves them
    float dy = 0.0f;  // and how far the draw moves them besides the host rows' pitches (alignDy)
    int sizedFrames = 0;
    // Boss Rush's mode choice, and a finished run's result over the title list.
    bool chooser = false, result = false;
    float chooserT = 0.0f, chooserClose = -1.0f;  // the choice's fade, as the Records page's
    int next = 0;            // what the choice's fade out leads to: 0 the list, 1 the New Game popup, 2 the two-player
    bool rushPopup = false;  // one of those popups is open over Bonus Material
    bool table = false;      // the result is a complete run's table, the logo hidden under it
    float resultT = 0.0f, resultClose = -1;  // the result's fade: seconds open, when it began to close (< 0 open)
    int resultFrames = 0;
    int mode = 0;
    std::vector<mui::PopupLaid::Rect> modeRows;  // the choice's entries' hit boxes, as last drawn
    std::uint32_t resultHid = 0;                 // the title list, hidden under the result for one draw
    float resultHidAlpha = 0.0f;
    // The notice that a start with mods did not reach the title and every mod was turned off, once.
    bool notice = false;
    float noticeT = 0.0f, noticeClose = -1.0f;
    unsigned drawFrames = 0;  // titlemenu frames drawn
    mui::MenuInputReader reader;
};
inline State& state() {
    static State s;
    // The first three rows' and Gallery's nodes at the title, as before the Mods row; the later rows' in Bonus
    // Material (rowNodes), so the title's arena use is unchanged.
    if (s.proxy.node == 0) {
        const std::uintptr_t nodes = ::kernel::ps2mem::createPartition(0x20 * 4, 0x10);
        for (int k = 0; k < 3; ++k)
            s.rec[k].node = static_cast<std::uint32_t>(nodes + 0x20 * k);
        s.proxy.node = static_cast<std::uint32_t>(nodes + 0x20 * 3);
    }
    return s;
}
// The host rows offered, in drawn order.
struct HostRows {
    int n = 0;
    Host kind[kMaxHost] = {};
};
inline HostRows hostRows() {
    HostRows h;
    if (::kernel::platform::colossusRecords())
        h.kind[h.n++] = Host::Records;
    if (::kernel::platform::stats())
        h.kind[h.n++] = Host::Stats;
    if (::kernel::platform::achievements())
        h.kind[h.n++] = Host::Achievements;
    if (!titleCoop::state().modsRow)  // else the title's main list holds it (ui/title_coop_backend.h)
        h.kind[h.n++] = Host::Mods;
    if (::kernel::platform::bossRush() && ::manager::mcGetGameClearFlag() != 0)
        h.kind[h.n++] = Host::BossRush;
    return h;
}
inline bool offered() {
    return hostRows().n > 0;
}
// The fifth row's node only once there are five rows: with Stats off the arena stays as it was.
inline void rowNodes(State& s) {
    const int n = std::max(hostRows().n, 4);
    for (int k = 3; k < n; ++k)
        if (s.rec[k].node == 0) {
            s.rec[k].node = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x20, 0x10));
            s.animsFor = 0;
        }
}
inline const char* labelOf(Host k) {
    return k == Host::Records        ? "records_title"
           : k == Host::Stats        ? "title_stats"
           : k == Host::Achievements ? "ach_title"
           : k == Host::Mods         ? "mods_title"
                                     : "records_boss_rush";
}

// LAYOUT3's slots: its n rows (Gallery, the last, is the row the host rows stand in for), then the host rows. dy
// moves them all (alignDy).
inline int slots(const Rows& r, const HostRows& h) {
    return r.n + h.n;
}
inline float drawnY(const Rows& r, const HostRows& h, int row, float dy) {
    return r.y[row] - r.pitch * static_cast<float>(h.n) + dy;
}
inline float hostY(const Rows& r, const HostRows& h, int k, float dy) {
    return r.y[r.loadAt] - r.pitch * static_cast<float>(h.n - 1 - k) + dy;
}
inline float slotY(const Rows& r, const HostRows& h, int slot, float dy) {
    return slot < r.n ? drawnY(r, h, slot, dy) : hostY(r, h, slot - r.n, dy);
}
// How far LAYOUT3's slots move so its last lands on the title list's last row: the layout has Gallery a row and
// a little above Bonus Material.
inline float alignDy(std::uint32_t cls, std::uint32_t layer, const Rows& r) {
    TitleSlot last;
    if (r.n == 0 || !titleListSlot(cls, titleListSlots(cls) - 1, last))
        return 0.0f;
    return last.rowY - (F(layer + 32) + savePageLayerYOff(layer) + r.y[r.loadAt]);
}

inline std::uint32_t layerOf(std::uint32_t cls) {
    const State& s = state();
    return s.self != 0 ? titleChar::bonusLayer(s.self, cls) : 0u;
}
inline std::int32_t layerNo() {
    return titleChar::bonusLayerNo(state().self);
}

// Bonus Material's list is up and the menu's selected layer, its selection a row.
inline bool listSelected(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t layer = layerOf(cls);
    return layer != 0 && W(kBonusState) == 1 && clsObj->selectLayer == layerNo() &&
           (W(layer + 0x38) & ::manager::kSpriteSelectModeMask) == 0;
}

// The page or the choice has closed: Bonus Material's list again, on its row.
inline void closed() {
    const State& s = state();
    const std::int32_t l3 = layerNo();
    if (l3 < 0)
        return;
    SpriteMenuSetDispFlag(s.self, static_cast<std::uintptr_t>(l3), 1);
    SpriteMenuSetLayer(s.self, static_cast<std::uintptr_t>(l3));
}

// TITLE_LOGO, hidden while the Records page is open as title_gallery hides it for the Gallery.
inline void showLogo(int on) {
    SpriteMenuSetDispFlag(state().self,
                          SpriteMenuGetLayerNoByHash(state().self, ::kernel::MakeStrHashValue(ps2ptr<const char>(
                                                                       cell::gamecore::strTitleLogo))),
                          on);
}
inline void recordsClosed() {
    showLogo(1);
    closed();
}

inline ::manager::menuui::MouseRowsFn& chainedRows() {
    static ::manager::menuui::MouseRowsFn f = nullptr;
    return f;
}
inline bool mouseRows(std::uint32_t obj, std::uint32_t cls, std::uint32_t layer, std::vector<mui::MouseRow>& rows,
                      int& cur) {
    const State& s = state();
    if (!offered() || obj != s.self || layer != layerOf(cls) || W(kBonusState) != 1 || recordsIsOpen() ||
        statsIsOpen() || achievementsIsOpen() || modsPageIsOpen() || s.chooser || s.rushPopup) {
        const ::manager::menuui::MouseRowsFn next = chainedRows();
        return next != nullptr && next(obj, cls, layer, rows, cur);
    }
    const Rows r = titleCoop::rowsOf(layer);
    if (r.n == 0)
        return false;
    const HostRows h = hostRows();
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    const float dy = alignDy(cls, layer, r);
    for (int k = 0; k < slots(r, h); ++k) {
        const float y = slotY(r, h, k, dy);
        rows.push_back({ox + r.left, oy + y - r.pitch * 0.5f, ox + r.right, oy + y + r.pitch * 0.5f});
    }
    cur = s.sel >= 0 ? std::min(s.sel, slots(r, h) - 1) : titleCoop::menuRow(r, layer);
    return true;
}
inline const bool kMouseRows = (chainedRows() = mui::mouseRowsOverride(), mui::mouseRowsOverride() = &mouseRows, true);

// The host row under the cursor, or -1.
inline int hostAt(const Rows& r, const HostRows& h) {
    const State& s = state();
    return s.sel >= r.n && s.sel < r.n + h.n ? s.sel - r.n : -1;
}

// ---- Boss Rush's mode choice and result ----

constexpr float kBoxTop = -62.0f, kBoxBottom = 70.0f;

inline void startRun(bool decide = true, bool joined = false) {
    State& s = state();
    s.chooser = false;
    s.rushPopup = false;
    const std::int32_t l3 = layerNo();
    if (l3 >= 0)
        SpriteMenuSetDispFlag(s.self, static_cast<std::uintptr_t>(l3), 0);
    const std::uintptr_t mainLayer =
        static_cast<std::uintptr_t>(static_cast<std::intptr_t>(W(cell::gamecore::titleMenuLayer)));
    SpriteMenuSetDispFlag(s.self, mainLayer, 1);  // as Back from Bonus Material leaves it (titleBonusPadEvent)
    SpriteMenuSetLayer(s.self, mainLayer);
    *ps2ptr<std::int32_t>(kBonusState) = 0;
    if (decide)
        mui::playSound("SeList_decide");
    if (bossRush::isCoop(s.mode) && !joined) {
        // As the title's Co-op list starts its New Game (titleCoop::choose): the session, the two-player popup, then
        // the mode's New Game.
        aom_coopSessionBegin(false);
        if (!aom_coopJoinBossRush(s.self)) {
            AOM_BR_LOG("[boss-rush] co-op join left: no run\n");
            return;
        }
    }
    aom_bossRushStart(s.mode);
}

// The choice again, fading in (Back from its popup).
inline void reopenChooser() {
    State& s = state();
    s.rushPopup = false;
    s.chooser = true;
    s.chooserT = 0.0f;
    s.chooserClose = -1.0f;
    s.next = 0;
    s.modeRows.clear();
    s.reader.poll(true);
}

// The choice has faded out on Normal or Hard: the New Game popup headed Boss Rush, without Difficulty (the mode sets
// it); its Start begins the run, its Back returns to the choice.
inline void openRushPopup() {
    State& s = state();
    s.rushPopup = titleCharacterAsk(
        s.self, pauseSaveText::text("records_boss_rush"), false, false, [](std::uint32_t, bool) { startRun(false); },
        [](std::uint32_t self) {
            titleChar::showTitle(self, false);
            reopenChooser();
        });
    if (!s.rushPopup)
        startRun(false);
}

// The choice has faded out on Co-op: the two-player popup headed Boss Rush; Back returns to the choice.
inline void openRushJoin() {
    State& s = state();
    s.rushPopup = true;
    aom_coopSessionBegin(false);
    if (aom_coopJoinBossRush(s.self)) {
        startRun(false, true);
        return;
    }
    AOM_BR_LOG("[boss-rush] co-op join left: back to the choice\n");
    reopenChooser();
}

inline void chooserInput() {
    State& s = state();
    const mui::MenuInput in = s.reader.poll(false);
    s.chooserT += records::frameStep();
    if (s.chooserClose >= 0.0f) {
        if (s.chooserT - s.chooserClose >= records::kPopOut) {
            s.chooser = false;
            if (s.next == 1)
                openRushPopup();
            else if (s.next == 2)
                openRushJoin();
            else
                closed();
        }
        return;
    }
    if (s.chooserT < records::kPopIn) {
        if (in.up || in.down || in.confirm || in.back)
            s.chooserT = records::kPopIn;
        return;
    }
    bool picked = false;
    const int hover = ngPopup::ruledListHover(in, s.modeRows, s.mode, picked);
    if (in.up || in.down) {
        s.mode = (s.mode + (in.up ? bossRush::kModes - 1 : 1)) % bossRush::kModes;
        mui::playSound("SeList_cursor");
    } else if (hover >= 0) {
        s.mode = hover;
        mui::playSound("SeList_cursor");
    } else if (in.confirm || picked) {
        // Normal / Hard with nothing to choose start at once, as the choice did before the popup.
        if (!bossRush::isCoop(s.mode) && titleNewGameRows(false) == 0) {
            startRun();
            return;
        }
        mui::playSound("SeList_decide");
        s.next = bossRush::isCoop(s.mode) ? 2 : 1;
        s.chooserClose = s.chooserT;
    } else if (in.back) {
        mui::playSound("SeList_cancel");
        s.next = 0;
        s.chooserClose = s.chooserT;
    }
}

// A mode's rules: the run's, then its ending; Co-op Hard's tougher colossi before the co-op ending.
inline std::vector<ngPopup::Rule> chooserRules(int mode) {
    const auto t = [](const char* key) { return pauseSaveText::text(key); };
    std::vector<ngPopup::Rule> out = {{t("boss_rush_info_1"), false, false},
                                      {t("boss_rush_info_2"), true, false},
                                      {t("boss_rush_info_3"), true, true}};
    if (mode == bossRush::kCoopHard)
        out.push_back({t("boss_rush_note_coop_hard"), true, true});
    out.push_back({t(bossRush::isCoop(mode)    ? "boss_rush_note_coop"
                     : mode == bossRush::kHard ? "boss_rush_note_hard"
                                               : "boss_rush_note_normal"),
                   true, true});
    return out;
}

inline void chooserDraw(const mui::DrawCtx& ctx, const mui::WindowParts& win, std::uint32_t ink) {
    State& s = state();
    mui::DrawCtx c = ctx;
    c.window = win;
    std::vector<ngPopup::RuledEntry> modes;
    for (int m = 0; m < bossRush::kModes; ++m)
        modes.push_back({pauseSaveText::text(bossRush::modeKey(m)), chooserRules(m)});
    ngPopup::drawRuledList(pauseSaveText::text("records_boss_rush"), modes, s.mode, (kBoxTop + kBoxBottom) * 0.5f, c,
                           ink, &s.modeRows);
    mui::drawLegend({pauseSaveUi::confirmItem(), pauseSaveUi::backItem()}, pauseSaveUi::kLegendY, ink, ctx);
}

inline std::string fill(std::string s, const char* key, const std::string& v) {
    const std::string k = std::string("{") + key + "}";
    const std::size_t at = s.find(k);
    if (at != std::string::npos)
        s.replace(at, k.size(), v);
    return s;
}

// A run that ended short of 16: its mode, colossi defeated and time, its box centred at cy; legend: the Confirm one.
inline void resultDraw(const mui::DrawCtx& ctx, const mui::WindowParts& win, std::uint32_t ink,
                       float cy = (kBoxTop + kBoxBottom) * 0.5f, bool legend = true) {
    const bossRush::Result& res = bossRush::run().result;
    const std::string lines[4] = {pauseSaveText::text(bossRush::modeKey(res.mode)),
                                  fill(pauseSaveText::text("boss_rush_defeated"), "n", std::to_string(res.defeated)),
                                  fill(pauseSaveText::text("boss_rush_time"), "t", records::timeText(res.total)),
                                  res.newBest ? pauseSaveText::text("boss_rush_new_best") : std::string()};
    const std::string title = pauseSaveText::text(res.complete ? "boss_rush_complete" : "boss_rush_over");
    mui::DrawCtx c = ctx;
    c.window = win;
    std::vector<mui::PopupRow> rows;
    for (int k = 0; k < 4; ++k)
        if (!lines[k].empty()) {
            mui::PopupRow row{lines[k]};
            row.alpha = k == 0 ? 0.75f : 1.0f;
            rows.push_back(row);
        }
    mui::PopupContent at;
    at.placed = true;
    at.cy = cy;
    mui::drawPopup(title, rows, -1, ink, c, mui::popupBottomAbove(mui::kLegendY), at);
    if (legend)
        mui::drawLegend({pauseSaveUi::confirmItem()}, pauseSaveUi::kLegendY, ink, ctx);
}

// A complete run's table, in the Records page's window, letters and icons: per colossus this run's fight time, the
// mode's best run's (as it stood before this run) and the difference, then the totals.
constexpr float kTableY0 = -200.0f, kTableY1 = 158.0f, kTableHeadY = -158.0f, kTableRow0 = -136.0f;
constexpr float kTableTotalY = 143.0f, kTableMarkGap = 4.0f;
constexpr int kTableCols = 3;
constexpr float kTableColW = (records::kGroupR - records::kGroupL) / static_cast<float>(kTableCols);
constexpr float tableX(int c) {
    return records::kGroupL + kTableColW * (static_cast<float>(c) + 0.5f);
}
// HOST CHOICE: the difference's colours, faster and slower than the best.
constexpr std::uint32_t kFasterInk = 0x80E080u, kSlowerInk = 0xF08080u;

// s where the menu font draws it, else fallback.
inline std::string glyphOr(const char* s, const char* fallback, float lineH) {
    return ::manager::textStringWidth(s, mui::menuTextLanguage(), lineH, true) > 0.0f ? std::string(s)
                                                                                      : std::string(fallback);
}

inline void tableDraw(const mui::DrawCtx& ctx, const mui::WindowParts& win, std::uint32_t ink) {
    namespace rec = records;
    const bossRush::Result& res = bossRush::run().result;
    const mui::Align C = mui::Align::Centre;
    const float line = rec::kLine;
    mui::drawWindow(rec::kX0, kTableY0, rec::kX1, kTableY1, win, ink, ctx);
    mui::drawText(rec::text("boss_rush_complete"), rec::kTitleX, rec::kTitleY, rec::titleLine(), ink, mui::Align::Left,
                  1.0f, ctx);
    rec::drawModdedMark(rec::text("boss_rush_complete"), ink, ctx);
    mui::drawText(rec::text(bossRush::modeKey(res.mode)), rec::kTabsRight, rec::kTitleY, rec::headLine(), ink,
                  mui::Align::Right, 1.0f, ctx);
    const char* const heads[kTableCols] = {"boss_rush_this_run", "records_rush_best", "boss_rush_difference"};
    for (int c = 0; c < kTableCols; ++c) {
        const std::string h = rec::text(heads[c]);
        const float w = mui::textWidth(h, rec::headLine()), room = kTableColW - 6.0f;
        mui::drawText(h, tableX(c), kTableHeadY, w > room ? rec::headLine() * room / w : rec::headLine(), ink, C, 0.75f,
                      ctx);
    }
    mui::drawFill(rec::kX0 + 14.0f, kTableHeadY + 8.0f, rec::kX1 - 14.0f, kTableHeadY + 9.0f, ink, 0.4f, ctx);
    const std::string mark = rec::beatenMark(line);
    const std::string minus = glyphOr("\xE2\x88\x92", "-", line);
    // One row: this run's time (the mark when it beats the best), the best's, and the difference.
    auto row = [&](float y, float mine, float best) {
        const std::string t = rec::timeText(mine);
        mui::drawText(t, tableX(0), y, line, ink, C, mine > 0.0f ? 1.0f : 0.45f, ctx);
        const bool both = res.hadBest && mine > 0.0f && best > 0.0f;
        const std::int32_t cs = both ? std::lround((static_cast<double>(mine) - best) * 100.0) : 0L;
        if (cs < 0 && !mark.empty())
            mui::drawText(mark, tableX(0) + mui::textWidth(t, line) * 0.5f + kTableMarkGap, y, line, ink,
                          mui::Align::Left, 1.0f, ctx);
        mui::drawText(rec::timeText(res.hadBest ? best : 0.0f), tableX(1), y, line, ink, C,
                      res.hadBest && best > 0.0f ? 1.0f : 0.45f, ctx);
        if (!both) {
            mui::drawText(rec::timeText(0.0f), tableX(2), y, line, ink, C, 0.45f, ctx);
            return;
        }
        const std::int32_t a = std::min(599999L, std::labs(cs));
        char mag[16];
        std::snprintf(mag, sizeof mag, "%02d'%02d\"%02d", a / 6000, (a / 100) % 60, a % 100);
        const std::string sign = cs < 0 ? minus : cs > 0 ? std::string("+") : std::string();
        mui::drawText(sign + mag, tableX(2), y, line, cs < 0 ? kFasterInk : cs > 0 ? kSlowerInk : ink, C, 1.0f, ctx);
    };
    for (int i = 0; i < rec::kColossi; ++i) {
        const float y = kTableRow0 + rec::kPitch * static_cast<float>(i);
        rec::drawBossIcon(rec::iconOf(i), rec::kIconX, y, rec::kIcon, !(res.split[i] > 0.0f), 1.0f, ctx);
        row(y, res.split[i], res.best[i]);
    }
    const float ruleY = kTableRow0 + rec::kPitch * (static_cast<float>(rec::kColossi) - 0.5f) + 2.0f;
    mui::drawFill(rec::kX0 + 14.0f, ruleY, rec::kX1 - 14.0f, ruleY + 1.0f, ink, 0.4f, ctx);
    mui::drawText(rec::text("boss_rush_total"), rec::kX0 + 16.0f, kTableTotalY, line, ink, mui::Align::Left, 1.0f, ctx);
    row(kTableTotalY, res.total, res.bestTotal);
    mui::drawLegend({pauseSaveUi::confirmItem()}, pauseSaveUi::kLegendY, ink, ctx);
}

}  // namespace titleRecords

// HOST CHOICE: on the game-over screen the box stands at the screen's centre, where the hidden GO_GAMEOVER title was;
// the menu (Retry / Quit) keeps its place at the lower right.
constexpr float kBossRushGameOverCy = 0.0f;

// A run's results in play, in the controller alert's window and white letters: the last kill's table (or box, for a
// run that began past the first colossus), or the box over the game-over screen.
// Name invented: not in the binary
inline void aom_bossRushResultDraw(float alpha, bool overGameOver) {
    using namespace titleRecords;
    const mui::DrawCtx ctx = bossRush::overlayCtx(alpha);
    if (overGameOver)
        resultDraw(ctx, ctx.window, 0xFFFFFFu, kBossRushGameOverCy, false);
    else if (bossRush::run().result.complete)
        tableDraw(ctx, ctx.window, 0xFFFFFFu);
    else
        resultDraw(ctx, ctx.window, 0xFFFFFFu);
}

// titlemenu, once the list is up.
// Name invented: not in the binary
inline void titleRecordsBegin(std::uint32_t self) {
    using namespace titleRecords;
    State& s = state();
    s.self = self;
    s.selected = false;
    s.sel = -1;
    s.animsFor = 0;
    s.chooser = false;
    s.rushPopup = false;
    {
        const HostRows h = hostRows();
        AOM_BR_LOG("[boss-rush] title list begins: clear flag %d, Bonus Material host rows %d (boss rush row %d)\n",
                   ::manager::mcGetGameClearFlag(), h.n, h.n > 0 && h.kind[h.n - 1] == Host::BossRush ? 1 : 0);
    }
    aom_bossRushAtTitle();
    skinsWindowAtTitle();
    titlePrepareBegin();
    titleUpdateBegin();
    ::kernel::platform::modsBootSettled();
    if (!s.notice && ::kernel::platform::modsTakeRecoveryNotice()) {
        s.notice = true;
        s.noticeT = 0.0f;
        s.noticeClose = -1.0f;
        s.reader.poll(true);
        std::fprintf(stderr, "[mods-page] title: the notice that every mod was turned off is shown\n");
    }
    s.result = bossRush::run().result.pending;
    s.table = false;
    if (s.result) {
        s.reader.poll(true);
        bossRush::run().result.pending = false;
        s.table = bossRush::run().result.complete;
        s.resultT = 0.0f;
        s.resultClose = -1.0f;
        s.resultFrames = 0;
        if (s.table)
            showLogo(0);
        AOM_BR_LOG("[boss-rush] title: result shown (%s, %d defeated%s)\n",
                   bossRush::run().result.complete ? "complete" : "over", bossRush::run().result.defeated,
                   s.table ? (bossRush::run().result.hadBest ? ", table against the best" : ", table, no best yet")
                           : "");
    }
}

// The Records page, the photo album or Boss Rush's choice is open over Bonus Material: the menu takes no pad.
// Name invented: not in the binary
inline bool titleRecordsOpen() {
    const auto& s = titleRecords::state();
    namespace pa = ::kernel::platform::photoAlbumEntry;
    return (recordsIsOpen() || statsIsOpen() || achievementsIsOpen() || modsPageIsOpen() || s.chooser || s.rushPopup ||
            pa::albumOpenFrom(pa::AlbumReturn::BonusMaterial)) &&
           s.self != 0 && pauseSaveUi::W(titleRecords::kBonusState) == 1;
}

// A finished Boss Rush's result, the mods notice, a pack's preparation or the updater's window is over the title list: the list takes no pad.
// Name invented: not in the binary
inline bool titleBossRushResultOpen() {
    return titleRecords::state().result || titleRecords::state().notice || titlePrepareOpen() || titleUpdateOpen();
}

// titlemenu, after the list's POST: the result's input (any decide or Back closes it) and its fade.
// Name invented: not in the binary
inline void titleBossRushResultInput() {
    using namespace titleRecords;
    State& s = state();
    if (titlePrepareOpen()) {
        titlePrepareInput();
        return;
    }
    if (titleUpdateOpen()) {
        titleUpdateInput();
        return;
    }
    if (!s.result && s.notice) {
        titleWaitTime() = 30.0f;
        s.noticeT += records::frameStep();
        const mui::MenuInput in = s.reader.poll(false);
        if (s.noticeClose >= 0.0f) {
            if (s.noticeT - s.noticeClose >= records::kPopOut)
                s.notice = false;
        } else if (s.noticeT >= records::kPopIn && (in.confirm || in.back)) {
            mui::playSound("SeList_decide");
            s.noticeClose = s.noticeT;
            std::fprintf(stderr, "[mods-page] title: the notice was closed\n");
        }
        return;
    }
    if (!s.result)
        return;
    titleWaitTime() = 30.0f;
    s.resultT += records::frameStep();
    ++s.resultFrames;
    const mui::MenuInput in = s.reader.poll(false);
    if (s.resultClose >= 0.0f) {
        if (s.resultT - s.resultClose < records::kPopOut)
            return;
        s.result = false;
        if (s.table)
            showLogo(1);
        AOM_BR_LOG("[boss-rush] title: result closed\n");
        return;
    }
    if (s.table)
        showLogo(0);
    if (in.confirm || in.back) {
        mui::playSound("SeList_decide");
        s.resultClose = s.resultT;
        AOM_BR_LOG("[boss-rush] title: result closing at %.2f s\n", s.resultT);
    }
}

// The result's frames shown, -1 while none (the AOM_BR_PIC_SHOT probe shoots the table).
// Name invented: not in the binary
inline int titleBossRushResultFrames() {
    const auto& s = titleRecords::state();
    return s.result ? s.resultFrames : -1;
}

// Gallery's decide (spriteMenuPartDecideCb) while the cursor is on a host row: the Records page or Boss Rush's
// choice instead.
// Name invented: not in the binary
inline bool titleRecordsDecide(std::uint32_t obj) {
    using namespace titleRecords;
    State& s = state();
    if (!offered() || obj != s.self || !s.selected || W(kBonusState) != 1 || titleRecordsOpen())
        return false;
    const std::int32_t l3 = layerNo();
    if (l3 < 0)
        return false;
    const Rows r = titleCoop::rowsOf(layerOf(s.cls));
    const HostRows h = hostRows();
    const int k = hostAt(r, h);
    if (k < 0)
        return false;
    SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(l3), 0);
    if (h.kind[k] == Host::Records) {
        showLogo(0);
        recordsOpen(&recordsClosed);
    } else if (h.kind[k] == Host::Stats) {
        showLogo(0);
        statsOpen(&recordsClosed);
    } else if (h.kind[k] == Host::Achievements) {
        showLogo(0);
        achievementsOpen(&recordsClosed);
    } else if (h.kind[k] == Host::Mods) {
        showLogo(0);
        modsPageOpen(&recordsClosed, true);
    } else {
        s.chooser = true;
        s.chooserT = 0.0f;
        s.chooserClose = -1.0f;
        s.next = 0;
        s.mode = 0;
        s.modeRows.clear();
        s.reader.poll(true);
        mui::playSound("SeList_decide");
        AOM_BR_LOG("[boss-rush] title: mode choice opened\n");
    }
    return true;
}

// Gallery's decide (spriteMenuPartDecideCb) with photo_album on, after titleRecordsDecide: the photo album on Extras
// instead of the original gallery, the list hidden until it closes on Gallery. With no album page to open, nothing.
// Name invented: not in the binary
inline bool titleAlbumDecide(std::uint32_t obj) {
    using namespace titleRecords;
    namespace pa = ::kernel::platform::photoAlbumEntry;
    if (!::kernel::platform::photoAlbum() || obj != state().self || W(kBonusState) != 1)
        return false;
    if (titleRecordsOpen())
        return true;
    const std::int32_t l3 = layerNo();
    if (l3 < 0)
        return false;
    if (!pa::openAlbum(pa::AlbumTab::Extras, pa::AlbumReturn::BonusMaterial, &recordsClosed))
        return true;
    SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(l3), 0);
    showLogo(0);
    return true;
}

// titlemenu, after the menu's POST in the bonus states: the cursor over the rows and the host rows, the rows'
// anims, and the open page's or choice's input.
// Name invented: not in the binary
inline void titleRecordsAfterPost(std::uint32_t /*self*/, std::uint32_t cls, float dt) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    using namespace titleRecords;
    State& s = state();
    s.cls = cls;
    if (!offered())
        return;
    static std::int32_t stateWas = -1;
    if ((records::diag() || bossRush::diag()) && static_cast<std::int32_t>(W(kBonusState)) != stateWas) {
        stateWas = static_cast<std::int32_t>(W(kBonusState));
        const HostRows h = hostRows();
        std::fprintf(stderr, "[records] title bonus state %d, host rows %d (records %d, boss rush %d, clear flag %d)\n",
                     stateWas, h.n, ::kernel::platform::colossusRecords() ? 1 : 0,
                     h.n > 0 && h.kind[h.n - 1] == Host::BossRush ? 1 : 0, ::manager::mcGetGameClearFlag());
    }
    if (titleRecordsOpen()) {
        titleWaitTime() = 30.0f;
        if (::kernel::platform::photoAlbumEntry::albumOpen())
            return;  // the album's input runs in its frame (titleRecordsDraw)
        if (s.chooser) {
            chooserInput();
        } else if (s.rushPopup) {
            if (!titleCharacterPopupStep() && s.rushPopup && !titleCharacterPopupOpen())
                s.rushPopup = false;
        } else if (statsIsOpen())
            statsInput();
        else if (achievementsIsOpen())
            achievementsInput();
        else if (modsPageIsOpen())
            modsPageInput();
        else
            recordsInput();
        return;
    }
    const std::uint32_t layer = layerOf(cls);
    if (layer == 0 || W(kBonusState) != 1) {
        s.sel = -1;
        return;
    }
    rowNodes(s);
    const Rows r = titleCoop::rowsOf(layer);
    if (r.n == 0)
        return;
    const HostRows h = hostRows();
    const int n = slots(r, h);
    if (listSelected(cls)) {
        const int menuAt = titleCoop::menuRow(r, layer);
        if (s.sel < 0 || s.sel >= n)
            s.sel = menuAt;
        const std::uint32_t mask = clsObj->padEvent;
        if ((mask & ::manager::kMenuPadUp) != 0)
            s.sel = (s.sel + n - 1) % n;
        else if ((mask & ::manager::kMenuPadDown) != 0)
            s.sel = (s.sel + 1) % n;
        else if (s.sel < r.n)
            s.sel = menuAt;
        const bool onHost = s.sel >= r.n;
        if ((records::diag() || bossRush::diag()) && onHost != s.selected)
            std::fprintf(stderr, "[records] title cursor %s %s (slot %d of %d)\n", onHost ? "on" : "off",
                         onHost ? labelOf(h.kind[s.sel - r.n]) : "host rows", s.sel, n);
        s.selected = onHost;
        titleCoop::setSelectedId(layer, r.id[onHost ? r.loadAt : s.sel]);
    }
    const std::uint32_t last = r.entry[r.loadAt];
    if (s.animsFor != layer && W(last + 4) != 0) {
        for (int k = 0; k < kMaxHost; ++k)
            if (s.rec[k].node != 0)
                pauseSaveUi::rowAnimCopy(s.rec[k], last);
        pauseSaveUi::rowAnimCopy(s.proxy, last);
        for (int k = 0; k < r.n; ++k)
            if (k != titleCoop::menuRow(r, layer)) {
                for (int j = 0; j < kMaxHost; ++j)
                    s.rec[j].fade = F(r.entry[k] + 16);
                break;
            }
        s.animsFor = layer;
    }
    if (s.animsFor != layer)
        return;
    const bool on = listSelected(cls);
    const int at = hostAt(r, h);
    for (int k = 0; k < kMaxHost; ++k)
        if (s.rec[k].node != 0)
            pauseSaveUi::rowAnimStep(s.rec[k], on && s.selected && at == k, dt);
    pauseSaveUi::rowAnimStep(s.proxy, on && !s.selected && r.id[r.loadAt] == titleCoop::selectedId(layer), dt);
}

// Before the title's sprite-menu draw: Bonus Material's rows drawn a pitch higher per host row, Gallery's fade its
// own anim's, the menu's cursor hidden while on a host row.
// Name invented: not in the binary
inline void titleRecordsDrawBegin(std::uint32_t cls) {
    using namespace titleRecords;
    State& s = state();
    s.hiddenRec = 0;
    s.fadeEntry = 0;
    s.movedN = 0;
    s.resultHid = 0;
    // Under the result, as under Boss Rush's choice, no title list, and so no version line where the legend goes.
    if (s.result && W(kBonusState) == 0) {
        s.resultHid = W(cls) + W(cell::gamecore::titleMenuLayer) * 0x44u;
        s.resultHidAlpha = F(s.resultHid + 12);
        ps2ptr<::manager::SpriteMenuLayer>(s.resultHid)->fade = 0.0f;
    }
    const std::uint32_t layer = layerOf(cls);
    // LAYOUT3 is Bonus Material's in every bonus state: after a choice its rows stay through the fade.
    const bool shown = W(kBonusState) != 0 || (menuFade::fadingOut(layer) && !titleListOwnsLayout3());
    if (!offered() || layer == 0 || !shown || F(layer + 12) <= 0.0f) {
        s.sizedFrames = 0;
        return;
    }
    if (s.sizedFrames < 2)
        ++s.sizedFrames;
    s.rows = titleCoop::rowsOf(layer);
    const Rows& r = s.rows;
    if (r.n == 0)
        return;
    const HostRows h = hostRows();
    s.dy = alignDy(cls, layer, r);
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask) &&
                             s.movedN < 16;
         ++i) {
        const std::uint32_t rec = W(W(layer + 4) + static_cast<std::uint32_t>(i) * 28u);
        if ((W(rec + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                            ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(rec + 24) != 0xffffffffu)
            continue;
        s.movedRec[s.movedN] = rec;
        s.movedY[s.movedN] = F(rec + 0x20);
        ++s.movedN;
        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = F(rec + 0x20) - r.pitch * static_cast<float>(h.n) + s.dy;
    }
    if (s.animsFor == layer) {
        s.fadeEntry = r.entry[r.loadAt];
        s.fadeWas = F(s.fadeEntry + 16);
        ps2ptr<::manager::SpriteMenuPartsParam>(s.fadeEntry)->fade = s.proxy.fade;
    }
    if (s.selected)
        if (const std::uint32_t cursor = pauseSaveUi::cursorEntry(layer); cursor != 0) {
            s.hiddenRec = W(cursor);
            s.hiddenFlags = W(s.hiddenRec + 16);
            ps2ptr<::manager::SpriteMenuPartsDef>(s.hiddenRec)->flags = s.hiddenFlags | ::manager::kMenuPartHidden;
        }
}

// The title's own list is up, with no other list, page, popup, movie, fade or load, and no result of a finished Boss
// Rush.
// Name invented: not in the binary
inline bool titleListFree(std::uint32_t cls) {
    using namespace titleRecords;
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t no = W(cell::gamecore::titleMenuLayer);
    const std::uint32_t layer = clsObj->layers.addr + no * 0x44u;
    const std::uint32_t shown =
        W(layer + 8) & ::manager::kSpriteLayerStateMask;  // the layer state: 1..3 shown, 4 and 5 hiding
    return W(kBonusState) == 0 && static_cast<std::uint32_t>(clsObj->selectLayer) == no &&
           shown >= ::manager::kSpriteLayerFadeInRequest && shown <= ::manager::kSpriteLayerShown &&
           F(layer + 12) >= 0.99f && W(cell::gamecore::titlePadOn) == 1 &&
           W(cell::gamecore::titleDemoFinishFlag) == 0 && W(cell::gamecore::titleLoadBusy) == 0 &&
           W(cell::gamecore::titleLoadFileDoneFlag) == 0 && getFadeValue() == 0.0f && !titleCharacterOpen() &&
           !titleBossRushResultOpen() && !recordsIsOpen() && !statsIsOpen() && !achievementsIsOpen() &&
           !modsPageIsOpen() && !state().chooser && !state().rushPopup;
}

// titleRecordsDraw: the Achievements popup over the title's own list, in the title menu's window; the queue waits for
// the list to be at rest.
// Name invented: not in the binary
inline void titleAchievementsPopup(std::uint32_t cls) {
    using namespace titleRecords;
    if (!achievements::recording())
        return;
    const std::uint32_t layer =
        ps2ptr<::manager::SpriteMenuClass>(cls)->layers.addr + W(cell::gamecore::titleMenuLayer) * 0x44u;
    aom_achievementsPopupStep(titleListFree(cls), [layer, cls](float a) {
        mui::DrawCtx c = pauseSaveUi::ctxFor(layer, a, 0);
        c.window = mui::windowParts(cls);
        return c;
    });
}

// After it: the menu put back, then the host rows in their places, in the list's letters, faded by their own
// selection anims, with the list's cursor on the selected one, and over them the open Records page, Boss Rush's
// choice or the album; or a finished run's result.
// Name invented: not in the binary
inline void titleRecordsDraw(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    using namespace titleRecords;
    State& s = state();
    ++s.drawFrames;
    if (s.resultHid != 0)
        ps2ptr<::manager::SpriteMenuLayer>(s.resultHid)->fade = s.resultHidAlpha;
    s.resultHid = 0;
    for (int k = 0; k < s.movedN; ++k)
        ps2ptr<::manager::SpriteMenuPartsDef>(s.movedRec[k])->posY = s.movedY[k];
    const bool moved = s.movedN > 0;
    s.movedN = 0;
    if (s.hiddenRec != 0)
        ps2ptr<::manager::SpriteMenuPartsDef>(s.hiddenRec)->flags = s.hiddenFlags;
    if (s.fadeEntry != 0)
        ps2ptr<::manager::SpriteMenuPartsParam>(s.fadeEntry)->fade = s.fadeWas;
    const std::uint32_t layer = layerOf(cls);
    titleAchievementsPopup(cls);
    titlePrepareDraw(s.self, cls, titleListFree(cls) && achievements::popup().id < 0);
    titleUpdateDraw(s.self, cls, titleListFree(cls) && achievements::popup().id < 0);
    const std::uint32_t topLayer = clsObj->layers.addr + W(cell::gamecore::titleMenuLayer) * 0x44u;
    auto topInk = [&] {
        const pauseSaveUi::PauseItems top = pauseSaveUi::pauseItems(topLayer, false);
        return mui::partInk(top.n > 0 ? top.entry[0] : 0u, 0xFFFFFFu);
    };
    if (s.notice && !s.result && W(kBonusState) == 0) {
        mui::DrawCtx c = pauseSaveUi::ctxFor(topLayer, records::popMotion(s.noticeT, s.noticeClose).alpha, 0);
        c.window = mui::windowParts(cls);
        mui::PopupRow ok;
        ok.text = pauseSaveText::text("popup_ok");
        mui::drawPopup(pauseSaveText::text("mods_recovered"), std::vector<mui::PopupRow>{ok}, 0, topInk(), c,
                       mui::popupBottomAbove(mui::kLegendY));
        mui::drawLegend({pauseSaveUi::confirmItem()}, pauseSaveUi::kLegendY, topInk(), c);
        return;
    }
    if (s.result && W(kBonusState) == 0) {
        const float a = records::popMotion(s.resultT, s.resultClose).alpha;
        if (s.table)
            tableDraw(pauseSaveUi::ctxFor(topLayer, a, 0), mui::windowParts(cls), topInk());
        else
            resultDraw(pauseSaveUi::ctxFor(topLayer, a, 0), mui::windowParts(cls), topInk());
        return;
    }
    // Under a page or choice too, while the list fades out beneath it.
    const Rows& r = s.rows;
    const float listAlpha = std::clamp(F(layer + 12), 0.0f, 1.0f);
    if (moved && r.n != 0 && s.animsFor == layer && (W(kBonusState) != 0 || menuFade::fadingOut(layer)) &&
        listAlpha > 0.0f && s.sizedFrames >= 2) {
        const HostRows h = hostRows();
        const std::uint32_t ref = r.entry[r.loadAt];
        const std::uint32_t cursor = pauseSaveUi::cursorEntry(layer);
        const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
        const float partAlpha =
            static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(ref + 0x14)))) / 128.0f;
        float fade = listAlpha;
        if (((W(layer + 8) >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
            (W(layer + 0x38) & ::manager::kSpriteSelectCountMask) != 0)
            fade = listAlpha * 0.85f;  // spriteMenuDrawLayer's dim
        const mui::DrawCtx ctx = pauseSaveUi::ctxFor(layer, fade, cursor);
        const std::string lang = pauseSaveUi::pauseRowLanguage();
        pauseSaveUi::PauseItems style;
        style.n = std::min(r.n, 6);
        for (int j = 0; j < style.n; ++j) {
            style.id[j] = r.id[j];
            style.entry[j] = r.entry[j];
            style.y[j] = drawnY(r, h, j, s.dy);
        }
        style.left = r.left;
        style.right = r.right;
        style.pitch = r.pitch;
        style.lineH = r.lineH;
        const int at = hostAt(r, h);
        for (int k = 0; k < h.n; ++k) {
            const float rowY = hostY(r, h, k, s.dy);
            // The letters set as the rows' are (pauseRowTextStyle), in Gallery's art's colour.
            float lineH = r.lineH, ty = rowY, tx = r.left;
            if (!pauseSaveUi::pauseRowTextStyle(style, ref, rowY, ox, oy, lang, lineH, ty, tx)) {
                lineH = r.lineH;
                ty = rowY;
                tx = r.left;
            }
            mui::drawText(pauseSaveText::text(labelOf(h.kind[k])), ox + tx, oy + ty, lineH,
                          mui::partInk(ref, 0xFFFFFFu), mui::Align::Left, s.rec[k].fade * partAlpha, ctx, lang);
            if (s.selected && at == k && cursor != 0) {
                const std::uint32_t rec = W(ref);
                const float was = F(rec + 0x20);
                float cpos[2] = {};
                ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = rowY;
                const bool drawn = ::manager::spriteMenuCursorPos(cpos, layer, W(cursor)) != 0;
                ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = was;
                if (drawn)
                    mui::drawPart(cursor, ox + cpos[0], oy + cpos[1], 1.0f, ctx);
            }
        }
    }
    if (titleRecordsOpen()) {
        if (titleCharacterPopupOpen() || s.rushPopup)
            return;
        if (::kernel::platform::photoAlbumEntry::albumOpen()) {
            ::kernel::platform::photoAlbumEntry::albumFrame(
                ::kernel::platform::photoAlbumEntry::AlbumReturn::BonusMaterial);
            return;
        }
        if (s.chooser)
            chooserDraw(pauseSaveUi::ctxFor(layer, records::popMotion(s.chooserT, s.chooserClose).alpha,
                                            pauseSaveUi::cursorEntry(layer)),
                        mui::windowParts(cls), topInk());
        else if (statsIsOpen())
            statsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(cls),
                      topInk());
        else if (achievementsIsOpen())
            achievementsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(cls),
                             topInk());
        else if (modsPageIsOpen())
            modsPageDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(cls),
                         topInk());
        else
            recordsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(cls),
                        topInk());
    }
}

}  // namespace gamecore
