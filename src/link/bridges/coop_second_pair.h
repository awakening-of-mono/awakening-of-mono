// Co-op second pair (PC upgrade, setting coop; no PS2 equivalent): P2's Wander and Agro are the
// binary's own layout creates run a second time over the resident player and horse stages.
// loadObj's _GameObject arm caches its create in the GameObject inner +8, and every dependent
// (head, body, mantle, the horse's alias) binds to the handle in its parent's cell, so the cells are
// cleared or pointed at P2 around the second initstage and restored after it: the faithful code
// (restart teardown, backstage save, the player and horse groups) only ever sees P1.
// When P2 plays another character, P2 and its
// accessories are the borrowed stage's create from the P2 pack instead, with GameObjects of their own.
#pragma once
#include "../../kernel/memory/heap_link.h"
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"  // coopSyncPlayer / coopUnregisterPlayer
#include "../../gamecore/ui/achievements_backend.h"
#include "../../kernel/isys/strhash_resolve.h"     // kernel::xff2sym::resolveExternal / MakeStrHashValue
#include "../../kernel/isys/xff_import_backend.h"  // kernel::xff_import::resolveImport / rd32
#include "../../kernel/memory/malloc_alloc_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../gamecore/stage/stage_data_struct.h"
#include "../../gamecore/gamestat/player_accessory_entry_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);

namespace manager {
inline int& coopMenuOwner();  // input/coop_pad_merge_backend.h
}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // collision/clip_collision_direct_callback.h
void ForceUnparentLayoutObj(std::int32_t obj);       // geometry/force_unparent_layout_obj.h
}  // namespace manager

namespace gamecore {
inline std::int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h
inline std::int32_t GAMEUTIL_get_horse_obj();
inline std::uint32_t* gcGetStageData(int stageNumber);  // stage/stage_manager.h
void unloadObj(int objHandle);                          // stage/stage_layout_geometry_pointer.h
void initstage(std::uint64_t layoutId, std::uint64_t stageDataId, std::uint64_t areaIndex, std::uint64_t unusedArg4,
               std::uint64_t visFlag, int teardown);  // boss/boss_stage_init.h
inline void stagemanager_loadstagecore(uint64_t param1, uint64_t param2, uint64_t param3,
                                       uint64_t param4);  // stage/stage_manager.h
inline void stagemanager_unloadstagecore(uint64_t param);
inline int32_t SeamlessStageLoadComplete();  // stage/seamless_stage_load.h
inline void forceMoveObjToPos(uint64_t obj, uint64_t geometry,
                              uint64_t pos);  // collision/force_move_obj_to_pos.h
extern int DldSysUndefSymbol;
int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);                                           // ai/ai_judge_predicates.h
inline void parseHydeObject(void* p1, uint32_t records, int count, void* p4, int mode);  // player/hyde_object.h
void nico_hydePlayerByMagireManteau(void* playerObj, void* hide);                        // player/hyde_object.h
inline void _omakeGetFlagSet(int32_t id);                                                // gamestat/game_flags.h
void _omakeSelectFlagSet(int flagId);  // gameflow/st_opflow_script_thread_entries.h

namespace coop_detail {

using ::kernel::ps2mem::ps2ptr;

inline bool enabled() {
    return ::kernel::platform::coopOn();
}

// Online, and P2 is not from the P2 pack: its pair, as every other player's, is there while that player is.
inline bool mixedCharacters();  // link/bridges/coop_character.h: P2 plays from the pack
inline bool remoteSlot(int slot) {
    return ::kernel::platform::coop::isRemote(slot) && (slot != 1 || !mixedCharacters());
}

// Online: the P1 object the game's state loop last started play with; 0 while P1 is being rebuilt.
inline std::int32_t& remotePlay() {
    static std::int32_t player1 = 0;
    return player1;
}

struct Pair {
    std::int32_t player1 = 0, horse1 = 0;  // the P1 objects this pair was built against
    std::int32_t player = 0, horse = 0;
    std::vector<std::int32_t> objects;  // every create, in creation order
    std::vector<std::int32_t> stages;
    std::uint32_t playerGroup = 0, horseGroup = 0;
    std::int32_t whiteStage = 0;  // horse 2's coat stage while this bridge holds a reference on it
    std::int32_t packStage = 0;   // the P2 pack's stage while this bridge holds a reference on it
    std::int32_t partsStage = 0;  // skins: the P2 parts pack's stage while this bridge holds a reference on it
    // The player and accessory stages' GameObject cells with P1's and P2's creates, for P2's near-clip hide.
    struct HandleCell {
        std::uint32_t cell, p1, p2;
    };
    std::vector<HandleCell> hideCells;
    bool fromPack = false;  // online: this player's body is an instance of the pack's
    // P2 from the pack: the pack's own PlayerHydeObjList, which names the pack's GameObjects.
    std::uint32_t packHideList = 0;
    // P2's own wear: the mask and
    // cloak stages its accessories were made from, those this bridge holds a reference on, and each GameObject
    // cell with the handle P2's create left in it (pointed at P2 around a hide call).
    std::int32_t wearA = 0, wearB = 0;
    std::vector<std::int32_t> ownStages;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> cells;
    bool hidden = false;
};

// By co-op slot: 1 is P2's. Online every other player's pair is made here too (spawnRemote).
inline Pair& pair(int slot = 1) {
    static Pair p[::kernel::platform::coop::kMaxPlayers];
    return p[slot];
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}

// The packed-reference decode loadObj and initlayout use: base = *(ref - (tag & 0x3FFFF)).
inline std::uint32_t refBase(std::uint32_t ref) {
    const std::uint32_t tag = rd(ref);
    const std::uint32_t base =
        (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0 ? rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask)) : 0u;
    return (base == static_cast<std::uint32_t>(DldSysUndefSymbol)) ? 0u : base;
}
inline std::uint32_t refEntry(std::uint32_t ref) {
    const std::uint32_t base = refBase(ref);
    if (base == 0)
        return 0;
    return rd(base + 16u) + ((rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                rd(rd(base + 8u) + 12u);
}

struct Element {
    std::uint32_t at;    // the 0x4C-byte layout element
    std::uint32_t cell;  // its GameObject inner +8 (the cached handle)
};

// initstage's layoutData decode followed by initlayout's element table decode. Empty unless the
// stage is resident (refcount sd+0x10 non-zero), or, with `released`, still loaded after its last
// reference went (stagemanager_unloadstagecore, before its segment unload).
inline std::vector<Element> elementsOf(std::int32_t stage, bool released = false) {
    std::vector<Element> out;
    const std::uint32_t sd = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(gcGetStageData(stage)));
    if (stage <= 0 || sd == 0 || (!released && ps2ptr<const ::gamecore::StageData>(sd)->refCount == 0))
        return out;
    const std::uint32_t layoutData = refEntry(sd + 4u);
    if (layoutData == 0)
        return out;
    const std::uint32_t node = refBase(layoutData);
    if (node == 0)
        return out;
    const std::int32_t count = static_cast<std::int32_t>(rd(node + 0xCu));
    const std::uint32_t first = refEntry(layoutData);
    for (std::int32_t i = 0; i < count && first != 0; ++i) {
        const std::uint32_t at = first + static_cast<std::uint32_t>(i) * 0x4Cu;
        const std::uint32_t def = refBase(at + 4u);
        if (def == 0 || static_cast<std::int32_t>(rd(def + 8u)) != loadObjClassValue("_GameObject"))
            continue;
        const std::uint32_t inner = rd(def + 0x10u);
        if (inner != 0)
            out.push_back({at, inner + 8u});
    }
    return out;
}

// Free bytes in rootPtn's top-level block chain (the walk partitionDumpRecursive does).
inline std::uint32_t rootFree() {
    std::uint32_t total = 0, prev = 0;
    std::uint32_t block =
        (ps2ptr<const ::kernel::MallocPtn>(static_cast<std::uint32_t>(::kernel::rootPtn))->firstBlock &
         ::kernel::kMallocWordMask)
        << 2;
    for (int guard = 0; block != 0 && block > prev && guard < 200000; ++guard) {
        const ::kernel::MallocAlloc* const alloc = ps2ptr<const ::kernel::MallocAlloc>(block);
        if (((alloc->prevAllocAndFlags >> 24) & 1u) == 0)
            total += ::kernel::heaplink::lnkAddr(alloc->size);
        prev = block;
        block = ::kernel::heaplink::lnkAddr(alloc->nextAlloc);
    }
    return total;
}

// A segment against the collision group the AI's ground and wall probes walk (0x4022C720),
// characters skipped (AI_JudgeNotCharaObjFunc). True on a hit, whose point goes to `hit`.
inline bool probe(const float* from, const float* to, float* hit) {
    static const std::uintptr_t buf = ::kernel::ps2mem::createPartition(0x80, 0x10);
    float* const out = reinterpret_cast<float*>(buf);  // the 0x50-byte record, its point at +0x40
    float* const a = reinterpret_cast<float*>(buf + 0x50u);
    float* const b = reinterpret_cast<float*>(buf + 0x60u);
    std::memset(out, 0, 0x50);
    for (int i = 0; i < 3; ++i)
        a[i] = from[i], b[i] = to[i];
    a[3] = b[3] = 1.0f;
    const bool h = ::manager::ClipCollisionDirectCallBack(
                       reinterpret_cast<std::int32_t*>(out), a, b,
                       static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
                       reinterpret_cast<std::int32_t (*)(void*, void*)>(&AI_JudgeNotCharaObjFunc), nullptr, nullptr,
                       nullptr, nullptr) != 0;
    if (h && hit != nullptr)
        for (int i = 0; i < 3; ++i)
            hit[i] = out[0x10 + i];
    return h;
}

// Places `obj` `dist` from `anchor` (layout class +0x134 position, +0x13C orientation) on the anchor's
// `side` (+1 its right, -1 its left), or failing that behind it or diagonally: the first bearing whose
// line from the anchor at chest height is clear and which has ground below, set on that ground. `force`
// moves it with forceMoveObjToPos instead (unparented, and this context's main camera reset behind it).
inline bool placeBeside(std::int32_t anchor, std::int32_t obj, float dist, float side, bool force = false) {
    if (anchor == 0 || obj == 0)
        return false;
    const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(anchor)))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->posPtr.addr == 0 || lcObj->quatPtr.addr == 0)
        return false;
    const float* p = ps2ptr<float>(lcObj->posPtr.addr);
    const float* q = ps2ptr<float>(lcObj->quatPtr.addr);
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float right[3] = {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)};
    const float fwd[3] = {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)};
    // (right, forward) weights of the bearings tried, in order.
    static const float kBearings[][2] = {
        {1, 0}, {-1, 0}, {0, -1}, {0.7071f, -0.7071f}, {-0.7071f, -0.7071f}, {0.7071f, 0.7071f}, {-0.7071f, 0.7071f},
        {0, 1}};
    alignas(16) float pos[4] = {p[0] + side * dist * right[0], p[1], p[2] + side * dist * right[2], 1.0f};
    // The anchor's height over its own ground, kept at the new spot.
    float lift = 0.0f;
    {
        const float top[3] = {p[0], p[1] + 1.5f, p[2]}, bottom[3] = {p[0], p[1] - 3.0f, p[2]};
        float ground[3];
        if (probe(top, bottom, ground))
            lift = p[1] - ground[1];
    }
    int chosen = -1;
    for (int i = 0; i < 8 && chosen < 0; ++i) {
        const float r = side * kBearings[i][0] * dist, f = kBearings[i][1] * dist;
        const float c[3] = {p[0] + r * right[0] + f * fwd[0], p[1], p[2] + r * right[2] + f * fwd[2]};
        const float chestA[3] = {p[0], p[1] + 1.0f, p[2]}, chestB[3] = {c[0], c[1] + 1.0f, c[2]};
        if (probe(chestA, chestB, nullptr))
            continue;
        const float top[3] = {c[0], c[1] + 1.5f, c[2]}, bottom[3] = {c[0], c[1] - 3.0f, c[2]};
        float ground[3];
        if (!probe(top, bottom, ground))
            continue;
        pos[0] = c[0], pos[1] = ground[1] + lift, pos[2] = c[2];
        chosen = i;
    }
    alignas(16) float quat[4] = {x, y, z, w};
    if (force)
        forceMoveObjToPos(static_cast<std::uint32_t>(obj), reinterpret_cast<std::uintptr_t>(quat),
                          reinterpret_cast<std::uintptr_t>(pos));
    else
        DebugSetObjectGeometry(static_cast<std::uint32_t>(obj), quat, pos);
    SDL_Log("[coop] place 0x%08x %.1f beside 0x%08x: anchor (%.2f %.2f %.2f) -> (%.2f %.2f %.2f), bearing %d, "
            "lift %.2f",
            static_cast<std::uint32_t>(obj), dist, static_cast<std::uint32_t>(anchor), p[0], p[1], p[2], pos[0], pos[1],
            pos[2], chosen, lift);
    return true;
}

// A teleport of P1 or P1's horse noted by DebugSetObjectGeometry, not yet followed by P2 and horse 2.
struct Regroup {
    bool player = false, horse = false;
    bool placing = false;  // the regroup's own moves are not noted
    // A colossus fight started by bossStatStartDemo: the player whose context ran it (-1: none pending),
    // whether it moved that player's horse, and whether the boot demo has held play yet.
    int fightStarter = -1;
    bool fightHorse = false, fightHeld = false;
    int fightFrames = 0;
};

// HOST CHOICE: a boot that holds no play within this many frames had no intro; the regroup then runs.
inline constexpr int kFightHoldWaitFrames = 300;

inline Regroup& regroup() {
    static Regroup r;
    return r;
}

// The game holds play: paused (gcGlobalVar+0x1AC), __gameMode bit 0, or `black` and a near-black screen.
// The demo bars are not a hold: they are still retracting for a while after play resumes.
inline bool held(bool black) {
    const std::int32_t paused = gcGlobal()->pauseGame;
    const std::int32_t gameMode = ::__gameMode();
    const float fade = screenFadeValue();
    return paused != 0 || (gameMode & 1) != 0 || (black && fade >= 0.9f);
}

// P2's game camera reset behind P2, as forceMoveObjToPos resets the main one after a move: in P2's context
// the main cameraman is P2's. Skipped until P2's cameraman is its own (a respawn's retarget resets it).
inline bool resetSecondCamera() {
    if (::kernel::platform::coop::playerObject(1) == 0 || !coopRecords()[1].ownCameraman)
        return false;
    const ::kernel::platform::coop::Scope scope(1);
    ::reset_game_camera(static_cast<char*>(::get_game_camera(get_main_cameraman())));
    return true;
}

inline void despawn(const char* why, std::int32_t unloading = 0, int slot = 1) {
    Pair& p = pair(slot);
    if (p.objects.empty())
        return;
    if (remoteSlot(slot) && p.player != 0)
        nico_deletePlayerParachute(static_cast<std::uint32_t>(p.player));
    // Each of P2's objects shares its GameObject entry with P1's (layout class +0x1A4), and its delete
    // (FlushLayoutObjImmediate) clears that entry's cached handle, which is P1's: without it, the stage's
    // deleteGameObject skips P1's object, the segment goes, and the next draw clips a freed model.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> cells;
    for (const std::int32_t s : p.stages)
        for (const Element& e : elementsOf(s, true))
            if (std::find(p.objects.begin(), p.objects.end(), static_cast<std::int32_t>(rd(e.cell))) == p.objects.end())
                cells.emplace_back(e.cell, rd(e.cell));
    // P2's weapons (script layout objects tagged to P2 by SCRSetupWeaponPlayer) hang on P2's skeleton: they go
    // with it, or the next draw clips a weapon whose parent is freed.
    {
        const ::kernel::platform::coop::State& cs = ::kernel::platform::coop::state();
        std::vector<std::int32_t> weapons;
        for (int i = 0; i < cs.tagCount; ++i) {
            const std::uint32_t o = cs.tags[i].obj;
            if (cs.tags[i].player == slot && o != cs.playerObj[slot] && o != cs.horseObj[slot] &&
                ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLayoutObj)
                weapons.push_back(static_cast<std::int32_t>(o));
        }
        for (const std::int32_t w : weapons)
            unloadObj(w);
        if (!weapons.empty())
            SDL_Log("[coop] despawn: %zu weapon object(s) of P%d go with it", weapons.size(), slot + 1);
    }
    coopUnregisterPlayer(slot);  // the per-player context lets go before the objects do
    for (auto it = p.objects.rbegin(); it != p.objects.rend(); ++it)
        unloadObj(*it);
    int restored = 0;
    for (const auto& [cell, handle] : cells)
        if (rd(cell) != handle) {
            *ps2ptr<std::uint32_t>(cell) = handle;
            ++restored;
        }
    if (restored != 0)
        SDL_Log("[coop] despawn: %d GameObject handle(s) of P1 kept", restored);
    if (p.whiteStage != 0)
        for (const Element& e : elementsOf(p.whiteStage))
            *ps2ptr<std::uint32_t>(e.cell) = 0;
    if (p.player != 0)
        ::kernel::isysDeleteGroupWithLinkParam(p.player, static_cast<std::int32_t>(p.playerGroup), 0, 0);
    if (p.horse != 0)
        ::kernel::isysDeleteGroupWithLinkParam(p.horse, static_cast<std::int32_t>(p.horseGroup), 0, 0);
    SDL_Log("[coop] despawn (%s): %zu objects, P%d=0x%08x horse%d=0x%08x", why, p.objects.size(), slot + 1,
            static_cast<std::uint32_t>(p.player), slot + 1, static_cast<std::uint32_t>(p.horse));
    const std::uint32_t pg = p.playerGroup, hg = p.horseGroup;
    const std::int32_t ws = p.whiteStage, pack = p.packStage, parts = p.partsStage;
    const std::vector<std::int32_t> own = p.ownStages;
    p = Pair{};
    p.playerGroup = pg;
    p.horseGroup = hg;
    p.whiteStage = ws;
    // The pack's segment goes with P2 (its objects are gone; its GameObjects' cells are cleared), unless its
    // own last reference is what is going now. The parts pack goes first, as P1's parts go before the player.
    if (parts != 0 && parts != unloading)
        stagemanager_unloadstagecore(static_cast<std::uint64_t>(parts));
    if (pack != 0 && pack != unloading)
        stagemanager_unloadstagecore(static_cast<std::uint64_t>(pack));
    for (const std::int32_t s : own)
        if (s != unloading)
            stagemanager_unloadstagecore(static_cast<std::uint64_t>(s));
}

// skins: horse 2's coat as the two-player popup chose it (agro_coat::Coat numbers: 0 Normal, 1 Brown, 2 White, 3 the ICO
// mark), only ever an earned one; -1: none chosen, horse 2 rides Normal.
inline int& secondCoat() {
    static int c = -1;
    return c;
}

extern "C" std::uint32_t SH_HorseTypeDEFAULT[10];

// The chara stage of coat `c` (as secondCoat): SH_HorseTypeDEFAULT's row whose select id is the coat's (omake 9 Brown,
// 8 White, 10 the ICO mark), row 0 for Normal, as the horse loaders scan it. 0 when the table is not resident.
inline std::int32_t coatHorseStage(int c) {
    const std::uint32_t id = c == 1 ? 9u : c == 2 ? 8u : c == 3 ? 10u : 0u;
    const std::int32_t rows = static_cast<std::int32_t>(SH_HorseTypeDEFAULT[3]);
    const std::uint32_t base = SH_HorseTypeDEFAULT[4];
    if (base == 0)
        return 0;
    if (id == 0)
        return static_cast<std::int32_t>(rd(base));
    for (std::int32_t i = 0; i < rows - 1; ++i) {
        const std::uint32_t entry = base + 20u + 20u * static_cast<std::uint32_t>(i);
        if (rd(entry + 4u) == id)
            return static_cast<std::int32_t>(rd(entry));
    }
    return 0;
}

// One initstage over a resident stage with the listed cells cleared; returns the new handles.
inline std::vector<std::int32_t> instance(std::int32_t stage, const std::vector<Element>& elems) {
    std::vector<std::int32_t> made;
    for (const Element& e : elems)
        *ps2ptr<std::uint32_t>(e.cell) = 0;
    initstage(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(stage), ~0ull, ~0ull, 0, 0);
    for (const Element& e : elems)
        if (const std::uint32_t h = rd(e.cell); h != 0)
            made.push_back(static_cast<std::int32_t>(h));
    return made;
}

// The stage whose group holds the P2 pack (HOME_E3_DEMO: no code or data loads it in the retail game) and
// that group.
inline constexpr std::int32_t kPackStage = 5, kPackGroup = 3;
// skins: the parts pack's stage and group (HOME_BOSS02_CA_DEMO, an alternate shrine cut nothing loads).
// With skins on, P2's player is the pack stage's create and its mantle,
// head and body the parts stage's, so a look or a hunt level reloads the parts only, as P1's 183-185 reload.
inline constexpr std::int32_t kPartsStage = 28, kPartsGroup = 24;
inline bool splitParts();        // the same: the parts are the parts pack's
inline void partsBeforeSpawn();  // the same: the parts pack of P2's look and the hunt level, in group 24

// A new pair's player and horse go from the game's player and horse groups to the pair's own.
inline void ownGroups(Pair& next) {
    if (next.playerGroup == 0) {
        next.playerGroup = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
        next.horseGroup = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
        ::kernel::isysInitGroup(static_cast<std::int32_t>(next.playerGroup));
        ::kernel::isysInitGroup(static_cast<std::int32_t>(next.horseGroup));
    }
    if (next.player != 0) {
        ::kernel::isysDeleteGroupWithLinkParam(
            next.player, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), 0, 0);
        ::kernel::isysAddGroupWithLinkParam(next.player, static_cast<std::int32_t>(next.playerGroup), 0, 0);
    }
    if (next.horse != 0) {
        ::kernel::isysDeleteGroupWithLinkParam(
            next.horse, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)), 0, 0);
        ::kernel::isysAddGroupWithLinkParam(next.horse, static_cast<std::int32_t>(next.horseGroup), 0, 0);
    }
}

// Online: another player's Wander and horse in co-op slot `slot`, a further create over the stages P1 has loaded, so
// they look like P1's. It loads nothing and never yields, so it can be made in any frame the game drives play.
// The pack holds the player, then what hangs on it in one stage: the mantle, the head and the body, as many elements each
// as this machine's stages of them. A cloak takes the mantle's place.
inline bool spawnRemote(int slot, const CoopWear& wear) {
    Pair& p = pair(slot);
    Pair next;
    next.playerGroup = p.playerGroup;
    next.horseGroup = p.horseGroup;
    next.player1 = GAMEUTIL_get_player_obj();
    next.horse1 = GAMEUTIL_get_horse_obj();
    const std::int32_t playerStage = static_cast<std::int32_t>(rd(cell::gamecore::playerCharaStage));
    const std::int32_t horseStage = static_cast<std::int32_t>(rd(cell::gamecore::currentHorseCharaId));
    const auto cellOf = [](std::int32_t stage, std::int32_t obj) {
        for (const Element& e : elementsOf(stage))
            if (obj != 0 && static_cast<std::int32_t>(rd(e.cell)) == obj)
                return e.cell;
        return std::uint32_t{0};
    };
    const std::uint32_t playerCell = cellOf(playerStage, next.player1);
    const std::uint32_t horseCell = cellOf(horseStage, next.horse1);
    if (playerCell == 0)
        return false;
    const std::int32_t head = static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageH));
    const std::int32_t body = static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageB));
    const std::int32_t bodyStage = wear.pack ? kPackStage : playerStage;
    std::size_t mantleFrom = 0, mantleTo = 0;
    if (wear.pack) {
        const std::size_t all = elementsOf(kPackStage).size();
        const std::size_t rest = elementsOf(head).size() + elementsOf(body).size();
        if (all == 0)
            return false;
        mantleFrom = elementsOf(playerStage).size();
        mantleTo = wear.stageB != 0 && all > rest ? all - rest : mantleFrom;
        next.packHideList = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListPlayerHydeList_P2");
    }
    next.fromPack = wear.pack;
    next.stages = {bodyStage};
    next.wearA = wear.stageA;
    next.wearB = wear.stageB;
    next.stages.push_back(wear.stageA);
    if (!wear.dress)
        next.stages.push_back(wear.stageB);
    if (!wear.pack) {
        next.stages.push_back(head);
        next.stages.push_back(body);
    }
    if (horseCell != 0)
        next.stages.push_back(horseStage);
    next.stages.erase(std::remove_if(next.stages.begin(), next.stages.end(), [](std::int32_t s) { return s <= 0; }),
                      next.stages.end());

    std::vector<std::pair<std::uint32_t, std::uint32_t>> saved;
    const auto keep = [&](std::uint32_t a) { saved.emplace_back(a, rd(a)); };
    for (std::uint32_t a = cell::gamecore::initStageLayoutId; a <= cell::gamecore::initStageParam6; a += 4)
        keep(a);
    for (const std::int32_t s : next.stages)
        for (const Element& e : elementsOf(s)) {
            keep(e.at + 0x48u);
            keep(e.cell);
        }
    keep(playerCell);
    const std::uint32_t freeBefore = rootFree();
    for (const std::int32_t s : next.stages) {
        const std::vector<Element> elems = elementsOf(s);
        std::vector<std::uint32_t> before;
        for (const Element& e : elems)
            before.push_back(rd(e.cell));
        if (next.player != 0)
            *ps2ptr<std::uint32_t>(playerCell) = static_cast<std::uint32_t>(next.player);
        std::vector<std::int32_t> made = instance(s, elems);
        if (s == kPackStage)
            for (std::size_t i = mantleFrom; i < mantleTo && i < elems.size(); ++i)
                if (const std::int32_t h = static_cast<std::int32_t>(rd(elems[i].cell)); h != 0) {
                    made.erase(std::remove(made.begin(), made.end(), h), made.end());
                    unloadObj(h);
                    *ps2ptr<std::uint32_t>(elems[i].cell) = 0;
                }
        next.objects.insert(next.objects.end(), made.begin(), made.end());
        for (std::size_t i = 0; i < elems.size(); ++i)
            if (const std::uint32_t h = rd(elems[i].cell); before[i] != 0 && h != 0 && h != before[i])
                next.hideCells.push_back({elems[i].cell, before[i], h});
        if (s == bodyStage)
            next.player = static_cast<std::int32_t>(rd(wear.pack ? elems.front().cell : playerCell));
        else if (s == horseStage)
            next.horse = static_cast<std::int32_t>(rd(horseCell));
        if (s != horseStage)
            for (const Element& e : elems)
                next.cells.emplace_back(e.cell, rd(e.cell));
    }
    for (auto it = saved.rbegin(); it != saved.rend(); ++it)
        *ps2ptr<std::uint32_t>(it->first) = it->second;
    // What the pack leaves to the resident player's stage (its motions) goes with that stage, so this player does too.
    if (wear.pack)
        next.stages.push_back(playerStage);
    // An object that goes keeps its place for a checkpoint under its GameObject, which these share with P1's: P1's place
    // at that moment would take the one a restart puts P1 back to.
    for (const std::int32_t obj : next.objects)
        if (::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
            lc != nullptr)
            lc->saveGeoFunc = 0;
    ownGroups(next);
    p = next;
    SDL_Log("[coop] spawn: remote player %d 0x%08x horse 0x%08x, %zu objects%s, %u bytes", slot + 1,
            static_cast<std::uint32_t>(p.player), static_cast<std::uint32_t>(p.horse), p.objects.size(),
            p.fromPack ? " from the pack" : "", freeBefore - rootFree());
    return p.player != 0;
}

inline void spawn() {
    Pair& p = pair();
    const std::int32_t player1 = GAMEUTIL_get_player_obj();
    const std::int32_t horse1 = GAMEUTIL_get_horse_obj();
    if (player1 == 0)
        return;

    std::vector<std::int32_t> accessories;
    for (const std::uint32_t cur : {cell::gamecore::playerAccessoryCurA, cell::gamecore::playerAccessoryCurB})
        if (const std::uint32_t entry = rd(cur); entry != 0)
            accessories.push_back(static_cast<std::int32_t>(rd(entry + 4u)));
    accessories.push_back(static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageH)));  // head
    accessories.push_back(static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageB)));  // body
    const std::int32_t playerStage = static_cast<std::int32_t>(rd(cell::gamecore::playerCharaStage));
    const std::int32_t horseStage = static_cast<std::int32_t>(rd(cell::gamecore::currentHorseCharaId));

    const std::vector<Element> playerElems = elementsOf(playerStage);
    std::uint32_t playerCell = 0;
    for (const Element& e : playerElems)
        if (static_cast<std::int32_t>(rd(e.cell)) == player1)
            playerCell = e.cell;
    if (playerCell == 0) {
        SDL_Log("[coop] spawn skipped: P1 0x%08x is not stage %d's create", static_cast<std::uint32_t>(player1),
                playerStage);
        return;
    }

    // Horse 2's coat is its own stage, loaded beside P1's, so the binary's initstage of it creates horse 2 and its
    // alias. Done before any cell below is swapped, as the segment load yields.
    std::int32_t horseIndex = -1;
    {
        const std::vector<Element> horseElems = elementsOf(horseStage);
        for (std::size_t i = 0; i < horseElems.size(); ++i)
            if (static_cast<std::int32_t>(rd(horseElems[i].cell)) == horse1)
                horseIndex = static_cast<std::int32_t>(i);
    }
    const std::uint32_t freeBefore = rootFree();
    // Horse 2 rides Normal unless skins is on and the two-player popup chose an earned coat (user, 2026-11-19); a
    // second instance of P1's stage when P1 rides the same coat.
    const int coat = ::kernel::platform::skins() && secondCoat() > 0 ? secondCoat() : 0;
    const std::int32_t white = coatHorseStage(coat);
    std::vector<std::int32_t> whiteMade;
    std::int32_t whiteHorse = 0;
    if (horseIndex >= 0 && white > 0 && white != horseStage) {
        if (elementsOf(white).empty()) {
            if (const std::int32_t held = p.whiteStage; held != 0 && held != white) {
                p.whiteStage = 0;
                stagemanager_unloadstagecore(static_cast<std::uint64_t>(held));
            }
            stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(white),
                                       ~0ull, 0);
            p.whiteStage = white;
            for (const Element& e : elementsOf(white))
                if (const std::uint32_t h = rd(e.cell); h != 0)
                    whiteMade.push_back(static_cast<std::int32_t>(h));
        } else {
            whiteMade = instance(white, elementsOf(white));
        }
        const std::vector<Element> whiteElems = elementsOf(white);
        if (static_cast<std::size_t>(horseIndex) < whiteElems.size())
            whiteHorse = static_cast<std::int32_t>(rd(whiteElems[horseIndex].cell));
        if (whiteHorse == 0) {
            for (const std::int32_t h : whiteMade)
                unloadObj(h);
            whiteMade.clear();
        }
        SDL_Log("[coop] horse2 coat: stage %d (P1 %d), %zu objects, horse 0x%08x", white, horseStage, whiteMade.size(),
                static_cast<std::uint32_t>(whiteHorse));
    }

    // P2's character: the pack's stage creates P2 (its first element) and its accessories, bound to it through
    // the pack's own GameObjects; P1's cells are untouched. Loaded here, before any cell below is saved, as
    // the segment load yields. Only the player stage is P2's to follow (a P1 rebuild unloads it; the
    // accessory swaps after a kill leave P2 alone).
    const bool fromPack = mixedCharacters();
    const bool split = fromPack && splitParts();
    if (split && elementsOf(kPartsStage).empty())
        partsBeforeSpawn();
    if (fromPack && elementsOf(kPackStage).empty())
        stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn),
                                   static_cast<std::uint64_t>(kPackStage), ~0ull, 0);
    if (split && elementsOf(kPartsStage).empty())
        stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn),
                                   static_cast<std::uint64_t>(kPartsStage), ~0ull, 0);

    // P2 wears its own mask and cloak (its SELECT bits): a stage P1 does not hold is loaded with a reference of
    // P2's own; the load's create binds to P1's handle, so it goes at once and P2's instance is made below.
    std::int32_t wearA = 0, wearB = 0;
    std::vector<std::int32_t> ownStages;
    if (!fromPack) {
        std::uint8_t bits[kCoopSelectSize];
        coopSelectBits(1, bits);
        const CoopWear w = coopWearOf(bits);
        wearA = w.stageA;
        wearB = w.stageB;
        const std::uint32_t curA = rd(cell::gamecore::playerAccessoryCurA);
        const std::uint32_t curB = rd(cell::gamecore::playerAccessoryCurB);
        const std::int32_t p1A = curA != 0 ? static_cast<std::int32_t>(rd(curA + 4u)) : 0;
        const std::int32_t p1B = curB != 0 ? static_cast<std::int32_t>(rd(curB + 4u)) : 0;
        for (const std::int32_t s : {wearA, wearB}) {
            if (s <= 0 || s == p1A || s == p1B || !elementsOf(s).empty())
                continue;
            stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(s),
                                       ~0ull, 0);
            int dropped = 0;
            for (const Element& e : elementsOf(s))
                if (const std::uint32_t h = rd(e.cell); h != 0) {
                    unloadObj(static_cast<std::int32_t>(h));
                    *ps2ptr<std::uint32_t>(e.cell) = 0;
                    ++dropped;
                }
            ownStages.push_back(s);
            SDL_Log("[coop-loadout] stage %d loaded for P2 (P1 wears %d / %d); %d create(s) bound to P1 dropped", s,
                    p1A, p1B, dropped);
        }
        accessories = {wearA, wearB, static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageH)),
                       static_cast<std::int32_t>(rd(cell::gamecore::playerAccessoryStageB))};
    }

    // Every cell the second pass writes, restored afterwards: the handle cells, the elements' +0x48
    // and initstage's six argument cells.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> saved;
    auto keep = [&](std::uint32_t a) { saved.emplace_back(a, rd(a)); };
    for (std::uint32_t a = cell::gamecore::initStageLayoutId; a <= cell::gamecore::initStageParam6; a += 4)
        keep(a);
    std::vector<std::int32_t> stages = {playerStage};
    for (const std::int32_t s : accessories)
        if (s > 0)
            stages.push_back(s);
    if (horseStage > 0 && horse1 != 0)
        stages.push_back(horseStage);
    for (const std::int32_t s : stages)
        for (const Element& e : elementsOf(s)) {
            keep(e.at + 0x48u);
            keep(e.cell);
        }

    Pair next;
    next.playerGroup = p.playerGroup;
    next.horseGroup = p.horseGroup;
    next.whiteStage = p.whiteStage;
    next.player1 = player1;
    next.horse1 = horse1;
    next.stages = stages;
    next.wearA = wearA;
    next.wearB = wearB;
    next.ownStages = ownStages;
    if (whiteHorse != 0)
        next.stages.push_back(white);

    // A second create over `elems`, noting each cell whose handle it replaced.
    auto instanceNoting = [&](std::int32_t stage, const std::vector<Element>& elems) {
        std::vector<std::uint32_t> before;
        for (const Element& e : elems)
            before.push_back(rd(e.cell));
        std::vector<std::int32_t> out = instance(stage, elems);
        for (std::size_t i = 0; i < elems.size(); ++i)
            if (const std::uint32_t h = rd(elems[i].cell); before[i] != 0 && h != 0 && h != before[i])
                next.hideCells.push_back({elems[i].cell, before[i], h});
        return out;
    };

    std::vector<std::int32_t> made;
    if (fromPack) {
        const std::int32_t pack = kPackStage;
        next.packStage = elementsOf(pack).empty() ? 0 : pack;  // resident: the reference is this bridge's
        const std::vector<Element> packElems = elementsOf(pack);
        for (const Element& e : packElems)
            if (const std::uint32_t h = rd(e.cell); h != 0)
                made.push_back(static_cast<std::int32_t>(h));
        next.player = packElems.empty() ? 0 : static_cast<std::int32_t>(rd(packElems.front().cell));
        next.stages = {playerStage, pack};
        if (split) {
            const std::vector<Element> partsElems = elementsOf(kPartsStage);
            next.partsStage = partsElems.empty() ? 0 : kPartsStage;
            for (const Element& e : partsElems)
                if (const std::uint32_t h = rd(e.cell); h != 0)
                    made.push_back(static_cast<std::int32_t>(h));
            if (next.partsStage != 0)
                next.stages.push_back(kPartsStage);
            SDL_Log("[coop] spawn: P2's parts from stage %d, %zu element(s)", kPartsStage, partsElems.size());
        }
        if (horseStage > 0 && horse1 != 0)
            next.stages.push_back(horseStage);
        if (whiteHorse != 0)
            next.stages.push_back(white);
        next.packHideList = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListPlayerHydeList_P2");
        SDL_Log("[coop] spawn from the P2 pack: stage %d, %zu element(s), %zu object(s), P2=0x%08x, hide list 0x%08x "
                "(%u record(s))",
                pack, packElems.size(), made.size(), static_cast<std::uint32_t>(next.player), next.packHideList,
                next.packHideList != 0 ? ::kernel::xff_import::rd32(next.packHideList + 12) : 0u);
    } else {
        made = instanceNoting(playerStage, playerElems);
        next.player = static_cast<std::int32_t>(rd(playerCell));
        for (const Element& e : playerElems)
            next.cells.emplace_back(e.cell, rd(e.cell));
    }
    next.objects.insert(next.objects.end(), made.begin(), made.end());
    if (next.player != 0 && next.player != player1) {
        for (const std::int32_t s : accessories) {
            if (s <= 0 || fromPack)
                continue;
            *ps2ptr<std::uint32_t>(playerCell) = static_cast<std::uint32_t>(next.player);
            made = instanceNoting(s, elementsOf(s));
            next.objects.insert(next.objects.end(), made.begin(), made.end());
            for (const Element& e : elementsOf(s))
                next.cells.emplace_back(e.cell, rd(e.cell));
        }
        if (whiteHorse != 0) {
            next.objects.insert(next.objects.end(), whiteMade.begin(), whiteMade.end());
            next.horse = whiteHorse;
        } else if (horseStage > 0 && horse1 != 0) {
            const std::vector<Element> horseElems = elementsOf(horseStage);
            std::uint32_t horseCell = 0;
            for (const Element& e : horseElems)
                if (static_cast<std::int32_t>(rd(e.cell)) == horse1)
                    horseCell = e.cell;
            made = instance(horseStage, horseElems);
            next.objects.insert(next.objects.end(), made.begin(), made.end());
            next.horse = horseCell ? static_cast<std::int32_t>(rd(horseCell)) : 0;
        }
    } else {
        next.player = 0;
        for (const std::int32_t s : next.ownStages)
            stagemanager_unloadstagecore(static_cast<std::uint64_t>(s));
        next.ownStages.clear();
        if (next.partsStage != 0) {
            stagemanager_unloadstagecore(static_cast<std::uint64_t>(next.partsStage));
            next.partsStage = 0;
        }
        if (next.packStage != 0) {
            stagemanager_unloadstagecore(static_cast<std::uint64_t>(next.packStage));
            next.packStage = 0;
            next.objects.clear();
        }
        for (const std::int32_t h : whiteMade)
            unloadObj(h);
        for (const Element& e : elementsOf(white))
            *ps2ptr<std::uint32_t>(e.cell) = 0;
    }
    for (auto it = saved.rbegin(); it != saved.rend(); ++it)
        *ps2ptr<std::uint32_t>(it->first) = it->second;

    ownGroups(next);
    p = next;
    SDL_Log("[coop] spawn: %zu GameObject cell(s) for P2's near-clip hide", p.hideCells.size());
    const std::uint32_t freeAfter = rootFree();
    SDL_Log("[coop] spawn: stages %zu, objects %zu, P1=0x%08x P2=0x%08x horse1=0x%08x horse2=0x%08x; rootPtn free "
            "%u -> %u (%d bytes)",
            p.stages.size(), p.objects.size(), static_cast<std::uint32_t>(player1),
            static_cast<std::uint32_t>(p.player), static_cast<std::uint32_t>(horse1),
            static_cast<std::uint32_t>(p.horse), freeBefore, freeAfter, static_cast<int>(freeBefore - freeAfter));
}

// The game's hide of a player, over the pack's list, which names the pack's GameObjects.
inline void hidePack(const Pair& p, std::int32_t hide, int mode) {
    if (p.packHideList == 0)
        return;
    if (const int count = static_cast<int>(::kernel::xff_import::rd32(p.packHideList + 12)); count != 0)
        parseHydeObject(reinterpret_cast<void*>(static_cast<std::intptr_t>(p.player)),
                        ::kernel::xff_import::rd32(p.packHideList + 16), count,
                        reinterpret_cast<void*>(static_cast<std::intptr_t>(hide)), mode);
}

// P2's invisibility cloak (omake 7 in P2's bits), as gStatLoadPlayerAccessories ends for P1:
// nico_hydePlayerByMagireManteau in P2's context, with each GameObject cell pointed at P2's create, since the
// hide list matches parts by the cell's handle.
inline void applySecondHide(int slot = 1) {
    Pair& p = pair(slot);
    if (p.player == 0 || p.cells.empty() ||
        ::kernel::platform::coop::playerObject(slot) != static_cast<std::uint32_t>(p.player))
        return;
    std::uint8_t bits[kCoopSelectSize];
    coopSelectBits(slot, bits);
    const bool hide = coopSelectChk(bits, 7);
    if (!hide && !p.hidden)
        return;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> kept;
    for (const auto& [cell, handle] : p.cells) {
        kept.emplace_back(cell, rd(cell));
        *ps2ptr<std::uint32_t>(cell) = handle;
    }
    {
        const ::kernel::platform::coop::Scope scope(slot);
        if (p.fromPack)
            hidePack(p, hide ? 1 : 0, 3);  // nico_hydePlayerByMagireManteau's mode
        else
            nico_hydePlayerByMagireManteau(reinterpret_cast<void*>(static_cast<std::intptr_t>(p.player)),
                                           reinterpret_cast<void*>(static_cast<std::intptr_t>(hide ? 1 : 0)));
    }
    for (auto it = kept.rbegin(); it != kept.rend(); ++it)
        *ps2ptr<std::uint32_t>(it->first) = it->second;
    p.hidden = hide;
    SDL_Log("[coop-loadout] player %d invisibility cloak %s", slot + 1, hide ? "on (hidden)" : "off (shown)");
}

// AOM_COOP_P2_SELECT=<id>[,<id>...] (debug-tool builds): P2's loadout before its first spawn, as the item menu
// would tick those omake ids for it (_omakeSelectFlagSet's groups), over player 1's choices.
inline void debugSecondLoadout() {
#if AOM_DEBUG_TOOLS
    static bool done = false;
    const char* e = done ? nullptr : std::getenv("AOM_COOP_P2_SELECT");
    done = true;
    if (e == nullptr || *e == 0)
        return;
    ::gamecore::achievements::taint("AOM_COOP_P2_SELECT");
    std::uint8_t* const live = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(kCoopSelect));
    std::uint8_t saved[kCoopSelectSize];
    std::memcpy(saved, live, kCoopSelectSize);
    for (const char* q = e; *q != 0;) {
        _omakeGetFlagSet(std::atoi(q));  // shared: unlocked for both
        _omakeSelectFlagSet(std::atoi(q));
        while (*q != 0 && *q != ',')
            ++q;
        if (*q == ',')
            ++q;
    }
    CoopLoadout& l = coopLoadout()[1];
    l.set = true;
    std::memcpy(l.select, live, kCoopSelectSize);
    std::memcpy(live, saved, kCoopSelectSize);
    SDL_Log("[coop-loadout] AOM_COOP_P2_SELECT=%s", e);
    coopLogLoadout(1, "debug pick");
#endif
}

// The pause menu's accessory load (st_pausemenu_load_omake_chara), around gStatLoadPlayerAccessories: when
// either player's mask or cloak changes, P2 goes before P1's load (so P1's stages load and create for P1) and
// is rebuilt after it where it stood, with its HP and grip; otherwise only P2's invisibility follows.
struct Rebuild {
    bool pending = false;
    float pos[4] = {}, quat[4] = {};
    float hp = 0.0f, grip = 0.0f;
};
inline Rebuild& rebuild() {
    static Rebuild r;
    return r;
}

}  // namespace coop_detail

inline void aom_coopBeforePlayerAccessories() {
    namespace C = coop_detail;
    C::Rebuild& rb = C::rebuild();
    rb = C::Rebuild{};
    C::Pair& p = C::pair();
    if (!C::enabled() || p.player == 0 || C::mixedCharacters() || C::remoteSlot(1) ||
        ::kernel::platform::coop::playerObject(1) != static_cast<std::uint32_t>(p.player))
        return;
    std::uint8_t b1[kCoopSelectSize], b2[kCoopSelectSize];
    coopSelectBits(0, b1);
    coopSelectBits(1, b2);
    const CoopWear w1 = coopWearOf(b1), w2 = coopWearOf(b2);
    const std::uint32_t curA = C::rd(cell::gamecore::playerAccessoryCurA);
    const std::uint32_t curB = C::rd(cell::gamecore::playerAccessoryCurB);
    const std::int32_t p1A = curA != 0 ? static_cast<std::int32_t>(C::rd(curA + 4u)) : 0;
    const std::int32_t p1B = curB != 0 ? static_cast<std::int32_t>(C::rd(curB + 4u)) : 0;
    coopLogLoadout(0, "menu closed");
    coopLogLoadout(1, "menu closed");
    if (w1.stageA == p1A && w1.stageB == p1B && w2.stageA == p.wearA && w2.stageB == p.wearB)
        return;
    const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(C::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(p.player)))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->posPtr.addr == 0 || lcObj->quatPtr.addr == 0)
        return;
    std::memcpy(rb.pos, C::ps2ptr<float>(lcObj->posPtr.addr), 16);
    std::memcpy(rb.quat, C::ps2ptr<float>(lcObj->quatPtr.addr), 16);
    rb.pos[3] = 1.0f;
    rb.hp = coopRecords()[1].hp;
    rb.grip = coopRecords()[1].grip;
    rb.pending = true;
    SDL_Log("[coop-loadout] rebuild P2: P1 %d/%d -> %d/%d, P2 %d/%d -> %d/%d", p1A, p1B, w1.stageA, w1.stageB, p.wearA,
            p.wearB, w2.stageA, w2.stageB);
    C::despawn("loadout");
}

// skins: P1's horse is about to take another coat (link/bridges/agro_coat.h), whose unload would take P2 with it. P2
// goes first and aom_coopAfterPlayerAccessories rebuilds it where it stood, horse 2 on the new coat.
inline void aom_coopBeforeHorseCoat() {
    namespace C = coop_detail;
    C::Rebuild& rb = C::rebuild();
    rb = C::Rebuild{};
    const C::Pair& p = C::pair();
    if (!C::enabled() || p.player == 0 || C::remoteSlot(1) ||
        ::kernel::platform::coop::playerObject(1) != static_cast<std::uint32_t>(p.player))
        return;
    const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(C::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(p.player)))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->posPtr.addr == 0 || lcObj->quatPtr.addr == 0)
        return;
    std::memcpy(rb.pos, C::ps2ptr<float>(lcObj->posPtr.addr), 16);
    std::memcpy(rb.quat, C::ps2ptr<float>(lcObj->quatPtr.addr), 16);
    rb.pos[3] = 1.0f;
    rb.hp = coopRecords()[1].hp;
    rb.grip = coopRecords()[1].grip;
    rb.pending = true;
    C::despawn("horse coat");
}

inline void aom_coopAfterPlayerAccessories() {
    namespace C = coop_detail;
    C::Rebuild& rb = C::rebuild();
    C::Pair& p = C::pair();
    if (rb.pending) {
        rb.pending = false;
        C::spawn();
        coopSyncPlayer(1, static_cast<std::uint32_t>(p.player), static_cast<std::uint32_t>(p.horse));
        if (p.player != 0 && ::kernel::platform::coop::playerObject(1) == static_cast<std::uint32_t>(p.player)) {
            DebugSetObjectGeometry(static_cast<std::uint32_t>(p.player), rb.quat, rb.pos);
            coopRecords()[1].hp = rb.hp;
            coopRecords()[1].grip = rb.grip;
            C::regroup().placing = true;
            C::placeBeside(GAMEUTIL_get_horse_obj(), p.horse, 3.5f, -1.0f);
            C::regroup().placing = false;
        }
    }
    C::applySecondHide();
}

namespace coop_detail {

// The live rider look's stages P2 let go of, in P2's creation order, and whether each was P2's own reference.
struct LookReload {
    std::vector<std::int32_t> stages;
    std::vector<bool> own;
};
inline LookReload& lookReload() {
    static LookReload r;
    return r;
}

}  // namespace coop_detail

// skins: the live rider look (link/bridges/skins_live_look.h) is about to reload the player stages of `groups`. A
// same-character P2 is a second create over those stages and holds no reference on them, so the unload would despawn
// all of P2: P2's creates from each such stage go now (P1's GameObject handles kept) and the stage leaves P2's list;
// aom_coopAfterLookReload makes them again. P2's player object, horse 2, motion, HP and grip stay. A P2 from the pack
// holds none of these stages. Returns the stages P2 let go of.
// Name invented: not in the binary
inline std::vector<std::int32_t> aom_coopBeforeLookReload(const std::vector<std::int32_t>& groups,
                                                          std::int32_t stageToGroup) {
    namespace C = coop_detail;
    C::LookReload& r = C::lookReload();
    r = C::LookReload{};
    C::Pair& p = C::pair();
    if (!C::enabled() || p.player == 0 || p.packStage != 0 || p.stages.empty() || C::remoteSlot(1))
        return {};
    const std::int32_t horseStage = static_cast<std::int32_t>(C::rd(cell::gamecore::currentHorseCharaId));
    for (std::size_t i = 1; i < p.stages.size(); ++i) {
        const std::int32_t s = p.stages[i];
        if (s <= 0 || s == horseStage || s == p.whiteStage ||
            std::find(groups.begin(), groups.end(), s - stageToGroup) == groups.end() ||
            std::find(r.stages.begin(), r.stages.end(), s) != r.stages.end())
            continue;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> p1Cells;
        std::vector<std::int32_t> mine;
        for (const C::Element& e : C::elementsOf(s)) {
            p1Cells.emplace_back(e.cell, C::rd(e.cell));
            for (const auto& [cell, handle] : p.cells)
                if (cell == e.cell && handle != 0)
                    mine.push_back(static_cast<std::int32_t>(handle));
        }
        for (auto it = mine.rbegin(); it != mine.rend(); ++it) {
            unloadObj(*it);
            p.objects.erase(std::remove(p.objects.begin(), p.objects.end(), *it), p.objects.end());
        }
        for (const auto& [cell, handle] : p1Cells) {
            *C::ps2ptr<std::uint32_t>(cell) = handle;
            p.cells.erase(
                std::remove_if(p.cells.begin(), p.cells.end(), [&](const auto& c) { return c.first == cell; }),
                p.cells.end());
            p.hideCells.erase(std::remove_if(p.hideCells.begin(), p.hideCells.end(),
                                             [&](const C::Pair::HandleCell& h) { return h.cell == cell; }),
                              p.hideCells.end());
        }
        const bool own = std::find(p.ownStages.begin(), p.ownStages.end(), s) != p.ownStages.end();
        r.stages.push_back(s);
        r.own.push_back(own);
        SDL_Log("[coop] look reload: P2's %zu create(s) of stage %d go%s", mine.size(), s,
                own ? " with P2's own reference" : "");
    }
    for (std::size_t k = 0; k < r.stages.size(); ++k) {
        p.stages.erase(std::remove(p.stages.begin(), p.stages.end(), r.stages[k]), p.stages.end());
        if (r.own[k]) {
            p.ownStages.erase(std::remove(p.ownStages.begin(), p.ownStages.end(), r.stages[k]), p.ownStages.end());
            stagemanager_unloadstagecore(static_cast<std::uint64_t>(r.stages[k]));
        }
    }
    return r.stages;
}

// After the live rider look's gStatLoadPlayerAccessories: P2's creates of the stages aom_coopBeforeLookReload let go
// of, made again from the reloaded stages with P2 in the PLAYER_A cell, as spawn makes them.
// Name invented: not in the binary
inline void aom_coopAfterLookReload() {
    namespace C = coop_detail;
    C::LookReload r = C::lookReload();
    C::lookReload() = C::LookReload{};
    C::Pair& p = C::pair();
    if (r.stages.empty() || p.player == 0 || p.stages.empty())
        return;
    std::uint32_t playerCell = 0;
    for (const C::Element& e : C::elementsOf(p.stages.front()))
        if (static_cast<std::int32_t>(C::rd(e.cell)) == p.player1)
            playerCell = e.cell;
    if (playerCell == 0) {
        SDL_Log("[coop] look reload: P1 0x%08x is not stage %d's create; P2 goes",
                static_cast<std::uint32_t>(p.player1), p.stages.front());
        C::despawn("look reload");
        return;
    }
    for (std::size_t k = 0; k < r.stages.size(); ++k) {
        const std::int32_t s = r.stages[k];
        if (r.own[k]) {
            stagemanager_loadstagecore(static_cast<std::uint32_t>(::kernel::rootPtn), static_cast<std::uint64_t>(s),
                                       ~0ull, 0);
            for (const C::Element& e : C::elementsOf(s))
                if (const std::uint32_t h = C::rd(e.cell); h != 0) {
                    unloadObj(static_cast<std::int32_t>(h));
                    *C::ps2ptr<std::uint32_t>(e.cell) = 0;
                }
            p.ownStages.push_back(s);
        }
        const std::vector<C::Element> elems = C::elementsOf(s);
        if (elems.empty()) {
            SDL_Log("[coop] look reload: stage %d is not resident; P2 goes without it", s);
            continue;
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> saved;
        auto keep = [&](std::uint32_t a) { saved.emplace_back(a, C::rd(a)); };
        for (std::uint32_t a = cell::gamecore::initStageLayoutId; a <= cell::gamecore::initStageParam6; a += 4)
            keep(a);
        keep(playerCell);
        std::vector<std::uint32_t> before;
        for (const C::Element& e : elems) {
            keep(e.at + 0x48u);
            keep(e.cell);
            before.push_back(C::rd(e.cell));
        }
        *C::ps2ptr<std::uint32_t>(playerCell) = static_cast<std::uint32_t>(p.player);
        const std::vector<std::int32_t> made = C::instance(s, elems);
        for (std::size_t i = 0; i < elems.size(); ++i) {
            const std::uint32_t h = C::rd(elems[i].cell);
            if (before[i] != 0 && h != 0 && h != before[i])
                p.hideCells.push_back({elems[i].cell, before[i], h});
            p.cells.emplace_back(elems[i].cell, h);
        }
        p.objects.insert(p.objects.end(), made.begin(), made.end());
        for (auto it = saved.rbegin(); it != saved.rend(); ++it)
            *C::ps2ptr<std::uint32_t>(it->first) = it->second;
        p.stages.push_back(s);
        SDL_Log("[coop] look reload: stage %d made %zu create(s) for P2 0x%08x", s, made.size(),
                static_cast<std::uint32_t>(p.player));
    }
    C::applySecondHide();
}

// The spawn entry for the per-player context's registration (ss-ctx): builds or rebuilds P2 and
// horse 2 against the current P1 and horse, then places them beside them. Called at st_gameflow's
// game-state loop head.
inline void aom_coopSpawnSecondPair() {
    namespace C = coop_detail;
    if (!C::enabled())
        return;
    C::Pair& p = C::pair();
    C::Regroup& g = C::regroup();
    const std::int32_t player1 = GAMEUTIL_get_player_obj();
    const std::int32_t horse1 = GAMEUTIL_get_horse_obj();
    const std::int32_t horse2Before = p.horse;
    C::remotePlay() = player1;
    if (C::remoteSlot(1))
        return;  // online: aom_coopRemotePlayer makes each player when it is there
    C::debugSecondLoadout();
    if (p.player == 0 || p.player1 != player1 || p.horse1 != horse1) {
        C::despawn("P1 or horse rebuilt");
        C::spawn();
    }
    // P2's threads run in player 2's context from their first wake.
    coopSyncPlayer(1, static_cast<std::uint32_t>(p.player), static_cast<std::uint32_t>(p.horse));
    C::applySecondHide();
    if (p.player != 0) {
        coopLogLoadout(0, "wears");
        coopLogLoadout(1, "wears");
    }
    // Every state that moves P1 returns here; horse 2 follows only a new horse 2 or a moved horse 1.
    const bool moveHorse = p.horse != horse2Before || g.horse;
    g.placing = true;
    const bool placed = C::placeBeside(player1, p.player, 3.5f, 1.0f);
    const bool horsePlaced = moveHorse && C::placeBeside(horse1, p.horse, 3.5f, -1.0f);
    g.placing = false;
    const bool camera = placed && C::resetSecondCamera();
    SDL_Log("[coop] placed P2 %d, horse2 %d%s, P2 camera reset %d", placed ? 1 : 0, horsePlaced ? 1 : 0,
            moveHorse ? "" : " (horse 1 not moved)", camera ? 1 : 0);
    g.player = g.horse = false;
}

// DebugSetObjectGeometry, after the move (in any TU): a move of P1's player or horse made in P1's context
// while the game holds play is a cutscene or teleport placement; play-time moves are left alone.
void aom_coopNoteObjectMoved(std::uint32_t obj) {
    namespace C = coop_detail;
    C::Regroup& g = C::regroup();
    if (!C::enabled() || g.placing || obj == 0 || C::remoteSlot(1) || ::kernel::platform::coop::playerObject(1) == 0 ||
        ::kernel::platform::coop::activePlayer() != 0 || !C::held(true))
        return;
    const bool player = obj == static_cast<std::uint32_t>(GAMEUTIL_get_player_obj());
    const bool horse = !player && obj == static_cast<std::uint32_t>(GAMEUTIL_get_horse_obj());
    if (!player && !horse)
        return;
    if ((player && !g.player) || (horse && !g.horse))
        SDL_Log("[coop] regroup noted: the game moved P1's %s 0x%08x (paused %d, game mode 0x%x, fade %.2f)",
                player ? "player" : "horse", obj, gcGlobal()->pauseGame, ::__gameMode(), screenFadeValue());
    g.player = g.player || player;
    g.horse = g.horse || horse;
}

inline void aom_recordsNoteFightStart();   // gamecore/ui/colossus_records_backend.h
inline void aom_bossRushNoteFightStart();  // gamecore/ui/boss_rush_backend.h
inline void aom_netFightStart();           // link/bridges/net_scenes.h

// bossStatStartDemo, in the context of the colossus's target (any TU): the fight's starter, and whether the boot
// moved that player's horse (bossStatSekibanJumpSetHorsePos, a row flagged bit 0). After the intro the regroup
// places the other player beside the starter.
void aom_coopNoteFightStart(bool horseMoved) {
    aom_recordsNoteFightStart();   // the Records page's fight clock, with or without co-op
    aom_bossRushNoteFightStart();  // a Boss Rush's fight clock
    aom_netFightStart();
    namespace C = coop_detail;
    if (!C::enabled() || ::kernel::platform::coop::playerObject(1) == 0 || C::remoteSlot(1))
        return;
    C::Regroup& g = C::regroup();
    g.fightStarter = ::kernel::platform::coop::activePlayer();
    g.fightHorse = horseMoved;
    g.fightHeld = false;
    g.fightFrames = 0;
    SDL_Log("[coop] fight started by player %d (its horse moved %d)", g.fightStarter + 1, horseMoved ? 1 : 0);
}

namespace coop_detail {

// The other player beside the fight's starter, and the other horse beside the starter's when the boot moved
// it. P1 goes through forceMoveObjToPos in P1's context, so P1's game camera is reset behind P1.
inline void fightRegroup(Regroup& g) {
    const Pair& p = pair();
    const std::int32_t player1 = GAMEUTIL_get_player_obj();
    const std::int32_t horse1 = GAMEUTIL_get_horse_obj();
    const bool second = g.fightStarter == 1;
    bool placed = false, horsePlaced = false, camera = false;
    g.placing = true;
    if (second) {
        placed = placeBeside(p.player, player1, 3.5f, -1.0f, true);
        camera = placed;
        horsePlaced = g.fightHorse && placeBeside(p.horse, horse1, 3.5f, 1.0f);
    } else {
        if (p.player != 0)
            ::manager::ForceUnparentLayoutObj(p.player);
        placed = placeBeside(player1, p.player, 3.5f, 1.0f);
        horsePlaced = g.fightHorse && placeBeside(horse1, p.horse, 3.5f, -1.0f);
    }
    g.placing = false;
    if (!second)
        camera = placed && resetSecondCamera();
    SDL_Log("[coop] fight regroup: player %d beside player %d %d, horse %d, camera reset %d", second ? 1 : 2,
            second ? 2 : 1, placed ? 1 : 0, horsePlaced ? 1 : 0, camera ? 1 : 0);
}

}  // namespace coop_detail

// runtime::frameBegin, P1's context: a noted move the loop head did not take is followed on the first frame
// the game drives play again with no stage reload pending. A fight's regroup waits for its boot demo to hold
// play and release it.
inline void aom_coopRegroupTick() {
    namespace C = coop_detail;
    C::Regroup& g = C::regroup();
    if (g.fightStarter >= 0) {
        if (!C::enabled() || ::kernel::platform::coop::playerObject(1) == 0) {
            g.fightStarter = -1;
        } else if (!g.fightHeld) {
            g.fightHeld = C::held(false) || ++g.fightFrames > C::kFightHoldWaitFrames;
            return;
        } else if (C::held(false) || stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0) {
            return;
        } else {
            C::fightRegroup(g);
            g.fightStarter = -1;
            g.player = g.horse = false;
            return;
        }
    }
    if (!g.player && !g.horse)
        return;
    if (!C::enabled() || ::kernel::platform::coop::playerObject(1) == 0) {
        g.player = g.horse = false;
        return;
    }
    if (C::held(false) || stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0)
        return;
    const C::Pair& p = C::pair();
    g.placing = true;
    const bool placed = g.player && C::placeBeside(GAMEUTIL_get_player_obj(), p.player, 3.5f, 1.0f);
    const bool horsePlaced = g.horse && C::placeBeside(GAMEUTIL_get_horse_obj(), p.horse, 3.5f, -1.0f);
    g.placing = false;
    const bool camera = placed && C::resetSecondCamera();
    SDL_Log("[coop] regroup after a teleport: P2 %d, horse2 %d, P2 camera reset %d", placed ? 1 : 0,
            horsePlaced ? 1 : 0, camera ? 1 : 0);
    g.player = g.horse = false;
}

inline void aom_coopDownBeforeStageUnload();  // link/bridges/coop_down.h

// Called by stagemanager_unloadstagecore before a stage's last reference goes: P2's objects point
// into the stage's defs, so they go first.
inline void aom_coopBeforeStageUnload(std::int32_t stage) {
    namespace C = coop_detail;
    aom_coopDownBeforeStageUnload();
    for (int slot = 2; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        if (const std::vector<std::int32_t>& s = C::pair(slot).stages; std::find(s.begin(), s.end(), stage) != s.end())
            C::despawn("stage unload", stage, slot);
    C::Pair& p = C::pair();
    for (const std::int32_t s : p.stages)
        if (s == stage) {
            C::despawn("stage unload", stage);
            break;
        }
    // The white coat's reference goes with the horse stage it was loaded beside.
    if (p.whiteStage != 0 && p.whiteStage != stage &&
        stage == static_cast<std::int32_t>(C::rd(cell::gamecore::currentHorseCharaId))) {
        const std::int32_t white = p.whiteStage;
        p.whiteStage = 0;
        stagemanager_unloadstagecore(static_cast<std::uint64_t>(white));
    }
}

// gStatRestartPlayerChara, before P1's stages restart (checkpoint restart, retry, title): P1 is rebuilt where
// the restart puts it, so P2 goes now rather than stream its old surroundings through the restart's load; the
// loop head then builds P2 beside the new P1.
inline void aom_coopBeforePlayerRestart() {
    if (!coop_detail::enabled())
        return;
    coop_detail::remotePlay() = 0;
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        coop_detail::despawn("P1 restarted", 0, slot);
}

// The pause menu's player: the one whose pad pressed START (coopMenuOwner), when that is a registered player 2;
// otherwise the live context, unchanged.
inline int aom_coopMenuPlayer() {
    namespace coop = ::kernel::platform::coop;
    if (::kernel::platform::coopOn() && coop::playerObject(1) != 0 && ::manager::coopMenuOwner() == 1)
        return 1;
    return coop::activePlayer();
}

inline std::int32_t aom_coopSecondPlayer() {
    return coop_detail::pair().player;
}
inline std::int32_t aom_coopSecondHorse() {
    return coop_detail::pair().horse;
}
// P2 plays from the co-op P2 pack (a mixed pair).
// Name invented: not in the binary
inline bool aom_coopSecondFromPack() {
    return coop_detail::enabled() && coop_detail::pair().packStage != 0;
}

// aomcc_charaHideCallback, P2's nico_hydePlayerByNearClip: a same-character P2 runs it with the GameObject cells
// holding P2's creates, so parseHydeObject's handle match finds P2's parts; a P2 from the pack runs it over the
// pack's PlayerHydeList_P2, which names the pack's GameObjects. False when `obj` is not this pair's P2.
inline bool aom_coopSecondPlayerNearClipHide(std::int32_t obj, std::int32_t hide) {
    namespace C = coop_detail;
    int slot = 1;
    while (slot + 1 < ::kernel::platform::coop::kMaxPlayers && obj != C::pair(slot).player)
        ++slot;
    const C::Pair& p = C::pair(slot);
    if (!C::enabled() || obj == 0 || obj != p.player || (p.hideCells.empty() && p.packHideList == 0))
        return false;
    if (p.fromPack) {  // one of several bodies of the pack: its cells hold this one's while the list is read
        std::vector<std::pair<std::uint32_t, std::uint32_t>> kept;
        for (const auto& [cell, handle] : p.cells) {
            kept.emplace_back(cell, C::rd(cell));
            *C::ps2ptr<std::uint32_t>(cell) = handle;
        }
        C::hidePack(p, hide, 7);  // nico_hydePlayerByNearClip's mode
        for (auto it = kept.rbegin(); it != kept.rend(); ++it)
            *C::ps2ptr<std::uint32_t>(it->first) = it->second;
    } else if (p.packHideList != 0) {
        const int count = static_cast<int>(::kernel::xff_import::rd32(p.packHideList + 12));
        if (count != 0)
            parseHydeObject(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
                            ::kernel::xff_import::rd32(p.packHideList + 16), count,
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hide))), 7);
    } else {
        static std::vector<std::uint8_t> swapped;
        swapped.assign(p.hideCells.size(), 0);
        for (std::size_t i = 0; i < p.hideCells.size(); ++i)
            if (C::rd(p.hideCells[i].cell) == p.hideCells[i].p1) {
                *C::ps2ptr<std::uint32_t>(p.hideCells[i].cell) = p.hideCells[i].p2;
                swapped[i] = 1;
            }
        nico_hydePlayerByNearClip(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hide))));
        for (std::size_t i = 0; i < p.hideCells.size(); ++i)
            if (swapped[i] != 0)
                *C::ps2ptr<std::uint32_t>(p.hideCells[i].cell) = p.hideCells[i].p1;
    }
    static std::int32_t last = -1;
    if (slot == 1 && hide != last) {
        const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(C::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))));
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        const std::uint64_t bits = lc != 0 ? lcObj->dispBlock->dispFlags : 0;
        SDL_Log("[coop] frame %u: P2 near-clip hide %d -> %d (view player %d, split %d): P2 model +0x260 bit 4 = %d",
                ::kernel::platform::coop::view().frame, static_cast<int>(last), static_cast<int>(hide),
                ::kernel::platform::coop::viewPlayer(), ::kernel::platform::coop::view().split ? 1 : 0,
                static_cast<int>((bits >> 4) & 1u));
        last = hide;
    }
    return true;
}

namespace coop_detail {

// The player a demo is not about, and that player's horse, out of the demo: each object's access switch
// (layout class +0x1B8) down its link tree as it was when the demo began.
struct DemoHide {
    bool on = false;
    int about = 0;                       // the player the demo is about (shown)
    std::int32_t player = 0, horse = 0;  // the other player and horse (hidden)
    std::vector<std::pair<std::int32_t, std::int8_t>> saved;
    int waited = 0;
};

inline DemoHide& demoHide() {
    static DemoHide d;
    return d;
}

// HOST CHOICE: frames the hidden player waits, after the demo lets go of play, for the regroup to place it
// before it shows.
inline constexpr int kDemoShowWaitFrames = 300;

template <typename Fn> inline void forEachInTree(std::int32_t obj, Fn&& fn) {
    if (obj == 0)
        return;
    std::uint8_t* const lc =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj))));
    if (lc == nullptr)
        return;
    fn(obj, lc);
    for (int32_t link = ::manager::GetTwoWayLinkNext(static_cast<int32_t>(
             reinterpret_cast<std::uintptr_t>(&reinterpret_cast<::manager::LayoutClass*>(lc)->childLinks)));
         link != 0; link = ::manager::GetTwoWayLinkNext(link))
        forEachInTree(::manager::GetTwoWayLinkData(link), fn);
}

using AccessSwitches = std::vector<std::pair<std::int32_t, std::int8_t>>;

inline void recordTree(std::int32_t root, AccessSwitches& saved = demoHide().saved) {
    forEachInTree(root, [&](std::int32_t obj, std::uint8_t* lc) {
        saved.emplace_back(obj, reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionEnable);
    });
}

inline void hideTree(std::int32_t root) {
    forEachInTree(root, [](std::int32_t obj, std::uint8_t* lc) {
        if (reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionEnable != 0)
            ::manager::SetLayoutObjAccessSwitch(obj, 0);
    });
}

inline void showTree(std::int32_t root, const AccessSwitches& saved = demoHide().saved) {
    if (root == 0)
        return;
    auto savedOf = [&](std::int32_t obj, std::int8_t& out) {
        for (const auto& [o, a] : saved)
            if (o == obj) {
                out = a;
                return true;
            }
        return false;
    };
    std::int8_t top = 1;
    savedOf(root, top);
    ::manager::SetLayoutObjAccessSwitch(root, top);
    forEachInTree(root, [&](std::int32_t obj, std::uint8_t* lc) {
        std::int8_t a = 0;
        if (obj != root && savedOf(obj, a) && reinterpret_cast<const ::manager::LayoutClass*>(lc)->collisionEnable != a)
            ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)), a);
    });
}

// Online: a demo is about this machine's player, so every other player and horse is out of it.
struct RemoteHide {
    std::int32_t player = 0, horse = 0;  // hidden; 0: shown
    AccessSwitches saved;
};
inline RemoteHide& remoteHide(int slot) {
    static RemoteHide h[::kernel::platform::coop::kMaxPlayers];
    return h[slot];
}

inline void remoteDemoHide() {
    const bool demo = (::__gameMode() & 1) != 0 && demoBarFadeValue() > 0.0f;
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot) {
        const Pair& p = pair(slot);
        RemoteHide& h = remoteHide(slot);
        if (h.player != 0 && (p.player != h.player || p.horse != h.horse))
            h = RemoteHide{};
        if (p.player == 0 || (h.player == 0 && !demo))
            continue;
        if (h.player == 0) {
            h.player = p.player;
            h.horse = p.horse;
            recordTree(h.horse, h.saved);
            recordTree(h.player, h.saved);
        }
        if (demo || held(false)) {
            hideTree(h.horse);
            hideTree(h.player);
            continue;
        }
        showTree(h.horse, h.saved);
        showTree(h.player, h.saved);
        h = RemoteHide{};
    }
}

}  // namespace coop_detail

inline bool aom_netWearReady(std::uint8_t worn, CoopWear& out);        // link/bridges/net_wear.h
inline void aom_netWearBits(std::uint8_t worn, std::uint8_t* select);  // same

// Online, aom_netFrame: makes the player in co-op slot `slot` when it is there (`pos` / `quat` from its newest
// snapshot) and play runs, and takes it away when it has left, when P1 or its horse was made again, or when it wears
// another mask or cloak (`worn`, net::PlayerState::wear). The horse P1 rides stays until P1 is off it.
// Name invented: not in the binary
inline void aom_coopRemotePlayer(int slot, bool here, const float* pos, const float* quat, std::uint8_t worn) {
    namespace C = coop_detail;
    if (!C::enabled() || !C::remoteSlot(slot))
        return;
    const C::Pair& p = C::pair(slot);
    const std::int32_t player1 = GAMEUTIL_get_player_obj();
    const bool rebuilt = p.player1 != player1 || p.horse1 != GAMEUTIL_get_horse_obj();
    CoopWear wear;
    const bool dressed = here && aom_netWearReady(worn, wear);
    const bool changed = dressed && (wear.stageA != p.wearA || wear.stageB != p.wearB || wear.pack != p.fromPack);
    if (p.player != 0) {
        const bool ridden = p.horse != 0 && !rebuilt &&
                            nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint32_t>(player1)) == p.horse;
        if ((here && !rebuilt && !changed) || ridden)
            return;
        C::despawn(!here ? "player left" : rebuilt ? "P1 or horse rebuilt" : "wears something else", 0, slot);
    }
    if (!dressed || player1 == 0 || player1 != C::remotePlay() || C::held(false) || ::gameflowState() != 0 ||
        stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0 || !C::spawnRemote(slot, wear))
        return;
    coopLoadout()[slot].set = true;
    aom_netWearBits(worn, coopLoadout()[slot].select);
    // The pair's threads run in its player's context from their first wake.
    coopSyncPlayer(slot, static_cast<std::uint32_t>(p.player), static_cast<std::uint32_t>(p.horse));
    C::applySecondHide(slot);
    alignas(16) float at[4] = {pos[0], pos[1], pos[2], 1.0f}, turn[4] = {quat[0], quat[1], quat[2], quat[3]};
    DebugSetObjectGeometry(static_cast<std::uint32_t>(p.player), turn, at);
    if (p.horse != 0)
        DebugSetObjectGeometry(static_cast<std::uint32_t>(p.horse), turn, at);
}

// runtime::frameBegin, after the regroup, P1's context: for a demo (__gameMode bit 0 with the demo bars up) the
// player it is not about and that player's horse are switched off, and back on once play is driven again and the
// regroup has placed them. A demo is about P2 when P2 started the pending fight, else about P1.
inline void aom_coopDemoHideTick() {
    namespace C = coop_detail;
    C::DemoHide& d = C::demoHide();
    if (!C::enabled())
        return;
    if (C::remoteSlot(1)) {
        C::remoteDemoHide();
        return;
    }
    const C::Pair& p = C::pair();
    const bool p2Gone = p.player == 0 || ::kernel::platform::coop::playerObject(1) == 0;
    if (d.on && d.about == 0 && (p.player != d.player || p.horse != d.horse)) {
        SDL_Log("[coop] demo hide dropped: P2 0x%08x / horse2 0x%08x despawned", static_cast<std::uint32_t>(d.player),
                static_cast<std::uint32_t>(d.horse));
        d = C::DemoHide{};
    } else if (d.on && d.about == 1 && (GAMEUTIL_get_player_obj() != d.player || GAMEUTIL_get_horse_obj() != d.horse)) {
        SDL_Log("[coop] demo hide dropped: P1 0x%08x / horse1 0x%08x rebuilt", static_cast<std::uint32_t>(d.player),
                static_cast<std::uint32_t>(d.horse));
        d = C::DemoHide{};
    } else if (d.on && d.about == 1 && p2Gone) {
        C::showTree(d.horse);
        C::showTree(d.player);
        SDL_Log("[coop] demo hide dropped: P2 despawned, P1 0x%08x horse1 0x%08x back",
                static_cast<std::uint32_t>(d.player), static_cast<std::uint32_t>(d.horse));
        d = C::DemoHide{};
    }
    if (p2Gone)
        return;
    const std::int32_t gameMode = ::__gameMode();
    const float bars = demoBarFadeValue();  // 1 - getDemoBarFade
    if (!d.on) {
        if ((gameMode & 1) == 0 || bars <= 0.0f)
            return;
        d.on = true;
        d.about = C::regroup().fightStarter == 1 ? 1 : 0;
        d.player = d.about == 1 ? GAMEUTIL_get_player_obj() : p.player;
        d.horse = d.about == 1 ? GAMEUTIL_get_horse_obj() : p.horse;
        d.saved.clear();
        d.waited = 0;
        C::recordTree(d.horse);
        C::recordTree(d.player);
        C::hideTree(d.horse);
        C::hideTree(d.player);
        SDL_Log("[coop] frame %u: demo hide on: about player %d; player %d 0x%08x horse 0x%08x, %zu object(s) "
                "switched off (game mode 0x%x, bars %.3f)",
                ::kernel::platform::coop::view().frame, d.about + 1, 2 - d.about, static_cast<std::uint32_t>(d.player),
                static_cast<std::uint32_t>(d.horse), d.saved.size(), gameMode, bars);
        return;
    }
    const C::Regroup& g = C::regroup();
    const bool pending = g.player || g.horse || g.fightStarter >= 0;
    if (C::held(false) || (pending && ++d.waited <= C::kDemoShowWaitFrames)) {
        C::hideTree(d.horse);
        C::hideTree(d.player);
        return;
    }
    C::showTree(d.horse);
    C::showTree(d.player);
    SDL_Log("[coop] frame %u: demo hide off: player %d 0x%08x horse 0x%08x back (waited %d frame(s) for the regroup)",
            ::kernel::platform::coop::view().frame, 2 - d.about, static_cast<std::uint32_t>(d.player),
            static_cast<std::uint32_t>(d.horse), d.waited);
    d = C::DemoHide{};
}

}  // namespace gamecore

// Play as Mono (manager/asset/cloak_dress_backend.h): the stage of the cloak a player wears, 203 or 204 when it
// is one with a dress. P1 from the loaded set-B row, as gStatLoadPlayerAccessories left it, so the dress changes
// with the cloak; P2 from its own wear. A mixed session's P2 draws from the pack with no cloak stage of its own
// (coop_detail::spawn), so its dress follows its SELECT bits.
inline std::int32_t aom_cloakDressP1Stage() {
    if (!::kernel::nicoOverlay().characterInForce())
        return 0;
    const std::uint32_t cur = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::playerAccessoryCurB);
    return cur != 0 ? ::kernel::ps2mem::ps2ptr<const ::gamecore::PlayerAccessoryEntry>(cur)->stageCore : 0;
}
inline bool aom_cloakDressIs(std::int32_t stage) {
    return stage == 203 || stage == 204;
}
inline std::int32_t aom_cloakDressP2Stage() {
    namespace C = ::gamecore::coop_detail;
    C::Pair& p = C::pair();
    if (!C::enabled() || p.player == 0)
        return 0;
    if (!C::mixedCharacters())
        return p.wearB;
    std::uint8_t bits[::gamecore::kCoopSelectSize];
    ::gamecore::coopSelectBits(1, bits);
    return ::gamecore::coopWearOf(bits).stageB;
}
// Online, the cloak stage of the player in co-op slot `slot`.
inline std::int32_t aom_cloakDressSlotStage(int slot) {
    namespace C = ::gamecore::coop_detail;
    return slot == 1 ? aom_cloakDressP2Stage() : C::pair(slot).player != 0 ? C::pair(slot).wearB : 0;
}
inline bool aom_cloakDressAny() {
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers; ++slot)
        if (aom_cloakDressIs(aom_cloakDressSlotStage(slot)))
            return true;
    return aom_cloakDressIs(aom_cloakDressP1Stage());
}
inline std::int32_t aom_cloakDressStageOf(std::uint32_t layoutObj) {
    namespace C = ::gamecore::coop_detail;
    for (int slot = 1; slot < ::kernel::platform::coop::kMaxPlayers && C::enabled(); ++slot) {
        const C::Pair& p = C::pair(slot);
        if (p.player == 0)
            continue;
        for (const std::int32_t obj : p.objects)
            if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj))))) == layoutObj) {
                const std::int32_t s = aom_cloakDressSlotStage(slot);
                return aom_cloakDressIs(s) ? s : 0;
            }
    }
    const std::int32_t s = aom_cloakDressP1Stage();
    return aom_cloakDressIs(s) ? s : 0;
}
