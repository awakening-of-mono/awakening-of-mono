#pragma once

#include <SDL2/SDL.h>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../../debug/harness/pad_script.h"  // AOM_PAD_SCRIPT (host debug harness)
#include "pad_sys_record_struct.h"
#include "touch_feed_backend.h"
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <algorithm>
#include "../platform/android_lifecycle_backend.h"
#include "touch_android_backend.h"
#endif

namespace kernel {

namespace pad_backend_detail {

constexpr int kRecSize = sizeof(PadSysRecord);

inline std::uint8_t* records() {
    static std::uint8_t recs[PAD_MAX_PADS * kRecSize] = {};
    return recs;
}

inline std::uint32_t& tickCount() {
    static std::uint32_t n = 0;
    return n;
}

// The SDL instance id of the controller each port rumbles, set by runtime::padRead; -1 for none.
inline SDL_JoystickID& rumbleInstance(int port) {
    static SDL_JoystickID ids[PAD_MAX_PADS] = {-1, -1};
    return ids[port];
}

// The VBlank a spin on a port's state waits for (controllerAlertScript's state 1). On the console the
// interrupt preempts the spinning GP thread and the vscheduler's padSysTickProc refreshes +0x118; the host
// has no preemption, so each pass of the spin calls this: runtime.h pumps SDL, feeds the ports, waits a
// field and raises INTC 2. Null before the runtime sets it.
inline void (*&hostSpinVBlankCell())() {
    static void (*fn)() = nullptr;
    return fn;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// SDL 2.30's Android joystick driver has no rumble (ANDROID_JoystickRumble is SDL_Unsupported), so a controller it
// drives rumbles through its own vibrator, the SDL haptic opened from its joystick (the InputDevice's Vibrator; the
// RP6's built-in controls have one, which the system forwards to the device's motor). One motor: the stronger level,
// a one-shot sent again at half its length while the level holds, cancelled on a zero request. 1.1 s, not the 100 ms
// above: Android files a vibration of 1 s or less with no usage as touch feedback (isHapticFeedbackCandidate), which
// the RP6 setting "touch feedback" silences; longer, it obeys the vibration settings a game's should. Every call that
// reaches Java runs on the thread's stack (androidOnThreadStack).
struct AndroidRumble {
    SDL_JoystickID instance = -1;  // the controller the route was made for
    bool sdl = false;              // SDL rumbles it itself (HIDAPI)
    SDL_Haptic* haptic = nullptr;  // its vibrator; null with sdl false: nothing can rumble it
    int level = 0;                 // playing, 0..255
    Uint32 sentAt = 0;
    std::uint16_t request = 0;  // the last request (small motor bit << 8 | large motor), for the log
    bool phone = false;         // port 0 with no controller: the phone's own motor (touch_android_backend.h)
};

inline AndroidRumble& androidRumble(int port) {
    static AndroidRumble r[PAD_MAX_PADS];
    return r[port];
}

// AOM_RUMBLE_LOG=1: a [rumble] line for every request that differs from the port's last, with what was sent.
inline bool androidRumbleLog() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_RUMBLE_LOG");
        return v != nullptr && v[0] == '1';
    }();
    return on;
}

// The route for the port's controller, made again when the controller changes.
inline AndroidRumble& androidRumbleRoute(int port, SDL_GameController* ctrl) {
    AndroidRumble& r = androidRumble(port);
    SDL_Joystick* const joy = ctrl != nullptr ? SDL_GameControllerGetJoystick(ctrl) : nullptr;
    const SDL_JoystickID id = joy != nullptr ? SDL_JoystickInstanceID(joy) : -1;
    if (id == r.instance)
        return r;
    if (r.haptic != nullptr) {
        SDL_Haptic* const h = r.haptic;
        const bool playing = r.level != 0;
        ::kernel::platform::androidOnThreadStack([&] {
            if (playing)
                SDL_HapticRumbleStop(h);
            SDL_HapticClose(h);
        });
    }
    r = AndroidRumble{};
    r.instance = id;
    if (joy == nullptr)
        return r;
    if (SDL_GameControllerHasRumble(ctrl)) {
        r.sdl = true;
        SDL_Log("[rumble] P%d %s: SDL rumbles it", port + 1, SDL_GameControllerName(ctrl));
        return r;
    }
    char why[128] = "";
    ::kernel::platform::androidOnThreadStack([&] {
        if (!SDL_WasInit(SDL_INIT_HAPTIC) && SDL_InitSubSystem(SDL_INIT_HAPTIC) != 0)
            SDL_strlcpy(why, SDL_GetError(), sizeof why);
        else if (SDL_JoystickIsHaptic(joy) != 1)
            SDL_strlcpy(why, "it has no vibrator", sizeof why);
        else if ((r.haptic = SDL_HapticOpenFromJoystick(joy)) == nullptr)
            SDL_strlcpy(why, SDL_GetError(), sizeof why);
        else if (SDL_HapticRumbleInit(r.haptic) != 0) {
            SDL_strlcpy(why, SDL_GetError(), sizeof why);
            SDL_HapticClose(r.haptic);
            r.haptic = nullptr;
        }
    });
    const int sdlRc = SDL_GameControllerRumble(ctrl, 0xFFFF, 0xFFFF, 1);  // what SDL itself makes of a request
    SDL_Log("[rumble] P%d %s: %s%s (SDL_GameControllerRumble %d: %s)", port + 1, SDL_GameControllerName(ctrl),
            r.haptic != nullptr ? "its own vibrator" : "none, ", why, sdlRc, sdlRc != 0 ? SDL_GetError() : "ok");
    return r;
}

// a: the act data (padSysVibSetAcrParam). False when SDL rumbles the port's controller itself.
inline bool androidRumblePlay(int port, SDL_GameController* ctrl, const std::uint8_t* a) {
    if (port == 0 && touchpad::feed().active)
        ctrl = nullptr;  // tests force the pad on over a built-in controller (AOM_TOUCH_FORCE)
    if (androidRumble(port).phone && androidRumble(port).level != 0 && ctrl != nullptr)
        touchpad::phoneVibrate(0, 0);
    AndroidRumble& r = androidRumbleRoute(port, ctrl);
    r.phone = port == 0 && ctrl == nullptr;
    if (r.sdl)
        return false;
    const std::uint16_t request = static_cast<std::uint16_t>((a[0] & 1) << 8 | a[1]);
    const bool changed = request != r.request;
    r.request = request;
    if (r.haptic == nullptr && !r.phone) {
        if (changed && ctrl != nullptr && androidRumbleLog())
            SDL_Log("[rumble] tick %u P%d small %d large %d: no vibrator", tickCount(), port + 1, a[0] & 1, a[1]);
        return true;
    }
    const int level = std::max<int>(a[1], (a[0] & 1) != 0 ? 255 : 0);
    const Uint32 now = SDL_GetTicks();
    const bool send = level != r.level || (level != 0 && now - r.sentAt >= 550u);
    int rc = 0;
    if (send) {
        SDL_Haptic* const h = r.haptic;
        if (r.phone)
            touchpad::phoneVibrate(level, 1100);
        else
            ::kernel::platform::androidOnThreadStack(
                [&] { rc = level == 0 ? SDL_HapticRumbleStop(h) : SDL_HapticRumblePlay(h, level / 255.0f, 1100); });
        r.level = level;
        r.sentAt = now;
    }
    if ((changed || rc != 0) && androidRumbleLog()) {
        const char* const what = !send ? "held" : level == 0 ? "stop" : "play";
        SDL_Log("[rumble] tick %u P%d small %d large %d: %s %d, rc %d%s%s", tickCount(), port + 1, a[0] & 1, a[1], what,
                level, rc, rc != 0 ? " " : "", rc != 0 ? SDL_GetError() : "");
    }
    return true;
}
#endif

}  // namespace pad_backend_detail

// A press a host feature makes on pad 0, as the player would (boss_rush skips the opening with Start):
// bits (PadButton) held for the given number of pad ticks, then released.
struct HostPadPress {
    std::uint16_t bits = 0;
    std::uint32_t ticks = 0;
    // The sticks held the same way (right x, right y, left x, left y; 128 centred), for stickTicks pad ticks.
    std::uint8_t sticks[4] = {128, 128, 128, 128};
    std::uint32_t stickTicks = 0;
};
inline HostPadPress& hostPadPress() {
    static HostPadPress p;
    return p;
}

// Buttons (PadButton bits, per port) a host feature keeps from the game until the player lets them go: photo mode's
// close holds back what was down in it, so no press made there reaches the game (link/bridges/photo_mode.h).
inline std::uint16_t* hostPadHeldBack() {
    static std::uint16_t bits[PAD_MAX_PADS] = {};
    return bits;
}

// Host equivalent of the VBlank interrupt arriving while the EE spins on a pad port's state.
inline void padSpinVBlank() {
    if (void (*const fn)() = pad_backend_detail::hostSpinVBlankCell())
        fn();
}

// Host equivalent of padSysGet (PREVIEW BOOT-ELF 0x00104E78)
// The port's driver record, 0x140 bytes.
// The second argument is never read (0x104E78..0x104E94).
inline std::uint8_t* padSysGet(std::int32_t port, std::int32_t /*unused*/) {
    return pad_backend_detail::records() + port * pad_backend_detail::kRecSize;
}

// Host equivalent of padsysInit (PREVIEW BOOT-ELF 0x00104DF8)
// UNRECOVERABLE: the socket the IOP returns into +0x11C (0x1150B0's result). CHOICE: the port
// number; any value distinct per port serves, and padSysVibSetAcrParam reads it back as the port.
inline void padsysInit() {
    getPadSystem().init();
    for (int port = 0; port < PAD_MAX_PADS; ++port) {
        std::uint8_t* r = padSysGet(port, 0);
        reinterpret_cast<PadSysRecord*>(r)->socket = port;  // 104e4c
        reinterpret_cast<PadSysRecord*>(r)->phase = 0;      // 104e50
    }
}

// Host equivalent of padSysVibSetAcrParam (PREVIEW BOOT-ELF 0x00104EF8)
// The act data sceVibSetActParam sends is a[0] bit 0 for actuator 0 (the small on/off motor) and
// a[1] for actuator 1 (the large motor), packed 1 + 8 bits at 0x104F10..0x104F3C.
// UNRECOVERABLE: the DualShock 2 motor response lives in the pad, and the console holds a level
// until the next packet. CHOICE: large = a[1] * 257 (0 and 255 map to SDL's ends, no invented
// curve), small = 0xFFFF while on; each call lasts 100 ms, longer than the 4-field frame the
// runtime still counts, so a slow frame does not gap and a stalled tick stops within 0.1 s. A
// controller with one motor (Android's vibrators) plays the stronger level (androidRumblePlay).
inline void padSysVibSetAcrParam(const std::uint8_t* d, const std::uint8_t* a) {
    const std::int32_t socket = reinterpret_cast<const PadSysRecord*>(d)->socket;  // 104f48
    if (socket < 0 || socket >= PAD_MAX_PADS)
        return;
    SDL_GameController* ctrl = SDL_GameControllerFromInstanceID(pad_backend_detail::rumbleInstance(socket));
#if defined(__ANDROID__) && AOM_ANDROID_APK
    if (pad_backend_detail::androidRumblePlay(socket, ctrl, a))
        return;
#endif
    if (ctrl == nullptr)
        return;
    const Uint16 bigMotor = static_cast<Uint16>(a[1] * 257u);
    const Uint16 smallMotor = (a[0] & 1) != 0 ? 0xFFFFu : 0u;
    SDL_GameControllerRumble(ctrl, bigMotor, smallMotor, 100);
}

// Host equivalent of padSysTickProc (PREVIEW BOOT-ELF 0x00104CC0)
// The port state, the button-mask
// bytes and the packet come from SDL (runtime::padRead feeds PadSystem before the VBlank that
// runs this); the state machine on +0x118 / +0x120 is the driver's.
// UNRECOVERABLE: the state a host port reports and its button masks. The PS2 values come from
// the IOP driver, which has no host counterpart. CHOICE: a port PadSystem has been fed reports
// state 1 (what iosPadChkConnect reads as connected) with the full DualShock 2 mask
// 0xFF/0xFF/0xFF; a port never fed reports state 0, which takes the driver's disconnected arm.
inline void padSysTickProc() {
    using namespace pad_backend_detail;
    // Not on Android: SDL's update polls the input devices through Java every 3 s, and from this game fiber CheckJNI
    // can abort that call after a device change; the main loop's SDL_PollEvent updates the controllers there.
#if !(defined(__ANDROID__) && AOM_ANDROID_APK)
    SDL_GameControllerUpdate();
#endif
    const PadSystem& ps = getPadSystem();
    const std::uint32_t tick = tickCount()++;
    for (int port = 0; port < PAD_MAX_PADS; ++port) {
        PadSysRecord* const r = reinterpret_cast<PadSysRecord*>(padSysGet(port, 0));
        r->state = ps.fed(port) ? 1 : 0;  // 104cfc/104d10
        if (r->state != 1) {
            r->phase = 0;  // 104dac
            r->buttons[0] = 0;
            r->buttons[1] = 0;
            r->sticks[0] = r->sticks[1] = r->sticks[2] = r->sticks[3] = 0x7F;
            continue;
        }
        if (r->phase == 0) {  // 104d18
            r->buttonMask[0] = 0xFF;
            r->buttonMask[1] = 0xFF;
            r->stickMask = 0xFF;  // 104d30
            r->buttons[0] = 0;
            r->buttons[1] = 0;
            r->phase = r->phase + 1;
            r->sticks[0] = r->sticks[1] = r->sticks[2] = r->sticks[3] = 0x7F;
            continue;
        }
        if (r->phase != 1)
            continue;  // 104d20
        std::uint16_t raw = ps.rawButtons(port);
        raw = ::aom::dbg::padScriptApply(tick, raw, port);
        raw = static_cast<std::uint16_t>(raw | hostPadHeldBack()[port]);
        if (port == 0 && hostPadPress().ticks != 0) {
            raw = static_cast<std::uint16_t>(raw & ~hostPadPress().bits);
            if (--hostPadPress().ticks == 0)
                hostPadPress().bits = 0;
        }
        std::uint8_t stick[4];
        std::memcpy(stick, ps.rawSticks(port), 4);
        ::aom::dbg::padScriptSticks(tick, stick, port);
        if (port == 0 && hostPadPress().stickTicks != 0) {
            std::memcpy(stick, hostPadPress().sticks, 4);
            --hostPadPress().stickTicks;
        }
        if (port == 0 && (raw != ps.rawButtons(port) ||
                          (std::memcmp(stick, ps.rawSticks(port), 4) != 0 && PadSystem::sticksPastDeadzone(stick))))
            ps.notePadUsed();  // a scripted press or stick (menu_mouse_cursor)
        r->buttons[0] = static_cast<std::uint8_t>(r->buttonMask[0] & ~(raw & 0xFF));  // 104d6c..7c
        r->buttons[1] = static_cast<std::uint8_t>(r->buttonMask[1] & ~(raw >> 8));    // 104d80..98
        if (r->stickMask == 0) {                                                      // 104d94
            r->sticks[0] = r->sticks[1] = r->sticks[2] = r->sticks[3] = 0x7F;
        } else {
            std::memcpy(r->sticks, stick, 4);
        }
    }
}

}  // namespace kernel
