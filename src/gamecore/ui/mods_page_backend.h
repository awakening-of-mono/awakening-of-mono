#pragma once
// The Mods page (PC upgrade): the installed mods in load order, in the
// Records page's window and letters, opened from the title list's Mods row while a mod is installed or developer mode
// is on (ui/title_coop_backend.h), else from a row under Bonus Material (ui/title_records_backend.h). Per mod its
// name, version, author, description, on or off, and its errors and conflicts; Confirm turns it on or off, L1 / R1
// move it in the load order (a dependency always stays first), the other face button adds one from a file. The first
// mod turned on asks once, through a notice that mods can change the game or stop it working. Leaving the page with a
// change that needs a restart asks to restart.
#include <SDL.h>
#ifdef _WIN32
#include "../../kernel/platform/sdl_syswm_backend.h"
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../../kernel/platform/file_picker_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/window_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "colossus_records_backend.h"
#include "pause_save_ui_backend.h"

namespace gamecore {

namespace modsPage {

namespace mui = ::manager::menuui;
namespace rec = ::gamecore::records;
namespace mp = ::kernel::platform;

constexpr int kRows = 5;
constexpr float kListX = rec::kX0 + 28.0f, kCursorX = rec::kX0 + 15.0f, kRightX = rec::kX1 - 16.0f;
constexpr float kListTop = -158.0f, kRowH = 40.0f, kNameDy = 12.0f, kMetaDy = 28.0f;
constexpr float kSetH = 22.0f, kSetDy = 11.0f, kSetX = kListX + 14.0f, kListH = kRowH * kRows;
constexpr float kRuleY = kListTop + kRowH * kRows + 4.0f, kDescTop = kRuleY + 13.0f,
                kDescW = rec::kX1 - rec::kX0 - 40.0f;
constexpr std::uint32_t kWarnInk = mui::kPopupWarnInk;

enum class Ask { None, Notice, Restart, Result, Picking };

// A description as drawn: its line height and lines (the first three are drawn). shown: the lines drawn so far; the
// first time, one more each frame from the frame after its layout, so no frame also draws a new line's letters.
struct DescFit {
    float lineH = 0.0f;
    std::vector<std::string> lines;
    mutable std::size_t shown = 0;
};
// The description being laid out: the size being fitted (the Table line shrunk by 0.93 `shrink` times), whether its
// line count is known, and the widths measured at that size. Then, paragraph by paragraph, the widths wrapBalancedBy
// asks for, measured ahead: its tokens (up to `k`), and the lines from tok[a] that it can break at, the one joining
// tok[a..b) being next (`run` holds tok[a..b - 1) joined).
struct DescJob {
    std::string key;
    float lineH = 0.0f;
    int shrink = 0;
    bool counted = false, paraOpen = false, ahead = false;
    std::unordered_map<std::string, float> widths;
    std::size_t para = 0, paraEnd = 0, k = 0, a = 0, b = 0;
    std::vector<std::string> tok, over;  // over: the lines found wider than kDescW
    std::string joint, run;
};
constexpr double kDescBudgetMs = 2.5;  // a frame's time laying out a description
constexpr int kDescMinWidths = 8;
constexpr double kSlowToggleMs = 33.0;  // two frames: a toggle that took longer last time shows the bar
constexpr float kBusyHold = 0.3f;       // seconds the finished bar stays

struct Pick {
    mp::PickResult result;
    std::atomic<bool> done{false};
};
struct Page {
    bool open = false;
    void (*closed)() = nullptr;
    mui::MenuInputReader reader;
    float t = 0.0f, closeAt = -1.0f;
    bool ready = false;
    int sel = 0, top = 0;
    int setSel = -1;  // the selected mod's setting under the cursor; -1: the mod's own row
    std::vector<mp::ModStatus> mods;
    std::vector<std::string> turnedOff;
    std::set<std::string> enabledAtStart;  // the first time the page opened: the start's enabled mods
    bool startTaken = false;
    bool askRestart = true;  // false from Options, which the pause menu opens too
    Ask ask = Ask::None;
    int askSel = 0;
    std::string askText, toggleId, flash;
    float flashT = 0.0f;
    std::vector<mui::LegendHit> legend;
    std::uint32_t bar = 0;       // the level bar's part, from the last draw
    std::shared_ptr<Pick> pick;  // while the file dialog is open; its thread shares it, as the game may close first
    std::map<std::string, DescFit> descFits;  // by descKey, kept across opens
    DescJob descJob;
    std::uint32_t draws = 0;  // modsPageDraw's frames
    // A toggle that may hold the frame runs once the bar and its line have been on screen for a frame (requestToggle);
    // the page takes no other input until it has, and a Back meanwhile leaves after it.
    std::string busyId, busyLine;
    bool busyOn = false, busyLeave = false;
    std::uint32_t busyFrom = 0;  // `draws` when it was asked for
    int busyInputs = 0;
    float busyUntil = -1.0f;            // the finished bar stays until then
    std::set<std::string> slowToggles;  // toggleKey of each toggle that took over kSlowToggleMs its last time
};
inline Page& page() {
    static Page p;
    return p;
}

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}
inline std::string fill(std::string s, const char* key, const std::string& v) {
    const std::string k = std::string("{") + key + "}";
    for (std::size_t at = s.find(k); at != std::string::npos; at = s.find(k, at + v.size()))
        s.replace(at, k.size(), v);
    return s;
}
// The loader's reason in the player's words; its developer text stays in the log and the F12 window.
inline std::string playerReason(const std::string& key, const std::string& arg) {
    return key.empty() ? std::string() : fill(text(key.c_str()), "arg", arg);
}

// The list's rows from p.top down, as far as they fit: each mod, and the selected mod's settings under it.
struct ListRow {
    int mod = 0, set = -1;
    float y = 0.0f, h = 0.0f;
};
inline std::vector<ListRow> listRows(const Page& p) {
    std::vector<ListRow> rows;
    float y = kListTop;
    for (int i = p.top; i < static_cast<int>(p.mods.size()); ++i) {
        if (y + kRowH > kListTop + kListH + 0.5f)
            break;
        rows.push_back({i, -1, y, kRowH});
        y += kRowH;
        if (i != p.sel)
            continue;
        for (int k = 0; k < static_cast<int>(p.mods[i].settings.size()); ++k) {
            if (y + kSetH > kListTop + kListH + 0.5f)
                break;
            rows.push_back({i, k, y, kSetH});
            y += kSetH;
        }
    }
    return rows;
}

// The first mod shown, so that the cursor's row is in the list.
inline void fitTop(Page& p) {
    p.top = std::clamp(p.top, 0, std::max(0, p.sel));
    const float below = kRowH + kSetH * static_cast<float>(p.setSel + 1);  // the selected mod's row to the cursor's
    while (p.top < p.sel && kRowH * static_cast<float>(p.sel - p.top) + below > kListH + 0.5f)
        ++p.top;
}

// A setting's value as the page shows it.
inline std::string settingText(const mp::ModSetting& s) {
    if (s.type == "toggle")
        return text(s.value >= 0.5 ? "choice_on" : "choice_off");
    if (s.type == "choice")
        return s.choices[static_cast<std::size_t>(s.value)];
    char buf[32];
    const bool whole = s.step >= 1.0 && std::floor(s.step) == s.step && std::floor(s.min) == s.min;
    std::snprintf(buf, sizeof buf, whole ? "%.0f" : s.step >= 0.1 ? "%.1f" : "%.2f", s.value);
    return buf;
}

// A setting's values, in order, and the index of its value: a slider's min..max by step.
inline int settingCount(const mp::ModSetting& s) {
    if (s.type == "toggle")
        return 2;
    if (s.type == "choice")
        return static_cast<int>(s.choices.size());
    return s.step > 0.0 ? static_cast<int>(std::lround((s.max - s.min) / s.step)) + 1 : 1;
}
inline int settingIndex(const mp::ModSetting& s) {
    if (s.type == "toggle")
        return s.value >= 0.5 ? 1 : 0;
    const double i = s.type == "choice" ? s.value : s.step > 0.0 ? (s.value - s.min) / s.step : 0.0;
    return std::clamp(static_cast<int>(std::lround(i)), 0, std::max(0, settingCount(s) - 1));
}
inline double settingValueAt(const mp::ModSetting& s, int i) {
    if (s.type == "slider")
        return std::clamp(s.min + s.step * i, s.min, s.max);
    return static_cast<double>(i);
}
// A slider of 11 to 17 values takes the level bar, a block a value, as the Options rows do; past 17 the blocks grow
// too thin, and the value goes between side triangles.
inline bool levelSetting(const mp::ModSetting& s, std::uint32_t bar) {
    return bar != 0 && s.type == "slider" && settingCount(s) >= mui::kLevelArtBlocks && settingCount(s) <= 17;
}

// A setting's value cell, right-aligned at kRightX: the value between side triangles, or the level bar and its
// number. x0: the cell's left edge; lx / rx: the triangles' centres; barX: the bar's left edge; numX: its number's.
struct SetCell {
    float x0 = 0, lx = 0, rx = 0, barX = 0, numX = 0;
};
constexpr float kSetArrowW = 8.0f, kSetArrowGap = 5.0f, kSetNumGap = 6.0f;
inline SetCell setCell(const mp::ModSetting& s, float line, std::uint32_t bar) {
    float w = 0.0f;
    for (int i = 0; i < settingCount(s); ++i) {
        mp::ModSetting at = s;
        at.value = settingValueAt(s, i);
        w = std::max(w, mui::textWidth(settingText(at), line));
    }
    SetCell c;
    if (levelSetting(s, bar)) {
        float bw = 0.0f, bh = 0.0f;
        mui::partSize(bar, bw, bh);
        c.numX = kRightX - w;
        c.barX = c.numX - kSetNumGap - bw;
        c.x0 = c.barX;
    } else {
        c.rx = kRightX - kSetArrowW * 0.5f;
        c.lx = c.rx - kSetArrowW - 2.0f * kSetArrowGap - w;
        c.x0 = c.lx - kSetArrowW * 0.5f;
    }
    return c;
}

// A description is drawn in at most three lines: wrapBalanced at the Table line, shrunk by 0.93 up to four times while
// it wraps to more. wrapBalanced measures every line it could break at (Beach Episode's description: ~4,400 widths,
// ~110 ms a size), so the page takes each size's line count from the greedy wrap, whose count wrapBalanced keeps, then
// measures the chosen size's candidate lines kDescBudgetMs a frame, and runs wrapBalancedBy once all are kept.
inline std::string descKey(const std::string& text) {
    return mui::menuTextLanguage() + '\x1f' + std::to_string(::manager::textRoleLine(::manager::TextRole::Table)) +
           '\x1f' + text;
}
inline const DescFit* descFit(const Page& p, const std::string& text) {
    const auto it = p.descFits.find(descKey(text));
    return it == p.descFits.end() ? nullptr : &it->second;
}

// Measures ahead what wrapBalancedBy will measure, as it splits and joins: per paragraph each token, and for each
// token a the lines tok[a..b) for b on until one is wider than kDescW (where its DP stops). False when `cut` stopped it.
template <class Width> bool measureAhead(DescJob& j, const std::string& text, const Width& width, const bool& cut) {
    while (!j.ahead) {
        if (!j.paraOpen) {
            j.paraEnd = text.find('\n', j.para);
            const std::string para =
                text.substr(j.para, j.paraEnd == std::string::npos ? std::string::npos : j.paraEnd - j.para);
            bool cjk = false;
            for (std::size_t i = 0; i < para.size(); i += mui::utf8Len(static_cast<unsigned char>(para[i])))
                cjk = cjk || static_cast<unsigned char>(para[i]) >= 0xE2;
            j.tok.clear();
            for (std::size_t i = 0; cjk && i < para.size();) {
                const std::size_t n = std::min(mui::utf8Len(static_cast<unsigned char>(para[i])), para.size() - i);
                j.tok.push_back(para.substr(i, n));
                i += n;
            }
            for (std::size_t i = 0; !cjk && i <= para.size();) {
                std::size_t e = para.find(' ', i);
                if (e == std::string::npos)
                    e = para.size();
                if (e > i)
                    j.tok.push_back(para.substr(i, e - i));
                i = e + 1;
            }
            j.joint = cjk ? "" : " ";
            j.k = j.a = j.b = 0;
            j.run.clear();
            j.paraOpen = true;
        }
        for (; j.k < j.tok.size(); ++j.k) {
            width(j.tok[j.k]);
            if (cut)
                return false;
        }
        while (j.a < j.tok.size()) {
            std::string next = j.b > j.a ? j.run + j.joint + j.tok[j.b] : j.tok[j.b];
            const std::size_t x0 = next.find_first_not_of(' '), x1 = next.find_last_not_of(' ');
            std::string line = x0 == std::string::npos ? std::string() : next.substr(x0, x1 - x0 + 1);
            const float w = width(line);
            if (cut)
                return false;
            j.run = std::move(next);
            if (w > kDescW)
                j.over.push_back(std::move(line));
            if (++j.b == j.tok.size() || w > kDescW) {
                j.b = ++j.a;
                j.run.clear();
            }
        }
        j.paraOpen = false;
        if (j.paraEnd == std::string::npos)
            j.ahead = true;
        else
            j.para = j.paraEnd + 1;
    }
    return true;
}

// One frame's budget of laying out `text`; its fit lands in p.descFits once every width it needs is measured.
inline void layDescription(Page& p, const std::string& text) {
    const std::string key = descKey(text);
    DescJob& j = p.descJob;
    if (j.key != key) {
        j = DescJob{};
        j.key = key;
        j.lineH = ::manager::textRoleLine(::manager::TextRole::Table);
    }
    const std::string lang = mui::menuTextLanguage();
    const std::uint64_t end =
        SDL_GetPerformanceCounter() +
        static_cast<std::uint64_t>(kDescBudgetMs * 1e-3 * static_cast<double>(SDL_GetPerformanceFrequency()));
    bool cut = false;
    int measured = 0;  // a few each frame whatever the replay of the kept ones took, so it always moves on
    auto width = [&](const std::string& t) {
        if (const auto it = j.widths.find(t); it != j.widths.end())
            return it->second;
        if (measured >= kDescMinWidths && SDL_GetPerformanceCounter() > end) {
            cut = true;
            return std::numeric_limits<float>::max();
        }
        ++measured;
        return j.widths[t] = mui::textWidth(t, j.lineH, lang);
    };
    while (!j.counted) {
        const std::size_t n = mui::wrapLinesBy(text, kDescW, width).size();
        if (cut)
            return;
        if (n <= 3 || j.shrink == 4) {
            j.counted = true;
            break;
        }
        ++j.shrink;
        j.lineH *= 0.93f;
        j.widths.clear();
    }
    if (!j.ahead) {
        measureAhead(j, text, width, cut);
        return;
    }
    // Every width wrapBalancedBy uses is kept. Its DP also reaches lines past one that is already too wide (it skips
    // break points no fit follows, then measures a longer line), only to find them too wide and stop: such a line
    // holds the too-wide one and more, so that one's width answers it the same. Anything else is measured now.
    auto kept = [&](const std::string& t) {
        if (const auto it = j.widths.find(t); it != j.widths.end())
            return it->second;
        for (const std::string& o : j.over)
            if (t.size() > o.size() && t.compare(0, o.size(), o) == 0)
                return j.widths[o];
        return j.widths[t] = mui::textWidth(t, j.lineH, lang);
    };
    mui::DisplayMap dm;
    std::vector<std::string> lines =
        mui::displayMap(dm) ? mui::wrapBalancedBy(text, kDescW, kept) : mui::wrapLinesBy(text, kDescW, kept);
    p.descFits[key] = {j.lineH, std::move(lines)};
    j = DescJob{};
}

// The frame's layout work: the selected mod's description first, then the others' in list order.
inline void layDescriptions(Page& p) {
    const int n = static_cast<int>(p.mods.size());
    for (int k = 0; k < n; ++k) {
        const std::string& text = p.mods[static_cast<std::size_t>((p.sel + k) % n)].description;
        if (!text.empty() && descFit(p, text) == nullptr) {
            layDescription(p, text);
            return;
        }
    }
}

inline void refresh(Page& p) {
    p.mods = mp::modsStatus();
    p.turnedOff = mp::modsTurnedOffAtStart();
    if (!p.startTaken) {
        p.startTaken = true;
        for (const mp::ModStatus& m : p.mods)
            if (m.enabled)
                p.enabledAtStart.insert(m.id);
    }
    if (p.sel >= static_cast<int>(p.mods.size()))
        p.sel = std::max(0, static_cast<int>(p.mods.size()) - 1);
    const int sets = p.mods.empty() ? 0 : static_cast<int>(p.mods[p.sel].settings.size());
    p.setSel = std::min(p.setSel, sets - 1);
    fitTop(p);
}

inline bool turnedOffAtStart(const Page& p, const std::string& id) {
    return std::find(p.turnedOff.begin(), p.turnedOff.end(), id) != p.turnedOff.end();
}
inline bool refused(const mp::ModStatus& m) {
    return m.state == "refused" && !m.enabled;
}
// Switched, and in force only from the next start: assets apply at startup.
inline bool waitsForRestart(const Page& p, const mp::ModStatus& m) {
    return m.hasAssets && m.enabled != (p.enabledAtStart.count(m.id) != 0);
}

// Until that start its Lua runs without its asset groups, so what fails then says nothing about the mod.
inline bool showsErrors(const Page& p, const mp::ModStatus& m) {
    return !m.errors.empty() && !waitsForRestart(p, m);
}

inline void say(Page& p, const std::string& line) {
    p.flash = line;
    p.flashT = 4.0f;
}

inline void openAsk(Page& p, Ask a, const std::string& message) {
    p.ask = a;
    p.askSel = 0;
    p.askText = message;
}

inline std::string toggleKey(const std::string& id, bool on) {
    return id + (on ? " on" : " off");
}

inline void toggle(Page& p, const mp::ModStatus& m, bool on, bool sound = true) {
    const std::uint64_t t0 = SDL_GetPerformanceCounter();
    mp::modsToggle(m.id, on);
    const double ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                      static_cast<double>(SDL_GetPerformanceFrequency());
    if (ms > kSlowToggleMs)
        p.slowToggles.insert(toggleKey(m.id, on));
    else
        p.slowToggles.erase(toggleKey(m.id, on));
    std::fprintf(stderr, "[mods-page] %s turned %s\n", m.id.c_str(), on ? "on" : "off");
    std::fflush(stderr);
    if (sound)
        mui::playSound("SeList_decide");
    refresh(p);
}

// A toggle that may hold the frame past two: a mod's first load in this start (it may read back or convert a music
// track), or one that took longer before. It waits a frame behind the bar.
inline bool slowToggle(const Page& p, const mp::ModStatus& m, bool on) {
    return (on && m.loads == 0) || p.slowToggles.count(toggleKey(m.id, on)) != 0;
}

inline void requestToggle(Page& p, const mp::ModStatus& m, bool on) {
    if (!slowToggle(p, m, on)) {
        toggle(p, m, on);
        return;
    }
    p.busyId = m.id;
    p.busyOn = on;
    p.busyLeave = false;
    p.busyFrom = p.draws;
    p.busyInputs = 0;
    p.busyLine = fill(text(on ? "mods_turning_on" : "mods_turning_off"), "name", m.name.empty() ? m.id : m.name);
    mui::playSound("SeList_decide");
    std::fprintf(stderr, "[mods-page] turning %s %s behind the bar\n", m.id.c_str(), on ? "on" : "off");
    std::fflush(stderr);
}

inline void startPick(Page& p) {
    if (const char* f = std::getenv("AOM_MODS_ADD_FILE"); f && *f) {
        p.pick = std::make_shared<Pick>();
        p.pick->result = {mp::PickKind::Picked, f};
        p.pick->done = true;
        p.ask = Ask::Picking;
        return;
    }
    void* owner = nullptr;
#ifdef _WIN32
    SDL_SysWMinfo wmi;
    SDL_VERSION(&wmi.version);
    if (SDL_Window* w = ::kernel::platform::HostWindowBackend::get().window; w && SDL_GetWindowWMInfo(w, &wmi))
        owner = wmi.info.win.window;
#endif
    p.ask = Ask::Picking;
    p.pick = std::make_shared<Pick>();
    const std::string title = text("mods_pick_title");
    std::thread([pick = p.pick, title, owner] {
        pick->result = mp::pickModFile(title.c_str(), owner);
        pick->done = true;
    }).detach();
}

// The dialog answered: install what it chose and say how that went.
inline void finishPick(Page& p) {
    const mp::PickResult pick = std::move(p.pick->result);
    p.pick.reset();
    if (pick.kind == mp::PickKind::TypePath) {
        openAsk(p, Ask::Result, text("mods_add_unavailable"));
        return;
    }
    if (pick.kind == mp::PickKind::Refused) {
        const std::string why = playerReason(pick.reasonKey, {});
        openAsk(p, Ask::Result, fill(text("mods_add_failed"), "why", why));
        std::fprintf(stderr, "[mods-page] add from file: %s (shown: %s)\n", pick.reasonKey.c_str(), why.c_str());
        std::fflush(stderr);
        return;
    }
    if (pick.kind != mp::PickKind::Picked) {
        p.ask = Ask::None;
        std::fprintf(stderr, "[mods-page] add from file: nothing chosen\n");
        return;
    }
    const std::filesystem::path chosen = ::kernel::platform::dataPathFromUtf8(pick.path.c_str());
    const mp::ModInstall r = mp::modsInstall(chosen);
    if (pick.temporary) {
        std::error_code ec;
        std::filesystem::remove(chosen, ec);
    }
    refresh(p);
    if (r.ok) {
        for (std::size_t i = 0; i < p.mods.size(); ++i)
            if (p.mods[i].id == r.id)
                p.sel = static_cast<int>(i);
        refresh(p);
        openAsk(p, Ask::Result, fill(text("mods_added"), "name", r.name));
    } else {
        openAsk(p, Ask::Result, fill(text("mods_add_failed"), "why", playerReason(r.reasonKey, r.reasonArg)));
    }
    std::fprintf(stderr, "[mods-page] add from file: %s\n",
                 r.ok ? ("added " + r.id).c_str()
                      : (r.why + " (shown: " + playerReason(r.reasonKey, r.reasonArg) + ")").c_str());
    std::fflush(stderr);
}

inline void close(Page& p) {
    mui::playSound("SeList_cancel");
    p.closeAt = p.t;
    std::fprintf(stderr, "[mods-page] closed\n");
    std::fflush(stderr);
}

// Back: the restart question when a change needs one, else closed.
inline void leave(Page& p) {
    if (p.askRestart && mp::modsRestartNeeded()) {
        mui::playSound("SeList_decide");
        openAsk(p, Ask::Restart, text("mods_restart_q"));
        std::fprintf(stderr, "[mods-page] leaving with a change that needs a restart: asking\n");
        std::fflush(stderr);
    } else {
        close(p);
    }
}

// The toggle behind the bar, once the bar has been drawn on an earlier frame than this one's (two draws, whichever of
// input and draw comes first in a frame).
inline void runBusy(Page& p) {
    if (p.draws < p.busyFrom + 2 && ++p.busyInputs < 6)
        return;
    const auto it =
        std::find_if(p.mods.begin(), p.mods.end(), [&](const mp::ModStatus& m) { return m.id == p.busyId; });
    if (it != p.mods.end()) {
        const mp::ModStatus m = *it;
        toggle(p, m, p.busyOn, false);
    }
    p.busyId.clear();
    p.busyUntil = p.t + kBusyHold;
    if (p.busyLeave)
        leave(p);
}

inline int askRows(Ask a) {
    return a == Ask::Notice || a == Ask::Restart ? 2 : a == Ask::Result ? 1 : 0;
}

inline void askInput(Page& p, const mui::MenuInput& in) {
    if (p.ask == Ask::Picking) {
        if (p.pick && p.pick->done)
            finishPick(p);
        return;
    }
    const int rows = askRows(p.ask);
    if ((in.up || in.down) && rows > 1) {
        p.askSel = (p.askSel + 1) % rows;
        mui::playSound("SeList_cursor");
        return;
    }
    const bool yes = in.confirm && p.askSel == 0;
    const bool no = in.back || (in.confirm && p.askSel == 1);
    if (!yes && !no)
        return;
    const Ask a = p.ask;
    p.ask = Ask::None;
    if (a == Ask::Notice) {
        std::fprintf(stderr, "[mods-page] first-use notice answered: %s\n", yes ? "turn on" : "cancel");
        if (!yes) {
            mui::playSound("SeList_cancel");
            return;
        }
        mp::modsSetNoticeSeen();
        const auto it =
            std::find_if(p.mods.begin(), p.mods.end(), [&](const mp::ModStatus& m) { return m.id == p.toggleId; });
        if (it != p.mods.end()) {
            const mp::ModStatus m = *it;
            requestToggle(p, m, true);
        }
    } else if (a == Ask::Restart) {
        std::fprintf(stderr, "[mods-page] restart question answered: %s\n", yes ? "restart now" : "later");
        if (yes)
            mp::modsRequestRestart();
        close(p);
    } else {
        mui::playSound("SeList_decide");
    }
}

// One frame of input while the page is open.
inline void pageInput(Page& p) {
    const mui::MenuInput in = p.reader.poll(false);
    p.t += rec::frameStep();
    p.flashT = std::max(0.0f, p.flashT - rec::frameStep());
    if (p.closeAt >= 0.0f) {
        if (p.t - p.closeAt < rec::kPopOut)
            return;
        p.open = false;
        if (p.closed != nullptr)
            p.closed();
        return;
    }
    if (!p.ready) {
        if (p.t >= rec::kPopIn)
            p.ready = true;
        return;
    }
    if (p.ask != Ask::None) {
        askInput(p, in);
        return;
    }
    const int n = static_cast<int>(p.mods.size());
    bool backHit = in.back, confirmHit = in.confirm;
    if (in.mouseValid && in.mousePressed)
        for (const mui::LegendHit& h : p.legend)
            if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                backHit = backHit || h.action == mui::LegendAction::Back;
                confirmHit = confirmHit || h.action == mui::LegendAction::Confirm;
            }
    if (!p.busyId.empty()) {
        p.busyLeave = p.busyLeave || backHit;
        runBusy(p);
        return;
    }
    if (backHit) {
        leave(p);
        return;
    }
    if (in.restore) {
        mui::playSound("SeList_decide");
        std::fprintf(stderr, "[mods-page] add from file\n");
        startPick(p);
        return;
    }
    if (n == 0)
        return;
    for (const ListRow& r : listRows(p))
        ::kernel::touchpad::menuItem(rec::kX0, r.y, rec::kX1, r.y + r.h);
    const int was = p.sel, wasSet = p.setSel;
    const int sets = static_cast<int>(p.mods[p.sel].settings.size());
    int clickDir = 0, clickAt = -1;  // a press on the selected setting's triangle, or its level bar's value
    if (in.up) {
        if (p.setSel >= 0) {
            --p.setSel;
        } else {
            p.sel = (p.sel + n - 1) % n;
        }
    } else if (in.down) {
        if (p.setSel + 1 < sets) {
            ++p.setSel;
        } else {
            p.sel = (p.sel + 1) % n;
            p.setSel = -1;
        }
    }
    if (in.mouseValid && (in.mouseMoved || in.mousePressed) && in.mouseX >= rec::kX0 && in.mouseX <= rec::kX1) {
        for (const ListRow& r : listRows(p)) {
            if (in.mouseY < r.y || in.mouseY >= r.y + r.h)
                continue;
            if (in.mousePressed && r.mod == p.sel && r.set == p.setSel) {
                if (r.set >= 0) {
                    const mp::ModSetting& s = p.mods[r.mod].settings[r.set];
                    const float small = ::manager::textRoleLine(::manager::TextRole::Table);
                    const SetCell c = setCell(s, small, p.bar);
                    if (levelSetting(s, p.bar) && in.mouseX >= c.barX - 2.0f && in.mouseX < c.numX)
                        clickAt = mui::levelValueAt(p.bar, in.mouseX - c.barX, settingCount(s));
                    else if (!levelSetting(s, p.bar) && std::abs(in.mouseX - c.lx) <= kSetArrowW)
                        clickDir = -1;
                    else if (!levelSetting(s, p.bar) && std::abs(in.mouseX - c.rx) <= kSetArrowW)
                        clickDir = 1;
                    else
                        confirmHit = true;
                } else {
                    confirmHit = true;
                }
            }
            if (r.mod != p.sel)
                p.setSel = -1;
            else
                p.setSel = r.set;
            p.sel = r.mod;
            break;
        }
    }
    if (p.sel != was || p.setSel != wasSet) {
        mui::playSound("SeList_cursor");
        fitTop(p);
        if (p.setSel >= 0)
            std::fprintf(stderr, "[mods-page] cursor on %s setting %s (%d of %d)\n", p.mods[p.sel].id.c_str(),
                         p.mods[p.sel].settings[p.setSel].id.c_str(), p.setSel + 1,
                         static_cast<int>(p.mods[p.sel].settings.size()));
        else
            std::fprintf(stderr, "[mods-page] cursor on %s (%d of %d)\n", p.mods[p.sel].id.c_str(), p.sel + 1, n);
    }
    const mp::ModStatus m = p.mods[p.sel];
    if (p.setSel >= 0) {
        const mp::ModSetting& s = m.settings[p.setSel];
        int dir = in.right ? 1 : in.left ? -1 : clickDir;
        const bool cycle = dir == 0 && confirmHit && s.type != "slider";
        if (cycle)
            dir = 1;
        if (dir == 0 && clickAt < 0)
            return;
        double v = s.value;
        if (clickAt >= 0)
            v = settingValueAt(s, clickAt);
        else if (cycle)
            v = settingValueAt(s, (settingIndex(s) + 1) % std::max(1, settingCount(s)));
        else
            v = settingValueAt(s, std::clamp(settingIndex(s) + dir, 0, settingCount(s) - 1));
        if (v == s.value) {
            mui::playSound("SeList_cancel");
            return;
        }
        mp::modsSetSetting(m.id, s.id, v);
        mui::playSound("SeList_cursor");
        refresh(p);
        std::fprintf(stderr, "[mods-page] %s: %s is %s\n", m.id.c_str(), s.label.c_str(),
                     settingText(p.mods[p.sel].settings[p.setSel]).c_str());
        std::fflush(stderr);
        return;
    }
    if (in.tabPrev || in.tabNext) {
        const int r = mp::modsMove(m.id, in.tabPrev ? -1 : 1);
        if (r > 0) {
            p.sel += in.tabPrev ? -1 : 1;
            refresh(p);
            mui::playSound("SeList_cursor");
        } else {
            mui::playSound("SeList_cancel");
            if (r < 0)
                say(p, text("mods_order_held"));
            std::fprintf(stderr, "[mods-page] %s not moved %s: %s\n", m.id.c_str(), in.tabPrev ? "up" : "down",
                         r < 0 ? "a dependency holds it" : "already at that end");
        }
        std::fflush(stderr);
        return;
    }
    if (confirmHit) {
        if (!m.enabled && refused(m)) {
            mui::playSound("SeList_cancel");
            say(p, text("mods_refused"));
            return;
        }
        if (!m.enabled && !mp::modsNoticeSeen()) {
            mui::playSound("SeList_decide");
            p.toggleId = m.id;
            openAsk(p, Ask::Notice, text("mods_notice"));
            std::fprintf(stderr, "[mods-page] first-use notice shown\n");
            std::fflush(stderr);
            return;
        }
        requestToggle(p, m, !m.enabled);
    }
}

// The second line of a row: version and author, then what the player should know.
inline std::string metaLine(const Page& p, const mp::ModStatus& m) {
    std::string s = m.author.empty() ? fill(text("mods_version"), "v", m.version)
                                     : fill(fill(text("mods_version_by"), "v", m.version), "a", m.author);
    auto add = [&](const std::string& part) { s += "  \xC2\xB7  " + part; };
    if (m.version.empty())
        s.clear();
    if (refused(m) || (m.enabled && (m.state == "refused" || m.state == "errored")))
        add(text("mods_refused"));
    if (showsErrors(p, m))
        add(fill(text("mods_errors"), "n", std::to_string(m.errors.size())));
    if (!m.conflicts.empty())
        add(fill(text("mods_conflicts"), "n", std::to_string(m.conflicts.size())));
    if (waitsForRestart(p, m))
        add(text("info_applies_after_restart"));
    if (!m.enabled && turnedOffAtStart(p, m.id))
        add(text("mods_turned_off"));
    if (s.compare(0, 5, "  \xC2\xB7  ") == 0)
        s.erase(0, 5);
    return s;
}

// The line under the description: why it is refused or stopped, what it needs, or the older API it was made for.
inline std::string noteLine(const Page& p, const mp::ModStatus& m) {
    std::string why = !m.reasonKey.empty() ? playerReason(m.reasonKey, m.reasonArg)
                      : showsErrors(p, m)  ? text("mods_why_error")
                                           : std::string();
    if (why.empty() && !m.dependencies.empty()) {
        std::string list;
        for (const std::string& d : m.dependencies)
            list += (list.empty() ? "" : ", ") + d;
        why = fill(text("mods_needs"), "list", list);
    }
    if (why.empty() && m.api > 0 && m.api < mp::kModApiVersion)
        why = fill(fill(text("mods_old_api"), "arg", std::to_string(m.api)), "now", std::to_string(mp::kModApiVersion));
    return why;
}

inline void drawFitted(const std::string& s, float x, float y, float line, float room, std::uint32_t ink, mui::Align a,
                       float alpha, const mui::DrawCtx& ctx) {
    const float w = mui::textWidth(s, line);
    mui::drawText(s, x, y, w > room && w > 0.0f ? line * room / w : line, ink, a, alpha, ctx);
}

inline void drawAsk(const Page& p, std::uint32_t ink, const mui::DrawCtx& ctx, const mui::WindowParts& win) {
    mui::DrawCtx c = ctx;
    c.window = win;
    c.windowBacked = true;
    std::vector<mui::PopupRow> rows;
    auto row = [&](const char* key) {
        mui::PopupRow r;
        r.text = text(key);
        rows.push_back(r);
    };
    if (p.ask == Ask::Notice) {
        row("mods_turn_on");
        row("mods_cancel");
    } else if (p.ask == Ask::Restart) {
        row("mods_restart_now");
        row("mods_later");
    } else if (p.ask == Ask::Result) {
        row("popup_ok");
    }
    const std::string msg = p.ask == Ask::Picking ? text("mods_picking") : p.askText;
    mui::drawPopup(msg, rows, rows.empty() ? -1 : p.askSel, ink, c, mui::popupBottomAbove(mui::kLegendY));
    if (p.ask != Ask::Picking)
        mui::drawLegend({pauseSaveUi::confirmItem(), pauseSaveUi::backItem()}, pauseSaveUi::kLegendY, ink, ctx);
}

}  // namespace modsPage

// Opens the page; `closed` runs when it is left. Without askRestart, leaving never offers the restart.
// Name invented: not in the binary
inline void modsPageOpen(void (*closed)(), bool askRestart) {
    using namespace modsPage;
    Page& p = page();
    p.open = true;
    p.closed = closed;
    p.askRestart = askRestart;
    p.t = 0.0f;
    p.closeAt = -1.0f;
    p.ready = false;
    p.setSel = -1;
    p.ask = Ask::None;
    p.flash.clear();
    p.flashT = 0.0f;
    p.busyId.clear();
    p.busyUntil = -1.0f;
    refresh(p);
    p.reader.poll(true);
    mui::playSound("SeList_decide");
    std::fprintf(stderr, "[mods-page] opened: %zu mod(s), %zu turned off at the last start\n", p.mods.size(),
                 p.turnedOff.size());
    for (std::size_t i = 0; i < p.mods.size(); ++i) {
        const mp::ModStatus& m = p.mods[i];
        const std::string shown = noteLine(p, m);
        std::fprintf(stderr, "[mods-page]   %zu. %s %s (%s%s)%s%s\n", i + 1, m.id.c_str(), m.version.c_str(),
                     m.enabled ? "on, " : "off, ", m.state.c_str(), shown.empty() ? "" : ": ", shown.c_str());
    }
    std::fflush(stderr);
}

// Name invented: not in the binary
inline bool modsPageIsOpen() {
    return modsPage::page().open;
}

// Name invented: not in the binary
inline void modsPageInput() {
    modsPage::Page& p = modsPage::page();
    if (p.open)
        modsPage::pageInput(p);
}

// The page in the game's window and letters: ink the menu's letter colour, win its window parts.
// Name invented: not in the binary
inline void modsPageDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                         std::uint32_t ink) {
    using namespace modsPage;
    Page& p = page();
    if (!p.open)
        return;
    const rec::PopMotion motion = rec::popMotion(p.t, p.closeAt);
    if (motion.alpha <= 0.0f)
        return;
    mui::DrawCtx ctx = base;
    ctx.alpha *= motion.alpha;
    p.bar = ctx.levelBar;
    const mui::Align L = mui::Align::Left, R = mui::Align::Right;
    mui::drawWindow(rec::kX0, rec::kY0, rec::kX1, rec::kY1, win, ink, ctx);
    mui::drawText(text("mods_title"), rec::kTitleX, rec::kTitleY, rec::titleLine(), ink, L, 1.0f, ctx);
    int on = 0;
    for (const mp::ModStatus& m : p.mods)
        on += m.enabled ? 1 : 0;
    mui::drawText(fill(text("mods_count"), "n", std::to_string(on)), rec::kTabsRight, rec::kTitleY, rec::headLine(),
                  ink, R, 1.0f, ctx);
    const float nameLine = ::manager::textRoleLine(::manager::TextRole::Heading);
    const float small = ::manager::textRoleLine(::manager::TextRole::Table);
    ++p.draws;
    if (!p.busyId.empty() || p.t < p.busyUntil) {
        // The toggle's line and a bar after it, its first part lit while it waits and all of it once it has run: the
        // Options level bar, or where the menu has no such part (the title's), the list's scroll bar laid flat.
        const float tw = std::max(0.0f, mui::textWidth(p.busyLine, small));
        const float bw = mui::levelBarWidth(ctx.levelBar), gap = 12.0f;
        const float x0 = -(tw + gap + bw) * 0.5f, bx = x0 + tw + gap, y = kListTop - 6.0f;
        const int lit = p.busyId.empty() ? mui::kLevelArtBlocks - 1 : 0;
        mui::drawText(p.busyLine, x0, y, small, ink, L, 1.0f, ctx);
        if (ctx.levelBar != 0) {
            mui::drawLevelBar(ctx.levelBar, bx, y, mui::kLevelArtBlocks, lit, 1.0f, 0.3f, ctx);
        } else {
            mui::drawFill(bx, y - 1.0f, bx + bw, y + 1.0f, ink, 0.2f, ctx);
            mui::drawFill(bx, y - 1.5f, bx + bw * static_cast<float>(lit + 1) / mui::kLevelArtBlocks, y + 1.5f, ink,
                          0.7f, ctx);
        }
    } else if (p.flashT > 0.0f) {
        drawFitted(p.flash, 0.0f, kListTop - 6.0f, small, kDescW, kWarnInk, mui::Align::Centre,
                   std::min(1.0f, p.flashT), ctx);
    } else if (!p.turnedOff.empty()) {
        drawFitted(text("mods_recovered"), 0.0f, kListTop - 6.0f, small, kDescW, kWarnInk, mui::Align::Centre, 1.0f,
                   ctx);
    }
    const int n = static_cast<int>(p.mods.size());
    if (n == 0)
        mui::drawText(text("mods_none"), 0.0f, kListTop + kRowH * 2.0f, nameLine, ink, mui::Align::Centre, 0.75f, ctx);
    const std::vector<ListRow> rows = listRows(p);
    for (const ListRow& row : rows) {
        const mp::ModStatus& m = p.mods[row.mod];
        const float y0 = row.y;
        if (row.set >= 0) {
            const mp::ModSetting& s = m.settings[row.set];
            const bool on = row.mod == p.sel && row.set == p.setSel;
            const float a = on ? 1.0f : 0.6f, y = y0 + kSetDy;
            const SetCell cell = setCell(s, small, ctx.levelBar);
            drawFitted(s.label, kSetX, y, small, cell.x0 - kSetX - 16.0f, ink, L, a, ctx);
            const int at = settingIndex(s), count = settingCount(s);
            if (levelSetting(s, ctx.levelBar)) {
                mui::drawLevelBar(ctx.levelBar, cell.barX, y, count, at, a, a * 0.3f, ctx);
                mui::drawText(settingText(s), cell.numX, y, small, ink, L, a, ctx);
            } else {
                mui::drawText(settingText(s), (cell.lx + cell.rx) * 0.5f, y, small, ink, mui::Align::Centre, a, ctx);
                if (on && ctx.valueArrow) {
                    if (at > 0)
                        ctx.valueArrow(cell.lx, y, 1.0f, true, 0.8f);
                    if (at + 1 < count)
                        ctx.valueArrow(cell.rx, y, 1.0f, false, 0.8f);
                }
            }
            if (on && ctx.cursor)
                ctx.cursor(kSetX - 13.0f, y0 + kSetDy, 1.0f, false, 0.8f);
            continue;
        }
        const bool sel = row.mod == p.sel && p.setSel < 0;
        const float nameA = sel ? 1.0f : m.enabled ? 0.8f : 0.5f, metaA = sel ? 0.9f : 0.45f;
        const std::string state = text(m.enabled ? "choice_on" : "choice_off");
        const float stateW = std::max(0.0f, mui::textWidth(state, nameLine));
        drawFitted(m.name.empty() ? m.id : m.name, kListX, y0 + kNameDy, nameLine, kRightX - kListX - stateW - 16.0f,
                   ink, L, nameA, ctx);
        mui::drawText(state, kRightX, y0 + kNameDy, nameLine, ink, R, sel ? 1.0f : m.enabled ? 0.85f : 0.45f, ctx);
        const std::string meta = metaLine(p, m);
        const bool warn =
            refused(m) || showsErrors(p, m) || !m.conflicts.empty() || (!m.enabled && turnedOffAtStart(p, m.id));
        drawFitted(meta, kListX, y0 + kMetaDy, small, kRightX - kListX, warn ? kWarnInk : ink, L, metaA, ctx);
        if (sel && ctx.cursor)
            ctx.cursor(kCursorX, y0 + kNameDy, 1.0f, false, 1.0f);
    }
    const int shown =
        static_cast<int>(std::count_if(rows.begin(), rows.end(), [](const ListRow& r) { return r.set < 0; }));
    if (n > shown) {
        const float x = rec::kX1 - 7.0f, h = kListH;
        const float y0 = kListTop + h * static_cast<float>(p.top) / static_cast<float>(n);
        const float y1 = kListTop + h * static_cast<float>(p.top + shown) / static_cast<float>(n);
        mui::drawFill(x - 1.0f, kListTop, x + 1.0f, kListTop + h, ink, 0.2f, ctx);
        mui::drawFill(x - 1.5f, y0, x + 1.5f, y1, ink, 0.7f, ctx);
    }
    mui::drawFill(rec::kX0 + 14.0f, kRuleY, rec::kX1 - 14.0f, kRuleY + 1.0f, ink, 0.4f, ctx);
    if (n > 0) {
        const mp::ModStatus& m = p.mods[p.sel];
        const DescFit* shownFit = m.description.empty() ? nullptr : descFit(p, m.description);
        if (shownFit == nullptr || shownFit->shown >= std::min<std::size_t>(shownFit->lines.size(), 3))
            layDescriptions(p);  // not while the selected one's lines are still appearing
        if (const DescFit* fit = m.description.empty() ? nullptr : descFit(p, m.description)) {
            float y = kDescTop;
            for (std::size_t i = 0; i < fit->lines.size() && i < fit->shown; ++i, y += fit->lineH)
                mui::drawText(fit->lines[i], rec::kX0 + 20.0f, y, fit->lineH, ink, L, 0.85f, ctx);
            fit->shown = std::min<std::size_t>(fit->shown + 1, 3);
        }
        const bool warned = !m.reasonKey.empty() || showsErrors(p, m);
        const std::string why = noteLine(p, m);
        if (!why.empty())
            drawFitted(why, rec::kX0 + 20.0f, rec::kY1 - 12.0f, small, kDescW, warned ? kWarnInk : ink, L, 0.9f, ctx);
    }
    if (p.ask != Ask::None) {
        drawAsk(p, ink, ctx, win);
        return;
    }
    p.legend = mui::drawLegend(
        {{mui::LegendAction::Confirm, text(p.setSel >= 0 ? "mods_legend_change" : "mods_legend_toggle"), {}},
         {mui::LegendAction::Tabs, text("mods_legend_order"), {}},
         {mui::LegendAction::Restore, text("mods_legend_add"), {}},
         pauseSaveUi::backItem()},
        pauseSaveUi::kLegendY, ink, ctx);
}

}  // namespace gamecore
