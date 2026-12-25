#pragma once
// Mods step 7: the game side of the Lua `arena` table,
// in main.cpp's unity build, after mod_colossus_backend.h (whose helpers it uses). An arena is a
// self-contained stage of placed layout objects away from the seamless world's ground: the host loads the stage segments that
// hold the objects' defs (sheets only, as a colossus spawn loads its stage), builds a StageLayout of its own whose
// rows name host GameObjects over those LayoutObjDefs, and hands it to the game's initlayout, which places every
// row through loadStageObjectVisible and loadObj as it places a stage's own layout. The seamless stream is held
// with PauseSeamlessStageManager(1) while the arena stands, as the game's demo flows hold it, and the player goes
// back to where they were on leave. No ported body changes.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_arena_lua_backend.h"
#include "stage_layout_struct.h"
#include "../../manager/collision/col_obj_def_struct.h"
#include "stage_data_struct.h"

namespace gamecore {
namespace mod_arena {

using ::kernel::platform::ArenaCall;
using ::kernel::platform::ArenaPiece;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;

constexpr int kMaxPieces = 128;
constexpr int kMaxStages = 8;
constexpr std::uint32_t kElem = 0x4C;   // StageLayout row (initlayout's stride)
constexpr std::uint32_t kGobj = 0x14;   // GameObject row
constexpr std::uint32_t kSheet = 0x28;  // SheetHeader

enum class State { Off, Entering, Ready, Leaving, Failed };

struct Piece {
    ArenaPiece spec;
    std::uint32_t def = 0;   // the LayoutObjDef's SheetHeader
    int part = 0;            // its row
    std::uint32_t obj = 0;   // the placed object
    bool horseList = false;  // put in the horse's collision list by the arena
};

// The host's StageLayout and GameObjects, in one partition of the low 4 GB: every BackRef's slot lies below it.
struct Block {
    std::uint32_t base = 0;
    std::uint32_t layoutSlot = 0, confWord = 0, layoutSheet = 0, slots = 0, elems = 0, gobjs = 0;
    std::uint32_t objAry = 0, ends = 0, clip = 0;
};

struct Arena {
    State state = State::Off;
    std::string reason, owner;
    bool fiber = false, leaveAsked = false;
    float origin[3] = {0, 0, 0};
    float start[4] = {0, 0, 0, 0};
    bool startY = false, hasOrigin = true;
    float fall = -60.0f;
    int falls = 0;
    std::vector<int> stages;
    std::vector<bool> ownRef;
    std::vector<Piece> pieces;
    int placed = 0;
    std::uint32_t rootFree = 0;  // before the enter
    std::string resident;        // the stages loaded before the enter
    int streamCell[4] = {0, 0, 0, 0};
    // the player before the arena
    bool captured = false;
    float pp[4] = {0, 0, 0, 1}, pq[4] = {0, 0, 0, 1};
    // Agro: 0 stays in the world, 1 beside the start, 2 at horseSpot (arena-local x, z, yaw); she comes anyway when
    // the player rides her in. Her place before the enter, to put her back.
    int horse = 0;
    float horseSpot[3] = {0, 0, 0};
    bool horseIn = false, rodeIn = false;
    float hp[4] = {0, 0, 0, 1}, hq[4] = {0, 0, 0, 1};
    int horseFalls = 0;
    Block mem;
};
inline Arena& arena() {
    static Arena a;
    return a;
}

inline const char* stateName(State s) {
    switch (s) {
    case State::Entering:
        return "entering";
    case State::Ready:
        return "ready";
    case State::Leaving:
        return "leaving";
    case State::Failed:
        return "failed";
    default:
        return "off";
    }
}

inline std::uint32_t backRef(std::uint32_t at, std::uint32_t slot, std::uint32_t index) {
    return (at - slot) | (index << 18);
}

inline const Block& block() {
    Block& b = arena().mem;
    if (b.base != 0)
        return b;
    const std::uint32_t size =
        0x100 + 8u * kMaxPieces + kElem * kMaxPieces + 0x40u * kMaxPieces + 4u * kMaxPieces + 0x100;
    b.base = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(size, 0x40));
    std::memset(ps2ptr<std::uint8_t>(b.base), 0, size);
    b.layoutSlot = b.base;          // the StageLayout's SheetHeader address
    b.confWord = b.base + 0x10;     // a StageConf's +0: initlayout's second argument
    b.layoutSheet = b.base + 0x40;  // the StageLayout's SheetHeader
    b.slots = b.base + 0x100;       // per piece: its GameObject's SheetHeader, its LayoutObjDef's SheetHeader
    b.elems = b.slots + 8u * kMaxPieces;
    b.gobjs = b.elems + kElem * kMaxPieces;  // per piece: SheetHeader then the row, 0x40 apart
    b.objAry = b.gobjs + 0x40u * kMaxPieces;
    b.ends = b.objAry + 4u * kMaxPieces;
    b.clip = b.ends + 0x40;
    return b;
}

// ------------------------------------------------ lookups

inline std::uint32_t symbolValue(const std::string& name) {
    std::int32_t v = 0;
    if (::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(name.c_str())) != 1)
        return 0;
    return static_cast<std::uint32_t>(v);
}
// The SheetHeader of LayoutObjDef `name`, and the row named `part` (or row `index`).
inline bool resolvePiece(Piece& p, std::string& err) {
    const std::uint32_t cls = symbolValue("_LayoutObjDef");
    const std::uint32_t sh = symbolValue("SH_LayoutObjDef" + p.spec.object);
    if (cls == 0 || sh == 0 || !::kernel::ps2mem::isMapped(sh, kSheet) ||
        ps2ptr<::kernel::SheetHeader>(sh)->type.addr != cls) {
        err = "no layout object " + p.spec.object + " is loaded (is its stage in `stages`?)";
        return false;
    }
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sh);
    const std::uint32_t stride = h->type->recordSize;
    int row = -1;
    if (!p.spec.part.empty()) {
        for (std::uint32_t i = 0; i < h->count && row < 0; ++i) {
            const std::uint32_t name = mc::rd(h->dataAdrs + i * stride);
            if (::kernel::ps2mem::isMapped(name, 1) && p.spec.part == ps2ptr<const char>(name))
                row = static_cast<int>(i);
        }
        if (row < 0) {
            err = "layout object " + p.spec.object + " has no part " + p.spec.part;
            return false;
        }
    } else {
        row = p.spec.index;
        if (row < 0 || static_cast<std::uint32_t>(row) >= h->count) {
            err = "layout object " + p.spec.object + " has " + std::to_string(h->count) + " parts; part " +
                  std::to_string(row + 1) + " asked";
            return false;
        }
    }
    p.def = sh;
    p.part = row;
    return true;
}

// ------------------------------------------------ the StageLayout

inline void toWorld(const float l[3], float w[3]) {
    for (int i = 0; i < 3; ++i)
        w[i] = arena().origin[i] + l[i];
}

// One StageLayout row per piece, each naming its own host GameObject over the piece's LayoutObjDef row, so a def
// placed twice makes two objects (loadObj's GameObject branch keeps one object per GameObject row).
inline void buildLayout() {
    Arena& a = arena();
    const Block& b = block();
    const std::uint32_t gobjCls = symbolValue("_GameObject");
    const std::uint32_t layoutCls = symbolValue("_StageLayout");
    const std::uint32_t n = static_cast<std::uint32_t>(a.pieces.size());
    std::memset(ps2ptr<std::uint8_t>(b.slots), 0, (b.objAry - b.slots));
    ::kernel::SheetHeader* const lay = ps2ptr<::kernel::SheetHeader>(b.layoutSheet);
    std::memset(lay, 0, kSheet);
    lay->type.addr = layoutCls;
    lay->count = n;
    lay->dataAdrs = b.elems;
    mc::wr(b.layoutSlot, b.layoutSheet);
    mc::wr(b.confWord, backRef(b.confWord, b.layoutSlot, 0));
    for (std::uint32_t i = 0; i < n; ++i) {
        const Piece& p = a.pieces[i];
        const std::uint32_t gslot = b.slots + 8u * i, dslot = gslot + 4u;
        const std::uint32_t gsh = b.gobjs + 0x40u * i, grow = gsh + 0x28u;
        ::kernel::SheetHeader* const g = ps2ptr<::kernel::SheetHeader>(gsh);
        g->type.addr = gobjCls;
        g->count = 1;
        g->dataAdrs = grow;
        mc::wr(gslot, gsh);
        mc::wr(dslot, p.def);
        mc::wr(grow + 0x0u, backRef(grow, dslot, static_cast<std::uint32_t>(p.part)));
        ps2ptr<GameObject>(grow)->treeId = -1;  // no tree id
        const std::uint32_t e = b.elems + kElem * i;
        StageLayout* const el = ps2ptr<StageLayout>(e);
        el->loadEnable = 1;  // layout auto-create
        el->gameObjectRef.word = backRef(e + offsetof(StageLayout, gameObjectRef), gslot, 0);
        float w[3];
        toWorld(p.spec.pos, w);
        // loadStageObjectVisible places at (-X, Y, -Z) and turns by Euler YXZ (X, -Y, Z) degrees.
        el->posX = -w[0];
        el->posY = w[1];
        el->posZ = -w[2];
        el->rotXDeg = p.spec.pitch;
        el->rotYDeg = -p.spec.yaw;
        el->rotZDeg = p.spec.roll;
        el->scaleX = p.spec.sx;
        el->scaleY = p.spec.sy;
        el->scaleZ = p.spec.sz;
        // HOST CHOICE: +0x40 and +0x44 (loadObj's block words 6 and 7) as nearly every retail row holds them
        // (10.0 and 1); +0x08 0, the value of most rows.
        el->cameraEyeDistance = 10.0f;
        el->unused_44 = 1;
    }
}

inline void unplace() {
    Arena& a = arena();
    const Block& b = block();
    for (std::size_t i = 0; i < a.pieces.size(); ++i) {
        const std::uint32_t grow = b.gobjs + 0x40u * static_cast<std::uint32_t>(i) + 0x28u;
        const std::uint32_t obj = mc::rd(grow + 8u);
        // initlayout's teardown pass, per row: the save-geometry word cleared, then the object unloaded.
        if (obj != 0) {
            if (::manager::LayoutClass* const lc = mc::lcOf(obj))
                lc->saveGeoFunc = 0;
            ::gamecore::unloadObj(static_cast<int>(obj));
        }
        mc::wr(grow + 8u, 0);
        ps2ptr<StageLayout>(b.elems + kElem * static_cast<std::uint32_t>(i))->loadedObj = 0;
        a.pieces[i].obj = 0;
    }
    a.placed = 0;
}

// ------------------------------------------------ rays against the arena's objects

inline int pieceOfObj(std::uint32_t obj) {
    const Arena& a = arena();
    for (std::size_t i = 0; i < a.pieces.size(); ++i)
        if (obj != 0 && a.pieces[i].obj == obj)
            return static_cast<int>(i);
    return -1;
}
// A segment in world space against every placed piece: the hit and its piece.
inline bool ray(const float a[3], const float z[3], float hit[3], int& piece) {
    const Arena& ar = arena();
    const Block& b = block();
    int n = 0;
    for (const Piece& p : ar.pieces)
        if (p.obj != 0)
            ps2ptr<std::int32_t>(b.objAry)[n++] = static_cast<std::int32_t>(p.obj);
    if (n == 0)
        return false;
    float* const ends = ps2ptr<float>(b.ends);
    for (int i = 0; i < 3; ++i) {
        ends[i] = a[i];
        ends[4 + i] = z[i];
    }
    ends[3] = ends[7] = 1.0f;
    std::int32_t* const clip = ps2ptr<std::int32_t>(b.clip);
    std::memset(clip, 0, 0x60);
    if (::manager::ClipCollisionDirectCallBackObjAry(clip, ends, ends + 4, ps2ptr<std::int32_t>(b.objAry), n, nullptr,
                                                     nullptr, nullptr, nullptr, nullptr) == 0)
        return false;
    std::memcpy(hit, reinterpret_cast<const float*>(clip + 0x40 / 4), 12);
    piece = pieceOfObj(static_cast<std::uint32_t>(clip[0]));
    return true;
}
inline bool groundAt(float wx, float wz, float fromY, float& y, int& piece) {
    const float a[3] = {wx, fromY, wz};
    const float z[3] = {wx, fromY - 4000.0f, wz};
    float hit[3];
    if (!ray(a, z, hit, piece))
        return false;
    y = hit[1];
    return true;
}

// ------------------------------------------------ the player

// Agro (the horse group's first object), and whether the player rides her: the rider is node-parented to her, so
// moving her moves him.
inline std::uint32_t agroObj() {
    return mc::wildHorse();
}
inline bool playerRides(std::uint32_t horse) {
    const std::uint32_t p = mc::playerObj();
    return horse != 0 && p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse;
}
// Whether an object's geometry follows one of the arena's pieces.
inline bool onPiece(std::uint32_t obj) {
    ::manager::LayoutClass* const lc = mc::lcOf(obj);
    return lc != nullptr && lc->hasGeometryPointer != 0 &&
           pieceOfObj(static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&lc->geometryPointer))) >= 0;
}
// An object put at a world place and yaw, first let go of an arena piece it stands on. A rider's parent is his
// horse, which this keeps. DebugSetObjectGeometry's reset of a ridden Agro points her controlled target back at
// herself while the rider still controls her, so her script reads her as not ridden (SCRConditionHorseRiddenOn)
// and holds her to a walk; the game's own re-link of a rider to the object he is parented to puts it back.
inline bool placeObj(std::uint32_t obj, const float w[3], float yawDeg) {
    if (mc::lcOf(obj) == nullptr)
        return false;
    const bool ridden = obj == agroObj() && playerRides(obj);
    if (onPiece(obj))
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(obj));
    alignas(16) float pos[4] = {w[0], w[1], w[2], 1.0f};
    alignas(16) float q[4];
    mc::quatOfYaw(mc::deg2rad(yawDeg), q);
    DebugSetObjectGeometry(obj, q, pos);
    if (ridden)
        ::gamecore::nico_ChangePlayerHorseRidingControlWithParentObj(mc::playerObj());
    return true;
}
// The player to a place; riding Agro, she goes there with him.
inline bool placePlayer(const float w[3], float yawDeg) {
    const std::uint32_t p = mc::playerObj();
    ::manager::LayoutClass* const lc = mc::lcOf(p);
    if (lc == nullptr)
        return false;
    const std::uint32_t horse = agroObj();
    if (playerRides(horse))
        return placeObj(horse, w, yawDeg);
    if (lc->hasGeometryPointer != 0)
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p));
    const float yaw = mc::deg2rad(yawDeg);
    alignas(16) float pos[4] = {w[0], w[1], w[2], 1.0f};
    alignas(16) float q[4];
    mc::quatOfYaw(yaw, q);
    DebugSetObjectGeometry(p, q, pos);
    return true;
}
inline bool playerPos(float out[3]) {
    return mc::posOf(mc::playerObj(), out);
}
// The 16 collision lists EntryObjectManagerCollisionGroup files objects in: gcGlobalVar +0x22C + 4 i (list 2 the
// horse's ground, horseColiGroup).
inline std::int32_t coliList(int i) {
    return static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraMoveColiGroup)) + 4 * i;
}
inline bool inList(std::uint32_t obj, std::int32_t list) {
    static std::int32_t buf[1024];
    const int n = std::min(1024, ::kernel::isysGroupCollect(list, buf, 1024));
    return std::find(buf, buf + n, static_cast<std::int32_t>(obj)) != buf + n;
}
// Agro stands on the horse's list only: a piece whose collision entry leaves it out (the game's stage pieces where no
// horse goes) is filed there too, through the game's own EntryObjectManagerCollisionGroup on a copy of its entry with
// that one list's flag; arena.leave takes it out again.
inline void horseCollision(bool on) {
    static const std::uintptr_t s_entry = ::kernel::ps2mem::createPartition(0x50, 0x10);
    const std::int32_t horseList = coliList(2);
    for (Piece& pc : arena().pieces) {
        if (pc.obj == 0)
            continue;
        if (!on) {
            if (pc.horseList)
                ::kernel::isysDeleteGroupWithLinkParam(static_cast<std::int32_t>(pc.obj), horseList, 0, 0);
            pc.horseList = false;
            continue;
        }
        ::manager::LayoutClass* const lc = mc::lcOf(pc.obj);
        std::uint32_t mask = 0;
        for (int i = 0; i < 16; ++i)
            mask |= inList(pc.obj, coliList(i)) ? 1u << i : 0u;
        if ((mask & 4u) == 0 && lc != nullptr && lc->collisionEntry.addr != 0 &&
            static_cast<std::int32_t>(lc->collisionWork) > 0) {
            std::uint8_t* const e = reinterpret_cast<std::uint8_t*>(s_entry);
            std::memcpy(e, ps2ptr<const std::uint8_t>(lc->collisionEntry.addr), 0x50);
            std::memset(e + 0x10, 0, 0x40);
            reinterpret_cast<::manager::ColObjDef*>(e)->groupEnable[2] = 1;
            ::manager::EntryObjectManagerCollisionGroup(static_cast<std::int32_t>(pc.obj),
                                                        static_cast<std::int32_t>(s_entry));
            pc.horseList = inList(pc.obj, horseList);
        }
        std::fprintf(stderr, "[arena]   piece %s collision lists 0x%04x%s\n", pc.spec.object.c_str(), mask,
                     pc.horseList ? ", filed in the horse's list (2)" : "");
    }
}

inline void toStart() {
    Arena& a = arena();
    float w[3];
    toWorld(a.start, w);
    if (!a.startY) {
        float y = 0;
        int piece = -1;
        if (groundAt(w[0], w[2], a.origin[1] + 2000.0f, y, piece))
            w[1] = y + 0.5f;
    }
    placePlayer(w, a.start[3]);
}
// Agro to her spot in the arena: the arena's horse spot, else 8 behind the start; on the ground there.
inline void toHorseSpot() {
    Arena& a = arena();
    const std::uint32_t horse = agroObj();
    if (horse == 0 || playerRides(horse))
        return;
    float l[3] = {a.horseSpot[0], 0.0f, a.horseSpot[1]};
    float yaw = a.horseSpot[2];
    if (a.horse != 2) {
        yaw = a.start[3];
        const float r = mc::deg2rad(yaw);
        l[0] = a.start[0] - 8.0f * std::sin(r);
        l[2] = a.start[2] - 8.0f * std::cos(r);
    }
    float w[3];
    toWorld(l, w);
    float y = 0;
    int piece = -1;
    if (!groundAt(w[0], w[2], a.origin[1] + 2000.0f, y, piece)) {
        toWorld(a.start, w);
        if (!groundAt(w[0], w[2], a.origin[1] + 2000.0f, y, piece))
            y = w[1];
    }
    w[1] = y + 0.5f;
    placeObj(horse, w, yaw);
    std::fprintf(stderr, "[arena] Agro at arena-local (%.2f, %.2f, %.2f) yaw %.1f, ground piece %d\n",
                 w[0] - a.origin[0], w[1] - a.origin[1], w[2] - a.origin[2], yaw, piece + 1);
}

// ------------------------------------------------ enter and leave, on the arena's fiber

inline void fail(const std::string& why);

inline bool loadStage(int stage) {
    return ::gamecore::mod_stage::take(stage, ps2ptr<int>(block().clip));
}
inline void unloadStages() {
    Arena& a = arena();
    for (std::size_t i = 0; i < a.stages.size(); ++i)
        if (a.ownRef[i]) {
            ::gamecore::mod_stage::release(a.stages[i]);
            a.ownRef[i] = false;
        }
}

// The stages with a reference (stage data +0x10), as "stage:refs ...".
inline std::string residentStages() {
    std::string out;
    const int n = static_cast<int>(::gamecore::gcGetNbStages());
    for (int st = 0; st < n; ++st)
        if (std::uint32_t* const sd = gcGetStageData(st))
            if (const std::uint16_t r = reinterpret_cast<const ::gamecore::StageData*>(sd)->refCount)
                out += (out.empty() ? "" : " ") + std::to_string(st) + ":" + std::to_string(r);
    return out;
}

// The stream's centre is the camera, not the player (cameraGridTrackingLoop: gcGlobal cameraPos): its chip
// (getStageChipID) and its grid cell, as the loop takes them.
inline void streamCell(int out[4]) {
    float* const cam = &gcGlobal()->cameraPos[0];
    getStageChipID(cam, &out[0], &out[1]);
    out[2] = static_cast<int>(::vu0::ps2_div((-cam[0] - ::stageOriginWorldX()), ::stageChipSizeX()));
    out[3] = static_cast<int>(::vu0::ps2_div((-cam[2] - ::stageOriginWorldZ()), ::stageChipSizeZ()));
}

inline void doLeave(bool restore) {
    Arena& a = arena();
    a.state = State::Leaving;
    const std::uint32_t horse = agroObj();
    const bool riding = playerRides(horse);
    for (const std::uint32_t o : {mc::playerObj(), a.horseIn ? horse : 0u})
        if (o != 0 && onPiece(o))
            ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(o));
    horseCollision(false);
    unplace();
    mc::waitFrames(5);
    unloadStages();
    // The stream runs again only once the camera has followed the player back to the cell it streamed before the
    // enter: the unpause's reload keeps only the areas around the camera.
    int frames = 0;
    if (restore && a.captured) {
        // Riding, Agro takes him back: to her own place if he rode in, else to his.
        if (riding && a.horseIn && a.rodeIn)
            placeObj(horse, a.hp, mc::rad2deg(mc::yawOfQuat(a.hq)));
        else
            placePlayer(a.pp, mc::rad2deg(mc::yawOfQuat(a.pq)));
        if (!riding && a.horseIn)
            placeObj(horse, a.hp, mc::rad2deg(mc::yawOfQuat(a.hq)));
        a.horseIn = false;
        a.captured = false;
        for (int now[4]; frames < 300; ++frames) {
            mc::waitFrames(1);
            streamCell(now);
            if (std::equal(now, now + 4, a.streamCell))
                break;
        }
    }
    ::gamecore::PauseSeamlessStageManager(0);
    mc::waitFrames(30);
    std::uint32_t rf = 0, rl = 0;
    mc::heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rf, rl);
    const std::string now = residentStages();
    std::fprintf(stderr,
                 "[arena] left: %d falls (%d of Agro's), riding %d, the camera back in %d frames, root free %.2f MB "
                 "(%.2f before the enter), resident stages %s\n",
                 a.falls, a.horseFalls, riding ? 1 : 0, frames, rf / 1048576.0, a.rootFree / 1048576.0,
                 now == a.resident ? "as before" : ("changed: " + a.resident + " -> " + now).c_str());
}

inline void fail(const std::string& why) {
    Arena& a = arena();
    std::fprintf(stderr, "[arena] enter failed: %s\n", why.c_str());
    doLeave(true);
    a.state = State::Failed;
    a.reason = why;
}

inline void doEnter() {
    Arena& a = arena();
    std::uint32_t rf0 = 0, rl = 0;
    mc::heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rf0, rl);
    a.rootFree = rf0;
    a.resident = residentStages();
    streamCell(a.streamCell);
    const std::uint32_t p = mc::playerObj();
    ::manager::LayoutClass* const lc = mc::lcOf(p);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0)
        return fail("no player object");
    std::memcpy(a.pp, ps2ptr<const float>(lc->posPtr.addr), 16);
    std::memcpy(a.pq, ps2ptr<const float>(lc->quatPtr.addr), 16);
    a.captured = true;
    {
        const std::uint32_t horse = agroObj();
        a.rodeIn = playerRides(horse);
        ::manager::LayoutClass* const hl = mc::lcOf(horse);
        a.horseIn = (a.horse != 0 || a.rodeIn) && hl != nullptr && hl->posPtr.addr != 0 && hl->quatPtr.addr != 0;
        if (a.horseIn) {
            std::memcpy(a.hp, ps2ptr<const float>(hl->posPtr.addr), 16);
            std::memcpy(a.hq, ps2ptr<const float>(hl->quatPtr.addr), 16);
        }
    }
    if (!a.hasOrigin)
        for (int i = 0; i < 3; ++i)
            a.origin[i] += a.pp[i];
    ::gamecore::PauseSeamlessStageManager(1);
    a.ownRef.assign(a.stages.size(), false);
    for (std::size_t i = 0; i < a.stages.size(); ++i) {
        const bool ok = loadStage(a.stages[i]);
        a.ownRef[i] = gcGetStageData(a.stages[i]) != nullptr;
        if (!ok)
            return fail("stage " + std::to_string(a.stages[i]) + "'s sheets did not load");
    }
    mc::waitFrames(30);
    for (Piece& pc : a.pieces) {
        std::string err;
        if (!resolvePiece(pc, err))
            return fail(err);
    }
    buildLayout();
    initlayout(static_cast<int>(::kernel::rootPtn), static_cast<int>(block().confWord), -1, ~0ull, 1, 0);
    a.placed = 0;
    for (std::size_t i = 0; i < a.pieces.size(); ++i) {
        a.pieces[i].obj = mc::rd(block().gobjs + 0x40u * static_cast<std::uint32_t>(i) + 0x28u + 8u);
        a.placed += a.pieces[i].obj != 0 ? 1 : 0;
    }
    if (a.placed == 0)
        return fail("initlayout placed none of the " + std::to_string(a.pieces.size()) + " pieces");
    mc::waitFrames(2);
    toStart();
    if (a.horseIn)
        horseCollision(true);
    if (a.horseIn && !a.rodeIn)
        toHorseSpot();
    std::uint32_t rf1 = 0;
    mc::heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), rf1, rl);
    std::fprintf(stderr,
                 "[arena] entered for %s: %d of %zu pieces placed at origin (%.1f, %.1f, %.1f), %zu stages, root "
                 "free %.2f -> %.2f MB, Agro %s\n",
                 a.owner.c_str(), a.placed, a.pieces.size(), a.origin[0], a.origin[1], a.origin[2], a.stages.size(),
                 rf0 / 1048576.0, rf1 / 1048576.0,
                 !a.horseIn ? "left in the world"
                 : a.rodeIn ? "ridden in"
                            : "brought beside the start");
    for (std::size_t i = 0; i < a.pieces.size(); ++i) {
        float w[3] = {0, 0, 0};
        mc::posOf(a.pieces[i].obj, w);
        std::fprintf(stderr, "[arena]   piece %zu %s part %d: obj 0x%08x at (%.2f, %.2f, %.2f)\n", i + 1,
                     a.pieces[i].spec.object.c_str(), a.pieces[i].part + 1, a.pieces[i].obj, w[0], w[1], w[2]);
    }
    a.state = State::Ready;
}

inline void fiberEntry(void*) {
    Arena& a = arena();
    doEnter();
    while (a.state == State::Ready && !a.leaveAsked) {
        float w[3];
        if (playerPos(w) && w[1] < a.origin[1] + a.fall) {
            ++a.falls;
            std::fprintf(stderr, "[arena] the player fell to y %.2f: back to the start (%d)\n", w[1], a.falls);
            toStart();
        }
        const std::uint32_t horse = agroObj();
        if (a.horseIn && !playerRides(horse) && mc::posOf(horse, w) && w[1] < a.origin[1] + a.fall) {
            ++a.horseFalls;
            std::fprintf(stderr, "[arena] Agro fell to y %.2f: back to her spot (%d)\n", w[1], a.horseFalls);
            toHorseSpot();
        }
        ::gamecore::scrRun();
    }
    if (a.state == State::Ready) {
        doLeave(true);
        a.state = State::Off;
    }
    a.leaveAsked = false;
    a.fiber = false;
}

// ------------------------------------------------ the dispatch from Lua

inline float num(const ArenaCall& c, std::size_t i, float def = 0.0f) {
    return i < c.num.size() ? static_cast<float>(c.num[i]) : def;
}
inline void localOut(ArenaCall& c, const float w[3]) {
    for (int i = 0; i < 3; ++i)
        c.out.push_back(w[i] - arena().origin[i]);
}

inline bool dispatch(ArenaCall& c) {
    Arena& a = arena();
    const std::string& op = c.op;
    if (op == "enter") {
        if (a.fiber || a.state == State::Entering || a.state == State::Ready || a.state == State::Leaving) {
            c.err = "an arena is already standing; leave it first";
            return false;
        }
        if (c.pieces.empty() || c.pieces.size() > static_cast<std::size_t>(kMaxPieces) ||
            c.stages.size() > static_cast<std::size_t>(kMaxStages)) {
            c.err = "an arena needs 1 to " + std::to_string(kMaxPieces) + " pieces and at most " +
                    std::to_string(kMaxStages) + " stages";
            return false;
        }
        for (int st : c.stages)
            if (gcGetStageData(st) == nullptr) {
                c.err = "stage " + std::to_string(st) + " has no stage data";
                return false;
            }
        const Block keep = a.mem;
        a = Arena{};
        a.mem = keep;
        a.owner = c.str;
        for (int i = 0; i < 3; ++i)
            a.origin[i] = num(c, static_cast<std::size_t>(i));
        for (int i = 0; i < 4; ++i)
            a.start[i] = num(c, static_cast<std::size_t>(3 + i));
        a.startY = num(c, 7) != 0.0f;
        a.fall = num(c, 8, -60.0f);
        a.hasOrigin = num(c, 9) != 0.0f;
        a.horse = static_cast<int>(num(c, 10));
        for (int i = 0; i < 3; ++i)
            a.horseSpot[i] = num(c, static_cast<std::size_t>(11 + i));
        a.stages = c.stages;
        for (const ArenaPiece& ps : c.pieces) {
            Piece p;
            p.spec = ps;
            a.pieces.push_back(p);
        }
        a.state = State::Entering;
        a.fiber = true;
        ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&fiberEntry), nullptr,
                                      static_cast<int>(::kernel::rootPtn), 0x10000, 0, 8, nullptr);
        return true;
    }
    if (op == "leave") {
        if (a.state != State::Ready) {
            c.err = std::string("the arena is ") + stateName(a.state);
            return false;
        }
        a.leaveAsked = true;
        return true;
    }
    if (op == "state") {
        c.outStr = stateName(a.state);
        if (!a.reason.empty())
            c.outStr += "|" + a.reason;
        return true;
    }
    if (op != "info" && a.state != State::Ready) {
        c.err = std::string("the arena is ") + stateName(a.state);
        return false;
    }
    if (op == "info") {
        for (float v : {a.origin[0], a.origin[1], a.origin[2]})
            c.out.push_back(v);
        c.out.push_back(static_cast<double>(a.pieces.size()));
        c.out.push_back(a.placed);
        c.out.push_back(a.falls);
        return true;
    }
    if (op == "to_world") {
        const float l[3] = {num(c, 0), num(c, 1), num(c, 2)};
        float w[3];
        toWorld(l, w);
        for (float v : w)
            c.out.push_back(v);
        return true;
    }
    if (op == "ground") {
        float w[3];
        const float l[3] = {num(c, 0), 0.0f, num(c, 1)};
        toWorld(l, w);
        float y = 0;
        int piece = -1;
        if (groundAt(w[0], w[2], a.origin[1] + 2000.0f, y, piece)) {
            c.out.push_back(y - a.origin[1]);
            c.out.push_back(piece + 1);
        }
        return true;
    }
    if (op == "ray") {
        const float la[3] = {num(c, 0), num(c, 1), num(c, 2)}, lz[3] = {num(c, 3), num(c, 4), num(c, 5)};
        float wa[3], wz[3], hit[3];
        toWorld(la, wa);
        toWorld(lz, wz);
        int piece = -1;
        if (ray(wa, wz, hit, piece)) {
            localOut(c, hit);
            c.out.push_back(piece + 1);
        }
        return true;
    }
    if (op == "player") {
        const std::uint32_t p = mc::playerObj();
        ::manager::LayoutClass* const lc = mc::lcOf(p);
        if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0) {
            c.err = "no player object";
            return false;
        }
        const float* w = ps2ptr<const float>(lc->posPtr.addr);
        localOut(c, w);
        c.out.push_back(mc::rad2deg(mc::yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr))));
        float y = 0;
        int piece = -1;
        const bool ground = groundAt(w[0], w[2], w[1] + 1.0f, y, piece);
        c.out.push_back(ground ? piece + 1 : 0);
        c.out.push_back(ground ? w[1] - y : -1.0f);
        c.out.push_back(
            lc->hasGeometryPointer != 0 ? pieceOfObj(static_cast<std::uint32_t>(lc->geometryPointer.object)) + 1 : 0);
        c.outStr = mc::playerModeName(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))->controlMode);
        return true;
    }
    if (op == "place_player") {
        const float l[3] = {num(c, 0), num(c, 1), num(c, 2)};
        float w[3];
        toWorld(l, w);
        placePlayer(w, num(c, 3));
        return true;
    }
    c.err = "unknown operation " + op;
    return false;
}

}  // namespace mod_arena
}  // namespace gamecore
