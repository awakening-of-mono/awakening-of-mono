#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// The debug menu from a controller: L3 and R3 pressed while L1 and R1 are held toggle the menu bar as F1 does, read
// from the SDL events of any controller (the physical buttons, before Control Style). Opened this way the controllers
// drive the ImGui windows and the game reads them released (kernel/pad/pad_claim_backend.h) until the bar closes.
#include <SDL.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "../../kernel/pad/pad_claim_backend.h"
#include "debug_ui.h"
#if HAS_IMGUI
#include <imgui_internal.h>
#endif

namespace aom::dbg {

struct DebugPad {
    struct Pad {
        SDL_JoystickID id = -1;
        std::uint32_t down = 0;    // buttons held
        std::uint32_t before = 0;  // held since before the pads were taken: not the menu's until let go
        Sint16 stick[4] = {};      // left x, left y, right x, right y
        bool stickBefore[4] = {};  // the same for a pushed stick
    };
    std::vector<Pad> pads;
    bool fired = false;      // the combination, until no pad holds both stick clicks
    bool owns = false;       // the pads drive the menu
    bool focusBar = false;   // put the focus on the menu bar
    std::uint32_t keys = 0;  // the ImGui keys last sent down (kDebugPadKeys)
    bool backKey = false;    // Android's back button, held
};
inline DebugPad& debugPad() {
    static DebugPad s;
    return s;
}

inline constexpr std::uint32_t padBit(int b) {
    return 1u << b;
}
inline constexpr std::uint32_t kPadShoulders =
    padBit(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) | padBit(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
inline constexpr std::uint32_t kPadClicks =
    padBit(SDL_CONTROLLER_BUTTON_LEFTSTICK) | padBit(SDL_CONTROLLER_BUTTON_RIGHTSTICK);

inline DebugPad::Pad& debugPadOf(SDL_JoystickID id) {
    auto& pads = debugPad().pads;
    for (DebugPad::Pad& p : pads)
        if (p.id == id)
            return p;
    pads.push_back({id});
    return pads.back();
}

#if HAS_IMGUI
enum DebugPadKey { kDpUp, kDpDown, kDpLeft, kDpRight, kDpActivate, kDpBack, kDpTitle, kDpSlow, kDpFast };
inline constexpr ImGuiKey kDebugPadKeys[] = {
    ImGuiKey_GamepadDpadUp,    ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft,
    ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadFaceDown, ImGuiKey_GamepadFaceRight,
    ImGuiKey_GamepadFaceLeft,  ImGuiKey_GamepadL1,       ImGuiKey_GamepadR1};
inline constexpr const char* kDebugMenuBarWindow = "##MainMenuBar";

// The back button where ImGui's own cancel would leave nothing to press: the risk popup goes back, and a tool window
// hands the focus to the menu bar. An edit, a popup, a child window and a title bar's buttons are ImGui's.
inline bool debugPadBack() {
    auto& ui = ::manager::debugUI();
    if (ui.toolsWarningOpen) {
        ui.toolsWarningDismiss = true;
        return true;
    }
    const ImGuiContext& g = *GImGui;
    if (g.ActiveId != 0 || g.OpenPopupStack.Size > 0 || g.NavLayer != ImGuiNavLayer_Main)
        return false;
    const ImGuiWindow* w = g.NavWindow;
    if (w != nullptr && w != w->RootWindow && w->RootWindowForNav->ParentWindow != nullptr)
        return false;
    debugPad().focusBar = true;
    return true;
}

// The pads' state to ImGui, as the keys that changed.
inline void debugPadFeed() {
    DebugPad& s = debugPad();
    if (!ImGui::GetCurrentContext())
        return;
    ImGuiIO& io = ImGui::GetIO();
    std::uint32_t now = 0;
    float scroll[2] = {};
    if (s.owns) {
        auto set = [&](DebugPadKey k, bool on) { now |= on ? 1u << k : 0u; };
        for (const DebugPad::Pad& p : s.pads) {
            const std::uint32_t b = p.down & ~p.before;
            auto held = [&](int i) { return (b & padBit(i)) != 0; };
            auto stick = [&](int i) { return p.stickBefore[i] ? 0.0f : static_cast<float>(p.stick[i]) / 32767.0f; };
            set(kDpUp, held(SDL_CONTROLLER_BUTTON_DPAD_UP) || stick(1) < -0.5f);
            set(kDpDown, held(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || stick(1) > 0.5f);
            set(kDpLeft, held(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || stick(0) < -0.5f);
            set(kDpRight, held(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || stick(0) > 0.5f);
            set(kDpActivate, held(SDL_CONTROLLER_BUTTON_A));
            set(kDpBack, held(SDL_CONTROLLER_BUTTON_B));
            set(kDpTitle, held(SDL_CONTROLLER_BUTTON_X));
            set(kDpSlow, held(SDL_CONTROLLER_BUTTON_LEFTSHOULDER));
            set(kDpFast, held(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
            for (int i = 0; i < 2; ++i)
                if (std::abs(stick(2 + i)) > std::abs(scroll[i]))
                    scroll[i] = stick(2 + i);
        }
        set(kDpBack, s.backKey);
    }
    const std::uint32_t pressed = now & ~s.keys;
    for (int k = 0; k < static_cast<int>(sizeof(kDebugPadKeys) / sizeof(kDebugPadKeys[0])); ++k) {
        if ((now ^ s.keys) & (1u << k)) {
            const bool down = (now & (1u << k)) != 0;
            if (!(down && k == kDpBack && debugPadBack()))
                io.AddKeyEvent(kDebugPadKeys[k], down);
        }
    }
    s.keys = now;
    if (pressed != 0) {  // a tap hides the cursor, and ImGui activates nothing without it
        ImGui::SetNavCursorVisible(true);
        GImGui->NavHighlightItemUnderNav = true;
    }
    auto analog = [&](ImGuiKey k, float v) { io.AddKeyAnalogEvent(k, v > 0.2f, v > 0.2f ? v : 0.0f); };
    analog(ImGuiKey_GamepadLStickLeft, -scroll[0]);
    analog(ImGuiKey_GamepadLStickRight, scroll[0]);
    analog(ImGuiKey_GamepadLStickUp, -scroll[1]);
    analog(ImGuiKey_GamepadLStickDown, scroll[1]);
}

// Before the bar is drawn: the focus goes to the bar when it opens, when a tool window hands it back, and when the
// window that had it is gone, so the next press always has something to move.
inline void debugPadFocus() {
    DebugPad& s = debugPad();
    ImGuiContext& g = *GImGui;
    ImGuiWindow* const bar = ImGui::FindWindowByName(kDebugMenuBarWindow);
    if (!s.owns || bar == nullptr || !bar->WasActive || g.OpenPopupStack.Size > 0)
        return;
    const bool lost = g.NavWindow == nullptr || !g.NavWindow->WasActive ||
                      (g.NavWindow == bar && g.NavLayer == ImGuiNavLayer_Main && !g.NavAnyRequest);
    if (!s.focusBar && !lost)
        return;
    const ImGuiID item = bar->NavLastIds[ImGuiNavLayer_Menu];
    const bool first = s.focusBar && item == 0;
    s.focusBar = false;
    ImGui::FocusWindow(bar);
    if (first || item == 0) {
        g.NavLayer = ImGuiNavLayer_Menu;
        ImGui::NavInitWindow(bar, true);
    } else {
        ImGui::SetNavID(item, ImGuiNavLayer_Menu, 0, bar->NavRectRel[ImGuiNavLayer_Menu]);
    }
    ImGui::SetNavCursorVisible(true);
    g.NavHighlightItemUnderNav = true;
}
#else
inline void debugPadFeed() {}
inline void debugPadFocus() {}
#endif

// Who has the pads follows the bar and its risk popup, whatever closed them.
inline void debugPadSync() {
    DebugPad& s = debugPad();
    auto& ui = ::manager::debugUI();
    const bool owns = ui.padOpened && (ui.showDebugMenu || ui.toolsWarningOpen);
    if (owns == s.owns)
        return;
    s.owns = owns;
    ::kernel::padclaim::state().all = owns;
    if (owns) {
        s.focusBar = true;
        for (DebugPad::Pad& p : s.pads) {
            p.before = p.down;
            for (int i = 0; i < 4; ++i)
                p.stickBefore[i] = !::kernel::padclaim::atRest(i, p.stick[i]);
        }
    } else {
        ui.padOpened = false;
        ::kernel::padclaim::state().androidBack = s.backKey;
        for (const DebugPad::Pad& p : s.pads) {
            std::uint32_t axes = 0;
            if (SDL_GameController* const c = SDL_GameControllerFromInstanceID(p.id))
                for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; ++a)
                    if (!::kernel::padclaim::atRest(
                            a, SDL_GameControllerGetAxis(c, static_cast<SDL_GameControllerAxis>(a))))
                        axes |= 1u << a;
            if (p.down != 0 || axes != 0)
                ::kernel::padclaim::withhold(p.id, p.down, axes);
        }
    }
#if HAS_IMGUI
    if (ImGui::GetCurrentContext()) {
        ImGuiIO& io = ImGui::GetIO();
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        if (owns) {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
            ImGui::SetNavCursorVisible(true);
        } else {
            io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        }
    }
#endif
    debugPadFeed();
}

inline void debugPadToggle() {
    auto& ui = ::manager::debugUI();
    if (ui.toolsWarningOpen) {
        ui.toolsWarningDismiss = true;
    } else if (ui.showDebugMenu) {
        ui.showDebugMenu = false;
    } else if (ui.initialized) {
        ui.padOpened = true;
        (ui.toolsWarningNeeded() ? ui.toolsWarningOpen : ui.showDebugMenu) = true;
    }
    SDL_Log("[debug-pad] L1+R1+L3+R3: menu %s", ui.toolsWarningOpen ? "asks first" : ui.showDebugMenu ? "on" : "off");
    debugPadSync();
}

// Every SDL event, ahead of the debug keys. True when the event is the menu's alone.
inline bool debugPadEvent(const SDL_Event& e) {
    DebugPad& s = debugPad();
    debugPadSync();
    switch (e.type) {
    case SDL_CONTROLLERBUTTONDOWN: {
        DebugPad::Pad& p = debugPadOf(e.cbutton.which);
        const std::uint32_t bit = padBit(e.cbutton.button);
        p.down |= bit;
        if ((bit & kPadClicks) != 0 && (p.down & kPadShoulders) == kPadShoulders)
            ::kernel::padclaim::withhold(p.id, bit);
        if (!s.fired && (p.down & (kPadShoulders | kPadClicks)) == (kPadShoulders | kPadClicks)) {
            s.fired = true;
            debugPadToggle();
        }
        break;
    }
    case SDL_CONTROLLERBUTTONUP: {
        DebugPad::Pad& p = debugPadOf(e.cbutton.which);
        p.down &= ~padBit(e.cbutton.button);
        p.before &= p.down;
        ::kernel::padclaim::release(p.id, padBit(e.cbutton.button));
        break;
    }
    case SDL_CONTROLLERAXISMOTION: {
        if (e.caxis.axis > SDL_CONTROLLER_AXIS_RIGHTY)
            return false;
        DebugPad::Pad& p = debugPadOf(e.caxis.which);
        p.stick[e.caxis.axis] = e.caxis.value;
        if (::kernel::padclaim::atRest(e.caxis.axis, e.caxis.value))
            p.stickBefore[e.caxis.axis] = false;
        break;
    }
    case SDL_CONTROLLERDEVICEREMOVED:
        ::kernel::padclaim::release(e.cdevice.which, ~0u);
        for (std::size_t i = 0; i < s.pads.size(); ++i)
            if (s.pads[i].id == e.cdevice.which) {
                s.pads.erase(s.pads.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (e.key.keysym.scancode != SDL_SCANCODE_AC_BACK || e.key.repeat)
            return false;
        s.backKey = e.type == SDL_KEYDOWN;
        break;
    default:
        return false;
    }
    bool clicks = false;
    for (const DebugPad::Pad& p : s.pads)
        clicks = clicks || (p.down & kPadClicks) == kPadClicks;
    s.fired = s.fired && clicks;
    if (s.owns)
        debugPadFeed();
    return s.owns && e.type != SDL_CONTROLLERDEVICEREMOVED;
}

// Once per display frame, its events handled: SDL's state is the truth for a button whose event went elsewhere.
inline void debugPadFrame() {
    DebugPad& s = debugPad();
    for (DebugPad::Pad& p : s.pads) {
        SDL_GameController* const c = SDL_GameControllerFromInstanceID(p.id);
        if (c == nullptr)
            continue;
        std::uint32_t now = 0;
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b)
            now |= SDL_GameControllerGetButton(c, static_cast<SDL_GameControllerButton>(b)) ? padBit(b) : 0u;
        p.before = (p.before | (now & ~p.down)) & now;
        p.down = now;
    }
    debugPadSync();
    if (s.owns)
        debugPadFeed();
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
