#pragma once
// Developer mode's colossus workbench: a window beside the Mods window and the
// Lua `workbench` table, both on the colossus module (mod_colossus_backend.h). Hot reload of a mod group (despawn, the
// segment's release, a pack from the group's folder off the main thread, the virtual disc's slot and the header copy
// moved, a spawn again), spawn beside the player, the game transport and the free camera, a motion player, the
// brain's state, a grab test on a chosen triangle, the player toggles and the climb checker's findings on the body.
// main.cpp's unity build, after the F1 tools it reuses (AOM_DEBUG_TOOLS); nothing here changes
// a ported body.
#if AOM_MOD_HOOKS
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../../kernel/platform/mod_lua_backend.h"
#include "mod_colossus_backend.h"
#if AOM_DEBUG_TOOLS
#include "../../debug/camera/free_cam.h"
#include "../../debug/player_cheats_backend.h"
#include "../../debug/ui/collision_viz.h"
#include "../../debug/ui/game_transport.h"
#include "../../manager/debug/debug_draw_backend.h"
#include "../ui/title_character_backend.h"
#include <imgui.h>
#endif

namespace gamecore {
namespace mod_colossus {

#if AOM_DEBUG_TOOLS
namespace wb {

namespace pc = ::aom::dbg::player_cheats;
using ::kernel::platform::ModClimbItem;

struct PackResult {
    std::atomic<bool> done{false};
    bool ok = false;
    std::vector<std::uint8_t> blob;
    std::size_t entries = 0;
    std::string err;
};

struct Reload {
    bool busy = false;
    int handle = 0;
    std::string phase = "idle", message, mod, group;
    std::chrono::steady_clock::time_point t0;
};

struct Grab {
    bool busy = false;
    std::string state = "idle", mode, targetClass, heldClass;
    int handle = 0, group = -1, tri = 0, point = 0;
    bool held = false;
    int heldGroup = -1, heldTri = -1, heldPoint = 0, ticks = 0;
    float distance = 0;
};

struct Bench {
    bool started = false;
    int target = 0;  // the colossus the window works on
    Reload reload;
    Grab grab;
    bool noDamage = false, infiniteGrip = false, holdStuck = false, damageApplied = false;
    // the motion player
    int motionsOf = 0;
    std::vector<std::string> motions;
    int motionSel = 0;
    bool motionLoop = true;
    float motionRate = 1.0f, motionFrame = 0.0f;
    // spawn
    int groupSel = 0;
    float spawnScale = 3.0f, spawnDistance = 0.0f;
    // the climb checker's report on the body
    int climbOf = 0;
    std::vector<ModClimbItem> climb;
    std::string climbFrom;
    int climbSel = -1;
    bool climbShow = true;
    // a triangle picked with the free camera's centre, or typed
    int pickGroup = -1, pickTri = 0, pickPoint = 0;
    std::deque<std::string> log;
};
inline Bench& bench() {
    static Bench s;
    return s;
}

inline void say(const std::string& line) {
    std::fprintf(stderr, "[workbench] %s\n", line.c_str());
    std::fflush(stderr);
    Bench& st = bench();
    st.log.push_back(line);
    while (st.log.size() > 40)
        st.log.pop_front();
}

inline bool developer() {
    return ::kernel::platform::modsDeveloperMode();
}

// The mod group a colossus was spawned from (its stage is that group's segment); false for a disc stage.
inline bool groupOf(const Slot& s, std::string& mod, std::string& name) {
    ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    std::lock_guard<std::recursive_mutex> lock(o.mu);
    for (const ::kernel::NicoOverlay::ModGroup& g : o.modGroups)
        if (g.segment == s.stage && !g.tex) {
            mod = g.mod;
            name = g.name;
            return true;
        }
    return false;
}

inline std::uint16_t stageRefs(int stage) {
    std::uint32_t* const sd = gcGetStageData(stage);
    return sd != nullptr ? reinterpret_cast<const ::gamecore::StageData*>(sd)->refCount : 0;
}

inline double seconds(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// ------------------------------------------------ hot reload, on the service fiber

inline void reloadFail(Reload& r, const std::string& why) {
    r.phase = "failed";
    r.message = why;
    r.busy = false;
    say("reload " + std::to_string(r.handle) + " failed: " + why);
}

inline void reloadJob(int handle) {
    Reload& r = bench().reload;
    Slot* s = slotOf(handle);
    if (s == nullptr || s->state != State::Ready)
        return reloadFail(r, "the colossus is not up");
    // What the spawn was given, at the place the colossus stands now.
    Slot fresh;
    fresh.handle = s->handle;
    fresh.object = s->object;
    fresh.stage = s->stage;
    fresh.texStages = s->texStages;
    float at[3] = {s->x, s->y, s->z};
    posOf(s->obj, at);
    fresh.x = at[0];
    fresh.z = at[2];
    fresh.hasY = s->hasY;
    fresh.y = s->y;
    fresh.scale = s->scale;
    fresh.yaw = s->yaw;
    fresh.sole = s->sole;
    fresh.clearance = s->clearance;
    fresh.life = s->life;
    fresh.points = s->points;
    fresh.gridHalf = s->gridHalf;
    fresh.follow = s->follow;
    fresh.feet = s->specFeet;
    fresh.specFeet = s->specFeet;
    fresh.onPose = s->onPose;
    fresh.brainPaused = s->brainPaused;
    const std::filesystem::path dir = ::kernel::platform::modsGroupFolder(r.mod, r.group);

    r.phase = "despawning";
    r.message = "unloading the colossus and its group";
    std::uint32_t free0 = 0, largest = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), free0, largest);
    doDespawn(*s);
    s = slotOf(handle);
    if (s == nullptr)
        return reloadFail(r, "the colossus's slot went away");
    s->state = State::Loading;  // held through the pack: a spawn meanwhile clears only Gone and Failed slots
    s->reason.clear();
    std::uint32_t free1 = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), free1, largest);
    const std::uint16_t refs = stageRefs(fresh.stage);
    say("reload " + std::to_string(handle) + ": despawned, stage " + std::to_string(fresh.stage) + " refcount " +
        std::to_string(refs) + ", root free " + std::to_string(free0 / 1048576.0) + " -> " +
        std::to_string(free1 / 1048576.0) + " MB");

    bool placed = false;
    if (refs != 0) {
        r.message = "the group's stage is still held (" + std::to_string(refs) + "); spawning it as it was";
    } else {
        r.phase = "packing";
        r.message = "packing groups/" + r.group + " from the mod";
        auto pack = std::make_shared<PackResult>();
        std::thread([pack, dir] {
            pack->ok = ::kernel::platform::modsPackGroupFolder(dir, pack->blob, pack->entries, pack->err);
            pack->done = true;
        }).detach();
        int frames = 0;
        while (!pack->done) {
            waitFrames(1);
            ++frames;
        }
        if (!pack->ok) {
            r.message = "the group did not pack: " + pack->err + "; spawning it as it was";
        } else {
            r.phase = "placing";
            std::string err;
            const std::size_t bytes = pack->blob.size();
            const std::vector<std::uint32_t> offsets = ::kernel::nicoOverlay().replaceModGroup(
                r.mod, r.group, std::make_shared<const std::vector<std::uint8_t>>(std::move(pack->blob)), err);
            if (offsets.empty()) {
                r.message = "the group was not put in place: " + err + "; spawning it as it was";
            } else {
                ::gamecore::titleChar::refreshHeaderCopy(offsets);
                placed = true;
                say("reload " + std::to_string(handle) + ": packed " + std::to_string(pack->entries) + " entries, " +
                    std::to_string(bytes) + " bytes in " + std::to_string(frames) + " frames");
            }
        }
    }

    r.phase = "spawning";
    if (placed)
        r.message = "spawning the colossus from the new group";
    fresh.state = State::Loading;
    *s = std::move(fresh);
    doSpawn(*s);
    s = slotOf(handle);
    if (s == nullptr || s->state != State::Ready)
        return reloadFail(r,
                          s != nullptr && !s->reason.empty() ? "the spawn failed: " + s->reason : "the spawn failed");
    for (int i = 0; i < 600 && !s->brainUp; ++i) {
        waitFrames(1);
        s = slotOf(handle);
        if (s == nullptr)
            return reloadFail(r, "the colossus's slot went away");
    }
    host().events.push_back({handle, ::kernel::platform::kColossusReloaded});
    std::uint32_t free2 = 0;
    heapWalk(static_cast<std::uint32_t>(::kernel::rootPtn), free2, largest);
    r.phase = placed ? "done" : "failed";
    if (placed)
        r.message = "reloaded in " + std::to_string(seconds(r.t0)).substr(0, 4) + " s";
    r.busy = false;
    say("reload " + std::to_string(handle) + ": " + r.phase + ": " + r.message + "; spawned again, root free " +
        std::to_string(free2 / 1048576.0) + " MB");
}

inline bool startReload(int handle, std::string& err) {
    Bench& st = bench();
    Slot* s = slotOf(handle);
    if (st.reload.busy) {
        err = "a reload is running";
        return false;
    }
    if (s == nullptr || s->state != State::Ready || !s->brainUp) {
        err = "colossus " + std::to_string(handle) + " is not ready";
        return false;
    }
    if (s->fight) {
        err = "the colossus is in a fight; end it first";
        return false;
    }
    std::string mod, name;
    if (!groupOf(*s, mod, name)) {
        err = "the colossus is not from a mod's asset group";
        return false;
    }
    for (const Slot& x : host().slots)
        if (&x != s && x.stage == s->stage &&
            (x.state == State::Loading || x.state == State::Ready || x.state == State::Unloading)) {
            err = "colossus " + std::to_string(x.handle) + " is from the same group; despawn it first";
            return false;
        }
    Reload& r = st.reload;
    r = Reload{};
    r.busy = true;
    r.handle = handle;
    r.mod = mod;
    r.group = name;
    r.phase = "queued";
    r.message = "reloading " + mod + "/" + name;
    r.t0 = std::chrono::steady_clock::now();
    say("reload " + std::to_string(handle) + ": " + mod + "/" + name + " from " + [&] {
        const std::u8string u = ::kernel::platform::modsGroupFolder(mod, name).u8string();
        return std::string(u.begin(), u.end());
    }());
    host().jobs.push_back([handle] { reloadJob(handle); });
    startService();
    return true;
}

// ------------------------------------------------ the body's triangles

struct TriPick {
    cs::Tri t;
    bool found = false;
    float corner[3][3] = {};
    float centre[3] = {};
    float normal[3] = {0, 1, 0};
    std::uint64_t attr = 0;
};

inline std::uint64_t attrOf(std::uint32_t coll, const cs::Tri& t) {
    const ::manager::CollisionDbHeader* const h = ps2ptr<const ::manager::CollisionDbHeader>(coll);
    const std::uint32_t n = cs::attrCount(coll), idx = t.attrIndex();
    return idx < n && h->attributes.addr != 0 ? cs::rd64(h->attributes.addr + idx * 16u) : 0;
}

inline const char* gripClass(std::uint64_t a) {
    if ((a & cs::kWeakMask) != 0)
        return "weak point";
    if ((a & 2) != 0)
        return "slippery (SLIP: the hands slide off)";
    if ((a & 5) != 0)
        return "climbable (GRIP or BOSS, SLIP clear)";
    return "not climbable (no GRIP or BOSS bit)";
}

inline void cornersOf(std::uint32_t obj, const cs::Tri& t, float out[3][3]) {
    const std::int32_t ent[2] = {static_cast<std::int32_t>(obj), static_cast<std::int32_t>(t.packed())};
    alignas(16) std::int32_t vp[4] = {};
    ::manager::hostCollisionTriangleCorners(ent, vp);
    for (int e = 0; e < 3; ++e)
        std::memcpy(out[e], ps2ptr<float>(static_cast<std::uint32_t>(vp[e])), 12);
}

// The tri-th triangle of collision group `group`, in forEachTri's order, or a weak point's first triangle.
inline TriPick findTri(Slot& s, int group, int tri, int point) {
    TriPick p;
    const std::uint32_t coll = collOf(s);
    if (coll == 0)
        return p;
    std::uint32_t packed = 0xFFFFFFFFu;
    if (point > 0 && point <= kMaxPoints && s.surf != nullptr && !s.surf->tris[point - 1].empty())
        packed = s.surf->tris[point - 1].front().packed;
    int k = 0;
    cs::forEachTri(coll, [&](const cs::Tri& t) {
        if (p.found)
            return;
        if (packed != 0xFFFFFFFFu ? t.packed() == packed : (t.gi == group && k++ == tri)) {
            p.t = t;
            p.found = true;
        }
    });
    if (!p.found)
        return p;
    cornersOf(s.obj, p.t, p.corner);
    float e1[3], e2[3];
    vsub3(p.corner[1], p.corner[0], e1);
    vsub3(p.corner[2], p.corner[0], e2);
    vcross(e1, e2, p.normal);
    vnorm(p.normal);
    for (int k2 = 0; k2 < 3; ++k2)
        p.centre[k2] = (p.corner[0][k2] + p.corner[1][k2] + p.corner[2][k2]) / 3.0f;
    // Outward: away from the root.
    float root[3] = {0, 0, 0}, out[3];
    posOf(s.obj, root);
    vsub3(p.centre, root, out);
    if (vdot(out, p.normal) < 0.0f)
        for (float& v : p.normal)
            v = -v;
    p.attr = attrOf(coll, p.t);
    return p;
}

// The (group, index in group) of a packed triangle id.
inline bool triIndex(Slot& s, std::uint32_t packed, int& group, int& tri) {
    const std::uint32_t coll = collOf(s);
    if (coll == 0)
        return false;
    bool found = false;
    int k = 0, gi = -1;
    cs::forEachTri(coll, [&](const cs::Tri& t) {
        if (found)
            return;
        if (t.gi != gi) {
            gi = t.gi;
            k = 0;
        }
        if (t.packed() == packed) {
            group = t.gi;
            tri = k;
            found = true;
        }
        ++k;
    });
    return found;
}

// ------------------------------------------------ the grab test, on the service fiber

inline void grabJob() {
    Grab& g = bench().grab;
    Slot* s = slotOf(g.handle);
    auto end = [&](const std::string& st) {
        g.state = st;
        g.busy = false;
        say("grab " + std::to_string(g.handle) + " group " + std::to_string(g.group) + " tri " + std::to_string(g.tri) +
            " (" + g.targetClass + "): " + st +
            (g.held ? ", held group " + std::to_string(g.heldGroup) + " tri " + std::to_string(g.heldTri) + " point " +
                          std::to_string(g.heldPoint) + " (" + g.heldClass + ")"
                    : "") +
            ", mode " + g.mode + ", after " + std::to_string(g.ticks) + " ticks, " +
            std::to_string(g.distance).substr(0, 5) + " from the target");
    };
    if (s == nullptr || s->state != State::Ready)
        return end("failed: the colossus is not up");
    TriPick p = findTri(*s, g.group, g.tri, g.point);
    if (!p.found)
        return end("failed: no such triangle");
    if (g.point > 0)
        triIndex(*s, p.t.packed(), g.group, g.tri);
    g.targetClass = gripClass(p.attr);
    const std::uint32_t player = playerObj();
    ::manager::LayoutClass* const lc = lcOf(player);
    if (lc == nullptr || lc->posPtr.addr == 0)
        return end("failed: no player object");
    if (lc->hasGeometryPointer != 0)
        ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(player));
    // A top is stood on and held there; a side is fallen against, the hands at the triangle's middle.
    const bool top = p.normal[1] > 0.6f;
    alignas(16) float pos[4] = {p.centre[0] + p.normal[0] * (top ? 0.2f : 0.9f),
                                p.centre[1] + (top ? 0.4f : p.normal[1] * 0.9f - 1.3f),
                                p.centre[2] + p.normal[2] * (top ? 0.2f : 0.9f), 1.0f};
    const float yaw = top ? rootYaw(*s) : std::atan2(-p.normal[0], -p.normal[2]);
    alignas(16) float q[4];
    quatOfYaw(yaw, q);
    DebugSetObjectGeometry(player, q, pos);
    std::string bad;
    ::kernel::hostPadPress().bits = buttonBits("r1", bad);
    ::kernel::hostPadPress().ticks = 150;
    g.state = "running";
    for (g.ticks = 0; g.ticks < 120; ++g.ticks) {
        waitFrames(1);
        s = slotOf(g.handle);
        if (s == nullptr || s->state != State::Ready)
            return end("failed: the colossus went away");
        if (playerOnBody(s->obj))
            break;
    }
    if (g.ticks < 120)
        waitFrames(20);  // the hold settles on the triangle the grip keeps
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(player));
    g.mode = cc != nullptr ? playerModeName(cc->controlMode) : "?";
    ::manager::LayoutClass* const now = lcOf(player);
    if (now != nullptr && now->posPtr.addr != 0) {
        const float* pp = ps2ptr<const float>(now->posPtr.addr);
        const float d[3] = {pp[0] - p.centre[0], pp[1] - p.centre[1], pp[2] - p.centre[2]};
        g.distance = vlen(d);
    }
    g.held = s != nullptr && playerOnBody(s->obj);
    if (!g.held)
        return end("missed");
    const std::uint32_t packed = now->geometryPointer.parentNodeId;
    triIndex(*s, packed, g.heldGroup, g.heldTri);
    const cs::Tri ht = cs::triOf(collOf(*s), packed);
    g.heldClass = gripClass(attrOf(collOf(*s), ht));
    g.heldPoint = 0;
    if (s->surf != nullptr)
        for (int i = 0; i < kMaxPoints && g.heldPoint == 0; ++i)
            for (const TriRef& r : s->surf->tris[i])
                if (r.packed == packed) {
                    g.heldPoint = i + 1;
                    break;
                }
    end(g.heldGroup == g.group && g.heldTri == g.tri ? "held the target" : "held");
}

inline bool startGrab(int handle, int group, int tri, int point, std::string& err) {
    Grab& g = bench().grab;
    Slot* s = slotOf(handle);
    if (g.busy) {
        err = "a grab test is running";
        return false;
    }
    if (s == nullptr || s->state != State::Ready || !s->brainUp) {
        err = "colossus " + std::to_string(handle) + " is not ready";
        return false;
    }
    if (point <= 0 && group < 0) {
        err = "name a group and triangle, or a weak point";
        return false;
    }
    if (!findTri(*s, group, tri, point).found) {
        err = point > 0 ? "weak point " + std::to_string(point) + " has no triangles"
                        : "group " + std::to_string(group) + " has no triangle " + std::to_string(tri);
        return false;
    }
    g = Grab{};
    g.busy = true;
    g.state = "queued";
    g.handle = handle;
    g.group = group;
    g.tri = tri;
    g.point = point;
    host().jobs.push_back([] { grabJob(); });
    startService();
    return true;
}

// ------------------------------------------------ motions

// Every motion record around the character's default one, by its short name (the part after "<asset>_" of its
// animation's file name, or the record's own name).
inline std::vector<std::string> motionList(Slot& s) {
    std::vector<std::string> out;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj));
    const std::uint32_t base = cc != nullptr ? static_cast<std::uint32_t>(cc->defaultMotion) : 0u;
    if (base < 0x10000u)
        return out;
    auto shortName = [](const char* full) {
        std::string n(full);
        const std::size_t slash = n.find_last_of('/');
        if (slash != std::string::npos)
            n = n.substr(slash + 1);
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".anb") == 0)
            n.resize(n.size() - 4);
        return n;
    };
    // A record's name is printable text: the table's neighbours hold other data whose first word can point anywhere.
    auto named = [](const char* n) {
        if (n[0] == 0)
            return false;
        for (int i = 0; n[i] != 0; ++i)
            if (i > 96 || static_cast<unsigned char>(n[i]) < 0x20 || static_cast<unsigned char>(n[i]) > 0x7E)
                return false;
        return true;
    };
    std::vector<std::uint32_t> recs;
    for (const int dir : {-1, 1})
        for (std::int32_t k = dir < 0 ? 1 : 0; k < 512; ++k) {
            const std::uint32_t rec = base + static_cast<std::uint32_t>(dir * k) * kMotionStride;
            if (!::kernel::ps2mem::isMapped(rec, kMotionStride) || !named(motionName(rec)) ||
                (motionRecordName(rec)[0] != 0 && !named(motionRecordName(rec))))
                break;
            if (dir < 0)
                recs.insert(recs.begin(), rec);
            else
                recs.push_back(rec);
        }
    for (std::uint32_t rec : recs) {
        const char* own = motionRecordName(rec);
        const std::string n = own[0] != 0 ? std::string(own) : shortName(motionName(rec));
        if (std::find(out.begin(), out.end(), n) == out.end())
            out.push_back(n);
    }
    return out;
}

// The game side of `motion` with the hold: the motion as a loop at rate 0 and its frame set.
inline bool holdMotionFrame(Slot& s, const std::string& name, float frame, std::string& err) {
    ColossusCall c;
    c.op = "motion";
    c.handle = s.handle;
    c.str = name;
    c.num = {0.0, 1.0, 0.0};
    if (!dispatch(c)) {
        err = c.err;
        return false;
    }
    const float frames =
        static_cast<float>(::manager::GetMotionResourceFrames(static_cast<std::int32_t>(s.motRec) + 0x50));
    s.motFrame = std::fmax(0.0f, frames > 1.0f ? std::fmin(frame, frames - 1.0f) : frame);
    return true;
}

// ------------------------------------------------ once a frame

inline void applyToggles() {
    Bench& st = bench();
    const std::uint32_t player = playerObj();
    if (st.noDamage || st.damageApplied) {
        pc::invincible().on = st.noDamage;
        pc::cannotDie().on = st.noDamage;
        if (player != 0)
            pc::tickInvincible(player);
        pc::tickCannotDie();
        st.damageApplied = st.noDamage;
    }
    if (st.infiniteGrip && player != 0)
        ::gamecore::setPlayerGrip(::gamecore::getPlayerMaxGrip());
    if (st.noDamage || st.infiniteGrip)
        ::gamecore::achievements::taint("workbench");
}

inline std::uint32_t climbColour(int kind) {
    switch (kind) {
    case ::kernel::platform::kClimbSteep:
        return 0xFF20A0FFu;  // orange (ABGR)
    case ::kernel::platform::kClimbOverhang:
        return 0xFFFF40FFu;  // magenta
    case ::kernel::platform::kClimbLedge:
        return 0xFFFFFF40u;  // cyan
    default:
        return 0xFF3030FFu;  // red: where a path stops
    }
}

inline void drawTri(const float c[3][3], std::uint32_t colour) {
    for (int e = 0; e < 3; ++e)
        ::manager::debugDraw().line(c[e], c[(e + 1) % 3], colour);
}

inline void overlay() {
    Bench& st = bench();
    Slot* s = slotOf(st.target);
    if (s == nullptr || s->state != State::Ready || s->obj == 0)
        return;
    const std::uint32_t coll = collOf(*s);
    if (coll == 0)
        return;
    if (st.climbShow && st.climbOf == st.target && !st.climb.empty()) {
        std::map<int, std::uint32_t> colourOf;
        for (int i = 0; i < static_cast<int>(st.climb.size()); ++i) {
            const ModClimbItem& it = st.climb[static_cast<std::size_t>(i)];
            if (it.groups.empty() || (st.climbSel >= 0 && st.climbSel != i))
                continue;
            for (int g : it.groups)
                colourOf.emplace(g, climbColour(it.kind));
        }
        int budget = 6000;
        cs::forEachTri(coll, [&](const cs::Tri& t) {
            const auto c = colourOf.find(t.gi);
            if (c == colourOf.end() || budget-- <= 0)
                return;
            float v[3][3];
            cornersOf(s->obj, t, v);
            drawTri(v, c->second);
        });
    }
    if (st.pickGroup >= 0 || st.pickPoint > 0) {
        const TriPick p = findTri(*s, st.pickGroup, st.pickTri, st.pickPoint);
        if (p.found) {
            drawTri(p.corner, 0xFF00FFFFu);  // yellow
            const float tip[3] = {p.centre[0] + p.normal[0] * 1.5f, p.centre[1] + p.normal[1] * 1.5f,
                                  p.centre[2] + p.normal[2] * 1.5f};
            ::manager::debugDraw().line(p.centre, tip, 0xFF00FFFFu);
        }
    }
}

// The placement editor and the cutscene director (mod_workbench_scene_backend.h).
inline void sceneFrame();
inline void placementTab();
inline void directorTab();
inline bool sceneOp(ColossusCall& c, bool& handled);

inline void frame() {
    Bench& st = bench();
    sceneFrame();
    applyToggles();
    if (slotOf(st.target) == nullptr || slotOf(st.target)->state == State::Gone ||
        slotOf(st.target)->state == State::Failed) {
        st.target = 0;
        for (const Slot& x : host().slots)
            if (x.state == State::Ready && st.target == 0)
                st.target = x.handle;
    }
    overlay();
}

// The free camera's centre ray onto the target's body: the triangle it hits.
inline bool pickAtCamera(std::string& err) {
    Bench& st = bench();
    Slot* s = slotOf(st.target);
    const ::aom::FreeCam& fc = ::aom::freeCam();
    if (!fc.enabled) {
        err = "turn the free camera on and aim its centre at the body";
        return false;
    }
    if (s == nullptr || s->state != State::Ready) {
        err = "no colossus is up";
        return false;
    }
    float f[3];
    ::aom::freeCamForward(f);
    const float a[3] = {fc.x, fc.y, fc.z}, b[3] = {fc.x + f[0] * 400.0f, fc.y + f[1] * 400.0f, fc.z + f[2] * 400.0f};
    float hit[3];
    int group = -1;
    if (!bodyRay(s->obj, a, b, hit, &group)) {
        err = "the camera's centre misses the body";
        return false;
    }
    float best = 1e30f;
    int k = 0, gi = -1;
    cs::forEachTri(collOf(*s), [&](const cs::Tri& t) {
        if (t.gi != gi) {
            gi = t.gi;
            k = 0;
        }
        if (t.gi == group) {
            float c[3], d[3];
            cs::worldCentre(s->obj, t, c);
            vsub3(c, hit, d);
            if (vlen(d) < best) {
                best = vlen(d);
                st.pickGroup = t.gi;
                st.pickTri = k;
            }
        }
        ++k;
    });
    st.pickPoint = 0;
    say("picked group " + std::to_string(st.pickGroup) + " tri " + std::to_string(st.pickTri));
    return true;
}

// ------------------------------------------------ the window

inline void draw() {
    Bench& st = bench();
    ImGui::SetNextWindowSize(ImVec2(560, 640), ImGuiCond_FirstUseEver);
    bool open = true;
    if (!ImGui::Begin("Colossus workbench", &open)) {
        ImGui::End();
        if (!open)
            ::kernel::platform::modsSetWorkbenchOpen(false);
        return;
    }
    const ImVec4 bad(1.0f, 0.55f, 0.45f, 1.0f), good(0.5f, 0.9f, 0.5f, 1.0f), dim(0.7f, 0.7f, 0.7f, 1.0f);
    ImGui::TextWrapped("Tools for building a colossus: they change the running game and are not for play.");
    bool colossusTab = true;
    if (ImGui::BeginTabBar("workbench_tabs")) {
        // The Colossus tab's sections follow the bar.
        colossusTab = ImGui::BeginTabItem("Colossus");
        if (colossusTab)
            ImGui::EndTabItem();
        if (ImGui::BeginTabItem("Placement")) {
            placementTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Cutscene camera")) {
            directorTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    if (!colossusTab) {
        ImGui::Separator();
        if (ImGui::CollapsingHeader("Log"))
            for (const std::string& line : st.log)
                ImGui::TextUnformatted(line.c_str());
        ImGui::End();
        if (!open)
            ::kernel::platform::modsSetWorkbenchOpen(false);
        return;
    }

    // ---- the colossus
    std::vector<const Slot*> up;
    for (const Slot& x : host().slots)
        if (x.state == State::Loading || x.state == State::Ready || x.state == State::Unloading)
            up.push_back(&x);
    Slot* s = slotOf(st.target);
    if (ImGui::CollapsingHeader("Colossus", ImGuiTreeNodeFlags_DefaultOpen)) {
        std::string cur = s != nullptr ? std::to_string(s->handle) + " " + s->object : "none";
        if (ImGui::BeginCombo("Colossus", cur.c_str())) {
            for (const Slot* x : up) {
                std::string mod, name;
                const std::string label = std::to_string(x->handle) + " " + x->object + "  [" + stateName(x->state) +
                                          "]" + (groupOf(*x, mod, name) ? "  " + mod + "/" + name : "");
                if (ImGui::Selectable(label.c_str(), x->handle == st.target))
                    st.target = x->handle;
            }
            ImGui::EndCombo();
        }
        if (s != nullptr) {
            std::string mod, name;
            const bool fromMod = groupOf(*s, mod, name);
            float p[3] = {0, 0, 0};
            posOf(s->obj, p);
            ImGui::TextDisabled("%s, stage %d%s, at (%.1f, %.1f, %.1f), scale %.2f", stateName(s->state), s->stage,
                                fromMod ? (", group " + mod + "/" + name).c_str() : "", p[0], p[1], p[2], s->scale);
            const bool busy = st.reload.busy;
            ImGui::BeginDisabled(busy || !fromMod);
            if (ImGui::Button("Reload model, collision and motions")) {
                std::string err;
                if (!startReload(s->handle, err))
                    say("reload refused: " + err);
            }
            ImGui::EndDisabled();
            if (!fromMod && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Only a colossus from a mod's asset group can be reloaded.");
            ImGui::SameLine();
            ImGui::BeginDisabled(busy || s->state != State::Ready);
            if (ImGui::Button("Despawn")) {
                ColossusCall c;
                c.op = "despawn";
                c.handle = s->handle;
                if (!dispatch(c))
                    say("despawn refused: " + c.err);
                else
                    say("despawn " + std::to_string(s->handle));
            }
            ImGui::EndDisabled();
        }
        const Reload& r = st.reload;
        if (r.phase != "idle") {
            const ImVec4 col = r.phase == "failed" ? bad : r.phase == "done" ? good : dim;
            ImGui::TextColored(col, "Reload: %s", r.phase.c_str());
            ImGui::SameLine();
            ImGui::TextWrapped("%s%s", r.message.c_str(),
                               r.busy ? (" (" + std::to_string(seconds(r.t0)).substr(0, 4) + " s)").c_str() : "");
        }
        ImGui::Separator();
        // Spawn beside the player, from any mod's asset group.
        std::vector<::kernel::NicoOverlay::ModGroup> groups;
        {
            ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
            std::lock_guard<std::recursive_mutex> lock(o.mu);
            for (const auto& g : o.modGroups)
                if (g.segment >= 0 && !g.tex)
                    groups.push_back(g);
        }
        if (groups.empty()) {
            ImGui::TextDisabled("No mod asset group is loaded: a mod lists its groups in mod.json \"groups\".");
        } else {
            st.groupSel = std::clamp(st.groupSel, 0, static_cast<int>(groups.size()) - 1);
            const auto& g = groups[static_cast<std::size_t>(st.groupSel)];
            if (ImGui::BeginCombo("Group", (g.mod + "/" + g.name).c_str())) {
                for (int i = 0; i < static_cast<int>(groups.size()); ++i)
                    if (ImGui::Selectable((groups[i].mod + "/" + groups[i].name).c_str(), i == st.groupSel))
                        st.groupSel = i;
                ImGui::EndCombo();
            }
            ImGui::SliderFloat("Scale", &st.spawnScale, 0.25f, 8.0f, "%.2f");
            ImGui::SliderFloat("Distance", &st.spawnDistance, 0.0f, 200.0f, st.spawnDistance <= 0 ? "auto" : "%.0f");
            const std::vector<std::string> objs =
                g.blob ? ::kernel::platform::modGroupGameObjects(*g.blob) : std::vector<std::string>{};
            ImGui::BeginDisabled(objs.empty() || up.size() >= static_cast<std::size_t>(kMaxColossi));
            if (ImGui::Button("Spawn beside the player")) {
                ColossusCall b;
                b.op = "wb_beside";
                b.num = {st.spawnDistance > 0 ? st.spawnDistance : -1.0, st.spawnScale};
                if (!dispatch(b)) {
                    say("spawn refused: " + b.err);
                } else {
                    ColossusCall c;
                    c.op = "spawn";
                    c.str = objs.front();
                    c.num = {static_cast<double>(g.segment), b.out[0], b.out[1], 0, 0, st.spawnScale, b.out[2]};
                    if (!dispatch(c))
                        say("spawn refused: " + c.err);
                    else {
                        st.target = static_cast<int>(c.out[0]);
                        say("spawn " + std::to_string(st.target) + ": " + objs.front() + " from " + g.mod + "/" +
                            g.name);
                    }
                }
            }
            ImGui::EndDisabled();
            if (objs.size() > 1) {
                ImGui::SameLine();
                ImGui::TextDisabled("(%s; the group holds %zu objects)", objs.front().c_str(), objs.size());
            }
        }
        ColossusCall m;
        m.op = "memory";
        if (dispatch(m) && m.out.size() >= 4)
            ImGui::TextDisabled("Memory: root %.2f MB free (largest %.2f), garbage %.2f MB free", m.out[0], m.out[1],
                                m.out[2]);
    }
    s = slotOf(st.target);
    const bool ready = s != nullptr && s->state == State::Ready && s->brainUp;

    // ---- time and camera
    if (ImGui::CollapsingHeader("Time and camera", ImGuiTreeNodeFlags_DefaultOpen)) {
        ::aom::dbg::GameTransportState& t = ::aom::dbg::gameTransport();
        if (ImGui::Button(::aom::dbg::gameTransportPaused() ? "Resume" : "Pause"))
            ::aom::dbg::gameTransportTogglePause();
        ImGui::SameLine();
        if (ImGui::Button("Step a frame"))
            ::aom::dbg::gameTransportStep();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160);
        ImGui::SliderFloat("Speed", &t.timeScale, 0.05f, 2.0f, "%.2fx");
        for (float k : ::aom::dbg::kGameTransportPresets) {
            ImGui::SameLine();
            if (ImGui::SmallButton((std::to_string(k).substr(0, 4) + "##speed").c_str()))
                t.timeScale = k;
        }
        bool fc = ::aom::freeCam().enabled;
        if (ImGui::Checkbox("Free camera", &fc))
            ::aom::freeCam().enabled = fc;
        ImGui::SameLine();
        ImGui::TextDisabled("WASD, Q/E down/up, Shift faster; Tab frees the cursor; F8 also switches it");
    }

    // ---- motions
    if (ImGui::CollapsingHeader("Motions", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!ready) {
            ImGui::TextDisabled("No colossus is ready.");
        } else {
            if (st.motionsOf != s->handle || ImGui::SmallButton("Refresh list")) {
                st.motions = motionList(*s);
                st.motionsOf = s->handle;
                st.motionSel = 0;
            }
            ColossusCall ms;
            ms.op = "motion_state";
            ms.handle = s->handle;
            if (dispatch(ms) && ms.out.size() >= 3)
                ImGui::Text("Playing %s, frame %.1f of %.0f%s", ms.outStr.c_str(), ms.out[0], ms.out[1],
                            ms.out[2] != 0 ? ", the game's leg IK on" : "");
            if (!st.motions.empty()) {
                st.motionSel = std::clamp(st.motionSel, 0, static_cast<int>(st.motions.size()) - 1);
                const std::string& name = st.motions[static_cast<std::size_t>(st.motionSel)];
                if (ImGui::BeginCombo("Motion", name.c_str())) {
                    for (int i = 0; i < static_cast<int>(st.motions.size()); ++i)
                        if (ImGui::Selectable(st.motions[static_cast<std::size_t>(i)].c_str(), i == st.motionSel))
                            st.motionSel = i;
                    ImGui::EndCombo();
                }
                ImGui::Checkbox("Loop", &st.motionLoop);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(160);
                ImGui::SliderFloat("Rate", &st.motionRate, 0.0f, 3.0f, "%.2fx");
                ImGui::SameLine();
                if (ImGui::Button("Play")) {
                    ColossusCall c;
                    c.op = "motion";
                    c.handle = s->handle;
                    c.str = name;
                    c.num = {0.225 * st.motionRate, st.motionLoop ? 1.0 : 0.0};
                    if (!dispatch(c))
                        say("motion " + name + ": " + c.err);
                }
                const float frames = s->motRec != 0 ? static_cast<float>(::manager::GetMotionResourceFrames(
                                                          static_cast<std::int32_t>(s->motRec) + 0x50))
                                                    : 0.0f;
                if (frames > 1.0f &&
                    ImGui::SliderFloat("Frame (holds)", &st.motionFrame, 0.0f, frames - 1.0f, "%.1f")) {
                    std::string err;
                    if (!holdMotionFrame(*s, name, st.motionFrame, err))
                        say("motion " + name + ": " + err);
                }
            }
        }
    }

    // ---- the brain
    if (ImGui::CollapsingHeader("Brain", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!ready) {
            ImGui::TextDisabled("No colossus is ready.");
        } else {
            ColossusCall b;
            b.op = "brain_state";
            b.handle = s->handle;
            if (dispatch(b) && !b.outStr.empty() && b.out.size() >= 3)
                ImGui::Text("Mode %s for %.1f s; %d ticks, %d mode changes", b.outStr.c_str(), b.out[0],
                            static_cast<int>(b.out[1]), static_cast<int>(b.out[2]));
            else
                ImGui::TextDisabled("No table brain (colossus.brain); a Lua brain runs in its mod's on_tick.");
            ColossusCall l;
            l.op = "look_state";
            l.handle = s->handle;
            if (dispatch(l) && !l.outStr.empty())
                ImGui::Text("Looking at: %s", l.outStr.c_str());
            ColossusCall lf;
            lf.op = "life";
            lf.handle = s->handle;
            if (dispatch(lf) && !lf.out.empty())
                ImGui::Text("Life %.1f%s", lf.out[0], s->fight ? ", in a fight" : "");
            ImGui::Checkbox("Pause the brain", &s->brainPaused);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Holds a table brain where it is; a Lua brain reads workbench.brain_pause(h).");
        }
    }

    // ---- the player
    if (ImGui::CollapsingHeader("Player", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("No damage", &st.noDamage);
        ImGui::SameLine();
        ImGui::Checkbox("Infinite grip", &st.infiniteGrip);
        ImGui::SameLine();
        ImGui::Checkbox("Hold the stuck pose", &st.holdStuck);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("A brain reads it as workbench.toggles().hold_stuck and keeps its stuck pose.");
        ColossusCall p;
        p.op = "player";
        if (dispatch(p) && p.out.size() >= 6)
            ImGui::TextDisabled("At (%.1f, %.1f, %.1f), HP %.1f, grip %.1f, mode %s", p.out[0], p.out[1], p.out[2],
                                p.out[4], p.out[5], p.outStr.c_str());
    }

    // ---- the grab test
    if (ImGui::CollapsingHeader("Grab test", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!ready) {
            ImGui::TextDisabled("No colossus is ready.");
        } else {
            if (ImGui::Button("Pick at the camera's centre")) {
                std::string err;
                if (!pickAtCamera(err))
                    say("pick: " + err);
            }
            ImGui::SameLine();
            ImGui::TextDisabled("(the free camera; or type it)");
            ImGui::SetNextItemWidth(120);
            ImGui::InputInt("Group", &st.pickGroup);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120);
            ImGui::InputInt("Triangle", &st.pickTri);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120);
            ImGui::InputInt("or weak point", &st.pickPoint);
            st.pickTri = std::max(0, st.pickTri);
            st.pickPoint = std::clamp(st.pickPoint, 0, kMaxPoints);
            const TriPick tp = findTri(*s, st.pickGroup, st.pickTri, st.pickPoint);
            if (tp.found)
                ImGui::TextDisabled("The triangle (yellow on the body): %s, attribute 0x%016llx", gripClass(tp.attr),
                                    static_cast<unsigned long long>(tp.attr));
            ImGui::BeginDisabled(st.grab.busy || !tp.found);
            if (ImGui::Button("Put the player there and grab")) {
                std::string err;
                if (!startGrab(s->handle, st.pickGroup, st.pickTri, st.pickPoint, err))
                    say("grab refused: " + err);
            }
            ImGui::EndDisabled();
            const Grab& g = st.grab;
            if (g.state != "idle") {
                const bool held = g.state.rfind("held", 0) == 0;
                ImGui::TextColored(held ? good : g.busy ? dim : bad, "Grab: %s", g.state.c_str());
                ImGui::TextWrapped("Target group %d tri %d: %s. %s%s", g.group, g.tri, g.targetClass.c_str(),
                                   g.held ? ("The grip holds group " + std::to_string(g.heldGroup) + " tri " +
                                             std::to_string(g.heldTri) +
                                             (g.heldPoint > 0 ? ", weak point " + std::to_string(g.heldPoint) : "") +
                                             ": " + g.heldClass + ". ")
                                                .c_str()
                                          : "",
                                   ("Mode " + g.mode + " after " + std::to_string(g.ticks) + " ticks.").c_str());
            }
        }
    }

    // ---- the climb checker
    if (ImGui::CollapsingHeader("Climb check", ImGuiTreeNodeFlags_DefaultOpen)) {
        std::string mod, name;
        if (s == nullptr || !groupOf(*s, mod, name)) {
            ImGui::TextDisabled("No colossus from a mod's asset group.");
        } else {
            const std::filesystem::path file = ::kernel::platform::modsGroupFolder(mod, name) / "climb_check.json";
            if (ImGui::Button("Load the climb check")) {
                std::string err;
                if (::kernel::platform::modsReadClimbCheck(file, st.climb, err)) {
                    st.climbOf = s->handle;
                    st.climbSel = -1;
                    say("climb check: " + std::to_string(st.climb.size()) + " lines from " + name);
                } else {
                    st.climb.clear();
                    say("climb check: " + err);
                }
            }
            ImGui::SameLine();
            ImGui::Checkbox("Draw on the body", &st.climbShow);
            ImGui::TextDisabled("Made by: python tools/check_climb.py <group> --scale %.2f --json "
                                "<group>/climb_check.json",
                                s->scale);
            if (st.climbOf == s->handle)
                for (int i = 0; i < static_cast<int>(st.climb.size()); ++i) {
                    const ModClimbItem& it = st.climb[static_cast<std::size_t>(i)];
                    const ImVec4 col = it.kind == ::kernel::platform::kClimbFinding   ? bad
                                       : it.kind == ::kernel::platform::kClimbWarning ? ImVec4(1.0f, 0.8f, 0.35f, 1.0f)
                                                                                      : dim;
                    if (it.groups.empty()) {
                        ImGui::TextColored(col, "%s", it.text.c_str());
                        continue;
                    }
                    if (ImGui::Selectable((it.text + "##climb" + std::to_string(i)).c_str(), st.climbSel == i))
                        st.climbSel = st.climbSel == i ? -1 : i;
                }
        }
    }

    if (ImGui::CollapsingHeader("Log")) {
        for (const std::string& line : st.log)
            ImGui::TextUnformatted(line.c_str());
    }
    ImGui::End();
    if (!open)
        ::kernel::platform::modsSetWorkbenchOpen(false);
}

}  // namespace wb
#endif  // AOM_DEBUG_TOOLS

// The Lua `workbench` table's game side (mod_colossus_lua_backend.cpp): developer mode only.
inline bool workbenchOp(ColossusCall& c) {
#if AOM_DEBUG_TOOLS
    wb::Bench& st = wb::bench();
    const std::string& op = c.op;
    if (op == "wb_toggles" || op == "wb_brain_pause") {
        // Read anywhere: a brain asks whether to hold; only developer mode sets.
        const bool dev = wb::developer();
        if (op == "wb_brain_pause") {
            Slot* s = slotOf(c.handle);
            if (s == nullptr) {
                c.err = "no colossus " + std::to_string(c.handle);
                return false;
            }
            if (dev && num(c, 0, -1.0f) >= 0.0f)
                s->brainPaused = num(c, 0) != 0.0f;
            c.out.push_back(dev && s->brainPaused ? 1 : 0);
            return true;
        }
        bool* const f[3] = {&st.noDamage, &st.infiniteGrip, &st.holdStuck};
        for (int i = 0; i < 3; ++i) {
            if (dev && num(c, static_cast<std::size_t>(i), -1.0f) >= 0.0f)
                *f[i] = num(c, static_cast<std::size_t>(i)) != 0.0f;
            c.out.push_back(dev && *f[i] ? 1 : 0);
        }
        return true;
    }
    if (!wb::developer()) {
        c.err = "the workbench needs developer mode";
        return false;
    }
    {
        bool handled = false;
        const bool ok = wb::sceneOp(c, handled);
        if (handled)
            return ok;
    }
    if (op == "wb_beside") {
        float pp[3];
        const std::uint32_t p = playerObj();
        ::manager::LayoutClass* const lc = lcOf(p);
        if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0 || !posOf(p, pp)) {
            c.err = "no player object";
            return false;
        }
        const float yaw = yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr));
        const float scale = num(c, 1, 1.0f);
        const float d = num(c, 0, -1.0f) > 0.0f ? num(c, 0) : 14.0f * scale + 6.0f;
        // Ahead and to the right of the player, facing them.
        const float a = yaw + 1.0472f;
        const float x = pp[0] + std::sin(a) * d, z = pp[2] + std::cos(a) * d;
        c.out = {x, z, rad2deg(std::atan2(pp[0] - x, pp[2] - z))};
        return true;
    }
    if (op == "wb_reload") {
        std::string err;
        if (!wb::startReload(c.handle, err)) {
            c.err = err;
            return false;
        }
        return true;
    }
    if (op == "wb_reload_state") {
        c.outStr = st.reload.phase + "|" + st.reload.message;
        c.out.push_back(st.reload.handle);
        return true;
    }
    if (op == "wb_time") {
        ::aom::dbg::GameTransportState& t = ::aom::dbg::gameTransport();
        const float scale = num(c, 0, NAN);
        if (!std::isnan(scale)) {
            if (!(scale > 0.0f) || scale > 8.0f) {
                c.err = "scale is above 0 and at most 8";
                return false;
            }
            t.timeScale = scale;
        }
        if (num(c, 1, -1.0f) >= 0.0f)
            ::aom::dbg::gameTransportSetPaused(num(c, 1) != 0.0f);
        for (int i = 0; i < static_cast<int>(num(c, 2)) && i < 600; ++i)
            ::aom::dbg::gameTransportStep();
        c.out = {t.timeScale, ::aom::dbg::gameTransportPaused() ? 1.0 : 0.0};
        return true;
    }
    if (op == "wb_free_camera") {
        if (num(c, 0, -1.0f) >= 0.0f)
            ::aom::freeCam().enabled = num(c, 0) != 0.0f;
        c.out.push_back(::aom::freeCam().enabled ? 1 : 0);
        return true;
    }
    if (op == "wb_grab_result") {
        const wb::Grab& g = st.grab;
        c.outStr = g.state + "|" + g.mode + "|" + g.targetClass + "|" + g.heldClass;
        c.out = {g.held ? 1.0 : 0.0,
                 static_cast<double>(g.heldGroup),
                 static_cast<double>(g.heldTri),
                 static_cast<double>(g.heldPoint),
                 static_cast<double>(g.ticks),
                 static_cast<double>(g.group),
                 static_cast<double>(g.tri),
                 g.distance};
        return true;
    }
    Slot* const s = slotOf(c.handle);
    if (op == "wb_climb_check") {
        std::string mod, name;
        if (s == nullptr || !wb::groupOf(*s, mod, name)) {
            c.err = "colossus " + std::to_string(c.handle) + " is not from a mod's asset group";
            return false;
        }
        const std::filesystem::path file = c.str.empty()
                                               ? ::kernel::platform::modsGroupFolder(mod, name) / "climb_check.json"
                                               : std::filesystem::u8path(c.str);
        std::string err;
        if (!::kernel::platform::modsReadClimbCheck(file, st.climb, err)) {
            c.err = err;
            return false;
        }
        st.climbOf = c.handle;
        st.target = c.handle;
        st.climbSel = -1;
        int counts[3] = {0, 0, 0};
        for (const auto& it : st.climb)
            ++counts[it.kind == ::kernel::platform::kClimbFinding   ? 0
                     : it.kind == ::kernel::platform::kClimbWarning ? 1
                                                                    : 2];
        wb::say("climb check " + std::to_string(c.handle) + ": " + std::to_string(counts[0]) + " findings, " +
                std::to_string(counts[1]) + " warnings, " + std::to_string(counts[2]) + " layers on the body");
        for (const auto& it : st.climb)
            if (!it.groups.empty()) {
                std::string g;
                for (int x : it.groups)
                    g += (g.empty() ? "" : ",") + std::to_string(x);
                wb::say("  layer " + it.text + ": groups " + g);
            }
        c.out = {static_cast<double>(counts[0]), static_cast<double>(counts[1]), static_cast<double>(counts[2])};
        return true;
    }
    if (!needReady(s, c))
        return false;
    if (op == "wb_motions") {
        for (const std::string& n : wb::motionList(*s))
            c.outStr += (c.outStr.empty() ? "" : "|") + n;
        return true;
    }
    if (op == "wb_motion_frame")
        return wb::holdMotionFrame(*s, c.str, num(c, 0), c.err);
    if (op == "wb_grab")
        return wb::startGrab(c.handle, static_cast<int>(num(c, 0, -1.0f)), static_cast<int>(num(c, 1)),
                             static_cast<int>(num(c, 2)), c.err);
    c.err = "no operation named " + op;
    return false;
#else
    c.err = "this exe was built without the workbench (AOM_DEBUG_TOOLS off)";
    return false;
#endif
}

// main.cpp, once the colossus module is registered.
inline void workbenchStart() {
#if AOM_DEBUG_TOOLS
    ::kernel::platform::modsSetWorkbench(&wb::frame, &wb::draw);
#endif
}

}  // namespace mod_colossus
}  // namespace gamecore

#include "mod_workbench_scene_backend.h"
#endif  // AOM_MOD_HOOKS
