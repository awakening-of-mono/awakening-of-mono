#pragma once
// Mods: the small creatures and Agro, the game side of the Lua `creatures` and
// `agro` tables. Included at the end of mod_colossus_backend.h, whose helpers it uses; the Lua
// side is kernel/platform/mod_wildlife_lua_backend.cpp. No ported body changes.
//
// Creatures: the small-creatures manager (updateSmallManager -> searchObjectsInRangeVU0, two pools of 10 and 20
// nodes) makes a creature for each point of a resident area's point table (area layout object +0x58) the player comes
// within range of, and unloads it again when the point leaves the ten nearest or its count drops. A mod's creature is
// one more point in that table, and taking one away lowers its point's count: the manager's own load, brain and unload
// do the rest. The tables are swapped in by a host hook on searchObjectsInRangeVU0, before it reads them, and put back
// when the mod's last change goes. Co-op swaps the same tables for its extra lizards (link/bridges/coop_pickups.h), so
// a mod's creatures are refused while co-op is on.
//
// A white-tailed lizard (a tracked row) is a point with flag ids: one per creature, whose gexsFlag (gone) and tailsFlag
// (tail eaten) the manager and the tail's reward read and write. A mod's takes ids of its area no game point uses, and
// host hooks on the six flag functions keep those ids' flags in host bits, never in the save image; a persisted one
// (persist, with a fixed flag id) leaves them to the game's own tables, which the save keeps.
//
// A per-spawn model: host hooks on initScriptCharObj and initScriptLwsorientObj, when the manager makes a mod spawn's
// body, point the body's def at another def's skeleton, model and shadow (the A-row words its references read through, as agro.mount does)
// and puts them back after the call.
//
// Agro: the horse group's first object. A call is the flag the player's call motion sets (SCRPlayerCallHorse), which
// her brain takes with IsHorseCalled_withFlgOff.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../ai/small_manager_work_struct.h"

namespace gamecore {
namespace mod_colossus {

// The rows of SH_SmallAnimalTypeDEFAULT, named after the binary's own (EUC-JP) row names.
struct WildKind {
    const char* kind;
    const char* name;
};
inline const WildKind& wildKind(int type) {
    static WildKind rows[49];
    static std::string names[49];
    static bool init = false;
    if (!init) {
        init = true;
        static const WildKind kFixed[] = {{"lizard", "lizard, ground, model A, tail A"},
                                          {"bird", "small bird (no path)"},
                                          {"hawk", "hawk (no path)"},
                                          {"seagull", "seagull (no path)"},
                                          {"bird", "small bird"},
                                          {"hawk", "hawk"},
                                          {"seagull", "seagull"},
                                          {"catfish", "catfish"},
                                          {"fish", "fish"},
                                          {"bat", "bat"},
                                          {"bat", "bat (no path)"},
                                          {"turtle", "small turtle"},
                                          {"lizard", "lizard, ground, model A, normal tail"},
                                          {"lizard", "lizard, ceiling, model A, tail A"},
                                          {"lizard", "lizard, wall, model A, tail A"},
                                          {"bat", "bat (ignores collision)"},
                                          {"bird", "small bird (the girl's)"},
                                          {"hawk", "hawk (special)"},
                                          {"hawk", "hawk (strong)"},
                                          {"lizard", "lizard, wall, model A, normal tail"}};
        for (int i = 0; i < 20; ++i)
            rows[i] = kFixed[i];
        static const char* const kPlace[] = {"ground", "ceiling", "wall"};
        for (int i = 20; i < 44; ++i) {
            const int k = i - 20 + 3;  // 23 = model A tail B ground, rows of three: ground, ceiling, wall
            const int model = k / 9, tail = (k / 3) % 3;
            names[i] = std::string("lizard, ") + kPlace[k % 3] + ", model " + static_cast<char>('A' + model) +
                       ", tail " + static_cast<char>('A' + tail);
            rows[i] = {"lizard", names[i].c_str()};
        }
        names[44] = "lizard, ground, model B, normal tail";
        names[45] = "lizard, wall, model B, normal tail";
        names[46] = "lizard, ground, model C, normal tail";
        names[47] = "lizard, wall, model C, normal tail";
        for (int i = 44; i < 48; ++i)
            rows[i] = {"lizard", names[i].c_str()};
        rows[48] = {"hawk", "hawk (the lion's arena)"};
    }
    static const WildKind kNone{"?", "?"};
    return type >= 0 && type < 49 ? rows[type] : kNone;
}
// The type a kind name spawns: the pathless rows for the birds, the plain-tailed ground lizard.
inline int wildTypeOfKind(const std::string& k) {
    static const std::pair<const char*, int> kTypes[] = {{"lizard", 12}, {"bird", 1}, {"hawk", 2}, {"seagull", 3},
                                                         {"catfish", 7}, {"fish", 8}, {"bat", 10}, {"turtle", 11}};
    for (const auto& t : kTypes)
        if (k == t.first)
            return t.second;
    return -1;
}

struct WildSpawn {
    int id = 0;
    std::string owner;
    int type = 0, area = -1, count = 1;
    float pos[3] = {0, 0, 0};
    float radius = 0, height = 0, range = 0;  // 0: the template's
    bool dead = false;
    bool tracked = false;  // a white-tailed lizard: flag ids firstId .. firstId + count - 1
    bool persist = false;  // its flags in the game's tables (the save), not host bits
    int firstId = -1;
    int model = -1;  // its entry in Wild::models
};
// A mod white-tail's flag id: its flags in host bits, or in the game's tables when persisted.
struct WildFlag {
    int area = -1, id = -1, spawn = 0;
    std::uint8_t tail = 0, gone = 0;
    bool persist = false;
};
// A spawn's model: the def whose skeleton, model and shadow its creatures' bodies take. From another creature row
// (type: that row's stage held through the row's own load count, as the manager holds it) or a GameObject of a stage
// or asset group (held as agro.mount and colossus.spawn hold theirs).
struct WildModel {
    enum class St { Loading, Ready, Failed, Released };
    St st = St::Loading;
    std::string owner, object, reason;
    int spawn = 0, type = -1, stage = -1;
    bool held = false, spawnGone = false;
    std::uint32_t def = 0, mesh = 0;
    std::vector<std::uint32_t> objs;  // bodies made with it
};
struct WildPatch {
    std::uint32_t addr = 0, old = 0;
};
// A game point with `taken` fewer creatures.
struct WildCut {
    std::string owner;
    int area = -1, point = -1, taken = 0;
};
// An area object's point table while the mods change it.
struct WildTable {
    std::uint32_t obj = 0, orig = 0, mine = 0, cap = 0, origCount = 0;
    int area = -1, version = -1;
};
struct Wild {
    std::vector<WildSpawn> spawns;
    std::vector<WildCut> cuts;
    std::vector<WildTable> tables;
    std::vector<WildFlag> flags;
    std::vector<WildModel> models;
    std::vector<WildPatch> patches;  // the def words a model hook changed, put back after the call
    int patchModel = -1, makeDepth = 0;
    int nextId = 1, version = 0;
    bool hooked = false, flagHooked = false, modelHooked = false;
};
inline Wild& wild() {
    static Wild w;
    return w;
}

inline std::uint32_t wildTypeTable() {
    return ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT") + 0x10u);
}
inline std::uint32_t wildTypeCount() {
    return ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT") + 0x0Cu);
}

// The resident area objects whose point tables the manager walks (group gcGlobalVar pathObjGroup2).
inline std::vector<std::uint32_t> wildAreaObjects() {
    std::vector<std::uint32_t> v;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup2)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        v.push_back(static_cast<std::uint32_t>(o));
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return v;
}
inline ::gamecore::SmallManagerObj* wildObj(std::uint32_t o) {
    return ps2ptr<::gamecore::SmallManagerObj>(o);
}
inline int wildAreaOf(std::uint32_t o) {
    const std::uint32_t desc = wildObj(o)->areaRec.addr;
    return desc != 0 ? ps2ptr<::gamecore::SmallManagerObjAreaInfo>(desc)->area : -1;
}
inline ::gamecore::LayoutPoint* wildPoint(std::uint32_t table, std::uint32_t i) {
    return ps2ptr<::gamecore::LayoutPoint>(table + 0x10u + 0x30u * i);
}

// A point of the type from any resident table, as the game placed it; false when none is up.
inline bool wildTemplate(int type, ::gamecore::LayoutPoint& out) {
    Wild& w = wild();
    for (const std::uint32_t o : wildAreaObjects()) {
        std::uint32_t pts = wildObj(o)->layoutPointData.addr;
        for (const WildTable& t : w.tables)
            if (t.obj == o && t.mine == pts)
                pts = t.orig;
        if (pts == 0)
            continue;
        const std::uint32_t n = rd(pts);
        for (std::uint32_t i = 0; i < n && i < 4096; ++i)
            if (wildPoint(pts, i)->animalType == type) {
                std::memcpy(&out, wildPoint(pts, i), sizeof out);
                return true;
            }
    }
    return false;
}
// A point of the game's typical shape for its kind (measured over the disc's path files), for a type no resident
// table holds.
inline void wildDefaultPoint(int type, ::gamecore::LayoutPoint& p) {
    std::memset(&p, 0, sizeof p);
    const std::string k = wildKind(type).kind;
    p.radius = k == "lizard" ? 10.0f : k == "bat" ? 6.0f : k == "hawk" || k == "bird" ? 30.0f : 10.0f;
    p.halfHeight = k == "hawk" || k == "bird" || k == "seagull" ? 4.0f : k == "lizard" ? 3.0f : 1.0f;
    p.loadRadius = k == "lizard" || k == "bat" ? 80.0f : 100.0f;
    std::uint16_t none = 0xFFFFu;
    std::memcpy(&p.wallAngleDeg, &none, 2);
}

inline void wildSetHook();

// Each resident area object's table: the game's own when no mod changes its area, else a copy with the cuts applied
// and the spawns of its area appended (a removed spawn keeps its place with a count of 0, so the points after it keep
// their numbers, until the area's last spawn is gone).
inline void wildApply() {
    Wild& w = wild();
    const bool coop = ::kernel::platform::coopOn();
    const std::vector<std::uint32_t> present = wildAreaObjects();
    for (WildTable& t : w.tables) {
        bool here = false;
        for (const std::uint32_t o : present)
            here = here || o == t.obj;
        if (t.obj != 0 && (!here || wildObj(t.obj)->layoutPointData.addr != t.mine))
            t.obj = 0;  // gone or rewritten: the buffer stays for reuse
    }
    for (const std::uint32_t o : present) {
        const std::uint32_t cur = wildObj(o)->layoutPointData.addr;
        const int area = wildAreaOf(o);
        WildTable* t = nullptr;
        for (WildTable& x : w.tables)
            if (x.obj == o)
                t = &x;
        bool live = false, any = false;
        for (const WildSpawn& s : w.spawns)
            if (s.area == area) {
                any = true;
                live = live || !s.dead;
            }
        bool cut = false;
        for (const WildCut& c : w.cuts)
            cut = cut || (c.area == area && c.taken > 0);
        if (coop || (!live && !cut) || cur == 0 || area < 0) {
            if (t != nullptr) {
                wildObj(o)->layoutPointData.addr = t->orig;
                std::fprintf(stderr, "[mod-wild] area %d: point table put back\n", area);
                t->obj = 0;
            }
            if (!live && any)
                w.spawns.erase(std::remove_if(w.spawns.begin(), w.spawns.end(),
                                              [area](const WildSpawn& s) { return s.area == area && s.dead; }),
                               w.spawns.end());
            continue;
        }
        if (t != nullptr && t->version == w.version)
            continue;
        const std::uint32_t orig = t != nullptr ? t->orig : cur;
        const std::uint32_t count = rd(orig);
        std::uint32_t extra = 0;
        for (const WildSpawn& s : w.spawns)
            extra += s.area == area ? 1u : 0u;
        const std::uint32_t bytes = 0x10u + 0x30u * (count + extra);
        if (t == nullptr) {
            for (WildTable& x : w.tables)
                if (t == nullptr && x.obj == 0 && x.cap >= bytes)
                    t = &x;
            if (t == nullptr) {
                w.tables.push_back(WildTable{});
                t = &w.tables.back();
            }
            t->obj = o;
            t->orig = orig;
        }
        if (t->cap < bytes) {
            t->cap = bytes + 0x30u * 8u;
            t->mine = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(t->cap, 0x10));
        }
        t->area = area;
        t->origCount = count;
        std::memcpy(ps2ptr<std::uint8_t>(t->mine), ps2ptr<std::uint8_t>(orig), 0x10u + 0x30u * count);
        for (const WildCut& c : w.cuts)
            if (c.area == area && c.point >= 0 && static_cast<std::uint32_t>(c.point) < count) {
                ::gamecore::LayoutPoint* const p = wildPoint(t->mine, static_cast<std::uint32_t>(c.point));
                p->maxCount = static_cast<std::int16_t>(std::max(0, p->maxCount - c.taken));
            }
        std::uint32_t n = count;
        for (const WildSpawn& s : w.spawns) {
            if (s.area != area)
                continue;
            ::gamecore::LayoutPoint p;
            if (!wildTemplate(s.type, p))
                wildDefaultPoint(s.type, p);
            p.pos[0] = s.pos[0];
            p.pos[1] = s.pos[1];
            p.pos[2] = s.pos[2];
            p.pos[3] = 1.0f;
            p.animalType = static_cast<std::int16_t>(s.type);
            // A spawn waits at count 0 until its model is ready.
            const bool waiting = s.model >= 0 && w.models[static_cast<std::size_t>(s.model)].st != WildModel::St::Ready;
            p.maxCount = static_cast<std::int16_t>(s.dead || waiting ? 0 : s.count);
            p.idCount = static_cast<std::int16_t>(s.tracked ? s.count : -1);
            p.firstId = static_cast<std::int16_t>(s.tracked ? s.firstId : -1);
            if (s.radius > 0)
                p.radius = s.radius;
            if (s.height > 0)
                p.halfHeight = s.height;
            if (s.range > 0)
                p.loadRadius = s.range;
            std::memcpy(wildPoint(t->mine, n), &p, sizeof p);
            ++n;
        }
        *ps2ptr<std::uint32_t>(t->mine) = n;
        wildObj(o)->layoutPointData.addr = t->mine;
        t->version = w.version;
        std::fprintf(stderr, "[mod-wild] area %d: point table %u game points + %u mod points (version %d)\n", area,
                     count, n - count, w.version);
    }
    wildSetHook();
}

inline void wildModelTick();
inline bool hookWildModelPre(Frame& f);
inline bool hookWildLwsPre(Frame& f);
inline bool hookWildModelPost(Frame& f);
template <int Table, int Op> inline bool hookWildFlag(Frame& f);
inline bool hookWildTailsAllClr(Frame& f);
inline bool hookWildFreeNode(Frame& f);

inline bool hookWildSearch(Frame&) {
    wildModelTick();
    wildApply();
    return false;
}
inline void wildSetHook() {
    Wild& w = wild();
    // A removed spawn of an area whose table is the game's again has no creature left to keep a place for.
    w.spawns.erase(std::remove_if(w.spawns.begin(), w.spawns.end(),
                                  [&w](const WildSpawn& s) {
                                      if (!s.dead)
                                          return false;
                                      for (const WildTable& t : w.tables)
                                          if (t.obj != 0 && t.area == s.area)
                                              return false;
                                      return true;
                                  }),
                   w.spawns.end());
    // A white-tail's flags go with its spawn.
    w.flags.erase(std::remove_if(w.flags.begin(), w.flags.end(),
                                 [&w](const WildFlag& x) {
                                     for (const WildSpawn& s : w.spawns)
                                         if (s.id == x.spawn)
                                             return false;
                                     return true;
                                 }),
                  w.flags.end());
    bool want = !w.cuts.empty() || !w.models.empty();
    for (const WildSpawn& s : w.spawns)
        want = want || !s.dead;
    for (const WildTable& t : w.tables)
        want = want || t.obj != 0;
    if (want != w.hooked) {
        ::kernel::platform::modHooksSetHost("searchObjectsInRangeVU0", want ? &hookWildSearch : nullptr);
        ::kernel::platform::modHooksSetHost("findFreeNodeByRecord", want ? &hookWildFreeNode : nullptr);
        w.hooked = want;
    }
    bool flags = false;
    for (const WildFlag& x : w.flags)
        flags = flags || !x.persist;
    if (flags != w.flagHooked) {
        using ::kernel::platform::modHooksSetHost;
        modHooksSetHost("tailsFlagChk", flags ? &hookWildFlag<1, 0> : nullptr);
        modHooksSetHost("tailsFlagSet", flags ? &hookWildFlag<1, 1> : nullptr);
        modHooksSetHost("tailsFlagClr", flags ? &hookWildFlag<1, 2> : nullptr);
        modHooksSetHost("gexsFlagChk", flags ? &hookWildFlag<2, 0> : nullptr);
        modHooksSetHost("gexsFlagSet", flags ? &hookWildFlag<2, 1> : nullptr);
        modHooksSetHost("gexsFlagClr", flags ? &hookWildFlag<2, 2> : nullptr);
        ::kernel::platform::modHooksSetHostAfter("tailsFlagsAllClr", flags ? &hookWildTailsAllClr : nullptr);
        w.flagHooked = flags;
    }
    bool models = false;
    for (const WildModel& m : w.models)
        models = models || m.st == WildModel::St::Ready;
    if (models != w.modelHooked) {
        using ::kernel::platform::modHooksSetHost;
        using ::kernel::platform::modHooksSetHostAfter;
        const bool c = modHooksSetHost("initScriptCharObj", models ? &hookWildModelPre : nullptr) &&
                       modHooksSetHostAfter("initScriptCharObj", models ? &hookWildModelPost : nullptr);
        const bool l = modHooksSetHost("initScriptLwsorientObj", models ? &hookWildLwsPre : nullptr) &&
                       modHooksSetHostAfter("initScriptLwsorientObj", models ? &hookWildModelPost : nullptr);
        std::fprintf(stderr, "[mod-wild] model hooks %s: initScriptCharObj %s, initScriptLwsorientObj %s\n",
                     models ? "on" : "off", c ? "hooked" : "NOT HOOKABLE", l ? "hooked" : "NOT HOOKABLE");
        w.modelHooked = models;
    }
}

// The manager's live nodes: both pools' nodes holding an object.
struct WildNode {
    std::uint32_t node = 0;
    int pool = 0;
};
inline std::vector<WildNode> wildNodes() {
    std::vector<WildNode> v;
    const std::uint32_t pools[2] = {cell::gamecore::smallObjPoolA, cell::gamecore::smallObjPoolB};
    for (int k = 0; k < 2; ++k) {
        ::gamecore::SmallManager* const m = ps2ptr<::gamecore::SmallManager>(pools[k]);
        const int n = std::min(m->nodeCount, 20);
        for (int i = 0; i < n; ++i)
            if (m->nodes250[i].obj != 0)
                v.push_back({addrOf(&m->nodes250[i]), k});
    }
    return v;
}
inline ::gamecore::SmallManagerNode* wildNodeAt(std::uint32_t a) {
    return ps2ptr<::gamecore::SmallManagerNode>(a);
}
// The mod spawn a node was made for, or null.
inline WildSpawn* wildSpawnOfNode(const ::gamecore::SmallManagerNode* nd) {
    Wild& w = wild();
    for (const WildTable& t : w.tables) {
        if (t.obj == 0 || t.area != nd->area)
            continue;
        int idx = static_cast<int>(nd->pointIndex) - static_cast<int>(t.origCount);
        if (idx < 0)
            return nullptr;
        for (WildSpawn& s : w.spawns)
            if (s.area == t.area && idx-- == 0)
                return &s;
    }
    return nullptr;
}

// Every node of both pools, loaded or not.
inline std::vector<std::uint32_t> wildAllNodes() {
    std::vector<std::uint32_t> v;
    const std::uint32_t pools[2] = {cell::gamecore::smallObjPoolA, cell::gamecore::smallObjPoolB};
    for (const std::uint32_t pool : pools) {
        ::gamecore::SmallManager* const m = ps2ptr<::gamecore::SmallManager>(pool);
        const int n = std::min(m->nodeCount, 20);
        for (int i = 0; i < n; ++i)
            v.push_back(addrOf(&m->nodes250[i]));
    }
    return v;
}
// The cell a self-relative reference reads its sheet through.
inline std::uint32_t wildSymbolOf(std::uint32_t cell) {
    const std::uint32_t off = rd(cell) & ::kernel::ps2mem::kBackRefOffsetMask;
    return off != 0 ? rd(cell - off) : 0u;
}
// The body's def (the first part's GameObject) a type's stage field names, as searchObjectsInRangeVU0 finds it; 0 while
// the stage is not loaded.
inline std::uint32_t wildBodyDef(std::uint32_t field) {
    const std::uint32_t stage = refEntry(field);
    if (stage == 0)
        return 0;
    const std::uint32_t partSym = wildSymbolOf(stage + 4u);
    if (partSym == 0 || partSym == static_cast<std::uint32_t>(DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(partSym, 0x14))
        return 0;
    const std::uint32_t table = rd(partSym + 0x10u);
    if (table == 0)
        return 0;
    const std::uint32_t tableSym = wildSymbolOf(table);
    if (tableSym == 0 || tableSym == static_cast<std::uint32_t>(DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(tableSym, 0x14) || rd(tableSym + 0x10u) == 0)
        return 0;
    const std::uint32_t objRef =
        refEntry(rd(tableSym + 0x10u) + static_cast<std::uint32_t>(offsetof(::gamecore::StageLayout, gameObjectRef)));
    return objRef != 0 ? refEntry(objRef) : 0u;
}
inline std::uint32_t wildTypeField(int type, bool tailCut) {
    return wildTypeTable() + static_cast<std::uint32_t>(type) * 0x34u + (tailCut ? 8u : 4u);
}
// The model resource a def's model reference resolves to (what initScriptCharObj gives the layout as its model).
inline std::uint32_t wildMeshOf(std::uint32_t def) {
    const std::uint32_t e = def != 0 ? refEntry(def + 0x14u) : 0u;
    return e != 0 ? rd(e + 8u) : 0u;
}
// A def's name (ScriptCharObjDef +0).
inline const char* wildDefName(std::uint32_t def) {
    const std::uint32_t a = def != 0 && ::kernel::ps2mem::isMapped(def, 4) ? rd(def) : 0u;
    return a != 0 && ::kernel::ps2mem::isMapped(a, 1) ? ps2ptr<const char>(a) : "?";
}
inline std::uint32_t wildDispModel(std::uint32_t obj) {
    ::manager::LayoutClass* const lc = obj != 0 ? lcOf(obj) : nullptr;
    return lc != nullptr && lc->dispBlock.addr != 0 ? rd(lc->dispBlock.addr) : 0u;
}

// ---- white-tails: the flags of a mod's ids

inline WildFlag* wildFlagOf(long long area, long long id) {
    for (WildFlag& x : wild().flags)
        if (x.area == area && x.id == id)
            return &x;
    return nullptr;
}
// tailsFlag* (1) and gexsFlag* (2): op 0 check, 1 set, 2 clear.
template <int Table, int Op> inline bool hookWildFlag(Frame& f) {
    WildFlag* const x = wildFlagOf(f.args[0].i, f.args[1].i);
    if (x == nullptr || x->persist)
        return false;
    std::uint8_t& bit = Table == 1 ? x->tail : x->gone;
    if (Op == 0) {
        f.ret.i = bit;
        return true;
    }
    bit = Op == 1 ? 1 : 0;
    std::fprintf(stderr, "[mod-wild] spawn %d: area %d id %d %s %s\n", x->spawn, x->area, x->id,
                 Table == 1 ? "tail" : "gone", Op == 1 ? "set" : "cleared");
    return true;
}
// The game's tails grow back together (tailsFlagsAllClr): the mods' too.
inline bool hookWildTailsAllClr(Frame&) {
    for (WildFlag& x : wild().flags)
        if (!x.persist)
            x.tail = 0;
    return false;
}
// The ids of the area a game point or a mod white-tail uses.
inline std::uint64_t wildUsedIds(int area, std::uint32_t table) {
    std::uint64_t used = 0;
    const std::uint32_t n = rd(table);
    for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
        const ::gamecore::LayoutPoint* const p = wildPoint(table, i);
        if (p->animalType < 0 || static_cast<std::uint32_t>(p->animalType) >= wildTypeCount() ||
            ps2ptr<::gamecore::SmallAnimalType>(wildTypeTable() + static_cast<std::uint32_t>(p->animalType) * 0x34u)
                    ->spawnById == 0)
            continue;
        for (int k = 0; k < p->idCount; ++k)
            if (p->firstId + k >= 0 && p->firstId + k < 64)
                used |= 1ull << (p->firstId + k);
    }
    for (const WildFlag& x : wild().flags)
        if (x.area == area && x.id >= 0 && x.id < 64)
            used |= 1ull << x.id;
    return used;
}
// `count` ids from `first` free of both.
inline bool wildIdsFree(std::uint64_t used, int first, int count) {
    for (int k = 0; k < count; ++k)
        if (first + k < 0 || first + k >= 64 || (used & (1ull << (first + k))) != 0)
            return false;
    return true;
}
// `count` ids of the area no game point and no other mod white-tail uses, from 63 down; -1 when there are none.
inline int wildFreeIds(int area, std::uint32_t table, int count) {
    const std::uint64_t used = wildUsedIds(area, table);
    for (int first = 64 - count; first >= 0; --first)
        if (wildIdsFree(used, first, count))
            return first;
    return -1;
}

// ---- a spawn's model

inline std::uint32_t refSlot(std::uint32_t field);  // mod_mount_backend.h
inline std::uint32_t wildLooksDef(std::uint32_t def);

inline void wildModelUnhold(int stage) {
    ::gamecore::mod_stage::release(stage);
}
inline void wildModelFail(WildModel& m, const std::string& why) {
    m.st = WildModel::St::Failed;
    m.reason = why;
    std::fprintf(stderr, "[mod-wild] %s: spawn %d: model failed: %s\n", m.owner.c_str(), m.spawn, why.c_str());
}
inline void wildModelReady(WildModel& m, std::uint32_t def) {
    m.def = def;
    m.mesh = wildMeshOf(wildLooksDef(def));
    if (m.mesh == 0)
        return wildModelFail(m, "the model's def has no model");
    m.st = WildModel::St::Ready;
    ++wild().version;
    std::fprintf(stderr, "[mod-wild] %s: spawn %d: model ready: def 0x%08x (%s), model 0x%08x (%s %d%s%s)\n",
                 m.owner.c_str(), m.spawn, def, wildDefName(def), m.mesh, m.type >= 0 ? "row" : "stage",
                 m.type >= 0 ? m.type : m.stage, m.object.empty() ? "" : ", GameObject_", m.object.c_str());
}
// On the service fiber: a stage or group's GameObject, held.
inline void wildModelLoad(int spawn) {
    // The list may move while the fiber waits: the entry is found again after each wait.
    const auto find = [spawn]() -> WildModel* {
        for (WildModel& x : wild().models)
            if (x.spawn == spawn)
                return &x;
        return nullptr;
    };
    WildModel* m = find();
    if (m == nullptr || m->st != WildModel::St::Loading)
        return;
    const int stage = m->stage;
    const bool ok = holdStage(stage);
    m = find();
    if (m == nullptr) {
        if (ok)
            wildModelUnhold(stage);
        return;
    }
    if (!ok)
        return wildModelFail(*m, "stage " + std::to_string(stage) + "'s sheets did not load");
    m->held = true;
    waitFrames(30);
    m = find();
    if (m == nullptr)
        return;
    const std::uint32_t go = recordOf(("GameObject_" + m->object).c_str());
    const std::uint32_t def = go != 0 ? refEntry(go) : 0u;
    if (def == 0)
        return wildModelFail(*m, "GameObject_" + m->object + " is not in stage " + std::to_string(m->stage));
    wildModelReady(*m, def);
}
// Each search: a row's stage loading for a model becomes ready; a model whose spawn is gone is released once none of
// its bodies is out.
inline void wildModelTick() {
    Wild& w = wild();
    for (WildModel& m : w.models) {
        bool alive = false;
        for (const WildSpawn& s : w.spawns)
            alive = alive || (s.id == m.spawn && !s.dead);
        m.spawnGone = m.spawnGone || !alive;
        if (m.st == WildModel::St::Loading && m.type >= 0 && !m.spawnGone) {
            const std::uint32_t field = wildTypeField(m.type, false);
            if (::gamecore::stagemanager_checkstageAlreadyLoadedByStrptr(ps2ptr<const std::uint32_t>(field)) != 0) {
                const std::uint32_t def = wildBodyDef(field);
                if (def == 0)
                    wildModelFail(m, "row " + std::to_string(m.type) + "'s stage holds no body");
                else
                    wildModelReady(m, def);
            }
        }
        if (!m.spawnGone || m.st == WildModel::St::Released)
            continue;
        bool out = false;
        for (const std::uint32_t a : wildAllNodes()) {
            const std::int32_t o = wildNodeAt(a)->obj;
            for (const std::uint32_t mine : m.objs)
                out = out || (o != 0 && static_cast<std::uint32_t>(o) == mine);
        }
        if (out)
            continue;
        if (m.type >= 0) {
            std::int32_t& count =
                ps2ptr<::gamecore::SmallAnimalType>(wildTypeTable() + static_cast<std::uint32_t>(m.type) * 0x34u)
                    ->loadCount;
            if (--count == 0)
                ::gamecore::stagemanager_unloadstageByStrptr_nowait_norefcount(
                    ps2ptr<const std::uint32_t>(wildTypeField(m.type, false)));
        } else if (m.held) {
            const int stage = m.stage;
            host().jobs.push_back([stage]() { wildModelUnhold(stage); });
            startService();
        }
        m.st = WildModel::St::Released;
        std::fprintf(stderr, "[mod-wild] %s: spawn %d: model released\n", m.owner.c_str(), m.spawn);
    }
    w.models.erase(std::remove_if(w.models.begin(), w.models.end(),
                                  [](const WildModel& m) { return m.st == WildModel::St::Released; }),
                   w.models.end());
    // Spawns keep their model's index: renumber after the erase.
    for (WildSpawn& s : w.spawns) {
        s.model = -1;
        for (std::size_t i = 0; i < w.models.size(); ++i)
            if (w.models[i].spawn == s.id)
                s.model = static_cast<int>(i);
    }
}
// A node on its pool's free list: dropped by its point, its body still loaded until the manager unloads it, and
// handed back to the next point of the same area and number (findFreeNodeByRecord).
inline bool wildNodeParked(std::uint32_t node) {
    const std::uint32_t pools[2] = {cell::gamecore::smallObjPoolA, cell::gamecore::smallObjPoolB};
    for (const std::uint32_t pool : pools)
        for (std::uint32_t n = ps2ptr<::gamecore::SmallManager>(pool)->list238.head, k = 0; n != 0 && k < 64;
             n = wildNodeAt(n)->next, ++k)
            if (n == node)
                return true;
    return false;
}
inline int wildModelOfObj(std::uint32_t obj);
// findFreeNodeByRecord(manager, point, area) for a mod spot: a parked body is taken back only when it is the spot's
// own kind and look (its row, and its spawn's model or none); else a node with no body, or 0 (a fresh one from the
// pool, made anew). The game's own spots keep the game's choice.
inline bool hookWildFreeNode(Frame& f) {
    Wild& w = wild();
    const std::uint32_t mgr = static_cast<std::uint32_t>(f.args[0].i);
    const int point = static_cast<int>(f.args[1].i), area = static_cast<int>(f.args[2].i);
    const WildTable* t = nullptr;
    for (const WildTable& x : w.tables)
        if (x.obj != 0 && x.area == area)
            t = &x;
    if (t == nullptr || point < static_cast<int>(t->origCount))
        return false;
    int idx = point - static_cast<int>(t->origCount);
    const WildSpawn* s = nullptr;
    for (const WildSpawn& x : w.spawns)
        if (x.area == area && idx-- == 0)
            s = &x;
    if (s == nullptr)
        return false;
    std::uint32_t empty = 0;
    for (std::uint32_t n = ps2ptr<::gamecore::SmallManager>(mgr)->list238.head, k = 0; n != 0 && k < 64;
         n = wildNodeAt(n)->next, ++k) {
        const ::gamecore::SmallManagerNode* const nd = wildNodeAt(n);
        if (nd->pointIndex != point || nd->area != area)
            continue;
        if (nd->obj == 0) {
            empty = empty != 0 ? empty : n;
            continue;
        }
        const int mi = wildModelOfObj(static_cast<std::uint32_t>(nd->obj));
        const bool look = s->model >= 0 ? mi == s->model : mi < 0;
        if (nd->point20.animalType == s->type && look) {
            f.ret.i = n;
            return true;
        }
    }
    f.ret.i = empty;
    return true;
}
inline int wildModelOfObj(std::uint32_t obj) {
    const Wild& w = wild();
    for (std::size_t i = 0; i < w.models.size(); ++i)
        for (const std::uint32_t o : w.models[i].objs)
            if (o == obj)
                return static_cast<int>(i);
    return -1;
}

// The def that holds a body's skeleton, model and shadow references: a _ScriptCharObjDef itself, or the char def an
// _ScriptLwsorientObjDef names at +4 (initScriptLwsorientObj reads them there).
inline std::uint32_t wildLooksDef(std::uint32_t def) {
    if (def == 0 || wildMeshOf(def) != 0)
        return def;
    const std::uint32_t c = refEntry(def + 4u);
    return c != 0 && wildMeshOf(c) != 0 ? c : def;
}
// The manager makes a body (part 0) at its point's position: the pending node (no object yet) whose point is there.
inline bool wildModelMake(std::uint32_t ident, std::uint32_t looks, const float* at, const char* via) {
    Wild& w = wild();
    // The pending node of this def (the row's body, or its looks) nearest the create. The create's position word holds
    // the zero point (the manager places the body afterwards), so the match is by def, with no distance bound; else,
    // a pending node of any def within its row's scatter radius of that position.
    const ::gamecore::SmallManagerNode* best = nullptr;
    const ::gamecore::SmallManagerNode* near = nullptr;
    float bestD = 0, nearD = 0;
    int pending = 0;
    for (const std::uint32_t a : wildAllNodes()) {
        const ::gamecore::SmallManagerNode* const nd = wildNodeAt(a);
        if (nd->obj != 0 || nd->stageLoadRequested == 0 || nd->area < 0 || nd->point20.animalType < 0)
            continue;
        ++pending;
        const float dx = nd->point20.pos[0] - at[0], dy = nd->point20.pos[1] - at[1], dz = nd->point20.pos[2] - at[2];
        const float d = dx * dx + dy * dy + dz * dz;
        const std::uint32_t body = wildBodyDef(wildTypeField(nd->point20.animalType, nd->tailsFlagSet != 0));
        if (body != 0 && (body == ident || wildLooksDef(body) == looks)) {
            if (best == nullptr || d < bestD)
                best = nd, bestD = d;
        } else {
            const float r = ps2ptr<::gamecore::SmallAnimalType>(
                                wildTypeTable() + static_cast<std::uint32_t>(nd->point20.animalType) * 0x34u)
                                ->scatterRadius +
                            4.0f;
            if (d < r * r && (near == nullptr || d < nearD))
                near = nd, nearD = d;
        }
    }
    const bool byDef = best != nullptr;
    if (best == nullptr)
        best = near, bestD = nearD;
    static int s_logs = 0;
    if (pending > 0 && s_logs < 24) {
        ++s_logs;
        std::fprintf(stderr,
                     "[mod-wild] create via %s: def 0x%08x looks 0x%08x at (%.2f, %.2f, %.2f), %d pending node(s); "
                     "%s point %d area %d, %.2f away\n",
                     via, ident, looks, at[0], at[1], at[2], pending,
                     best == nullptr ? "none"
                     : byDef         ? "by def"
                                     : "by place",
                     best ? best->pointIndex : -1, best ? best->area : -1, best ? std::sqrt(bestD) : 0.0f);
    }
    if (best == nullptr)
        return false;
    const WildSpawn* const s = wildSpawnOfNode(best);
    if (s == nullptr || s->model < 0)
        return false;
    WildModel& m = w.models[static_cast<std::size_t>(s->model)];
    if (m.st != WildModel::St::Ready)
        return false;
    const std::uint32_t row = wildBodyDef(wildTypeField(best->point20.animalType, best->tailsFlagSet != 0));
    const std::uint32_t def = looks, src = wildLooksDef(m.def);
    const std::uint32_t own = wildMeshOf(def);
    const auto patch = [&w](std::uint32_t addr, std::uint32_t val) {
        w.patches.push_back({addr, rd(addr)});
        wr(addr, val);
    };
    // Skeleton (+0x0C), model (+0x14), shadow (+0x1C): each A-row word and row index, where both defs have one. A
    // skeleton of its own drops the body's skeleton blur (+0x10) and cloth (+0x18), bound to the old one's nodes.
    for (const std::uint32_t off : {0x0Cu, 0x14u, 0x1Cu}) {
        const std::uint32_t hs = refSlot(def + off), cs = refSlot(src + off);
        if (hs == 0 || cs == 0 || rd(cs) == 0 || rd(cs) == static_cast<std::uint32_t>(DldSysUndefSymbol))
            continue;
        patch(hs, rd(cs));
        const std::uint32_t r =
            (rd(src + off) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        if (((rd(def + off) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) != r)
            patch(def + off, (rd(def + off) & ~(0xFFFu << 18)) | (r << 18));
        if (off == 0x0Cu && refEntry(def + 0x0Cu) != refEntry(src + 0x0Cu)) {
            for (const std::uint32_t drop : {0x10u, 0x18u})
                if (rd(def + drop) != 0)
                    patch(def + drop, 0);
        }
    }
    w.patchModel = s->model;
    std::fprintf(
        stderr,
        "[mod-wild] %s: spawn %d: %s body def 0x%08x (%s; made from 0x%08x, the row's 0x%08x) takes def 0x%08x's looks (%s): "
        "model 0x%08x (its own 0x%08x), %d word(s)\n",
        m.owner.c_str(), s->id, via, def, wildDefName(def), ident, row, src, wildDefName(src), wildMeshOf(def), own,
        static_cast<int>(w.patches.size()));
    return true;
}
// initScriptCharObj(pool, def, block, ...): the block is a host pointer; its word 1 is the position's address.
inline bool hookWildModelPre(Frame& f) {
    Wild& w = wild();
    if (++w.makeDepth != 1 || !w.patches.empty())
        return false;
    const std::uint32_t def = static_cast<std::uint32_t>(f.args[1].i);
    const std::uint32_t* const blk = static_cast<const std::uint32_t*>(
        ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[2].i)));
    if (def == 0 || blk == nullptr || !::kernel::ps2mem::isMapped(blk[1], 12))
        return false;
    wildModelMake(def, wildLooksDef(def), ps2ptr<const float>(blk[1]), "char");
    return false;
}
// initScriptLwsorientObj(group, pool, def, block, ...): the block is a game-memory address; the looks are in def +4's.
inline bool hookWildLwsPre(Frame& f) {
    Wild& w = wild();
    if (++w.makeDepth != 1 || !w.patches.empty())
        return false;
    const std::uint32_t def = static_cast<std::uint32_t>(f.args[2].i);
    const std::uint32_t blk = static_cast<std::uint32_t>(f.args[3].i);
    if (def == 0 || !::kernel::ps2mem::isMapped(blk, 8) || !::kernel::ps2mem::isMapped(rd(blk + 4u), 12))
        return false;
    const std::uint32_t looks = refEntry(def + 4u);
    if (looks != 0)
        wildModelMake(def, looks, ps2ptr<const float>(rd(blk + 4u)), "lwsorient");
    return false;
}
inline bool hookWildModelPost(Frame& f) {
    Wild& w = wild();
    if (--w.makeDepth != 0 || w.patches.empty())
        return false;
    for (auto it = w.patches.rbegin(); it != w.patches.rend(); ++it)
        wr(it->addr, it->old);
    w.patches.clear();
    const std::uint32_t obj = static_cast<std::uint32_t>(f.ret.i);
    if (w.patchModel >= 0 && static_cast<std::size_t>(w.patchModel) < w.models.size()) {
        WildModel& m = w.models[static_cast<std::size_t>(w.patchModel)];
        if (obj != 0)
            m.objs.push_back(obj);
        std::fprintf(stderr, "[mod-wild] %s: spawn %d: body 0x%08x made, its drawn model 0x%08x (the model's 0x%08x)\n",
                     m.owner.c_str(), m.spawn, obj, wildDispModel(obj), m.mesh);
    }
    w.patchModel = -1;
    return false;
}

inline std::uint32_t wildHorse() {
    return static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(addrOf(&gcGlobal()->horseGroup)));
}

inline bool mountOp(ColossusCall& c);  // mod_mount_backend.h

// wl_* and ag_* operations. str holds the owner (the mod's id).
inline bool wildlifeOp(ColossusCall& c) {
    Wild& w = wild();
    const std::string& op = c.op;
    const std::string& owner = c.str;
    if (op == "wl_kinds") {
        const std::uint32_t table = wildTypeTable(), n = wildTypeCount();
        for (std::uint32_t i = 0; i < n && i < 64; ++i) {
            const ::gamecore::SmallAnimalType* const r = ps2ptr<::gamecore::SmallAnimalType>(
                table + i * static_cast<std::uint32_t>(sizeof(::gamecore::SmallAnimalType)));
            const std::uint32_t row = table + i * static_cast<std::uint32_t>(sizeof(::gamecore::SmallAnimalType));
            const int stage =
                rd(row + 4u) != 0
                    ? ::gamecore::stagemanager_getStageNumberWithStageDataStrptr(ps2ptr<const std::uint32_t>(row + 4u))
                    : -1;
            const int tail =
                rd(row + 8u) != 0
                    ? ::gamecore::stagemanager_getStageNumberWithStageDataStrptr(ps2ptr<const std::uint32_t>(row + 8u))
                    : -1;
            for (double v : {static_cast<double>(i), static_cast<double>(r->spawnById != 0 ? 1 : 0),
                             static_cast<double>(r->poolIndex), static_cast<double>(stage), static_cast<double>(tail),
                             static_cast<double>(r->loadCount)})
                c.out.push_back(v);
            c.outStr +=
                std::string(wildKind(static_cast<int>(i)).kind) + "|" + wildKind(static_cast<int>(i)).name + "\n";
        }
        return true;
    }
    if (op == "wl_list") {
        // per creature: obj, type, pool, area, point, x, y, z, spawn id (0 the game's), tail cut, locked, flag id,
        // tail object, the model's stage (-1 its own), parked on the free list, the tail's x, y, z, the tail landed
        // (GEX_TAIL_DEATH: the player can pick it up)
        const std::uint32_t tailDead =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_GEX_TAIL_DEATH"));
        for (const WildNode& wn : wildNodes()) {
            const ::gamecore::SmallManagerNode* const nd = wildNodeAt(wn.node);
            float p[3] = {0, 0, 0};
            if (!posOf(static_cast<std::uint32_t>(nd->obj), p))
                continue;
            const WildSpawn* const s = wildSpawnOfNode(nd);
            const int mi = wildModelOfObj(static_cast<std::uint32_t>(nd->obj));
            const int model = mi < 0 ? -1
                              : w.models[static_cast<std::size_t>(mi)].type >= 0
                                  ? static_cast<int>(::gamecore::stagemanager_getStageNumberWithStageDataStrptr(
                                        ps2ptr<const std::uint32_t>(
                                            wildTypeField(w.models[static_cast<std::size_t>(mi)].type, false))))
                                  : w.models[static_cast<std::size_t>(mi)].stage;
            const std::uint32_t tail = static_cast<std::uint32_t>(nd->secondPartObj);
            float tp[3] = {0, 0, 0};
            const bool tailAt = tail != 0 && posOf(tail, tp);
            const bool landed =
                tailAt && ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(tail))->controlMode == tailDead;
            for (double v :
                 {static_cast<double>(static_cast<std::uint32_t>(nd->obj)), static_cast<double>(nd->point20.animalType),
                  static_cast<double>(wn.pool), static_cast<double>(nd->area), static_cast<double>(nd->pointIndex),
                  static_cast<double>(p[0]), static_cast<double>(p[1]), static_cast<double>(p[2]),
                  static_cast<double>(s != nullptr ? s->id : 0), static_cast<double>(nd->tailsFlagSet),
                  static_cast<double>(nd->locked), static_cast<double>(nd->flagId),
                  static_cast<double>(static_cast<std::uint32_t>(nd->secondPartObj)), static_cast<double>(model),
                  static_cast<double>(wildNodeParked(wn.node) ? 1 : 0), static_cast<double>(tp[0]),
                  static_cast<double>(tp[1]), static_cast<double>(tp[2]), static_cast<double>(landed ? 1 : 0)})
                c.out.push_back(v);
        }
        return true;
    }
    if (op == "wl_state") {
        const SmallManagerGlobals* const g = ps2ptr<SmallManagerGlobals>(cell::gamecore::smallObjPoolA);
        int live = 0, spawns = 0, cuts = 0;
        for (const WildSpawn& s : w.spawns)
            spawns += !s.dead ? 1 : 0;
        for (const WildCut& x : w.cuts)
            cuts += x.taken > 0 ? 1 : 0;
        int tables = 0;
        for (const WildTable& t : w.tables)
            tables += t.obj != 0 ? 1 : 0;
        live = static_cast<int>(wildNodes().size());
        for (double v : {static_cast<double>(g->active), static_cast<double>(g->systemLock), static_cast<double>(live),
                         static_cast<double>(spawns), static_cast<double>(cuts), static_cast<double>(tables),
                         static_cast<double>(wildAreaObjects().size())})
            c.out.push_back(v);
        return true;
    }
    if (op == "wl_spawn") {
        // type, x, y, z, count, radius, height, range, model type (-1), model stage (-1), persist (0/1), first flag id
        // (-1: chosen); str: owner, then '\x1f' and the model's GameObject name
        if (::kernel::platform::coopOn()) {
            c.err = "not while co-op is on (co-op adds its own lizards to the same tables)";
            return false;
        }
        const int type = static_cast<int>(num(c, 0, -1));
        if (type < 0 || static_cast<std::uint32_t>(type) >= wildTypeCount()) {
            c.err = "no creature type " + std::to_string(type);
            return false;
        }
        const ::gamecore::SmallAnimalType* const r =
            ps2ptr<::gamecore::SmallAnimalType>(wildTypeTable() + static_cast<std::uint32_t>(type) * 0x34u);
        const std::size_t cut = owner.find('\x1f');
        const std::string who = owner.substr(0, cut);
        const std::string modelObject = cut == std::string::npos ? "" : owner.substr(cut + 1);
        const int modelType = static_cast<int>(num(c, 8, -1)), modelStage = static_cast<int>(num(c, 9, -1));
        if (modelType >= 0 && static_cast<std::uint32_t>(modelType) >= wildTypeCount()) {
            c.err = "model: no creature type " + std::to_string(modelType);
            return false;
        }
        if (modelType < 0 && modelStage >= 0 && (modelObject.empty() || gcGetStageData(modelStage) == nullptr)) {
            c.err = modelObject.empty() ? "model: give the GameObject's name (object)"
                                        : "model: stage " + std::to_string(modelStage) + " has no stage data";
            return false;
        }
        WildSpawn s;
        s.owner = who;
        s.type = type;
        s.tracked = r->spawnById != 0;
        for (int k = 0; k < 3; ++k)
            s.pos[k] = num(c, static_cast<std::size_t>(1 + k));
        s.count = static_cast<int>(num(c, 4, 1));
        s.radius = num(c, 5);
        s.height = num(c, 6);
        s.range = num(c, 7);
        if (s.count < 1 || s.count > (s.tracked ? 8 : 20)) {
            c.err = s.tracked ? "count is 1 to 8 for a white-tailed lizard" : "count is 1 to 20";
            return false;
        }
        s.persist = num(c, 10, 0) != 0;
        const int wantId = static_cast<int>(num(c, 11, -1));
        if ((s.persist || wantId >= 0) && !s.tracked) {
            c.err = "persist and flag are for a white-tailed lizard";
            return false;
        }
        if (s.persist && wantId < 0) {
            c.err = "persist needs flag: the white-tail's flag id in its area (0 to 63), the same every session";
            return false;
        }
        if (wantId >= 0 && wantId + s.count > 64) {
            c.err =
                "flag ids run 0 to 63: " + std::to_string(s.count) + " from " + std::to_string(wantId) + " do not fit";
            return false;
        }
        // The position must be in game memory: the query keeps its address in a 32-bit cell.
        static const std::uint32_t at = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
        float* const atp = ps2ptr<float>(at);
        atp[0] = s.pos[0];
        atp[1] = s.pos[1];
        atp[2] = s.pos[2];
        atp[3] = 1.0f;
        s.area = ::gamecore::GetStageAreaNumberByPos(atp);
        std::uint32_t table = 0;
        for (const std::uint32_t o : wildAreaObjects())
            if (wildAreaOf(o) == s.area && wildObj(o)->layoutPointData.addr != 0) {
                table = wildObj(o)->layoutPointData.addr;
                for (const WildTable& t : w.tables)
                    if (t.obj == o && t.mine == table)
                        table = t.orig;
            }
        if (table == 0) {
            c.err =
                "the spot's area (" + std::to_string(s.area) + ") has no creature table loaded; spawn near the player";
            return false;
        }
        if (s.tracked) {
            // The game's tables hold areas 0 to 99 (tailsFlagSet and the rest ignore any other).
            if (s.persist && (s.area < 0 || s.area >= 100)) {
                c.err = "area " + std::to_string(s.area) + " has no place in the game's white-tail tables";
                return false;
            }
            if (wantId >= 0) {
                if (!wildIdsFree(wildUsedIds(s.area, table), wantId, s.count)) {
                    c.err = "area " + std::to_string(s.area) + ": flag ids " + std::to_string(wantId) + " to " +
                            std::to_string(wantId + s.count - 1) + " are not all free (a game point or a mod uses one)";
                    return false;
                }
                s.firstId = wantId;
            } else
                s.firstId = wildFreeIds(s.area, table, s.count);
            if (s.firstId < 0) {
                c.err = "area " + std::to_string(s.area) + " has no " + std::to_string(s.count) +
                        " free white-tail ids left (64 an area)";
                return false;
            }
        }
        s.id = w.nextId++;
        if (s.tracked)
            for (int k = 0; k < s.count; ++k)
                w.flags.push_back(WildFlag{s.area, s.firstId + k, s.id, 0, 0, s.persist});
        if (modelType >= 0 || modelStage >= 0) {
            WildModel m;
            m.owner = who;
            m.spawn = s.id;
            m.type = modelType;
            m.stage = modelType >= 0 ? -1 : modelStage;
            m.object = modelType >= 0 ? "" : modelObject;
            s.model = static_cast<int>(w.models.size());
            if (modelType >= 0) {
                // The row's stage is held through its own load count, as a node of the row holds it.
                std::int32_t& count =
                    ps2ptr<::gamecore::SmallAnimalType>(wildTypeTable() + static_cast<std::uint32_t>(modelType) * 0x34u)
                        ->loadCount;
                if (count++ == 0)
                    ::gamecore::stagemanager_loadstage_nowait_norefcount(
                        static_cast<unsigned long long>(::gamecore::stagemanager_getStageNumberWithStageDataStrptr(
                            ps2ptr<const std::uint32_t>(wildTypeField(modelType, false)))));
                w.models.push_back(m);
            } else {
                w.models.push_back(m);
                const int id = s.id;
                host().jobs.push_back([id]() { wildModelLoad(id); });
                startService();
            }
        }
        w.spawns.push_back(s);
        ++w.version;
        wildSetHook();
        std::fprintf(stderr, "[mod-wild] %s: spawn %d: type %d (%s) x%d at (%.1f, %.1f, %.1f), area %d%s%s%s\n",
                     who.c_str(), s.id, type, wildKind(type).name, s.count, s.pos[0], s.pos[1], s.pos[2], s.area,
                     s.tracked ? ", white-tail flag ids from " : "", s.tracked ? std::to_string(s.firstId).c_str() : "",
                     !s.tracked  ? ""
                     : s.persist ? " (the game's tables: kept by the save)"
                                 : " (host bits: this session's)");
        if (s.model >= 0)
            std::fprintf(stderr, "[mod-wild] %s: spawn %d: model of %s %d%s%s\n", who.c_str(), s.id,
                         modelType >= 0 ? "row" : "stage", modelType >= 0 ? modelType : modelStage,
                         modelObject.empty() || modelType >= 0 ? "" : ", GameObject_",
                         modelType >= 0 ? "" : modelObject.c_str());
        c.out.push_back(s.id);
        return true;
    }
    if (op == "wl_despawn") {
        const int id = static_cast<int>(num(c, 0));
        for (WildSpawn& s : w.spawns)
            if (s.id == id && s.owner == owner && !s.dead) {
                s.dead = true;
                ++w.version;
                std::fprintf(stderr, "[mod-wild] %s: spawn %d removed\n", owner.c_str(), id);
                return true;
            }
        c.err = "no spawn " + std::to_string(id) + " of this mod";
        return false;
    }
    if (op == "wl_remove") {
        if (::kernel::platform::coopOn()) {
            c.err = "not while co-op is on";
            return false;
        }
        const std::int32_t obj = static_cast<std::int32_t>(static_cast<std::uint32_t>(c.num.empty() ? 0.0 : c.num[0]));
        for (const WildNode& wn : wildNodes()) {
            const ::gamecore::SmallManagerNode* const nd = wildNodeAt(wn.node);
            if (nd->obj != obj)
                continue;
            if (WildSpawn* const s = wildSpawnOfNode(nd)) {
                if (s->count > 1)
                    --s->count;
                else
                    s->dead = true;
            } else {
                WildCut* cut = nullptr;
                for (WildCut& x : w.cuts)
                    if (x.owner == owner && x.area == nd->area && x.point == nd->pointIndex)
                        cut = &x;
                if (cut == nullptr) {
                    w.cuts.push_back(WildCut{owner, nd->area, nd->pointIndex, 0});
                    cut = &w.cuts.back();
                }
                ++cut->taken;
            }
            ++w.version;
            wildSetHook();
            std::fprintf(stderr, "[mod-wild] %s: creature 0x%08x (type %d, area %d point %d) taken away\n",
                         owner.c_str(), static_cast<std::uint32_t>(obj), nd->point20.animalType, nd->area,
                         nd->pointIndex);
            return true;
        }
        c.err = "no creature with that obj";
        return false;
    }
    if (op == "wl_cut_tail" || op == "wl_eat_tail") {
        const std::uint32_t obj = static_cast<std::uint32_t>(c.num.empty() ? 0.0 : c.num[0]);
        const ::gamecore::SmallManagerNode* nd = nullptr;
        for (const WildNode& wn : wildNodes()) {
            const ::gamecore::SmallManagerNode* const x = wildNodeAt(wn.node);
            if (static_cast<std::uint32_t>(x->obj) == obj || static_cast<std::uint32_t>(x->secondPartObj) == obj)
                nd = x;
        }
        if (nd == nullptr || std::string(wildKind(nd->point20.animalType).kind) != "lizard") {
            c.err = "no lizard with that obj";
            return false;
        }
        const std::uint32_t body = static_cast<std::uint32_t>(nd->obj),
                            tail = static_cast<std::uint32_t>(nd->secondPartObj);
        if (op == "wl_cut_tail") {
            // What an arrow on the attached tail does (runBowDamageLoop): the body's tail-shot word.
            const std::uint32_t aw = ::manager::GetScriptCharacterClass(ps2ptr<std::uint8_t>(body))->aiWork.addr;
            const std::uint32_t gex =
                aw != 0 ? static_cast<std::uint32_t>(ps2ptr<::gamecore::AnimalWork>(aw)->param) : 0u;
            if (tail == 0 || nd->tailsFlagSet != 0 || gex == 0) {
                c.err = "the lizard has no tail to cut";
                return false;
            }
            ps2ptr<::gamecore::GexCommonWork>(gex)->tailShot = 1;
            std::fprintf(stderr, "[mod-wild] %s: lizard 0x%08x (type %d, area %d id %d): tail 0x%08x shot\n",
                         owner.c_str(), body, nd->point20.animalType, nd->area, nd->flagId, tail);
            return true;
        }
        // The player eats the tail at once, through the eat motion's own end word (handleFruitTailReward), the
        // pick-up and the motion left out.
        const std::uint32_t p = playerObj();
        const std::uint32_t dead =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_GEX_TAIL_DEATH"));
        if (p == 0 || tail == 0 || ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(tail))->controlMode != dead) {
            c.err = p == 0 ? "no player" : "the tail is not cut and on the ground (creatures.cut_tail, then wait)";
            return false;
        }
        ::gamecore::PlayerWork* const pw =
            reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(p)));
        pw->itemPrevious = tail;
        ::gamecore::handleFruitTailReward(ps2ptr<std::uint8_t>(p));
        std::fprintf(stderr, "[mod-wild] %s: tail 0x%08x of lizard 0x%08x (area %d id %d) eaten\n", owner.c_str(), tail,
                     body, nd->area, nd->flagId);
        return true;
    }
    if (op == "wl_restore" || op == "wl_forget") {
        int n = 0;
        for (WildSpawn& s : w.spawns)
            if (s.owner == owner && !s.dead) {
                s.dead = true;
                ++n;
            }
        const std::size_t before = w.cuts.size();
        w.cuts.erase(std::remove_if(w.cuts.begin(), w.cuts.end(), [&](const WildCut& x) { return x.owner == owner; }),
                     w.cuts.end());
        n += static_cast<int>(before - w.cuts.size());
        if (n > 0) {
            ++w.version;
            std::fprintf(stderr, "[mod-wild] %s: %d change(s) undone\n", owner.c_str(), n);
        }
        c.out.push_back(n);
        return true;
    }

    // ------------------------------------------------ Agro
    const std::uint32_t horse = wildHorse();
    if (op == "ag_node") {
        // The world place of the horse's (or the mount's) skeleton node of a name, as drawn this frame.
        const std::size_t cut = c.str.find('\x1f');
        const std::string name = cut == std::string::npos ? std::string() : c.str.substr(cut + 1);
        ::manager::LayoutClass* const lc = horse != 0 ? lcOf(horse) : nullptr;
        ::manager::CharacterClass* const cc =
            horse != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(horse)) : nullptr;
        const std::uint32_t skel = cc != nullptr ? static_cast<std::uint32_t>(cc->skeleton) : 0u;
        if (lc == nullptr || skel == 0 || lc->nodeMatrices4.addr == 0)
            return true;
        const int n = static_cast<int>(rd(skel + 4u));
        for (int i = 0; i < n && i < lc->nbNodes && i < 256; ++i) {
            const std::uint32_t at = rd(rd(skel + 8u) + static_cast<std::uint32_t>(i) * 64u);
            if (at < 0x10000u || !::kernel::ps2mem::isMapped(at, 1) ||
                name != reinterpret_cast<const char*>(static_cast<std::uintptr_t>(at)))
                continue;
            const float* m = &lc->nodeMatrices4.get()[i].m[3][0];
            for (int k = 0; k < 3; ++k)
                c.out.push_back(m[k]);
            break;
        }
        return true;
    }
    if (op == "ag_state") {
        // obj, x, y, z, yaw, speed, riding, called, stand-by, life, player's riding object
        if (horse == 0) {
            c.out.push_back(0);
            return true;
        }
        ::manager::LayoutClass* const lc = lcOf(horse);
        if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0) {
            c.out.push_back(0);
            return true;
        }
        const float* pos = ps2ptr<const float>(lc->posPtr.addr);
        const float* q = ps2ptr<const float>(lc->quatPtr.addr);
        const std::uint32_t p = playerObj();
        const std::int32_t riding = p != 0 ? ::gamecore::GAMEUTIL_get_riding_horse_object(p) : 0;
        const ::gamecore::HorseWork* const hw = reinterpret_cast<const ::gamecore::HorseWork*>(
            ::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(horse)));
        const ::gamecore::PlayerWork* const pw = p != 0 ? reinterpret_cast<const ::gamecore::PlayerWork*>(
                                                              ::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(p)))
                                                        : nullptr;
        for (double v :
             {static_cast<double>(horse), static_cast<double>(pos[0]), static_cast<double>(pos[1]),
              static_cast<double>(pos[2]), static_cast<double>(rad2deg(yawOfQuat(q))),
              // A horse made this frame has no AI work yet (box_mount remaking Agro).
              static_cast<double>(hw != nullptr ? ::gamecore::getHorseInterpSpeed(ps2ptr<std::uint8_t>(horse)) : 0.0f),
              static_cast<double>(riding != 0 && static_cast<std::uint32_t>(riding) == horse ? 1 : 0),
              static_cast<double>(pw != nullptr ? pw->callHorse : 0),
              static_cast<double>(hw != nullptr ? hw->standBy : 0),
              static_cast<double>(hw != nullptr ? hw->life : 0.0f)})
            c.out.push_back(v);
        c.outStr = p != 0 ? playerModeName(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))->controlMode) : "";
        return true;
    }
    if (op == "ag_call") {
        // The whistle: CROSS on foot enters a call motion class (SCRPlayerCallHorse); her mode graph answers the
        // class (SCRConditionPlayerLastMotionShiftCheck), not the flag it sets.
        const std::uint32_t p = playerObj();
        if (horse == 0 || p == 0) {
            c.err = horse == 0 ? "Agro is not in the world" : "no player";
            return false;
        }
        const std::string mode = playerModeName(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))->controlMode);
        if (mode != "DEFAULT" && mode != "RUN") {
            c.err = "the player whistles only on foot on the ground (he is " + mode + ")";
            return false;
        }
        ::kernel::hostPadPress().bits = ::kernel::PadButton::CROSS;
        ::kernel::hostPadPress().ticks = 4;
        std::fprintf(stderr, "[mod-agro] %s: whistle\n", owner.c_str());
        return true;
    }
    if (op == "ag_place") {
        if (horse == 0) {
            c.err = "Agro is not in the world";
            return false;
        }
        const std::uint32_t p = playerObj();
        if (p != 0 && static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(p)) == horse) {
            c.err = "not while the player rides her";
            return false;
        }
        alignas(16) float pos[4] = {num(c, 0), num(c, 1), num(c, 2), 1.0f};
        alignas(16) float q[4];
        quatOfYaw(deg2rad(num(c, 3)), q);
        DebugSetObjectGeometry(horse, q, pos);
        std::fprintf(stderr, "[mod-agro] %s: placed at (%.1f, %.1f, %.1f)\n", owner.c_str(), pos[0], pos[1], pos[2]);
        return true;
    }
    if (op == "ag_mount" || op == "ag_unmount" || op == "ag_forget" || op == "ag_mount_state")
        return mountOp(c);
    c.err = "no operation named " + op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore

#include "mod_mount_backend.h"
