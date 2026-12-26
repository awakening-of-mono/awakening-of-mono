#pragma once
// The host's controllers before any is opened: the drivers SDL looks for them with, and what it found.
#include <SDL.h>

#include <cstdio>
#include <string>
#include <vector>

namespace kernel {
namespace pad_devices {

// Before SDL_Init. Windows: XInput has the Xbox 360 class and Bluetooth pads, Windows.Gaming.Input the Xbox One / Series
// ones, some of which (PowerA 20D6:2005) open in XInput and RawInput but never change state there;
// tools/patches/sdl_windows_pad_drivers.patch keeps the two apart. Never both off: DirectInput then takes every XInput
// pad, with no button mapping. PlayStation and other HIDAPI pads are unaffected.
inline void setHints() {
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "1");
    bool wine = false;
#ifdef _WIN32
    if (void* const nt = SDL_LoadObject("ntdll.dll")) {
        wine = SDL_LoadFunction(nt, "wine_get_version") != nullptr;
        SDL_UnloadObject(nt);
    }
#endif
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, wine ? "0" : "1");  // Wine and Proton give every Xbox-like pad through XInput
    // Nintendo pads by position: the bottom face button is SDL's A (Cross) as on every other pad, not the one marked A.
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
}

// The SDL driver that found a device, from the letter SDL puts in its GUID.
inline const char* driverName(const SDL_JoystickGUID& g) {
    switch (g.data[14]) {
    case 'h':
        return "HIDAPI";
    case 'r':
        return "RawInput";
    case 'x':
        return "XInput";
    case 'w':
        return "Windows.Gaming.Input";
    case 'v':
        return "virtual";
    default:
#if defined(_WIN32)
        return "DirectInput";
#elif defined(__ANDROID__)
        return "Android";
#elif defined(__APPLE__)
        return "IOKit";
#else
        return "evdev";
#endif
    }
}

// One joystick for the log and the reports. Not its path, which can hold a Bluetooth address or a serial number.
inline std::string text(int index) {
    const SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(index);
    const char* const name = SDL_JoystickNameForIndex(index);
    char id[33] = {}, ids[96];
    SDL_JoystickGetGUIDString(guid, id, sizeof id);
    std::snprintf(ids, sizeof ids, " (%04X:%04X, %s, %s, ", SDL_JoystickGetDeviceVendor(index),
                  SDL_JoystickGetDeviceProduct(index), driverName(guid), id);
    return std::string(name != nullptr ? name : "unnamed") + ids +
           (SDL_IsGameController(index) ? "used)" : "not used: no button mapping)");
}

// A log line for each device not seen before, also one the game cannot use.
inline void logNew() {
    static std::vector<SDL_JoystickID> s_seen;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        bool seen = id < 0;
        for (const SDL_JoystickID s : s_seen)
            seen = seen || s == id;
        if (seen)
            continue;
        s_seen.push_back(id);
        SDL_Log("[pad-device] %s", text(i).c_str());
    }
}

// The reports' Controllers line.
inline std::string reportText() {
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return "not opened";
    std::string s;
    for (int i = 0; i < SDL_NumJoysticks() && i < 8; ++i)
        s += (i != 0 ? "; " : "") + text(i);
    return s.empty() ? "none" : s;
}

}  // namespace pad_devices
}  // namespace kernel
