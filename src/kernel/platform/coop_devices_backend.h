#pragma once
// Split-screen co-op (PC upgrade, setting coop): the device each player claimed on the join screen, and the
// pad port it feeds. Until both slots are claimed (and always
// with the coop setting's dev override) runtime.h padRead keeps its fixed order.
#include <SDL.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "android_lifecycle_backend.h"
#include "../pad/controller_light_backend.h"
#include "../pad/pad.h"
#include "../pad/pad_devices_backend.h"
#include "../../debug/harness/pad_script.h"
#include "../../manager/input/menu_back_button_backend.h"

namespace kernel {
namespace platform {
namespace coop_join {

enum class Kind { None, Keyboard, Controller, Script };

struct Device {
    Kind kind = Kind::None;
    SDL_JoystickGUID guid{};
    std::string serial;            // empty when SDL reports none
    SDL_JoystickID instance = -1;  // the controller's current instance; -1 while it is away
    int scriptPort = -1;           // Kind::Script: the AOM_PAD_SCRIPT port it reads
    std::string name;
    int key = 0;  // Kind::Keyboard: the scancode it claimed with (its picture on the join screen)
};

// Local only: two pads on this machine (coop::kLocalPlayers); online each machine claims its own one.
// The grip ring colours (player_lifebar: P1 centre, P2's tint).
inline constexpr std::uint8_t kLed[2][3] = {{0xB9, 0x93, 0xA3}, {0x5A, 0xB4, 0xA8}};

struct State {
    Device slot[2];
    SDL_GameController* ctrl[2] = {nullptr, nullptr};  // a claimed controller's handle while attached
    int playerIndexWas[2] = {-1, -1};
    bool ready = false;  // both claimed and play started: padRead feeds ports from the slots
    // The join screen's view of every device: the controllers it opened, last frame's held state.
    std::vector<SDL_GameController*> open;
    std::vector<SDL_JoystickID> padHeld;  // controllers with a button down last frame
    std::vector<std::uint8_t> keysHeld;
    std::uint16_t scriptHeld[2] = {0, 0};
};
inline State& state() {
    static State s;
    return s;
}

inline bool same(const Device& a, const Device& b) {
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case Kind::Keyboard:
        return true;
    case Kind::Script:
        return a.scriptPort == b.scriptPort;
    case Kind::Controller:
        return a.instance == b.instance && a.instance != -1;
    default:
        return false;
    }
}

inline int slotOf(const Device& d) {
    for (int k = 0; k < 2; ++k)
        if (same(state().slot[k], d))
            return k;
    return -1;
}

inline const char* kindName(Kind k) {
    return k == Kind::Keyboard     ? "keyboard"
           : k == Kind::Controller ? "controller"
           : k == Kind::Script     ? "script"
                                   : "none";
}

inline Device controllerDevice(SDL_GameController* c) {
    Device d;
    d.kind = Kind::Controller;
    SDL_Joystick* j = SDL_GameControllerGetJoystick(c);
    d.guid = SDL_JoystickGetGUID(j);
    d.instance = SDL_JoystickInstanceID(j);
    if (const char* s = SDL_GameControllerGetSerial(c))
        d.serial = s;
    if (const char* n = SDL_GameControllerName(c))
        d.name = n;
    return d;
}

inline void setLed(int slot, SDL_GameController* c, bool on) {
    State& s = state();
    if (c == nullptr) {
        SDL_Log("[coop-join] LED P%d %s: no controller open (logged only)", slot + 1, on ? "set" : "restore");
        return;
    }
    if (on) {
        s.playerIndexWas[slot] = SDL_GameControllerGetPlayerIndex(c);
        const bool has = SDL_GameControllerHasLED(c) == SDL_TRUE;
        const int r = has ? SDL_GameControllerSetLED(c, kLed[slot][0], kLed[slot][1], kLed[slot][2]) : -1;
        SDL_Log("[coop-join] LED P%d rgb=%02X%02X%02X has=%d result=%d", slot + 1, kLed[slot][0], kLed[slot][1],
                kLed[slot][2], has ? 1 : 0, r);
    } else {
        const int r = ::kernel::controller_light::restoreDefault(c, s.playerIndexWas[slot]);
        SDL_Log("[coop-join] LED P%d restore: player index %d result=%d", slot + 1, s.playerIndexWas[slot], r);
    }
}

// A slot claimed: its controller lights in the player's grip colour and rumbles for 200 ms.
inline void claim(int slot, const Device& d) {
    State& s = state();
    s.slot[slot] = d;
    if (d.kind == Kind::Controller) {
        s.ctrl[slot] = nullptr;  // then the slot's own reference (closeAll drops the screen's)
        for (int i = 0; i < SDL_NumJoysticks() && s.ctrl[slot] == nullptr; ++i)
            if (SDL_JoystickGetDeviceInstanceID(i) == d.instance)
                androidOnThreadStack([&] { s.ctrl[slot] = SDL_GameControllerOpen(i); });
        setLed(slot, s.ctrl[slot], true);
        const int r = s.ctrl[slot] ? SDL_GameControllerRumble(s.ctrl[slot], 0xC000, 0xC000, 200) : -1;
        SDL_Log("[coop-join] rumble P%d 200 ms result=%d", slot + 1, r);
    } else {
        SDL_Log("[coop-join] LED/rumble P%d: %s has none (logged only)", slot + 1, kindName(d.kind));
    }
    SDL_Log("[coop-join] P%d claimed by %s%s%s", slot + 1, kindName(d.kind), d.name.empty() ? "" : ": ",
            d.name.c_str());
}

inline void release(int slot) {
    State& s = state();
    if (s.slot[slot].kind == Kind::Controller) {
        setLed(slot, s.ctrl[slot], false);
        if (s.ctrl[slot] != nullptr)
            androidOnThreadStack([&] { SDL_GameControllerClose(s.ctrl[slot]); });
    }
    SDL_Log("[coop-join] P%d released (%s)", slot + 1, kindName(s.slot[slot].kind));
    s.slot[slot] = Device{};
    s.ctrl[slot] = nullptr;
    s.playerIndexWas[slot] = -1;
}

// The join screen's controllers: every attached game controller open, so each can claim.
inline void openAll() {
    State& s = state();
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!::kernel::pad_devices::isPad(i))
            continue;
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        bool have = false;
        for (SDL_GameController* c : s.open)
            have = have || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) == id;
        SDL_GameController* c = nullptr;
        if (!have)
            androidOnThreadStack([&] { c = SDL_GameControllerOpen(i); });
        if (c)
            s.open.push_back(c);
    }
}

inline void closeAll() {
    State& s = state();
    androidOnThreadStack([&] {
        for (SDL_GameController* c : s.open)
            SDL_GameControllerClose(c);  // a claimed controller keeps the slot's own reference
    });
    s.open.clear();
}

// A button newly down on a device this frame; back: the device's menu Back (the back_button face button,
// Escape or Backspace on the keys).
struct Press {
    Device dev;
    bool back = false;
    int dir = 0;           // -1: left (d-pad, arrow key or A), +1: right (d-pad, arrow key or D)
    int vdir = 0;          // -1: up (d-pad, arrow key or W), +1: down (d-pad, arrow key or S)
    bool confirm = false;  // the menus' Confirm: the controller's south face button, Enter, the script's cross
};

inline std::vector<Press> poll() {
    State& s = state();
    std::vector<Press> out;
    openAll();
    const bool circle = backIsCircle();
    // Controllers.
    std::vector<SDL_JoystickID> held;
    for (auto it = s.open.begin(); it != s.open.end();) {
        SDL_GameController* c = *it;
        if (!SDL_GameControllerGetAttached(c)) {
            androidOnThreadStack([&] { SDL_GameControllerClose(c); });
            it = s.open.erase(it);
            continue;
        }
        ++it;
        const SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c));
        int down = -1;
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX && down < 0; ++b)
            if (::kernel::padclaim::button(c, static_cast<SDL_GameControllerButton>(b)))
                down = b;
        if (down < 0 && (::kernel::padclaim::axis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8192 ||
                         ::kernel::padclaim::axis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8192))
            down = SDL_CONTROLLER_BUTTON_MAX;
        if (down < 0)
            continue;
        held.push_back(id);
        bool was = false;
        for (SDL_JoystickID h : s.padHeld)
            was = was || h == id;
        if (!was) {
            const SDL_GameControllerButton back = circle ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_Y;
            const int dir = ::kernel::padclaim::button(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT)    ? -1
                            : ::kernel::padclaim::button(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) ? 1
                                                                                              : 0;
            const int vdir = ::kernel::padclaim::button(c, SDL_CONTROLLER_BUTTON_DPAD_UP)     ? -1
                             : ::kernel::padclaim::button(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) ? 1
                                                                                              : 0;
            const bool isBack = ::kernel::padclaim::button(c, back);
            out.push_back({controllerDevice(c), isBack, dir, vdir,
                           !isBack && ::kernel::padclaim::button(c, SDL_CONTROLLER_BUTTON_A)});
        }
    }
    s.padHeld = held;
    // The keyboard.
    int n = 0;
    const Uint8* ks = SDL_GetKeyboardState(&n);
    if (ks != nullptr) {
        if (s.keysHeld.size() != static_cast<std::size_t>(n))
            s.keysHeld.assign(static_cast<std::size_t>(n), 1);  // keys down when the screen opened count as held
        int first = 0;
        for (int k = 1; k < n; ++k) {
            if (ks[k] && !s.keysHeld[static_cast<std::size_t>(k)] && first == 0)
                first = k;
            s.keysHeld[static_cast<std::size_t>(k)] = ks[k];
        }
        if (first != 0) {
            Press p;
            p.dev.kind = Kind::Keyboard;
            p.dev.key = first;
            p.back = first == SDL_SCANCODE_ESCAPE || first == SDL_SCANCODE_BACKSPACE;
            p.dir = (first == SDL_SCANCODE_LEFT || first == SDL_SCANCODE_A)    ? -1
                    : (first == SDL_SCANCODE_RIGHT || first == SDL_SCANCODE_D) ? 1
                                                                               : 0;
            p.vdir = (first == SDL_SCANCODE_UP || first == SDL_SCANCODE_W)     ? -1
                     : (first == SDL_SCANCODE_DOWN || first == SDL_SCANCODE_S) ? 1
                                                                               : 0;
            p.confirm = first == SDL_SCANCODE_RETURN || first == SDL_SCANCODE_KP_ENTER;
            out.push_back(p);
        }
    }
    // Scripted pads (debug tools; hidden runs open no controller).
    for (int port = 0; port < 2; ++port) {
        if (!::aom::dbg::padScriptUsesPort(port))
            continue;
        const std::uint16_t bits = ::aom::dbg::padScriptHeld(port);
        const std::uint16_t fresh = static_cast<std::uint16_t>(bits & ~s.scriptHeld[port]);
        s.scriptHeld[port] = bits;
        if (fresh == 0)
            continue;
        Press p;
        p.dev.kind = Kind::Script;
        p.dev.scriptPort = port;
        p.dev.name = port == 0 ? "AOM_PAD_SCRIPT" : "AOM_PAD_SCRIPT p2.";
        p.back = (fresh & (circle ? PadButton::CIRCLE : PadButton::TRIANGLE)) != 0;
        p.dir = (fresh & PadButton::LEFT) ? -1 : (fresh & PadButton::RIGHT) ? 1 : 0;
        p.vdir = (fresh & PadButton::UP) ? -1 : (fresh & PadButton::DOWN) ? 1 : 0;
        p.confirm = !p.back && (fresh & PadButton::CROSS) != 0;
        out.push_back(p);
    }
    return out;
}

// Both claimed and confirmed: padRead feeds the ports from the slots from the next frame.
inline void start() {
    State& s = state();
    s.ready = true;
    closeAll();
    SDL_Log("[coop-join] play: port 0 <- %s, port 1 <- %s", kindName(s.slot[0].kind), kindName(s.slot[1].kind));
}

// The session ended (or the join screen was left): the slots freed, the pads' default lights back.
inline void reset(const char* why) {
    State& s = state();
    const bool any = s.slot[0].kind != Kind::None || s.slot[1].kind != Kind::None || s.ready;
    for (int k = 0; k < 2; ++k)
        if (s.slot[k].kind != Kind::None)
            release(k);
    closeAll();
    s.ready = false;
    s.padHeld.clear();
    s.keysHeld.clear();
    s.scriptHeld[0] = s.scriptHeld[1] = 0;
    if (any)
        SDL_Log("[coop-join] reset (%s)", why);
}

// padRead with both slots claimed: a claimed controller that went away is closed and its port unfed; one that
// comes back (the same serial when SDL reports one, else the same GUID) takes its slot again.
inline SDL_GameController* slotController(int slot) {
    State& s = state();
    Device& d = s.slot[slot];
    if (d.kind != Kind::Controller)
        return nullptr;
    if (s.ctrl[slot] != nullptr && !SDL_GameControllerGetAttached(s.ctrl[slot])) {
        SDL_Log("[coop-join] P%d controller detached: %s", slot + 1, d.name.c_str());
        SDL_GameControllerClose(s.ctrl[slot]);
        s.ctrl[slot] = nullptr;
        d.instance = -1;
    }
    if (s.ctrl[slot] != nullptr || !SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return s.ctrl[slot];
    const SDL_JoystickID other = s.slot[slot ^ 1].kind == Kind::Controller ? s.slot[slot ^ 1].instance : -1;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!::kernel::pad_devices::isPad(i) || SDL_JoystickGetDeviceInstanceID(i) == other)
            continue;
        const SDL_JoystickGUID g = SDL_JoystickGetDeviceGUID(i);
        if (std::memcmp(&g, &d.guid, sizeof g) != 0)
            continue;
        SDL_GameController* c = SDL_GameControllerOpen(i);
        if (c == nullptr)
            continue;
        const char* serial = SDL_GameControllerGetSerial(c);
        if (!d.serial.empty() && (serial == nullptr || d.serial != serial)) {
            SDL_GameControllerClose(c);
            continue;
        }
        s.ctrl[slot] = c;
        d.instance = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c));
        SDL_Log("[coop-join] P%d controller back: %s", slot + 1, d.name.c_str());
        setLed(slot, c, true);
        break;
    }
    return s.ctrl[slot];
}

}  // namespace coop_join
}  // namespace platform
}  // namespace kernel
