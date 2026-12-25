#pragma once
// Mods: the open world's placed objects, the game side of the Lua `placed`
// table; in main.cpp's unity build, after mod_arena_backend.h (whose helpers it uses).
// No ported body changes.
//
// An area's objects are the rows of its stages' StageLayout sheets, placed by initlayout through
// loadStageObjectVisible and removed with the stage by deleteGameObject's unloadObj. The host watches both: every
// row initlayout creates is a live object (its stage, row, GameObject, def), until its handle is unloaded. A hidden
// row is kept from being created (its loadEnable is 0 for that one initlayout call) and a moved one is created at the
// mod's place (its row's place and turn for that call); both are put back in the sheet when the call returns. A live
// object is hidden by unloading it, moved by unloading it and creating its row again. An added object is a host
// StageLayout over a loaded def (layout object, script animation, script character or lws orient), its first row the
// object's and the rest the rows a game's row of the same def has depending on it (the girl's head and hair), placed
// while its area's common layout is resident. A row the layout leaves to the area's script (create flag 0) is made by
// the script through loadObj on its GameObject, which caches the object at GameObject +8; it is hidden by the access
// switch the game's own SCRFuncSetDispFlagGameObj sets, and never moved (the script sets its place).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../manager/character/script_class_struct.h"
#include "../../manager/collision/damage_class_struct.h"
#include "../../manager/collision/damage_def_struct.h"
#include "../../manager/nico/lwsorient_res_struct.h"
#include "../gamecore_cells_scalar.h"
#include "../player/weapon/arrow_node_struct.h"
#include "stage_layout_struct.h"

namespace manager {
inline ScriptAnimationClass* GetScriptAnimationClass(uint8_t* obj);
}

namespace gamecore {

extern int DldSysUndefSymbol;  // link/link_globals.cpp

namespace mod_placed {

using ::kernel::platform::modhook::Frame;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;
namespace ma = ::gamecore::mod_arena;

constexpr int kMaxAdded = 64;

struct Stage {
    std::string name;
    std::uint32_t sheet = 0, dataAdrs = 0, count = 0;  // its StageLayout sheet header when last laid out
    std::int32_t pool = 0, visFlag = 0;
    float base[3] = {0, 0, 0};
    int live = 0;
    std::vector<int> scriptRows;  // rows with create flag 0: made by the area's script, not by initlayout
};

struct Live {
    std::string stage, object, def, part, kind;
    int row = 0;
    std::uint32_t elem = 0, grow = 0, obj = 0;
};

// A mod's change to one of the game's rows: hidden, moved to a world place and turn, and/or broken.
struct Rule {
    std::string owner, stage;
    int row = 0;
    bool hide = false, moved = false, broken = false;
    float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0};
    // A script-made row hidden by its access switch: the object hidden, its switch then, and the script's last wish.
    bool script = false;
    std::uint32_t hiddenObj = 0;
    int before = -1, wish = -1;
};

// A row the game's layout makes with an added object's row: one whose dependency (+0xC) names that row's GameObject
// sheet, made on its object through its attach reference (+0x10) as the shrine's girl wears her head and hair.
struct Companion {
    std::string object;
    std::uint32_t def = 0, attach = 0, focus = 0;
    int part = 0, attachRow = 0, focusRow = 0;
    StageLayout row{};  // the source row (place, turn, scale and the rest as the game's)
};

struct Added {
    std::string owner, id, object, part, anchor, mod, group, kind;
    bool withCompanions = false;
    std::vector<Companion> companions;
    int index = 0, stage = -1;  // the stage segment holding its def (a game stage or the mod's group)
    float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scale = 1.0f;
    float scaleX = 1.0f, scaleZ = 1.0f;  // the row's x and z scale (a water body's surface: its area's size)
    std::uint32_t def = 0, mem = 0, obj = 0;
    int part_ = 0, placed = 0, unplaced = 0;
    bool ready = false, gone = false, ownRef = false;
    bool breakable = false, broken = false;  // a ScriptLwsorientObjDef; broken: shown broken when placed
    std::uint32_t lastDamage = 0;
    std::string failed;
};

// A breakable a mod lets the player's attacks break (placed.breaks_by): kinds is a mask of kAttack*.
struct BreakBy {
    std::string owner, id;
    unsigned kinds = 0;
};
constexpr unsigned kAttackSword = 1;
constexpr unsigned kAttackArrow = 2;  // any of the player's arrows: bow, harpoon, whistling, explosive

// A fall waiting for the stage that holds its motion (the service fiber loads it, then sends the blow).
struct PendingFall {
    std::string owner, id;
    std::uint32_t obj = 0, sheet = 0;
    float radius = 1.0f;
    int stage = -1;
};
struct KeptFlag {
    std::string owner;
    std::uint32_t id = 0;
    bool logged = false;
};
struct HeldStage {
    std::string owner;
    int stage = -1;
    bool letGo = false;
};

struct Placed {
    bool hooks = false, fiber = false;
    std::uint32_t breakSheet = 0;        // the host's type-21 damage sheet, when a breakable's own sheet has none
    std::vector<std::uint32_t> guarded;  // breakables shown broken at once because their fall could not play
    std::vector<BreakBy> breakBy;
    std::vector<PendingFall> pending;
    std::vector<HeldStage> held;  // motion stages loaded for a fall, held until the owner restores everything
    std::uint32_t statusBlk = 0;
    std::vector<KeptFlag> keptFlags;  // story flags of a stage's ruins, kept while a mod has broken one
    std::vector<std::string> watchers;
    std::vector<Stage> stages;
    std::vector<Live> live;
    std::vector<Rule> rules;
    std::vector<Added> added;
    // A script row's GameObject row and the object nico_CreatePlayerGetItemObject made from it (the reward the player
    // takes): loadObj is handed the row itself, so nothing is cached at its +8.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> handed;
    int nextId = 1;
    std::uint32_t posBlk = 0;
    int inLayout = 0;
    // The explosive arrow's burst: the player whose explosive arrow (out of the water) struck last, the LWS objects
    // the burst kicked (with their animation def, to tell a reused address), and the (LWS, breakable) pairs met.
    int burstPlayer = -1;
    std::vector<std::pair<std::uint32_t, std::int32_t>> burstKids;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> burstMet;
};
inline Placed& placed() {
    static Placed p;
    return p;
}

inline Live* liveOf(const std::string& stage, int row);

inline std::string cstrAt(std::uint32_t a) {
    if (a == 0 || !::kernel::ps2mem::isMapped(a, 1))
        return "";
    std::string s;
    for (int i = 0; i < 64 && ::kernel::ps2mem::isMapped(a + i, 1); ++i) {
        const char ch = *ps2ptr<const char>(a + i);
        if (ch == 0)
            return s;
        if (ch < 0x20 || ch > 0x7e)
            return "";
        s += ch;
    }
    return "";
}
// The sheet a BackRef word at `at` names (0 when unresolved), and its row.
inline std::uint32_t refSheet(std::uint32_t at, std::uint32_t* row = nullptr) {
    const std::uint32_t w = mc::rd(at);
    const std::uint32_t back = w & ::kernel::ps2mem::kBackRefOffsetMask;
    if (back == 0)
        return 0;
    const std::uint32_t base = mc::rd(at - back);
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(base, sizeof(::kernel::SheetHeader)))
        return 0;
    if (row != nullptr)
        *row = (w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
    return base;
}
inline std::uint32_t rowAddr(std::uint32_t sheet, std::uint32_t row) {
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sheet);
    return h->dataAdrs + row * h->type->recordSize;
}
// rowAddr for a sheet reached through a word that may not be a reference (a script row's GameObject, the title's
// stages): 0 unless the header itself, its type, the row and its first word are mapped.
inline std::uint32_t checkedRow(std::uint32_t sheet, std::uint32_t row) {
    using ::kernel::ps2mem::isMapped;
    if (sheet == 0 || !isMapped(sheet, sizeof(::kernel::SheetHeader)))
        return 0;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sheet);
    if (h->type.addr == 0 || !isMapped(h->type.addr, sizeof(::kernel::SheetType)) || row >= h->count)
        return 0;
    const std::uint32_t a = h->dataAdrs + row * h->type->recordSize;
    return h->dataAdrs != 0 && isMapped(a, 4) ? a : 0u;
}
inline const char* kindOf(std::uint32_t cls) {
    static const char* const kKinds[][2] = {{"_LayoutObjDef", "layout"},
                                            {"_AliasLayoutObjDef", "alias layout"},
                                            {"_ScriptLayoutObjDef", "script layout"},
                                            {"_ScriptAnimationObjDef", "script animation"},
                                            {"_ScriptCharObjDef", "script character"},
                                            {"_ScriptLwsorientObjDef", "lws orient"}};
    for (const auto& k : kKinds)
        if (ma::symbolValue(k[0]) == cls && cls != 0)
            return k[1];
    return "other";
}

// initlayout's own place for its area argument (the grid cell's centre, or the origin for a negative one).
inline void baseOf(int area, float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    if (area < 0)
        return;
    const StageLayoutInfo* const li = ps2ptr<StageLayoutInfo>(stageManagerState());
    const int w = li->areasPerRow;
    if (w == 0)
        return;
    out[0] = -(((static_cast<float>(area % w) - static_cast<float>(w) * 0.5f) * li->cellW) + li->cellW * 0.5f);
    out[2] = ((static_cast<float>(area / w) - static_cast<float>(li->totalRows) * 0.5f) * li->cellH) + li->cellH * 0.5f;
}

inline Stage* stageNamed(const std::string& n) {
    for (Stage& s : placed().stages)
        if (s.name == n)
            return &s;
    return nullptr;
}
inline const Rule* ruleOf(const std::string& stage, int row) {
    for (const Rule& r : placed().rules)
        if (r.stage == stage && r.row == row)
            return &r;
    return nullptr;
}

inline void logLive(const char* what, const Live& l) {
    float w[3] = {0, 0, 0};
    mc::posOf(l.obj, w);
    for (const std::string& o : placed().watchers)
        std::fprintf(stderr, "[mod-placed] %s: %s %s row %d %s %s %s%s%s obj 0x%08x at (%.2f, %.2f, %.2f)\n", o.c_str(),
                     what, l.stage.c_str(), l.row, l.object.c_str(), l.kind.c_str(), l.def.c_str(),
                     l.part.empty() ? "" : " ", l.part.c_str(), l.obj, w[0], w[1], w[2]);
}

// A stage row's GameObject, def, kind and part (obj left as given).
inline void describe(const Stage& s, int row, Live& l) {
    const std::uint32_t elem = s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem;
    l.stage = s.name;
    l.row = row;
    l.elem = elem;
    std::uint32_t grow = 0;
    if (const std::uint32_t gsh = refSheet(elem + offsetof(StageLayout, gameObjectRef), &grow)) {
        l.object = cstrAt(ps2ptr<::kernel::SheetHeader>(gsh)->name);
        l.grow = checkedRow(gsh, grow);
        std::uint32_t drow = 0;
        if (const std::uint32_t dsh = l.grow != 0 ? refSheet(l.grow, &drow) : 0u) {
            l.def = cstrAt(ps2ptr<::kernel::SheetHeader>(dsh)->name);
            l.kind = kindOf(ps2ptr<::kernel::SheetHeader>(dsh)->type.addr);
            if (const std::uint32_t part = checkedRow(dsh, drow))
                l.part = cstrAt(mc::rd(part));
        }
    }
}

inline void addLive(Stage& s, int row) {
    const std::uint32_t elem = s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem;
    const StageLayout* const el = ps2ptr<StageLayout>(elem);
    if (el->loadedObj == 0)
        return;
    Placed& p = placed();
    // An object can pass from one stage's row to another's (the shrine girl from OP_DEMO2 to the shrine's inner
    // layout): the count given back is its old stage's.
    for (std::size_t i = 0; i < p.live.size(); ++i)
        if (p.live[i].obj == el->loadedObj || (p.live[i].stage == s.name && p.live[i].row == row)) {
            if (Stage* const was = stageNamed(p.live[i].stage))
                --was->live;
            p.live.erase(p.live.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    Live l;
    describe(s, row, l);
    l.obj = el->loadedObj;
    p.live.push_back(l);
    ++s.live;
    logLive("placed", l);
}

// The game's object of a live row taken away (its row stays in the sheet).
inline void unloadLive(Live& l) {
    if (::manager::LayoutClass* const lc = mc::lcOf(l.obj))
        lc->saveGeoFunc = 0;
    const std::uint32_t obj = l.obj;
    ps2ptr<StageLayout>(l.elem)->loadedObj = 0;
    if (l.grow != 0 && mc::rd(l.grow + 8u) == obj)
        mc::wr(l.grow + 8u, 0);
    ::gamecore::unloadObj(static_cast<int>(obj));  // the hook drops it from the live list
}

// ------------------------------------------------ rows made by the area's script (create flag 0)

inline bool isScriptRow(const Stage& s, int row) {
    return row >= 0 && static_cast<std::uint32_t>(row) < s.count &&
           ps2ptr<StageLayout>(s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem)->loadEnable == 0;
}
// The object the script made for a row: what loadObj's GameObject branch cached in its GameObject (+8), while the
// stage is resident (its live rows are how the host knows).
// The stage's memory still holds the sheet it was laid out from (a stage streamed out leaves its rows behind).
inline bool sheetIntact(const Stage& s) {
    if (s.sheet == 0 || !::kernel::ps2mem::isMapped(s.sheet, sizeof(::kernel::SheetHeader)))
        return false;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(s.sheet);
    return h->dataAdrs == s.dataAdrs && h->count == s.count && cstrAt(h->name) == s.name;
}
inline std::uint32_t scriptObjOf(const Stage& s, int row) {
    if (s.live == 0 || !sheetIntact(s) || !isScriptRow(s, row))
        return 0;
    Live l;
    describe(s, row, l);
    // only a _GameObject row caches its object at +8 (some script rows name another sheet)
    const std::uint32_t gsh =
        refSheet(s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem + offsetof(StageLayout, gameObjectRef));
    if (gsh == 0 || ps2ptr<::kernel::SheetHeader>(gsh)->type.addr != ma::symbolValue("_GameObject") || l.grow == 0 ||
        !::kernel::ps2mem::isMapped(l.grow, sizeof(GameObject)))
        return 0;
    std::uint32_t obj = mc::rd(l.grow + offsetof(GameObject, loadedObj));
    if (obj == 0)
        for (const auto& h : placed().handed)
            if (h.first == l.grow)
                obj = h.second;
    return obj != 0 && ::kernel::ps2mem::isMapped(obj, 0x200) ? obj : 0u;
}
inline Rule* scriptRuleOfGameObject(std::uint32_t grow) {
    for (Rule& r : placed().rules)
        if (r.script && r.hide)
            if (const Stage* const s = stageNamed(r.stage)) {
                Live l;
                describe(*s, r.row, l);
                if (grow != 0 && l.grow == grow)
                    return &r;
            }
    return nullptr;
}
// A hidden script-made object kept hidden as SCRFuncSetDispFlagGameObj hides one: its layout class's access switch
// (drawing and collision) off. Each tick, for the objects the script makes after the hide.
inline void enforceScriptHides() {
    for (Rule& r : placed().rules) {
        if (!r.script || !r.hide)
            continue;
        const Stage* const s = stageNamed(r.stage);
        const std::uint32_t obj = s != nullptr ? scriptObjOf(*s, r.row) : 0u;
        if (obj == 0) {
            r.hiddenObj = 0;
            continue;
        }
        ::manager::LayoutClass* const lc = mc::lcOf(obj);
        if (r.hiddenObj != obj) {
            r.hiddenObj = obj;
            r.before = lc != nullptr ? lc->collisionEnable : -1;
            r.wish = -1;
            std::fprintf(stderr, "[mod-placed] %s: %s#%d made by the area's script: obj 0x%08x %s\n", r.owner.c_str(),
                         r.stage.c_str(), r.row, obj,
                         lc != nullptr ? "hidden (access switch off)" : "has no layout class: not hidden");
        }
        if (lc != nullptr && lc->collisionEnable != 0)
            ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(obj), 0);
    }
}
inline void unhideScript(const Rule& r) {
    const Stage* const s = stageNamed(r.stage);
    const std::uint32_t obj = s != nullptr ? scriptObjOf(*s, r.row) : 0u;
    if (obj == 0 || mc::lcOf(obj) == nullptr)
        return;
    const int to = r.wish >= 0 ? r.wish : (r.hiddenObj == obj && r.before >= 0 ? r.before : 1);
    ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(obj), to);
}
// The script showing or hiding a GameObject's object: a hidden one stays hidden, its wish kept for the restore.
inline bool hookSetDispFlagGameObj(Frame& f) {
    const int flag = static_cast<int>(f.args[0].i);
    auto* const ref =
        static_cast<std::uint32_t*>(::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    std::uint32_t grow = 0;
    if (ref != nullptr && (*ref & ::kernel::ps2mem::kBackRefOffsetMask) != 0) {
        const std::uint32_t sheet = *reinterpret_cast<const std::uint32_t*>(
            reinterpret_cast<const std::uint8_t*>(ref) - (*ref & ::kernel::ps2mem::kBackRefOffsetMask));
        if (sheet != 0 && sheet != static_cast<std::uint32_t>(DldSysUndefSymbol))
            grow = ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs;
    }
    Rule* const r = scriptRuleOfGameObject(grow);
    if (r != nullptr) {
        r->wish = flag;
        std::fprintf(stderr, "[mod-placed] %s: %s#%d: the script sets its display %d; kept hidden\n", r->owner.c_str(),
                     r->stage.c_str(), r->row, flag);
    }
    ::kernel::platform::modhook::g_consume[::aom_mod_id::SCRFuncSetDispFlagGameObj] = 1;
    ::gamecore::SCRFuncSetDispFlagGameObj(r != nullptr ? 0 : flag, ref);
    return true;
}

// The reward a player takes at the shrine's spring: nico_getOmakeItem has nico_CreatePlayerGetItemObject make the
// item's HOME_ITEM<n>_GET_OBJ row from the GameObject row the time-attack item list names; nico_delOmakeItem deletes
// it when the take motion ends.
inline bool hookGetItemMade(Frame& f) {
    const std::uint32_t from = static_cast<std::uint32_t>(f.args[1].i), obj = static_cast<std::uint32_t>(f.ret.i);
    Placed& p = placed();
    if (obj == 0 || from == 0)
        return false;
    for (const Stage& s : p.stages)
        for (const int row : s.scriptRows) {
            Live l;
            describe(s, row, l);
            if (l.grow != from)
                continue;
            p.handed.erase(
                std::remove_if(p.handed.begin(), p.handed.end(),
                               [&](const std::pair<std::uint32_t, std::uint32_t>& h) { return h.first == from; }),
                p.handed.end());
            p.handed.emplace_back(from, obj);
            std::fprintf(stderr, "[mod-placed] %s#%d (%s) made by nico_CreatePlayerGetItemObject: obj 0x%08x\n",
                         s.name.c_str(), row, l.object.c_str(), obj);
            enforceScriptHides();
            return false;
        }
    std::fprintf(stderr,
                 "[mod-placed] nico_CreatePlayerGetItemObject from 0x%08x (no script row's GameObject): obj 0x%08x\n",
                 from, obj);
    return false;
}
inline bool hookGetItemDeleted(Frame&) {
    Placed& p = placed();
    const std::uint32_t obj = mc::rd(cell::gamecore::omakeGetItemObj);
    p.handed.erase(std::remove_if(p.handed.begin(), p.handed.end(),
                                  [&](const std::pair<std::uint32_t, std::uint32_t>& h) { return h.second == obj; }),
                   p.handed.end());
    for (Rule& r : p.rules)
        if (r.hiddenObj == obj)
            r.hiddenObj = 0;
    return false;
}

// A row patched by its rule for one create, put back after.
struct Patch {
    std::uint32_t elem = 0;
    StageLayout saved{};
};
inline bool patchRow(const Stage& s, int row, const Rule& r, Patch& pt) {
    pt.elem = s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem;
    StageLayout* const el = ps2ptr<StageLayout>(pt.elem);
    std::memcpy(&pt.saved, el, sizeof(StageLayout));
    if (r.script)
        return true;
    if (r.hide) {
        el->loadEnable = 0;
        return true;
    }
    if (!r.moved)
        return true;
    // world = base + (-x, y, -z); the turn as the row holds it (initlayout negates y)
    el->posX = s.base[0] - r.pos[0];
    el->posY = r.pos[1] - s.base[1];
    el->posZ = s.base[2] - r.pos[2];
    el->rotXDeg = r.rot[0];
    el->rotYDeg = r.rot[1];
    el->rotZDeg = r.rot[2];
    return true;
}
inline void unpatchRow(const Patch& pt) {
    StageLayout* const el = ps2ptr<StageLayout>(pt.elem);
    const std::uint32_t made = el->loadedObj;
    std::memcpy(el, &pt.saved, sizeof(StageLayout));
    el->loadedObj = made;
}

// ------------------------------------------------ breakables
//
// The game's breakable ruins are ScriptLwsorientObjDef rows: a character whose control mode plays its destruct
// motion (pieces falling, the before collision swapped for the after one) when a damage sheet of table type 21
// (CERBERUS_BREAKS_STRUCTURE, RUIN_*_BREAKDOWN) reaches its damage class. A broken one is created with its
// GameObjectStatus flag set, which loadObj turns into ScriptCtrlDef_SCRGflagOnStart: its motion starts at the end.

constexpr std::int32_t kBreakSheetType = 21;

inline bool isLwsOrientDef(std::uint32_t sheet) {
    const std::uint32_t cls = ma::symbolValue("_ScriptLwsorientObjDef");
    return sheet != 0 && cls != 0 && ps2ptr<::kernel::SheetHeader>(sheet)->type.addr == cls;
}
inline bool isLwsOrientObj(std::uint32_t obj) {
    return obj != 0 && ps2ptr<const ::kernel::IsysObj>(obj)->type == ::kernel::kScriptLwsOrientObj;
}

// What loadObj does for a breakable whose GameObjectStatus flag is set (its t0 argument): the motion starts broken.
inline void showBroken(std::uint32_t obj) {
    namespace xi = ::kernel::xff_import;
    const std::uint32_t imp = xi::resolveImport("ScriptCtrlDef_SCRGflagOnStart");
    const std::uint32_t ctrl = imp != 0 ? xi::rd32(imp) : 0u;
    if (ctrl == 0 || !isLwsOrientObj(obj))
        return;
    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(ps2ptr<std::uint8_t>(obj), static_cast<int>(xi::rd32(ctrl + 4u)));
}

// The damage sheet that breaks a breakable: the first row of table type 21 in its own LwsorientRes's damage sheet
// (Cenobia's ruins: CERBERUS_DAMAGE row 4, CERBERUS_BREAKS_STRUCTURE), else the host's copy of that row's fields.
inline std::uint32_t breakSheetOf(std::uint32_t lwsRow) {
    std::uint32_t resRow = 0;
    if (const std::uint32_t res = refSheet(lwsRow + 0x10u, &resRow))
        if (const std::uint32_t dmg = refSheet(rowAddr(res, resRow) + offsetof(::manager::LwsorientRes, damageDefs))) {
            const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(dmg);
            for (std::uint32_t i = 0; i < h->count; ++i) {
                const std::uint32_t r = rowAddr(dmg, i);
                if (ps2ptr<::manager::DamageDef>(r)->damageTable[0].sheetType == kBreakSheetType)
                    return r;
            }
        }
    Placed& p = placed();
    if (p.breakSheet == 0) {
        p.breakSheet =
            static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(sizeof(::manager::DamageDef), 0x10));
        ::manager::DamageDef* const d = ps2ptr<::manager::DamageDef>(p.breakSheet);
        std::memset(d, 0, sizeof *d);
        d->damageTable[0].sheetType = d->damageTable[1].sheetType = kBreakSheetType;
        d->reactionType = 32;
    }
    return p.breakSheet;
}

// True when a motion the breakable's character can play is in a stage not loaded: a _MotionKind row (reached from the
// def through its _ScriptCharObjDef, _MotionOrient and _BlendMotionDef rows) whose motion (+0x50) is unresolved.
// Cenobia's poles fall by RUIN_BEFORE_TOWER_C2_BRREAK, a stage of its own her fight loads; played without it, the
// motion lookup finds no motion and the game task that animates characters stops for good.
inline bool motionMissing(std::uint32_t defSheet, std::uint32_t defRow, std::string* which = nullptr,
                          std::uint32_t* hash = nullptr) {
    const std::uint32_t follow[] = {ma::symbolValue("_ScriptLwsorientObjDef"), ma::symbolValue("_ScriptCharObjDef"),
                                    ma::symbolValue("_MotionOrient"), ma::symbolValue("_MotionKind"),
                                    ma::symbolValue("_BlendMotionDef")};
    const std::uint32_t kindCls = follow[3];
    std::vector<std::pair<std::uint32_t, std::uint32_t>> todo{{defSheet, defRow}}, seen;
    while (!todo.empty() && seen.size() < 512) {
        const std::pair<std::uint32_t, std::uint32_t> it = todo.back();
        todo.pop_back();
        if (it.first == 0 || std::find(seen.begin(), seen.end(), it) != seen.end())
            continue;
        seen.push_back(it);
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(it.first);
        const std::uint32_t cls = h->type.addr;
        if (cls == 0 || std::find(std::begin(follow), std::end(follow), cls) == std::end(follow) ||
            it.second >= h->count)
            continue;
        const std::uint32_t addr = rowAddr(it.first, it.second);
        if (cls == kindCls && (mc::rd(addr + 0x50u) & ::kernel::ps2mem::kBackRefOffsetMask) != 0 &&
            refSheet(addr + 0x50u) == 0) {
            if (which != nullptr)
                *which = cstrAt(h->name) + " row " + std::to_string(it.second);
            // the reference's import row keeps the hash of the def it names: SH_AnimObjDef<name>
            if (hash != nullptr)
                *hash = mc::rd(addr + 0x50u - (mc::rd(addr + 0x50u) & ::kernel::ps2mem::kBackRefOffsetMask) + 4u);
            return true;
        }
        const ::kernel::SheetType* const t = ps2ptr<::kernel::SheetType>(cls);
        if (t->nRef > 64 || !::kernel::ps2mem::isMapped(t->refOffsetTable, 4u * t->nRef))
            continue;
        for (std::uint32_t i = 0; i < t->nRef; ++i) {
            std::uint32_t r = 0;
            if (const std::uint32_t s = refSheet(addr + mc::rd(t->refOffsetTable + 4u * i), &r))
                todo.push_back({s, r});
        }
    }
    return false;
}

// The def (sheet, row) of a breakable the host knows: an added one, or a game row it watched initlayout create.
inline bool defOfObj(std::uint32_t obj, std::uint32_t& sheet, std::uint32_t& row) {
    for (const Added& a : placed().added)
        if (a.obj == obj && a.ready) {
            sheet = a.def;
            row = static_cast<std::uint32_t>(a.part_);
            return true;
        }
    for (const Live& l : placed().live)
        if (l.obj == obj) {
            sheet = refSheet(l.grow, &row);
            return sheet != 0;
        }
    return false;
}

inline std::int32_t sheetType(std::uint32_t sheet);
inline void startFiber();

// The stage holding a missing motion: the one named as the def its reference names (SH_AnimObjDef<name>). Cenobia's
// poles fall by RUIN_BEFORE_TOWER_C2_BRREAK, the only def of the stage of that name; -1 when no stage is so named.
inline int stageOfMotion(std::uint32_t hash) {
    const int n = static_cast<int>(::gamecore::gcGetNbStages());
    for (int st = 0; hash != 0 && st < n; ++st)
        if (const std::uint32_t* const sd = gcGetStageData(st)) {
            const std::string name = cstrAt(*sd);
            if (!name.empty() && ::kernel::MakeStrHashValue(("SH_AnimObjDef" + name).c_str()) == hash)
                return st;
        }
    return -1;
}

// A fall whose motion is in a stage not loaded, when that stage can be found: the service fiber loads it and then
// sends the blow. False when no stage holds it.
inline bool queueFall(const std::string& owner, const std::string& id, std::uint32_t obj, std::uint32_t sheet,
                      float radius, std::uint32_t hash, std::string* note) {
    const int st = stageOfMotion(hash);
    if (st < 0)
        return false;
    Placed& p = placed();
    for (const PendingFall& q : p.pending)
        if (q.obj == obj)
            return true;
    p.pending.push_back(PendingFall{owner, id, obj, sheet, radius, st});
    std::fprintf(stderr, "[mod-placed] obj 0x%08x (%s): its fall's motion is in stage %d, not loaded: loading it\n",
                 obj, id.c_str(), st);
    if (note != nullptr)
        *note = "its fall's motion is in stage " + std::to_string(st) + ": loading it, then the fall";
    startFiber();
    return true;
}

// A structure-breaking sheet (table type 21) reaching a breakable whose fall cannot play: the letter kept from it, and
// the fall played once its motion's stage is loaded, or the ruin shown broken at once when no stage holds the motion.
// Any sender: placed.destruct, a colossus's blow, a mod's own letter.
inline bool burstReached(std::uint32_t obj, const std::uint32_t* letter);
inline bool hookBreakGuard(Frame& f) {
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    const auto* const letter = static_cast<const std::uint32_t*>(
        ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    if (letter != nullptr && burstReached(obj, letter)) {
        f.ret.i = 0;
        return true;
    }
    if (letter == nullptr || !isLwsOrientObj(obj) || sheetType(letter[5]) != kBreakSheetType)
        return false;
    std::uint32_t sheet = 0, row = 0, hash = 0;
    std::string which;
    if (!defOfObj(obj, sheet, row) || !motionMissing(sheet, row, &which, &hash))
        return false;
    f.ret.i = 0;
    std::vector<std::uint32_t>& g = placed().guarded;
    if (std::find(g.begin(), g.end(), obj) != g.end())
        return true;
    std::string owner, id;
    for (const Added& a : placed().added)
        if (a.obj == obj)
            owner = a.owner, id = a.id;
    for (const Live& l : placed().live)
        if (l.obj == obj)
            id = l.stage + "#" + std::to_string(l.row);
    if (queueFall(owner, id, obj, letter[5], 1.0f, hash, nullptr))
        return true;
    g.push_back(obj);
    for (Added& a : placed().added)
        if (a.obj == obj)
            a.broken = true;
    showBroken(obj);
    std::fprintf(stderr,
                 "[mod-placed] obj 0x%08x: its fall's motion (%s) is in a stage not loaded: broken at once instead\n",
                 obj, which.c_str());
    f.ret.i = 0;
    return true;
}

// A damage sheet letter at the object, through the receiver group a script's damage send names, as Cenobia's
// structure-breaking blow is sent.
inline void sendBreak(std::uint32_t obj, std::uint32_t sheet, float radius) {
    float w[3] = {0, 0, 0};
    mc::posOf(obj, w);
    alignas(16) float sphere[4] = {w[0], w[1], w[2], radius};
    const std::uint32_t info = static_cast<std::uint32_t>(::manager::GetScriptAnimationGlobalBaseInfo());
    ::manager::SendDamageLetter(0, ps2ptr<const ::manager::ScriptAnimationGlobalBaseInfo>(info)->damageRecvGroup,
                                static_cast<std::int32_t>(sheet), sphere);
}

// The animation (AnimObjDef sheet and row) of the motion a breakable plays now.
inline std::pair<std::uint32_t, std::uint32_t> animOf(std::uint32_t obj) {
    const ::manager::CharacterClass* const cc =
        isLwsOrientObj(obj) ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
    const std::uint32_t kind = cc != nullptr ? cc->animation.curAnimation.addr : 0u;
    std::uint32_t row = 0;
    const std::uint32_t sheet = kind != 0 ? refSheet(kind + 0x50u, &row) : 0u;
    return {sheet, row};
}

// A ruin some blows take more than once: Cenobia's poles swing at the first type-21 blow and stand again (the same
// animation as before it), and fall at the next, as her rams and the falling ruins' blows bring them down in her
// fight. The blow is sent again each time the ruin is back in the animation it stood in, up to kMaxBlows.
constexpr int kMaxBlows = 4;
struct Felling {
    std::uint32_t obj = 0, sheet = 0;
    float radius = 1.0f;
    std::pair<std::uint32_t, std::uint32_t> stand;
    int blows = 1, ticks = 0;
    bool moved = false;
};
inline std::vector<Felling>& felling() {
    static std::vector<Felling> f;
    return f;
}
inline void fell(std::uint32_t obj, std::uint32_t sheet, float radius) {
    const std::pair<std::uint32_t, std::uint32_t> stand = animOf(obj);
    sendBreak(obj, sheet, radius);
    std::vector<Felling>& f = felling();
    f.erase(std::remove_if(f.begin(), f.end(), [&](const Felling& x) { return x.obj == obj; }), f.end());
    f.push_back(Felling{obj, sheet, radius, stand});
    startFiber();
}

inline void watchFelling() {
    std::vector<Felling>& f = felling();
    for (std::size_t i = 0; i < f.size();) {
        Felling& x = f[i];
        std::uint32_t s = 0, r = 0;
        bool done = !defOfObj(x.obj, s, r) || ++x.ticks > 3600;
        if (!done) {
            const std::pair<std::uint32_t, std::uint32_t> now = animOf(x.obj);
            if (now != x.stand) {
                x.moved = true;
            } else if (x.moved) {
                done = x.blows >= kMaxBlows;
                if (!done) {
                    sendBreak(x.obj, x.sheet, x.radius);
                    ++x.blows;
                    x.moved = false;
                    x.ticks = 0;
                    std::fprintf(stderr, "[mod-placed] obj 0x%08x stands again after its blow: blow %d sent\n", x.obj,
                                 x.blows);
                }
            }
        }
        if (done)
            f.erase(f.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
}

// The breakable's damage class (loadObj's lws orient object: +0x290), for the log and to see a break begin.
inline const ::manager::DamageClass* damageOf(std::uint32_t obj) {
    return isLwsOrientObj(obj) ? &ps2ptr<::manager::ScriptLwsOrientObj>(obj)->scriptLwsOri20.character70.damage
                               : nullptr;
}
inline std::int32_t sheetType(std::uint32_t sheet) {
    return sheet != 0 && ::kernel::ps2mem::isMapped(sheet, sizeof(::manager::DamageDef))
               ? ps2ptr<::manager::DamageDef>(sheet)->damageTable[0].sheetType
               : -1;
}

// One row created again (its stage resident), with its rule applied when it has one.
inline void recreate(Stage& s, int row) {
    Placed& p = placed();
    if (p.posBlk == 0)
        p.posBlk = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
    float* const pos = ps2ptr<float>(p.posBlk);
    pos[0] = s.base[0];
    pos[1] = s.base[1];
    pos[2] = s.base[2];
    pos[3] = 1.0f;
    const std::uint32_t elem = s.dataAdrs + static_cast<std::uint32_t>(row) * ma::kElem;
    Patch pt;
    const Rule* const r = ruleOf(s.name, row);
    if (r != nullptr)
        patchRow(s, row, *r, pt);
    const bool dep = refSheet(elem + offsetof(StageLayout, dependencyRef)) != 0;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::loadStageObjectVisible] = 1;
    loadStageObjectVisible(static_cast<std::uint32_t>(s.pool), elem, p.posBlk, dep ? 1u : 0u,
                           static_cast<std::uint32_t>(s.visFlag));
    if (r != nullptr)
        unpatchRow(pt);
    addLive(s, row);
    if (r != nullptr && r->broken)
        showBroken(ps2ptr<StageLayout>(elem)->loadedObj);
}

// ------------------------------------------------ added objects

constexpr std::size_t kMaxCompanions = 8;
// The host's memory of an added object: its StageLayout sheet's slot, reference and header; per row the slots its
// references name (a BackRef's slot lies before it); its rows, one after another as initlayout steps them (its own
// first, its companions after); then per row a GameObject sheet of one row.
constexpr std::uint32_t kSlotsAt = 0x80u, kElemsAt = 0x120u, kGameObjectsAt = 0x3E0u, kGameObjectSize = 0x40u;
static_assert(kSlotsAt + (1 + kMaxCompanions) * 0x10u <= kElemsAt, "the slots overrun the rows");
static_assert(kElemsAt + (1 + kMaxCompanions) * sizeof(StageLayout) <= kGameObjectsAt, "the rows overrun");
inline std::uint32_t rowBase(const Added& a, std::size_t i) {
    return a.mem + kSlotsAt + static_cast<std::uint32_t>(i) * 0x10u;
}
inline std::uint32_t elemOf(const Added& a, std::size_t i) {
    return a.mem + kElemsAt + static_cast<std::uint32_t>(i * sizeof(StageLayout));
}
inline std::uint32_t gameObjectSheetOf(const Added& a, std::size_t i) {
    return a.mem + kGameObjectsAt + static_cast<std::uint32_t>(i) * kGameObjectSize;
}
inline std::uint32_t growOf(const Added& a, std::size_t i) {
    return gameObjectSheetOf(a, i) + 0x28u;
}

inline void placeAdded(Added& a) {
    using ma::backRef;
    const std::uint32_t size = kGameObjectsAt + kGameObjectSize * static_cast<std::uint32_t>(1 + kMaxCompanions);
    if (a.mem == 0)
        a.mem = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(size, 0x40));
    const std::uint32_t b = a.mem, layoutSlot = b, confWord = b + 0x10u, sheet = b + 0x40u;
    const std::size_t n = 1 + a.companions.size();
    std::memset(ps2ptr<std::uint8_t>(b), 0, size);
    ::kernel::SheetHeader* const lay = ps2ptr<::kernel::SheetHeader>(sheet);
    lay->type.addr = ma::symbolValue("_StageLayout");
    lay->count = static_cast<std::uint32_t>(n);
    lay->dataAdrs = elemOf(a, 0);
    mc::wr(layoutSlot, sheet);
    mc::wr(confWord, backRef(confWord, layoutSlot, 0));
    for (std::size_t i = 0; i < n; ++i) {
        const Companion* const cp = i == 0 ? nullptr : &a.companions[i - 1];
        const std::uint32_t r = rowBase(a, i), gslot = r, dslot = r + 4u, aslot = r + 8u, fslot = r + 0xCu,
                            elem = elemOf(a, i), gsh = gameObjectSheetOf(a, i), grow = growOf(a, i);
        ::kernel::SheetHeader* const go = ps2ptr<::kernel::SheetHeader>(gsh);
        go->type.addr = ma::symbolValue("_GameObject");
        go->count = 1;
        go->dataAdrs = grow;
        mc::wr(gslot, gsh);
        mc::wr(dslot, cp != nullptr ? cp->def : a.def);
        mc::wr(grow, backRef(grow, dslot, static_cast<std::uint32_t>(cp != nullptr ? cp->part : a.part_)));
        ps2ptr<GameObject>(grow)->treeId = -1;
        StageLayout* const el = ps2ptr<StageLayout>(elem);
        if (cp != nullptr) {
            // as the game's row: placed on the first row's object through its attach reference
            std::memcpy(el, &cp->row, sizeof(StageLayout));
            el->dependencyRef.word = backRef(elem + offsetof(StageLayout, dependencyRef), rowBase(a, 0), 0);
            mc::wr(aslot, cp->attach);
            el->parentAttachRef = cp->attach != 0 ? backRef(elem + offsetof(StageLayout, parentAttachRef), aslot,
                                                            static_cast<std::uint32_t>(cp->attachRow))
                                                  : 0u;
            mc::wr(fslot, cp->focus);
            el->focusSkeletonRef.word = cp->focus != 0 ? backRef(elem + offsetof(StageLayout, focusSkeletonRef), fslot,
                                                                 static_cast<std::uint32_t>(cp->focusRow))
                                                       : 0u;
            el->loadedObj = 0;
        } else {
            // initlayout with no area: world = (-x, y, -z)
            el->posX = -a.pos[0];
            el->posY = a.pos[1];
            el->posZ = -a.pos[2];
            el->rotXDeg = a.rot[0];
            el->rotYDeg = a.rot[1];
            el->rotZDeg = a.rot[2];
            el->scaleX = a.scaleX;
            el->scaleY = a.scale;
            el->scaleZ = a.scaleZ;
            el->cameraEyeDistance = 10.0f;
            el->unused_44 = 1;
        }
        el->loadEnable = 1;
        el->gameObjectRef.word = backRef(elem + offsetof(StageLayout, gameObjectRef), gslot, 0);
    }
    ++placed().inLayout;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::initlayout] = 1;
    initlayout(static_cast<int>(::kernel::rootPtn), static_cast<int>(confWord), -1, ~0ull, 1, 0);
    --placed().inLayout;
    a.obj = mc::rd(growOf(a, 0) + 8u);
    for (std::size_t i = 1; i < n; ++i)
        std::fprintf(stderr, "[mod-placed] %s: %s companion %s: obj 0x%08x\n", a.owner.c_str(), a.id.c_str(),
                     a.companions[i - 1].object.c_str(), mc::rd(growOf(a, i) + 8u));
    if (a.obj == 0) {
        a.failed = "loadObj made no object";
        std::fprintf(stderr, "[mod-placed] %s: %s (%s %s) not placed: %s\n", a.owner.c_str(), a.id.c_str(),
                     a.object.c_str(), a.part.c_str(), a.failed.c_str());
        return;
    }
    ++a.placed;
    float w[3] = {0, 0, 0};
    mc::posOf(a.obj, w);
    // the scale the object's layout class took from the row
    float sc[3] = {0, 0, 0};
    if (const ::manager::LayoutClass* const lc = mc::lcOf(a.obj))
        std::copy(lc->scale, lc->scale + 3, sc);
    std::fprintf(stderr,
                 "[mod-placed] %s: %s placed: %s %s obj 0x%08x at (%.2f, %.2f, %.2f) scale (%.3f, %.3f, %.3f) with "
                 "%s%s\n",
                 a.owner.c_str(), a.id.c_str(), a.object.c_str(), a.part.c_str(), a.obj, w[0], w[1], w[2], sc[0], sc[1],
                 sc[2], a.anchor.c_str(), a.breakable ? (a.broken ? ", broken" : ", whole") : "");
    if (a.breakable && a.broken)
        showBroken(a.obj);
}

// A breakable (ScriptLwsorientObjDef, by index) or a layout object (LayoutObjDef, by part name or index). A name
// both hold is the breakable unless a part is named: Cenobia's RUINS_WALL_C is a breakable and the layout sheet of
// its pieces.
inline bool resolveAdded(Added& a, std::string& err) {
    const std::uint32_t sh = a.part.empty() ? ma::symbolValue("SH_ScriptLwsorientObjDef" + a.object) : 0u;
    if (sh != 0 && ::kernel::ps2mem::isMapped(sh, ma::kSheet) && isLwsOrientDef(sh)) {
        if (a.index < 0 || static_cast<std::uint32_t>(a.index) >= ps2ptr<::kernel::SheetHeader>(sh)->count) {
            err = "breakable " + a.object + " has " + std::to_string(ps2ptr<::kernel::SheetHeader>(sh)->count) +
                  " rows; row " + std::to_string(a.index + 1) + " asked";
            return false;
        }
        a.def = sh;
        a.part_ = a.index;
        a.breakable = true;
        a.kind = "lws orient";
        return true;
    }
    // A script animation (the shore's waves) or a script character (the shrine's girl): loadObj makes either from a
    // StageLayout row as it makes a layout object, through its own branch (initScriptAnimationObj, initScriptCharObj).
    static const char* const kScriptDefs[][2] = {{"ScriptAnimationObjDef", "script animation"},
                                                 {"ScriptCharObjDef", "script character"}};
    std::string seen;
    for (const auto& k : kScriptDefs) {
        const std::uint32_t cls = ma::symbolValue(std::string("_") + k[0]);
        const std::uint32_t ssh = ma::symbolValue(std::string("SH_") + k[0] + a.object);
        if (ssh != 0) {
            char buf[160];
            std::snprintf(
                buf, sizeof buf, " (SH_%s%s is 0x%08x, type 0x%08x, class 0x%08x)", k[0], a.object.c_str(), ssh,
                ::kernel::ps2mem::isMapped(ssh, ma::kSheet) ? ps2ptr<::kernel::SheetHeader>(ssh)->type.addr : 0u, cls);
            seen += buf;
        }
        if (cls == 0 || ssh == 0 || !::kernel::ps2mem::isMapped(ssh, ma::kSheet) ||
            ps2ptr<::kernel::SheetHeader>(ssh)->type.addr != cls)
            continue;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(ssh);
        int row = a.index;
        if (!a.part.empty()) {
            row = -1;
            for (std::uint32_t i = 0; i < h->count && row < 0; ++i)
                if (cstrAt(mc::rd(rowAddr(ssh, i))) == a.part)
                    row = static_cast<int>(i);
            if (row < 0) {
                err = std::string(k[1]) + " " + a.object + " has no part " + a.part;
                return false;
            }
        }
        if (row < 0 || static_cast<std::uint32_t>(row) >= h->count) {
            err = std::string(k[1]) + " " + a.object + " has " + std::to_string(h->count) + " parts; part " +
                  std::to_string(row + 1) + " asked";
            return false;
        }
        a.def = ssh;
        a.part_ = row;
        a.breakable = false;
        a.kind = k[1];
        return true;
    }
    ma::Piece pc;
    pc.spec.object = a.object;
    pc.spec.part = a.part;
    pc.spec.index = a.index;
    if (!ma::resolvePiece(pc, err)) {
        if (a.part.empty())
            err = "no layout object, script animation, script character or lws orient object " + a.object +
                  " is loaded (give the stage that holds it)";
        err += seen;
        return false;
    }
    a.def = pc.def;
    a.part_ = pc.part;
    a.breakable = false;
    a.kind = "layout";
    return true;
}

// The companions of an added object, from a row of the game's that makes the same def and part in a stage laid out
// now: the rows of that stage whose dependency names its GameObject. The first such row with any is the model.
inline void findCompanions(Added& a) {
    a.companions.clear();
    if (!a.withCompanions)
        return;
    int matched = 0;
    for (const Stage& s : placed().stages) {
        if (!sheetIntact(s))
            continue;
        for (std::uint32_t i = 0; i < s.count; ++i) {
            const std::uint32_t elem = s.dataAdrs + i * ma::kElem;
            Live l;
            describe(s, static_cast<int>(i), l);
            // the same def by name and kind: a def sheet a stage holds may be another copy than the one found by name
            std::uint32_t drow = 0;
            if (l.grow == 0 || refSheet(l.grow, &drow) == 0 ||
                l.def != cstrAt(ps2ptr<::kernel::SheetHeader>(a.def)->name) || l.kind != a.kind ||
                static_cast<int>(drow) != a.part_)
                continue;
            ++matched;
            // a dependent row names its parent's GameObject sheet (loadStageObjectVisible makes it on that sheet's
            // first row's object, +8)
            const std::uint32_t gameObjectSheet = refSheet(elem + offsetof(StageLayout, gameObjectRef));
            for (std::uint32_t j = 0; j < s.count && a.companions.size() < kMaxCompanions; ++j) {
                const std::uint32_t ej = s.dataAdrs + j * ma::kElem;
                std::uint32_t deprow = 0;
                const std::uint32_t depSheet = refSheet(ej + offsetof(StageLayout, dependencyRef), &deprow);
                if (j == i || depSheet == 0 || depSheet != gameObjectSheet)
                    continue;
                Live lj;
                describe(s, static_cast<int>(j), lj);
                Companion cp;
                std::uint32_t part = 0, arow = 0, frow = 0;
                cp.def = lj.grow != 0 ? refSheet(lj.grow, &part) : 0u;
                if (cp.def == 0)
                    continue;
                cp.object = lj.object;
                cp.part = static_cast<int>(part);
                cp.attach = refSheet(ej + offsetof(StageLayout, parentAttachRef), &arow);
                cp.attachRow = static_cast<int>(arow);
                cp.focus = refSheet(ej + offsetof(StageLayout, focusSkeletonRef), &frow);
                cp.focusRow = static_cast<int>(frow);
                std::memcpy(&cp.row, ps2ptr<StageLayout>(ej), sizeof(StageLayout));
                a.companions.push_back(cp);
            }
            if (!a.companions.empty()) {
                std::string names;
                for (const Companion& cp : a.companions)
                    names += (names.empty() ? "" : ", ") + cp.object;
                std::fprintf(stderr, "[mod-placed] %s: %s brings the rows %s#%u has with it: %s\n", a.owner.c_str(),
                             a.id.c_str(), s.name.c_str(), i, names.c_str());
                return;
            }
        }
    }
    if (a.placed == 0)
        std::fprintf(
            stderr,
            "[mod-placed] %s: %s: no row of a stage laid out now has rows depending on a %s row (%d rows of it)\n",
            a.owner.c_str(), a.id.c_str(), a.object.c_str(), matched);
}

// An added breakable seen breaking by a type-21 sheet in its damage class (a colossus's blow, placed.destruct): from
// now on it is placed broken.
inline void watchBreak(Added& a) {
    const ::manager::DamageClass* const dc = a.breakable && !a.broken ? damageOf(a.obj) : nullptr;
    if (dc == nullptr)
        return;
    if (dc->damageType != a.lastDamage) {
        a.lastDamage = dc->damageType;
        std::fprintf(stderr, "[mod-placed] %s: %s damage class: state %u sheet 0x%08x type %d lock %d\n",
                     a.owner.c_str(), a.id.c_str(), dc->damageType, dc->damageDef, sheetType(dc->damageDef),
                     dc->damageLock);
    }
    if (dc->damageDef == 0 || sheetType(dc->damageDef) != kBreakSheetType)
        return;
    a.broken = true;
    std::fprintf(stderr, "[mod-placed] %s: %s breaks (damage sheet 0x%08x, type %d)\n", a.owner.c_str(), a.id.c_str(),
                 dc->damageDef, kBreakSheetType);
}
// One waiting fall: its motion's stage taken (held for the owner), then the blow sent, as the colossus's fight plays
// it with that stage loaded. Broken at once when the stage did not load or the motion is still missing after it.
inline void runPending() {
    Placed& p = placed();
    if (p.pending.empty())
        return;
    const PendingFall q = p.pending.front();
    p.pending.erase(p.pending.begin());
    if (p.statusBlk == 0)
        p.statusBlk = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
    bool have = false;
    for (const HeldStage& h : p.held)
        have = have || (h.owner == q.owner && h.stage == q.stage && !h.letGo);
    bool loaded = true;
    if (!have) {
        loaded = ::gamecore::mod_stage::take(q.stage, ps2ptr<int>(p.statusBlk));
        if (loaded)
            p.held.push_back(HeldStage{q.owner, q.stage});
        else
            ::gamecore::mod_stage::release(q.stage);
    }
    std::uint32_t sheet = 0, row = 0;
    if (!defOfObj(q.obj, sheet, row)) {
        std::fprintf(stderr, "[mod-placed] obj 0x%08x (%s) is gone before its fall\n", q.obj, q.id.c_str());
        return;
    }
    std::string which;
    if (!loaded || motionMissing(sheet, row, &which)) {
        std::fprintf(stderr, "[mod-placed] obj 0x%08x (%s): stage %d %s: broken at once instead\n", q.obj, q.id.c_str(),
                     q.stage, loaded ? ("loaded, the motion still missing: " + which).c_str() : "did not load");
        p.guarded.push_back(q.obj);
        showBroken(q.obj);
        return;
    }
    fell(q.obj, q.sheet, q.radius);
    std::fprintf(stderr,
                 "[mod-placed] obj 0x%08x (%s): stage %d loaded for its fall: break sent: sheet 0x%08x (type %d)\n",
                 q.obj, q.id.c_str(), q.stage, q.sheet, sheetType(q.sheet));
}
// Marked here (a Lua call runs outside the game's fibers), let go by the service fiber: an unload may wait.
inline void releaseHeld(const std::string& owner) {
    for (HeldStage& h : placed().held)
        if (h.owner == owner)
            h.letGo = true;
}
inline void unloadLetGo() {
    Placed& p = placed();
    for (std::size_t i = 0; i < p.held.size();)
        if (p.held[i].letGo) {
            const HeldStage h = p.held[i];
            p.held.erase(p.held.begin() + static_cast<std::ptrdiff_t>(i));
            std::fprintf(stderr, "[mod-placed] %s: stage %d (a fall's motion) let go\n", h.owner.c_str(), h.stage);
            ::gamecore::mod_stage::release(h.stage);
        } else {
            ++i;
        }
}

inline void unplaceAdded(Added& a) {
    if (a.obj == 0)
        return;
    if (::manager::LayoutClass* const lc = mc::lcOf(a.obj))
        lc->saveGeoFunc = 0;
    const std::uint32_t obj = a.obj;
    a.obj = 0;
    for (std::size_t i = a.companions.size(); i > 0; --i) {
        const std::uint32_t c = mc::rd(growOf(a, i) + 8u);
        mc::wr(growOf(a, i) + 8u, 0);
        ps2ptr<StageLayout>(elemOf(a, i))->loadedObj = 0;
        if (c != 0)
            ::gamecore::unloadObj(static_cast<int>(c));
    }
    mc::wr(growOf(a, 0) + 8u, 0);
    ::gamecore::unloadObj(static_cast<int>(obj));
    ++a.unplaced;
    std::fprintf(stderr, "[mod-placed] %s: %s removed (%s)\n", a.owner.c_str(), a.id.c_str(),
                 a.gone ? "taken away" : "its area streamed out");
}
inline bool anchorResident(const Added& a) {
    const Stage* const s = stageNamed(a.anchor);
    return s != nullptr && s->live > 0;
}

inline void setHooks();

// The service fiber: an added object's stage is loaded and its def found; it is placed while its anchor is resident.
inline void fiberEntry(void*) {
    Placed& p = placed();
    for (;;) {
        for (std::size_t i = 0; i < p.added.size();) {
            Added& a = p.added[i];
            if (!a.gone) {
                ++i;
                continue;
            }
            unplaceAdded(a);
            if (a.ownRef)
                ::gamecore::mod_stage::release(a.stage);
            p.added.erase(p.added.begin() + static_cast<std::ptrdiff_t>(i));
        }
        for (std::size_t i = 0; i < p.added.size(); ++i) {
            if (!p.added[i].ready && p.added[i].failed.empty()) {
                // loadStage yields while the sheets load, and an add meanwhile can move the list: found again after.
                const int stage = p.added[i].stage;
                const bool loaded = stage < 0 || ma::loadStage(stage);
                Added& a = p.added[i];
                if (!loaded) {
                    a.failed = "its stage did not load";
                    a.ownRef = gcGetStageData(a.stage) != nullptr;  // the reference taken, let go when it is gone
                } else {
                    a.ownRef = a.stage >= 0;
                    std::string err;
                    if (!resolveAdded(a, err))
                        a.failed = err;
                }
                if (!a.failed.empty()) {
                    std::fprintf(stderr, "[mod-placed] %s: %s not added: %s\n", a.owner.c_str(), a.id.c_str(),
                                 a.failed.c_str());
                    continue;
                }
                a.ready = true;
            }
            Added& a = p.added[i];
            if (!a.ready || !a.failed.empty())
                continue;
            const bool want = anchorResident(a);
            if (want && a.obj == 0 && a.placed == a.unplaced) {
                // The def is found again each time: a stage the game streams out and in again lies elsewhere after.
                std::string err;
                if (resolveAdded(a, err)) {
                    findCompanions(a);
                    placeAdded(a);
                }
            } else if (!want && a.obj != 0)
                unplaceAdded(a);
            else if (!want)
                a.unplaced = a.placed;  // placed again on the anchor's next stream-in
            watchBreak(a);
        }
        runPending();
        unloadLetGo();
        watchFelling();
        enforceScriptHides();
        ::gamecore::scrRun();
    }
}

// ------------------------------------------------ hooks

inline bool hookInitLayout(Frame& f) {
    Placed& p = placed();
    const std::int32_t pool = static_cast<std::int32_t>(f.args[0].i), conf = static_cast<std::int32_t>(f.args[1].i);
    const int area = static_cast<int>(f.args[2].i);
    const std::uint64_t a4 = static_cast<std::uint64_t>(f.args[3].i);
    const int a5 = static_cast<int>(f.args[4].i), teardown = static_cast<int>(f.args[5].i);
    const std::uint32_t sheet = p.inLayout == 0 ? refSheet(static_cast<std::uint32_t>(conf)) : 0;
    const std::string name = sheet != 0 ? cstrAt(ps2ptr<::kernel::SheetHeader>(sheet)->name) : std::string();
    Stage* s = nullptr;
    std::vector<Patch> patches;
    if (!name.empty()) {
        s = stageNamed(name);
        if (s == nullptr) {
            p.stages.push_back(Stage{});
            s = &p.stages.back();
            s->name = name;
        }
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sheet);
        s->sheet = sheet;
        s->dataAdrs = h->dataAdrs;
        s->count = h->count;
        s->pool = pool;
        s->visFlag = a5;
        baseOf(area, s->base);
        for (const Rule& r : p.rules)
            if (r.stage == name && r.row >= 0 && static_cast<std::uint32_t>(r.row) < s->count) {
                patches.push_back(Patch{});
                patchRow(*s, r.row, r, patches.back());
            }
    }
    ::kernel::platform::modhook::g_consume[::aom_mod_id::initlayout] = 1;
    initlayout(pool, conf, area, a4, a5, teardown);
    for (const Patch& pt : patches)
        unpatchRow(pt);
    if (s != nullptr) {
        s = stageNamed(name);  // the list may have grown
        s->scriptRows.clear();
        for (std::uint32_t i = 0; i < s->count; ++i) {
            if (isScriptRow(*s, static_cast<int>(i))) {
                s->scriptRows.push_back(static_cast<int>(i));
                Live l;
                describe(*s, static_cast<int>(i), l);
                for (const std::string& o : p.watchers)
                    std::fprintf(stderr, "[mod-placed] %s: script row %s#%u %s %s %s %s GameObject 0x%08x\n", o.c_str(),
                                 name.c_str(), i, l.object.c_str(), l.kind.c_str(), l.def.c_str(), l.part.c_str(),
                                 l.grow);
            }
            addLive(*s, static_cast<int>(i));
        }
        for (Rule& r : p.rules)
            if (r.stage == name && isScriptRow(*s, r.row) && !r.script) {
                r.script = true;
                if (r.moved)
                    std::fprintf(stderr,
                                 "[mod-placed] %s: %s#%d is made by the area's script, which sets its place: not "
                                 "moved\n",
                                 r.owner.c_str(), name.c_str(), r.row);
            }
        for (const Rule& r : p.rules)
            if (r.stage == name && r.broken && !r.hide)
                if (const Live* const l = liveOf(name, r.row))
                    showBroken(l->obj);
    }
    return true;
}

// A breakable a mod broke keeps the story's flag for it untouched: the mod's own state keeps it broken.
inline bool modBroken(std::uint32_t obj) {
    for (const Added& a : placed().added)
        if (a.obj == obj && a.breakable && a.broken)
            return true;
    for (const Rule& r : placed().rules)
        if (r.broken)
            if (const Live* const l = liveOf(r.stage, r.row))
                if (l->obj == obj)
                    return true;
    return false;
}
inline bool hookSetGameFlagForGameObj(Frame& f) {
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    if (!modBroken(obj))
        return false;
    std::fprintf(stderr, "[mod-placed] obj 0x%08x broken by a mod: the story's flag for it is left as it was\n", obj);
    f.ret.i = 0;
    return true;
}

// The story's flags of a stage's ruins, kept while a mod has broken one of them: a fall's own frame events set the
// flags of the ruins it brings down (Cenobia's pole and its core set theirs during the fall, not through
// setGameFlagForGameObj; run 22), which would make the break part of the story and of the next save.
inline std::uint32_t flagOfRow(std::uint32_t grow) {
    std::uint32_t row = 0;
    const std::uint32_t sh = refSheet(grow + offsetof(GameObject, gobjStatRef), &row);
    return sh != 0 ? ps2ptr<GameObjectStatus>(rowAddr(sh, row))->dispFlagId : 0u;
}
inline void keepStageFlags(const std::string& owner, const std::string& stage) {
    Placed& p = placed();
    for (const Live& l : p.live) {
        const std::uint32_t id = l.stage == stage && isLwsOrientObj(l.obj) ? flagOfRow(l.grow) : 0u;
        bool have = id == 0;
        for (const KeptFlag& k : p.keptFlags)
            have = have || k.id == id;
        if (!have)
            p.keptFlags.push_back(KeptFlag{owner, id});
    }
}
inline bool hookGameFlag(Frame& f) {
    const std::uint32_t id = static_cast<std::uint32_t>(f.args[0].i);
    for (KeptFlag& k : placed().keptFlags)
        if (k.id == id) {
            if (!k.logged)
                std::fprintf(stderr, "[mod-placed] story flag %u (a ruin %s broke) left as it was\n", id,
                             k.owner.c_str());
            k.logged = true;
            return true;
        }
    return false;
}

inline bool hookUnloadObj(Frame& f) {
    Placed& p = placed();
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    for (std::size_t i = 0; i < p.live.size(); ++i)
        if (p.live[i].obj == obj) {
            logLive("unloaded", p.live[i]);
            if (Stage* const s = stageNamed(p.live[i].stage))
                --s->live;
            p.live.erase(p.live.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    p.guarded.erase(std::remove(p.guarded.begin(), p.guarded.end(), obj), p.guarded.end());
    ::kernel::platform::modhook::g_consume[::aom_mod_id::unloadObj] = 1;
    ::gamecore::unloadObj(static_cast<int>(obj));
    return true;
}

inline bool beforeSwordRay(Frame& f);
inline bool afterSwordRay(Frame& f);
inline bool beforeArrowState(Frame& f);
inline bool afterKickLws(Frame& f);

inline void setHooks() {
    Placed& p = placed();
    if (p.hooks)
        return;
    p.hooks = true;
    ::kernel::platform::modHooksSetHost("handleCollisionTwoBoneRayWeapon", &beforeSwordRay);
    ::kernel::platform::modHooksSetHostAfter("handleCollisionTwoBoneRayWeapon", &afterSwordRay);
    ::kernel::platform::modHooksSetHost("arrowListStateMachine", &beforeArrowState);
    ::kernel::platform::modHooksSetHostAfter("kickLWS", &afterKickLws);
    ::kernel::platform::modHooksSetHost("initlayout", &hookInitLayout);
    ::kernel::platform::modHooksSetHost("unloadObj", &hookUnloadObj);
    ::kernel::platform::modHooksSetHost("setGameFlagForGameObj", &hookSetGameFlagForGameObj);
    ::kernel::platform::modHooksSetHost("_gameFlagSet", &hookGameFlag);
    ::kernel::platform::modHooksSetHost("_gameFlagCls", &hookGameFlag);
    ::kernel::platform::modHooksSetHost("SCRFuncSetDispFlagGameObj", &hookSetDispFlagGameObj);
    ::kernel::platform::modHooksSetHostAfter("nico_CreatePlayerGetItemObject", &hookGetItemMade);
    ::kernel::platform::modHooksSetHost("nico_delOmakeItem", &hookGetItemDeleted);
    mc::g_breakGuard = &hookBreakGuard;
    ::kernel::platform::modHooksSetHost("CheckDamageLetter", &mc::hookDamageLetter);
}

inline void startFiber() {
    Placed& p = placed();
    if (p.fiber)
        return;
    p.fiber = true;
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&fiberEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x10000, 0, 8, nullptr);
}

// The area common layout an added object streams with: <letter><digit>_COMMON_LAYOUT of the area holding it.
inline std::string anchorOf(float x, float z) {
    const StageLayoutInfo* const li = ps2ptr<StageLayoutInfo>(stageManagerState());
    const int w = li->areasPerRow > 0 ? li->areasPerRow : 10, h = li->totalRows > 0 ? li->totalRows : 10;
    const float cw = li->cellW > 0 ? li->cellW : 600.0f, ch = li->cellH > 0 ? li->cellH : 600.0f;
    // baseOf inverted: column from -x, row from z
    int col = static_cast<int>(std::floor(-x / cw + static_cast<float>(w) * 0.5f));
    int row = static_cast<int>(std::floor(z / ch + static_cast<float>(h) * 0.5f));
    col = std::max(0, std::min(w - 1, col));
    row = std::max(0, std::min(h - 1, row));
    char buf[32];
    std::snprintf(buf, sizeof buf, "%c%d_COMMON_LAYOUT", 'A' + col, row);
    return buf;
}

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t bar = s.find('\x1f', at);
        parts.push_back(s.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (bar == std::string::npos)
            return parts;
        at = bar + 1;
    }
}

inline Live* liveOf(const std::string& stage, int row) {
    for (Live& l : placed().live)
        if (l.stage == stage && l.row == row)
            return &l;
    return nullptr;
}

}  // namespace mod_placed

namespace mod_colossus {

// The live list is kept from the first tick, so a mod sees the stages laid out before it ran.
inline void placedStart() {
    ::gamecore::mod_placed::setHooks();
}

// po_* operations. str holds the owner (the mod's id), then fields after \x1f.
inline bool placedOp(ColossusCall& c) {
    namespace mp = ::gamecore::mod_placed;
    mp::Placed& p = mp::placed();
    mp::setHooks();
    const std::vector<std::string> parts = mp::split(c.str);
    const std::string& owner = parts[0];
    if (c.op == "po_watch") {
        auto it = std::find(p.watchers.begin(), p.watchers.end(), owner);
        if (num(c, 0) != 0.0f && it == p.watchers.end())
            p.watchers.push_back(owner);
        else if (num(c, 0) == 0.0f && it != p.watchers.end())
            p.watchers.erase(it);
        return true;
    }
    if (c.op == "po_near") {
        // nums: x, z, radius. Per object: x, y, z, row, flags (1 hidden, 2 moved, 4 added, 8 resident, 16 breakable,
        // 32 broken by a mod, 64 made by the area's script, 128 shown, 256 the story's flag set); outStr per
        // object: id \x1f object \x1f kind \x1f def \x1f part \x1e
        const float x = num(c, 0), z = num(c, 1), r = num(c, 2, 150.0f);
        bool more = false;
        auto emit = [&](const std::string& id, const std::string& obj, const std::string& kind, const std::string& def,
                        const std::string& part, const float w[3], int row, int flags) {
            std::string rec = id + '\x1f' + obj + '\x1f' + kind + '\x1f' + def + '\x1f' + part + '\x1e';
            if (c.outStr.size() + rec.size() > 2000 || c.out.size() + 5 > 1000) {
                more = true;
                return false;
            }
            c.outStr += rec;
            for (double v : {static_cast<double>(w[0]), static_cast<double>(w[1]), static_cast<double>(w[2]),
                             static_cast<double>(row), static_cast<double>(flags)})
                c.out.push_back(v);
            return true;
        };
        auto shown = [](std::uint32_t obj) {
            const ::manager::LayoutClass* const lc = lcOf(obj);
            return lc != nullptr && lc->collisionEnable != 0 ? 128 : 0;
        };
        for (const mp::Live& l : p.live) {
            float w[3] = {0, 0, 0};
            if (!posOf(l.obj, w) || std::hypot(w[0] - x, w[2] - z) > r)
                continue;
            const mp::Rule* const rule = mp::ruleOf(l.stage, l.row);
            // 256: the story's flag for the row (its GameObjectStatus), read only; set for a ruin the story broke
            ::kernel::platform::modhook::g_consume[::aom_mod_id::chkGameFlagForGameObj] = 1;
            const bool story = ::gamecore::chkGameFlagForGameObj(l.obj) != 0;
            const int fl = 8 | (rule != nullptr && rule->moved ? 2 : 0) | (mp::isLwsOrientObj(l.obj) ? 16 : 0) |
                           (rule != nullptr && rule->broken ? 32 : 0) | shown(l.obj) | (story ? 256 : 0);
            if (!emit(l.stage + "#" + std::to_string(l.row), l.object, l.kind, l.def, l.part, w, l.row, fl))
                break;
        }
        // the rows the area's script made: flag 64, and 1 when this mod hides them
        std::vector<std::string> madeHidden;
        for (const mp::Stage& s : p.stages)
            for (const int row : s.scriptRows) {
                const std::uint32_t obj = mp::scriptObjOf(s, row);
                float w[3] = {0, 0, 0};
                if (obj == 0 || !posOf(obj, w) || std::hypot(w[0] - x, w[2] - z) > r)
                    continue;
                mp::Live l;
                mp::describe(s, row, l);
                const mp::Rule* const rule = mp::ruleOf(s.name, row);
                const bool hid = rule != nullptr && rule->hide && rule->owner == owner;
                if (hid)
                    madeHidden.push_back(s.name + "#" + std::to_string(row));
                if (!emit(s.name + "#" + std::to_string(row), l.object, l.kind, l.def, l.part, w, row,
                          8 | 64 | (hid ? 1 : 0) | shown(obj)))
                    break;
            }
        for (const mp::Rule& rule : p.rules) {
            if (!rule.hide || rule.owner != owner)
                continue;
            if (std::find(madeHidden.begin(), madeHidden.end(), rule.stage + "#" + std::to_string(rule.row)) !=
                madeHidden.end())
                continue;
            if (!emit(rule.stage + "#" + std::to_string(rule.row), "", "", "", "", rule.pos, rule.row, 1))
                break;
        }
        for (const mp::Added& a : p.added) {
            if (a.gone || std::hypot(a.pos[0] - x, a.pos[2] - z) > r)
                continue;
            if (!emit(a.id, a.object, a.kind.empty() ? (a.breakable ? "breakable" : "layout") : a.kind, a.object,
                      a.part, a.pos, -1, 4 | (a.obj != 0 ? 8 : 0) | (a.breakable ? 16 : 0) | (a.broken ? 32 : 0)))
                break;
        }
        if (more)
            c.outStr += '\x1d';
        return true;
    }
    if (c.op == "po_hide" || c.op == "po_move") {
        // str: owner, stage; nums: row [, x, y, z, rotx, roty, rotz]
        if (parts.size() < 2) {
            c.err = "bad id";
            return false;
        }
        const int row = static_cast<int>(num(c, 0, -1.0f));
        const std::string& stage = parts[1];
        for (const mp::Rule& r : p.rules)
            if (r.stage == stage && r.row == row && r.owner != owner) {
                c.err = stage + "#" + std::to_string(row) + " is changed by " + r.owner;
                return false;
            }
        mp::Stage* const known = mp::stageNamed(stage);
        const bool script = known != nullptr && mp::isScriptRow(*known, row);
        if (script) {
            // made by the area's script (create flag 0): the script, not the row, holds it and its place
            const std::uint32_t obj = mp::scriptObjOf(*known, row);
            const ::manager::LayoutClass* const lc = lcOf(obj);
            if (c.op == "po_move") {
                c.err = stage + "#" + std::to_string(row) +
                        " is made by its area's script, which sets its place (the layout row's place is not used)" +
                        (lc != nullptr && lc->hasGeometryPointer != 0 ? "; it hangs on another object" : "");
                return false;
            }
            if (obj != 0 && lc == nullptr) {
                c.err = stage + "#" + std::to_string(row) +
                        " is made by its area's script as an object without a layout class (a sprite): it has no "
                        "access switch to turn off";
                return false;
            }
        }
        const mp::Rule* const old = mp::ruleOf(stage, row);
        const bool wasBroken = old != nullptr && old->broken;
        p.rules.erase(std::remove_if(p.rules.begin(), p.rules.end(),
                                     [&](const mp::Rule& r) { return r.stage == stage && r.row == row; }),
                      p.rules.end());
        mp::Rule r;
        r.owner = owner;
        r.stage = stage;
        r.row = row;
        r.hide = c.op == "po_hide";
        r.moved = !r.hide;
        r.broken = wasBroken;
        if (script) {
            r.script = true;
            p.rules.push_back(r);
            mp::startFiber();
            mp::enforceScriptHides();
            std::fprintf(stderr, "[mod-placed] %s: %s#%d hidden (made by the area's script%s)\n", owner.c_str(),
                         stage.c_str(), row, mp::scriptObjOf(*known, row) != 0 ? ", made now" : ", not made yet");
            return true;
        }
        mp::Live* const l = mp::liveOf(stage, row);
        if (!r.hide) {
            float w[3] = {0, 0, 0};
            if (l != nullptr)
                posOf(l->obj, w);
            for (int i = 0; i < 3; ++i)
                r.pos[i] = c.num.size() > static_cast<std::size_t>(1 + i) ? num(c, 1 + i) : w[i];
            if (l != nullptr) {
                const StageLayout* const el = ps2ptr<StageLayout>(l->elem);
                r.rot[0] = el->rotXDeg;
                r.rot[1] = el->rotYDeg;
                r.rot[2] = el->rotZDeg;
            }
            for (int i = 0; i < 3; ++i)
                if (c.num.size() > static_cast<std::size_t>(4 + i))
                    r.rot[i] = num(c, 4 + i);
        }
        p.rules.push_back(r);
        if (l != nullptr) {
            mp::Stage* const s = mp::stageNamed(stage);
            mp::unloadLive(*l);
            if (!r.hide && s != nullptr)
                mp::recreate(*s, row);
        }
        std::fprintf(stderr, "[mod-placed] %s: %s#%d %s%s\n", owner.c_str(), stage.c_str(), row,
                     r.hide ? "hidden" : "moved", l != nullptr ? " (it was resident)" : "");
        return true;
    }
    if (c.op == "po_add") {
        // str: owner, object, part, mod, group; nums: x, y, z, rotx, roty, rotz, scale, part index, stage (-1 none),
        // broken, then optionally the x and z scale (default scale)
        if (parts.size() < 5) {
            c.err = "bad add";
            return false;
        }
        int added = 0;
        for (const mp::Added& a : p.added)
            added += a.gone ? 0 : 1;
        if (added >= mp::kMaxAdded) {
            c.err = std::to_string(mp::kMaxAdded) + " objects are added already";
            return false;
        }
        mp::Added a;
        a.owner = owner;
        a.object = parts[1];
        a.part = parts[2];
        a.mod = parts[3];
        a.group = parts[4];
        for (int i = 0; i < 3; ++i) {
            a.pos[i] = num(c, i);
            a.rot[i] = num(c, 3 + i);
        }
        a.scale = num(c, 6, 1.0f);
        a.scaleX = num(c, 10, a.scale);
        a.scaleZ = num(c, 11, a.scale);
        a.index = static_cast<int>(num(c, 7));
        a.stage = static_cast<int>(num(c, 8, -1.0f));
        a.broken = num(c, 9) != 0.0f;
        a.withCompanions = parts.size() > 6 && parts[6] == "1";
        if (parts.size() > 5 && !parts[5].empty()) {
            // A stage by name, as the game's code names one: its StageData_<name> symbol holds the stage's
            // SH_StageDataDEFAULT row, whose index is the stage number (stagemanager_getStageNumberWithStageDataStrptr).
            const std::uint32_t sym = ::gamecore::mod_arena::symbolValue("StageData_" + parts[5]);
            const std::uint32_t row = sym != 0 && ::kernel::ps2mem::isMapped(sym, 4) ? rd(sym) : 0u;
            const std::uint32_t sd = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_stageDataBase));
            const std::uint32_t table = sd != 0 && sd != static_cast<std::uint32_t>(DldSysUndefSymbol)
                                            ? ps2ptr<::kernel::SheetHeader>(sd)->dataAdrs
                                            : 0u;
            if (row == 0 || table == 0 || row < table) {
                c.err = "the game names no stage " + parts[5] + " (no StageData_" + parts[5] +
                        "); a ground piece's stage is found by its place: placed.stage_at(x, z)";
                return false;
            }
            a.stage = static_cast<int>((row - table) / sizeof(StageData));
        }
        if (!a.group.empty()) {
            const int seg = ::kernel::nicoOverlay().modGroupSegment(a.mod, a.group);
            if (seg < 0) {
                c.err = "no asset group '" + a.mod + "/" + a.group +
                        "' is loaded (mod.json \"groups\" lists them; they load when the game starts)";
                return false;
            }
            a.stage = seg;
        }
        a.anchor = mp::anchorOf(a.pos[0], a.pos[2]);
        a.id = "add:" + std::to_string(p.nextId++);
        std::fprintf(stderr, "[mod-placed] %s: %s to be added: %s %s at (%.2f, %.2f, %.2f), with %s (stage %d)\n",
                     owner.c_str(), a.id.c_str(), a.object.c_str(), a.part.c_str(), a.pos[0], a.pos[1], a.pos[2],
                     a.anchor.c_str(), a.stage);
        c.outStr = a.id;
        p.added.push_back(std::move(a));
        mp::startFiber();
        return true;
    }
    if (c.op == "po_destruct") {
        // str: owner, id ("add:<n>" or "<stage>#<row>"); nums: instant (0/1), radius
        if (parts.size() < 2) {
            c.err = "bad id";
            return false;
        }
        const std::string& id = parts[1];
        bool instant = num(c, 0) != 0.0f;
        const float radius = num(c, 1, 1.0f);
        std::uint32_t obj = 0, lwsRow = 0;
        bool* broken = nullptr;
        if (id.compare(0, 4, "add:") == 0) {
            for (mp::Added& a : p.added)
                if (a.id == id && a.owner == owner && !a.gone) {
                    if (a.ready && !a.breakable) {
                        c.err = id + " (" + a.object + ") is not a breakable";
                        return false;
                    }
                    obj = a.obj;
                    lwsRow = a.ready ? mp::rowAddr(a.def, static_cast<std::uint32_t>(a.part_)) : 0u;
                    broken = &a.broken;
                }
            if (broken == nullptr) {
                c.err = "no added object " + id + " of this mod";
                return false;
            }
        } else {
            const std::size_t hash = id.rfind('#');
            if (hash == std::string::npos) {
                c.err = id + " is not an object's id";
                return false;
            }
            const std::string stage = id.substr(0, hash);
            const int row = std::atoi(id.c_str() + hash + 1);
            mp::Live* const l = mp::liveOf(stage, row);
            // One not standing now is kept broken by its rule from when its area streams in (placed.apply's broken),
            // shown at once then: only an instant break can wait.
            if ((l == nullptr && !instant) || (l != nullptr && !mp::isLwsOrientObj(l->obj))) {
                c.err = id + (l == nullptr ? " is not standing now" : " is not a breakable");
                return false;
            }
            for (const mp::Rule& r : p.rules)
                if (r.stage == stage && r.row == row && r.owner != owner) {
                    c.err = id + " is changed by " + r.owner;
                    return false;
                }
            mp::Rule* rule = nullptr;
            for (mp::Rule& r : p.rules)
                if (r.stage == stage && r.row == row)
                    rule = &r;
            if (rule == nullptr) {
                p.rules.push_back(mp::Rule{});
                rule = &p.rules.back();
                rule->owner = owner;
                rule->stage = stage;
                rule->row = row;
            }
            std::uint32_t drow = 0;
            if (l != nullptr) {
                obj = l->obj;
                if (const std::uint32_t dsh = mp::refSheet(l->grow, &drow))
                    lwsRow = mp::rowAddr(dsh, drow);
            }
            broken = &rule->broken;
            mp::keepStageFlags(owner, stage);
        }
        const bool was = *broken;
        *broken = true;
        std::string missing;
        std::uint32_t dsh = 0, drow = 0, hash = 0;
        bool queued = false;
        if (obj != 0 && !was && !instant && mp::defOfObj(obj, dsh, drow) &&
            mp::motionMissing(dsh, drow, &missing, &hash)) {
            queued = lwsRow != 0 && mp::queueFall(owner, id, obj, mp::breakSheetOf(lwsRow), radius, hash, &c.outStr);
            if (!queued) {
                std::fprintf(stderr,
                             "[mod-placed] %s: %s cannot fall here: its motion (%s) is in a stage not loaded and no "
                             "stage is named after it; broken at once instead\n",
                             owner.c_str(), id.c_str(), missing.c_str());
                c.outStr = "its fall's motion is not loaded here: broken at once";
                instant = true;
            }
        }
        if (obj != 0 && !was && !queued) {
            if (instant) {
                mp::showBroken(obj);
            } else if (lwsRow != 0) {
                const std::uint32_t sheet = mp::breakSheetOf(lwsRow);
                mp::fell(obj, sheet, radius);
                std::fprintf(stderr, "[mod-placed] %s: %s break sent: sheet 0x%08x (type %d), radius %.2f\n",
                             owner.c_str(), id.c_str(), sheet, mp::sheetType(sheet), radius);
            }
        }
        std::fprintf(stderr, "[mod-placed] %s: %s broken%s%s\n", owner.c_str(), id.c_str(), instant ? " at once" : "",
                     obj == 0 ? " (shown broken when placed)" : "");
        c.out.push_back(was ? 0.0 : 1.0);
        return true;
    }
    if (c.op == "po_breaks_by") {
        // str: owner, id ("add:<n>" or "<stage>#<row>"); nums: the kinds (mp::kAttack*), 0 to clear
        if (parts.size() < 2) {
            c.err = "bad id";
            return false;
        }
        const std::string& id = parts[1];
        const unsigned kinds = static_cast<unsigned>(num(c, 0));
        if (id.compare(0, 4, "add:") == 0) {
            bool mine = false;
            for (const mp::Added& a : p.added)
                mine = mine || (a.id == id && a.owner == owner && !a.gone);
            if (!mine) {
                c.err = "no added object " + id + " of this mod";
                return false;
            }
        } else if (id.rfind('#') == std::string::npos) {
            c.err = id + " is not an object's id";
            return false;
        }
        for (const mp::BreakBy& b : p.breakBy)
            if (b.id == id && b.owner != owner) {
                c.err = id + " is changed by " + b.owner;
                return false;
            }
        p.breakBy.erase(
            std::remove_if(p.breakBy.begin(), p.breakBy.end(), [&](const mp::BreakBy& b) { return b.id == id; }),
            p.breakBy.end());
        if (kinds != 0)
            p.breakBy.push_back(mp::BreakBy{owner, id, kinds});
        std::fprintf(stderr, "[mod-placed] %s: %s breaks by the player's attacks: kinds 0x%x\n", owner.c_str(),
                     id.c_str(), kinds);
        return true;
    }
    if (c.op == "po_restore" || c.op == "po_forget") {
        // str: owner [, id]: one change or added object, or every one of the owner's
        const std::string id = parts.size() > 1 ? parts[1] : std::string();
        int n = 0;
        p.breakBy.erase(
            std::remove_if(p.breakBy.begin(), p.breakBy.end(),
                           [&](const mp::BreakBy& b) { return b.owner == owner && (id.empty() || b.id == id); }),
            p.breakBy.end());
        if (id.empty()) {
            p.pending.erase(std::remove_if(p.pending.begin(), p.pending.end(),
                                           [&](const mp::PendingFall& q) { return q.owner == owner; }),
                            p.pending.end());
            mp::releaseHeld(owner);
            p.keptFlags.erase(std::remove_if(p.keptFlags.begin(), p.keptFlags.end(),
                                             [&](const mp::KeptFlag& k) { return k.owner == owner; }),
                              p.keptFlags.end());
        }
        for (mp::Added& a : p.added)
            if (!a.gone && a.owner == owner && (id.empty() || a.id == id)) {
                a.gone = true;  // the fiber takes it away
                ++n;
            }
        std::vector<mp::Rule> undone;
        for (std::size_t i = 0; i < p.rules.size();) {
            const mp::Rule& r = p.rules[i];
            if (r.owner == owner && (id.empty() || id == r.stage + "#" + std::to_string(r.row))) {
                undone.push_back(r);
                p.rules.erase(p.rules.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        for (const mp::Rule& r : undone) {
            ++n;
            if (r.script) {
                mp::unhideScript(r);
                std::fprintf(stderr, "[mod-placed] %s: %s#%d restored (the script's object shown as it wants)\n",
                             owner.c_str(), r.stage.c_str(), r.row);
                continue;
            }
            mp::Stage* const s = mp::stageNamed(r.stage);
            if (s == nullptr || s->live == 0)
                continue;  // the game's own row comes back with its stage
            if (mp::Live* const l = mp::liveOf(r.stage, r.row))
                mp::unloadLive(*l);
            mp::recreate(*s, r.row);
            std::fprintf(stderr, "[mod-placed] %s: %s#%d restored\n", owner.c_str(), r.stage.c_str(), r.row);
        }
        if (c.op == "po_forget") {
            auto it = std::find(p.watchers.begin(), p.watchers.end(), owner);
            if (it != p.watchers.end())
                p.watchers.erase(it);
        }
        c.out.push_back(static_cast<double>(n));
        return true;
    }
    if (c.op == "po_ground" || c.op == "po_ray") {
        // ground nums: x, z, top: straight down from top. ray nums: from x, y, z, to x, y, z. The first of the world's
        // collision (colossi left out) along it, as liveTerrain casts it; ground answers its height, ray the point.
        const bool ray = c.op == "po_ray";
        alignas(16) float from[4] = {num(c, 0), ray ? num(c, 1) : num(c, 2, 4000.0f), ray ? num(c, 2) : num(c, 1),
                                     1.0f};
        alignas(16) float to[4] = {ray ? num(c, 3) : num(c, 0), ray ? num(c, 4) : -4000.0f, ray ? num(c, 5) : num(c, 1),
                                   1.0f};
        std::int32_t* const clip = ps2ptr<std::int32_t>(block().clip);
        std::memset(clip, 0, 0x60);
        if (::manager::ClipCollisionDirectCallBack(clip, from, to,
                                                   static_cast<std::int32_t>(addrOf(&gcGlobal()->worldColiGroup)),
                                                   &notColossus, nullptr, nullptr, nullptr, nullptr) != 0) {
            const float* const hit = reinterpret_cast<const float*>(clip + 0x40 / 4);
            if (ray)
                c.out.insert(c.out.end(), {hit[0], hit[1], hit[2]});
            else if (hit[1] > kFloorPlaneReject)
                c.out.push_back(hit[1]);
        }
        return true;
    }
    if (c.op == "po_stage_at") {
        // nums: x, z. The ground piece's stage at a place, as the stream finds the pieces around the camera
        // (computeStageGridNeighbors): the place's sub-grid cell, getSegmentIndexFromCoords, the stage in its top bits.
        const std::uint32_t infoAddr = static_cast<std::uint32_t>(reinterpret_cast<std::int32_t&>(stageManagerState()));
        if (infoAddr == 0 || reinterpret_cast<std::int32_t&>(stageLayoutData()) == 0)
            return true;
        const StageAlignParam* const info = ps2ptr<StageAlignParam>(infoAddr);
        if (info->subDivX == 0 || info->subDivZ == 0)
            return true;
        const std::int32_t stepZ =
            static_cast<std::int32_t>(::vu0::ps2_div(info->chipHeight, static_cast<float>(info->subDivZ)));
        const std::int32_t stepX =
            static_cast<std::int32_t>(::vu0::ps2_div(info->chipWidth, static_cast<float>(info->subDivX)));
        if (stepX == 0 || stepZ == 0)
            return true;
        const std::int32_t x =
            static_cast<std::int32_t>(info->chipWidth * static_cast<float>(info->chipCountX) * 0.5f - num(c, 0));
        const std::int32_t z =
            static_cast<std::int32_t>(num(c, 1) + info->chipHeight * static_cast<float>(info->chipCountZ) * 0.5f);
        const std::int32_t seg = getSegmentIndexFromCoords(0, x / stepX, z / stepZ);
        std::fprintf(stderr, "[mod-placed] %s: stage at (%.2f, %.2f): cell (%d, %d) segment 0x%08x stage %d\n",
                     owner.c_str(), num(c, 0), num(c, 1), x / stepX, z / stepZ, static_cast<std::uint32_t>(seg),
                     seg >= 0 ? seg >> 15 : -1);
        if (seg >= 0 && (seg >> 15) >= 0)
            c.out.push_back(static_cast<double>(seg >> 15));
        return true;
    }
    if (c.op == "po_added") {
        // per added object of this owner: placed (0/1), times placed, times removed, ready (1 / 0 / -1 failed),
        // breakable, broken, companion rows
        for (const mp::Added& a : p.added)
            if (a.owner == owner && !a.gone) {
                c.outStr += a.id + '\x1f' + a.anchor + '\x1f' + a.kind + '\x1f' + a.failed + '\x1e';
                for (double v : {a.obj != 0 ? 1.0 : 0.0, static_cast<double>(a.placed), static_cast<double>(a.unplaced),
                                 a.ready ? 1.0 : (a.failed.empty() ? 0.0 : -1.0), a.breakable ? 1.0 : 0.0,
                                 a.broken ? 1.0 : 0.0, static_cast<double>(a.companions.size())})
                    c.out.push_back(v);
            }
        return true;
    }
    c.err = "no operation named " + c.op;
    return false;
}

}  // namespace mod_colossus

namespace mod_placed {

// The sword's ray before handleCollisionTwoBoneRayWeapon casts it: a changed ray after the call is this call's hit.
inline ::manager::GeometryPointer& swordRayBefore() {
    static ::manager::GeometryPointer g;
    return g;
}
inline ::manager::GeometryPointer* swordRayOf(Frame& f) {
    auto* const w = static_cast<::gamecore::PlayerWork*>(
        ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    return w != nullptr ? &w->weaponGeometryPointer : nullptr;
}
inline bool beforeSwordRay(Frame& f) {
    if (::manager::GeometryPointer* const r = swordRayOf(f))
        std::memcpy(&swordRayBefore(), r, sizeof *r);
    return false;
}

// A weapon's hit (`geo`, sent by `attacker`) meeting a breakable a mod let break by that weapon (placed.breaks_by):
// the blow placed.destruct sends. The object the hit met, or the parent it hangs from (SendCharaAttackMsg walks the
// same links).
inline void breakTarget(std::uint32_t target, int who, unsigned bit, const char* weapon, const char* met);
inline void breakByHit(::manager::GeometryPointer* geo, std::uint32_t attacker, unsigned bit, const char* weapon) {
    Placed& p = placed();
    const std::uint32_t hit = static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(geo));
    std::uint32_t target = hit;
    for (int up = 0; up < 4 && target != 0 && !isLwsOrientObj(target); ++up) {
        const ::manager::LayoutClass* const lc = mc::lcOf(target);
        target = lc != nullptr && lc->hasGeometryPointer != 0
                     ? static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(
                           const_cast<::manager::GeometryPointer*>(&lc->geometryPointer)))
                     : 0u;
    }
    static int seen = 0;
    if (!isLwsOrientObj(target)) {
        if (hit != 0 && seen < 8 && !p.breakBy.empty()) {
            ++seen;
            std::fprintf(stderr, "[mod-placed] %s met obj 0x%08x (type %u), no breakable above it\n", weapon, hit,
                         ::kernel::ps2mem::isMapped(hit, 4) ? ps2ptr<const ::kernel::IsysObj>(hit)->type : 0u);
        }
        return;
    }
    const int who = ::kernel::platform::coop::attackerPlayer(attacker);
    if (who < 0)
        return;
    char met[40];
    std::snprintf(met, sizeof met, ", attribute 0x%llx",
                  static_cast<unsigned long long>(::manager::GetGeometryPointerCharColAttr(geo)));
    breakTarget(target, who, bit, weapon, met);
}

// A breakable (`target`) met by player `who`'s weapon: broken when a mod let it break by that weapon.
inline void breakTarget(std::uint32_t target, int who, unsigned bit, const char* weapon, const char* met) {
    Placed& p = placed();
    std::string id;
    for (const Added& a : p.added)
        if (a.obj == target && !a.gone)
            id = a.id;
    for (const Live& l : p.live)
        if (l.obj == target)
            id = l.stage + "#" + std::to_string(l.row);
    std::fprintf(stderr, "[mod-placed] player %d's %s meets obj 0x%08x (%s)%s\n", who + 1, weapon, target,
                 id.empty() ? "not placed by the host" : id.c_str(), met);
    for (const BreakBy& b : p.breakBy) {
        if (b.id != id || (b.kinds & bit) == 0)
            continue;
        ::kernel::platform::ColossusCall c;
        c.op = "po_destruct";
        c.str = b.owner + '\x1f' + id;
        c.num = {0.0, 1.0};
        const bool ok = ::gamecore::mod_colossus::placedOp(c);
        if (ok && !c.out.empty() && c.out[0] != 0.0)
            std::fprintf(stderr, "[mod-placed] %s: %s hit by player %d (%s): broken%s%s\n", b.owner.c_str(), id.c_str(),
                         who + 1, weapon, c.outStr.empty() ? "" : ": ", c.outStr.c_str());
        else if (!ok)
            std::fprintf(stderr, "[mod-placed] %s: %s hit by player %d: %s\n", b.owner.c_str(), id.c_str(), who + 1,
                         c.err.c_str());
        break;
    }
}

// The player's sword meeting a breakable, after the game's own handling of the hit. The game itself never breaks a
// ruin by the sword: a ruin's collision has none of the attributes handleCollisionTwoBoneRayWeapon attacks (bit 8,
// classes 0x2000 / 0x3800, 0x9000 << 38), so the swing fails on it (SCRPlayerAttackFail) and sends no attack, and the
// ruins' control modes test only the damage sheet type, which a weapon's hit does not carry.
inline bool afterSwordRay(Frame& f) {
    ::manager::GeometryPointer* const ray = swordRayOf(f);
    if (ray == nullptr || std::memcmp(&swordRayBefore(), ray, sizeof *ray) == 0)
        return false;
    breakByHit(ray, static_cast<std::uint32_t>(f.args[0].i), kAttackSword, "sword");
    return false;
}

// An arrow's hit, after the game's own handling of it: arrowProjectileUpdateLoop calls arrowListStateMachine only for
// an arrow that met collision (to glance off or stick). The game's hit attacks only collision with bit 1 (out of the
// water) or bit 8; a ruin's (attribute 0x1000) has neither, so the arrow glances off and sends nothing. An opted-in
// breakable takes any of the player's arrows out of the water, as the bit-1 attack does. An explosive arrow's strike
// also replays the burst (below) for its shooter.
inline bool beforeArrowState(Frame& f) {
    Placed& p = placed();
    if (p.breakBy.empty())
        return false;
    auto* const node = static_cast<::gamecore::ArrowNode*>(
        ::kernel::platform::modhook::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    if (node == nullptr)
        return false;
    if (node->kind == ::gamecore::kArrowKindBombBow)
        p.burstPlayer = node->inWater != 0 ? -1 : ::kernel::platform::coop::attackerPlayer(node->layoutObj);
    if (node->inWater != 0)
        return false;
    breakByHit(&node->geometryPointer, node->layoutObj, kAttackArrow, "arrow");
    return false;
}

// The explosive arrow's burst. arrowProjectileUpdateLoop replays one shared LWS (cell arrowExpHitLws,
// ScriptAnimationObjDef_ARROW_EXP_HIT) where an explosive arrow strikes; its trigger track kicks a second LWS
// (kickLWS, the burst as its gp) whose damage tracks send volume letters (sheet types 10, 4 and 9) to every receiver in
// reach. A ruin's control tests none of those types, so the game's own ruins only take them. A breakable a mod lets
// arrows break takes them as the explosive arrow's hit instead, as the strike itself does: they are kept from its
// damage class, whose lock from them (lock power up to 2000, three sheets a frame from the next frame on) would refuse
// the type-21 blow the break sends (setDamageSheetFromObj).
inline std::int32_t lwsDefOf(std::uint32_t obj) {
    const ::manager::ScriptAnimationClass* const c =
        obj != 0 ? ::manager::GetScriptAnimationClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
    return c != nullptr ? c->animDefClass : 0;
}
inline bool afterKickLws(Frame& f) {
    const std::uint32_t burst = ::arrowExpHitLws(), kid = static_cast<std::uint32_t>(f.ret.i);
    if (burst == 0 || kid == 0 || static_cast<std::uint32_t>(f.args[2].i) != burst)
        return false;
    Placed& p = placed();
    p.burstMet.erase(std::remove_if(p.burstMet.begin(), p.burstMet.end(),
                                    [&](const std::pair<std::uint32_t, std::uint32_t>& m) { return m.first == kid; }),
                     p.burstMet.end());
    p.burstKids.emplace_back(kid, lwsDefOf(kid));
    if (p.burstKids.size() > 8)
        p.burstKids.erase(p.burstKids.begin());
    return false;
}
// True when the letter is kept from the breakable (one named for arrows).
inline bool burstReached(std::uint32_t obj, const std::uint32_t* letter) {
    Placed& p = placed();
    if (p.breakBy.empty() || p.burstPlayer < 0 || letter[0] != 0 || !isLwsOrientObj(obj))
        return false;
    const std::uint32_t owner = letter[4];
    bool kicked = false;
    for (const std::pair<std::uint32_t, std::int32_t>& k : p.burstKids)
        kicked = kicked || (k.first == owner && k.second != 0 && lwsDefOf(owner) == k.second);
    if (!kicked)
        return false;
    std::string id;
    for (const Added& a : p.added)
        if (a.obj == obj && !a.gone)
            id = a.id;
    for (const Live& l : p.live)
        if (l.obj == obj)
            id = l.stage + "#" + std::to_string(l.row);
    bool byArrow = false;
    for (const BreakBy& b : p.breakBy)
        byArrow = byArrow || (b.id == id && (b.kinds & kAttackArrow) != 0);
    for (const std::pair<std::uint32_t, std::uint32_t>& m : p.burstMet)
        if (m.first == owner && m.second == obj)
            return byArrow;
    p.burstMet.emplace_back(owner, obj);
    if (p.burstMet.size() > 64)
        p.burstMet.erase(p.burstMet.begin());
    breakTarget(obj, p.burstPlayer, kAttackArrow, "explosive arrow's burst", "");
    return byArrow;
}

}  // namespace mod_placed
}  // namespace gamecore
