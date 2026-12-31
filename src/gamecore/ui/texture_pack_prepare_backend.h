#pragma once
// The popup that waits while a texture pack is prepared (PC upgrade, manager/tex/texture_pack_levels_backend.h): over
// Options, for a pack chosen there (texture_pack_ui_backend.h, which draws the bar for one being added too), and over the
// title menu, for the pack in force at the start (title_prepare_backend.h). Cancel leaves the pack out of use and nothing
// of the preparation; a failure leaves it in use as it is.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/tex/texture_enhance_backend.h"
#include "file_choice_flow_backend.h"

namespace gamecore {
namespace optionsUi {

// Decimal units, as a phone's or a store's sizes; a size asked for is rounded up.
inline std::string packSizeText(std::uint64_t bytes, bool up) {
    const bool gb = bytes >= 999500000ull;
    const std::uint64_t unit = gb ? 100000000ull : 1000000ull;  // tenths of a GB, or MB
    const std::uint64_t n = std::max<std::uint64_t>(1, (bytes + (up ? unit - 1 : unit / 2)) / unit);
    std::string s = std::to_string(gb ? n / 10 : n);
    if (gb && n % 10 != 0) {
        const std::string lang = mui::menuTextLanguage();
        s += (lang == "en" || lang == "ja" ? "." : ",") + std::to_string(n % 10);
    }
    return fill(tr(gb ? "size_gb" : "size_mb"), "n", s);
}

inline std::string packStepText(int step, int steps, const char* what) {
    return fill(fill(fill(tr("texpack_step"), "what", tr(what)), "n", std::to_string(step)), "m",
                std::to_string(steps));
}

// `text`, a bar with its percentage, `step` and `count` under it, and Cancel.
inline mui::PopupLaid drawPackProgress(const std::string& text, int permille, const std::string& step,
                                       const std::string& count, std::uint32_t ink, const mui::DrawCtx& c,
                                       float bottom) {
    constexpr float kLine = ::manager::textRoleLine(::manager::TextRole::Option),
                    kSmall = ::manager::textRoleLine(::manager::TextRole::Small);
    constexpr float kBarW = 203.0f, kGap = 8.0f, kH = 17.0f;
    const float barW = kBarW + kGap + mui::textWidth("100%", kLine);
    permille = std::clamp(permille, 0, 1000);
    mui::PopupContent content;
    content.w = std::max(barW, mui::textWidth(step, kSmall));
    content.h = kH + kSmall * (count.empty() ? 1.0f : 2.0f);
    const mui::PopupLaid laid = mui::drawPopup(text, {mui::PopupRow{tr("mods_cancel")}}, 0, ink, c, bottom, content);
    const float mid = (laid.content.x0 + laid.content.x1) * 0.5f, x = mid - barW * 0.5f,
                y = laid.content.y0 + kH * 0.5f;
    mui::drawFill(x, y - 1.25f, x + kBarW, y + 1.25f, ink, 0.25f, c);
    mui::drawFill(x, y - 1.9f, x + kBarW * static_cast<float>(permille) / 1000.0f, y + 1.9f, ink, 0.9f, c);
    mui::drawText(fill(tr("fmt_percent"), "n", std::to_string(permille / 10)), x + barW, y, kLine, ink,
                  mui::Align::Right, 1.0f, c);
    mui::drawText(step, mid, laid.content.y0 + kH + kSmall * 0.5f, kSmall, ink, mui::Align::Centre, 1.0f, c);
    if (!count.empty())
        mui::drawText(count, mid, laid.content.y0 + kH + kSmall * 1.5f, kSmall, ink, mui::Align::Centre, 1.0f, c);
    return laid;
}

// drawPackProgress for the preparation `p`, `before` steps after the start. `p` null: it is about to begin.
inline mui::PopupLaid drawPackPreparation(const char* title, const std::string& label, int before,
                                          const ::manager::texprep::Preparation* p, std::uint32_t ink,
                                          const mui::DrawCtx& c, float bottom) {
    const int step = p ? p->step.load() : 1;
    const std::uint32_t total = p ? p->total.load() : 0;
    const std::string count =
        step < 2 || total == 0
            ? std::string()
            : fill(fill(tr("update_progress"), "done", std::to_string(p->done)), "total", std::to_string(total));
    return drawPackProgress(fill(tr(title), "name", label) + "\n" + tr("texpack_once"), p ? p->permille.load() : 0,
                            packStepText(before + step, before + ::manager::texprep::Preparation::kSteps,
                                         step < 2      ? "texpack_step_check"
                                         : p->converts ? "texpack_step_convert"
                                                       : "texpack_step_make"),
                            count, ink, c, bottom);
}

class PackPreparePopup {
public:
    // `cancelled`: the message after a Cancel, with {name}.
    void open(std::string label, const char* cancelled) {
        *this = PackPreparePopup();
        cancelled_ = cancelled;
        label_ = std::move(label);
        since_ = SDL_GetTicks();
        open_ = true;
    }
    bool isOpen() const { return open_; }
    // There is something to wait for or to read: a pack that has all it needs is through before that.
    bool shown() const {
        return message_.isOpen() || (work_ && (work_->total != 0 || SDL_GetTicks() - since_ >= kCheckMs));
    }

    void update(const mui::MenuInput& in) {
        namespace tx = ::manager::texenh;
        if (!open_)
            return;
        if (told_) {
            message_.update(in);
            open_ = message_.isOpen();
            return;
        }
        const auto ended = tx::endedPreparation();
        if (const auto p = tx::packPreparation(); p && !ended) {
            work_ = p;
            p->go = true;
            if (shown() && !p->cancel && FileChoiceFlow::cancelPressed(in, laid_)) {
                p->discard = true;
                p->cancel = true;
                mui::playSound("SeList_cancel");
                std::fprintf(stderr, "[texpack-ui] preparation cancelled at %u of %u\n", p->done.load(),
                             p->total.load());
            }
            return;
        }
        if (tx::packRequested())
            return;
        using ::manager::texinstall::Why;
        if (ended)
            work_ = ended;
        if (work_ && work_->why != Why::None) {
            const bool space = work_->why == Why::NoSpace;
            const std::string s =
                work_->why == Why::Cancelled
                    ? tr(cancelled_)
                    : fill(tr("texpack_prepare_failed"), "why",
                           space ? fill(tr("texpack_why_no_space"), "size", packSizeText(work_->need, true))
                                 : tr("texpack_why_store"));
            told_ = true;
            message_.open(fill(s, "name", label_), {tr("popup_ok")}, 0, {});
            std::fprintf(stderr, "[texpack-ui] %s\n", fill(s, "name", label_).c_str());
            return;
        }
        // The pack's textures are made in the first frames with it, which take long: the full bar stays over them.
        if (!shown() || ++fullFrames_ > kFullFrames)
            open_ = false;
    }

    void draw(const mui::DrawCtx& c, std::uint32_t ink, float bottom) {
        if (message_.isOpen()) {
            message_.draw(c, ink, bottom);
            return;
        }
        if (!open_ || !shown())
            return;
        laid_ = drawPackPreparation("texpack_preparing", label_, 0, work_.get(), ink, c, bottom);
    }

private:
    static constexpr Uint32 kCheckMs = 1000;
    static constexpr int kFullFrames = 20;

    bool open_ = false, told_ = false;
    const char* cancelled_ = "";
    std::string label_;
    int fullFrames_ = 0;
    Uint32 since_ = 0;
    std::shared_ptr<::manager::texprep::Preparation> work_;
    mui::ChoicePopup message_;
    mui::PopupLaid laid_;
};

}  // namespace optionsUi
}  // namespace gamecore
