#pragma once
// Split-screen co-op (PC upgrade, setting coop): a player whose HP runs out goes down instead of ending
// the game; the partner revives them by holding the grab button beside them. Game over (the game's own
// gameflow state 1) when every player in play is down, or when a downed player's bleed-out timer runs out.
#include <cstdint>
#include "coop_colossus_backend.h"
#include "coop_context_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {
namespace coop {

// CHOICE (decision 10's tuning): a revive takes 2 s of the grab button held within 2.5 units of the
// downed player (P2 joins 3.5 beside P1), and gives back 30% of the revived player's max HP. Any player up and
// in reach revives; with several, the nearest.
inline constexpr float kReviveHoldSeconds = 2.0f;
inline constexpr float kReviveRadius = 2.5f;
inline constexpr float kReviveHpFraction = 0.3f;

struct DownState {
    bool down = false;
    std::uint32_t obj = 0;  // the player object that went down; another object there ends the state
    float bleed = 0.0f;     // seconds left; 0 with no timer
    float hold = 0.0f;      // seconds the partner has held the grab button beside it
    bool expired = false;   // the bleed-out has asked for the game over
    int nearBy = -1;        // the player up beside it, within revive reach; -1: none
};

struct Down {
    DownState p[kMaxPlayers];
    bool partnerNear[kMaxPlayers] = {};  // player i is beside a downed partner (the HUD's hint), from nearBy
};

inline Down& down() {
    static Down s;
    return s;
}

// The player object of `player` as the faithful code sees it: player 1 the player group's first.
inline std::uint32_t downPlayerObject(int player) {
    return player == 0 ? groupFirst(kPlayerGroup) : playerObject(player);
}

// `player` is down, with the object that went down still in play.
inline bool isDown(int player) {
    if (player < 0 || player >= kMaxPlayers)
        return false;
    const DownState& d = down().p[player];
    return d.down && d.obj != 0 && d.obj == downPlayerObject(player);
}

inline int downPlayerOf(std::uint32_t obj) {
    for (int p = 0; p < kMaxPlayers; ++p)
        if (obj != 0 && downPlayerObject(p) == obj)
            return p;
    return -1;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
