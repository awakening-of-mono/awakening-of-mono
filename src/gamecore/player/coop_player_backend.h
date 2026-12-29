#pragma once
#include "../gamecore_cells_scalar.h"
// Split-screen co-op (PC upgrade, setting coop): each player's record of the singleton player cells,
// swapped at every context switch (kernel/platform/coop_context_backend.h), and the API that
// registers player 2.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "../gamestat/player_accessory_entry_struct.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_options_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../boss/boss_status_struct.h"

namespace kernel {
namespace bindings {
inline void initCoopPlayerOptions(int player);  // kernel/pad/control_style_backend.h
}
}  // namespace kernel

namespace gamecore {

extern float player_initstate_hp_cur;    // player/player_hp_grip_power.h
extern float player_initstate_grip_cur;  // player/player_hp_grip_power.h
extern float gPlayerAttackPowerAccum;    // link/link_globals.cpp

inline constexpr std::uintptr_t kCoopCameramanMain =
    cell::gamecore::cameramanManagerAddr;                                          // cameraman manager +0: main index
inline constexpr std::uintptr_t kCoopFWorkTable = cell::gamecore::gameFWorkTable;  // _gameFWorkChk's table pointer
inline constexpr std::uintptr_t kCoopHudA = cell::gamecore::circleScaleFactor;     // grip ring .. weapon icon selection
inline constexpr std::size_t kCoopHudASize = cell::gamecore::coopHudAEnd - kCoopHudA;
inline constexpr std::uintptr_t kCoopHudB = cell::gamecore::coopHudB;  // roll-up trail .. gWeaponSpriteStatus
inline constexpr std::size_t kCoopHudBSize = cell::gamecore::coopHudBEnd - kCoopHudB;
// The sword beam and the weapon selection.
inline constexpr std::uintptr_t kCoopBeamA = cell::gamecore::swordFxCleanupDone;  // tail flag .. hoist flag
inline constexpr std::size_t kCoopBeamASize = cell::gamecore::g_TimeAttack - kCoopBeamA;
inline constexpr std::uintptr_t kCoopBeamB =
    cell::gamecore::swordNodeMatrix;  // sword node matrix .. boss_search_collision_effect work
inline constexpr std::size_t kCoopBeamBSize = cell::gamecore::replayOmakeReloadDone - kCoopBeamB;
inline constexpr std::uintptr_t kCoopWeapon =
    cell::gamecore::selectWeapon;  // weapon, previous weapon, marker position / direction / on
inline constexpr std::size_t kCoopWeaponSize = (cell::gamecore::weaponMarkerEnable + 0x4u) - kCoopWeapon;
// The loadout: the omake SELECT bits (the GET bits stay shared) and the current set-A / set-B accessory rows.
inline constexpr std::uintptr_t kCoopSelect = cell::gamecore::omakeSelectFlags;
inline constexpr std::size_t kCoopSelectSize = cell::gamecore::savedGameTime - kCoopSelect;
inline constexpr std::uintptr_t kCoopAccCur = cell::gamecore::playerAccessoryCurA;  // CurA, CurB
inline constexpr std::size_t kCoopAccCurSize = (cell::gamecore::playerAccessoryCurB + 0x4u) - kCoopAccCur;

struct CoopRecord {
    bool ownCameraman = false;  // player 0 always uses the live index
    std::int32_t cameraman = 0;
    float hp = 0.0f, grip = 0.0f, maxHp = 0.0f, maxGrip = 0.0f, power = 0.0f;
    std::uint8_t hudA[kCoopHudASize] = {};
    std::uint8_t hudB[kCoopHudBSize] = {};
    std::uint8_t beamA[kCoopBeamASize] = {};
    std::uint8_t beamB[kCoopBeamBSize] = {};
    std::uint8_t weapon[kCoopWeaponSize] = {};
    std::uint8_t select[kCoopSelectSize] = {};
    std::uint8_t accCur[kCoopAccCurSize] = {};
    bool timeAttackSet = false;  // registered in a time attack: its SELECT bits are the starting set, not its own
};

// Name invented: not in the binary
inline CoopRecord (&coopRecords()) [::kernel::platform::coop::kMaxPlayers] {
    static CoopRecord s[::kernel::platform::coop::kMaxPlayers];
    return s;
}

// Name invented: not in the binary
inline float* coopFWork() {
    const std::uint32_t table = *reinterpret_cast<const std::uint32_t*>(kCoopFWorkTable);
    return table != 0 ? reinterpret_cast<float*>(static_cast<std::uintptr_t>(table)) : nullptr;
}

// Name invented: not in the binary
inline void coopCapture(CoopRecord& r, bool camera) {
    if (camera)
        r.cameraman = *reinterpret_cast<const std::int32_t*>(kCoopCameramanMain);
    r.hp = player_initstate_hp_cur;
    r.grip = player_initstate_grip_cur;
    r.power = gPlayerAttackPowerAccum;
    if (const float* fw = coopFWork()) {
        r.maxHp = fw[0x0B];
        r.maxGrip = fw[0x0C];
    }
    std::memcpy(r.hudA, reinterpret_cast<const void*>(kCoopHudA), kCoopHudASize);
    std::memcpy(r.hudB, reinterpret_cast<const void*>(kCoopHudB), kCoopHudBSize);
    std::memcpy(r.beamA, reinterpret_cast<const void*>(kCoopBeamA), kCoopBeamASize);
    std::memcpy(r.beamB, reinterpret_cast<const void*>(kCoopBeamB), kCoopBeamBSize);
    std::memcpy(r.weapon, reinterpret_cast<const void*>(kCoopWeapon), kCoopWeaponSize);
    std::memcpy(r.select, reinterpret_cast<const void*>(kCoopSelect), kCoopSelectSize);
    std::memcpy(r.accCur, reinterpret_cast<const void*>(kCoopAccCur), kCoopAccCurSize);
}

// Name invented: not in the binary
inline void coopApply(const CoopRecord& r, bool camera) {
    if (camera)
        *reinterpret_cast<std::int32_t*>(kCoopCameramanMain) = r.cameraman;
    player_initstate_hp_cur = r.hp;
    player_initstate_grip_cur = r.grip;
    gPlayerAttackPowerAccum = r.power;
    if (float* fw = coopFWork()) {
        fw[0x0B] = r.maxHp;
        fw[0x0C] = r.maxGrip;
    }
    std::memcpy(reinterpret_cast<void*>(kCoopHudA), r.hudA, kCoopHudASize);
    std::memcpy(reinterpret_cast<void*>(kCoopHudB), r.hudB, kCoopHudBSize);
    std::memcpy(reinterpret_cast<void*>(kCoopBeamA), r.beamA, kCoopBeamASize);
    std::memcpy(reinterpret_cast<void*>(kCoopBeamB), r.beamB, kCoopBeamBSize);
    std::memcpy(reinterpret_cast<void*>(kCoopWeapon), r.weapon, kCoopWeaponSize);
    std::memcpy(reinterpret_cast<void*>(kCoopSelect), r.select, kCoopSelectSize);
    std::memcpy(reinterpret_cast<void*>(kCoopAccCur), r.accCur, kCoopAccCurSize);
}

// A new player's beam starts idle: no emitters, voices, armed guards or reaction work of player 1's.
// Name invented: not in the binary
inline void coopIdleBeam(CoopRecord& r) {
    const auto zeroA = [&r](std::uintptr_t at, std::size_t n) { std::memset(r.beamA + (at - kCoopBeamA), 0, n); };
    const auto zeroB = [&r](std::uintptr_t at, std::size_t n) { std::memset(r.beamB + (at - kCoopBeamB), 0, n); };
    zeroA(cell::gamecore::swordSeCache, 0x10);                 // SE voice cache {pos, base, A, B}
    zeroA(cell::gamecore::swordFxBossActive, 0x64);            // the two arm guards, the 11 emitter pairs, their count
    zeroA(cell::gamecore::swordGlowParticle, 0x08);            // the glow-clear emitter pair
    zeroA(cell::gamecore::swordHoisting, 0x04);                // the hoist flag
    zeroB(cell::gamecore::scalarLerpChainWork, 0x08);          // reaction work: active, fade
    zeroB(cell::gamecore::scalarLerpChainWork + 0x60u, 0x10);  // its two emitter pairs
}

// The copy of the beam cell `cell` that belongs to `player`: the live cell while its context is live, else
// its record. Null outside the beam blocks or for an unregistered player.
// Name invented: not in the binary
inline std::uint32_t* coopBeamCell(int player, std::uint32_t cell) {
    namespace coop = ::kernel::platform::coop;
    if (player < 0 || player >= coop::kMaxPlayers || (player != 0 && coop::state().playerObj[player] == 0))
        return nullptr;
    const bool inA = cell >= kCoopBeamA && cell + 4u <= kCoopBeamA + kCoopBeamASize;
    const bool inB = cell >= kCoopBeamB && cell + 4u <= kCoopBeamB + kCoopBeamBSize;
    if (!inA && !inB)
        return nullptr;
    if (coop::state().active == player)
        return reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell));
    CoopRecord& r = coopRecords()[player];
    return reinterpret_cast<std::uint32_t*>(inA ? r.beamA + (cell - kCoopBeamA) : r.beamB + (cell - kCoopBeamB));
}

// The player whose beam owns emitter `handle`, booted with slot word `slot`: -1 when no player's copy
// holds it there (the emitter outlived its player's registration).
// Name invented: not in the binary
inline int coopEmitterOwner(std::uint32_t slot, std::uint32_t handle) {
    for (int p = 0; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        if (const std::uint32_t* c = coopBeamCell(p, slot); c != nullptr && *c == handle && handle != 0)
            return p;
    return -1;
}

// The main cameraman index moves only when a player other than 1 has a cameraman of their own.
// Name invented: not in the binary
inline void coopSwapCells(int from, int to) {
    CoopRecord(&r)[::kernel::platform::coop::kMaxPlayers] = coopRecords();
    bool camera = false;
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        camera = camera || r[p].ownCameraman;
    coopCapture(r[from], camera);
    coopApply(r[to], camera);
    ::kernel::platform::coop::swapOptions(from, to);
}

// A player's max HP and grip (F work 0x0B / 0x0C) for the session: kept when the player is unregistered and
// applied at every registration, so a respawn keeps them. New Game clears them; a co-op load sets them from
// the save's record.
struct CoopGrowth {
    bool set = false;
    float maxHp = 0.0f, maxGrip = 0.0f;
};
// Name invented: not in the binary
inline CoopGrowth (&coopGrowth()) [::kernel::platform::coop::kMaxPlayers] {
    static CoopGrowth s[::kernel::platform::coop::kMaxPlayers];
    return s;
}

// `player`'s max HP and grip now: the live cells while its context is live, its record while registered,
// else its kept growth; false when none of them is known.
// Name invented: not in the binary
inline bool coopMaxHpGrip(int player, float& maxHp, float& maxGrip) {
    namespace coop = ::kernel::platform::coop;
    if (player <= 0 || player >= coop::kMaxPlayers)
        return false;
    const float* fw = coopFWork();
    if (coop::state().playerObj[player] != 0) {
        if (coop::state().active == player) {
            if (fw == nullptr)
                return false;
            maxHp = fw[0x0B];
            maxGrip = fw[0x0C];
        } else {
            maxHp = coopRecords()[player].maxHp;
            maxGrip = coopRecords()[player].maxGrip;
        }
        return true;
    }
    const CoopGrowth& g = coopGrowth()[player];
    maxHp = g.maxHp;
    maxGrip = g.maxGrip;
    return g.set;
}

// A player's loadout (its SELECT bits) for the session, as its growth: kept when the player is unregistered and
// applied at every registration outside a time attack (which plays with the starting set, as player 1's
// omakeStatInit leaves it). New Game clears it; a co-op load sets it from the save's record.
struct CoopLoadout {
    bool set = false;
    std::uint8_t select[kCoopSelectSize] = {};
};
// Name invented: not in the binary
inline CoopLoadout (&coopLoadout()) [::kernel::platform::coop::kMaxPlayers] {
    static CoopLoadout s[::kernel::platform::coop::kMaxPlayers];
    return s;
}

// Name invented: not in the binary
inline bool coopTimeAttack() {
    return ::gstatTimeAttackMode() != 0;
}

// `player`'s SELECT bits now: the live cells while its context is live, its record while registered, its kept
// loadout, else player 1's live bits (what a registration would copy).
// Name invented: not in the binary
inline void coopSelectBits(int player, std::uint8_t* out) {
    namespace coop = ::kernel::platform::coop;
    const void* src = reinterpret_cast<const void*>(kCoopSelect);
    if (player > 0 && player < coop::kMaxPlayers && coop::state().active != player) {
        if (coop::state().playerObj[player] != 0)
            src = coopRecords()[player].select;
        else if (coopLoadout()[player].set && !coopTimeAttack())
            src = coopLoadout()[player].select;
    }
    std::memcpy(out, src, kCoopSelectSize);
}

// Name invented: not in the binary
inline bool coopSelectChk(const std::uint8_t* bits, std::int32_t id) {
    return id >= 0 && static_cast<std::size_t>(id >> 3) < kCoopSelectSize && ((bits[id >> 3] >> (id & 7)) & 1u) != 0;
}

int bossStatGetActiveBoss();  // boss/boss_state.h

// The set-A and set-B rows gStatLoadPlayerAccessories (RETAIL 0x401193D0) picks for `bits`, and their stages; the
// set-B terminator's stage is the active boss row's +0xB0 mantle (185 with none), as that body writes it.
struct CoopWear {
    std::uint32_t rowA = 0, rowB = 0;
    std::int32_t stageA = 0, stageB = 0;
    bool pack = false;   // online: another character than this machine's, made from the P2 pack
    bool dress = false;  // online: Mono's cloak, which only colours her dress (cloak_dress_backend.h)
};
// Name invented: not in the binary
inline CoopWear coopWearOf(const std::uint8_t* bits) {
    using ::kernel::ps2mem::ps2ptr;
    CoopWear w;
    std::uint32_t a = cell::gamecore::playerAccessorySetA;
    while (*ps2ptr<std::int32_t>(a) != 0 && !coopSelectChk(bits, *ps2ptr<std::int32_t>(a)))
        a += 16;
    std::uint32_t b = cell::gamecore::playerAccessorySetB;
    while (*ps2ptr<std::int32_t>(b) != 0 && !coopSelectChk(bits, *ps2ptr<std::int32_t>(b)))
        b += 16;
    w.rowA = a;
    w.rowB = b;
    w.stageA = ps2ptr<const ::gamecore::PlayerAccessoryEntry>(a)->stageCore;
    if (*ps2ptr<std::int32_t>(b) != 0) {
        w.stageB = ps2ptr<const ::gamecore::PlayerAccessoryEntry>(b)->stageCore;
    } else {
        const std::uint32_t boss = static_cast<std::uint32_t>(bossStatGetActiveBoss());
        ::gamecore::BossStatus* const bossObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss);
        w.stageB = boss != 0 ? static_cast<std::int32_t>(bossObj->accessorySets[2]) : 185;
    }
    return w;
}

// Name invented: not in the binary
inline void coopLogLoadout(int player, const char* why) {
    std::uint8_t bits[kCoopSelectSize];
    coopSelectBits(player, bits);
    char ids[160];
    int n = 0;
    ids[0] = '\0';
    for (std::int32_t id = 0; id < static_cast<std::int32_t>(kCoopSelectSize * 8) && n < 150; ++id)
        if (coopSelectChk(bits, id))
            n += std::snprintf(ids + n, sizeof ids - static_cast<std::size_t>(n), "%s%d", n ? "," : "", id);
    const CoopWear w = coopWearOf(bits);
    std::fprintf(stderr, "[coop-loadout] player %d %s: selected {%s}, mask stage %d, cloak stage %d, invisible %d\n",
                 player + 1, why, ids, w.stageA, w.stageB, coopSelectChk(bits, 7) ? 1 : 0);
}

// Player `player` (1 = player 2) is `playerObj`, riding `horseObj` (0: shares the faithful horse).
// Neither object may be in the faithful player / horse groups. Its record starts as a copy of the live
// cells. Call from player 0's context (outside player 2's threads). False when coop is off.
// Name invented: not in the binary
inline bool coopRegisterPlayer(int player, std::uint32_t playerObj, std::uint32_t horseObj) {
    namespace coop = ::kernel::platform::coop;
    coop::State& s = coop::state();
    if (!::kernel::platform::coopOn() || player <= 0 || player >= coop::kMaxPlayers || playerObj == 0 || s.active != 0)
        return false;
    if (s.playerObj[player] != 0)
        return false;
    if (s.tagCount + 2 > coop::kMaxTags)
        return false;
    CoopRecord& r = coopRecords()[player];
    r = CoopRecord{};
    coopCapture(r, true);
    coopIdleBeam(r);
    ::kernel::bindings::initCoopPlayerOptions(player);
    if (const CoopGrowth& g = coopGrowth()[player]; g.set) {
        r.maxHp = g.maxHp;
        r.maxGrip = g.maxGrip;
    }
    r.timeAttackSet = coopTimeAttack();
    if (const CoopLoadout& l = coopLoadout()[player]; l.set && !r.timeAttackSet)
        std::memcpy(r.select, l.select, kCoopSelectSize);
    {
        const CoopWear w = coopWearOf(r.select);
        std::memcpy(r.accCur, &w.rowA, 4);
        std::memcpy(r.accCur + 4, &w.rowB, 4);
    }
    s.playerObj[player] = playerObj;
    s.horseObj[player] = horseObj;
    s.tags[s.tagCount++] = {playerObj, player};
    if (horseObj != 0)
        s.tags[s.tagCount++] = {horseObj, player};
    s.swapCells = &coopSwapCells;
    if (coopGrowth()[player].set)
        std::fprintf(stderr, "[coop] player %d context: kept max HP %.1f grip %.1f\n", player + 1, r.maxHp, r.maxGrip);
    std::fprintf(stderr, "[coop] player %d context: obj 0x%08x horse 0x%08x\n", player + 1, playerObj, horseObj);
    // A thread that already ran did so as player 1: initializePlayerState would have refilled player
    // 1's HP and grip. The spawn's initstage only creates the threads; the scheduler starts them later.
    const auto& th = ::kernel::platform::getKernelPlatform().threading;
    for (int i = 1; i < ::kernel::platform::MAX_THREADS; ++i) {
        const auto& t = th.threads[i];
        if (t.inUse && t.started &&
            (t.psObj == static_cast<std::int32_t>(playerObj) ||
             (horseObj != 0 && t.psObj == static_cast<std::int32_t>(horseObj))))
            std::fprintf(stderr, "[coop] player %d context: obj 0x%08x ran as player 1 before it was registered\n",
                         player + 1, static_cast<std::uint32_t>(t.psObj));
    }
    return true;
}

// Runs another object's thread (a weapon, an arrow) as `player`. False when it cannot be tagged.
// Name invented: not in the binary
inline bool coopTagObject(std::uint32_t obj, int player) {
    namespace coop = ::kernel::platform::coop;
    coop::State& s = coop::state();
    if (obj == 0 || player <= 0 || player >= coop::kMaxPlayers || s.playerObj[player] == 0)
        return false;
    for (int i = 0; i < s.tagCount; ++i) {
        if (s.tags[i].obj == obj) {
            s.tags[i].player = player;
            return true;
        }
    }
    if (s.tagCount >= coop::kMaxTags) {
        std::fprintf(stderr, "[coop] tag 0x%08x to player %d refused: %d tags\n", obj, player + 1, s.tagCount);
        return false;
    }
    s.tags[s.tagCount++] = {obj, player};
    std::fprintf(stderr, "[coop] tag 0x%08x (type %u) to player %d\n", obj,
                 static_cast<unsigned>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type), player + 1);
    return true;
}

// Name invented: not in the binary
inline void coopUntagObject(std::uint32_t obj) {
    ::kernel::platform::coop::State& s = ::kernel::platform::coop::state();
    for (int i = 0; i < s.tagCount;) {
        if (s.tags[i].obj == obj)
            s.tags[i] = s.tags[--s.tagCount];
        else
            ++i;
    }
}

// A sword-beam emitter's release callback (releaseSharedResources, clearBossSearchCollisionEffectWork) runs
// in the context of the player whose beam booted the emitter: the callbacks write fixed cells that are per
// player. `list` is the callback's a1, the dying emitter + 0x124; the emitter's handle is 0x10 below it.
// Dropped when no player's copy holds the handle in `slot0` / `slot1`.
// Name invented: not in the binary
template <typename Fn>
inline void coopRunBeamRelease(std::uint32_t slot0, std::uint32_t slot1, std::int32_t list, Fn&& fn) {
    namespace coop = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn()) {
        fn();
        return;
    }
    const std::uint32_t handle = static_cast<std::uint32_t>(list) - 0x134u;
    int owner = coopEmitterOwner(slot0, handle);
    if (owner < 0 && slot1 != 0)
        owner = coopEmitterOwner(slot1, handle);
    if (owner < 0) {
        std::fprintf(stderr, "[coop-beam] release of emitter 0x%08x (slot 0x%08x) dropped: no player's beam holds it\n",
                     handle, slot0);
        return;
    }
    if (owner != coop::state().active)
        std::fprintf(stderr, "[coop-beam] release of emitter 0x%08x runs as player %d\n", handle, owner + 1);
    const coop::Scope scope(owner);
    fn();
}

// Tags `obj` (a weapon, an arrow, a fiber) to the player whose context is live, when that is not player 1.
// Name invented: not in the binary
inline void coopTagToActive(std::uint32_t obj) {
    if (const int p = ::kernel::platform::coop::activePlayer(); p != 0 && obj != 0)
        coopTagObject(obj, p);
}

// Runs `fn` once in every registered player's context (player 1 alone with coop off or nobody registered).
// Name invented: not in the binary
template <typename Fn> inline void coopForEachPlayer(Fn&& fn) {
    namespace coop = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn() || coop::state().active != 0) {
        fn(0);
        return;
    }
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        if (p != 0 && coop::state().playerObj[p] == 0)
            continue;
        const coop::Scope scope(p);
        fn(p);
    }
}

// Phase 3: `player`'s own cameraman slot in the cameraman manager (-1: share player 0's).
// Name invented: not in the binary
inline void coopSetCameraman(int player, std::int32_t index) {
    if (player <= 0 || player >= ::kernel::platform::coop::kMaxPlayers)
        return;
    CoopRecord& r = coopRecords()[player];
    r.ownCameraman = index >= 0;
    r.cameraman = index;
}

// Drops `player` and every object tagged to it. Call from player 0's context, before its objects are
// deleted.
// Name invented: not in the binary
inline void coopUnregisterPlayer(int player) {
    namespace coop = ::kernel::platform::coop;
    coop::State& s = coop::state();
    if (player <= 0 || player >= coop::kMaxPlayers || s.playerObj[player] == 0)
        return;
    if (s.active != 0) {
        std::fprintf(stderr, "[coop] player %d context: unregister refused inside player %d's context\n", player + 1,
                     s.active + 1);
        return;
    }
    std::fprintf(stderr, "[coop] player %d context: released obj 0x%08x\n", player + 1, s.playerObj[player]);
    for (int i = 0; i < s.tagCount;) {
        if (s.tags[i].player == player)
            s.tags[i] = s.tags[--s.tagCount];
        else
            ++i;
    }
    s.playerObj[player] = 0;
    s.horseObj[player] = 0;
    coopGrowth()[player] = {true, coopRecords()[player].maxHp, coopRecords()[player].maxGrip};
    if (!coopRecords()[player].timeAttackSet) {
        coopLoadout()[player].set = true;
        std::memcpy(coopLoadout()[player].select, coopRecords()[player].select, kCoopSelectSize);
    }
    coopRecords()[player] = CoopRecord{};
    bool any = false;
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        any = any || s.playerObj[p] != 0;
    if (!any)
        s.swapCells = nullptr;
}

// Keeps `player` registered as exactly {playerObj, horseObj}: re-registers when either changed (a
// respawn) and unregisters when playerObj is 0. Call from player 0's context.
// Name invented: not in the binary
inline bool coopSyncPlayer(int player, std::uint32_t playerObj, std::uint32_t horseObj) {
    namespace coop = ::kernel::platform::coop;
    const coop::State& s = coop::state();
    if (player <= 0 || player >= coop::kMaxPlayers)
        return false;
    if (s.playerObj[player] == playerObj && s.horseObj[player] == horseObj)
        return playerObj != 0;
    coopUnregisterPlayer(player);
    return playerObj != 0 && coopRegisterPlayer(player, playerObj, horseObj);
}

}  // namespace gamecore
