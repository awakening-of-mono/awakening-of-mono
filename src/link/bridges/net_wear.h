#pragma once
// Online co-op (setting online; no PS2 equivalent): every mask and cloak can be worn, and each player is seen in its
// own. A mask or cloak is a stage, and the game makes the objects of a stage only when it loads it first. So the stages
// that only other players wear are loaded here, on a script of their own as the load waits, and let go again before
// this machine's player puts the same thing on. A player of the other character comes from the P2 pack of split-screen
// co-op, one more such stage.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "coop_character.h"
#include "coop_second_pair.h"
#include "net_puppet.h"

namespace gamecore {
namespace net_wear {

namespace C = coop_detail;
using ::kernel::ps2mem::ps2ptr;

inline constexpr int kFirst = 1, kTitansMask = 4, kLast = 7;  // the omake flags of the masks and cloaks
inline constexpr std::uint8_t kCloaks = 0x70, kHides = 0x40;  // in net::PlayerState::wear

struct State {
    std::vector<std::int32_t> held;    // stages loaded here, each with a reference of its own
    std::vector<std::int32_t> wanted;  // what the others wear, noted anew each frame
    std::int32_t load = 0, release = 0;
    std::vector<std::int32_t> wanders;  // of `held`: Wander's cloaks from the disc, over Mono's
    bool busy = false;                  // the script that loads or releases runs
};
inline State& state() {
    static State s;
    return s;
}

inline bool has(const std::vector<std::int32_t>& v, std::int32_t stage) {
    return std::find(v.begin(), v.end(), stage) != v.end();
}

inline std::int32_t currentStage(std::uint32_t cell) {
    const std::uint32_t entry = C::rd(cell);
    return entry != 0 ? ps2ptr<const PlayerAccessoryEntry>(entry)->stageCore : 0;
}
// The mask and cloak stages this machine's player has loaded, and those its choice asks for: they differ from the choice
// in the menu until the menu closes, and from a colossus's death until the shrine.
struct OwnStages {
    std::int32_t now[2], next[2];
};
inline OwnStages ownStages() {
    const CoopWear w = coopWearOf(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(kCoopSelect)));
    return {{currentStage(cell::gamecore::playerAccessoryCurA), currentStage(cell::gamecore::playerAccessoryCurB)},
            {w.stageA, w.stageB}};
}
// Loaded, too: while the game changes a mask, its cell still names the old one, whose stage has gone.
inline bool ownHas(const OwnStages& own, std::int32_t stage) {
    const auto* const data = reinterpret_cast<const StageData*>(gcGetStageData(stage));
    return (stage == own.now[0] || stage == own.now[1]) && data != nullptr && data->refCount != 0;
}
inline bool ownWill(const OwnStages& own, std::int32_t stage) {
    return !ownHas(own, stage) && (stage == own.next[0] || stage == own.next[1]);
}

// OnlineLook::character: the character this machine plays as; one that is neither is seen as Wander.
inline constexpr const char* kCharacters[] = {"wander", "mono"};
inline std::uint8_t characterNow() {
    return titleChar::current() == kCharacters[1] ? 1 : 0;
}
// The bit over the masks and cloaks in `worn`, and what a player of character `c` is made from here.
inline constexpr int kCharacterBit = 7;
inline const std::filesystem::path& packOf(std::uint8_t c) {
    static std::filesystem::path pack;
    static std::string key;
    static std::uint32_t since = 0;
    const std::string own = titleChar::current();
    if (const std::string want = own + "|" + kCharacters[c];
        want != key || (pack.empty() && net_puppet::elapsed(SDL_GetTicks(), since) > 1000u)) {
        key = want;
        since = SDL_GetTicks();
        pack = coop_character_detail::packFor(own, kCharacters[c], true);
    }
    return pack;
}

inline bool used(std::int32_t stage) {
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        if (has(C::pair(slot).stages, stage))
            return true;
    return false;
}

// The Shaman's cloak and the Cloak of Force. On Mono either is only a colour of her dress, and her own stage of it holds
// nothing to see (cloak_dress_backend.h). So a Mono among the others is made without it, and where this machine plays
// as Mono a Wander among them has it from the disc's group, but not while this machine's player wears the same one.
inline bool colours(std::int32_t stage) {
    return aom_cloakDressIs(stage);
}
inline constexpr int kGroupOfStage = -83;

// The disc's own group of a stage as a file, for NicoOverlay::setCoopPack; empty when it cannot be written.
inline std::filesystem::path discGroup(int group) {
    const std::filesystem::path dir = ::kernel::skinsRoot() / "coop",
                                file = dir / ("disc_g" + std::to_string(group) + ".bin");
    ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    const std::lock_guard<std::recursive_mutex> lock(o.mu);
    std::uint32_t pair[2] = {};
    if (::kernel::nicoDisc().read(o.discPairsOffset() + 8u * static_cast<std::uint32_t>(group), pair, 8) != 8)
        return {};
    std::error_code ec;
    if (std::filesystem::file_size(file, ec) == pair[1] && !ec)
        return file;
    std::vector<std::uint8_t> blob(pair[1]);
    if (::kernel::nicoDisc().read(static_cast<std::uint64_t>(pair[0]) * 2048u, blob.data(), blob.size()) != blob.size())
        return {};
    std::filesystem::create_directories(dir, ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
    out.close();
    return out ? file : std::filesystem::path();
}

inline void putCloak(std::int32_t stage, const std::filesystem::path& blob) {
    if (const std::vector<std::uint32_t> changed =
            ::kernel::nicoOverlay().setCoopPack(stage + kGroupOfStage, blob, true);
        !changed.empty())
        titleChar::refreshHeaderCopy(changed);
}

inline void letGo(State& s, std::int32_t stage) {
    s.held.erase(std::remove(s.held.begin(), s.held.end(), stage), s.held.end());
    stagemanager_unloadstagecore(static_cast<std::uint64_t>(stage));
    if (const auto at = std::find(s.wanders.begin(), s.wanders.end(), stage); at != s.wanders.end()) {
        s.wanders.erase(at);
        putCloak(stage, {});
    }
    SDL_Log("[net-wear] stage %d released", stage);
}

// On a script: loads or releases one stage. What the load makes belongs to this machine's player, so it goes at once;
// the others' objects are made from the stage by C::spawnRemote.
inline void entry(void*) {
    State& s = state();
    if (const std::int32_t stage = s.load; stage != 0) {
        if (std::filesystem::path& pack = coop_character_detail::state().pack; stage == C::kPackStage)
            if (const std::filesystem::path want = packOf(characterNow() ^ 1); want != pack)
                coop_character_detail::putPack(C::kPackGroup, want, pack);
        if (colours(stage) && characterNow() == 1) {
            putCloak(stage, discGroup(stage + kGroupOfStage));
            s.wanders.push_back(stage);
        }
        stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(stage),
                                   ~0ull, 0);
        const std::vector<C::Element> made = C::elementsOf(stage);  // what hangs on another goes before it
        for (auto e = made.rbegin(); e != made.rend(); ++e)
            if (const std::uint32_t h = C::rd(e->cell); h != 0) {
                unloadObj(static_cast<std::int32_t>(h));
                *ps2ptr<std::uint32_t>(e->cell) = 0;
            }
        s.held.push_back(stage);
        SDL_Log("[net-wear] stage %d loaded for another player, %u bytes free", stage, C::rootFree());
    } else if (s.release != 0) {
        letGo(s, s.release);
    }
    s.load = s.release = 0;
    s.busy = false;
}

// On a script, before this machine's player becomes another character: every stage held here goes.
inline void letAllGo() {
    State& s = state();
    while (s.busy)
        ::gamecore::scrRun();
    while (!s.held.empty())
        letGo(s, s.held.back());
}

inline std::int32_t& changeDone() {
    static std::int32_t& s = *reinterpret_cast<std::int32_t*>(::kernel::ps2mem::createPartition(0x10, 0x10));
    static const bool idle = (s = 1, true);
    (void)idle;
    return s;
}
// The script of putOn runs.
inline bool changing() {
    return changeDone() == 0;
}

// This machine's player wears `wear` (net::PlayerState::wear) from now on, as the item list writes it and the pause
// menu's close loads it. The game is held meanwhile, as that menu holds it.
inline void putOn(std::uint8_t wear) {
    std::uint8_t& select = *ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(kCoopSelect));
    select = static_cast<std::uint8_t>((select & 1u) | (wear << 1));
    changeDone() = 0;
    SDL_Log("[net-wear] puts on 0x%02x", wear);
    gcCreateScriptObj(reinterpret_cast<void*>(+[](void* done) {
                          PauseGame(1);
                          ::gamecore::scrRun();
                          st_pausemenu_load_omake_chara(static_cast<int*>(done));
                          ::gamecore::scrRun();
                          ReleaseGame(1);
                      }),
                      reinterpret_cast<void*>(&changeDone()), static_cast<int>(::kernel::rootPtn), 0x10000, 0, 8,
                      nullptr);
}

#if AOM_DEBUG_TOOLS
// AOM_NET_LOOK=<tick>:<mask>.<cloak>.<horse colour>[.<character>][,...]: from that pad tick on this look, as the window chooses it;
// AOM_NET_ENTER=<tick>: its button into the host's game; AOM_NET_POWERS=<tick>: the host's box for the powers.
inline void test() {
    static const char* next = std::getenv("AOM_NET_LOOK");
    static const char* const enter = std::getenv("AOM_NET_ENTER");
    static bool entered = false, flipped = false;
    if (const char* const at = std::getenv("AOM_NET_POWERS");
        at != nullptr && !flipped && ::aom::dbg::padScriptTick() >= std::strtoul(at, nullptr, 10)) {
        flipped = true;
        ::kernel::platform::SettingsBackend::get().save("online_item_powers",
                                                        ::kernel::platform::onlineItemPowers() ? "0" : "1");
    }
    if (enter != nullptr && !entered &&
        (net::onlineWorld() == net::OnlineWorld::Hub || net::onlineWorld() == net::OnlineWorld::Left) &&
        ::aom::dbg::padScriptTick() >= std::strtoul(enter, nullptr, 10)) {
        entered = true;
        net::onlineEnterWorld();
    }
    unsigned tick = 0, mask = 0, cloak = 0, horse = 0, who = net::onlineLook().character;
    if (next == nullptr || changing() || net::onlineLookChosen() ||
        std::sscanf(next, "%u:%u.%u.%u.%u", &tick, &mask, &cloak, &horse, &who) < 4 ||
        ::aom::dbg::padScriptTick() < tick)
        return;
    const char* const comma = std::strchr(next, ',');
    next = comma != nullptr ? comma + 1 : nullptr;
    net::onlineChooseLook({static_cast<std::uint8_t>(mask), static_cast<std::uint8_t>(cloak),
                           static_cast<std::uint8_t>(horse), static_cast<std::uint8_t>(who & 1u)});
}
#endif

}  // namespace net_wear

// The item list: online every mask and cloak can be worn, without counting as found. The Mask of the Titans is one of
// the restored items, and works only with that setting.
// Name invented: not in the binary
inline bool aom_netWearFree(int flag) {
    namespace nw = net_wear;
    return ::kernel::platform::onlineOn() && (::gstatTimeAttackMode() == 0 || aom_netRush()) && flag >= nw::kFirst &&
           flag <= nw::kLast && (flag != nw::kTitansMask || ::kernel::platform::restoredItems());
}

// The SELECT flags of another player: this machine's player's, with that player's own mask and cloak.
// Name invented: not in the binary
inline void aom_netWearBits(std::uint8_t worn, std::uint8_t* select) {
    std::memcpy(select, net_wear::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(kCoopSelect)), kCoopSelectSize);
    select[0] = static_cast<std::uint8_t>((select[0] & 1u) | (worn << 1));
}

// aom_coopRemotePlayer: the stages of what another player wears, and of its body when it plays the other character;
// false while one is still to be loaded. Without that character here it is seen as this machine's.
// Name invented: not in the binary
inline bool aom_netWearReady(std::uint8_t worn, CoopWear& out) {
    namespace nw = net_wear;
    nw::State& s = nw::state();
    std::uint8_t select[kCoopSelectSize];
    aom_netWearBits(worn, select);
    out = coopWearOf(select);
    const nw::OwnStages own = nw::ownStages();
    // The plain cloak changes with the colossi defeated, for this machine's player only on its way through the shrine.
    if (((worn | net_puppet::ownWear()) & nw::kCloaks) == 0)
        out.stageB = own.now[1];
    const std::uint8_t character = static_cast<std::uint8_t>(worn >> nw::kCharacterBit);
    out.pack = character != nw::characterNow() && !nw::packOf(character).empty();
    if (nw::colours(out.stageB)) {
        out.dress = character == 1 && (out.pack || nw::characterNow() == 1);
        if (out.pack && character == 0 && (nw::ownHas(own, out.stageB) || nw::ownWill(own, out.stageB)))
            out.stageB = 0;
    }
    if (out.pack && ((worn & nw::kCloaks) == 0 || (worn & nw::kHides) != 0))
        out.stageB = 0;  // the pack has the mantle, and its hide list names only that one
    bool ready = true;
    for (const std::int32_t stage : {out.stageA, out.dress ? 0 : out.stageB, out.pack ? nw::C::kPackStage : 0}) {
        if (stage <= 0 || nw::ownHas(own, stage))
            continue;
        if (nw::ownWill(own, stage)) {
            ready = false;  // on its way for this machine's player
            continue;
        }
        if (!nw::has(s.wanted, stage))
            s.wanted.push_back(stage);
        ready = ready && nw::has(s.held, stage) && s.release != stage;
    }
    return ready;
}

// aom_netFrame: which character's voice the player in co-op slot `coopSlot` calls with (coop_voice.h); -1: nobody there.
// Name invented: not in the binary
inline void aom_netVoiceOf(int coopSlot, int character) {
    std::string& pick = coop_character_detail::state().pick[coopSlot];
    if (const char* const name = character < 0 ? nullptr : net_wear::kCharacters[character]; name == nullptr)
        pick = titleChar::current();
    else if (pick != name)
        pick = name;
}

// aom_netFrame, after the other players: the next stage to load or release.
// Name invented: not in the binary
inline void aom_netWearFrame() {
    namespace nw = net_wear;
    nw::State& s = nw::state();
    std::vector<std::int32_t> wanted;
    wanted.swap(s.wanted);
#if AOM_DEBUG_TOOLS
    nw::test();
#endif
    if (s.busy || ::gameflowState() != kGameflowPlay || opflowSelector() == 0 || gcGlobal()->pauseGame != 0 ||
        stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0 ||
        (::gstatTimeAttackMode() != 0 && !aom_netRush()))
        return;
    const nw::OwnStages own = nw::ownStages();
    for (const std::int32_t stage : wanted)
        if (s.load == 0 && !nw::has(s.held, stage) && !nw::ownHas(own, stage) && !nw::ownWill(own, stage))
            s.load = stage;
    for (const std::int32_t stage : s.held)
        if (s.load == 0 && s.release == 0 && !nw::has(wanted, stage) && !nw::used(stage))
            s.release = stage;
    if (s.load == 0 && s.release == 0)
        return;
    s.busy = true;
    gcCreateScriptObj(reinterpret_cast<void*>(&nw::entry), nullptr, static_cast<int>(::kernel::rootPtn), 0x10000, 0, 8,
                      nullptr);
}

// gStatLoadPlayerAccessories, before it loads what this machine's player wears.
// Name invented: not in the binary
inline void aom_netWearYield() {
    namespace nw = net_wear;
    nw::State& s = nw::state();
    while (s.busy)
        ::gamecore::scrRun();
    if (s.held.empty())
        return;
    const nw::OwnStages own = nw::ownStages();
    for (const std::int32_t stage : own.next) {
        if (!nw::has(s.held, stage))
            continue;
        for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
            if (nw::has(nw::C::pair(slot).stages, stage))
                nw::C::despawn("this player puts it on", 0, slot);
        nw::letGo(s, stage);
    }
}

}  // namespace gamecore
