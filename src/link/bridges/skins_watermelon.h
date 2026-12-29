// skins (PC upgrade): the Western Cape watermelon. While skins is on and the
// watermelon is not eaten, the host holds one extra count on the fruit stage while the player is on the beach or the
// cliff edge above it (taken only while the streaming already has the stage), and places one fruit_F of the trees'
// FRUIT_LWS a little above the sand, made as InitScriptAnimationObjChildren makes a tree fruit but on a global point.
// The game drops it (FRUIT_DEFAULT's input-bit-4 row -> FRUIT_FALL -> FRUIT_LAND on the ground probe) and it is eaten
// as a fallen fruit. Tree id 0xFFFFFFFF and fruit id -1: fruitsFlagSet writes no bit for it.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/ui/skins_record_backend.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../gamecore/stage/stage_layout_struct.h"
#include "../../gamecore/stage/stage_data_struct.h"
#include "../../gamecore/stage/stage_layout_info_struct.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/animation/script_animation_info_struct.h"
#include "../../manager/character/control_def_rec_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);

namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);        // geometry/force_unparent_layout_obj.h
inline int32_t UnlinkSecureParentInfo(int32_t info);  // collision/secure_parent_info_link.h
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline int32_t CollisionObjectJudgeCallbackExceptDescendOneObj(int32_t obj,
                                                               int32_t exceptObj);  // clip_collision_finder_with_keep.h
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // collision/clip_collision_direct_callback.h
}  // namespace manager

namespace gamecore {

inline std::int32_t GAMEUTIL_get_player_obj();                   // game_util/gameutil_queries.h
inline std::int32_t AI_JudgeNotCharaObjFunc(std::uint32_t obj);  // ai/ai_judge_predicates.h

namespace skins_watermelon {

using ::kernel::ps2mem::ps2ptr;

// Stage AREA_B5_7 (group 402): the two Western Cape fruit trees and every FRUIT def. Resident with the cliff top.
inline constexpr int kFruitStage = 517;
inline constexpr std::int32_t kFruitArea = 51;  // B5: initlayout sets the ground and the trees at this area's centre
inline constexpr std::int32_t kFruitStagePacked = kFruitStage << kStageSegStageShift | kFruitArea << kStageSegAreaShift;
// The beach (x 1820-2100, z 400-500) and the cliff edge above it, where the streaming loads the fruit stage.
inline constexpr float kBoxMinX = 1700.0f, kBoxMaxX = 2250.0f, kBoxMinZ = 330.0f, kBoxMaxZ = 620.0f;
// The spot on the sand, and how far above it the fruit starts its fall.
inline constexpr float kSpotX = 1880.0f, kSpotZ = 440.0f;
inline constexpr float kDropHeight = 3.0f;
inline constexpr float kSandY = -168.0f;  // the measured sand height; the ground probe starts 40 above it
// How far above the probed ground the watermelon's root (the model's centre, about 0.56 tall) is held: it sits on the
// sand, settled a little into it.
inline constexpr float kSitHeight = 0.2f;
inline constexpr int kSettleTicks = 30;  // FRUIT_LAND is set before the fall has quite ended
inline constexpr int kReprobeTicks = 30;

// True once the watermelon is eaten (the skins record, aom_skins.dat).
// Name invented: not in the binary
inline bool watermelonEatenByRecord() {
#if AOM_DEBUG_TOOLS
    // AOM_SKINS_WATERMELON_EATEN=1 stands in for the record, for testing.
    if (const char* e = std::getenv("AOM_SKINS_WATERMELON_EATEN"); e != nullptr && *e != '\0' && *e != '0')
        return true;
#endif
    return ::gamecore::skins_record::watermelonEaten();
}

struct State {
    bool held = false;        // our count on the fruit stage
    bool ownLoad = false;     // the count is our own add thread's (the stage was not resident)
    int pending = 0;          // ticks since our add thread was spawned, until the count shows it
    int deferred = 0;         // ticks a release has waited for our own load to lay the trees out
    std::uint32_t fruit = 0;  // the watermelon while it exists
    bool done = false;        // placed once in this hold (eaten, or deleted by the game)
    bool falling = false;     // left FRUIT_DEFAULT
    bool landed = false;
    float landedPos[3] = {};
    int waitLog = 0;
    int sinceLanded = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline std::uint32_t refBase(std::uint32_t ref) {
    if (!::kernel::ps2mem::isMapped(ref, 4))
        return 0;
    const std::uint32_t tag = rd(ref);
    if ((tag & ::kernel::ps2mem::kBackRefOffsetMask) == 0 ||
        !::kernel::ps2mem::isMapped(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask), 4))
        return 0;
    const std::uint32_t base = rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask));
    return base == static_cast<std::uint32_t>(DldSysUndefSymbol) || !::kernel::ps2mem::isMapped(base, 0x14) ? 0u : base;
}
// The element a packed reference names: base +0x10 plus index * the class's element size.
inline std::uint32_t refEntry(std::uint32_t ref) {
    const std::uint32_t base = refBase(ref);
    return base != 0 ? rd(base + 16u) +
                           ((rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                               rd(rd(base + 8u) + 12u)
                     : 0u;
}

inline std::uint16_t* stageCount() {
    std::uint32_t* const sd = gcGetStageData(kFruitStage);
    return sd != nullptr ? &reinterpret_cast<::gamecore::StageData*>(sd)->refCount : nullptr;
}

// The streaming's add, made for the fruit stage: addStageSlotRefPacked on its own thread in stageStreamGroup, as the
// slot loaders spawn it, with the packed reference (stage and area) the streaming's own add of the stage carries.
inline void requestLoad() {
    const std::uint64_t obj = createScriptObj(static_cast<unsigned int>(::kernel::name_registry::handleOf(
                                                  ::kernel::name_registry::fn::gamecore::addStageSlotRefPacked)),
                                              static_cast<unsigned int>(kFruitStagePacked),
                                              static_cast<unsigned int>(gcGlobal()->rootPtn), 0x1000u, 0, 1, 0ULL, 0);
    ::kernel::isysAddGroupWithLinkParam(static_cast<std::uint32_t>(obj), cell::gamecore::stageStreamGroup, 0, 0);
    SDL_Log("[skins] watermelon: fruit stage not resident, loading it (packed 0x%08x)",
            static_cast<unsigned>(kFruitStagePacked));
}

// The landed fruit is held on the ground point by its root dynamics and by its link to the surface it hit
// (norootdynamics' LinkSecureParentInfoByGP), and its root is the watermelon's centre. Once at rest it is released from
// both, as the game leaves a far animal (CharacterClass isFar) and as UnlinkSecureParentInfo and
// ForceUnparentLayoutObj undo the link, and held at y. The pickup reads only its mode and position.
inline void holdRaised(std::uint32_t fruit, float y) {
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(fruit));
    if (cc == nullptr || cc->layout.posPtr.addr == 0 || cc->layout.prevPosPtr.addr == 0)
        return;
    if (cc->isFar == 0 || cc->hColFindInfo.linked != 0) {
        cc->isFar = 1;
        ::manager::UnlinkSecureParentInfo(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(cc) +
                                                                    offsetof(::manager::CharacterClass, hColFindInfo)));
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(fruit));
    }
    ps2ptr<float>(cc->layout.posPtr.addr)[1] = y;
    ps2ptr<float>(cc->layout.prevPosPtr.addr)[1] = y;
    std::memset(cc->layout.velocity, 0, sizeof cc->layout.velocity);
}

inline bool objPos(std::uint32_t obj, float out[3]) {
    if (obj == 0)
        return false;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj));
    if (lc == nullptr || lc->posPtr.addr == 0)
        return false;
    std::memcpy(out, ps2ptr<float>(lc->posPtr.addr), 12);
    return true;
}

inline std::uint32_t controlModeOf(std::uint32_t obj) {
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    return cc != nullptr ? cc->controlMode : 0u;
}
inline std::uint32_t controlModeValue(const char* name) {
    const std::uint32_t a = ::kernel::xff_import::resolveImport(name);
    return a != 0 ? rd(a) : 0u;
}

inline bool alive(std::uint32_t obj) {
    bool found = false;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(::info()->lwsOriGroup); o != 0;
         o = ::kernel::isysGroupForNext(o)) {
        last = o;
        if (static_cast<std::uint32_t>(o) == obj)
            found = true;
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return found;
}

// A tree of the fruit stage: stage record +4 -> StageConf -> StageLayout; each element's _GameObject records hold
// the created object at +0x08. The first ScriptAnimationObj is a fruit tree.
inline std::uint32_t findTree() {
    std::uint32_t* const sd = gcGetStageData(kFruitStage);
    if (sd == nullptr)
        return 0;
    const std::uint32_t conf = refEntry(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sd)) + 4u);
    if (conf == 0)
        return 0;
    const std::uint32_t layout = refBase(conf);
    const std::uint32_t first = refEntry(conf);
    if (layout == 0 || first == 0)
        return 0;
    const std::uint32_t n = ps2ptr<::kernel::SheetHeader>(layout)->count;
    for (std::uint32_t i = 0; i < n && i < 64; ++i) {
        const std::uint32_t el = first + i * 0x4Cu;
        const std::uint32_t gobj = refBase(el + offsetof(StageLayout, gameObjectRef));
        if (gobj == 0)
            continue;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(gobj);
        for (std::uint32_t r = 0; r < h->count && r < 16; ++r) {
            const std::uint32_t obj = rd(h->dataAdrs + r * 0x14u + 8u);
            if (obj != 0 && ::kernel::ps2mem::isMapped(obj, 0x10) &&
                ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptAnimationObj)
                return obj;
        }
    }
    return 0;
}

// The FRUIT_LWS row named fruit_F: the tree's own lws children name their rows (animation class entries whose +4 is
// negative carry the row address), and the table's rows are 24 bytes apart.
inline std::uint32_t fruitFRow(std::uint32_t tree) {
    const ::manager::ScriptAnimationClass* const geo = &ps2ptr<::manager::ScriptAnimationObj>(tree)->scriptAnimation20;
    const std::uint32_t cls = geo->animDefClass;
    if (cls == 0)
        return 0;
    const std::uint32_t count = rd(cls), table = rd(cls + 0x18u);
    std::uint32_t known = 0;
    for (std::uint32_t i = 0; i < count && i < 64 && known == 0; ++i) {
        const std::int32_t rowWord = static_cast<std::int32_t>(rd(table + i * 12u + 4u));
        if (rowWord < 0)
            known = ::kernel::ps2mem::fromMasked(static_cast<std::uint32_t>(rowWord) & 0x3FFFFFFFu);
    }
    if (known == 0)
        return 0;
    SDL_Log("[skins] watermelon: tree 0x%08x, its fruit row 0x%08x (%08x %08x %08x %08x %08x %08x)", tree, known,
            rd(known), rd(known + 4), rd(known + 8), rd(known + 12), rd(known + 16), rd(known + 20));
    const std::uint32_t want = ::kernel::MakeStrHashValue("fruit_F");
    for (int k = -8; k <= 8; ++k) {
        const std::uint32_t row = known + static_cast<std::uint32_t>(k * 24);
        if (!::kernel::ps2mem::isMapped(row, 24))
            continue;
        const std::uint32_t name = rd(row);
        if (name == want)
            return row;
        if (::kernel::ps2mem::isMapped(name, 8) && std::memcmp(ps2ptr<char>(name), "fruit_F", 8) == 0)
            return row;
    }
    SDL_Log("[skins] watermelon: no fruit_F row beside 0x%08x (row words %08x %08x %08x %08x %08x %08x)", known,
            rd(known), rd(known + 4), rd(known + 8), rd(known + 12), rd(known + 16), rd(known + 20));
    return 0;
}

// The ground under (x, z), from 40 units above to 40 below y, found as the AI's floor probes find it
// (aiStateVelocityHandler: worldColiGroup, characters skipped by AI_JudgeNotCharaObjFunc). `self` and what hangs from it
// are skipped too (CollisionObjectJudgeCallbackExceptDescendOneObj): at rest the watermelon has a child collision object,
// not a character, whose top is inside the fruit. The hit is read through GetGeometryPointerPosition: on a layout
// object's surface its position is node-local.
inline bool groundAt(float x, float y, float z, float& groundY, std::uint32_t self = 0) {
    static const std::uintptr_t s_blk = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::int32_t* const hit = reinterpret_cast<std::int32_t*>(s_blk);  // a CollisionPoint, 0x50 bytes
    float* const from = reinterpret_cast<float*>(s_blk + 0x50);
    float* const to = reinterpret_cast<float*>(s_blk + 0x60);
    std::memset(hit, 0, 0x50);
    from[0] = to[0] = x;
    from[2] = to[2] = z;
    from[1] = y + 40.0f;
    to[1] = y - 40.0f;
    from[3] = to[3] = 1.0f;
    const auto ground = [](void* obj, void* except) -> std::int32_t {
        const std::uint32_t o = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj));
        const std::uint32_t e = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(except));
        return AI_JudgeNotCharaObjFunc(o) != 0 && ::manager::CollisionObjectJudgeCallbackExceptDescendOneObj(
                                                      static_cast<std::int32_t>(o), static_cast<std::int32_t>(e)) != 0;
    };
    if (::manager::ClipCollisionDirectCallBack(
            hit, from, to, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            ground, nullptr, nullptr, nullptr, reinterpret_cast<void*>(static_cast<std::uintptr_t>(self))) == 0)
        return false;
    alignas(16) float at[4];
    ::manager::GetGeometryPointerPosition(at, reinterpret_cast<::manager::GeometryPointer*>(hit));
    if (!(at[1] <= from[1] && at[1] >= to[1]))
        return false;
    groundY = at[1];
    return true;
}

// InitScriptAnimationObjChildren's lws-orient create for one row, on a global point; the tree is its parent.
inline std::uint32_t create(std::uint32_t tree, std::uint32_t row, const float pos[3]) {
    static const std::uintptr_t s_desc = ::kernel::ps2mem::createPartition(0x40, 0x10);
    static const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::LayoutObjInitDef* const desc = reinterpret_cast<::manager::LayoutObjInitDef*>(s_desc);
    std::memset(desc, 0, 0x40);
    std::memset(reinterpret_cast<void*>(s_geo), 0, 0x40);
    alignas(16) float p[4] = {pos[0], pos[1], pos[2], 1.0f};
    ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(s_geo),
                                             reinterpret_cast<const std::uint32_t*>(::IdentityQuaternion),
                                             reinterpret_cast<const std::uint32_t*>(p));
    desc->cameraEyeDistance = 0;
    desc->unused_1C = 1;
    desc->geometryPointer = static_cast<std::uint32_t>(s_geo & 0xFFFFFFFFu);
    desc->useGeoDynamics = 1;
    desc->matrixFlags = 2;
    // The pool the tree's own children take: CreateScriptAnimationObj's, which initstage passes down from the area
    // load (addStageSlotRefPacked: rootPtn).
    const std::uint32_t pool = static_cast<std::uint32_t>(::kernel::rootPtn);
    const std::int32_t fruit = ::manager::initScriptLwsorientObj(
        static_cast<std::uint32_t>(::info()->lwsOriObjGroup), pool, row,
        static_cast<std::uint32_t>(s_desc & 0xFFFFFFFFu), static_cast<std::uint32_t>(::info()->priority),
        static_cast<std::uint32_t>(::info()->childGroup), static_cast<std::uint32_t>(::info()->defaultThreadEntry),
        tree, 1u);
    if (fruit == 0) {
        const std::uint32_t charaEntry = refEntry(row + 4u);
        SDL_Log("[skins] watermelon: no object from row 0x%08x (%08x %08x %08x %08x %08x %08x): chara 0x%08x, its "
                "+14/+18/+20 elements 0x%08x 0x%08x 0x%08x",
                row, rd(row), rd(row + 4), rd(row + 8), rd(row + 12), rd(row + 16), rd(row + 20), charaEntry,
                charaEntry ? refEntry(charaEntry + 0x14u) : 0u, charaEntry ? refEntry(charaEntry + 0x18u) : 0u,
                charaEntry ? refEntry(charaEntry + 0x20u) : 0u);
        return 0;
    }
    ::kernel::isysAddGroupWithLinkParam(fruit, ::info()->lwsOriGroup, 0, 0);
    const std::uint32_t chara = refEntry(row + 4u);
    const std::int32_t kind = chara != 0 ? static_cast<std::int32_t>(rd(chara + 4u)) : 5;
    if (kind != 5)
        ::kernel::isysAddGroupWithLinkParam(fruit, ::info()->kindGroupTable + kind * 4, 0, 0);
    // CreateScriptAnimationObj gives every child the tree's access switch after InitScriptAnimationObjChildren
    // (InitScriptAnimationObjAccessSwitchAllChild); the pickup probe and the draw read it.
    const std::int8_t sw = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(tree))->collisionEnable;
    ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fruit)), sw);
    // No setScriptAnimationObjChildStatus: the ids stay InitLwsOrientObj's -1, which fruitsFlagSet ignores.
    const ::manager::ScriptLwsOriClass* const lws =
        ::manager::GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fruit)));
    SDL_Log("[skins] watermelon 0x%08x placed at (%.2f %.2f %.2f): tree 0x%08x switch %d, ids %d/%d, row 0x%08x kind "
            "%d (group 0x%08x, fruit group 0x%08x)",
            static_cast<std::uint32_t>(fruit), pos[0], pos[1], pos[2], tree, sw, lws ? lws->treeId : 0,
            lws ? lws->fruitId : 0, row, kind, static_cast<std::uint32_t>(::info()->kindGroupTable + kind * 4),
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->fruitObjGroup)));
    return static_cast<std::uint32_t>(fruit);
}

// The controlDef record's button bit 4, which FRUIT_DEFAULT's control row 35 (kind 0x66) reads as the fall input.
inline void setFallInput(std::uint32_t fruit, bool on) {
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(fruit));
    if (cc == nullptr)
        return;
    ::manager::CharaControlInput* const in = &cc->controlDef;
    in->buttonFlags = on ? (in->buttonFlags | 0x10) : (in->buttonFlags & ~static_cast<std::int64_t>(0x10));
}

inline void release(State& s, const char* why) {
    if (s.fruit != 0 && alive(s.fruit))
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(s.fruit));
    std::uint16_t* const n = stageCount();
    const unsigned before = n != nullptr ? *n : 0u;
    if (before > 1) {
        releaseStageSlotRefPacked(kFruitStagePacked);
    } else if (before == 1) {
        // The last count: the unload runs on its own thread, as the streaming's release does.
        const std::uint64_t obj =
            createScriptObj(static_cast<unsigned int>(::kernel::name_registry::handleOf(
                                ::kernel::name_registry::fn::gamecore::releaseStageSlotRefPacked)),
                            static_cast<unsigned int>(kFruitStagePacked),
                            static_cast<unsigned int>(gcGlobal()->rootPtn), 0x1000u, 0, 1, 0ULL, 0);
        ::kernel::isysAddGroupWithLinkParam(static_cast<std::uint32_t>(obj), cell::gamecore::stageStreamGroup, 0, 0);
    }
    SDL_Log("[skins] watermelon: fruit stage released (%s), count %u before", why, before);
    s = State{};
}

#if AOM_DEBUG_TOOLS
// Puts the player at (x, ground + 0.5, z), keeping his rotation.
inline void putPlayer(float x, float y, float z) {
    const std::int32_t pl = GAMEUTIL_get_player_obj();
    ::manager::LayoutClass* const lc =
        pl != 0 ? ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pl))) : nullptr;
    if (lc == nullptr || lc->quatPtr.addr == 0)
        return;
    alignas(16) float quat[4], pos[4] = {x, y, z, 1.0f};
    std::memcpy(quat, ps2ptr<float>(lc->quatPtr.addr), 16);
    DebugSetObjectGeometry(static_cast<std::uint32_t>(pl), quat, pos);
}

// AOM_SKINS_WATERMELON_GOTO=<ticks>,<x>,<z> (a test tool): that many small-manager ticks after the hold is taken,
// the player is put on the ground at (x, z) once that ground is streamed.
inline void gotoTest(const State& s) {
    static std::int32_t s_after = -2, s_ticks = 0;
    static float s_x = 0, s_z = 0;
    if (s_after == -2) {
        const char* e = std::getenv("AOM_SKINS_WATERMELON_GOTO");
        if (e == nullptr || std::sscanf(e, "%d,%f,%f", &s_after, &s_x, &s_z) != 3)
            s_after = -1;
    }
    if (s_after < 0 || !s.held || ++s_ticks < s_after)
        return;
    float ground = 0;
    if (!groundAt(s_x, kSandY, s_z, ground))
        return;
    s_after = -1;
    SDL_Log("[skins] watermelon test: player put on the ground at (%.2f %.2f %.2f)", s_x, ground, s_z);
    putPlayer(s_x, ground + 0.5f, s_z);
}

// AOM_SKINS_WATERMELON_PUT=<frames>,<dx>,<dz> (a test tool): that many small-manager ticks after the watermelon
// lands, the player is put at its position plus (dx, dz); max HP and the fruit flags are logged around it.
inline void putTest(State& s) {
    static std::int32_t s_after = -2;
    static float s_dx = 0, s_dz = 0;
    static std::int32_t s_ticks = 0, s_logs = 0;
    static std::uint32_t s_hash = 0;
    if (s_after == -2) {
        const char* e = std::getenv("AOM_SKINS_WATERMELON_PUT");
        if (e == nullptr || std::sscanf(e, "%d,%f,%f", &s_after, &s_dx, &s_dz) != 3)
            s_after = -1;
    }
    auto flagsHash = [] {
        std::uint32_t h = 2166136261u;
        const std::uint8_t* const f = fruitsFlags();
        for (int i = 0; i < 400; ++i)
            h = (h ^ f[i]) * 16777619u;
        return h;
    };
    auto maxHp = [] {
        const float* const fw = coopFWork();
        return fw != nullptr ? fw[0x0B] : -1.0f;
    };
    // Once the player is put, the log goes on after the eat releases the hold (s is cleared then).
    if (s_after < 0 || (!s.landed && s_ticks < s_after))
        return;
    ++s_ticks;
    if (s_ticks == s_after) {
        const float pos[3] = {s.landedPos[0] + s_dx, s.landedPos[1] + 0.5f, s.landedPos[2] + s_dz};
        s_hash = flagsHash();
        SDL_Log("[skins] watermelon test: player put at (%.2f %.2f %.2f); max HP %.2f, fruit flags 0x%08x", pos[0],
                pos[1], pos[2], maxHp(), s_hash);
        putPlayer(pos[0], pos[1], pos[2]);
    } else if (s_ticks > s_after && s_logs < 40 && (s_ticks - s_after) % 60 == 0) {
        ++s_logs;
        float p[3] = {};
        objPos(static_cast<std::uint32_t>(GAMEUTIL_get_player_obj()), p);
        SDL_Log("[skins] watermelon test: +%d player (%.2f %.2f %.2f), fruit %s, max HP %.2f, fruit flags 0x%08x%s",
                s_ticks - s_after, p[0], p[1], p[2], s.fruit != 0 ? "there" : "gone", maxHp(), flagsHash(),
                flagsHash() == s_hash ? " (unchanged)" : " (CHANGED)");
    }
}

// The fruit group for the log: how many watermelons (tree id -1) and which tree fruits it holds.
inline void fruitCensus(const char* when) {
    int melons = 0, n = 0;
    char trees[256] = {};
    std::size_t used = 0;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->fruitObjGroup)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        const ::manager::ScriptLwsOriClass* const l =
            ::manager::GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        if (l == nullptr)
            continue;
        ++n;
        if (l->treeId == -1)
            ++melons;
        else if (used + 16 < sizeof trees)
            used += static_cast<std::size_t>(
                std::snprintf(trees + used, sizeof trees - used, " %d/%d", l->treeId, l->fruitId));
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    std::uint16_t* const c = stageCount();
    SDL_Log("[skins] watermelon census (%s): %d in the fruit group, %d watermelon(s), tree fruits:%s; fruit stage "
            "count %u",
            when, n, melons, used ? trees : " none", c ? static_cast<unsigned>(*c) : 0u);
}

// AOM_SKINS_WATERMELON_MOVES=<ticks>,<x>,<y>,<z>;... (a test tool): small-manager ticks after the watermelon first
// lands, the player is put at each point in turn (to leave the beach and come back); the fruit group is logged.
inline void movesTest() {
    static char s_spec[256] = {};
    static int s_state = -2;  // -2 unread, -1 off, >= 0 next move
    static std::int32_t s_ticks = 0;
    if (s_state == -2) {
        const char* e = std::getenv("AOM_SKINS_WATERMELON_MOVES");
        s_state = -1;
        if (e != nullptr && std::strlen(e) < sizeof s_spec) {
            std::strcpy(s_spec, e);
            s_state = 0;
        }
    }
    if (s_state < 0)
        return;
    if (s_ticks == 0 && !state().landed)
        return;
    ++s_ticks;
    if (s_ticks % 300 == 0)
        fruitCensus("tick");
    const char* p = s_spec;
    for (int i = 0; i < s_state && p != nullptr; ++i) {
        p = std::strchr(p, ';');
        if (p != nullptr)
            ++p;
    }
    std::int32_t at = 0;
    float x = 0, y = 0, z = 0;
    if (p == nullptr || std::sscanf(p, "%d,%f,%f,%f", &at, &x, &y, &z) != 4) {
        s_state = -1;
        return;
    }
    if (s_ticks < at)
        return;
    ++s_state;
    fruitCensus("before a move");
    SDL_Log("[skins] watermelon test: move %d, player put at (%.2f %.2f %.2f)", s_state, x, y, z);
    putPlayer(x, y, z);
}
#endif

}  // namespace skins_watermelon

// updateSmallManager, before its range searches (once per play frame).
inline void aom_skinsWatermelonTick() {
    namespace W = skins_watermelon;
    W::State& s = W::state();
    float p[3] = {};
    const bool inBox = W::objPos(static_cast<std::uint32_t>(GAMEUTIL_get_player_obj()), p) && p[0] >= W::kBoxMinX &&
                       p[0] <= W::kBoxMaxX && p[2] >= W::kBoxMinZ && p[2] <= W::kBoxMaxZ;
    const bool want = ::kernel::platform::skins() && !W::watermelonEatenByRecord() && inBox;
#if AOM_DEBUG_TOOLS
    W::movesTest();
#endif
    std::uint16_t* const n = W::stageCount();
    if (s.pending > 0) {
        if (n != nullptr && *n != 0) {
            s.pending = 0;
        } else if (++s.pending > 600) {
            SDL_Log("[skins] watermelon: the fruit stage's load did not start");
            s = W::State{};
        }
    }
    if (s.held && s.pending == 0 && (n == nullptr || *n == 0)) {
        SDL_Log("[skins] watermelon: the fruit stage was unloaded under the hold");
        s = W::State{};
    }
    if (!want) {
        // Our own load is let finish (its trees laid out) before its count goes, so the release does not run under it.
        if (s.held && s.ownLoad && (s.pending > 0 || (W::findTree() == 0 && ++s.deferred < 600)))
            return;
        if (s.held)
            W::release(s, inBox ? "eaten or skins off" : "the player left the beach");
#if AOM_DEBUG_TOOLS
        W::putTest(s);
#endif
        return;
    }
    if (!s.held) {
        if (n == nullptr || *n == 0) {
            // Reached the beach without the cliff top (a load, a warp): the stage is not resident, so ours loads it.
            if (n == nullptr)
                return;
            W::requestLoad();
            s.held = s.ownLoad = true;
            s.pending = 1;
            return;
        }
        addStageSlotRefPacked(W::kFruitStagePacked);
        s.held = true;
        SDL_Log("[skins] watermelon: fruit stage held, count %u, player (%.2f %.2f %.2f)", static_cast<unsigned>(*n),
                p[0], p[1], p[2]);
    }
#if AOM_DEBUG_TOOLS
    W::gotoTest(s);
#endif
    if (s.fruit != 0 && !W::alive(s.fruit)) {
        SDL_Log("[skins] watermelon 0x%08x is gone (eaten or deleted)", s.fruit);
        s.fruit = 0;
        s.done = true;
    }
    if (s.fruit == 0 && !s.done) {
        float ground = 0;
        const std::uint32_t tree = W::findTree();
        if (tree == 0 || !W::groundAt(W::kSpotX, W::kSandY, W::kSpotZ, ground)) {
            if (s.waitLog++ % 600 == 0)
                SDL_Log("[skins] watermelon: waiting for the tree (0x%08x) and the ground under the spot", tree);
            return;
        }
        const std::uint32_t row = W::fruitFRow(tree);
        if (row == 0) {
            s.done = true;
            return;
        }
        const float at[3] = {W::kSpotX, ground + W::kDropHeight, W::kSpotZ};
        s.fruit = W::create(tree, row, at);
        if (s.fruit == 0) {
            SDL_Log("[skins] watermelon: initScriptLwsorientObj made nothing");
            s.done = true;
            return;
        }
#if AOM_DEBUG_TOOLS
        W::fruitCensus("placed");
#endif
    }
    if (s.fruit != 0) {
        const std::uint32_t mode = W::controlModeOf(s.fruit);
        if (!s.falling && mode != 0) {
            if (mode == W::controlModeValue("ControlMode_FRUIT_DEFAULT")) {
                W::setFallInput(s.fruit, true);
            } else {
                W::setFallInput(s.fruit, false);
                s.falling = true;
                SDL_Log("[skins] watermelon falls (mode 0x%08x)", mode);
            }
        }
        if (!s.landed && mode == W::controlModeValue("ControlMode_FRUIT_LAND")) {
            s.landed = true;
            W::objPos(s.fruit, s.landedPos);
            SDL_Log("[skins] watermelon landed at (%.2f %.2f %.2f)", s.landedPos[0], s.landedPos[1], s.landedPos[2]);
        } else if (s.landed && ++s.sinceLanded >= W::kSettleTicks) {
            // The rest height comes from the ground probe under it, not from where it is: FRUIT_LAND can be set
            // with the fruit still above the sand, and a beach collision streamed in after the landing moves the
            // sand under it. Re-probed every kReprobeTicks, so it follows the ground that is loaded now.
            if (s.sinceLanded == W::kSettleTicks || (s.sinceLanded - W::kSettleTicks) % W::kReprobeTicks == 0) {
                float now[3] = {}, ground = 0;
                if (s.sinceLanded == W::kSettleTicks)
                    W::objPos(s.fruit, s.landedPos);
                if (W::objPos(s.fruit, now) && W::groundAt(now[0], W::kSandY, now[2], ground, s.fruit)) {
                    const float y = ground + W::kSitHeight;
                    if (s.sinceLanded == W::kSettleTicks || y != s.landedPos[1])
                        SDL_Log("[skins] watermelon at rest, held at (%.2f %.2f %.2f), ground %.2f", now[0], y, now[2],
                                ground);
                    s.landedPos[1] = y;
                } else if (s.sinceLanded == W::kSettleTicks) {
                    s.landedPos[1] += W::kSitHeight;
                    SDL_Log("[skins] watermelon at rest, no ground under it, held at (%.2f %.2f %.2f)", s.landedPos[0],
                            s.landedPos[1], s.landedPos[2]);
                }
            }
            if (s.sinceLanded == W::kSettleTicks + 120) {
                float now[3] = {};
                W::objPos(s.fruit, now);
                SDL_Log("[skins] watermelon 120 ticks after at (%.2f %.2f %.2f)", now[0], now[1], now[2]);
            }
            W::holdRaised(s.fruit, s.landedPos[1]);
        }
    }
#if AOM_DEBUG_TOOLS
    W::putTest(s);
#endif
}

}  // namespace gamecore
