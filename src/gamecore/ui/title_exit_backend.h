#pragma once
// Back on the title's main list asks whether to exit the game (PC upgrade, setting title_exit): a Yes / No popup, No
// chosen first, over the scene, the list and the logo faded out as under the New Game popup. Yes ends the program as
// closing its window does (SDL_QUIT, main.cpp's loop); No and Back return to the list.
#include <SDL.h>

#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/android_lifecycle_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "options_ui_strings.h"
#include "pause_save_ui_backend.h"
#include "title_character_backend.h"
#include "title_coop_backend.h"
#include "title_records_backend.h"

namespace gamecore {

namespace titleExit {

namespace mui = ::manager::menuui;

struct State {
    std::uint32_t self = 0;
    mui::YesNoPopup popup;
    mui::MenuInputReader reader;
    bool open = false;     // the question is up, or waits for the lists under it to fade out
    bool shown = false;    // ... and is drawn
    bool leaving = false;  // Yes was chosen: the lists stay hidden until the program ends
    int closing = 0;       // frames since No; 0 when the list has the pad
    int live = 0;          // frames the list has had the pad
};
inline State& state() {
    static State s;
    return s;
}

// The title's main list is at rest and takes the pad.
inline bool listAtRest(std::uint32_t cls) {
    const std::uint32_t layer = titleCoop::listLayer(cls);
    return titleCoop::listLive(cls) && !titleExtraPageOpen() && !titleBossRushResultOpen() &&
           pauseSaveUi::W(cell::gamecore::titleDemoFinishFlag) == 0 &&
           (pauseSaveUi::W(layer + 8) & ::manager::kSpriteLayerStateMask) == ::manager::kSpriteLayerShown;
}

inline void answer(bool yes) {
    State& s = state();
    SDL_Log("[title-exit] %s", yes ? "Yes: exit" : "No");
    s.shown = false;
    if (!yes) {
        s.open = false;
        s.closing = 1;
        titleChar::showTitle(s.self, true);
        return;
    }
    s.leaving = true;
    ::kernel::platform::androidOnThreadStack([] {
        SDL_Event quit{};
        quit.type = SDL_QUIT;
        SDL_PushEvent(&quit);
    });
}

}  // namespace titleExit

// The question is up, or the press that closed it is still down: the title list takes no pad.
// Name invented: not in the binary
inline bool titleExitOpen() {
    return titleExit::state().open || titleExit::state().closing != 0;
}

// titlemenu, after the menu's POST each frame: Back on the main list opens the question; its input.
// Name invented: not in the binary
inline void titleExitAfterPost(std::uint32_t self, std::uint32_t cls) {
    using namespace titleExit;
    State& s = state();
    if (s.leaving)
        return;
    if (s.open) {
        titleWaitTime() = 30.0f;
        if (!s.shown && ((titleChar::layerGone(self, titleChar::listLayerNo()) &&
                          titleChar::layerGone(self, titleChar::logoLayerNo(self))) ||
                         SDL_GetTicks() - titleChar::state().hiddenAt >= titleChar::kHideWaitMs)) {
            s.shown = true;
            s.reader.poll(true);
            return;
        }
        if (s.shown)
            s.popup.update(s.reader.poll(false));
        return;
    }
    if (s.closing != 0) {
        // The menu's pad word can follow the reader's by a frame: the press that answered No must not reach the list.
        namespace PB = ::kernel::PadButton;
        const ::kernel::IosPadData& pad = ::manager::padManagerData()->state;
        ++s.closing;
        if (s.closing > 3 && ((pad.held | pad.pressed) & (PB::CROSS | PB::CIRCLE | PB::TRIANGLE)) == 0)
            s.closing = 0;
        s.live = 0;
        return;
    }
    if (!::kernel::platform::titleExitEnabled())
        return;
    // The menu's pad word can follow the host screens' reader by a frame: the Back that closed one (the Co-op list,
    // Options, which runs inside the POST of its decide) opens nothing.
    const std::uint32_t events = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls)->padEvent;
    if (!listAtRest(cls) || (events & (::manager::kMenuPadDecide | ::manager::kMenuPadAnyDecide)) != 0) {
        s.live = 0;
        return;
    }
    if (++s.live <= 3 || (events & ::manager::kMenuPadCancel) == 0)
        return;
    mui::playSound("SeList_decide");
    SDL_Log("[title-exit] asked");
    s.self = self;
    s.live = 0;
    s.open = true;
    s.shown = false;
    s.popup.open(pauseSaveText::text("title_exit_q"), pauseSaveText::text("popup_yes"), pauseSaveText::text("popup_no"),
                 &answer);
    titleChar::hideTitle(titleChar::state(), self, true);
}

// After the title's draw: the question, its legend under it.
// Name invented: not in the binary
inline void titleExitDraw(std::uint32_t cls) {
    using namespace titleExit;
    const State& s = state();
    if (!s.shown)
        return;
    const mui::DrawCtx ctx = titleChar::popupCtx(cls, 1.0f);
    s.popup.draw(ctx, 0xFFFFFFu, mui::popupBottomAbove(mui::kLegendY));
    mui::drawLegend({pauseSaveUi::confirmItem(), pauseSaveUi::backItem()}, mui::kLegendY, 0xFFFFFFu, ctx);
}

}  // namespace gamecore
