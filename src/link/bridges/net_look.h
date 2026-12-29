#pragma once
// Online co-op (setting online; no PS2 equivalent): what this machine's player looks like. The choice is one
// (net::OnlineLook), made in the Online co-op window or in the pause menu, and each follows the other.
#include <cstdint>

#include "../../kernel/platform/horse_colour_backend.h"
#include "net_wear.h"

namespace gamecore {
namespace net_look {

// net::PlayerState::wear of a look. The Mask of the Titans needs its setting, as in the item list.
inline std::uint8_t wearOf(const net::OnlineLook& look) {
    std::uint8_t wear = 0;
    if (look.mask != 0 && aom_netWearFree(look.mask))
        wear |= static_cast<std::uint8_t>(1u << (look.mask - 1));
    if (look.cloak != 0)
        wear |= static_cast<std::uint8_t>(1u << (look.cloak + 3));
    return wear;
}

inline net::OnlineLook lookOf(std::uint8_t wear, std::uint8_t horseColour) {
    net::OnlineLook look;
    look.character = net_wear::characterNow();
    for (std::uint8_t i = 0; i < 4; ++i)
        if (((wear >> i) & 1u) != 0)
            look.mask = static_cast<std::uint8_t>(i + 1);
    for (std::uint8_t i = 4; i < 7; ++i)
        if (((wear >> i) & 1u) != 0)
            look.cloak = static_cast<std::uint8_t>(i - 3);
    look.horseColour = horseColour;
    return look;
}

// By co-op slot, as of this tick.
struct HorseColours {
    std::uint8_t of[::kernel::platform::coop::kMaxPlayers] = {};
    bool any = false;
};
inline HorseColours& horseColours() {
    static HorseColours s;
    return s;
}
inline void noteHorseColours() {
    HorseColours c;
    c.of[0] = net::onlineLook().horseColour;
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        if (net::PlayerState st; net::onlineNewestState(net_puppet::netSlotOf(slot), st))
            c.of[slot] = st.horseColour;
    for (const std::uint8_t colour : c.of)
        c.any = c.any || colour != 0;
    horseColours() = c;
}

inline bool playSteady() {
    return ::gameflowState() == kGameflowPlay && opflowSelector() != 0 && coopDown::played() &&
           ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kPlayerGroup) != 0 &&
           stageReloadRequest() == -1 && SeamlessStageLoadComplete() != 0 &&
           (::gstatTimeAttackMode() == 0 || aom_netRush());
}

// Mono is built at the game's first start: whether she is there, asked once a second.
inline bool characterThere(std::uint8_t c) {
    const std::vector<std::string> there = coopCharacterChoices();
    return c == 0 || std::find(there.begin(), there.end(), net_wear::kCharacters[c]) != there.end();
}

}  // namespace net_look

inline bool aom_netRestartHere();  // net_world.h

// checkpointRestartSequence, once the world is unloaded and before the player is made again: this machine's player
// becomes the character chosen online.
// Name invented: not in the binary
inline void aom_netCharacterReload() {
    const std::uint8_t c = net::onlineLook().character;
    if (!net_puppet::on() || ::gstatTimeAttackMode() != 0 || c == net_wear::characterNow() ||
        !net_look::characterThere(c))
        return;
    aom_coopBeforePlayerRestart();
    ::gamecore::scrRun();
    net_wear::letAllGo();
    gStatUnloadPlayerChara();
    titleChar::switchInForce(net_wear::kCharacters[c]);
    if (const std::vector<std::uint32_t> look = ::kernel::riderLookApply(); !look.empty())
        titleChar::refreshHeaderCopy(look);
    gStatLoadPlayerChara(45);
    titleChar::state().playerFor = titleChar::current();
    SDL_Log("[net-look] plays as %s now", titleChar::current().c_str());
}

// aom_netFrame, once a tick.
// Name invented: not in the binary
inline void aom_netLookFrame() {
    namespace nl = net_look;
    nl::noteHorseColours();
    net::onlineSetMonoReady(nl::characterThere(1));
    const net::OnlineLook look = net::onlineLook();
    // At the title the host chooses with New Game, whose list starts on this; a load plays as its save was made.
    const std::uint8_t me = net::onlineSessionSlot();
    if (opflowSelector() == 0 && (me == 0 || me >= net::kMaxPlayers) && net::onlineCharacterChosen()) {
        net::onlineCharacterTaken();
        ::kernel::platform::SettingsBackend::get().save("player_character", net_wear::kCharacters[look.character]);
    }
    if (!nl::playSteady() || net_wear::changing())
        return;
    if (net::onlineCharacterChosen()) {
        if (look.character == net_wear::characterNow() || !nl::characterThere(look.character))
            net::onlineCharacterTaken();
        else if (aom_netRestartHere())
            return;
    }
    const std::uint8_t worn = net_puppet::ownWear();
    if (net::onlineLookChosen() && nl::wearOf(look) != worn) {
        net_wear::putOn(nl::wearOf(look));
        return;
    }
    net::OnlineLook now = nl::lookOf(worn, look.horseColour);
    if (net::onlineCharacterChosen())
        now.character = look.character;
    net::onlineNoteLook(now);
}

}  // namespace gamecore

// The draw of a horse (manager/asset/horse_coat_backend.h): whether any player's has a colour, and the colour of the
// one whose object draws; a horse that is no other player's, as in a scene, is this machine's player's.
// Name invented: not in the binary
inline bool aom_horseColourAny() {
    return ::gamecore::net_look::horseColours().any;
}
// Name invented: not in the binary
inline int aom_horseColourOf(std::uint32_t layoutObj) {
    namespace C = ::gamecore::coop_detail;
    const auto& colours = ::gamecore::net_look::horseColours();
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        for (const std::int32_t obj : C::pair(slot).objects)
            if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj))))) == layoutObj)
                return colours.of[slot];
    return colours.of[0];
}
