#pragma once
// The Options menu's Texture Pack entry: a pack added from a .zip and one removed (PC upgrade), as popups over the
// menu. The work runs on threads of its own (manager/tex/texture_pack_install_backend.h); the menu only polls it.
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "../../kernel/platform/file_picker_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/tex/texture_enhance_backend.h"
#include "file_choice_flow_backend.h"
#include "texture_pack_prepare_backend.h"

namespace gamecore {
namespace optionsUi {

namespace tx = ::manager::texenh;
namespace ti = ::manager::texinstall;

inline void refreshTexturePacks();  // options_ui_backend.h

class TexturePackFlow : public FileChoiceFlow {
public:
    ~TexturePackFlow() override {
        if (job_)
            job_->cancel = levels_->cancel = true;
    }

    bool active() const override { return step_ != Step::Idle || tx::packRequested(); }
    bool answerable() const override {
        return step_ == Step::Unpacking || step_ == Step::Asking || step_ == Step::Telling || addingShown() ||
               (step_ == Step::Preparing && prepare_.shown());
    }

    bool canRemove() const override { return ti::removable(tx::packsDir(), tx::packChoice()); }

    void add() override {
        mui::playSound("SeList_decide");
        step_ = Step::Picking;
        pick_ = startPick("AOM_TEXTURE_PACK_ADD_FILE", "texpack_pick_title", ::kernel::platform::pickTexturePack);
    }

    void askRemove() override {
        mui::playSound("SeList_decide");
        removal_ = std::make_shared<Removal>();
        removal_->name = tx::packChoice();
        step_ = Step::Measuring;
        std::thread([r = removal_, packs = tx::packsDir()] {
            r->bytes = ti::packBytes(packs / tx::u8p(r->name));
            r->done = true;
        }).detach();
    }

    void update(const mui::MenuInput& in) override {
        switch (step_) {
        case Step::Picking:
            if (pick_->done)
                picked();
            return;
        case Step::Inspecting:
            if (addingShown() && cancelled(in))
                return;
            if (job_->finished)
                inspected();
            return;
        case Step::Unpacking:
            if (cancelled(in))
                return;
            if (job_->finished)
                unpacked();
            return;
        case Step::Preparing:
            prepare_.update(in);
            if (!prepare_.isOpen())
                step_ = Step::Idle;
            return;
        case Step::Entering:
            // Its textures are made in the first frames with it, which take long: the full bar stays over them.
            if (!tx::packRequested() && ++frames_ > kFullFrames)
                tell(fill(tr("texpack_added"), "name", label_));
            return;
        case Step::Asking:
            question_.update(in);
            return;
        case Step::Telling:
            message_.update(in);
            if (!message_.isOpen())
                step_ = Step::Idle;
            return;
        case Step::Measuring:
            if (removal_->done)
                measured();
            return;
        case Step::Removing:
            if (removal_->done)
                removed();
            return;
        case Step::Idle:  // a pack was chosen in the list
            if (tx::packRequested())
                prepare();
            return;
        }
    }

    void draw(const mui::DrawCtx& c, std::uint32_t ink, float bottom) override {
        if (step_ == Step::Picking || (step_ == Step::Inspecting && !addingShown()))
            mui::drawPopup(tr("mods_picking"), {}, -1, ink, c, bottom);
        else if (step_ == Step::Inspecting || step_ == Step::Unpacking || step_ == Step::Entering)
            drawAdding(c, ink, bottom);
        else if (step_ == Step::Preparing)
            prepare_.draw(c, ink, bottom);
        else if (step_ == Step::Asking)
            question_.draw(c, ink, bottom);
        else if (step_ == Step::Telling)
            message_.draw(c, ink, bottom);
    }

private:
    using Levels = ::manager::texprep::Preparation;
    static constexpr int kFullFrames = 20;
    enum class Step { Idle, Picking, Inspecting, Asking, Unpacking, Entering, Preparing, Telling, Measuring, Removing };
    struct Removal {
        std::string name;
        std::uint64_t bytes = 0;
        bool ok = false;
        std::atomic<bool> done{false};
    };

    bool addingShown() const { return step_ == Step::Inspecting && SDL_GetTicks() - since_ >= kQuietMs; }

    void tell(const std::string& text) {
        std::fprintf(stderr, "[texpack-ui] %s\n", text.c_str());
        step_ = Step::Telling;
        message_.open(text, {tr("popup_ok")}, 0, {});
    }
    void refuse(const std::string& why) { tell(fill(tr("texpack_add_failed"), "why", why)); }

    void picked() {
        using ::kernel::platform::PickKind;
        ::kernel::platform::PickResult& r = pick_->result;
        if (r.kind == PickKind::Cancelled) {
            step_ = Step::Idle;
            std::fprintf(stderr, "[texpack-ui] nothing chosen\n");
        } else if (r.kind == PickKind::TypePath) {
            tell(tr("mods_add_unavailable"));
        } else if (r.kind == PickKind::Refused) {
            refuse(tr("texpack_why_unreadable"));
        } else {
            job_ = std::make_shared<ti::Job>();
            job_->file = std::move(r.file);
            job_->fileName = r.name;
            job_->fileSize = r.size;
            levels_ = std::make_shared<Levels>();
            label_ = shown(ti::packName(r.name, {}));
            since_ = SDL_GetTicks();
            laid_ = {};
            step_ = Step::Inspecting;
            std::thread([j = job_, packs = tx::packsDir()] {
                ti::inspect(*j, packs, [](const ti::Job& job) -> std::uint64_t {
                    return tx::drawsBlocks() ? ::manager::texprep::copiesOf(job, tx::toAstc()) : 0;
                });
                j->finished = true;
            }).detach();
        }
        pick_.reset();
    }

    // Once the thread is past the point of no return the pack is in, so the press does nothing.
    bool cancelled(const mui::MenuInput& in) {
        if (!cancelPressed(in, laid_) || job_->finished || job_->cancel.exchange(true))
            return false;
        levels_->cancel = true;
        mui::playSound("SeList_cancel");
        std::fprintf(stderr, "[texpack-ui] cancelled at step %d, %d%%\n", job_->unpacked ? 1 + levels_->step.load() : 1,
                     (job_->unpacked ? levels_->permille : job_->permille).load() / 10);
        job_.reset();
        tell(fill(tr("texpack_not_added"), "name", label_));
        return true;
    }

    std::string whyText() const {
        switch (job_->why) {
        case ti::Why::NotZip:
            return tr("texpack_why_not_zip");
        case ti::Why::Damaged:
            return tr("mods_why_damaged");
        case ti::Why::Unreadable:
            return tr("texpack_why_unreadable");
        case ti::Why::NotAllowed:
            return tr("mods_why_not_allowed");
        case ti::Why::Unsupported:
            return tr("archive_why_packing");
        case ti::Why::NeedsMemory:
            return tr("archive_why_memory");
        case ti::Why::OtherArchive:
            return tr("archive_why_other");
        case ti::Why::NoTextures:
            return tr("texpack_why_no_textures");
        case ti::Why::NoSpace:
            return fill(tr("texpack_why_no_space"), "size", packSizeText(job_->need, true));
        default:
            return tr("texpack_why_store");
        }
    }

    void inspected() {
        if (job_->why != ti::Why::None) {
            refuse(whyText());
            job_.reset();
            return;
        }
        label_ = shown(job_->name);
        if (job_->installed.empty()) {
            unpack();
            return;
        }
        step_ = Step::Asking;
        mui::playSound("SeList_decide");
        question_.open(
            fill(tr("texpack_replace_q"), "name", shown(job_->installed)), tr("popup_yes"), tr("popup_no"),
            [this](bool yes) {
                if (yes) {
                    unpack();
                    return;
                }
                std::thread([j = std::move(job_), packs = tx::packsDir()] { ti::discard(*j, packs); }).detach();
                step_ = Step::Idle;
            },
            true);
    }

    void unpack() {
        step_ = Step::Unpacking;
        laid_ = {};
        job_->finished = false;
        job_->cancel = false;
        std::thread([j = job_, p = levels_, packs = tx::packsDir()] {
            ::manager::texprep::addPack(*j, *p, packs, tx::packItems);
            j->finished = true;
        }).detach();
    }

    void unpacked() {
        if (job_->why == ti::Why::None) {
            tx::setPack(job_->name);
            refreshTexturePacks();
            step_ = Step::Entering;
            frames_ = 0;
        } else {
            refuse(whyText());
        }
        job_.reset();
    }

    void prepare() {
        step_ = Step::Preparing;
        prepare_.open(shown(tx::u8s(tx::u8p(tx::packChoice()).filename())), "texpack_not_prepared");
    }

    void measured() {
        step_ = Step::Asking;
        const std::string size = packSizeText(removal_->bytes, false);
        std::fprintf(stderr, "[texpack-ui] asking to remove \"%s\" (%s)\n", removal_->name.c_str(), size.c_str());
        question_.open(fill(fill(tr("texpack_remove_q"), "size", size), "name", shown(removal_->name)), tr("popup_yes"),
                       tr("popup_no"), [this](bool yes) {
                           if (!yes) {
                               step_ = Step::Idle;
                               return;
                           }
                           if (tx::packChoice() == removal_->name)
                               tx::setPack("");
                           step_ = Step::Removing;
                           removal_->done = false;
                           std::thread([r = removal_, packs = tx::packsDir()] {
                               ti::removePack(packs, r->name, [&](bool ok) {
                                   r->ok = ok;
                                   r->done = true;
                               });
                           }).detach();
                       });
    }

    void removed() {
        step_ = Step::Idle;
        if (!removal_->ok) {
            tx::setPack(removal_->name);
            tell(fill(tr("texpack_remove_failed"), "name", shown(removal_->name)));
        }
        refreshTexturePacks();
        removal_.reset();
    }

    void drawAdding(const mui::DrawCtx& c, std::uint32_t ink, float bottom) {
        if (step_ == Step::Entering || job_->unpacked) {
            laid_ = drawPackPreparation("texpack_adding", label_, 1, levels_.get(), ink, c, bottom);
            return;
        }
        laid_ = drawPackProgress(fill(tr("texpack_adding"), "name", label_) + "\n" + tr("texpack_once"), job_->permille,
                                 packStepText(1, 1 + ::manager::texprep::Preparation::kSteps, "texpack_step_unpack"),
                                 {}, ink, c, bottom);
    }

    Step step_ = Step::Idle;
    std::shared_ptr<Pick> pick_;
    std::shared_ptr<ti::Job> job_;
    std::shared_ptr<Removal> removal_;
    std::string label_;
    Uint32 since_ = 0;
    mui::YesNoPopup question_;
    mui::ChoicePopup message_;
    mui::PopupLaid laid_;
    PackPreparePopup prepare_;
    std::shared_ptr<Levels> levels_;  // of the pack being added; made with job_
    int frames_ = 0;
};

}  // namespace optionsUi
}  // namespace gamecore
