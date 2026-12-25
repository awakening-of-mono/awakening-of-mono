#pragma once
// controller_light (PC upgrade; the DualShock 2 has no light): each port's controller light bar shows its
// player's grip in that player's grip-circle colour, pulsing below half grip at the HUD ring's rate (at most
// 3 Hz), and its player-number lights show the port, also with the light off.
#include <SDL.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "../platform/settings_backend.h"

namespace kernel {
namespace controller_light {

inline constexpr int kPorts = 2;
inline constexpr std::uint32_t kMinWriteMs = 33;  // at most ~30 LED reports a second
inline constexpr std::uint32_t kNone = 0xFFFFFFFFu;

// controller_light (port 1) and p2_controller_light (port 2): brightness in percent, 0..100 (0: the light
// bar shows the player number's own colour). Re-read after each save.
inline int percent(int p) {
    static int pct[kPorts] = {100, 100};
    static std::uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        static constexpr const char* kEnv[kPorts] = {"AOM_CONTROLLER_LIGHT", "AOM_P2_CONTROLLER_LIGHT"};
        for (int i = 0; i < kPorts; ++i) {
            const char* v = ::kernel::platform::setting(kEnv[i]);
            const int x = (v && *v) ? std::atoi(v) : 100;
            pct[i] = x < 0 ? 0 : x > 100 ? 100 : x;
        }
    }
    return pct[p];
}

// SDL 2.30.10's SetLedsForPlayerIndex (SDL_hidapi_ps4.c / SDL_hidapi_ps5.c): the colour a pad shows for its
// player index until something sets its LED.
inline void sdlPlayerColour(int index, std::uint8_t rgb[3]) {
    static constexpr std::uint8_t kColours[7][3] = {{0x00, 0x00, 0x40}, {0x40, 0x00, 0x00}, {0x00, 0x40, 0x00},
                                                    {0x20, 0x00, 0x20}, {0x20, 0x10, 0x00}, {0x00, 0x10, 0x10},
                                                    {0x10, 0x10, 0x10}};
    const int i = index >= 0 ? index % 7 : 0;
    rgb[0] = kColours[i][0];
    rgb[1] = kColours[i][1];
    rgb[2] = kColours[i][2];
}

// The pad's own light back: SDL keeps a SetLED colour across SetPlayerIndex, so the index's default colour
// is written as well. Returns SetLED's result, -1 without an LED.
inline int restoreDefault(SDL_GameController* c, int playerIndex) {
    SDL_GameControllerSetPlayerIndex(c, playerIndex);
    if (SDL_GameControllerHasLED(c) != SDL_TRUE)
        return -1;
    std::uint8_t d[3];
    sdlPlayerColour(playerIndex, d);
    return SDL_GameControllerSetLED(c, d[0], d[1], d[2]);
}

struct Port {
    bool held = false;             // the port's controller shows its player number
    SDL_JoystickID instance = -1;  // that controller; -1: none open (the colour is only logged)
    int indexWas = -1;
    bool lit = false;           // the light bar shows the player's colour
    std::uint32_t rgb = kNone;  // last colour written
    std::uint32_t writeMs = 0, tickMs = 0;
    double phase = 0.0;
    int band = -1, bandPct = -1;
    unsigned writes = 0;
};

inline Port& port(int p) {
    static Port s[kPorts];
    return s[p];
}

inline void release(int p, const char* why) {
    Port& s = port(p);
    if (!s.held)
        return;
    if (SDL_GameController* c = s.instance != -1 ? SDL_GameControllerFromInstanceID(s.instance) : nullptr) {
        const int r = restoreDefault(c, s.indexWas);
        SDL_Log("[ctrl-light] P%d restore (%s): player index %d result=%d after %u writes", p + 1, why, s.indexWas, r,
                s.writes);
    } else {
        SDL_Log("[ctrl-light] P%d release (%s): no controller open, after %u writes (logged only)", p + 1, why,
                s.writes);
    }
    s = Port{};
}

// Once a frame for each port: `c` is the port's controller (null: none), `inPlay` whether its player is in
// play with a grip, `ratio` the grip over its maximum, `colour` the player's grip-circle centre. Without a grip
// the colour shows steady.
inline void update(int p, SDL_GameController* c, bool inPlay, float ratio, const std::uint8_t colour[3],
                   std::uint32_t nowMs) {
    Port& s = port(p);
    const SDL_JoystickID id = c ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) : -1;
    if (s.held && id != s.instance)
        release(p, "controller changed");
    if (!s.held) {
        if (c == nullptr && !inPlay)
            return;
        s.held = true;
        s.instance = id;
        s.tickMs = nowMs;
        s.phase = 1.5707963267948966;  // a pulse starts from full brightness
        if (c != nullptr) {
            s.indexWas = SDL_GameControllerGetPlayerIndex(c);
            SDL_GameControllerSetPlayerIndex(c, p);
        }
        SDL_Log("[ctrl-light] P%d start: %s, player index %d -> %d, LED %d", p + 1,
                c ? SDL_GameControllerName(c) : "no controller open", s.indexWas, p,
                c ? (SDL_GameControllerHasLED(c) == SDL_TRUE ? 1 : 0) : -1);
    }
    const int pct = percent(p);
    if (pct == 0) {
        if (s.lit) {
            std::uint8_t d[3];
            sdlPlayerColour(p, d);
            const int res = (c != nullptr && SDL_GameControllerHasLED(c) == SDL_TRUE)
                                ? SDL_GameControllerSetLED(c, d[0], d[1], d[2])
                                : -1;
            SDL_Log("[ctrl-light] P%d off: player index %d's own colour rgb=%02X%02X%02X result=%d%s", p + 1, p, d[0],
                    d[1], d[2], res, c ? "" : " (logged only)");
            s.lit = false;
            s.rgb = kNone;
            s.band = -1;
        }
        return;
    }
    s.lit = true;
    const float dt = std::fmin(static_cast<float>(nowMs - s.tickMs) / 1000.0f, 0.1f);
    s.tickMs = nowMs;
    // The HUD ring's pulse below half grip (debugDrawVisualizationGS), at most 3 Hz; the depth grows from
    // nothing at half grip to 75% at empty, so the light never steps.
    const float r = ratio < 0.0f ? 0.0f : ratio > 1.0f ? 1.0f : ratio;
    const float low = inPlay ? (0.5f - r) + (0.5f - r) : 0.0f;
    float bright = 1.0f;
    if (low > 0.0f) {
        const float rate = std::fmin(3.1415925f * 30.0f / ((1.0f - low) * 10.0f + low * 3.0f), 6.283185f * 3.0f);
        s.phase = std::fmod(s.phase + dt * rate, 6.283185307179586);
        const float depth = 0.75f * std::sqrt(low);
        bright = 1.0f - depth * (1.0f - (static_cast<float>(std::sin(s.phase)) + 1.0f) * 0.5f);
    } else {
        s.phase = 1.5707963267948966;
    }
    const float scale = bright * static_cast<float>(pct) / 100.0f;
    std::uint8_t out[3];
    for (int i = 0; i < 3; ++i)
        out[i] = static_cast<std::uint8_t>(std::lround(colour[i] * scale));
    const std::uint32_t rgb = (std::uint32_t{out[0]} << 16) | (std::uint32_t{out[1]} << 8) | out[2];
    if (rgb == s.rgb || (s.rgb != kNone && nowMs - s.writeMs < kMinWriteMs))
        return;
    const int res = (c != nullptr && SDL_GameControllerHasLED(c) == SDL_TRUE)
                        ? SDL_GameControllerSetLED(c, out[0], out[1], out[2])
                        : -1;
    s.rgb = rgb;
    s.writeMs = nowMs;
    ++s.writes;
    const int band = !inPlay ? 11 : low > 0.0f ? static_cast<int>(r * 20.0f) : 10;  // 5% steps below half grip
    if (band != s.band || pct != s.bandPct) {
        s.band = band;
        s.bandPct = pct;
        SDL_Log("[ctrl-light] P%d grip %d%% %s rgb=%06X brightness %d%% result=%d writes=%u%s", p + 1,
                inPlay ? static_cast<int>(r * 100.0f + 0.5f) : -1,
                !inPlay      ? "steady (no grip)"
                : low > 0.0f ? "pulse"
                             : "steady",
                static_cast<unsigned>(rgb), pct, res, s.writes, c ? "" : " (logged only)");
    }
}

inline void releaseAll(const char* why) {
    for (int p = 0; p < kPorts; ++p)
        release(p, why);
}

}  // namespace controller_light
}  // namespace kernel
