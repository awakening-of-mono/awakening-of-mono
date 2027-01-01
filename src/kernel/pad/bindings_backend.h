#pragma once
// Host keyboard / mouse bindings (no PS2 equivalent): keys bind to the game's ACTIONS, not to pad
// buttons. An action key presses whichever pad button the game's current button configuration gives
// that action, so the keyboard follows the pad layout. Stored in the settings file as
// keyboard_bindings = "jump=Space; action=E; ...". The menu's Bindings screen drives this API.
#include <SDL2/SDL.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../platform/coop_options_backend.h"
#include "../platform/settings_backend.h"
#include "touch_feed_backend.h"
#include "pad_devices_backend.h"

namespace kernel {
namespace bindings {

enum Action : int {
    kJump,
    kAction,
    kHorseControl,
    kAttack,
    kGrab,
    kViewColossus,
    kNextWeapon,
    kPreviousWeapon,
    kCenterCamera,
    kCameraZoom,
    kPadActionCount,  // the ten above are the game's button configuration
    kForward = kPadActionCount,
    kBack,
    kLeft,
    kRight,
    kWalk,
    kCameraUp,
    kCameraDown,
    kCameraLeft,
    kCameraRight,
    kL3,  // keyboard-only: the pad's L3 / R3 pressed as they are
    kR3,
    kActionCount,
};

// Word of the player button context (gcGlobalVar+0x314, 0x4022C804) each pad action reads: word 0 is
// the previous-weapon bit and word 1 the next-weapon bit (handleWeaponSelectionChange), word 3 the
// sight-on (Attack) bit, word 5 the horse call, 7 / 8 / 9 the boss-interest / zoom / interest keys
// (optionMenuParamSetLoadData). The other three follow the option menu's row order (0x402306E0).
inline constexpr int kContextWord[kPadActionCount] = {2, 4, 5, 3, 6, 7, 1, 0, 9, 8};
inline constexpr std::uint32_t kButtonContext = (cell::gamecore::gcGlobalVar + 0x314u);

// An input code: 0 none, 1..511 an SDL scancode, kMouse + n mouse button n (1 left, 2 middle, 3 right,
// 4 / 5 the side buttons), kWheelUp / kWheelDown a wheel notch.
inline constexpr std::uint32_t kNone = 0;
inline constexpr std::uint32_t kMouse = 0x1000u;
inline constexpr std::uint32_t kWheelUp = 0x2001u;
inline constexpr std::uint32_t kWheelDown = 0x2002u;

inline const char* actionKey(int a) {
    static const char* const kNames[kActionCount] = {"jump",
                                                     "action",
                                                     "horse_control",
                                                     "attack",
                                                     "grab",
                                                     "view_colossus",
                                                     "next_weapon",
                                                     "previous_weapon",
                                                     "center_camera",
                                                     "camera_zoom",
                                                     "forward",
                                                     "back",
                                                     "left",
                                                     "right",
                                                     "walk",
                                                     "camera_up",
                                                     "camera_down",
                                                     "camera_left",
                                                     "camera_right",
                                                     "l3",
                                                     "r3"};
    return a >= 0 && a < kActionCount ? kNames[a] : "";
}

inline std::uint32_t defaultInput(int a) {
    static const std::uint32_t kDefaults[kActionCount] = {SDL_SCANCODE_SPACE,
                                                          SDL_SCANCODE_E,
                                                          SDL_SCANCODE_Q,
                                                          kMouse + SDL_BUTTON_LEFT,
                                                          kMouse + SDL_BUTTON_RIGHT,
                                                          kMouse + SDL_BUTTON_MIDDLE,
                                                          kWheelUp,
                                                          kWheelDown,
                                                          SDL_SCANCODE_C,
                                                          SDL_SCANCODE_Z,
                                                          SDL_SCANCODE_W,
                                                          SDL_SCANCODE_S,
                                                          SDL_SCANCODE_A,
                                                          SDL_SCANCODE_D,
                                                          SDL_SCANCODE_LALT,
                                                          kNone,
                                                          kNone,
                                                          kNone,
                                                          kNone,
                                                          SDL_SCANCODE_LSHIFT,
                                                          SDL_SCANCODE_LCTRL};
    return a >= 0 && a < kActionCount ? kDefaults[a] : kNone;
}

// Fixed keys that never bind: Esc (Start), Tab (Select), Enter (menu confirm), Backspace (frees the
// mouse, main.cpp), F11 (fullscreen, main.cpp) and the arrows (the D-pad).
inline bool isReservedInput(std::uint32_t code) {
    switch (code) {
    case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_TAB:
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
    case SDL_SCANCODE_BACKSPACE:
    case SDL_SCANCODE_F11:
    case SDL_SCANCODE_UP:
    case SDL_SCANCODE_DOWN:
    case SDL_SCANCODE_LEFT:
    case SDL_SCANCODE_RIGHT:
        return true;
    default:
        return false;
    }
}

inline bool isValidInput(std::uint32_t code) {
    return (code > 0 && code < SDL_NUM_SCANCODES) || (code > kMouse && code <= kMouse + 8) || code == kWheelUp ||
           code == kWheelDown;
}

// The settings-file spelling: SDL's scancode name (layout independent), "sc<n>" for a nameless one.
inline std::string inputName(std::uint32_t code) {
    if (code == kWheelUp)
        return "WheelUp";
    if (code == kWheelDown)
        return "WheelDown";
    if (code > kMouse && code <= kMouse + 8)
        return "Mouse" + std::to_string(code - kMouse);
    if (code > 0 && code < SDL_NUM_SCANCODES) {
        const char* n = SDL_GetScancodeName(static_cast<SDL_Scancode>(code));
        return (n && *n) ? std::string(n) : "sc" + std::to_string(code);
    }
    return "none";
}

inline std::uint32_t parseInput(const std::string& s) {
    if (s == "WheelUp")
        return kWheelUp;
    if (s == "WheelDown")
        return kWheelDown;
    if (s.size() == 6 && s.compare(0, 5, "Mouse") == 0 && s[5] >= '1' && s[5] <= '8')
        return kMouse + static_cast<std::uint32_t>(s[5] - '0');
    if (s.size() > 2 && s.compare(0, 2, "sc") == 0 && std::strspn(s.c_str() + 2, "0123456789") == s.size() - 2) {
        const std::int32_t n = std::atol(s.c_str() + 2);
        return n > 0 && n < SDL_NUM_SCANCODES ? static_cast<std::uint32_t>(n) : kNone;
    }
    const SDL_Scancode sc = SDL_GetScancodeFromName(s.c_str());
    return sc == SDL_SCANCODE_UNKNOWN ? kNone : static_cast<std::uint32_t>(sc);
}

// The name to show the player: the key's label in the current keyboard layout; mouse and wheel names
// are for the menu to replace with its pictures.
inline std::string inputDisplayName(std::uint32_t code) {
    if (code > 0 && code < SDL_NUM_SCANCODES) {
        const char* n = SDL_GetKeyName(SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code)));
        if (n && *n)
            return n;
    }
    return inputName(code);
}

struct KeyBindings {
    std::uint32_t code[kActionCount];

    static KeyBindings& get() {
        static KeyBindings b = [] {
            KeyBindings k;
            k.load();
            return k;
        }();
        return b;
    }

    // "name=Input" pairs split by ';'. A missing or unreadable entry keeps the default; "none" unbinds.
    void load() {
        for (int a = 0; a < kActionCount; ++a)
            code[a] = defaultInput(a);
        const char* v = ::kernel::platform::setting("AOM_KEYBOARD_BINDINGS");
        if (!v)
            return;
        const std::string s(v);
        size_t pos = 0;
        while (pos <= s.size()) {
            size_t end = s.find(';', pos);
            if (end == std::string::npos)
                end = s.size();
            const std::string item = s.substr(pos, end - pos);
            pos = end + 1;
            const size_t eq = item.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string name = ::kernel::platform::SettingsBackend::trim(item.substr(0, eq));
            const std::string in = ::kernel::platform::SettingsBackend::trim(item.substr(eq + 1));
            for (int a = 0; a < kActionCount; ++a) {
                if (name != actionKey(a))
                    continue;
                const std::uint32_t c = in == "none" ? kNone : parseInput(in);
                if (in == "none" || (isValidInput(c) && !isReservedInput(c)))
                    code[a] = c;
            }
        }
    }

    void save() const {
        std::string s;
        for (int a = 0; a < kActionCount; ++a) {
            if (a)
                s += "; ";
            s += std::string(actionKey(a)) + "=" + inputName(code[a]);
        }
        ::kernel::platform::SettingsBackend::get().save("keyboard_bindings", s);
    }
};

inline std::uint32_t keyBinding(int action) {
    return action >= 0 && action < kActionCount ? KeyBindings::get().code[action] : kNone;
}

// Binds an input to an action; the action that held it takes this action's old input. False (and
// nothing changes) for a reserved or unknown input.
inline bool bindKey(int action, std::uint32_t input) {
    if (action < 0 || action >= kActionCount || !isValidInput(input) || isReservedInput(input))
        return false;
    KeyBindings& k = KeyBindings::get();
    const std::uint32_t old = k.code[action];
    for (int a = 0; a < kActionCount; ++a)
        if (a != action && k.code[a] == input)
            k.code[a] = old;
    k.code[action] = input;
    k.save();
    return true;
}

inline void restoreDefaultKeys() {
    KeyBindings& k = KeyBindings::get();
    for (int a = 0; a < kActionCount; ++a)
        k.code[a] = defaultInput(a);
    k.save();
}

// The pad button (kernel::PadButton bit) the game's button context gives a pad action. The context holds
// bit indices of the byte-swapped pad word the game tests, so index b is PadButton bit b^8. In co-op the
// context is the one of the player `port` feeds (coop_options_backend.h).
inline std::uint16_t padButtonForAction(int action, int port = 0) {
    if (action < 0 || action >= kPadActionCount)
        return 0;
    const std::uint32_t bit = ::kernel::platform::coop::buttonWord(port, kContextWord[action]);
    return bit < 16 ? static_cast<std::uint16_t>(1u << (bit ^ 8u)) : 0;
}

// Press-a-key capture for the Bindings screen. While capturing, keys, mouse buttons and wheel notches
// reach the game as nothing; the first one pressed is returned by takeCaptured() (Esc too: the menu
// treats it as cancel). Inputs held when the capture ends stay silent until released.
struct Capture {
    bool active = false;
    std::uint32_t result = kNone;
    bool holdUntilRelease = false;
};
inline Capture& capture() {
    static Capture c;
    return c;
}
inline void beginCapture() {
    capture().active = true;
    capture().result = kNone;
}
inline void cancelCapture() {
    if (capture().active)
        capture().holdUntilRelease = true;
    capture().active = false;
}
inline bool capturing() {
    return capture().active;
}
// kNone until an input is pressed; then that input once, and the capture is over.
inline std::uint32_t takeCaptured() {
    Capture& c = capture();
    const std::uint32_t r = c.result;
    if (r != kNone) {
        c.result = kNone;
        c.active = false;
        c.holdUntilRelease = true;
    }
    return r;
}

// The device the player pressed a button on last: drives the menu legend and the Bindings columns.
// A pad stick newly past the deadzone counts as a press; mouse motion does not.
enum Device : int { kDevicePad, kDeviceKeyboardMouse };
inline int& lastDeviceCell() {
    static int d = kDevicePad;
    return d;
}
inline int lastDevice() {
    return lastDeviceCell();
}

// The SDL joystick instance of the pad that pressed a button last; -1 before any.
inline SDL_JoystickID& lastPadInstanceCell() {
    static SDL_JoystickID id = -1;
    return id;
}

// The pad's button pictures: PlayStation for SDL's PS3 / PS4 / PS5 types; Nintendo for the Switch Pro
// Controller and a joined Joy-Con pair (a single Joy-Con is not supported); GameCube for the GameCube pad
// through the Wii U / Switch adapter, which SDL types UNKNOWN, by its vendor and product; Xbox for any other
// (Xbox 360 / One / Series, other makes, unknown and virtual pads, and no pad at all). Taken from the pad
// that pressed last, else the first attached pad, re-read on every call so a hot-plug switches at once. The
// on-screen touch pad is a PlayStation one. button_icons names a family to show instead.
enum PadFamily : int { kPadPlayStation, kPadXbox, kPadNintendo, kPadGameCube };
// button_icons: the family whose pictures always show; -1 (auto): the pad's own.
inline int buttonIconsChoice() {
    const char* v = ::kernel::platform::setting("AOM_BUTTON_ICONS");
    if (!v || !*v)
        return -1;
    static constexpr const char* kNames[] = {"playstation", "xbox", "nintendo", "gamecube"};
    for (int i = kPadPlayStation; i <= kPadGameCube; ++i)
        if (std::strcmp(v, kNames[i]) == 0)
            return i;
    return -1;
}
inline int padFamily() {
    if (touchpad::feed().pictures)
        return kPadPlayStation;
    if (const int choice = buttonIconsChoice(); choice >= 0)
        return choice;
    SDL_GameControllerType type = SDL_CONTROLLER_TYPE_UNKNOWN;
    const char* name = nullptr;
    Uint16 vendor = 0, product = 0;
    if (SDL_WasInit(SDL_INIT_GAMECONTROLLER)) {
        SDL_GameController* c =
            lastPadInstanceCell() >= 0 ? SDL_GameControllerFromInstanceID(lastPadInstanceCell()) : nullptr;
        if (c && SDL_GameControllerGetAttached(c)) {
            type = SDL_GameControllerGetType(c);
            name = SDL_GameControllerName(c);
            vendor = SDL_GameControllerGetVendor(c);
            product = SDL_GameControllerGetProduct(c);
        } else {
            for (int i = 0; i < SDL_NumJoysticks(); ++i)
                if (pad_devices::isPad(i)) {
                    // Asked once per device: SDL 2.30.10 leaks a mapping string on every call.
                    static SDL_JoystickID s_typedId = -1;
                    static SDL_GameControllerType s_type = SDL_CONTROLLER_TYPE_UNKNOWN;
                    if (const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i); id != s_typedId) {
                        s_typedId = id;
                        s_type = SDL_GameControllerTypeForIndex(i);
                    }
                    type = s_type;
                    name = SDL_GameControllerNameForIndex(i);
                    vendor = SDL_JoystickGetDeviceVendor(i);
                    product = SDL_JoystickGetDeviceProduct(i);
                    break;
                }
        }
    }
    // SDL's GameCube adapters (SDL_hidapi_gamecube.c): Nintendo's WUP-028 and EVORETRO's two.
    const bool gameCube =
        (vendor == 0x057E && product == 0x0337) || (vendor == 0x0079 && (product == 0x1843 || product == 0x1846));
    static long s_logged = -1;
    const long key = (static_cast<long>(type) << 1) | (gameCube ? 1 : 0);
    if (name && key != s_logged) {
        s_logged = key;
        SDL_Log("[pad-glyphs] pad %s, SDL type %d, VID %04X PID %04X", name, static_cast<int>(type), vendor, product);
    }
    if (gameCube)
        return kPadGameCube;
    switch (type) {
    case SDL_CONTROLLER_TYPE_PS3:
    case SDL_CONTROLLER_TYPE_PS4:
    case SDL_CONTROLLER_TYPE_PS5:
        return kPadPlayStation;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return kPadNintendo;
    default:
        return kPadXbox;
    }
}

// mouse_sensitivity (co-op port 1: p2_mouse_sensitivity, else player 1's), re-read on every use so a
// change from the menu applies at once.
inline float mouseSensitivity(int port = 0) {
    const char* p2 = port == 1 ? ::kernel::platform::coop::p2Setting("p2_mouse_sensitivity") : nullptr;
    const char* e = p2 ? p2 : ::kernel::platform::setting("AOM_MOUSE_SENSITIVITY");
    const float v = e ? static_cast<float>(std::atof(e)) : 0.0f;
    return v > 0.0f ? v : 1.0f;
}

// mouse_look (co-op port 1: p2_mouse_look, else player 1's; empty: on): the captured mouse turns the free camera
// by angle (gamecore::CameraOptionsBackend::takeMouseLook) instead of pushing the right stick. Re-read on every use.
inline bool mouseLook(int port = 0) {
    const char* p2 = port == 1 ? ::kernel::platform::coop::p2Setting("p2_mouse_look") : nullptr;
    const char* e = p2 ? p2 : ::kernel::platform::setting("AOM_MOUSE_LOOK");
    return e == nullptr || *e == '\0' || std::strcmp(e, "0") != 0;
}

// The mouse counts a port's polls gathered for mouse look since the camera last took them. `polls` counts the polls
// since that take: a bank the camera has not taken for kStalePolls polls (a menu, a pause, a load) is dropped, so a
// camera that comes back does not jump. `toStick`: the camera asked for the mouse on the right stick (the aim reads it).
struct MouseLookBank {
    static constexpr int kStalePolls = 8;
    float x = 0.0f, y = 0.0f;
    int polls = 0;
    bool toStick = false;
};
inline MouseLookBank& mouseLookBank(int port) {
    static MouseLookBank bank[4];
    return bank[port & 3];
}

}  // namespace bindings
}  // namespace kernel
