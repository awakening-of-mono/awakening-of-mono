#pragma once
// menu_fade (PC upgrade): the title menu's lists and the Options screen fade where the game cuts. Entering or
// leaving a list (Extras, the co-op and character lists on TITLE_LAYOUT3) the list going away fades out, then the
// next fades in; its host rows (Co-op, Records) come with it, so the frames they take to size their font text no
// longer show as rows popping in. The fades are drawn only: each frame the layers' fade and state are set for the
// title's draw and put back after it, so the menu's states, its pad and its timing are the game's. Options (both
// the title's and the pause menu's) fades OPTION_BG, which its content follows, in on opening and out on leaving;
// the title's waits for the title list to fade out first, and the list fades in once Options has gone.
#include <SDL.h>

#include <algorithm>
#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"

namespace manager {
inline int SpriteMenuGetLayerNoByHashWithoutErrorCheck(void* obj, std::uint32_t hash);  // sprite/sprite.h
}

namespace gamecore {

namespace menuFade {

using ::kernel::ps2mem::ps2ptr;
inline std::uint32_t& W(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline float& F(std::uint32_t a) {
    return *ps2ptr<float>(a);
}

constexpr float kOutSec = 0.15f;  // the list going away
constexpr float kInSec = 0.2f;    // the next list
constexpr float kOptionsInSec = 0.25f;
constexpr float kOptionsOutSec = 0.15f;
constexpr int kHoldFrames = 2;  // the next list stays hidden at least this many draws (its host rows size their text)

// A fade's time: the real time since it started, but no more than its frames at 25 a second, so a frame that
// takes long (a load, a screenshot) does not skip the fade.
struct Clock {
    Uint32 t0 = 0;
    int frames = 0;
    void start() {
        t0 = SDL_GetTicks();
        frames = 0;
    }
    float tick() {
        const float e = std::min(static_cast<float>(SDL_GetTicks() - t0) / 1000.0f, static_cast<float>(frames) / 25.0f);
        ++frames;
        return e;
    }
};

struct Title {
    std::uint32_t cur = 0xffffffffu;  // the class's current layer number at the last draw
    bool listChosen = false;          // a host list on TITLE_LAYOUT3 closed at a choice (titleListClose)
    bool active = false;
    bool outFade = false;
    float outFrom = 1.0f;
    Clock clock;
    std::uint32_t oldLayer = 0, newLayer = 0;
    float aOld = 0.0f, aNew = 1.0f;
    // This draw's overrides, put back by menuFadeTitleDrawEnd.
    bool oldSet = false, newSet = false;
    std::uint32_t oldFlags = 0;
    float oldAlpha = 0.0f, newAlpha = 0.0f;
    // Options over the title (title_options): the list's fade out, and OPTION_BG held until it is gone.
    Clock optionsClock;
    bool optionsHold = false, optionsSet = false;
    float optionsAlpha = 0.0f;
};
inline Title& title() {
    static Title t;
    return t;
}

// The list going away, drawn this frame while it fades out (its host rows draw on it too).
inline bool fadingOut(std::uint32_t layer) {
    const Title& t = title();
    return t.oldSet && layer == t.oldLayer;
}

}  // namespace menuFade

// Before the title's draw (first of the host begins): a change of the current layer between the title list and
// TITLE_LAYOUT3 starts a fade; while it runs, the old list is drawn fading out, then the new one fading in.
// Name invented: not in the binary
inline void menuFadeTitleDrawBegin(std::uint32_t self, std::uint32_t cls) {
    using namespace menuFade;
    Title& t = title();
    t.oldSet = t.newSet = false;
    const std::uint32_t cur = W(cls + 8);
    const std::uint32_t mainNo = W(cell::gamecore::titleMenuLayer);
    const std::uint32_t bonusNo = static_cast<std::uint32_t>(::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
        ps2ptr<void>(self), ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strTitleLayout3))));
    auto isList = [&](std::uint32_t n) { return n != 0xffffffffu && (n == mainNo || n == bonusNo); };
    auto addr = [&](std::uint32_t n) { return W(cls) + n * 0x44u; };
    if (cur != t.cur) {
        if (::kernel::platform::menuFade() && isList(t.cur) && isList(cur)) {
            // A list closed on TITLE_LAYOUT3 at a choice goes on to the choice's screen: that layer is not faded out.
            const bool hostListClosed = t.cur == bonusNo && t.listChosen;
            const float from = t.active && t.newLayer == addr(t.cur) ? t.aNew : 1.0f;
            t.oldLayer = addr(t.cur);
            t.newLayer = addr(cur);
            t.outFade = !hostListClosed && from > 0.0f;
            t.outFrom = from;
            t.clock.start();
            t.active = true;
        } else {
            t.active = false;
        }
        t.cur = cur;
        t.listChosen = false;
    }
    if (!t.active)
        return;
    if (!::kernel::platform::menuFade()) {
        t.active = false;
        return;
    }
    const int drawn = t.clock.frames;
    const float e = t.clock.tick();
    const float outDur = t.outFade ? kOutSec * t.outFrom : 0.0f;
    t.aOld = t.outFade ? std::max(0.0f, t.outFrom * (1.0f - e / std::max(outDur, 1e-3f))) : 0.0f;
    t.aNew = drawn < kHoldFrames ? 0.0f : std::clamp((e - outDur) / kInSec, 0.0f, 1.0f);
    if (t.aOld <= 0.0f && t.aNew >= 1.0f) {
        t.active = false;
        return;
    }
    if (t.aOld > 0.0f && t.oldLayer != t.newLayer) {
        t.oldFlags = W(t.oldLayer + 8);
        t.oldAlpha = F(t.oldLayer + 12);
        if ((t.oldFlags & ::manager::kSpriteLayerStateMask) == ::manager::kSpriteLayerHidden)
            W(t.oldLayer + 8) = t.oldFlags | ::manager::kSpriteLayerFadingOut;
        F(t.oldLayer + 12) = t.aOld;
        t.oldSet = true;
    }
    if (F(t.newLayer + 12) > 0.0f) {
        t.newAlpha = F(t.newLayer + 12);
        // Never 0 while shown: the host rows count the frames their list is drawn to size their text.
        F(t.newLayer + 12) = std::max(t.newAlpha * t.aNew, 1e-3f);
        t.newSet = true;
    }
}

// After the title's draw and its host rows: the layers' fade and state as the game left them.
// Name invented: not in the binary
inline void menuFadeTitleDrawEnd() {
    using namespace menuFade;
    Title& t = title();
    if (t.newSet)
        F(t.newLayer + 12) = t.newAlpha;
    if (t.oldSet) {
        W(t.oldLayer + 8) = t.oldFlags;
        F(t.oldLayer + 12) = t.oldAlpha;
    }
    t.oldSet = t.newSet = false;
}

// Options (optionsUiStep), each frame the menu is up: OPTION_BG's fade in, `clock` started at its opening. While
// the layer still fades in (state 2) its step is held (speed 0) and the fade set here; at 1 the game's step ends it.
// Name invented: not in the binary
inline void menuFadeOptionsIn(std::uint32_t bg, menuFade::Clock& clock) {
    using namespace menuFade;
    if (bg == 0 || !::kernel::platform::menuFade() || W(W(bg) + 12) != 0)
        return;
    const std::uint32_t st = W(bg + 8) & ::manager::kSpriteLayerStateMask;
    if (st != ::manager::kSpriteLayerFadingIn && st != ::manager::kSpriteLayerShown)
        return;
    if (title().optionsHold) {
        clock.start();
        if (st == ::manager::kSpriteLayerFadingIn)
            F(bg + 20) = 0.0f;
        F(bg + 12) = 0.0f;
        return;
    }
    const float a = std::clamp(clock.tick() / kOptionsInSec, 0.0f, 1.0f);
    if (st == ::manager::kSpriteLayerFadingIn) {
        F(bg + 20) = 0.0f;
        F(bg + 12) = a;
    } else if (a < 1.0f) {
        F(bg + 12) = a;
    }
}

// Leaving Options: OPTION_BG's fade from `from` down, `clock` started on leaving; true once it has reached 0 (the caller
// then hides the layer as the game does).
// Name invented: not in the binary
inline bool menuFadeOptionsOut(std::uint32_t bg, menuFade::Clock& clock, float from) {
    using namespace menuFade;
    if (bg == 0 || !::kernel::platform::menuFade() || W(W(bg) + 12) != 0)
        return true;
    const float a = from * (1.0f - clock.tick() / kOptionsOutSec);
    F(bg + 12) = std::max(a, 0.0f);
    return a <= 0.0f;
}

// title_options, as it opens: the title list starts its fade out.
// Name invented: not in the binary
inline void menuFadeTitleOptionsOpen() {
    menuFade::title().optionsClock.start();
}

// title_options, before each draw: the title list (layer `list`) drawn fading out, then unseen while Options is up;
// OPTION_BG is held until the list is gone.
// Name invented: not in the binary
inline void menuFadeTitleOptionsDrawBegin(std::uint32_t list) {
    using namespace menuFade;
    Title& t = title();
    t.optionsSet = false;
    if (list == 0 || !::kernel::platform::menuFade()) {
        t.optionsHold = false;
        return;
    }
    const float a = std::max(0.0f, 1.0f - t.optionsClock.tick() / kOutSec);
    t.optionsHold = a > 0.0f;
    t.optionsAlpha = F(list + 12);
    F(list + 12) = t.optionsAlpha * a;
    t.optionsSet = true;
}

// After it: the list's fade as the game left it.
// Name invented: not in the binary
inline void menuFadeTitleOptionsDrawEnd(std::uint32_t list) {
    menuFade::Title& t = menuFade::title();
    if (t.optionsSet)
        menuFade::F(list + 12) = t.optionsAlpha;
    t.optionsSet = false;
}

// title_options, once Options has gone: the title list fades in.
// Name invented: not in the binary
inline void menuFadeTitleOptionsClosed(std::uint32_t list) {
    using namespace menuFade;
    Title& t = title();
    t.optionsHold = false;
    if (list == 0 || !::kernel::platform::menuFade())
        return;
    t.active = true;
    t.oldLayer = t.newLayer = list;
    t.outFade = false;
    t.outFrom = 0.0f;
    t.clock.start();
}

}  // namespace gamecore
