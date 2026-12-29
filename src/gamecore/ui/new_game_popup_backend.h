#pragma once
// The New Game popup (PC upgrade, settings player_character and skins): one
// window headed "New Game" (or "Boss Rush") with a row per choice that has two or more values (Difficulty, Character,
// Agro), then Start. Each row reads `Label  < value >`: Left / Right change the value, the arrow at the first or last
// value hidden; Up / Down move between the rows and Start. Drawn in the popups' look (drawPopup's window, Body rows,
// the menu's cursor), it fades in and out with the Records page's fade (records::kPopIn / kPopOut). The value rows'
// geometry is shared with the two-player popup (link/bridges/coop_join.h).
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <SDL.h>

#include "../../manager/sprite/menu_widgets_backend.h"
#include "colossus_records_backend.h"
#include "pause_save_ui_backend.h"

namespace gamecore {
namespace ngPopup {

namespace mui = ::manager::menuui;

struct Row {
    std::string label;
    std::vector<std::string> values;  // as shown
    int cur = 0;
    bool action = false;  // Confirm opens a list of the owner's (OnePlayer::takeAction): one value, no arrows
    float gap = 0.0f;     // above it
};

constexpr float kLine = mui::kPopupBodyLine;
constexpr float kTitleLine = ::manager::textRoleLine(::manager::TextRole::Title);
constexpr float kTitleGap = 10.0f, kStartGap = 10.0f;  // under the title, above Start
constexpr float kLabelGap = 20.0f;                     // a label to its value's cell
constexpr float kArrowW = 11.0f, kArrowGap = 6.0f;     // the cursor picture as a value's arrow; its gap to the value
constexpr float kUnselected = 0.55f;
constexpr float kCursorRoom = mui::kPopupListCursorRoom;

// The value column of a popup's rows: the widest value any of them holds, so that every row's cell is as wide and none
// changes as its value does.
inline float valueColW(const std::vector<Row>& rows) {
    float w = 0.0f;
    for (const Row& r : rows)
        for (const std::string& v : r.values)
            w = std::max(w, mui::textWidth(v, kLine));
    return w;
}
inline float valueCellW(float col, float gap = kArrowGap) {
    return 2.0f * (kArrowW + gap) + col;
}

// The value cell of `r` from x: `< value >` with the arrows at the ends of the value column `col` (valueColW), so they
// do not move as the value changes and stand under each other from row to row; an arrow at the first or last value
// hidden, both when !arrows. Returns the arrows' hit boxes.
struct CellHit {
    float lx0 = 0, lx1 = 0, rx0 = 0, rx1 = 0;
};
inline CellHit drawValueCell(const Row& r, float col, float x, float y, std::uint32_t ink, float alpha, bool arrows,
                             const mui::DrawCtx& ctx, float gap = kArrowGap) {
    CellHit h;
    h.lx0 = x;
    h.lx1 = x + kArrowW;
    h.rx0 = x + 2.0f * gap + kArrowW + col;
    h.rx1 = h.rx0 + kArrowW;
    const int cur = std::clamp(r.cur, 0, std::max(0, static_cast<int>(r.values.size()) - 1));
    if (!r.values.empty())
        mui::drawText(r.values[static_cast<std::size_t>(cur)], x + kArrowW + gap + col * 0.5f, y, kLine, ink,
                      mui::Align::Centre, alpha, ctx);
    const auto& arrow = ctx.valueArrow ? ctx.valueArrow : ctx.cursor;
    if (arrows && arrow) {
        if (cur > 0)
            arrow((h.lx0 + h.lx1) * 0.5f, y, alpha, true, 1.0f);
        if (cur + 1 < static_cast<int>(r.values.size()))
            arrow((h.rx0 + h.rx1) * 0.5f, y, alpha, false, 1.0f);
    }
    return h;
}

// Steps a row's value by d, clamped; true when it changed.
inline bool step(Row& r, int d) {
    const int n = static_cast<int>(r.values.size());
    const int next = std::clamp(r.cur + d, 0, std::max(0, n - 1));
    if (next == r.cur)
        return false;
    r.cur = next;
    return true;
}

// The legend shows the active device's keys (mui::padShown); `both`: the keyboard's keys and the controller's buttons
// side by side, which only a co-op pair of a keyboard player and a controller player wants.
// An arrow key: a keycap with the shared sans's arrow (U+2190..2193).
inline std::string arrowKeyToken(int dir, bool vertical) {
    static const char* const kArrow[4] = {"\xE2\x86\x90", "\xE2\x86\x92", "\xE2\x86\x91", "\xE2\x86\x93"};
    return std::string("CAP:") + kArrow[(vertical ? 2 : 0) + (dir > 0 ? 1 : 0)];
}

// An item showing the keyboard's `keys` or the controller's `pad`, or both with a slash between.
inline mui::LegendItem deviceItem(const std::string& label, std::vector<std::string> keys, std::vector<std::string> pad,
                                  bool both) {
    if (!both)
        return {mui::LegendAction::Custom, label, mui::padShown() ? std::move(pad) : std::move(keys)};
    mui::LegendItem it{mui::LegendAction::Custom, label, std::move(keys)};
    it.slashAfter = static_cast<int>(it.tokens.size()) - 1;
    it.tokens.insert(it.tokens.end(), pad.begin(), pad.end());
    return it;
}

// Left / Right (vertical: Up / Down): the two arrow keys, the d-pad's two arms.
inline mui::LegendItem directionItem(const std::string& label, bool vertical, bool both = false) {
    return deviceItem(label, {arrowKeyToken(-1, vertical), arrowKeyToken(1, vertical)},
                      {vertical ? "DPAD_UP" : "DPAD_LEFT", vertical ? "DPAD_DOWN" : "DPAD_RIGHT"}, both);
}

// Confirm: Enter, the confirm button.
inline mui::LegendItem confirmItem(bool both = false) {
    return deviceItem(pauseSaveText::text("legend_confirm"), {"KEY:" + std::to_string(SDL_SCANCODE_RETURN)}, {"CROSS"},
                      both);
}

// Back: `key`, the back button.
inline mui::LegendItem backItem(const std::string& key, bool both = false) {
    return deviceItem(pauseSaveText::text("legend_back"), {key},
                      {::kernel::platform::backIsCircle() ? "CIRCLE" : "TRIANGLE"}, both);
}

// The widest legend these popups draw (Confirm, Back, Choose, and Change or Choose Player) in each language: its own
// width and the scale drawLegend fits it to, logged once every picture is made (called on every draw).
inline void logLegendWidths(const char* tag, const std::string& backKey, const char* sideKey) {
    static bool s_one = false, s_two = false;
    bool& done = std::string(sideKey) == "ng_choose_player" ? s_two : s_one;
    if (done)
        return;
    std::vector<mui::LegendItem> items = {confirmItem(true), backItem(backKey, true), directionItem("", true, true),
                                          directionItem("", false, true)};
    for (const mui::LegendItem& it : items)
        for (const std::string& t : mui::legendTokens(it))
            if (mui::iconWidth(t, mui::kLegendIconH) <= 0.0f)
                return;
    done = true;
    const char* const keys[4] = {"legend_confirm", "legend_back", "ng_choose", sideKey};
    for (const char* lang : {"en", "fr", "de", "it", "es", "ja"}) {
        for (int i = 0; i < 4; ++i)
            items[static_cast<std::size_t>(i)].label = pauseSaveText::text(keys[i], lang);
        const float w = mui::legendWidth(items, lang), s = mui::legendScale(items, lang);
        SDL_Log("[%s] legend %s: %.1f, scale %.3f, drawn %.1f of %.1f", tag, lang, w, s,
                mui::legendWidth(items, lang, s), mui::kLegendMaxW);
    }
}

// A list with each entry's rules on its right (Boss Rush's mode window, the Co-op difficulty popup): the names with the
// menu's cursor, then the selected entry's rules, a plain line or a bullet, the drawbacks in the Remaining Time row's
// letter colour. The window is sized for the entry with the most rules, so it does not change as the selection moves.
// rows, when given: each entry's hit box for the mouse, its name with the cursor's room.
constexpr float kRuleIndent = 11.0f, kRuleGap = 3.0f, kRuleColumnGap = 16.0f;
constexpr float kNoteLine = mui::kPopupNoteLine, kNoteGap = 6.0f, kNoteAlpha = 0.8f;  // under the rows
constexpr std::uint32_t kDrawbackInk = mui::kPopupWarnInk;

struct Rule {
    std::string text;
    bool bullet;
    bool drawback;
};
struct RuledEntry {
    std::string name;
    std::vector<Rule> rules;
};

inline void drawRuledList(const std::string& title, const std::vector<RuledEntry>& entries, int sel, float cy,
                          const mui::DrawCtx& c, std::uint32_t ink, std::vector<mui::PopupLaid::Rect>* rows = nullptr) {
    const float line = mui::kPopupBodyLine;
    const int n = static_cast<int>(entries.size());
    float namesW = 0.0f;
    for (const RuledEntry& e : entries)
        namesW = std::max(namesW, mui::textWidth(e.name, line));
    const float listW = mui::kPopupListCursorRoom + namesW;
    const float room = mui::kPopupMaxTextW - listW - kRuleColumnGap;
    struct Laid {
        std::vector<std::string> lines;
        bool bullet;
        std::uint32_t ink;
    };
    const auto lay = [&](const RuledEntry& e) {
        std::vector<Laid> out;
        for (const Rule& r : e.rules)
            out.push_back({mui::wrapBalanced(r.text, room - (r.bullet ? kRuleIndent : 0.0f), line), r.bullet,
                           r.drawback ? kDrawbackInk : ink});
        return out;
    };
    float rulesW = 0.0f, rulesH = 0.0f;
    for (const RuledEntry& e : entries) {
        float h = 0.0f;
        for (const Laid& r : lay(e)) {
            h += (h > 0.0f ? kRuleGap : 0.0f) + line * static_cast<float>(r.lines.size());
            for (const std::string& l : r.lines)
                rulesW = std::max(rulesW, mui::textWidth(l, line) + (r.bullet ? kRuleIndent : 0.0f));
        }
        rulesH = std::max(rulesH, h);
    }
    mui::PopupContent at;
    at.placed = true;
    at.cy = cy;
    at.w = listW + kRuleColumnGap + rulesW;
    at.h = std::max(rulesH, line * static_cast<float>(n));
    const mui::PopupLaid laid = mui::drawPopup(title, {}, -1, ink, c, mui::popupBottomAbove(mui::kLegendY), at);
    const float left = (laid.content.x0 + laid.content.x1 - at.w) * 0.5f;
    const float nameX = left + mui::kPopupListCursorRoom;
    std::vector<float> fades(static_cast<std::size_t>(std::max(n, 1)));
    const float rest = mui::popupRowFades(c.window, n, sel, fades.data());
    if (rows)
        rows->clear();
    for (int m = 0; m < n; ++m) {
        const float y = laid.content.y0 + line * (static_cast<float>(m) + 0.5f);
        if (rows)
            rows->push_back({left, y - line * 0.5f, left + listW, y + line * 0.5f});
        const float f = fades[static_cast<std::size_t>(m)];
        mui::drawText(entries[static_cast<std::size_t>(m)].name, nameX, y, line, ink, mui::Align::Left,
                      m == sel ? mui::selectedRowFade(f, rest) : f, c);
        if (m == sel && c.cursor)
            c.cursor(nameX - mui::kPopupListCursorX, y, 1.0f, false, 1.0f);
    }
    if (sel < 0 || sel >= n)
        return;
    const float ruleX = left + listW + kRuleColumnGap;
    float y = laid.content.y0 + line * 0.5f;
    for (const Laid& r : lay(entries[static_cast<std::size_t>(sel)])) {
        if (r.bullet)
            mui::drawText("\xE2\x80\xA2", ruleX, y, line, r.ink, mui::Align::Left, 1.0f, c);
        for (const std::string& l : r.lines) {
            mui::drawText(l, ruleX + (r.bullet ? kRuleIndent : 0.0f), y, line, r.ink, mui::Align::Left, 1.0f, c);
            y += line;
        }
        y += kRuleGap;
    }
}

// The ruled list's mouse, as ChoicePopup's: a move over an entry selects it, a press on the selected one confirms.
// The entry the cursor moved to, or -1; picked: the press confirms sel.
// Name invented: not in the binary
inline int ruledListHover(const mui::MenuInput& in, const std::vector<mui::PopupLaid::Rect>& rows, int sel,
                          bool& picked) {
    const auto hit = [&](int k) {
        const mui::PopupLaid::Rect& r = rows[static_cast<std::size_t>(k)];
        return in.mouseX >= r.x0 && in.mouseX < r.x1 && in.mouseY >= r.y0 && in.mouseY < r.y1;
    };
    picked = false;
    for (const mui::PopupLaid::Rect& r : rows)
        ::kernel::touchpad::menuItem(r.x0, r.y0, r.x1, r.y1);
    if (!in.mouseValid)
        return -1;
    const int n = static_cast<int>(rows.size());
    int moved = -1;
    if (in.mouseMoved)
        for (int k = 0; k < n; ++k)
            if (k != sel && hit(k))
                moved = k;
    if (moved < 0 && in.mousePressed && sel >= 0 && sel < n && hit(sel))
        picked = true;
    return moved;
}

class OnePlayer {
public:
    enum class Result { None, Start, Back };

    // Opens on the first row; it shows once show() is called (the title's lists have faded out).
    void open(std::string title, std::vector<Row> rows) {
        title_ = std::move(title);
        rows_ = std::move(rows);
        sel_ = 0;
        open_ = true;
        shown_ = false;
        t_ = 0.0f;
        closeAt_ = -1.0f;
        result_ = Result::None;
        hits_.clear();
        note_.clear();
        warning_.clear();
        warningShown_ = false;
        action_ = -1;
        reader_.poll(true);
    }
    bool isOpen() const { return open_; }
    bool shown() const { return shown_; }
    void show() {
        if (open_ && !shown_) {
            shown_ = true;
            t_ = 0.0f;
            reader_.poll(true);
        }
    }
    const std::vector<Row>& rows() const { return rows_; }
    std::vector<Row>& rows() { return rows_; }
    void setTitle(std::string title) { title_ = std::move(title); }
    // A note centred between the rows and Start, then its drawback; no room for the one not shown. The window's top is
    // where it is with both, so the rows do not move as the drawback comes and goes.
    void setNote(std::string note, std::string warning, bool warningShown) {
        note_ = std::move(note);
        warning_ = std::move(warning);
        warningShown_ = warningShown;
    }
    // The action row Confirm was pressed on since the last call, or -1. The owner's list then has the input until
    // resume.
    int takeAction() {
        const int a = action_;
        action_ = -1;
        return a;
    }
    void resume() { reader_.poll(true); }
    // What closed it, once it has faded out (then it is no longer open).
    Result result() const { return result_; }
    float alpha() const { return shown_ ? records::popMotion(t_, closeAt_).alpha : 0.0f; }

    // One frame: input, then the fade. True while open.
    bool update() {
        if (!open_)
            return false;
        const mui::MenuInput in = reader_.poll(false);
        if (!shown_)
            return true;
        t_ += records::frameStep();
        if (closeAt_ >= 0.0f) {
            if (t_ - closeAt_ >= records::kPopOut)
                open_ = false;
            return true;
        }
        if (t_ < records::kPopIn) {
            if (in.up || in.down || in.left || in.right || in.confirm || in.back)
                t_ = records::kPopIn;
            return true;
        }
        for (const Hit& h : hits_)
            ::kernel::touchpad::menuItem(std::min(h.x0, h.lx0), h.y0, std::max(h.x1, h.rx1), h.y1);
        const int n = static_cast<int>(rows_.size());
        if (in.up || in.down) {
            sel_ = (sel_ + (in.up ? n : 1)) % (n + 1);
            mui::playSound("SeList_cursor");
        } else if ((in.left || in.right) && sel_ < n) {
            if (step(rows_[static_cast<std::size_t>(sel_)], in.left ? -1 : 1))
                mui::playSound("SeList_cursor");
        } else if (in.confirm) {
            confirm();
        } else if (in.back) {
            mui::playSound("SeList_cancel");
            close(Result::Back);
        } else if (in.mousePressed) {
            click(in.mouseX, in.mouseY);
        }
        return true;
    }

    // The window centred on the screen above the legend line, its title, the rows, Start; the legend under it.
    void draw(const mui::DrawCtx& base, std::uint32_t ink) {
        if (!open_ || !shown_)
            return;
        mui::DrawCtx ctx = base;
        ctx.alpha = base.alpha * alpha();
        if (ctx.alpha <= 0.0f)
            return;
        float labelW = 0.0f;
        for (const Row& r : rows_)
            labelW = std::max(labelW, mui::textWidth(r.label, kLine));
        const float col = valueColW(rows_), cellW = valueCellW(col);
        const std::string start = pauseSaveText::text("ng_start");
        const float gridW = kCursorRoom + labelW + kLabelGap + cellW;
        float gaps = 0.0f;
        for (const Row& r : rows_)
            gaps += r.gap;
        const float leftW = std::max(gridW, kCursorRoom * 2.0f + mui::textWidth(start, kLine));
        mui::PopupContent at;
        at.placed = true;
        at.cy = 0.0f;
        at.w = std::max(leftW, mui::textWidth(title_, kTitleLine));
        at.h = kTitleLine + kTitleGap + kLine * static_cast<float>(rows_.size()) + gaps + kStartGap + kLine;
        std::vector<std::string> note, warning;
        if (!note_.empty()) {
            note = mui::wrapBalanced(note_, at.w, kNoteLine);
            warning = mui::wrapBalanced(warning_, at.w, kNoteLine);
            const float warningH = kNoteLine * static_cast<float>(warning.size());
            at.h += kNoteGap + kNoteLine * static_cast<float>(note.size()) + (warningShown_ ? warningH : 0.0f);
            at.cy = warningShown_ ? 0.0f : -warningH * 0.5f;
        }
        const mui::PopupLaid laid = mui::drawPopup({}, {}, -1, ink, ctx, mui::popupBottomAbove(mui::kLegendY), at);
        const float gridX = (laid.content.x0 + laid.content.x1) * 0.5f;  // the title's, the rows' and Start's middle
        float y = laid.content.y0 + kTitleLine * 0.5f;
        mui::drawText(title_, gridX, y, kTitleLine, ink, mui::Align::Centre, 1.0f, ctx);
        y += kTitleLine * 0.5f + kTitleGap + kLine * 0.5f;
        const float left = gridX - gridW * 0.5f + kCursorRoom;
        const float cellX = left + labelW + kLabelGap;
        hits_.clear();
        for (std::size_t k = 0; k < rows_.size(); ++k) {
            y += rows_[k].gap;
            const bool on = static_cast<int>(k) == sel_;
            const float a = on ? 1.0f : kUnselected;
            mui::drawText(rows_[k].label, left, y, kLine, ink, mui::Align::Left, a, ctx);
            const CellHit h = drawValueCell(rows_[k], col, cellX, y, ink, a, !rows_[k].action, ctx);
            if (on && ctx.cursor)
                ctx.cursor(left - mui::kPopupListCursorX, y, 1.0f, false, 1.0f);
            hits_.push_back({left - kCursorRoom, y - kLine * 0.5f, cellX + cellW, y + kLine * 0.5f, h.lx0 - 2.0f,
                             h.lx1 + 2.0f, h.rx0 - 2.0f, h.rx1 + 2.0f});
            y += kLine;
        }
        if (!note.empty()) {
            y += kNoteGap + (kNoteLine - kLine) * 0.5f;
            for (const std::string& l : note) {
                mui::drawText(l, gridX, y, kNoteLine, ink, mui::Align::Centre, kNoteAlpha, ctx);
                y += kNoteLine;
            }
            if (warningShown_)
                for (const std::string& l : warning) {
                    mui::drawText(l, gridX, y, kNoteLine, kDrawbackInk, mui::Align::Centre, 1.0f, ctx);
                    y += kNoteLine;
                }
            y += (kLine - kNoteLine) * 0.5f;
        }
        y += kStartGap;
        const bool onStart = sel_ == static_cast<int>(rows_.size());
        const float startW = mui::textWidth(start, kLine);
        mui::drawText(start, gridX, y, kLine, ink, mui::Align::Centre, onStart ? 1.0f : kUnselected, ctx);
        if (onStart && ctx.cursor)
            ctx.cursor(gridX - startW * 0.5f - 10.0f, y, 1.0f, false, 1.0f);
        hits_.push_back({gridX - startW * 0.5f - kCursorRoom, y - kLine * 0.5f, gridX + startW * 0.5f + kCursorRoom,
                         y + kLine * 0.5f, 0, 0, 0, 0});
        std::vector<mui::LegendItem> legend = {confirmItem(),
                                               backItem(mui::inputToken(::kernel::platform::menuBackKey())),
                                               directionItem(pauseSaveText::text("ng_choose"), true)};
        if (!onStart && !rows_[static_cast<std::size_t>(sel_)].action)
            legend.push_back(directionItem(pauseSaveText::text("legend_change"), false));
        mui::drawLegend(legend, pauseSaveUi::kLegendY, ink, ctx);
        logLegendWidths("ng-popup", mui::inputToken(::kernel::platform::menuBackKey()), "legend_change");
    }

private:
    struct Hit {
        float x0, y0, x1, y1;      // the row
        float lx0, lx1, rx0, rx1;  // its arrows
    };
    void confirm() {
        if (sel_ < static_cast<int>(rows_.size()) && rows_[static_cast<std::size_t>(sel_)].action) {
            action_ = sel_;
            mui::playSound("SeList_decide");
            return;
        }
        if (sel_ < static_cast<int>(rows_.size())) {
            sel_ = static_cast<int>(rows_.size());
            mui::playSound("SeList_cursor");
            return;
        }
        mui::playSound("SeList_decide");
        close(Result::Start);
    }
    void close(Result r) {
        result_ = r;
        closeAt_ = t_;
    }
    // A click on a row selects it, on a value's arrow changes it, on Start confirms.
    void click(float x, float y) {
        for (std::size_t k = 0; k < hits_.size(); ++k) {
            const Hit& h = hits_[k];
            if (y < h.y0 || y >= h.y1)
                continue;
            if (k < rows_.size() && (x >= h.lx0 && x < h.lx1)) {
                sel_ = static_cast<int>(k);
                if (step(rows_[k], -1))
                    mui::playSound("SeList_cursor");
                return;
            }
            if (k < rows_.size() && (x >= h.rx0 && x < h.rx1)) {
                sel_ = static_cast<int>(k);
                if (step(rows_[k], 1))
                    mui::playSound("SeList_cursor");
                return;
            }
            if (x < h.x0 || x >= h.x1)
                continue;
            if (static_cast<int>(k) == sel_ && (k == rows_.size() || rows_[k].action)) {
                confirm();
            } else if (static_cast<int>(k) != sel_) {
                sel_ = static_cast<int>(k);
                mui::playSound("SeList_cursor");
                if (k == rows_.size())
                    confirm();
            }
            return;
        }
    }

    std::string title_, note_, warning_;
    bool warningShown_ = false;
    std::vector<Row> rows_;
    std::vector<Hit> hits_;
    int sel_ = 0, action_ = -1;
    bool open_ = false, shown_ = false;
    float t_ = 0.0f, closeAt_ = -1.0f;
    Result result_ = Result::None;
    mui::MenuInputReader reader_;
};

}  // namespace ngPopup
}  // namespace gamecore
