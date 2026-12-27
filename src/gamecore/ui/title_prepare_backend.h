#pragma once
// The texture pack in force at the start, prepared over the title menu before a game can begin (PC upgrade). While the
// pack is only looked through, the list stays and takes no pad; with something to make it goes, and the popup stands in
// its place (texture_pack_prepare_backend.h). Run by ui/title_records_backend.h.
#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/tex/texture_enhance_backend.h"
#include "colossus_records_backend.h"
#include "crash_report_backend.h"
#include "options_ui_backend.h"
#include "texture_pack_prepare_backend.h"
#include "title_character_backend.h"

namespace gamecore {

namespace titlePrepare {

namespace mui = ::manager::menuui;

struct State {
    std::uint32_t self = 0;
    bool open = false;
    Uint32 hiddenAt = 0;  // when the list and the logo were told to fade out; 0: they were not
    bool shown = false;   // they have, and the popup is up
    float t = 0.0f, closeAt = -1.0f;
    optionsUi::PackPreparePopup popup;
    mui::MenuInputReader reader;
    std::vector<mui::LegendHit> legend;
};
inline State& state() {
    static State s;
    return s;
}

// A run nobody sits in front of would wait for ever. AOM_PACK_PREPARE_TEST (debug-tools builds): in such runs too.
inline bool attended() {
#if AOM_DEBUG_TOOLS
    static const bool test = std::getenv("AOM_PACK_PREPARE_TEST") != nullptr;
    if (test)
        return true;
#endif
    return !crashUi::unattended();
}

}  // namespace titlePrepare

// The title list takes no pad.
// Name invented: not in the binary
inline bool titlePrepareOpen() {
    return titlePrepare::state().open;
}

// titlemenu's frame while it is open: its input, and at its end the title's list and logo back.
// Name invented: not in the binary
inline void titlePrepareInput() {
    using namespace titlePrepare;
    State& s = state();
    titleWaitTime() = 30.0f;
    mui::MenuInput in = s.reader.poll(false);
    if (s.hiddenAt == 0) {
        s.popup.update({});
        if (!s.popup.isOpen()) {
            s.open = false;
        } else if (s.popup.shown()) {
            s.hiddenAt = std::max<Uint32>(1, SDL_GetTicks());
            SpriteMenuSetDispFlag(s.self, titleChar::listLayerNo(), 0);
            SpriteMenuSetDispFlag(s.self, titleChar::logoLayerNo(s.self), 0);
            std::fprintf(stderr, "[texpack-ui] title: the pack's preparation is shown\n");
        }
        return;
    }
    if (!s.shown) {
        s.popup.update({});
        s.shown = (titleChar::layerGone(s.self, titleChar::listLayerNo()) &&
                   titleChar::layerGone(s.self, titleChar::logoLayerNo(s.self))) ||
                  SDL_GetTicks() - s.hiddenAt >= titleChar::kHideWaitMs;
        return;
    }
    s.t += records::frameStep();
    if (in.mousePressed)
        for (const mui::LegendHit& h : s.legend)
            if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1)
                in.confirm = true;
    if (s.closeAt < 0.0f) {
        s.popup.update(in);
        if (!s.popup.isOpen())
            s.closeAt = s.t;
        return;
    }
    if (s.t - s.closeAt < records::kPopOut)
        return;
    s.open = false;
    titleChar::showTitle(s.self, true);
}

// titlemenu's draw. `atRest`: the title's own list is up and nothing is over it.
// Name invented: not in the binary
inline void titlePrepareDraw(std::uint32_t self, std::uint32_t cls, bool atRest) {
    using namespace titlePrepare;
    State& s = state();
    if (atRest && !s.open && attended() && ::manager::texenh::packPreparation()) {
        optionsUi::curLang() = optionsUi::menuLangIndex();
        s = State();
        s.self = self;
        s.open = true;
        s.popup.open(optionsUi::FileChoiceFlow::shown(
                         ::manager::texenh::u8s(::manager::texenh::u8p(::manager::texenh::packChoice()).filename())),
                     "texpack_turned_off");
        s.reader.poll(true);
    }
    if (!s.open || !s.shown)
        return;
    const mui::DrawCtx c = titleChar::popupCtx(cls, records::popMotion(s.t, s.closeAt).alpha);
    s.popup.draw(c, crashUi::kInk, mui::popupBottomAbove(mui::kLegendY));
    s.legend = mui::drawLegend({{mui::LegendAction::Confirm, optionsUi::tr("legend_confirm"), {}}}, mui::kLegendY,
                               crashUi::kInk, c, crashUi::lang());
}

// The title menu begins again: what is left to prepare is asked for again.
// Name invented: not in the binary
inline void titlePrepareBegin() {
    titlePrepare::state().open = false;
}

}  // namespace gamecore
