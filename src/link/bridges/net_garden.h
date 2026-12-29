#pragma once
// Online co-op (setting online; no PS2 equivalent): once the tenth colossus has fallen, the garden's fruit is worth
// something. When every player in the host's game has eaten one, all get the glider (the parachute cloth). The garden's
// fruit is the only food that lowers the most a player can have, and that is how it is told. The host counts.
#include <bit>
#include <cstdint>

#include "net_world.h"

namespace gamecore {

inline void omakeGetAndSelectSet(int flag_index);  // omake/omake_menu.h

namespace net_garden {

namespace net = ::kernel::net;
using ::kernel::ps2mem::ps2ptr;

inline constexpr int kGlider = 24;  // its omake flag
inline constexpr int kTenth = 9;    // the tenth colossus's row

// Host: who has eaten, by network slot.
inline std::uint8_t& ate() {
    static std::uint8_t s = 0;
    return s;
}

inline bool tenthFell() {
    const std::uint32_t sheet = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    return sheet != 0 && sheet != static_cast<std::uint32_t>(DldSysUndefSymbol) &&
           bossStatChkDeadBoss(ps2ptr<BossStatus>(ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs +
                                                  static_cast<std::uint32_t>(kTenth * sizeof(BossStatus)))) != 0;
}

// Everybody in the host's game: not who is at the title or in the hub.
inline std::uint8_t players() {
    std::uint8_t in = static_cast<std::uint8_t>(1u << net::onlineLocalSlot());
    for (int slot = 0; slot < net::kMaxPlayers; ++slot)
        if (net::PlayerState st; net::onlineSlotPresent(slot) && net::onlineNewestState(slot, st))
            in |= static_cast<std::uint8_t>(1u << slot);
    return in;
}

// The glider is this machine's player's, and on. In the checkpoint too, or Retry would take it away.
inline void give() {
    omakeGetAndSelectSet(kGlider);
    std::uint8_t* const kept = reinterpret_cast<std::uint8_t*>(&::checkpointSaveImage()->omakeStat);
    for (const std::uint8_t* flags : {omakeGetFlags(), omakeSelectFlags()}) {
        const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(flags) - cell::gamecore::omakeStat + kGlider / 8;
        kept[at] = static_cast<std::uint8_t>(kept[at] | 1u << (kGlider % 8));
    }
    net_world::note("online_glider");
    SDL_Log("[net-garden] every player ate: the glider");
}

inline void count(int eaten, int of) {
    if (of > 1)
        net_world::note("online_garden_count", eaten, of);
    SDL_Log("[net-garden] forbidden fruit: %d of %d players", eaten, of);
}

}  // namespace net_garden

// Player `slot` ate a fruit of the garden.
// Name invented: not in the binary
inline void aom_netForbiddenFruit(int slot) {
    namespace ng = net_garden;
    if (net::onlineLocalSlot() != 0 || slot < 0 || slot >= net::kMaxPlayers ||
        _omakeGetFlagChk(static_cast<std::uint32_t>(ng::kGlider)) != 0 || !ng::tenthFell())
        return;
    // Who eats is in the game, even when its first snapshot is still on its way.
    const std::uint8_t in = static_cast<std::uint8_t>(ng::players() | 1u << slot);
    ng::ate() = static_cast<std::uint8_t>((ng::ate() | 1u << slot) & in);
    net::PickupMsg m;
    m.group = static_cast<std::uint16_t>(std::popcount(ng::ate()));
    m.index = static_cast<std::uint8_t>(std::popcount(in));
    const bool all = m.index > 1 && m.group == m.index;
    m.kind = all ? net::kPickupGlider : net::kPickupGarden;
    net::onlineSendPickup(m);
    if (all) {
        ng::ate() = 0;
        ng::give();
    } else {
        ng::count(m.group, m.index);
    }
}

// What the host says of it.
// Name invented: not in the binary
inline void aom_netGardenNews(const net::PickupMsg& m) {
    if (m.slot != 0 || net::onlineLocalSlot() == 0)
        return;
    if (m.kind == net::kPickupGlider)
        net_garden::give();
    else
        net_garden::count(m.group, m.index);
}

}  // namespace gamecore
