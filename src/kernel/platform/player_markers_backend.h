#pragma once
// Co-op player markers (PC upgrade, setting player_markers): the player list a source fills each frame and the
// renderer draws from (link/bridges/player_markers.h). The renderer never reads a player object, so an online
// source can replace the local one.
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "settings_backend.h"

namespace kernel {
namespace platform {
namespace markers {

inline constexpr int kMaxMarkers = 4;

// One ink per player id: P1 and P2 are the grip ring and controller light colours (coop_devices_backend.h kLed).
inline constexpr std::uint8_t kMarkerInk[kMaxMarkers][3] = {
    {0xB9, 0x93, 0xA3}, {0x5A, 0xB4, 0xA8}, {0xD9, 0xB2, 0x6A}, {0x8C, 0x9A, 0xD8}};

inline std::uint32_t inkOf(int id) {
    const std::uint8_t* const c = kMarkerInk[(id % kMaxMarkers + kMaxMarkers) % kMaxMarkers];
    return static_cast<std::uint32_t>(c[0]) << 16 | static_cast<std::uint32_t>(c[1]) << 8 | c[2];
}

enum class State : std::uint8_t { Alive, Downed, Hidden };

struct Entry {
    int id = 0;
    float pos[3] = {};   // the player's position (distances are measured between these)
    float head[3] = {};  // the top of the head: the point the head arrow stands on
    std::uint32_t rgb = 0;
    std::string label;  // empty: none drawn
    State state = State::Hidden;
};

struct List {
    std::vector<Entry> entries;
    std::uint32_t frame = ~0u;  // the frame it was filled for
};

inline List& list() {
    static List s;
    return s;
}

// Fills the list for this frame; nullptr: the local co-op source.
using SourceFn = void (*)(List&);
inline SourceFn& source() {
    static SourceFn s = nullptr;
    return s;
}

// player_markers (empty: on), re-read after each SettingsBackend::save().
inline bool enabled() {
    static std::uint32_t seen = ~0u;
    static bool on = true;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_PLAYER_MARKERS");
        on = !(v && *v && std::strcmp(v, "0") == 0);
    }
    return on;
}

}  // namespace markers
}  // namespace platform
}  // namespace kernel
