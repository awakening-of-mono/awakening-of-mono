#pragma once
// The Stats window (PC extra, setting stats): five tabs in the Records page's window, opened from its row under Bonus
// Material (ui/title_records_backend.h) and in the pause list (ui/pause_save_ui_backend.h). A stat not reached yet
// reads ???; its count decides, nothing else is stored.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "../../manager/sprite/menu_widgets_backend.h"
#include "colossus_records_backend.h"
#include "pause_save_ui_backend.h"
#include "stats_backend.h"

namespace gamecore {

namespace statsUi {

namespace mui = ::manager::menuui;
namespace rec = ::gamecore::records;
using rec::text;

enum Tab { kJourney, kWorld, kCombat, kColossiTab, kCoopTab, kTabCount };
static_assert(static_cast<int>(kTabCount) <= rec::kTabs);

constexpr float kDim = 0.45f, kLabelAlpha = 0.75f;
constexpr const char* kUnknown = "???";

// ---- the values ----

// One decimal, with the language's own decimal mark.
inline std::string decimal(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    const std::string lang = mui::menuTextLanguage();
    if (lang != "en" && lang != "ja")
        std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

inline std::string filled(const char* key, const std::string& n) {
    std::string s = text(key);
    if (const std::size_t at = s.find("{n}"); at != std::string::npos)
        s.replace(at, 3, n);
    return s;
}

inline std::string clockText(double seconds) {
    if (!(seconds > 0.0))
        return "--:--:--";
    const long long t = static_cast<long long>(seconds);
    char b[32];
    std::snprintf(b, sizeof b, "%02lld:%02lld:%02lld", t / 3600, t / 60 % 60, t % 60);
    return b;
}

// A percentage above 0 reads at least 1.
inline std::string percentText(const char* key, double v) {
    return filled(key, std::to_string(std::max(1L, std::lround(v))));
}

inline int bits(std::uint32_t v) {
    int n = 0;
    for (; v != 0; v &= v - 1)
        ++n;
    return n;
}

inline bool killedIn(const stats::Store& s, int kind) {
    return std::any_of(std::begin(s.kills), std::end(s.kills), [kind](const auto& k) { return k[kind] != 0; });
}

// ---- the tabs of rows ----

struct Row {
    std::string label, value;
    int colossus = -1;  // its icon in place of the value
};
struct Group {
    std::string title;
    std::vector<Row> rows;
};

inline Row row(const char* key, std::string value) {
    return {text(key), std::move(value)};
}
inline Row unknown() {
    return {kUnknown, {}};
}
inline Row count(const char* key, std::uint64_t n) {
    return row(key, std::to_string(n));
}
inline Row secret(const char* key, std::uint64_t n) {
    return n != 0 ? count(key, n) : unknown();
}
inline Row secretTime(const char* key, double t) {
    return t > 0.0 ? row(key, clockText(t)) : unknown();
}
inline Row secretIcon(const char* key, int colossus) {
    return colossus >= 0 ? Row{text(key), {}, colossus} : unknown();
}
inline Row distance(const char* key, double metres) {
    return row(key, filled("stats_km", decimal(metres / 1000.0)));
}

inline Group modes(const char* title, const double (&t)[stats::kModes]) {
    Group g{text(title), {}};
    for (int m = 0; m < stats::kModes; ++m)
        g.rows.push_back(row(rec::kTabKeys[m], clockText(t[m])));
    return g;
}

// The tab's two columns.
inline void groupsOf(int tab, const stats::Store& s, std::vector<Group> (&out)[2]) {
    if (tab == kJourney) {
        out[0] = {modes("stats_play_time", s.playTime),
                  {text("stats_distance"),
                   {distance("stats_on_foot", s.distFoot), distance("stats_on_agro", s.distAgro),
                    distance("stats_swimming", s.distSwim)}}};
        out[1] = {modes("stats_fastest", s.fastest),
                  {text("stats_survival"),
                   {row("stats_highest_fall", s.highestFall > 0.0 ? filled("stats_m", decimal(s.highestFall)) : "--"),
                    row("stats_damage_taken", std::to_string(std::llround(s.damageTaken))),
                    count("stats_times_died", s.deaths)}}};
    } else if (tab == kWorld) {
        out[0] = {{text("stats_exploration"),
                   {count("stats_shrines", static_cast<std::uint64_t>(bits(s.shrines))),
                    count("stats_prayers", s.prayers), count("stats_fruit", s.fruit), secret("stats_tails", s.tails),
                    secret("stats_special_items", static_cast<std::uint64_t>(bits(s.specialItems))),
                    secret("stats_photos", s.photos)}}};
        out[1] = {{text("stats_agro"),
                   {count("stats_agro_calls", s.agroCalls), count("stats_agro_stunts", s.stunts),
                    count("stats_agro_falls", s.agroFalls)}},
                  {text("stats_time_spent"),
                   {secretTime("stats_hawks", s.rideHawk), secretTime("stats_fish", s.rideFish),
                    secretTime("stats_underwater", s.underwater), secretTime("stats_resisting", s.resistLight)}}};
    } else if (tab == kCombat) {
        const double hit = stats::accuracy();
        const std::string accuracy =
            hit < 0.0 ? std::string("--") : filled("stats_percent", std::to_string(static_cast<int>(hit)));
        out[0] = {
            {text("stats_attacks"),
             {count("stats_stabs", s.stabs),
              row("stats_strongest_stab", s.strongestStab > 0.0 ? percentText("stats_percent", s.strongestStab) : "--"),
              count("stats_weak_points", s.sigils), count("stats_arrows_fired", s.arrowsFired),
              count("stats_arrows_hit", s.arrowsHit), secret("stats_harpoons", s.harpoonsThrown),
              row("stats_accuracy", accuracy)}}};
        out[1] = {
            {text("stats_climbing"),
             {row("stats_time_climbing", clockText(s.climbTime)), row("stats_longest_climb", clockText(s.longestClimb)),
              count("stats_thrown_off", s.thrownOff)}},
            {text("stats_highlights"),
             {secretIcon("stats_most_defeated", stats::mostDefeated()),
              secretIcon("stats_deadliest", stats::deadliest()),
              s.closestWin >= 0.0 ? row("stats_closest_win", percentText("stats_health", s.closestWin)) : unknown()}}};
    } else {
        out[0] = {{text("stats_together"),
                   {row("stats_time_played", clockText(s.coopTime)), count("stats_colossi_defeated", s.coopKills)}}};
        out[1] = {{text("stats_revives"),
                   {count("stats_partner_revived", s.partnerRevived), count("stats_times_revived", s.timesRevived),
                    count("stats_times_downed", s.timesDowned)}}};
    }
}

constexpr float kColL[2] = {-222.0f, 20.0f}, kColR[2] = {-20.0f, 222.0f};
constexpr float kGroupTop = -148.0f, kPitch = 31.0f, kGroupGap = 14.0f, kValueGap = 8.0f;

inline void drawGroups(const std::vector<Group>& groups, float x0, float x1, std::uint32_t ink,
                       const mui::DrawCtx& ctx) {
    float y = kGroupTop;
    for (const Group& g : groups) {
        mui::drawText(g.title, (x0 + x1) * 0.5f, y, rec::kGroupLine, ink, mui::Align::Centre, 1.0f, ctx);
        y += kPitch;
        for (const Row& r : g.rows) {
            float valueW = std::max(0.0f, mui::textWidth(r.value, rec::kRowLine));
            if (r.colossus >= 0) {
                valueW = rec::kRowIcon;
                rec::drawBossIcon(rec::iconOf(r.colossus), x1 - rec::kRowIcon * 0.5f, y, rec::kRowIcon, false, 1.0f,
                                  ctx);
            } else {
                mui::drawText(r.value, x1, y, rec::kRowLine, ink, mui::Align::Right, r.value[0] == '-' ? kDim : 1.0f,
                              ctx);
            }
            // A label is set smaller rather than run into a very large value.
            const float w = mui::textWidth(r.label, rec::kRowLine), room = x1 - x0 - valueW - kValueGap;
            mui::drawText(r.label, x0, y, w > room ? rec::kRowLine * room / w : rec::kRowLine, ink, mui::Align::Left,
                          r.label == kUnknown ? kDim : kLabelAlpha, ctx);
            y += kPitch;
        }
        y += kGroupGap;
    }
}

// ---- the Colossi tab ----

// The kills by kind (stats::Kill's order), their total and the deaths.
constexpr int kColTotal = stats::kKills, kColDeaths = kColTotal + 1, kCols = kColDeaths + 1;
constexpr float kColX[kCols] = {-150.0f, -82.0f, -8.0f, 62.0f, 124.0f, 195.0f};

inline void drawColossi(int pageNo, const stats::Store& s, std::uint32_t ink, const mui::DrawCtx& ctx) {
    const mui::Align C = mui::Align::Centre;
    constexpr const char* kHeads[kColDeaths] = {"records_story", "stats_reminiscence", "stats_time_attack",
                                                "records_boss_rush", "boss_rush_total"};
    bool shown[kCols];
    for (int c = 0; c < kCols; ++c)
        shown[c] = c == stats::kStory || c >= stats::kKills || killedIn(s, c);
    mui::drawText(text("stats_defeated"), (kColX[0] + kColX[kColTotal]) * 0.5f, rec::kGroupY, rec::kGroupLine, ink, C,
                  1.0f, ctx);
    mui::drawText(text("stats_deaths"), kColX[kColDeaths], rec::kGroupY, rec::kGroupLine, ink, C, 1.0f, ctx);
    for (int c = 0; c < kColDeaths; ++c)
        mui::drawText(shown[c] ? text(kHeads[c]) : kUnknown, kColX[c], rec::kColHeadY, rec::kColLine, ink, C,
                      shown[c] ? kLabelAlpha : kDim, ctx);
    for (int k = 0; k < rec::kPerPage; ++k) {
        const int i = pageNo * rec::kPerPage + k;
        const float y = rec::rowY(k);
        const std::uint64_t all = stats::totalKills(i);
        if (all == 0) {
            mui::drawText(kUnknown, rec::kRowIconX, y, rec::kRowLine, ink, C, kDim, ctx);
            continue;
        }
        rec::drawBossIcon(rec::iconOf(i), rec::kRowIconX, y, rec::kRowIcon, false, 1.0f, ctx);
        for (int c = 0; c < kCols; ++c) {
            const std::uint64_t n = c == kColTotal ? all : c == kColDeaths ? s.colossusDeaths[i] : s.kills[i][c];
            if (shown[c])
                mui::drawText(std::to_string(n), kColX[c], y, rec::kRowLine, ink, C, n != 0 ? 1.0f : kDim, ctx);
        }
    }
}

// ---- the window ----

inline rec::Page& page() {
    static rec::Page p = [] {
        rec::Page q;
        q.tag = "stats";
        return q;
    }();
    return p;
}

inline std::vector<std::string> tabNames() {
    return {text("stats_journey"), text("stats_world"), text("stats_combat"), text("records_colossi"),
            text("records_mode_coop")};
}

inline void selectTab(rec::Page& p, int tab) {
    if (tab == p.category)
        return;
    p.category = tab;
    p.pageNo = 0;
    p.hoverArrow = 0;
    mui::playSound("SeList_cursor");
}

// The pause menu the window was opened from, and its work word the window's end sets (as the Records page's).
inline rec::PauseHost& pauseHost() {
    static rec::PauseHost h;
    return h;
}
inline void pauseClosed() {
    rec::PauseHost& h = pauseHost();
    if (h.done != 0)
        *reinterpret_cast<std::uint32_t*>(h.done) = 1;
    h = rec::PauseHost{};
}

}  // namespace statsUi

// Opens the window; `closed` runs when it is left.
// Name invented: not in the binary
inline void statsOpen(void (*closed)()) {
    stats::flush();
    records::openPage(statsUi::page(), closed);
}

// Name invented: not in the binary
inline bool statsIsOpen() {
    return statsUi::page().open;
}

// One frame of the open window: the tab buttons change the tab, Left / Right turn the Colossi page, Back closes it.
// Name invented: not in the binary
inline void statsInput() {
    using namespace statsUi;
    rec::Page& p = page();
    if (!p.open)
        return;
    const mui::MenuInput in = p.reader.poll(false);
    if (!rec::stepPage(p, in))
        return;
    if (in.tabPrev || in.tabNext)
        selectTab(p, (p.category + (in.tabPrev ? kTabCount - 1 : 1)) % kTabCount);
    else if ((in.left || in.right) && p.category == kColossiTab)
        rec::turnPage(p, in.left ? -1 : 1);
    rec::mouseInput(p, in, kTabCount, p.category == kColossiTab, &selectTab);
    if (in.back || in.confirm)
        rec::beginClose(p);
}

// The window in the game's window and letters: ink the menu's letter colour, win its window parts.
// Name invented: not in the binary
inline void statsDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                      std::uint32_t ink) {
    using namespace statsUi;
    rec::Page& p = page();
    if (!p.open)
        return;
    const rec::PopMotion m = rec::popMotion(p.t, p.closeAt);
    if (m.alpha <= 0.0f)
        return;
    mui::DrawCtx ctx = base;
    ctx.alpha *= m.alpha;
    const stats::Store& s = stats::view();
    mui::drawWindow(rec::kX0, rec::kY0, rec::kX1, rec::kY1, win, ink, ctx);
    const std::string title = text("title_stats");
    mui::drawText(title, rec::kTitleX, rec::kTitleY, rec::titleLine(), ink, mui::Align::Left, 1.0f, ctx);
    const float titleEnd = rec::drawModdedMark(title, ink, ctx, rec::moddedRuns());
    rec::drawTabRow(tabNames(), ctx, ink, p.category, titleEnd, p);
    std::vector<mui::LegendItem> legend = {rec::tabsItem()};
    if (p.category == kColossiTab) {
        rec::drawPageArrows(p, ctx);
        legend.push_back(ngPopup::directionItem(text("ach_page"), false, false));
        drawColossi(p.pageNo, s, ink, ctx);
    } else {
        std::vector<Group> groups[2];
        groupsOf(p.category, s, groups);
        for (int c = 0; c < 2; ++c)
            drawGroups(groups[c], kColL[c], kColR[c], ink, ctx);
    }
    legend.push_back(pauseSaveUi::backItem());
    p.legend = mui::drawLegend(legend, pauseSaveUi::kLegendY, ink, ctx);
}

// Name invented: not in the binary
inline void statsOpenPause(std::uint32_t obj, std::uint32_t cls, std::uintptr_t done) {
    statsUi::pauseHost() = {obj, cls, done};
    statsOpen(&statsUi::pauseClosed);
}

// Once per pause-script frame (pauseListDraw): the window's input and draw while the pause has it open.
// Name invented: not in the binary
inline void statsPauseFrame() {
    using namespace statsUi;
    const rec::PauseHost h = pauseHost();
    if (h.obj == 0 || !page().open)
        return;
    statsInput();
    if (!page().open)
        return;
    const std::uint32_t layer = pauseSaveUi::pauseListLayer(h.obj, h.cls);
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    statsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(h.cls),
              mui::partInk(it.n > 0 ? it.entry[0] : 0u, 0xFFFFFFu));
}

// Stats is open over the pause list.
// Name invented: not in the binary
inline bool statsPauseOpen() {
    return statsUi::pauseHost().obj != 0 && statsUi::page().open;
}

}  // namespace gamecore
