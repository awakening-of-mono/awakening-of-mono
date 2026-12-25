#pragma once

#include <SDL2/SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../platform/settings_backend.h"
#include "../platform/host_menu_mouse_backend.h"
#include "bindings_backend.h"
#include "pad_claim_backend.h"
#include "touch_feed_backend.h"
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include "../platform/android_lifecycle_backend.h"
#endif

namespace kernel {

// PS2 DualShock 2 button bits (after inversion, 1=pressed)
// From scePad2 SDK documentation
namespace PadButton {
constexpr uint16_t SELECT = 0x0001;
constexpr uint16_t L3 = 0x0002;
constexpr uint16_t R3 = 0x0004;
constexpr uint16_t START = 0x0008;
constexpr uint16_t UP = 0x0010;
constexpr uint16_t RIGHT = 0x0020;
constexpr uint16_t DOWN = 0x0040;
constexpr uint16_t LEFT = 0x0080;
constexpr uint16_t L2 = 0x0100;
constexpr uint16_t R2 = 0x0200;
constexpr uint16_t L1 = 0x0400;
constexpr uint16_t R1 = 0x0800;
constexpr uint16_t TRIANGLE = 0x1000;
constexpr uint16_t CIRCLE = 0x2000;
constexpr uint16_t CROSS = 0x4000;
constexpr uint16_t SQUARE = 0x8000;
}

// Matches t_scePad2ButtonData from Fantaskink padSys.h
// Located at t_padSysData+0x104
struct ScePadButtonData {
    uint8_t buttonsLo;     // +0x00 (inverted: 0=pressed)
    uint8_t buttonsHi;     // +0x01
    uint8_t analogLVer;    // +0x02 left stick vertical (0=up, 255=down, 128=center)
    uint8_t analogLHor;    // +0x03 left stick horizontal (0=left, 255=right, 128=center)
    uint8_t analogRVer;    // +0x04 right stick vertical
    uint8_t analogRHor;    // +0x05 right stick horizontal
    uint8_t pressure[12];  // +0x06 pressure-sensitive button data
};

// Pad work buffer — derived from iosPadGetXZInputL assembly analysis
// Each pad has one of these (0x78 bytes, iterated with stride 0x78 in the loop)
struct PadWork {
    uint32_t buttons;          // +0x00 current frame buttons (inverted from raw)
    uint32_t buttonsPrev;      // +0x04 previous frame buttons
    uint32_t buttonsPressed;   // +0x08 newly pressed this frame (buttons & ~buttonsPrev)
    uint32_t buttonsReleased;  // +0x0c newly released (~buttons & buttonsPrev)
    uint32_t buttonsAccum;     // +0x10 accumulated flags
    float analogValues[16];    // +0x14 per-button analog (0x40 bytes)
    uint8_t stickLX;           // +0x54 raw left stick X byte
    uint8_t stickLY;           // +0x55 raw left stick Y byte
    uint8_t stickRX;           // +0x56 raw right stick X byte
    uint8_t stickRY;           // +0x57 raw right stick Y byte
    float stickLXf;            // +0x58 processed left X float
    float stickLYf;            // +0x5c processed left Y float
    float stickRXf;            // +0x60 processed right X float
    float stickRYf;            // +0x64 processed right Y float
    float stickLXt;            // +0x68 thresholded left X
    float stickLYt;            // +0x6c thresholded left Y
    float stickRXt;            // +0x70 thresholded right X
    float stickRYt;            // +0x74 thresholded right Y
};

// Constants from binary (verified via assembly at 0x40017814)
constexpr float PAD_DEADZONE = 0x1.9999980000000p-2;  // 0x3ecccccc
constexpr float PAD_MIN_THRESHOLD = 0.08f;            // 0x3da3d70a
constexpr int PAD_MAX_PADS = 2;

class PadSystem {
public:
    void init() { std::memset(work_, 0, sizeof(work_)); }

    // Converts raw stick byte (0-255, center=128) to float (-1.0..+1.0)
    // From assembly analysis of stick processing in iosPadGetXZInputL
    static float stickByteToFloat(uint8_t raw) { return (static_cast<float>(raw) - 128.0f) / 128.0f; }

    // Per-axis deadzone remap [threshold..1.0] -> [0.0..1.0]; host pad-backend glue, not a port
    // of a binary function (kernel::iosPadGetXZInputLwithThreshold is the 0x40005A68 port).
    static float applyThreshold(float value, float threshold = PAD_DEADZONE) {
        float absVal = std::fabs(value);
        if (absVal < threshold) {
            return 0.0f;
        }
        float sign = (value >= 0.0f) ? 1.0f : -1.0f;
        return sign * (absVal - threshold) * (1.0f / (1.0f - threshold));
    }

    // Process one frame of pad input
    // This is the core of iosPadGetXZInputL (0x400177D0)
    void update(int padId, uint16_t rawButtons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry) {
        if (padId < 0 || padId >= PAD_MAX_PADS)
            return;
        PadWork& w = work_[padId];
        raw_[padId] = rawButtons;
        rawStick_[padId][0] = rx;
        rawStick_[padId][1] = ry;
        rawStick_[padId][2] = lx;
        rawStick_[padId][3] = ly;
        fed_[padId] = true;

        // Button processing (from assembly: XOR for edge detection, AND for pressed/released)
        uint32_t newButtons = static_cast<uint32_t>(~rawButtons) & 0xFFFF;  // invert: 0=pressed -> 1=pressed
        w.buttonsPrev = w.buttons;
        uint32_t changed = newButtons ^ w.buttonsPrev;
        w.buttonsPressed = changed & newButtons;
        w.buttonsReleased = changed & ~newButtons;
        w.buttons = newButtons;

        // Store raw stick bytes
        w.stickLX = lx;
        w.stickLY = ly;
        w.stickRX = rx;
        w.stickRY = ry;

        // Convert to float (-1..+1)
        w.stickLXf = stickByteToFloat(lx);
        w.stickLYf = stickByteToFloat(ly);
        w.stickRXf = stickByteToFloat(rx);
        w.stickRYf = stickByteToFloat(ry);

        // Apply deadzone threshold (iosPadGetXZInputLwithThreshold)
        w.stickLXt = applyThreshold(w.stickLXf);
        w.stickLYt = applyThreshold(w.stickLYf);
        w.stickRXt = applyThreshold(w.stickRXf);
        w.stickRYt = applyThreshold(w.stickRYf);
    }

    // Button state queries
    bool isDown(int padId, uint16_t btn) const { return (work_[padId].buttons & btn) != 0; }
    bool isPressed(int padId, uint16_t btn) const { return (work_[padId].buttonsPressed & btn) != 0; }
    bool isReleased(int padId, uint16_t btn) const { return (work_[padId].buttonsReleased & btn) != 0; }

    // Processed stick values (after deadzone)
    float getLeftX(int padId) const { return work_[padId].stickLXt; }
    float getLeftY(int padId) const { return work_[padId].stickLYt; }
    float getRightX(int padId) const { return work_[padId].stickRXt; }
    float getRightY(int padId) const { return work_[padId].stickRYt; }

    // Raw stick values (before deadzone)
    float getLeftXRaw(int padId) const { return work_[padId].stickLXf; }
    float getLeftYRaw(int padId) const { return work_[padId].stickLYf; }

    const PadWork& getWork(int padId) const { return work_[padId]; }

    // The last raw input update() was given, for the pad driver's host equivalent
    // (pad_backend.h): buttons inverted (0 = pressed), sticks in packet order RX, RY, LX, LY.
    bool fed(int padId) const { return fed_[padId]; }
    // A port whose controller went away reads disconnected again (coop's port 1).
    void unfeed(int padId) { fed_[padId] = false; }
    uint16_t rawButtons(int padId) const { return raw_[padId]; }
    const uint8_t* rawSticks(int padId) const { return rawStick_[padId]; }

    // Poll SDL2 gamepad and feed into PadSystem for padId.
    // SDL2 → PS2 button mapping (PS2 raw format: 0=pressed, inverted in update()).
    // keyboardMouse: the keyboard and mouse feed this port too (port 0; coop's port 1 is pad-only).
    void pollSDL2(int padId, SDL_GameController* ctrl, bool keyboardMouse = true) {
        uint16_t raw = 0xFFFF;
        uint8_t lx = 128, ly = 128, rx = 128, ry = 128;

        if (keyboardMouse)
            pollKeyboardMouse(raw, lx, ly, rx, ry, padId);

        // ---- gamepad source (OR'd over the keyboard when attached) ----
        uint16_t padRaw = 0xFFFF;                    // the gamepad's buttons alone: a key can hold the same one
        uint8_t padStick[4] = {128, 128, 128, 128};  // the gamepad's own sticks (menu_mouse_cursor)
        if (ctrl && SDL_GameControllerGetAttached(ctrl)) {
            auto btn = [&](SDL_GameControllerButton sdlBtn, uint16_t ps2bit) {
                if (padclaim::button(ctrl, sdlBtn))
                    padRaw &= ~ps2bit;
            };
            btn(SDL_CONTROLLER_BUTTON_A, PadButton::CROSS);
            btn(SDL_CONTROLLER_BUTTON_B, PadButton::CIRCLE);
            btn(SDL_CONTROLLER_BUTTON_X, PadButton::SQUARE);
            btn(SDL_CONTROLLER_BUTTON_Y, PadButton::TRIANGLE);
            btn(SDL_CONTROLLER_BUTTON_BACK, PadButton::SELECT);
            btn(SDL_CONTROLLER_BUTTON_START, PadButton::START);
            btn(SDL_CONTROLLER_BUTTON_LEFTSTICK, PadButton::L3);
            btn(SDL_CONTROLLER_BUTTON_RIGHTSTICK, PadButton::R3);
            btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PadButton::L1);
            btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PadButton::R1);
            btn(SDL_CONTROLLER_BUTTON_DPAD_UP, PadButton::UP);
            btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN, PadButton::DOWN);
            btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT, PadButton::LEFT);
            btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PadButton::RIGHT);
            // L2/R2 are analog triggers in SDL2 (0..32767); threshold at 25%
            if (padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8192)
                padRaw &= ~PadButton::L2;
            if (padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8192)
                padRaw &= ~PadButton::R2;

            // SDL2 axis: -32768..32767 → PS2 byte: 0..255 (center=128).  Only override the
            // keyboard-derived stick when the analog stick is actually deflected (so WASD still
            // works when a controller is attached but the stick is centered).
            auto axisToPS2 = [](int16_t v) -> uint8_t {
                return static_cast<uint8_t>((static_cast<int>(v) + 32768) >> 8);
            };
            uint8_t glx = axisToPS2(padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_LEFTX));
            uint8_t gly = axisToPS2(padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_LEFTY));
            uint8_t grx = axisToPS2(padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_RIGHTX));
            uint8_t gry = axisToPS2(padclaim::axis(ctrl, SDL_CONTROLLER_AXIS_RIGHTY));
            if (glx < 112 || glx > 144)
                lx = glx;
            if (gly < 112 || gly > 144)
                ly = gly;
            if (grx < 112 || grx > 144)
                rx = grx;
            if (gry < 112 || gry > 144)
                ry = gry;
            padStick[0] = glx;
            padStick[1] = gly;
            padStick[2] = grx;
            padStick[3] = gry;
        }
        if (padId == 0) {  // the on-screen touch pad, as a gamepad
            touchpad::Feed& touch = touchpad::feed();
            ++touch.polls;
            if (touch.active) {
                padRaw &= static_cast<uint16_t>(~touch.bits);
                uint8_t* const out[4] = {&lx, &ly, &rx, &ry};
                for (int i = 0; i < 4; ++i)
                    if (touch.sticks[i] != 128)
                        *out[i] = padStick[i] = touch.sticks[i];
            }
        }
        raw &= padRaw;
        const uint16_t ctrlDown = static_cast<uint16_t>(~padRaw);
        const bool stickPast = sticksPastDeadzone(padStick);
        if (ctrlDown != 0 || stickPast)
            padUsed_ = true;
        // A stick newly pushed past the deadzone switches the shown device as a button does (#8).
        if ((ctrlDown & ~ctrlPrev_[padId]) || (stickPast && !stickPrev_[padId])) {
            bindings::lastDeviceCell() = bindings::kDevicePad;
            bindings::lastPadInstanceCell() = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(ctrl));
        }
        ctrlPrev_[padId] = ctrlDown;
        stickPrev_[padId] = stickPast;

        update(padId, raw, lx, ly, rx, ry);
    }

    // Host mouse: pollSDL2 reads it only while the window holds it captured (main.cpp decides).
    void setMouseCaptured(bool on) {
        if (on && !mouseCaptured_)
            SDL_GetRelativeMouseState(nullptr, nullptr);  // drop the motion made while uncaptured
        mouseCaptured_ = on;
    }
    void noteWheel(int notches) { wheelQueue_ = std::clamp(wheelQueue_ + notches, -3, 3); }

    // A button down or a stick past PAD_DEADZONE since the last call, from the keyboard, a gamepad or
    // the pad script (the captured mouse's camera stick, buttons and wheel do not count).
    static bool sticksPastDeadzone(const uint8_t* s) {
        for (int i = 0; i < 4; ++i)
            if (std::fabs(stickByteToFloat(s[i])) >= PAD_DEADZONE)
                return true;
        return false;
    }
    void notePadUsed() const { padUsed_ = true; }
    // The pad buttons Backspace and R press (manager::menuBackButtonApply: the menus' back button and the
    // other face button while a menu reads the pad, else 0).
    void setMenuKeyButtons(uint16_t back, uint16_t other) {
        menuBackspaceButton_ = back;
        menuRButton_ = other;
    }
    bool takePadUsed() {
        const bool u = padUsed_;
        padUsed_ = false;
        return u;
    }

private:
    // Fixed keys (bindings::isReservedInput refuses them). The menu-back key belongs here.
    static void menuKeys(const Uint8* ks, uint16_t& raw) {
        auto key = [&](SDL_Scancode sc, uint16_t ps2bit) {
            if (ks[sc])
                raw &= ~ps2bit;
        };
        key(SDL_SCANCODE_ESCAPE, PadButton::START);
#if defined(__ANDROID__) && AOM_ANDROID_APK
        if (padclaim::androidBack(::kernel::platform::androidBackHeld(ks)))  // the back button is Start, as Esc
            raw &= ~PadButton::START;
#endif
        key(SDL_SCANCODE_TAB, PadButton::SELECT);
        key(SDL_SCANCODE_RETURN, PadButton::CROSS);
        key(SDL_SCANCODE_KP_ENTER, PadButton::CROSS);
        key(SDL_SCANCODE_UP, PadButton::UP);
        key(SDL_SCANCODE_DOWN, PadButton::DOWN);
        key(SDL_SCANCODE_LEFT, PadButton::LEFT);
        key(SDL_SCANCODE_RIGHT, PadButton::RIGHT);
    }

    // Keyboard and mouse through the action bindings (bindings_backend.h). Mouse buttons, motion and
    // the wheel count only while the window holds the mouse.
    void pollKeyboardMouse(uint16_t& raw, uint8_t& lx, uint8_t& ly, uint8_t& rx, uint8_t& ry, int port) {
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        int mdx = 0, mdy = 0;
        Uint32 mb = 0;
        if (mouseCaptured_) {
            mb = SDL_GetRelativeMouseState(&mdx, &mdy);
        } else {
            const bool finger = touchpad::feed().active && touchpad::feed().ownsMouse;
            mb = ::kernel::platform::hostMenuMouseHeldBack() || finger ? 0 : SDL_GetMouseState(nullptr, nullptr);
            mousePrev_[0] = mousePrev_[1] = 0.0f;
            if (!bindings::capturing())  // the Bindings popup takes a wheel notch with the mouse free
                wheelQueue_ = wheelTick_ = 0;
        }
        const int wheel = wheelPulse();

        bool anyDown = mb != 0 || wheel != 0;
        bool pressed = (mb & ~mousePrevButtons_) != 0 || wheelStarted_;
        uint32_t firstPress = bindings::kNone;
        for (int b = 1; b <= 8 && firstPress == bindings::kNone; ++b)
            if ((mb & ~mousePrevButtons_) & SDL_BUTTON(b))
                firstPress = bindings::kMouse + static_cast<uint32_t>(b);
        if (firstPress == bindings::kNone && wheelStarted_)
            firstPress = wheel > 0 ? bindings::kWheelUp : bindings::kWheelDown;
        if (ks) {
            for (int sc = 1; sc < SDL_NUM_SCANCODES; ++sc) {
                if (!ks[sc])
                    continue;
                anyDown = true;
                if (!keyPrev_[sc]) {
                    pressed = true;
                    if (firstPress == bindings::kNone)
                        firstPress = static_cast<uint32_t>(sc);
                }
            }
            std::memcpy(keyPrev_, ks, sizeof(keyPrev_));
        }
        mousePrevButtons_ = mb;
        // Android's back gesture arrives as a key; with the on-screen pad in use it is not a keyboard.
        // Nor is a key that comes while the pad is held: Steam's desktop layout types Enter, Esc and the arrows for a
        // Steam Deck's A, B and D-pad or stick, beside the pad itself.
        const bool arrow = firstPress >= SDL_SCANCODE_RIGHT && firstPress <= SDL_SCANCODE_UP;
        const bool padsOwn = ctrlPrev_[port] != 0 || (arrow && stickPrev_[port]);
        if (pressed && !padsOwn && !(touchpad::feed().active && firstPress == SDL_SCANCODE_AC_BACK))
            bindings::lastDeviceCell() = bindings::kDeviceKeyboardMouse;

        bindings::Capture& cap = bindings::capture();
        if (cap.active) {
            if (cap.result == bindings::kNone && firstPress != bindings::kNone)
                cap.result = firstPress;
            return;
        }
        if (cap.holdUntilRelease) {
            if (anyDown)
                return;
            cap.holdUntilRelease = false;
        }
        if (!ks)
            return;

        menuKeys(ks, raw);
        if (menuBackspaceButton_ != 0 && ks[SDL_SCANCODE_BACKSPACE])
            raw &= static_cast<uint16_t>(~menuBackspaceButton_);
        if (menuRButton_ != 0 && ks[SDL_SCANCODE_R])
            raw &= static_cast<uint16_t>(~menuRButton_);
        {
            // menu_mouse_cursor: a fixed key or a key bound to an action, never a mouse binding.
            uint16_t keyRaw = 0xFFFF;
            menuKeys(ks, keyRaw);
            bool keyUsed = keyRaw != 0xFFFF || (menuBackspaceButton_ != 0 && ks[SDL_SCANCODE_BACKSPACE]) ||
                           (menuRButton_ != 0 && ks[SDL_SCANCODE_R]);
            auto keyHeld = [&](int action) {
                const uint32_t c = bindings::keyBinding(action);
                return c > 0 && c < SDL_NUM_SCANCODES && ks[c] != 0;
            };
            for (int a = 0; a < bindings::kPadActionCount && !keyUsed; ++a)
                keyUsed = keyHeld(a);
            for (int a :
                 {bindings::kL3, bindings::kR3, bindings::kLeft, bindings::kRight, bindings::kForward, bindings::kBack,
                  bindings::kCameraLeft, bindings::kCameraRight, bindings::kCameraUp, bindings::kCameraDown})
                keyUsed = keyUsed || keyHeld(a);
            if (keyUsed)
                padUsed_ = true;
        }
        auto held = [&](int action) {
            const uint32_t c = bindings::keyBinding(action);
            if (c > 0 && c < SDL_NUM_SCANCODES)
                return ks[c] != 0;
            if (c > bindings::kMouse && c <= bindings::kMouse + 8)
                return mouseCaptured_ && (mb & SDL_BUTTON(c - bindings::kMouse)) != 0;
            if (c == bindings::kWheelUp)
                return wheel > 0;
            if (c == bindings::kWheelDown)
                return wheel < 0;
            return false;
        };
        for (int a = 0; a < bindings::kPadActionCount; ++a)
            if (held(a))
                raw &= ~bindings::padButtonForAction(a, port);
        if (held(bindings::kL3))
            raw &= ~PadButton::L3;
        if (held(bindings::kR3))
            raw &= ~PadButton::R3;

        // Movement keys hold the left stick at full tilt, Walk at a walking tilt.
        const uint8_t lo = held(bindings::kWalk) ? 51 : 0, hi = held(bindings::kWalk) ? 205 : 255;
        if (held(bindings::kLeft))
            lx = lo;
        else if (held(bindings::kRight))
            lx = hi;
        if (held(bindings::kForward))
            ly = lo;
        else if (held(bindings::kBack))
            ly = hi;

        if (mouseCaptured_) {
            bindings::MouseLookBank& look = bindings::mouseLookBank(port);
            if (bindings::mouseLook(port) && !look.toStick) {
                if (++look.polls > bindings::MouseLookBank::kStalePolls)
                    look.x = look.y = 0.0f;
                look.x += static_cast<float>(mdx);
                look.y += static_cast<float>(mdy);
                mousePrev_[0] = mousePrev_[1] = 0.0f;
            } else {
                rx = mouseAxis(mdx, mousePrev_[0], port);
                ry = mouseAxis(mdy, mousePrev_[1], port);
            }
        }
        const uint8_t camLo = cameraKeyByte(-1.0f, port), camHi = cameraKeyByte(1.0f, port);
        if (held(bindings::kCameraLeft))
            rx = camLo;
        else if (held(bindings::kCameraRight))
            rx = camHi;
        if (held(bindings::kCameraUp))
            ry = camLo;
        else if (held(bindings::kCameraDown))
            ry = camHi;
    }

    // The right-stick byte for a camera turn of `m` (-1..1; 0 none). The free camera turns only once the stick, past
    // the 0.4 deadzone and rescaled (iosPadGetXZInputR), reaches its parameter's input border (0.8 on the plain and at
    // Valus) and turns faster from there to the rim, so |m| spans that band: any motion turns the camera.
    static uint8_t cameraStickByte(float m) {
        constexpr float kFreeCameraBorder = 0.8f;
        if (m == 0.0f)
            return 128;
        const float in = kFreeCameraBorder + 0.02f + (1.0f - kFreeCameraBorder - 0.02f) * std::min(std::fabs(m), 1.0f);
        const float d = std::copysign(PAD_DEADZONE + (1.0f - PAD_DEADZONE) * in, m);
        return static_cast<uint8_t>(std::clamp(128.0f + d * 128.0f, 0.0f, 255.0f));
    }

    // A camera key turns the camera at a fixed speed, scaled by mouse_sensitivity.
    static uint8_t cameraKeyByte(float dir, int port) {
        return cameraStickByte(std::copysign(std::clamp(0.6f * bindings::mouseSensitivity(port), 0.0f, 1.0f), dir));
    }

    // One frame's mouse counts as a right-stick byte, averaged with the frame before so uneven mouse
    // polling does not judder the camera. Any motion lands past the 0.4 deadzone.
    static uint8_t mouseAxis(int counts, float& prev, int port) {
        const float v = std::clamp(static_cast<float>(counts) * bindings::mouseSensitivity(port) / 12.0f, -1.0f, 1.0f);
        const float m = 0.5f * (v + prev);
        prev = v;
        if (std::fabs(m) < 0.02f)
            return 128;
        const float d = std::copysign(PAD_DEADZONE + 0.02f + (1.0f - PAD_DEADZONE - 0.02f) * std::fabs(m), m);
        return static_cast<uint8_t>(std::clamp(128.0f + d * 128.0f, 0.0f, 255.0f));
    }

    // The wheel notch being played out: +1 up, -1 down, 0 none. A notch holds its binding 4 frames, then
    // releases it 2 so the next notch is a fresh press; wheelStarted_ marks a notch's first frame.
    int wheelPulse() {
        wheelStarted_ = false;
        if (wheelTick_ == 0 && wheelQueue_ != 0) {
            wheelUp_ = wheelQueue_ > 0;
            wheelQueue_ += wheelUp_ ? -1 : 1;
            wheelTick_ = 6;
            wheelStarted_ = true;
        }
        if (wheelTick_ == 0)
            return 0;
        if (wheelTick_-- <= 2)
            return 0;
        return wheelUp_ ? 1 : -1;
    }

    bool mouseCaptured_ = false;
    mutable bool padUsed_ = false;  // pad_backend sees the PadSystem const
    uint16_t menuBackspaceButton_ = 0, menuRButton_ = 0;
    float mousePrev_[2] = {};
    int wheelQueue_ = 0;
    int wheelTick_ = 0;
    bool wheelUp_ = true;
    bool wheelStarted_ = false;
    Uint32 mousePrevButtons_ = 0;
    Uint8 keyPrev_[SDL_NUM_SCANCODES] = {};
    uint16_t ctrlPrev_[PAD_MAX_PADS] = {};
    bool stickPrev_[PAD_MAX_PADS] = {};
    PadWork work_[PAD_MAX_PADS];
    uint16_t raw_[PAD_MAX_PADS] = {0xFFFF, 0xFFFF};
    uint8_t rawStick_[PAD_MAX_PADS][4] = {};
    bool fed_[PAD_MAX_PADS] = {};
};

inline PadSystem& getPadSystem() {
    static PadSystem instance;
    return instance;
}

}  // namespace kernel

#include "pad_backend.h"
