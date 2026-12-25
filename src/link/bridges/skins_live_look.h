// skins (PC upgrade): a rider look picked in the pause menu comes
// into force in play. As soon as the pause is closed (riding and climbing included), a fiber
// puts the look's overlay slots in place and reloads the player's level stages the look changed, as the shrine return
// reloads them for a new level: gStatLoadPlayerAccessories, with the changed slots unloaded first. The player object
// (stage 182) stays, with its place, motion, HP, grip, items and the camera. In co-op a same-character player 2 wears
// the same stages and keeps its player object too. A P2 from the P2 packs (another character) has its own look: its
// parts pack (stage 28) is reloaded for its look and the hunt level, its player object kept.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../gamecore/gamestat/player_accessory_entry_struct.h"
#include "../../gamecore/ui/title_character_backend.h"
#include "../../kernel/io/skins_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/pad/pad_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

inline std::int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h
inline void gStatLoadPlayerAccessories();       // gamestat/gstat_player_chara.h
inline float getPlayerHp();                     // player/player_hp_grip_power.h
inline float getPlayerGrip();                   // player/player_vitals.h
inline std::int32_t aom_coopSecondPlayer();     // link/bridges/coop_second_pair.h
inline std::vector<std::int32_t> aom_coopBeforeLookReload(const std::vector<std::int32_t>& groups,
                                                          std::int32_t stageToGroup);
inline void aom_coopAfterLookReload();
inline void _gameWorkSet(int32_t index, int32_t value);  // gamestat/game_flags.h
inline bool& coopMixedCharacters();                      // link/bridges/coop_character.h
inline std::filesystem::path aom_coopSecondPartsWanted(bool& ready, bool build);
inline std::string aom_coopSecondPartsKey();
inline const std::filesystem::path& aom_coopPartsInForce();
inline void aom_coopSecondLookPrepare();
inline bool aom_coopSecondPartsReload(const std::filesystem::path& pack);

namespace skins_live {

using ::kernel::ps2mem::ps2ptr;

// The player stages are NICO groups (stage - 83).
constexpr std::int32_t kStageToGroup = 83;

struct State {
    bool busy = false;                  // the reload fiber is running
    std::optional<std::string> failed;  // a look that could not be built or put in force: not asked again
    unsigned held = ~0u;                // what held the last waiting change, for the log
    std::string builtFor;               // the converted look already built by the tick
    std::string settled;                // the choice, character and look in force last found to agree
    std::string readyFor;               // the choice, character and look in force whose target was found built
    std::filesystem::path readyWant;
    // Player 2 of a mixed co-op pair (its own look, from the P2 pack): the pack the reload puts in, the pack that did
    // not come into force (not tried again), and when a pack not yet built was last asked for.
    std::filesystem::path secondWant, secondFailed, secondPack;
    std::string secondKey;
    bool secondReady = false;
    Uint32 secondAt = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline std::uint32_t modeValue(const char* name) {
    const std::uint32_t a = ::kernel::xff_import::resolveImport(name);
    return a != 0 ? ::kernel::xff_import::rd32(a) : 0u;
}

// The player's control mode, for the log: the state the swap happened in.
inline const char* modeName(std::int32_t player) {
    static const char* const kModes[] = {"DEFAULT",
                                         "RUN",
                                         "GRIP1",
                                         "GRIP2",
                                         "GRIP2_Y_REVISE",
                                         "GRIP2_Y_REVISE_START",
                                         "HANG2_EDGE",
                                         "HANG2_EDGE_START",
                                         "HANG_AFTER_FALL",
                                         "RIDING",
                                         "RIDING_STAND",
                                         "RIDING_HANG",
                                         "SWIM",
                                         "SWIM_MOVE",
                                         "JUMP",
                                         "FALL",
                                         "WEAPON",
                                         "WEAPON_RUN",
                                         "WEAPON_GRIP1",
                                         "WEAPON_GRIP2"};
    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)));
    if (cc == nullptr)
        return "none";
    char name[64];
    for (const char* m : kModes) {
        std::snprintf(name, sizeof name, "ControlMode_PLAYER_%s", m);
        if (cc->controlMode != 0 && cc->controlMode == modeValue(name))
            return m;
    }
    return "other";
}

// The bits that hold a waiting change: 1 no player, 2 title, 4 game mode, 8 pause, 16 flag 28, 256 the player stages
// not loaded. Riding and climbing do not hold it.
inline unsigned heldBy() {
    const std::int32_t player = GAMEUTIL_get_player_obj();
    unsigned held = 0;
    if (player == 0)
        return 1u;
    if (*ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) != 0)
        held |= 2u;
    if (*ps2ptr<std::uint32_t>(cell::gamecore::__gameMode) != 0)
        held |= 4u;
    if (gcGlobal()->pauseGame != 0)
        held |= 8u;
    if (_gameFlagChk(28) != 0)
        held |= 16u;
    if (playerCharaStage() == 0)
        held |= 256u;
    return held;
}

inline bool playerPos(float out[3], std::int32_t player = GAMEUTIL_get_player_obj()) {
    const ::manager::LayoutClass* const lc =
        player != 0 ? ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player))) : nullptr;
    if (lc == nullptr || lc->posPtr.addr == 0)
        return false;
    const float* p = ps2ptr<float>(lc->posPtr.addr);
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return true;
}

// The normal groups whose pairs are at the header offsets `changed`.
inline std::vector<std::int32_t> groupsOf(const std::vector<std::uint32_t>& changed) {
    const ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    const std::uint32_t pairs = o.pairsOffset();
    std::vector<std::int32_t> groups;
    for (const std::uint32_t at : changed)
        if (at >= pairs && at - pairs < 8u * o.grpCnt)
            groups.push_back(static_cast<std::int32_t>((at - pairs) / 8u));
    return groups;
}

// Unloads `stage` when the look changed its group; true when it did.
inline bool dropIfChanged(std::int32_t stage, const std::vector<std::int32_t>& groups) {
    if (stage == 0 || std::find(groups.begin(), groups.end(), stage - kStageToGroup) == groups.end())
        return false;
    stagemanager_unloadstagecore(static_cast<std::uint64_t>(static_cast<std::int64_t>(stage)));
    return true;
}

inline void reloadEntry(void*) {
    const std::int32_t player = GAMEUTIL_get_player_obj();
    const bool riding = nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(player)) != 0;
    const char* const modeBefore = modeName(player);
    float before[3] = {}, after[3] = {};
    const bool had = playerPos(before);
    const float hp = getPlayerHp(), grip = getPlayerGrip();
    const std::vector<std::uint32_t> changed = ::kernel::riderLookApply();
    if (!changed.empty())
        titleChar::refreshHeaderCopy(changed);
    const std::vector<std::int32_t> groups = groupsOf(changed);
    const std::int32_t player2 = aom_coopSecondPlayer();
    const char* const mode2Before = player2 != 0 ? modeName(player2) : "none";
    const bool riding2Before =
        player2 != 0 && nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(player2)) != 0;
    float before2[3] = {}, after2[3] = {};
    playerPos(before2, player2);
    const float hp2 = coopRecords()[1].hp, grip2 = coopRecords()[1].grip;
    const std::vector<std::int32_t> p2Stages = aom_coopBeforeLookReload(groups, kStageToGroup);
    std::int32_t& head = *ps2ptr<std::int32_t>(cell::gamecore::playerAccessoryStageH);
    std::int32_t& body = *ps2ptr<std::int32_t>(cell::gamecore::playerAccessoryStageB);
    std::int32_t& curB = *ps2ptr<std::int32_t>(cell::gamecore::playerAccessoryCurB);
    const std::int32_t headStage = head, bodyStage = body;
    const std::int32_t setBStage =
        curB != 0 ? ps2ptr<const ::gamecore::PlayerAccessoryEntry>(static_cast<std::uint32_t>(curB))->stageCore : 0;
    unsigned dropped = 0;
    if (dropIfChanged(headStage, groups)) {
        head = 0;
        dropped |= 1u;
    }
    if (dropIfChanged(bodyStage, groups)) {
        body = 0;
        dropped |= 2u;
    }
    if (dropIfChanged(setBStage, groups)) {
        curB = 0;
        dropped |= 4u;
    }
    gStatLoadPlayerAccessories();
    aom_coopAfterLookReload();
    playerPos(after);
    SDL_Log("[skins] live look: %zu pairs, head %d%s body %d%s set B %d%s; HP %.1f -> %.1f grip %.1f -> %.1f, player "
            "(%.2f %.2f %.2f) -> (%.2f %.2f %.2f)%s; mode %s -> %s, riding %d -> %d",
            changed.size(), headStage, (dropped & 1u) ? " reloaded," : ",", bodyStage,
            (dropped & 2u) ? " reloaded," : ",", setBStage, (dropped & 4u) ? " reloaded" : "", hp, getPlayerHp(), grip,
            getPlayerGrip(), before[0], before[1], before[2], after[0], after[1], after[2], had ? "" : " (no position)",
            modeBefore, modeName(GAMEUTIL_get_player_obj()), riding ? 1 : 0,
            nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(GAMEUTIL_get_player_obj())) != 0 ? 1
                                                                                                                 : 0);
    if (player2 != 0) {
        const std::int32_t now2 = aom_coopSecondPlayer();
        playerPos(after2, now2);
        SDL_Log("[skins] live look, player 2 0x%08x -> 0x%08x: %zu stage(s) made again; HP %.1f -> %.1f grip %.1f -> "
                "%.1f, (%.2f %.2f %.2f) -> (%.2f %.2f %.2f); mode %s -> %s, riding %d -> %d",
                static_cast<std::uint32_t>(player2), static_cast<std::uint32_t>(now2), p2Stages.size(), hp2,
                coopRecords()[1].hp, grip2, coopRecords()[1].grip, before2[0], before2[1], before2[2], after2[0],
                after2[1], after2[2], mode2Before, now2 != 0 ? modeName(now2) : "none", riding2Before,
                now2 != 0 && nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(now2)) != 0 ? 1 : 0);
    }
    // A look that did not come into force as its own folder (riderLookApply fell back) is not tried again.
    State& s = state();
    bool ready = true;
    const std::filesystem::path want = ::kernel::riderLookTarget(ready);
    if (want != ::kernel::nicoOverlay().skinFolder) {
        s.failed = ::kernel::NicoOverlay::u8s(want);
        SDL_Log("[skins] live look: %s did not come into force; it waits for the next load", s.failed->c_str());
    }
    s.busy = false;
}

inline void tick() {
    State& s = state();
    if (s.busy)
        return;
    const ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    // The target is read from the data location only when the choice, the character or the look in force changed.
    const std::string asked =
        ::kernel::riderLook() + "|" + o.characterName() + "|" + ::kernel::NicoOverlay::u8s(o.skinFolder);
    if (asked == s.settled || GAMEUTIL_get_player_obj() == 0)
        return;
    bool ready = true;
    std::filesystem::path want;
    if (asked == s.readyFor) {
        want = s.readyWant;
    } else {
        want = ::kernel::riderLookTarget(ready);
        if (ready) {
            s.readyFor = asked;
            s.readyWant = want;
        }
    }
    if (want == o.skinFolder) {
        s.settled = asked;
        s.held = ~0u;
        return;
    }
    const std::string key = ::kernel::NicoOverlay::u8s(want);
    if (!ready) {
        if (o.characterName().empty()) {
            ::kernel::riderLookPrepare();  // Wander: the skins thread builds it; waited for
            return;
        }
        if (s.builtFor == key || s.failed == key)
            return;
        s.builtFor = key;
        ::kernel::riderLookPrepare();
        ::kernel::riderLookTarget(ready);
        if (!ready) {
            s.failed = key;
            SDL_Log("[skins] live look: %s could not be built; it waits for the next load", key.c_str());
        }
        return;
    }
    if (s.failed == key)
        return;
    const unsigned held = heldBy();
    if (held != 0) {
        if (held != s.held)
            SDL_Log("[skins] live look waiting for %s: held 0x%x (1 player, 2 title, 4 game mode, 8 pause, 16 flag 28, "
                    "256 no player stages)",
                    want.empty() ? "story" : key.c_str(), held);
        s.held = held;
        return;
    }
    s.held = ~0u;
    s.busy = true;
    gcCreateScriptObj(reinterpret_cast<void*>(&reloadEntry), nullptr, static_cast<int>(::kernel::rootPtn), 0x1000, 0, 8,
                      nullptr);
}

inline void reloadSecondEntry(void*) {
    State& s = state();
    const std::int32_t player2 = aom_coopSecondPlayer();
    const char* const modeBefore = player2 != 0 ? modeName(player2) : "none";
    const bool ridingBefore =
        player2 != 0 && nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(player2)) != 0;
    float before[3] = {}, after[3] = {};
    playerPos(before, player2);
    const float hp = coopRecords()[1].hp, grip = coopRecords()[1].grip;
    aom_coopSecondPartsReload(s.secondWant);
    const std::int32_t now2 = aom_coopSecondPlayer();
    playerPos(after, now2);
    SDL_Log("[skins] live look, player 2 0x%08x -> 0x%08x: HP %.1f -> %.1f grip %.1f -> %.1f, (%.2f %.2f %.2f) -> "
            "(%.2f %.2f %.2f); mode %s -> %s, riding %d -> %d",
            static_cast<std::uint32_t>(player2), static_cast<std::uint32_t>(now2), hp, coopRecords()[1].hp, grip,
            coopRecords()[1].grip, before[0], before[1], before[2], after[0], after[1], after[2], modeBefore,
            now2 != 0 ? modeName(now2) : "none", ridingBefore,
            now2 != 0 && nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(now2)) != 0 ? 1 : 0);
    if (aom_coopPartsInForce() != s.secondWant) {
        s.secondFailed = s.secondWant;
        SDL_Log("[skins] live look, player 2: %s did not come into force",
                ::kernel::NicoOverlay::u8s(s.secondWant).c_str());
    }
    s.busy = false;
}

// Player 2 from the split packs: the parts of P2's look and the hunt level come into force on the same rule as P1's
// look, P2's parts made again from them (aom_coopSecondPartsReload). The wanted pack is looked up again when P2's look
// or the hunt level changes, or every half second while it is not built.
inline void tickSecond() {
    State& s = state();
    if (s.busy || aom_coopSecondPlayer() == 0 || aom_coopPartsInForce().empty())
        return;
    const std::string key = aom_coopSecondPartsKey();
    if (key != s.secondKey || (!s.secondReady && SDL_GetTicks() - s.secondAt >= 500u)) {
        const bool retry = key == s.secondKey;
        s.secondKey = key;
        s.secondAt = SDL_GetTicks();
        s.secondPack = aom_coopSecondPartsWanted(s.secondReady, retry);
    }
    if (!s.secondReady)
        return;
    const std::filesystem::path& want = s.secondPack;
    if (want.empty() || want == aom_coopPartsInForce() || want == s.secondFailed)
        return;
    const unsigned held = heldBy();
    if (held != 0)
        return;
    s.secondWant = want;
    s.busy = true;
    SDL_Log("[skins] live look, player 2: %s", ::kernel::NicoOverlay::u8s(want).c_str());
    gcCreateScriptObj(reinterpret_cast<void*>(&reloadSecondEntry), nullptr, static_cast<int>(::kernel::rootPtn), 0x1000,
                      0, 8, nullptr);
}

#if AOM_DEBUG_TOOLS
// AOM_SKINS_LIVE_PICK=<pad tick>:<story|clean|corrupted> (a test tool): at that tick the look is chosen as the Skins
// window's pick in the pause menu chooses it (skinsWindow::decide), for runs that cannot steer the menu.
// AOM_SKINS_LIVE_PICK_P2 the same for player 2's own look in a mixed co-op pair. Several picks: <tick>:<look>,...
// in tick order.
// Name invented: not in the binary
inline void debugPickTick() {
    static bool parsed = false;
    static std::vector<std::pair<std::int32_t, std::string>> picks[2];
    static std::size_t next[2] = {0, 0};
    if (!parsed) {
        parsed = true;
        for (int k = 0; k < 2; ++k)
            for (const char* e = std::getenv(k == 0 ? "AOM_SKINS_LIVE_PICK" : "AOM_SKINS_LIVE_PICK_P2");
                 e != nullptr && *e != '\0';) {
                const char* colon = std::strchr(e, ':');
                if (colon == nullptr)
                    break;
                const char* comma = std::strchr(colon, ',');
                picks[k].emplace_back(std::strtol(e, nullptr, 10),
                                      comma != nullptr ? std::string(colon + 1, comma) : std::string(colon + 1));
                e = comma != nullptr ? comma + 1 : nullptr;
            }
    }
    for (int k = 0; k < 2; ++k) {
        if (next[k] >= picks[k].size() ||
            ::kernel::pad_backend_detail::tickCount() < static_cast<std::uint32_t>(picks[k][next[k]].first))
            continue;
        const std::string look = picks[k][next[k]++].second;
        const std::string code = look == "story" ? std::string() : look;
        if (k == 0) {
            ::kernel::riderLookChoice() = code;
            ::kernel::platform::SettingsBackend::get().save("rider_look", look);
            ::kernel::riderLookPrepare();
        } else {
            ::kernel::riderLookChoiceP2() = code;
            ::kernel::platform::SettingsBackend::get().save("rider_look_p2", look);
            aom_coopSecondLookPrepare();
        }
        SDL_Log("[skins] AOM_SKINS_LIVE_PICK%s: rider look %s chosen", k == 0 ? "" : "_P2", look.c_str());
    }
    // AOM_SKINS_HUNT=<pad tick>:<index> (a test tool): game work 8, the colossus hunted, set at that tick, for a
    // look at P2's Journey parts of a late hunt row without playing to it. P1's parts follow at its next reload.
    static std::int32_t huntAt = -2, huntIdx = 0;
    if (huntAt == -2) {
        huntAt = -1;
        const char* e = std::getenv("AOM_SKINS_HUNT");
        const char* colon = e != nullptr ? std::strchr(e, ':') : nullptr;
        if (colon != nullptr) {
            huntAt = std::strtol(e, nullptr, 10);
            huntIdx = std::strtol(colon + 1, nullptr, 10);
        }
    }
    if (huntAt >= 0 && ::kernel::pad_backend_detail::tickCount() >= static_cast<std::uint32_t>(huntAt)) {
        huntAt = -1;
        _gameWorkSet(8, static_cast<std::int32_t>(huntIdx));
        SDL_Log("[skins] AOM_SKINS_HUNT: game work 8 = %d", huntIdx);
    }
}
#endif

}  // namespace skins_live

// Once a frame: the rider look picked in play comes into force as soon as the pause closes.
// Name invented: not in the binary
inline void aom_skinsLiveLookTick() {
#if AOM_DEBUG_TOOLS
    skins_live::debugPickTick();
#endif
    skins_live::tick();
    skins_live::tickSecond();
}

}  // namespace gamecore
