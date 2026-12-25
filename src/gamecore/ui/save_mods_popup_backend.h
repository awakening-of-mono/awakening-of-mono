#pragma once
// The popup listing a save's mods on the load lists (PC upgrade: mods): a message, a row per mod (name, version,
// state; one that is not on is orange), then OK or the question's answers. More rows than a page holds are paged with
// left / right, as the list's own pages are.
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../../manager/sprite/menu_widgets_backend.h"
#include "save_mods_file_backend.h"

namespace gamecore {
namespace saveMods {

namespace mui = ::manager::menuui;

class Popup {
public:
    // A mod as shown: `id` is drawn where the fonts lack a letter of the name.
    struct Shown {
        std::string name, id, version, state;
        bool held = false;
    };

    void open(std::string message, std::vector<Shown> rows, std::vector<std::string> choices, int sel,
              std::function<void(int)> done) {
        message_ = std::move(message);
        rows_ = std::move(rows);
        choices_ = std::move(choices);
        done_ = std::move(done);
        sel_ = sel;
        page_ = 0;
        open_ = true;
        laid_ = {};
        fitted_.clear();
    }
    bool isOpen() const { return open_; }
    int pages() const { return std::max(1, (static_cast<int>(rows_.size()) + kPageRows - 1) / kPageRows); }

    // Takes this frame's input while open. The answer: the choice's index, Back -1.
    void update(const mui::MenuInput& in) {
        if (!open_)
            return;
        const int n = static_cast<int>(choices_.size());
        int turn = pages() > 1 ? (in.right ? 1 : in.left ? -1 : 0) : 0;
        const bool move = in.up || in.down || (pages() == 1 && (in.left || in.right));
        if (move && n > 1) {
            sel_ = (sel_ + (in.up || in.left ? n - 1 : 1)) % n;
            mui::playSound("SeList_cursor");
        }
        if (in.mouseValid && in.mouseMoved)
            for (int k = 0; k < n; ++k)
                if (k != sel_ && hit(k, in)) {
                    sel_ = k;
                    mui::playSound("SeList_cursor");
                }
        if (in.mousePressed && pages() > 1 && std::abs(in.mouseY - arrowY_) <= kLine * 0.5f)
            for (int side = 0; side < 2; ++side)
                if (std::abs(in.mouseX - arrowX_[side]) <= kArrowHalf)
                    turn = side == 0 ? -1 : 1;
        if (turn != 0) {
            page_ = (page_ + turn + pages()) % pages();
            mui::playSound("SeList_cursor");
        }
        if (in.confirm || (in.mousePressed && hit(sel_, in))) {
            mui::playSound("SeList_decide");
            answer(sel_);
        } else if (in.back) {
            mui::playSound("SeList_cancel");
            answer(-1);
        }
    }

    void draw(const mui::DrawCtx& ctx, std::uint32_t ink, float bottom) {
        if (!open_)
            return;
        fit();
        const bool paged = pages() > 1;
        const int shown = std::min(static_cast<int>(rows_.size()), kPageRows);
        mui::PopupContent c;
        c.w = nameW_ + versionW_ + stateW_ + 2.0f * kColGap;
        c.h = kLine * static_cast<float>(shown + (paged ? 1 : 0));
        std::vector<mui::PopupRow> choices;
        for (const std::string& s : choices_)
            choices.push_back(mui::PopupRow{s});
        laid_ = mui::drawPopup(message_, choices, sel_, ink, ctx, bottom, c);
        const float mid = (laid_.content.x0 + laid_.content.x1) * 0.5f, x = mid - c.w * 0.5f;
        float y = laid_.content.y0 + kLine * 0.5f;
        if (paged) {
            const std::string label = std::to_string(page_ + 1) + "/" + std::to_string(pages());
            mui::drawText(label, mid, y, kLine, ink, mui::Align::Centre, 1.0f, ctx);
            arrowY_ = y;
            for (int side = 0; side < 2; ++side) {
                arrowX_[side] = mid + (side == 0 ? -kArrowAt : kArrowAt);
                if (ctx.valueArrow)
                    ctx.valueArrow(arrowX_[side], y, 1.0f, side == 0, 1.0f);
                ::kernel::touchpad::menuItem(arrowX_[side] - kArrowHalf, y - kLine * 0.5f, arrowX_[side] + kArrowHalf,
                                             y + kLine * 0.5f);
            }
            y += kLine;
        }
        const std::size_t first = static_cast<std::size_t>(page_ * kPageRows);
        for (std::size_t k = first; k < std::min(first + kPageRows, fitted_.size()); ++k, y += kLine) {
            const Shown& r = fitted_[k];
            const std::uint32_t rowInk = r.held ? mui::kPopupWarnInk : ink;
            mui::drawText(r.name, x, y, kLine, rowInk, mui::Align::Left, 1.0f, ctx);
            mui::drawText(r.version, x + nameW_ + kColGap, y, kLine, rowInk, mui::Align::Left, 1.0f, ctx);
            mui::drawText(r.state, x + c.w, y, kLine, rowInk, mui::Align::Right, 1.0f, ctx);
        }
    }

private:
    static constexpr int kPageRows = 8;
    static constexpr float kLine = mui::kPopupBodyLine, kColGap = 18.0f, kVersionMax = 130.0f;
    static constexpr float kArrowAt = 30.0f, kArrowHalf = 10.0f;

    bool hit(int k, const mui::MenuInput& in) const {
        if (k < 0 || static_cast<std::size_t>(k) >= laid_.rows.size())
            return false;
        const mui::PopupLaid::Rect& r = laid_.rows[static_cast<std::size_t>(k)];
        return in.mouseX >= r.x0 && in.mouseX < r.x1 && in.mouseY >= r.y0 && in.mouseY < r.y1;
    }
    void answer(int k) {
        open_ = false;
        if (done_)
            done_(k);
    }
    static std::string cut(const std::string& s, float room) {
        if (mui::textWidth(s, kLine) <= room)
            return s;
        std::size_t lo = 0, hi = s.size();
        while (lo + 1 < hi) {
            const std::size_t m = (lo + hi) / 2;
            (mui::textWidth(shortened(s, m), kLine) <= room ? lo : hi) = m;
        }
        return shortened(s, lo);
    }
    // The rows cut to their columns and the columns' widths, over every page so that no page moves them; measured
    // again when the display changes.
    void fit() {
        mui::DisplayMap dm;
        if (!mui::displayMap(dm) || (!fitted_.empty() && dm.sx() == fitX_ && dm.sy() == fitY_))
            return;
        fitX_ = dm.sx();
        fitY_ = dm.sy();
        fitted_ = rows_;
        nameW_ = versionW_ = stateW_ = 0.0f;
        for (Shown& r : fitted_) {
            if (mui::textWidth(r.version, kLine) < 0.0f)
                r.version.clear();
            r.version = cut(r.version, kVersionMax);
            versionW_ = std::max(versionW_, mui::textWidth(r.version, kLine));
            stateW_ = std::max(stateW_, mui::textWidth(r.state, kLine));
        }
        const float room = mui::kPopupMaxTextW - versionW_ - stateW_ - 2.0f * kColGap;
        for (Shown& r : fitted_) {
            r.name = cut(mui::textWidth(r.name, kLine) > 0.0f ? r.name : r.id, room);
            nameW_ = std::max(nameW_, mui::textWidth(r.name, kLine));
        }
    }

    bool open_ = false;
    std::string message_;
    std::vector<Shown> rows_, fitted_;
    std::vector<std::string> choices_;
    std::function<void(int)> done_;
    int sel_ = 0, page_ = 0;
    float fitX_ = 0.0f, fitY_ = 0.0f, nameW_ = 0.0f, versionW_ = 0.0f, stateW_ = 0.0f;
    float arrowX_[2] = {}, arrowY_ = 0.0f;
    mui::PopupLaid laid_;
};

}  // namespace saveMods
}  // namespace gamecore
