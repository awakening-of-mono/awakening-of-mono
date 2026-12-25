#pragma once
// Split-screen co-op (PC upgrade, setting coop): the Controls cells each player keeps, swapped with the
// player context (coop_context_backend.h), and player 2's Controls settings (the p2_* keys).
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../memory/ps2_memory.h"
#include "coop_context_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {
namespace coop {

inline constexpr std::uint32_t kOptButtons = (cell::gamecore::gcGlobalVar + 0x314u);  // the button context
inline constexpr int kOptButtonWords = 10;
// The boss-interest key, its button latch, the interest key and the zoom key.
inline constexpr std::uint32_t kOptKeys = cell::gamecore::bossInterestKey;
inline constexpr int kOptKeyWords = 4;
inline constexpr std::uint32_t kOptCamera = cell::gamecore::sightOnReverseCntrlLR;
inline constexpr int kOptCameraWords = 6;
enum CameraWord : int { kSightLR, kSightUD, kSightRatio, kFreeLR, kFreeUD, kFreeRatio };

struct OptionCells {
    std::uint32_t buttons[kOptButtonWords] = {};
    std::uint32_t keys[kOptKeyWords] = {};
    std::int32_t camera[kOptCameraWords] = {};
};

inline OptionCells (&optionRecords()) [kMaxPlayers] {
    static OptionCells s[kMaxPlayers];
    return s;
}

inline void captureOptions(OptionCells& r) {
    std::memcpy(r.buttons, ps2mem::ps2ptr<std::uint8_t>(kOptButtons), sizeof(r.buttons));
    std::memcpy(r.keys, ps2mem::ps2ptr<std::uint8_t>(kOptKeys), sizeof(r.keys));
    std::memcpy(r.camera, ps2mem::ps2ptr<std::uint8_t>(kOptCamera), sizeof(r.camera));
}

inline void applyOptions(const OptionCells& r) {
    std::memcpy(ps2mem::ps2ptr<std::uint8_t>(kOptButtons), r.buttons, sizeof(r.buttons));
    std::memcpy(ps2mem::ps2ptr<std::uint8_t>(kOptKeys), r.keys, sizeof(r.keys));
    std::memcpy(ps2mem::ps2ptr<std::uint8_t>(kOptCamera), r.camera, sizeof(r.camera));
}

inline void swapOptions(int from, int to) {
    captureOptions(optionRecords()[from]);
    applyOptions(optionRecords()[to]);
}

// The player whose cells a port's player reads: player 2 before it is registered reads player 1's.
inline int optionsOwner(int player) {
    return (player > 0 && player < kMaxPlayers && state().playerObj[player] != 0) ? player : 0;
}

// The cells holding `player`'s options: the live ones while its context is live, else its record.
inline bool optionsLive(int player) {
    return state().active == optionsOwner(player);
}

inline std::uint32_t buttonWord(int player, int word) {
    const int p = optionsOwner(player);
    if (state().active == p)
        return *ps2mem::ps2ptr<std::uint32_t>(kOptButtons + 4u * static_cast<std::uint32_t>(word));
    return optionRecords()[p].buttons[word];
}

inline std::int32_t cameraWord(int player, int word) {
    const int p = optionsOwner(player);
    if (state().active == p)
        return *ps2mem::ps2ptr<std::int32_t>(kOptCamera + 4u * static_cast<std::uint32_t>(word));
    return optionRecords()[p].camera[word];
}

// Per-player Controls settings: player 1's plain keys and local player 2's p2_* keys. Only the local players
// (kLocalPlayers) read Controls settings; a remote slot's live on its own machine, so no p3_/p4_ keys exist.

// Player 2's camera options: its setting (the option value) and the camera word it sets.
struct P2Camera {
    const char* key;
    int word;
};
inline constexpr P2Camera kP2Camera[] = {{"p2_cam_vertical", kFreeUD},
                                         {"p2_cam_horizontal", kFreeLR},
                                         {"p2_camera_speed", kFreeRatio},
                                         {"p2_aim_vertical", kSightUD},
                                         {"p2_aim_horizontal", kSightLR}};

// A p2_* key's value; nullptr when it is empty (player 1's value applies).
inline const char* p2Setting(const char* key) {
    std::string env = "AOM_";
    for (const char* c = key; *c; ++c)
        env += static_cast<char>(std::toupper(static_cast<unsigned char>(*c)));
    const char* v = setting(env.c_str());
    return (v && *v) ? v : nullptr;
}

// Player 2's camera word: registered, its cells; before, its setting, else player 1's.
inline std::int32_t p2CameraValue(int word) {
    if (state().playerObj[1] == 0)
        for (const P2Camera& c : kP2Camera)
            if (c.word == word)
                if (const char* v = p2Setting(c.key))
                    return std::atoi(v);
    return cameraWord(state().playerObj[1] != 0 ? 1 : 0, word);
}

// Sets player 2's camera word where it lives (its record, or the live cells in its context) and saves it.
inline void setP2CameraValue(int word, std::int32_t v) {
    for (const P2Camera& c : kP2Camera)
        if (c.word == word)
            SettingsBackend::get().save(c.key, std::to_string(v));
    if (state().playerObj[1] == 0)
        return;
    if (state().active == 1)
        *ps2mem::ps2ptr<std::int32_t>(kOptCamera + 4u * static_cast<std::uint32_t>(word)) = v;
    else
        optionRecords()[1].camera[word] = v;
}

// Player 2's camera settings over its record (registration).
inline void overlayP2Camera(OptionCells& r) {
    for (const P2Camera& c : kP2Camera)
        if (const char* v = p2Setting(c.key))
            r.camera[c.word] = std::atoi(v);
}

// The shock list a vibration request joins: the active player's port's (iosPadTickProc's port work is
// iosDefaultPadData + port * 0x78, its list at +0x58).
inline std::int32_t shockPadData(std::int32_t padData) {
    return padData + 0x78 * activePlayer();
}

// The active player's Vibration; `p1` is the option word the request read (player 1's). A remote slot has no
// pad on this machine: off.
inline std::int32_t vibrationOn(std::int32_t p1) {
    if (activePlayer() == 0)
        return p1;
    if (activePlayer() >= kLocalPlayers)
        return 0;
    const char* v = p2Setting("p2_vibration");
    const std::int32_t on = v ? (std::atoi(v) != 0 ? 1 : 0) : p1;
    static int s_logged = 0;
    if (s_logged < 16) {
        ++s_logged;
        std::fprintf(stderr, "[coop-opt] P2 vibration request: %s -> port 1\n", on ? "on" : "off");
    }
    return on;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
