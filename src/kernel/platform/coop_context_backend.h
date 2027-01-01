#pragma once
// Split-screen co-op (PC upgrade, setting coop): the active player whose context the player funnels
// answer. With one player nothing is registered and the active player stays 0, so every seam is a
// compare against 0.
#include <cstdint>

namespace kernel {
namespace platform {
namespace coop {

// Player slots: up to 4 (online; a mod may raise the base game's 2). Local co-op itself drives exactly
// kLocalPlayers: two pads, two PS2 pad blocks, two split halves. A slot at or past kLocalPlayers is only
// ever remote.
inline constexpr int kMaxPlayers = 4;
inline constexpr int kLocalPlayers = 2;
inline constexpr int kMaxTags = 64;
inline constexpr int kMaxPadTags = 4;
inline constexpr std::uint32_t kPlayerGroup = (cell::gamecore::gcGlobalVar + 0x2B0u);  // gcGlobalVar+0x2B0
inline constexpr std::uint32_t kHorseGroup = (cell::gamecore::gcGlobalVar + 0x2B4u);   // gcGlobalVar+0x2B4
inline constexpr std::uint32_t kPadBlockStride = 0xF98u;                               // padManagerData block per port

// Who simulates a slot's player: this machine, or another one over the network (online). Every slot is
// local unless online marks it remote; with every slot local the owner-only rules change nothing.
enum class Owner : std::uint8_t { Local, Remote };

struct State {
    int active = 0;          // whose cells are live
    bool suspended = false;  // another EE thread runs inside the context: funnels answer player 0
    std::int32_t ownerEe = 0;
    std::int32_t eeNow = 0;
    std::uint32_t playerObj[kMaxPlayers] = {};
    std::uint32_t horseObj[kMaxPlayers] = {};
    std::uint32_t lentHorse[kMaxPlayers] = {};  // slot p's horse while it runs as another player
    Owner owner[kMaxPlayers] = {};
    struct Tag {
        std::uint32_t obj;
        int player;
    } tags[kMaxTags] = {};
    int tagCount = 0;
    // Pad-only tags: the object's thread reads that player's pad block and keeps player 1's cells (a menu one
    // player drives for the whole game, such as the shrine's save menu).
    Tag padTags[kMaxPadTags] = {};
    int padTagCount = 0;
    int padPlayer = -1;  // the pad block the running thread reads; -1: the active player's
    std::int32_t padOwnerEe = 0;
    std::uint32_t saveMenu = 0;  // the save menu's object while one is up (link/bridges/coop_shrine.h)
    void (*swapCells)(int from, int to) = nullptr;  // set by the gamecore registration
};

inline State& state() {
    static State s;
    return s;
}

// The player whose context the funnels answer.
inline int activePlayer() {
    const State& s = state();
    return s.suspended ? 0 : s.active;
}

// The player an object's thread runs as: a registered player or horse, or a tagged object; else 0.
inline int playerOfObject(std::uint32_t obj) {
    const State& s = state();
    if (s.tagCount == 0 || obj == 0)
        return 0;
    for (int i = 0; i < s.tagCount; ++i)
        if (s.tags[i].obj == obj)
            return s.tags[i].player;
    return 0;
}

// The object's thread runs as `player` from its next wake on. False with no room for the tag.
// Name invented: not in the binary
inline bool runObjectAs(std::uint32_t obj, int player) {
    State& s = state();
    int at = 0;
    while (at < s.tagCount && s.tags[at].obj != obj)
        ++at;
    if (player == 0) {
        if (at < s.tagCount)
            s.tags[at] = s.tags[--s.tagCount];
        return true;
    }
    if (at == kMaxTags)
        return false;
    s.tags[at] = {obj, player};
    s.tagCount += at == s.tagCount ? 1 : 0;
    return true;
}

// The horse that walks in `player`'s context: one lent to the player, else `own`.
// Name invented: not in the binary
inline std::uint32_t horseRunningAs(int player, std::uint32_t own) {
    for (std::uint32_t horse : state().lentHorse)
        if (horse != 0 && playerOfObject(horse) == player)
            return horse;
    return own;
}

inline int padPlayerOfObject(std::uint32_t obj) {
    const State& s = state();
    for (int i = 0; i < s.padTagCount; ++i)
        if (s.padTags[i].obj == obj)
            return s.padTags[i].player;
    return -1;
}

inline void padUntagObject(std::uint32_t obj) {
    State& s = state();
    for (int i = 0; i < s.padTagCount;) {
        if (s.padTags[i].obj == obj)
            s.padTags[i] = s.padTags[--s.padTagCount];
        else
            ++i;
    }
}

// That player's pad is gone: the menus it drove read block 0 like any other, which every pad left is merged into.
inline void padUntagPlayer(int player) {
    State& s = state();
    for (int i = 0; i < s.padTagCount;) {
        if (s.padTags[i].player == player)
            s.padTags[i] = s.padTags[--s.padTagCount];
        else
            ++i;
    }
}

inline bool padTagObject(std::uint32_t obj, int player) {
    State& s = state();
    padUntagObject(obj);
    if (obj == 0 || s.padTagCount >= kMaxPadTags)
        return false;
    s.padTags[s.padTagCount++] = {obj, player};
    return true;
}

// isysDeleteObjManager: a destroyed object's tag goes with it, so a later object at the same address is not
// run as that player. A registered player or horse keeps its tag; unregistering owns those.
inline void forgetObject(std::uint32_t obj) {
    State& s = state();
    if (obj != 0 && s.saveMenu == obj)
        s.saveMenu = 0;
    if (s.padTagCount != 0 && obj != 0)
        padUntagObject(obj);
    if (s.tagCount == 0 || obj == 0)
        return;
    for (int p = 1; p < kMaxPlayers; ++p)
        if (s.playerObj[p] == obj || s.horseObj[p] == obj)
            return;
    for (int i = 0; i < s.tagCount;) {
        if (s.tags[i].obj == obj)
            s.tags[i] = s.tags[--s.tagCount];
        else
            ++i;
    }
}

// The owner-only rules (push-apart, damage, grip and fall) act only on a player this machine simulates.
inline bool isLocal(int player) {
    return player >= 0 && player < kMaxPlayers && state().owner[player] == Owner::Local;
}

inline bool isRemote(int player) {
    return player >= 0 && player < kMaxPlayers && state().owner[player] == Owner::Remote;
}

// The players this machine drives and shows: kLocalPlayers in local co-op, 1 online (every other slot is remote).
// One local player: one full-screen view, no split.
inline int localPlayers() {
    int n = 0;
    for (int p = 0; p < kLocalPlayers; ++p)
        if (isLocal(p))
            ++n;
    return n;
}

// The slot of a registered player or horse object (player 1: the faithful group's, passed in); -1 otherwise.
inline int slotOfPlayerOrHorse(std::uint32_t obj) {
    const State& s = state();
    if (obj == 0)
        return -1;
    for (int p = 1; p < kMaxPlayers; ++p)
        if (s.playerObj[p] == obj || s.horseObj[p] == obj)
            return p;
    return -1;
}

inline std::uint32_t playerObject(int player) {
    return (player >= 0 && player < kMaxPlayers) ? state().playerObj[player] : 0u;
}

// What enter() replaced, for leave().
struct Saved {
    int active;
    std::int32_t ownerEe;
};

inline void recomputeSuspended(State& s) {
    s.suspended = s.active != 0 && s.eeNow != s.ownerEe;
}

inline void switchCells(State& s, int to) {
    if (to != s.active) {
        if (s.swapCells != nullptr)
            s.swapCells(s.active, to);
        s.active = to;
    }
}

// Makes `player` the live context on the running EE thread.
inline Saved enter(int player) {
    State& s = state();
    const Saved saved{s.active, s.ownerEe};
    switchCells(s, player);
    if (s.active != 0)
        s.ownerEe = s.eeNow;
    recomputeSuspended(s);
    return saved;
}

inline void leave(const Saved& saved) {
    State& s = state();
    switchCells(s, saved.active);
    s.ownerEe = saved.ownerEe;
    recomputeSuspended(s);
}

struct Scope {
    explicit Scope(int player) : saved(enter(player)) {}
    ~Scope() { leave(saved); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    Saved saved;
};

// The pad block padManagerData answers: a pad-tagged thread's player while it runs, else the active player's.
inline int padBlockPlayer() {
    const State& s = state();
    if (s.padPlayer >= 0 && s.eeNow == s.padOwnerEe)
        return s.padPlayer;
    return activePlayer();
}

// isysWakeupSubThread: a pad-tagged object's thread reads its player's pad (-1: unchanged).
struct PadScope {
    explicit PadScope(int player) {
        State& s = state();
        saved = s.padPlayer;
        savedEe = s.padOwnerEe;
        if (player >= 0) {
            s.padPlayer = player;
            s.padOwnerEe = s.eeNow;
        }
    }
    ~PadScope() {
        State& s = state();
        s.padPlayer = saved;
        s.padOwnerEe = savedEe;
    }
    PadScope(const PadScope&) = delete;
    PadScope& operator=(const PadScope&) = delete;
    int saved;
    std::int32_t savedEe;
};

// ThreadSystem::switchTo: the context belongs to the EE thread that entered it.
inline void onEeSwitch(std::int32_t id) {
    State& s = state();
    s.eeNow = id;
    recomputeSuspended(s);
}

// GAMEUTIL_get_first_obj / get_player_obj / get_horse_obj: 0 means "ask the faithful group".
inline std::uint32_t groupFirstOverride(std::uint32_t groupId) {
    const int p = activePlayer();
    if (p == 0)
        return 0;
    if (groupId == kPlayerGroup)
        return state().playerObj[p];
    if (groupId == kHorseGroup)
        return state().horseObj[p];
    return 0;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
