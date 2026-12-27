#pragma once
// Crash reports on screen (PC upgrade, setting crash_reports):
// the screen that offers the last run's report at the start, the
// report itself (View), "Report a Problem" in Options, and the system window after a start that never drew a screen.
// The screen runs in the first-start screen's place (boot_screens_backend.h). What leads to GitHub exists in official
// release builds only (AOM_GITHUB_REPORTS).
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/debug/crash_reports.h"
#include "../../kernel/io/disc_import_screen_backend.h"
#include "../../kernel/pad/touch_pad_backend.h"
#include "../../kernel/platform/crash_report_state_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/issue_url_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/open_url_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "options_ui_backend.h"

#ifndef AOM_GITHUB_REPORTS
#define AOM_GITHUB_REPORTS 0
#endif

namespace gamecore {

namespace crashUi {

namespace mui = ::manager::menuui;
namespace ku = ::kernel::platform::issue_url;
namespace kst = ::kernel::platform::crash_state;
using ::kernel::debug::CrashReport;
using optionsUi::fill;
using optionsUi::tr;

// ---- what may be shown ----

// AOM_CRASH_SCREEN_TEST (debug-tools builds): the screen also in hidden and scripted runs, no browser ever opened.
// "1": as built; "github": with the ways to GitHub, their addresses logged; "github-fail": the browser fails.
struct Test {
    bool on = false, github = false, fail = false;
};
inline const Test& testMode() {
    static const Test t = [] {
        Test r;
#if AOM_DEBUG_TOOLS
        const char* v = std::getenv("AOM_CRASH_SCREEN_TEST");
        r.on = v && *v;
        r.fail = r.on && std::strcmp(v, "github-fail") == 0;
        r.github = r.fail || (r.on && std::strcmp(v, "github") == 0);
#endif
        return r;
    }();
    return t;
}

inline bool github() {
    return AOM_GITHUB_REPORTS != 0 || testMode().github;
}

// A run nobody sits in front of: main sets it for a run with a frame limit or a start stage.
inline bool& scriptedRun() {
    static bool s = false;
    return s;
}
inline bool unattended() {
    for (const char* k : {"AOM_HEADLESS", "AOM_HIDDEN_WINDOW", "AOM_PAD_SCRIPT", "AOM_MOUSE_SCRIPT", "AOM_SHOT_FRAMES",
                          "AOM_START_STAGE", "AOM_SKIP_BOOT", "AOM_BOSS", "AOM_WARP"})
        if (std::getenv(k))
            return true;
    return scriptedRun();
}

inline bool reportsOn() {
    const char* v = ::kernel::platform::setting("AOM_CRASH_REPORTS");
    return !(v && *v && std::atoi(v) == 0);
}

// A report's name in the state file: its file name and write time, since a name is free again once its file is deleted.
inline std::string reportId(const CrashReport& r) {
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(::kernel::platform::dataPathFromUtf8(r.filePath.c_str()), ec);
    return r.filePath.substr(r.filePath.find_last_of("/\\") + 1) + " " +
           std::to_string(ec ? 0 : static_cast<long long>(t.time_since_epoch().count()));
}

// The last run's report while it is to be offered, else null.
inline const CrashReport* due() {
    using End = ::kernel::debug::LastRun::End;
    if (unattended() && !testMode().on)
        return nullptr;
    const ::kernel::debug::LastRun& last = ::kernel::debug::lastRun();
    if ((last.end != End::Crash && last.end != End::Freeze) || !last.report || !reportsOn() ||
        kst::isDismissed(reportId(*last.report)))
        return nullptr;
    return &*last.report;
}

// ---- the pages ----

inline std::string crashUrl(const CrashReport& r, std::size_t limit) {
    return ku::crash(r.fields, r.canonical, r.signature, limit);
}

// Asks for a page: `make` gives its address below a length, on the host frame.
inline void openPage(std::function<std::string(std::size_t)> make) {
    if (testMode().on || unattended())
        ::kernel::platform::open_url::askLogged(std::move(make), !testMode().fail);
    else
        ::kernel::platform::open_url::ask(std::move(make));
}

// ---- drawing ----

// The layout's pixels (1280x720) in display units.
constexpr float px(float v) {
    return v * 512.0f / 960.0f;
}
constexpr float py(float v) {
    return v * 448.0f / 720.0f;
}

constexpr std::uint32_t kInk = 0xFFFFFFu, kSubInk = 0xD0D0D0u, kDescInk = 0xB8B8B8u, kLabelInk = 0xA8A8A8u;
constexpr float kTitleLine = ::manager::textRoleLine(::manager::TextRole::Title),
                kOptionLine = ::manager::textRoleLine(::manager::TextRole::Option),
                kHeadLine = ::manager::textRoleLine(::manager::TextRole::Heading),
                kSmallLine = ::manager::textRoleLine(::manager::TextRole::Small);

inline std::string lang() {
    return optionsUi::kLangCodes[optionsUi::curLang()];
}
inline float width(const std::string& s, float line) {
    return std::max(0.0f, mui::textWidth(s, line, lang()));
}
// `line`, or less so that s fits in room.
inline float fitted(const std::string& s, float line, float room) {
    const float w = width(s, line);
    return w > room ? line * room / w : line;
}
inline void text(const std::string& s, float x, float y, float line, std::uint32_t ink, mui::Align al, float a,
                 const mui::DrawCtx& c) {
    mui::drawText(s, x, y, line, ink, al, a, c, lang());
}

// The widest a window may be: `want`, or the widest popup on a window no wider than the 4:3 picture.
inline float windowWidth(float want) {
    mui::DisplayMap dm;
    if (!mui::displayMap(dm))
        return mui::kPopupMaxW;
    const float side = std::min(dm.vx, dm.winW - dm.vx - dm.vw) / dm.vw * dm.fbW;
    return std::clamp(dm.fbW + 2.0f * side - 12.0f, mui::kPopupMaxW, want);
}

// The game's window over black at `black` opacity in all; its own art passes half of what lies behind it.
inline void drawPanel(float x0, float y0, float x1, float y1, float black, const mui::DrawCtx& c) {
    constexpr float kInset = 2.0f;
    const float mid = (x0 + x1) * 0.5f, a = 1.0f - (1.0f - black) * 2.0f;  // two halves: see drawWindow
    mui::drawFill(x0 + kInset, y0 + kInset, mid, y1 - kInset, 0x000000u, a, c);
    mui::drawFill(mid, y0 + kInset, x1 - kInset, y1 - kInset, 0x000000u, a, c);
    mui::drawWindow(x0, y0, x1, y1, c.window, kInk, c);
}

struct Choice {
    std::string label, desc;
};

// The window of the report screen and of the picker: title, line, facts, choices in a row, the selected one explained.
struct Card {
    std::string title, sub;
    std::vector<std::pair<std::string, std::string>> facts;
    std::vector<Choice> choices;
    int sel = 0;
    float black = 0.92f;

    // The choice taken this frame, or -1.
    int update(const mui::MenuInput& in) {
        const int n = static_cast<int>(choices.size()), was = sel;
        if (in.left)
            sel = (sel + n - 1) % n;
        if (in.right)
            sel = (sel + 1) % n;
        int at = -1;
        if (in.mouseValid)
            for (int i = 0; i < n && i < static_cast<int>(rects_.size()); ++i)
                if (in.mouseX >= rects_[i].x0 && in.mouseX < rects_[i].x1 && in.mouseY >= rects_[i].y0 &&
                    in.mouseY < rects_[i].y1)
                    at = i;
        if (at >= 0 && (in.mouseMoved || in.mousePressed))
            sel = at;
        if (sel != was)
            mui::playSound("SeList_cursor");
        return in.confirm || (in.mousePressed && at >= 0) ? sel : -1;
    }

    // covered: a popup stands over it.
    void draw(const mui::DrawCtx& base, bool covered) {
        constexpr float kPadTop = py(26), kGap = py(24), kPadBottom = py(24), kTitleH = py(32), kSubGap = py(10),
                        kSubH = py(26), kFactPitch = py(36), kFactH = py(30), kRowH = py(35), kDescH = py(24);
        mui::DrawCtx c = base;
        c.alpha *= covered ? 0.45f : 1.0f;
        const float w = windowWidth(px(960)), room = w - 2.0f * px(40);
        const float factsH = facts.empty() ? 0.0f : kFactPitch * static_cast<float>(facts.size() - 1) + kFactH + kGap;
        const float h = kPadTop + kTitleH + kSubGap + kSubH + kGap + factsH + kRowH + kGap + kDescH + kPadBottom;
        drawPanel(-w * 0.5f, -h * 0.5f, w * 0.5f, h * 0.5f, black, c);
        float y = -h * 0.5f + kPadTop;
        text(title, 0.0f, y + kTitleH * 0.5f, fitted(title, kTitleLine, room), kInk, mui::Align::Centre, 1.0f, c);
        y += kTitleH + kSubGap;
        text(sub, 0.0f, y + kSubH * 0.5f, fitted(sub, kHeadLine, room), kSubInk, mui::Align::Centre, 1.0f, c);
        y += kSubH + kGap;
        if (!facts.empty()) {
            float labelW = px(110);
            for (const auto& f : facts)
                labelW = std::max(labelW, width(f.first, kHeadLine));
            const float gap = px(24), valueW = std::min(px(600), room - labelW - gap);
            const float x = -(labelW + gap + valueW) * 0.5f + labelW;
            for (const auto& f : facts) {
                text(f.first, x, y + kFactH * 0.5f, kHeadLine, kLabelInk, mui::Align::Right, 1.0f, c);
                text(f.second, x + gap, y + kFactH * 0.5f, fitted(f.second, kHeadLine, valueW), kInk, mui::Align::Left,
                     1.0f, c);
                y += kFactPitch;
            }
            y += kFactH - kFactPitch + kGap;
        }
        rects_.clear();
        if (covered)
            return;
        constexpr float kChoiceGap = px(46), kCursorX = 10.0f;
        float total = kChoiceGap * static_cast<float>(choices.size() - 1);
        for (const Choice& r : choices)
            total += width(r.label, kOptionLine);
        const float scale = std::min(1.0f, (room - 2.0f * kCursorX) / total);
        float x = -total * scale * 0.5f;
        for (std::size_t i = 0; i < choices.size(); ++i) {
            const float cw = width(choices[i].label, kOptionLine) * scale;
            const bool on = static_cast<int>(i) == sel;
            text(choices[i].label, x, y + kRowH * 0.5f, kOptionLine * scale, kInk, mui::Align::Left, on ? 1.0f : 0.5f,
                 c);
            if (on && c.cursor)
                c.cursor(x - kCursorX, y + kRowH * 0.5f, 1.0f, false, 1.0f);
            rects_.push_back({x - kChoiceGap * 0.5f * scale, y, x + cw + kChoiceGap * 0.5f * scale, y + kRowH});
            const mui::PopupLaid::Rect& r = rects_.back();
            ::kernel::touchpad::menuItem(r.x0, r.y0, r.x1, r.y1);
            x += cw + kChoiceGap * scale;
        }
        y += kRowH + kGap;
        const std::string& d = choices[static_cast<std::size_t>(sel)].desc;
        text(d, 0.0f, y + kDescH * 0.5f, fitted(d, kSmallLine, room), kDescInk, mui::Align::Centre, 1.0f, c);
    }

private:
    std::vector<mui::PopupLaid::Rect> rects_;
};

// The one notice, and the wait for the host frame that opens a page.
struct Page {
    bool waiting = false;
    mui::ChoicePopup notice;

    void open(std::function<std::string(std::size_t)> make) {
        openPage(std::move(make));
        waiting = true;
    }
    // 1: a browser took it; 0: not yet, or it did not and the notice is up.
    int poll() {
        bool ok = false;
        if (!waiting || !::kernel::platform::open_url::take(ok))
            return 0;
        waiting = false;
        if (!ok)
            notice.open(tr("crash_browser_failed"), {tr("popup_ok")}, 0, nullptr);
        return ok ? 1 : 0;
    }
};

// ---- View ----

// Everything the report holds, in two columns that scroll together.
class ReportView {
public:
    void open(const CrashReport& r) {
        r_ = &r;
        scroll_ = 0.0f;
        built_ = -1.0f;
    }

    // True when the player leaves it.
    bool update(const mui::MenuInput& in) {
        const float was = scroll_;
        ::kernel::platform::HostMenuMouse& m = ::kernel::platform::hostMenuMouse();
        scroll_ += kPitch * static_cast<float>((in.down ? 1 : 0) - (in.up ? 1 : 0) - 3 * m.wheel);
        m.wheel = 0;
        scroll_ = std::clamp(scroll_, 0.0f, maxScroll());
        if (scroll_ != was)
            mui::playSound("SeList_cursor");
        return in.back;
    }

    void draw(const mui::DrawCtx& c) {
        constexpr float kPadX = px(30), kColGap = px(28);
        const float w = windowWidth(px(1060)), x0 = -w * 0.5f, inner = w - 2.0f * kPadX - kColGap;
        const float leftW = inner * 430.0f / 970.0f, rightW = inner - leftW;
        if (built_ != w)
            build(w, leftW, rightW);
        ++::manager::getSpriteBackend().sideReach;
        drawPanel(x0, kTop, -x0, kBottom, 0.88f, c);
        const std::string title = tr("crash_view_title"), foot = tr("crash_view_private");
        text(title, 0.0f, kTop + py(36), kTitleLine, kInk, mui::Align::Centre, 1.0f, c);
        for (int k = 0; k < 2; ++k)
            for (const Line& l : cols_[k])
                if (const float y = l.y - scroll_; y > -0.5f && y + kPitch < kAreaH + 0.5f)
                    text(l.text, x0 + kPadX + (k ? leftW + kColGap : 0.0f), kAreaTop + y + kPitch * 0.5f, kSmallLine,
                         l.head ? kDescInk : kInk, mui::Align::Left, 1.0f, c);
        if (const float all = maxScroll() + kAreaH; all > kAreaH + 0.5f) {
            const float x = -x0 - 7.0f, y0 = kAreaTop + kAreaH * scroll_ / all;
            mui::drawFill(x - 1.0f, kAreaTop, x + 1.0f, kAreaTop + kAreaH, kInk, 0.2f, c);
            mui::drawFill(x - 1.5f, y0, x + 1.5f, y0 + kAreaH * kAreaH / all, kInk, 0.7f, c);
        }
        text(foot, 0.0f, kBottom - py(32), fitted(foot, kSmallLine, w - 2.0f * kPadX), 0xD8D8D8u, mui::Align::Centre,
             1.0f, c);
        --::manager::getSpriteBackend().sideReach;
    }

private:
    static constexpr float kTop = py(34 - 360), kBottom = py(624 - 360), kPitch = py(25), kSection = py(12),
                           kAreaTop = kTop + py(66), kAreaH = kPitch * 18.5f;
    struct Line {
        std::string text;
        float y;
        bool head;
    };

    float maxScroll() const { return std::max(0.0f, std::ceil((height_ - kAreaH) / kPitch) * kPitch); }

    // One line of the report as the menu font draws it, cut with "..." to the column.
    static std::string shown(std::string s, float room) {
        for (char& ch : s)
            if (static_cast<unsigned char>(ch) < 0x20)
                ch = ' ';
        s = optionsUi::plainTokens(std::move(s));
        if (width(s, kSmallLine) <= room)
            return s;
        std::vector<std::size_t> ends;
        for (std::size_t i = 0; i < s.size(); i += mui::utf8Len(static_cast<unsigned char>(s[i])))
            ends.push_back(i);
        std::size_t lo = 0, hi = ends.size() - 1;
        while (lo < hi) {
            const std::size_t mid = (lo + hi + 1) / 2;
            if (width(s.substr(0, ends[mid]) + "...", kSmallLine) <= room)
                lo = mid;
            else
                hi = mid - 1;
        }
        return s.substr(0, ends[lo]) + "...";
    }

    std::vector<std::string> field(const char* id) const {
        const auto it = r_->fields.find(id);
        std::vector<std::string> l = it == r_->fields.end() ? std::vector<std::string>{} : ku::linesOf(it->second);
        if (l.size() == 1 && SDL_strcasecmp(l[0].c_str(), "none") == 0)
            l.clear();
        return l;
    }

    void build(float w, float leftW, float rightW) {
        built_ = w;
        height_ = 0.0f;
        const float room[2] = {leftW, rightW};
        float y[2] = {0.0f, 0.0f};
        cols_[0].clear();
        cols_[1].clear();
        auto section = [&](int k, const char* head, std::vector<std::string> lines) {
            if (lines.empty())
                lines.push_back(tr("crash_view_none"));
            y[k] += y[k] > 0.0f ? kSection : 0.0f;
            cols_[k].push_back({shown(tr(head), room[k]), y[k], true});
            y[k] += kPitch;
            for (std::string& l : lines) {
                cols_[k].push_back({shown(std::move(l), room[k]), y[k], false});
                y[k] += kPitch;
            }
            height_ = std::max(height_, y[k]);
        };
        section(0, "crash_view_game", {r_->version, fill(tr("crash_view_signature"), "id", r_->signature)});
        section(0, "crash_view_system", field("hardware"));
        section(0, "crash_view_where", field("game_state"));
        std::vector<std::string> mods = field("mod_list");
        for (std::string& d : field("debug_used"))
            mods.push_back(std::move(d));
        section(0, "crash_view_mods", mods);
        std::vector<std::string> stack = field("stack");
        const std::string type = ku::canonicalParts(r_->canonical)[0];
        if (stack.empty() || stack[0].find(type) == std::string::npos)
            stack.insert(stack.begin(), type);
        section(1, "crash_view_stack", stack);
        section(1, "crash_view_log", field("log_tail"));
    }

    const CrashReport* r_ = nullptr;
    std::vector<Line> cols_[2];
    float scroll_ = 0.0f, height_ = 0.0f, built_ = -1.0f;
};

// ---- the report screen ----

inline std::string problemText(const CrashReport& r) {
    std::string s = tr(("crash_problem_" + r.problemKind).c_str());
    if (s.rfind("crash_problem_", 0) == 0)
        s = tr("crash_problem_unknown");
    if (!r.problemCode.empty())
        s += " " + r.problemCode;
    return r.problemFrame.empty() ? s : fill(fill(tr("crash_problem_in"), "problem", s), "function", r.problemFrame);
}

// The place in the menu's language; a colossus's name is not translated. A kind this build does not know shows the
// report's own text.
inline std::string placeText(const CrashReport& r) {
    std::string s = r.placeName;
    if (r.placeKind != "colossus") {
        s = tr(("crash_place_" + r.placeKind).c_str());
        if (s.rfind("crash_place_", 0) == 0)
            return r.place;
    }
    if (s.empty())
        return r.place;
    if (!r.placeMode.empty())
        s += ", " + tr(r.placeMode == "hard" ? "records_mode_hard" : "choice_normal");
    return s;
}

inline std::string playedText(const std::string& hms) {
    int h = 0, m = 0, s = 0;
    if (std::sscanf(hms.c_str(), "%d:%d:%d", &h, &m, &s) != 3)
        return hms;
    return fill(h > 0 ? fill(tr("crash_played_hour"), "h", std::to_string(h)) : tr("crash_played_min"), "m",
                std::to_string(m));
}

class ReportScreen {
public:
    void open(const CrashReport& r) {
        r_ = &r;
        viewing_ = false;
        act_.clear();
        card_ = {};
        const bool known = github() && kst::wasOpened(r.signature);
        card_.title = tr(r.kind == CrashReport::Kind::Freeze ? "crash_title_freeze" : "crash_title");
        card_.sub = tr(known ? "crash_sub_known" : github() ? "crash_sub_send" : "crash_sub_saved");
        card_.facts = {{tr("crash_fact_problem"), problemText(r)},
                       {tr("crash_fact_place"), placeText(r)},
                       {tr("crash_fact_played"), playedText(r.played)},
                       {tr("crash_fact_version"), r.version},
                       {tr("crash_fact_file"), r.displayPath}};
        auto add = [&](Act a, const char* label, const char* desc) {
            act_.push_back(a);
            card_.choices.push_back({tr(label), tr(desc)});
        };
        if (known) {
            add(Act::See, "crash_see", "crash_see_desc");
            add(Act::Report, "crash_again", "crash_again_desc");
            add(Act::NotNow, "crash_continue", "crash_continue_desc");
            return;
        }
        if (github())
            add(Act::Report, "crash_report", "crash_report_desc");
        add(Act::View, "crash_view", "crash_view_desc");
        add(Act::NotNow, "crash_not_now", "crash_not_now_desc");
        add(Act::Never, "crash_never", "crash_never_desc");
    }

    // True when the game goes on.
    bool update(mui::MenuInput in) {
        if (page_.waiting) {
            if (page_.poll() == 0 || asked_ == Act::See)
                return false;
            kst::opened(r_->signature);
            return leave();
        }
        if (in.mousePressed)
            for (const mui::LegendHit& h : legend_)
                if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                    in.mousePressed = false;
                    (h.action == mui::LegendAction::Back ? in.back : in.confirm) = true;
                }
        if (page_.notice.update(in))
            return false;
        if (viewing_) {
            if (view_.update(in)) {
                viewing_ = false;
                mui::playSound("SeList_cancel");
            }
            return false;
        }
        const int k = card_.update(in);
        if (k < 0)
            return false;
        mui::playSound("SeList_decide");
        asked_ = act_[static_cast<std::size_t>(k)];
        const CrashReport* const r = r_;
        switch (asked_) {
        case Act::Report:
            page_.open([r](std::size_t limit) { return crashUrl(*r, limit); });
            return false;
        case Act::See:
            page_.open([r](std::size_t) { return ku::search(r->signature); });
            return false;
        case Act::View:
            view_.open(*r_);
            viewing_ = true;
            return false;
        case Act::Never:
            ::kernel::platform::SettingsBackend::get().save("crash_reports", "0");
            return leave();
        default:
            return leave();
        }
    }

    void draw(const mui::DrawCtx& c) {
        const mui::LegendItem confirm{mui::LegendAction::Confirm, tr("legend_confirm"), {}},
            back{mui::LegendAction::Back, tr("legend_back"), {}};
        if (viewing_)
            view_.draw(c);
        else
            card_.draw(c, page_.notice.isOpen());
        mui::DrawCtx over = c;
        over.windowBacked = true;
        page_.notice.draw(over, kInk, mui::popupBottomAbove(mui::kLegendY));
        legend_ = mui::drawLegend({viewing_ ? back : confirm}, mui::kLegendY, kInk, c, lang());
    }

private:
    enum class Act { Report, See, View, NotNow, Never };

    bool leave() {
        kst::dismiss(reportId(*r_));
        return true;
    }

    const CrashReport* r_ = nullptr;
    Card card_;
    std::vector<Act> act_;
    Act asked_ = Act::NotNow;
    bool viewing_ = false;
    ReportView view_;
    Page page_;
    std::vector<mui::LegendHit> legend_;
};

// ---- Report a Problem ----

class Picker {
public:
    bool isOpen() const { return open_; }
    void open() {
        open_ = true;
        card_ = {};
        card_.title = tr("report_title");
        card_.sub = tr("report_q");
        for (const char* k : {"report_bug", "report_ps2", "report_performance", "report_mods"})
            card_.choices.push_back({tr(k), tr((std::string(k) + "_desc").c_str())});
        mui::playSound("SeList_decide");
    }
    void close() { open_ = false; }

    void update(mui::MenuInput in) {
        if (page_.waiting) {
            if (page_.poll() != 0)
                open_ = false;
            return;
        }
        if (in.mousePressed)
            for (const mui::LegendHit& h : legend_)
                if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                    in.mousePressed = false;
                    (h.action == mui::LegendAction::Back ? in.back : in.confirm) = true;
                }
        if (page_.notice.update(in) || ask_.update(in))
            return;
        if (in.back) {
            open_ = false;
            mui::playSound("SeList_cancel");
            return;
        }
        if (card_.update(in) < 0)
            return;
        mui::playSound("SeList_decide");
        ask_.open(tr("report_ask_open") + "\n" + tr("report_ask_info") + "\n" + tr("report_ask_go"),
                  {tr("popup_yes"), tr("popup_no")}, 0, [this](int answer) {
                      static constexpr ku::Form kForms[4] = {ku::Form::Bug, ku::Form::Ps2Difference,
                                                             ku::Form::Performance, ku::Form::Mods};
                      const ku::Form form = kForms[card_.sel];
                      if (answer == 0)
                          page_.open([form](std::size_t limit) {
                              return ku::report(form, ::kernel::debug::currentSystemFields(), limit);
                          });
                  });
    }

    void draw(const mui::DrawCtx& c) {
        const bool notice = page_.notice.isOpen();
        card_.draw(c, notice || ask_.isOpen());
        mui::DrawCtx over = c;
        over.windowBacked = true;
        const float bottom = mui::popupBottomAbove(mui::kLegendY);
        ask_.draw(over, kInk, bottom);
        page_.notice.draw(over, kInk, bottom);
        std::vector<mui::LegendItem> items = {{mui::LegendAction::Confirm, tr("legend_confirm"), {}}};
        if (!notice)
            items.push_back({mui::LegendAction::Back, tr("legend_back"), {}});
        legend_ = mui::drawLegend(items, mui::kLegendY, kInk, c, lang());
    }

private:
    bool open_ = false;
    Card card_;
    mui::ChoicePopup ask_;
    Page page_;
    std::vector<mui::LegendHit> legend_;
};
inline Picker& picker() {
    static Picker p;
    return p;
}

// ---- the system window after a start that failed ----

enum class StartChoice { None, Report, WithoutMods, Normally };

inline StartChoice askAtStart(bool withReport) {
    const std::string body =
        tr("startup_title") + "\n\n" + tr(withReport ? "startup_text_report" : "startup_text_saved");
    const std::string label[3] = {tr("crash_report"), tr("startup_without_mods"), tr("startup_normally")};
    std::vector<SDL_MessageBoxButtonData> buttons;
    for (int i = withReport ? 0 : 1; i < 3; ++i)
        buttons.push_back({buttons.empty() ? static_cast<Uint32>(SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT) : 0u, i + 1,
                           label[i].c_str()});
#if AOM_DEBUG_TOOLS
    // AOM_CRASH_START_TEST = report, nomods or normal: the answer, the window's text logged instead of shown.
    if (const char* v = std::getenv("AOM_CRASH_START_TEST"); v && *v && testMode().on) {
        std::fprintf(stderr, "[crash-start] %s\n", body.c_str());
        for (const SDL_MessageBoxButtonData& b : buttons)
            std::fprintf(stderr, "[crash-start] button: %s\n", b.text);
        return withReport && std::strcmp(v, "report") == 0 ? StartChoice::Report
               : std::strcmp(v, "nomods") == 0             ? StartChoice::WithoutMods
                                                           : StartChoice::Normally;
    }
#endif
    if (unattended())
        return StartChoice::None;
    SDL_MessageBoxData box = {};
    box.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    box.title = "Awakening of Mono";
    box.message = body.c_str();
    box.numbuttons = static_cast<int>(buttons.size());
    box.buttons = buttons.data();
    int id = 0;
    return SDL_ShowMessageBox(&box, &id) == 0 && id > 0 ? static_cast<StartChoice>(id) : StartChoice::None;
}

}  // namespace crashUi

// The report step's part of the first-start screen: whether a report is to be offered now.
// Name invented: not in the binary
inline bool crashReportDue() {
    return crashUi::due() != nullptr;
}

// main, before the mods and the renderer load: the last run crashed or froze before it drew a screen. Report and a
// closed window leave the mods to modsRecoverAfterCrash, which turns them off after such a start.
// Name invented: not in the binary
inline void crashReportAtStart() {
    namespace cu = crashUi;
    namespace kp = ::kernel::platform;
    const ::kernel::debug::CrashReport* const r = cu::due();
    if (r == nullptr || ::kernel::debug::lastRun().reachedFirstScreen)
        return;
    optionsUi::curLang() = ::kernel::disc_import::screenLanguage();  // game memory does not exist yet
    cu::StartChoice pick;
    while ((pick = cu::askAtStart(cu::github())) == cu::StartChoice::Report) {
        cu::openPage([r](std::size_t limit) { return cu::crashUrl(*r, limit); });
        kp::open_url::tick();
        bool ok = false;
        kp::open_url::take(ok);
        if (ok) {
            cu::kst::opened(r->signature);
            break;
        }
        if (cu::unattended())
            break;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Awakening of Mono",
                                 optionsUi::tr("crash_browser_failed").c_str(), nullptr);
    }
    if (pick == cu::StartChoice::None)
        return;
    cu::kst::dismiss(cu::reportId(*r));
    if (pick == cu::StartChoice::Normally)
        kp::modsForgetFailedStart();
    else if (pick == cu::StartChoice::WithoutMods)
        kp::modsTurnOffForStart();
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// main, after ps2mem::reserve() failed: why the game cannot start, and what a report needs from this device.
// Name invented: not in the binary
inline void memoryRefusedAtStart() {
    namespace cu = crashUi;
    namespace kd = ::kernel::debug;
    using optionsUi::tr;
    const ::kernel::ps2mem::HostRefusal& r = ::kernel::ps2mem::reserveRefusal();
    kd::setReportField(kd::ReportField::Hardware,
                       kd::reportFieldText(kd::ReportField::Hardware) + "Memory: " + r.facts + "\n");
    if (cu::unattended())
        return;
    optionsUi::curLang() = ::kernel::disc_import::screenLanguage();
    const std::string body =
        tr(r.sameAtEveryStart ? "memory_never" : "memory_retry") + "\n\n" + tr("memory_help") + "\n" + r.facts;
    const std::string report = tr("crash_report"), ok = tr("popup_ok");
    const SDL_MessageBoxButtonData buttons[2] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, ok.c_str()},
                                                 {0, 1, report.c_str()}};
    SDL_MessageBoxData box = {};
    box.flags = SDL_MESSAGEBOX_ERROR | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    box.title = "Awakening of Mono";
    box.message = body.c_str();
    box.numbuttons = cu::github() ? 2 : 1;
    box.buttons = buttons;
    int id = 0;
    while (SDL_ShowMessageBox(&box, &id) == 0 && id == 1) {
        cu::openPage(
            [](std::size_t limit) { return cu::ku::report(cu::ku::Form::Bug, kd::currentSystemFields(), limit); });
        ::kernel::platform::open_url::tick();
        bool opened = false;
        ::kernel::platform::open_url::take(opened);
        if (opened)
            break;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Awakening of Mono", tr("crash_browser_failed").c_str(),
                                 nullptr);
        id = 0;
    }
}
#endif

// options_ui_backend.h's way to the picker.
// Name invented: not in the binary
inline bool problemReportOn() {
    return crashUi::github();
}
// Name invented: not in the binary
inline void problemReportOpen() {
    crashUi::picker().open();
}
// Name invented: not in the binary
inline void problemReportClose() {
    crashUi::picker().close();
}
// Name invented: not in the binary
inline bool problemReportIsOpen() {
    return crashUi::picker().isOpen();
}
// Name invented: not in the binary
inline void problemReportInput(const ::manager::menuui::MenuInput& in) {
    crashUi::picker().update(in);
}
// Name invented: not in the binary
inline void problemReportDraw(const ::manager::menuui::DrawCtx& c) {
    crashUi::picker().draw(c);
}

}  // namespace gamecore
