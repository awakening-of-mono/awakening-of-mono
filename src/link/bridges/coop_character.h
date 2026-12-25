// Co-op characters (PC upgrade, settings coop and coop_p1_character / coop_p2_character): each player's pick
// on the join screen. The session switches the virtual disc to P1's pick when play starts, as the title's
// Character list does (player_character is not written), and the session's end switches it back to
// player_character. A P2 pick that differs comes from the P2 character pack, put in the borrowed stage's
// group for the session; the resident player
// stages hold P1's.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "../../gamecore/ui/title_character_backend.h"
#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/io/skins_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../gamecore/boss/boss_status_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

int bossStatGetActiveBoss();  // boss/boss_state.h

namespace coop_character_detail {

namespace coop = ::kernel::platform::coop;

// The local players' pick settings. A slot past them (only ever remote) takes its pick for the session from its own
// machine and keeps no setting; the co-op save record keeps the two local picks.
inline const char* const kKey[coop::kLocalPlayers] = {"coop_p1_character", "coop_p2_character"};
inline const char* const kEnv[coop::kLocalPlayers] = {"AOM_COOP_P1_CHARACTER", "AOM_COOP_P2_CHARACTER"};

struct State {
    std::string pick[coop::kMaxPlayers] = {"wander", "wander", "wander", "wander"};
    bool joinPicks = false;  // the title's co-op load: the join screen's picks hold over its record's
    std::vector<std::string> choices;
    std::uint32_t scannedAt = 0;
    std::filesystem::path pack;   // the P2 pack in group 3 (empty: none)
    std::filesystem::path parts;  // skins: the P2 parts pack in group 24 (empty: the pack in group 3 holds them)
};
inline State& state() {
    static State s;
    return s;
}

// FNV-1a of a pick's name, the form the co-op save record keeps (0: none).
inline std::uint32_t nameHash(const std::string& name) {
    std::uint32_t h = 2166136261u;
    for (const unsigned char c : name)
        h = (h ^ c) * 16777619u;
    return name.empty() ? 0u : h;
}

// The P2 pack for P1 playing `p1` and P2 `p2`: beside Wander, `p2_<p2>.bin` in the converted character's folder
// (the cache builds both of a character's packs); otherwise, or when that folder holds none, the pair's pack in
// skins/coop (kernel::coopStoryPack, built now with `build`). Empty for equal picks or a pack not built.
inline std::filesystem::path packFor(const std::string& p1, const std::string& p2, bool build) {
    if (p1 == p2)
        return {};
    if (p1 == "wander" || p2 == "wander") {
        const std::filesystem::path own =
            ::kernel::NicoOverlay::characterFolder(p1 != "wander" ? p1 : p2) / ("p2_" + p2 + ".bin");
        std::error_code ec;
        if (std::filesystem::is_regular_file(own, ec))
            return own;
    }
    return ::kernel::coopStoryPack(p1, p2, build);
}

// skins: P2's parts groups (mantle, head, body) for its rider look. Journey takes the hunt row's level, as
// gStatLoadPlayerAccessories reads it for P1 (stage n is group n - 83); Untouched and Possessed take level 0's groups,
// which their look folder holds in the look.
inline void partsGroups(const std::string& look, int g[3]) {
    g[0] = 185 - 83;
    g[1] = 184 - 83;
    g[2] = 183 - 83;
    if (!look.empty())
        return;
    const std::uint32_t boss = static_cast<std::uint32_t>(bossStatGetActiveBoss());
    if (boss == 0)
        return;
    const BossStatus* row = ::kernel::ps2mem::ps2ptr<BossStatus>(boss);
    g[0] = static_cast<int>(row->accessorySets[2]) - 83;
    g[1] = static_cast<int>(row->accessorySets[0]) - 83;
    g[2] = static_cast<int>(row->accessorySets[1]) - 83;
}

// skins: the parts pack P2's rider look and the hunt level ask for (kernel::coopSplitPacks; `player` set to the
// player pack); `ready` false while either is not built. With `build`, they are built now.
inline std::filesystem::path partsWanted(const std::string& p1, const std::string& p2, std::filesystem::path& player,
                                         bool build, bool& ready) {
    int g[3];
    const std::string look = ::kernel::riderLookP2();
    partsGroups(look, g);
    return ::kernel::coopSplitPacks(p1, p2, look, g, player, ready, build);
}

// Puts `blob` in `group` (empty: none) with the header copy refreshed; `inForce` takes what is in place.
inline void putPack(int group, const std::filesystem::path& blob, std::filesystem::path& inForce) {
    const std::vector<std::uint32_t> changed = ::kernel::nicoOverlay().setCoopPack(group, blob);
    if (!changed.empty())
        titleChar::refreshHeaderCopy(changed);
    inForce = changed.empty() || blob.empty() ? std::filesystem::path() : blob;
}

// The character in force on the virtual disc.
inline std::string inForce() {
    const std::string& c = ::kernel::nicoOverlay().character;
    return c.empty() ? std::string("wander") : c;
}

// Switches the virtual disc to `name` now, as titleChar::apply does but without saving player_character:
// the header copy and the voice bank follow; the player stages are loaded again after the title
// (titleCharacterReloadPlayer).
inline void switchTo(const std::string& name, const char* why) {
    if (name == inForce())
        return;
    titleChar::switchInForce(name);
    SDL_Log("[coop-char] the session plays as %s (%s)", inForce().c_str(), why);
}

}  // namespace coop_character_detail

// Wander, then each installed character (characters/<name>/overlay.txt), by name; the folder is read again
// when the last read is a second old (a character can be installed while the game runs).
// Name invented: not in the binary
inline std::vector<std::string> coopCharacterChoices() {
    coop_character_detail::State& s = coop_character_detail::state();
    if (s.choices.empty() || SDL_GetTicks() - s.scannedAt >= 1000u) {
        s.choices = characterChoices();
        s.scannedAt = SDL_GetTicks();
    }
    return s.choices;
}

// Player `player`'s pick; one no longer installed (or a slot out of range) reads as wander.
// Name invented: not in the binary
inline std::string coopCharacter(int player) {
    if (player < 0 || player >= ::kernel::platform::coop::kMaxPlayers)
        return "wander";
    const std::string& p = coop_character_detail::state().pick[player];
    const std::vector<std::string> c = coopCharacterChoices();
    return std::find(c.begin(), c.end(), p) != c.end() ? p : std::string("wander");
}

// Sets player `player`'s pick and its setting. The character in play changes at the next start or load from the
// title's Co-op list (the player stages are loaded again only after the title); returns false for a name that
// is not a choice.
// Name invented: not in the binary
inline bool coopSetCharacter(int player, const std::string& name) {
    namespace D = coop_character_detail;
    const std::vector<std::string> c = coopCharacterChoices();
    if (player < 0 || player >= D::coop::kMaxPlayers || std::find(c.begin(), c.end(), name) == c.end())
        return false;
    D::state().pick[player] = name;
    if (player < D::coop::kLocalPlayers)
        ::kernel::platform::SettingsBackend::get().save(D::kKey[player], name == "wander" ? std::string() : name);
    SDL_Log("[coop-char] P%d picks %s", player + 1, name.c_str());
    return true;
}

// P2 plays from the pack this session (set at the start, cleared at the end).
// Name invented: not in the binary
inline bool& coopMixedCharacters() {
    static bool mixed = false;
    return mixed;
}
inline bool coop_detail::mixedCharacters() {
    return coopMixedCharacters();
}

// Session begin: each pick from its setting.
inline void aom_coopCharacterBegin() {
    namespace D = coop_character_detail;
    D::State& s = D::state();
    s.joinPicks = false;
    for (int k = 0; k < D::coop::kLocalPlayers; ++k) {
        const char* v = ::kernel::platform::setting(D::kEnv[k]);
        s.pick[k] = (v != nullptr && *v != '\0') ? std::string(v) : std::string("wander");
    }
    SDL_Log("[coop-char] picks from the settings: P1 %s, P2 %s", coopCharacter(0).c_str(), coopCharacter(1).c_str());
}

// The co-op save record's two name hashes (0: none), written with the save.
inline void aom_coopCharacterHashes(std::uint32_t out[2]) {
    for (int k = 0; k < 2; ++k)
        out[k] = coop_character_detail::nameHash(coopCharacter(k));
}

// A co-op load's record: each pick whose hash names a choice (a character since uninstalled keeps the setting's).
inline void aom_coopCharacterFromRecord(const std::uint32_t hashes[2]) {
    namespace D = coop_character_detail;
    const std::vector<std::string> c = coopCharacterChoices();
    for (int k = 0; k < 2; ++k)
        for (const std::string& n : c)
            if (hashes[k] != 0 && D::nameHash(n) == hashes[k])
                D::state().pick[k] = n;
    SDL_Log("[coop-char] picks from the save: P1 %s, P2 %s", coopCharacter(0).c_str(), coopCharacter(1).c_str());
}

// P1 started play on the join screen: the session plays as P1's pick, and P2's from the pack when it differs. With
// skins on the pack comes in two stages (player, parts) so P2's look and hunt level reload P2's parts alone.
inline void aom_coopPacksPut();
inline void aom_coopCharacterStart() {
    coop_character_detail::switchTo(coopCharacter(0), "join");
    aom_coopPacksPut();
}

// The P2 pack(s) for the picks: none for one character; with skins on the player and parts packs, else (or while
// they cannot be built) the one-stage pack.
// Name invented: not in the binary
inline void aom_coopPacksPut() {
    namespace D = coop_character_detail;
    D::State& s = D::state();
    const std::filesystem::path story = D::packFor(coopCharacter(0), coopCharacter(1), true);
    if (story.empty() && coopCharacter(0) != coopCharacter(1))
        SDL_Log("[coop-char] no P2 pack for P1 %s, P2 %s: P2 plays %s", coopCharacter(0).c_str(),
                coopCharacter(1).c_str(), coopCharacter(0).c_str());
    std::filesystem::path player, parts;
    if (!story.empty() && ::kernel::skinsOn()) {
        bool ready = true;
        parts = D::partsWanted(coopCharacter(0), coopCharacter(1), player, true, ready);
        if (!ready) {
            SDL_Log("[coop-char] P2's split packs not built: the one-stage pack");
            parts.clear();
        }
    }
    if (!parts.empty()) {
        D::putPack(coop_detail::kPackGroup, player, s.pack);
        D::putPack(coop_detail::kPartsGroup, parts, s.parts);
        if (s.pack.empty() || s.parts.empty()) {
            D::putPack(coop_detail::kPartsGroup, {}, s.parts);
            D::putPack(coop_detail::kPackGroup, story, s.pack);
        }
    } else {
        if (!s.parts.empty())
            D::putPack(coop_detail::kPartsGroup, {}, s.parts);
        D::putPack(coop_detail::kPackGroup, story, s.pack);
    }
    coopMixedCharacters() = !s.pack.empty();
    if (coopMixedCharacters())
        SDL_Log("[coop-char] P2 plays as %s from %s (stage %d)%s%s", coopCharacter(1).c_str(),
                ::kernel::NicoOverlay::u8s(s.pack).c_str(), coop_detail::kPackStage,
                s.parts.empty() ? "" : ", parts from ", ::kernel::NicoOverlay::u8s(s.parts).c_str());
}

// The session ended: player_character's character again, and no P2 pack.
inline void aom_coopCharacterEnd() {
    namespace D = coop_character_detail;
    D::State& s = D::state();
    coopMixedCharacters() = false;
    if (!s.parts.empty())
        D::putPack(coop_detail::kPartsGroup, {}, s.parts);
    if (!s.pack.empty())
        D::putPack(coop_detail::kPackGroup, {}, s.pack);
    D::switchTo(::kernel::NicoOverlay::characterSetting().empty() ? std::string("wander")
                                                                  : ::kernel::NicoOverlay::characterSetting(),
                "session end");
}

inline bool coop_detail::splitParts() {
    return coopMixedCharacters() && !coop_character_detail::state().parts.empty();
}

// Before P2 is made from the packs: the parts pack of P2's look and the hunt level now goes into group 24.
inline void coop_detail::partsBeforeSpawn() {
    namespace D = coop_character_detail;
    std::filesystem::path player;
    bool ready = true;
    const std::filesystem::path want = D::partsWanted(coopCharacter(0), coopCharacter(1), player, true, ready);
    if (!ready || want == D::state().parts)
        return;
    D::putPack(kPartsGroup, want, D::state().parts);
    SDL_Log("[coop-char] P2's parts are %s (spawn)", ::kernel::NicoOverlay::u8s(D::state().parts).c_str());
}

// skins: the parts pack P2's look and the hunt level ask for (empty: P2 is not from the split packs), and whether it
// is built; with `build` it is built now.
// Name invented: not in the binary
inline std::filesystem::path aom_coopSecondPartsWanted(bool& ready, bool build) {
    ready = true;
    if (!coop_detail::splitParts())
        return {};
    std::filesystem::path player;
    return coop_character_detail::partsWanted(coopCharacter(0), coopCharacter(1), player, build, ready);
}

// What the parts P2 wants depend on, without a file read: P2's look and its parts groups.
// Name invented: not in the binary
inline std::string aom_coopSecondPartsKey() {
    int g[3];
    const std::string look = ::kernel::riderLookP2();
    coop_character_detail::partsGroups(look, g);
    return look + "|" + std::to_string(g[0]) + "|" + std::to_string(g[1]) + "|" + std::to_string(g[2]);
}

// The parts pack in group 24 (empty: none).
// Name invented: not in the binary
inline const std::filesystem::path& aom_coopPartsInForce() {
    return coop_character_detail::state().parts;
}

// skins: P2's parts pack for its look built now (a pick in P2's Skins window), so the pause's close finds it ready.
// Name invented: not in the binary
inline void aom_coopSecondLookPrepare() {
    bool ready = true;
    aom_coopSecondPartsWanted(ready, true);
}

// skins, on a fiber (link/bridges/skins_live_look.h): P2's mantle, head and body are made again from the parts pack
// `pack`, as gStatLoadPlayerAccessories reloads P1's 183-185: P2's player object, its sword, motion, ride or grip,
// HP and horse 2 are the player pack's and stay.
// Name invented: not in the binary
inline bool aom_coopSecondPartsReload(const std::filesystem::path& pack) {
    namespace C = coop_detail;
    namespace D = coop_character_detail;
    C::Pair& p = C::pair();
    if (!C::splitParts() || p.player == 0 || p.partsStage == 0)
        return false;
    const std::int32_t stage = p.partsStage;
    std::vector<std::int32_t> old;
    for (const C::Element& e : C::elementsOf(stage))
        if (const std::uint32_t h = C::rd(e.cell); h != 0)
            old.push_back(static_cast<std::int32_t>(h));
    for (auto it = old.rbegin(); it != old.rend(); ++it) {
        unloadObj(*it);
        p.objects.erase(std::remove(p.objects.begin(), p.objects.end(), *it), p.objects.end());
    }
    p.stages.erase(std::remove(p.stages.begin(), p.stages.end(), stage), p.stages.end());
    p.partsStage = 0;
    stagemanager_unloadstagecore(static_cast<std::uint64_t>(stage));
    const std::filesystem::path before = D::state().parts;
    D::putPack(C::kPartsGroup, pack, D::state().parts);
    if (D::state().parts.empty()) {
        SDL_Log("[coop-char] P2's parts %s not in place; %s again", ::kernel::NicoOverlay::u8s(pack).c_str(),
                ::kernel::NicoOverlay::u8s(before).c_str());
        D::putPack(C::kPartsGroup, before, D::state().parts);
    }
    stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(stage), ~0ull,
                               0);
    std::size_t made = 0;
    const std::vector<C::Element> elems = C::elementsOf(stage);
    for (const C::Element& e : elems)
        if (const std::uint32_t h = C::rd(e.cell); h != 0) {
            p.objects.push_back(static_cast<std::int32_t>(h));
            ++made;
        }
    if (!elems.empty()) {
        p.partsStage = stage;
        p.stages.push_back(stage);
    }
    C::applySecondHide();
    SDL_Log("[coop-char] P2 0x%08x: %zu part(s) go, %zu made from %s", static_cast<std::uint32_t>(p.player), old.size(),
            made, ::kernel::NicoOverlay::u8s(D::state().parts).c_str());
    return made != 0;
}

}  // namespace gamecore
