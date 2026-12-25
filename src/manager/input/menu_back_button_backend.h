#pragma once
// back_button (PC upgrade): which face button goes back in the game's menus. Every sprite menu reads its
// buttons through the menu control button context, the 13-byte table the MANAGER .data cell 0x40320328
// points at (one padManagerData bit number per menu action: [0] decide, [1] cancel, [11] / [12] the
// horse-change pair); gameplay reads PlayerControlButtonContext and never this table. Swapping the
// Triangle and Circle bytes of that table therefore changes every menu and nothing else.
// Retail MenuControlButtonContext_control_europe: 06 04 0c 0e 0f 0d 03 02 0b 08 0b 05 07.
#include <SDL.h>
#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/settings_backend.h"

namespace kernel {
namespace platform {

// Read live: the Options menu's save() takes effect on the next frame. The original Options menu
// (options_ui = 0) keeps Triangle.
inline bool backIsCircle() {
    const char* ui = setting("AOM_OPTIONS_UI");
    if (ui != nullptr && std::strcmp(ui, "0") == 0)
        return false;
    const char* v = setting("AOM_BACK_BUTTON");
    return v != nullptr && std::strcmp(v, "circle") == 0;
}

// The pad button that goes back in menus, and the other face button of the pair (Restore Defaults).
inline std::uint16_t menuBackPadButton() {
    return backIsCircle() ? PadButton::CIRCLE : PadButton::TRIANGLE;
}
inline std::uint16_t menuOtherPadButton() {
    return backIsCircle() ? PadButton::TRIANGLE : PadButton::CIRCLE;
}

// The keyboard / mouse input that presses a pad button through the action bindings (pad.h), so the
// game's own menus take it as that button; bindings::kNone when no bound action presses it.
inline std::uint32_t keyForPadButton(std::uint16_t padButton) {
    for (int a = 0; a < ::kernel::bindings::kPadActionCount; ++a)
        if (::kernel::bindings::padButtonForAction(a) == padButton)
            return ::kernel::bindings::keyBinding(a);
    if (padButton == PadButton::L3)
        return ::kernel::bindings::keyBinding(::kernel::bindings::kL3);
    if (padButton == PadButton::R3)
        return ::kernel::bindings::keyBinding(::kernel::bindings::kR3);
    return ::kernel::bindings::kNone;
}

// The keyboard's menu Back and the other face button's key (Restore Defaults, Delete): every menu,
// the game's and the host's, takes the same key for them. Backspace goes back in every menu too, and is
// Back's key when no keyboard key presses the back button (Modern puts it on View Colossus, a mouse button).
inline std::uint32_t menuBackKey() {
    const std::uint32_t k = keyForPadButton(menuBackPadButton());
    return k > 0 && k < SDL_NUM_SCANCODES ? k : static_cast<std::uint32_t>(SDL_SCANCODE_BACKSPACE);
}
// The other face button's key is R in every menu and control style, so Q and E stay the tab keys (Original
// puts Horse Control, Q, on the other face button).
inline std::uint32_t menuOtherKey() {
    return SDL_SCANCODE_R;
}

}  // namespace platform
}  // namespace kernel

namespace manager {

// Once per host frame, before the scheduler runs the menus. The original bytes are taken again whenever
// the cell moves or the bytes are no longer the ones last written (a reloaded context).
inline void menuBackButtonApply() {
    namespace pm = ::kernel::ps2mem;
    constexpr std::uint32_t kCell = cell::manager::menuControlButtonMap;
    constexpr int kLen = 13;
    constexpr std::uint8_t kTriangle = 4, kCircle = 5;  // padManagerData bits (byte-swapped pad word)
    static std::uint32_t table = 0;
    static std::uint8_t orig[kLen] = {};
    static std::uint8_t written[kLen] = {};
    static bool loggedSwap = false;

    auto mapped = [](std::uint32_t a) { return pm::isRegionReachable(a) || (a >= 0x40000000u && a < 0x40400000u); };
    // A table left behind gets its own bytes back, so it is never taken as an original while swapped.
    auto release = [&]() {
        if (table != 0 && std::memcmp(pm::ps2ptr<std::uint8_t>(table), written, kLen) == 0)
            std::memcpy(pm::ps2ptr<std::uint8_t>(table), orig, kLen);
        table = 0;
    };
    const bool menu = ::kernel::platform::hostMenuWantsMouse();
    ::kernel::getPadSystem().setMenuKeyButtons(menu ? ::kernel::platform::menuBackPadButton() : 0,
                                               menu ? ::kernel::platform::menuOtherPadButton() : 0);
    const std::uint32_t t = *pm::ps2ptr<std::uint32_t>(kCell);
    if (t != table)
        release();
    if (t == 0 || !mapped(t) || !mapped(t + kLen - 1))
        return;
    std::uint8_t* const b = pm::ps2ptr<std::uint8_t>(t);
    if (t != table || std::memcmp(b, written, kLen) != 0) {
        for (int i = 0; i < kLen; ++i)
            if (b[i] > 15) {
                table = 0;
                return;
            }
        std::memcpy(orig, b, kLen);
        std::memcpy(written, b, kLen);
        table = t;
        loggedSwap = false;
    }
    const bool swap = ::kernel::platform::backIsCircle();
    std::uint8_t want[kLen];
    for (int i = 0; i < kLen; ++i)
        want[i] = !swap ? orig[i] : orig[i] == kTriangle ? kCircle : orig[i] == kCircle ? kTriangle : orig[i];
    if (std::memcmp(b, want, kLen) != 0)
        std::memcpy(b, want, kLen);
    std::memcpy(written, want, kLen);
    if (swap && !loggedSwap)
        SDL_Log("[back-button] menu buttons at 0x%08x: circle goes back (decide bit %u, cancel bit %u, [11] bit %u)",
                static_cast<unsigned>(t), want[0], want[1], want[11]);
    loggedSwap = swap;
}

}  // namespace manager
