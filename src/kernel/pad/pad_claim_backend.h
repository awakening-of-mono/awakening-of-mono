#pragma once
// The controller input a host tool takes from the game. The host's readers of an SDL controller (PadSystem::pollSDL2,
// the menus' reader, the photo album, the co-op join screen) read it through button() and axis(): while a tool holds
// the pads (all) everything reads released, and a withheld button or stick reads released until it has been let go.
// The debug menu is the only tool that takes them (debug/ui/debug_pad.h); otherwise SDL's own values pass.
#include <SDL.h>

#include <cstdint>
#include <vector>

namespace kernel {
namespace padclaim {

// Where an axis counts as let go: a stick inside PAD_DEADZONE (0.4), a trigger at the pad poll's 25%.
inline constexpr int kStickRest = 13107, kTriggerRest = 8192;
inline constexpr bool atRest(int axis, int value) {
    const int rest = axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kTriggerRest : kStickRest;
    return value > -rest && value <= rest;
}

struct Withheld {
    SDL_JoystickID pad = -1;
    std::uint32_t buttons = 0, axes = 0;  // a bit per SDL button / axis
};
struct State {
    bool all = false;
    std::vector<Withheld> withheld;
    bool androidBack = false;
};
inline State& state() {
    static State s;
    return s;
}

inline Withheld* find(SDL_JoystickID pad) {
    for (Withheld& w : state().withheld)
        if (w.pad == pad)
            return &w;
    return nullptr;
}

inline bool button(SDL_GameController* c, SDL_GameControllerButton b) {
    const bool down = SDL_GameControllerGetButton(c, b) != 0;
    State& s = state();
    if (s.all)
        return false;
    if (s.withheld.empty())
        return down;
    Withheld* const w = find(SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)));
    if (w == nullptr || (w->buttons & (1u << b)) == 0)
        return down;
    if (!down)
        w->buttons &= ~(1u << b);
    return false;
}

inline Sint16 axis(SDL_GameController* c, SDL_GameControllerAxis a) {
    const Sint16 v = SDL_GameControllerGetAxis(c, a);
    State& s = state();
    if (s.all)
        return 0;
    if (s.withheld.empty())
        return v;
    Withheld* const w = find(SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)));
    if (w == nullptr || (w->axes & (1u << a)) == 0)
        return v;
    if (!atRest(a, v))
        return 0;
    w->axes &= ~(1u << a);
    return v;
}

// Android's back button, which is Start in the game (pad.h).
inline bool androidBack(bool down) {
    State& s = state();
    if (!down)
        s.androidBack = false;
    return down && !s.all && !s.androidBack;
}

inline void withhold(SDL_JoystickID pad, std::uint32_t buttons, std::uint32_t axes = 0) {
    Withheld* w = find(pad);
    if (w == nullptr) {
        state().withheld.push_back({pad});
        w = &state().withheld.back();
    }
    w->buttons |= buttons;
    w->axes |= axes;
}

// A button let go (by its event, so a press and a release between two reads count), or a pad gone (buttons ~0u).
inline void release(SDL_JoystickID pad, std::uint32_t buttons) {
    auto& v = state().withheld;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i].pad != pad)
            continue;
        v[i].buttons &= ~buttons;
        if (buttons == ~0u || (v[i].buttons == 0 && v[i].axes == 0))
            v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
        return;
    }
}

}  // namespace padclaim
}  // namespace kernel
