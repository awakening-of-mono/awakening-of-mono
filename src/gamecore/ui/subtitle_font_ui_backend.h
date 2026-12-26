#pragma once
// The Options menu's Subtitle Font entry: a font added from a file and one removed (PC upgrade), as popups over the
// menu. The work runs on threads of its own (manager/sprite/subtitle_font_install_backend.h); the menu only polls it.
#include <SDL.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../kernel/platform/file_picker_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/subtitle_font_install_backend.h"
#include "../../manager/sprite/text_font_backend.h"
#include "file_choice_flow_backend.h"

namespace gamecore {
namespace optionsUi {

namespace fi = ::manager::fontinstall;

inline void refreshSubtitleFonts();                             // options_ui_backend.h
inline std::string subtitleFontLabel(const std::string& file);  // same
inline void saveSubtitleFont(const std::string& value);         // same

class SubtitleFontFlow : public FileChoiceFlow {
public:
    ~SubtitleFontFlow() override {
        if (job_)
            job_->cancel = true;
    }

    bool active() const override { return step_ != Step::Idle; }
    bool answerable() const override {
        return step_ == Step::Asking || step_ == Step::Telling || (step_ == Step::Checking && slow());
    }
    // Not the game's own three, nor a saved name whose file is gone: there is nothing to delete.
    bool canRemove() const override {
        return fi::removable(::manager::textPlayerFontFolders(), ::manager::textSubtitleFontChoice());
    }

    void add() override {
        mui::playSound("SeList_decide");
        step_ = Step::Picking;
        pick_ = startPick("AOM_SUBTITLE_FONT_ADD_FILE", "font_pick_title", ::kernel::platform::pickFontFile);
    }

    void askRemove() override {
        mui::playSound("SeList_decide");
        step_ = Step::Asking;
        question_.open(fill(tr("font_remove_q"), "name", shown(subtitleFontLabel(::manager::textSubtitleFontChoice()))),
                       tr("popup_yes"), tr("popup_no"), [this](bool yes) {
                           if (yes)
                               remove();
                           else
                               step_ = Step::Idle;
                       });
    }

    void update(const mui::MenuInput& in) override {
        switch (step_) {
        case Step::Picking:
            if (pick_->done)
                picked();
            return;
        case Step::Checking:
            if (slow() && cancelPressed(in, laid_) && !job_->finished && !job_->cancel.exchange(true)) {
                mui::playSound("SeList_cancel");
                job_.reset();
                step_ = Step::Idle;
            } else if (job_->finished) {
                checked();
            }
            return;
        case Step::Asking:
            question_.update(in);
            return;
        case Step::Storing:
            if (job_->finished)
                stored();
            return;
        case Step::Removing:
            if (removal_->done)
                removed();
            return;
        case Step::Telling:
            message_.update(in);
            if (!message_.isOpen())
                step_ = Step::Idle;
            return;
        default:
            return;
        }
    }

    void draw(const mui::DrawCtx& c, std::uint32_t ink, float bottom) override {
        if (step_ == Step::Picking || (step_ == Step::Checking && !slow()))
            mui::drawPopup(tr("mods_picking"), {}, -1, ink, c, bottom);
        else if (step_ == Step::Checking)
            laid_ = mui::drawPopup(adding(), {mui::PopupRow{tr("mods_cancel")}}, 0, ink, c, bottom);
        else if (step_ == Step::Storing && slow())
            mui::drawPopup(adding(), {}, -1, ink, c, bottom);
        else if (step_ == Step::Asking)
            question_.draw(c, ink, bottom);
        else if (step_ == Step::Telling)
            message_.draw(c, ink, bottom);
    }

private:
    enum class Step { Idle, Picking, Checking, Asking, Storing, Removing, Telling };
    struct Removal {
        std::string file, label;
        bool ok = false;
        std::atomic<bool> done{false};
    };

    bool slow() const { return SDL_GetTicks() - since_ >= kQuietMs; }
    std::string adding() const {
        const std::string& f = job_->fileName;
        return fill(tr("texpack_adding"), "name", shown(::kernel::platform::addedfile::safePart(f, 48)));
    }

    void tell(const std::string& text) {
        std::fprintf(stderr, "[font-ui] %s\n", text.c_str());
        step_ = Step::Telling;
        message_.open(text, {tr("popup_ok")}, 0, {});
    }
    void refuse(const std::string& why) { tell(fill(tr("font_add_failed"), "why", why)); }

    void picked() {
        using ::kernel::platform::PickKind;
        const std::shared_ptr<Pick> pick = std::move(pick_);
        ::kernel::platform::PickResult& r = pick->result;
        if (r.kind == PickKind::Cancelled) {
            step_ = Step::Idle;
        } else if (r.kind == PickKind::TypePath) {
            tell(tr("mods_add_unavailable"));
        } else if (r.kind == PickKind::Refused) {
            refuse(tr("font_why_unreadable"));
        } else {
            job_ = std::make_shared<fi::Job>();
            job_->file = std::move(r.file);
            job_->fileName = r.name;
            job_->folders = ::manager::textPlayerFontFolders();
            job_->loads = ::manager::textFontLoads;
            run(Step::Checking, fi::check);
        }
    }

    void run(Step step, void (*work)(fi::Job&)) {
        step_ = step;
        since_ = SDL_GetTicks();
        laid_ = {};
        job_->finished = false;
        std::thread([j = job_, work] {
            work(*j);
            j->finished = true;
        }).detach();
    }

    std::string whyText() const {
        switch (job_->why) {
        case fi::Why::NotFont:
            return tr("font_why_not_font");
        case fi::Why::Unreadable:
            return tr("font_why_unreadable");
        case fi::Why::TooLarge:
            return fill(tr("font_why_too_large"), "size", fill(tr("size_mb"), "n", std::to_string(fi::kMaxMb)));
        case fi::Why::Damaged:
            return tr("font_why_damaged");
        default:
            return tr("font_why_store");
        }
    }

    void checked() {
        if (job_->why != fi::Why::None) {
            refuse(whyText());
            job_.reset();
        } else if (job_->installed.empty()) {
            run(Step::Storing, fi::store);
        } else {
            step_ = Step::Asking;
            mui::playSound("SeList_decide");
            question_.open(
                fill(tr("font_replace_q"), "name", shown(subtitleFontLabel(job_->installed))), tr("popup_yes"),
                tr("popup_no"),
                [this](bool yes) {
                    if (yes) {
                        run(Step::Storing, fi::store);
                    } else {
                        job_.reset();
                        step_ = Step::Idle;
                    }
                },
                true);
        }
    }

    void stored() {
        if (job_->why == fi::Why::None) {
            ::manager::textPlayerFontsChanged();
            saveSubtitleFont(job_->name);
            refreshSubtitleFonts();
            tell(fill(tr("font_added"), "name", shown(subtitleFontLabel(job_->name))));
        } else {
            refuse(whyText());
        }
        job_.reset();
    }

    void remove() {
        removal_ = std::make_shared<Removal>();
        removal_->file = ::manager::textSubtitleFontChoice();
        removal_->label = shown(subtitleFontLabel(removal_->file));
        saveSubtitleFont("macondo");
        step_ = Step::Removing;
        std::thread([r = removal_, folders = ::manager::textPlayerFontFolders()] {
            r->ok = fi::removeFont(folders, r->file);
            r->done = true;
        }).detach();
    }

    void removed() {
        step_ = Step::Idle;
        ::manager::textPlayerFontsChanged();
        if (!removal_->ok) {
            saveSubtitleFont(removal_->file);
            tell(fill(tr("font_remove_failed"), "name", removal_->label));
        }
        refreshSubtitleFonts();
        removal_.reset();
    }

    Step step_ = Step::Idle;
    std::shared_ptr<Pick> pick_;
    std::shared_ptr<fi::Job> job_;
    std::shared_ptr<Removal> removal_;
    Uint32 since_ = 0;
    mui::YesNoPopup question_;
    mui::ChoicePopup message_;
    mui::PopupLaid laid_;
};

}  // namespace optionsUi
}  // namespace gamecore
