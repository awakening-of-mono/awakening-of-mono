#pragma once
// Mods step 6c: a colossus brain written as data. The host lays a
// mod's table out as the game's own script records (SCRDataManager, SCRModeStatus, SCRFixStatus, SCRModeOrient,
// SCRConditionDef, SCRBaseFuncDef, ScriptCtrlDef) in one block of PS2 memory, and the colossus's fiber runs them
// with initScriptDataSystem and updateScriptDataSystem, the calls a colossus's own loop makes. A colossus's motion
// tables (ControlAssign and MotionOrient rows keyed on a script control bit) are not built: the host plays the
// motion a mode's bit names, with its movement and blows. Included at the end of mod_colossus_backend.h; nothing here changes a ported body.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../animation/gaze_ctrl_work_setters.h"
#include "../animation/gaze_ik_work.h"

namespace gamecore {
namespace mod_colossus {

// ------------------------------------------------ the wire form the Lua side sends (mod_colossus_lua_backend.cpp)

struct BNode {
    enum Kind { Nil, Num, Str, Bool, Tab } kind = Nil;
    double num = 0;
    std::string str;
    bool flag = false;
    std::map<std::string, BNode> fields;
    std::map<long long, BNode> items;
    const BNode* get(const char* k) const {
        auto it = fields.find(k);
        return it != fields.end() ? &it->second : nullptr;
    }
    // items 1..n in order
    std::vector<const BNode*> list() const {
        std::vector<const BNode*> v;
        for (long long i = 1; items.count(i) != 0; ++i)
            v.push_back(&items.at(i));
        return v;
    }
};

// n<number>;  s<len>:<bytes>  b0/b1  {<key><value>...}
inline bool bparse(const std::string& t, std::size_t& i, BNode& n, std::string& err, int depth) {
    if (depth > 16 || i >= t.size()) {
        err = "the table is nested too deep or cut short";
        return false;
    }
    const char c = t[i++];
    if (c == 'n') {
        const std::size_t e = t.find(';', i);
        if (e == std::string::npos)
            return err = "bad number", false;
        n.kind = BNode::Num;
        n.num = std::strtod(t.substr(i, e - i).c_str(), nullptr);
        i = e + 1;
        return true;
    }
    if (c == 's') {
        const std::size_t e = t.find(':', i);
        if (e == std::string::npos)
            return err = "bad string", false;
        const std::size_t len = static_cast<std::size_t>(std::strtoull(t.substr(i, e - i).c_str(), nullptr, 10));
        if (e + 1 + len > t.size())
            return err = "bad string", false;
        n.kind = BNode::Str;
        n.str = t.substr(e + 1, len);
        i = e + 1 + len;
        return true;
    }
    if (c == 'b') {
        n.kind = BNode::Bool;
        n.flag = i < t.size() && t[i] == '1';
        ++i;
        return true;
    }
    if (c != '{')
        return err = "bad value", false;
    n.kind = BNode::Tab;
    while (i < t.size() && t[i] != '}') {
        BNode k, v;
        if (!bparse(t, i, k, err, depth + 1) || !bparse(t, i, v, err, depth + 1))
            return false;
        if (k.kind == BNode::Str)
            n.fields[k.str] = std::move(v);
        else if (k.kind == BNode::Num)
            n.items[static_cast<long long>(k.num)] = std::move(v);
        else
            return err = "a table key must be a string or a number", false;
    }
    if (i >= t.size())
        return err = "the table is cut short", false;
    ++i;
    return true;
}

// ------------------------------------------------ the game functions a table may name

// Each is a case of the seam switches (link/bridges/scr_record_seams.h); `args` are the record fields the case passes,
// in the order a table lists its values: f12..f14 are the row's floats, "motion" a reference to one of the
// colossus's motions (the row's sp+0 word).
struct BrainFn {
    const char* name;
    bool condition;
    const char* args[3];
};
inline const BrainFn* brainFn(const std::string& n, bool condition) {
    static const BrainFn kFns[] = {
        {"SCRConditionTrue", true, {}},
        {"SCRConditionModeLapsedTime", true, {"f12"}},
        {"SCRConditionOrientLapsedTime", true, {"f12"}},
        {"SCRConditionLessDistanceToPlayerWorldXZ", true, {"f12"}},
        {"SCRConditionOverDistanceToPlayerWorldXZ", true, {"f12"}},
        {"SCRConditionLessDistanceToPlayerWorld", true, {"f12"}},
        {"SCRConditionOverDistanceToPlayerWorld", true, {"f12"}},
        {"SCRConditionOverRandomVal", true, {"f12"}},
        {"SCRConditionLessMyselfLife", true, {"f12"}},
        {"SCRConditionOverMyselfLife", true, {"f12"}},
        {"SCRConditionPlayerBossParentOverTime", true, {"f12"}},
        {"SCRConditionLessPlayerGrip", true, {"f12"}},
        {"SCRConditionMyselfMotionCheck", true, {"motion"}},
        {"SCRConditionAttacked", true, {}},
        {"SCRConditionPlayerRidingHorse", true, {}},
        {"SCRFuncSetGripDamage", false, {"f12"}},
        {"SCRFuncSetMyselfMotionSpeedRatio", false, {"f12"}},
    };
    const std::string full = (condition ? "SCRCondition" : "SCRFunc") + n;
    for (const BrainFn& f : kFns)
        if (f.condition == condition && (n == f.name || full == f.name))
            return &f;
    return nullptr;
}
inline std::string brainFnList(bool condition) {
    static const char* const kC[] = {"True",
                                     "ModeLapsedTime",
                                     "OrientLapsedTime",
                                     "LessDistanceToPlayerWorldXZ",
                                     "OverDistanceToPlayerWorldXZ",
                                     "LessDistanceToPlayerWorld",
                                     "OverDistanceToPlayerWorld",
                                     "OverRandomVal",
                                     "LessMyselfLife",
                                     "OverMyselfLife",
                                     "PlayerBossParentOverTime",
                                     "LessPlayerGrip",
                                     "MyselfMotionCheck",
                                     "Attacked",
                                     "PlayerRidingHorse"};
    static const char* const kF[] = {"SetGripDamage", "SetMyselfMotionSpeedRatio"};
    std::string s;
    for (const char* n : condition ? std::vector<const char*>(std::begin(kC), std::end(kC))
                                   : std::vector<const char*>(std::begin(kF), std::end(kF)))
        s += (s.empty() ? "" : ", ") + std::string(n);
    return s;
}
// The code word the seam switches dispatch on: the name registry's handle of the function.
inline std::uint32_t codeWordOf(const char* name) {
    namespace nr = ::kernel::name_registry;
    for (std::uint32_t i = 0; i < nr::kRetailNameCount; ++i)
        if (nr::kRetailNames[i].function >= 0 && std::strcmp(nr::kRetailNames[i].name, name) == 0)
            return nr::handleOf(static_cast<std::uint32_t>(nr::kRetailNames[i].function));
    return 0;
}

// ------------------------------------------------ the built brain

struct BrainMotion {
    std::string key, anim, then, add;
    std::uint32_t rec = 0, thenRec = 0, addRec = 0;
    bool loop = true,
         breaks = false;  // breaks: each blow also breaks structures
    float rate = 0.225f, blend = 8.0f, speed = 0.0f, face = 0.0f, damage = 10.0f, radius = 3.0f;
    std::vector<float> at;
    std::vector<int> nodes;
    int addEvery = 0, bit = 0;
};

// A mode's `look`: absent keeps the gaze the mode before set (the game skips a mode without a gaze status), false
// sends the head back to rest, then the player, a world point or one of the colossus's own skeleton nodes.
struct BrainLook {
    enum Kind { Keep = -1, Off = 0, Player = 1, Point = 2, Node = 3 } kind = Keep;
    float p[3] = {0, 0, 0};
    int node = -1;
    std::uint32_t status = 0;  // its _SCRGazeStatus record
};

struct TableBrain {
    std::uint32_t paramRef = 0;
    std::vector<BrainLook> looks;  // per mode, in modeNames order
    bool lookModes = false;        // a mode names a look: the modes drive the gaze through the game's gaze status
    std::vector<std::string> modeNames;
    std::vector<std::uint32_t> modeRecs;
    std::vector<BrainMotion> motions;
    std::vector<std::shared_ptr<PathRun>> modePaths;  // per mode, in modeNames order: the path it walks, or none
    bool inited = false, home = false;
    float hx = 0, hz = 0, hr = 0;
    std::uint64_t lastBits = 0;
    int active = -1, addTick = 0, ticks = 0, modeChanges = 0;
    float lastFrame = -1.0f, turnRate = 0.0f;
    std::vector<bool> hits;
    std::uint32_t lastMode = 0;
    int nOrient = 0, nCond = 0, nFunc = 0;
};

constexpr std::uint32_t kBrainArena = 0x20000;  // a back-reference reaches 0x3FFFF bytes back to its sheet's slot
constexpr int kBrainSlots = 48;
constexpr int kMaxBrainMotions = 32;

struct BrainSheet {
    std::uint32_t slot = 0, header = 0, data = 0, recSize = 0, count = 0;
};

class BrainBuilder {
public:
    std::string err;

    // The record type's descriptor when the game has it registered, else a host one of the same record size.
    std::uint32_t desc(const char* typeName, std::uint32_t recSize) {
        std::uint32_t a = 0;
        if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(typeName), a) && a != 0 &&
            rd(a + 0xCu) == recSize)
            return a;
        const std::uint32_t d = take(0x20, 0x10);
        wr(d + 0xCu, recSize);
        return d;
    }
    // Each colossus's brain has its own arena: its fiber's script data system runs on the records in place.
    bool begin(Slot& s) {
        if (s.brainArena == 0)
            s.brainArena = takeBlock(host().freeBrains, kBrainArena);
        base_ = s.brainArena;
        if (base_ == 0)
            return false;
        std::memset(ps2ptr<std::uint8_t>(base_), 0, kBrainArena);
        top_ = kBrainSlots * 4u;
        return base_ != 0;
    }
    // Another block of `bytes` (zeroed by its owner), its first `slots` words the sheets' slots.
    bool beginAt(std::uint32_t base, std::uint32_t bytes, int slots) {
        base_ = base;
        limit_ = bytes;
        maxSlots_ = slots;
        top_ = static_cast<std::uint32_t>(slots) * 4u;
        return base_ != 0;
    }
    std::uint32_t take(std::uint32_t n, std::uint32_t align) {
        top_ = (top_ + align - 1u) & ~(align - 1u);
        if (top_ + n > limit_) {
            if (err.empty())
                err = "the records are too large for their block (" + std::to_string(limit_) + " bytes)";
            return base_;  // writes land in the block; the build then fails on err
        }
        const std::uint32_t a = base_ + top_;
        top_ += n;
        return a;
    }
    BrainSheet sheet(const char* typeName, std::uint32_t recSize, std::uint32_t count, std::uint32_t data = 0) {
        BrainSheet s;
        if (nSlots_ >= maxSlots_) {
            err = "too many sheets";
            return s;
        }
        s.slot = base_ + 4u * static_cast<std::uint32_t>(nSlots_++);
        s.header = take(0x28, 0x10);
        s.recSize = recSize;
        s.count = count;
        s.data = data != 0 ? data : take(recSize * (count > 0 ? count : 1u), 0x10);
        wr(s.header + 0x08u, desc(typeName, recSize));
        wr(s.header + 0x0Cu, count);
        wr(s.header + 0x10u, s.data);
        wr(s.slot, s.header);
        return s;
    }
    // A packed reference at `at` to row `index` of `s`: the index above the distance back to the sheet's slot.
    static void ref(const BrainSheet& s, std::uint32_t index, std::uint32_t at) {
        wr(at, (index & ::kernel::ps2mem::kBackRefIndexMask) << ::kernel::ps2mem::kBackRefIndexShift |
                   ((at - s.slot) & ::kernel::ps2mem::kBackRefOffsetMask));
    }
    std::uint32_t used() const { return top_; }

private:
    std::uint32_t base_ = 0, top_ = 0, limit_ = kBrainArena;
    int nSlots_ = 0, maxSlots_ = kBrainSlots;
};

inline bool brainNum(const BNode* n, float& out) {
    if (n == nullptr || n->kind == BNode::Nil)
        return true;
    if (n->kind != BNode::Num)
        return false;
    out = static_cast<float>(n->num);
    return true;
}

// One function row. `entry` is { "Name", value, ... } with optional named values (f12 = ..) and, for a condition,
// expect = false. Returns the error, or "".
inline std::string brainRow(TableBrain& tb, const BNode& entry, bool condition, std::uint32_t row, int kind,
                            const std::vector<BrainSheet>& motSheets) {
    const std::vector<const BNode*> pos = entry.list();
    if (entry.kind != BNode::Tab || pos.empty() || pos[0]->kind != BNode::Str)
        return "each entry is { \"Name\", values... }";
    const BrainFn* f = brainFn(pos[0]->str, condition);
    if (f == nullptr)
        return "'" + pos[0]->str + "' is not a " + (condition ? "condition" : "function") +
               " a table brain can name; it can name: " + brainFnList(condition);
    const std::uint32_t word = codeWordOf(f->name);
    if (word == 0)
        return std::string("the name registry has no function ") + f->name;
    const std::uint32_t fnAt = condition ? 0x08u : 0x00u;
    wr(row + fnAt, word);
    if (condition) {
        wr(row + 0x00u, static_cast<std::uint32_t>(kind));
        const BNode* e = entry.get("expect");
        wr(row + 0x04u, e != nullptr && e->kind == BNode::Bool && !e->flag ? 0u : 1u);
    }
    int nargs = 0;
    while (nargs < 3 && f->args[nargs] != nullptr)
        ++nargs;
    if (static_cast<int>(pos.size()) - 1 > nargs)
        return std::string(f->name) + " takes " + std::to_string(nargs) + " value(s)";
    for (int k = 0; k < nargs; ++k) {
        const std::string slot = f->args[k];
        const BNode* v = static_cast<std::size_t>(k + 1) < pos.size() ? pos[static_cast<std::size_t>(k + 1)]
                                                                      : entry.get(slot.c_str());
        if (v == nullptr)
            return std::string(f->name) + " needs " + slot;
        if (slot == "motion") {
            if (v->kind != BNode::Str)
                return std::string(f->name) + ": the motion is a name";
            int found = -1;
            for (std::size_t m = 0; m < tb.motions.size(); ++m)
                if (tb.motions[m].key == v->str || tb.motions[m].anim == v->str)
                    found = static_cast<int>(m);
            if (found < 0)
                return std::string(f->name) + ": no motion '" + v->str + "' in the brain's motions";
            BrainBuilder::ref(motSheets[static_cast<std::size_t>(found)], 0, row + (condition ? 0x44u : 0x3Cu));
            continue;
        }
        if (v->kind != BNode::Num)
            return std::string(f->name) + ": " + slot + " is a number";
        const std::uint32_t at = condition ? 0x18u : 0x0Cu;  // f12, f13, f14
        const int fi = slot == "f12" ? 0 : slot == "f13" ? 1 : 2;
        wrf(row + at + static_cast<std::uint32_t>(fi) * 4u, static_cast<float>(v->num));
    }
    return "";
}

// Builds the records of `root` into the host block. On success `out` is the brain, ready for initScriptDataSystem on
// the colossus's fiber.
inline bool brainPaths(TableBrain& tb, const BNode& root, const BNode& modes, const std::string& mod,
                       std::string& err);  // mod_colossus_path_backend.h
inline bool brainPathStep(Slot& s, TableBrain& tb, std::uint32_t modeRec, const BrainMotion& m, float pos[3]);
inline bool pathBase(const Slot& s, float pos[3]);

inline bool buildTableBrain(Slot& s, const BNode& root, const std::string& mod, std::shared_ptr<TableBrain>& out,
                            std::string& err) {
    auto tb = std::make_shared<TableBrain>();
    if (root.kind != BNode::Tab)
        return err = "the brain is a table", false;
    const BNode* modes = root.get("modes");
    const BNode* start = root.get("start");
    if (modes == nullptr || modes->kind != BNode::Tab || modes->fields.empty())
        return err = "modes: a table of named modes is required", false;
    if (start == nullptr || start->kind != BNode::Str || modes->fields.count(start->str) == 0)
        return err = "start: the name of one of the modes is required", false;

    // Motions: the brain's own table, then any animation a mode names directly.
    auto addMotion = [&](const std::string& key, const BNode* def) -> std::string {
        BrainMotion m;
        m.key = key;
        m.anim = key;
        if (def != nullptr && def->kind == BNode::Tab) {
            if (const BNode* a = def->get("anim"))
                m.anim = a->kind == BNode::Str ? a->str : "";
            if (const BNode* l = def->get("loop"))
                m.loop = !(l->kind == BNode::Bool && !l->flag);
            if (const BNode* t = def->get("then"))
                m.then = t->kind == BNode::Str ? t->str : "";
            if (const BNode* a = def->get("add"))
                m.add = a->kind == BNode::Str ? a->str : "";
            float every = 0;
            if (!brainNum(def->get("rate"), m.rate) || !brainNum(def->get("blend"), m.blend) ||
                !brainNum(def->get("speed"), m.speed) || !brainNum(def->get("face"), m.face) ||
                !brainNum(def->get("add_every"), every))
                return "motions." + key + ": rate, blend, speed, face and add_every are numbers";
            m.addEvery = static_cast<int>(every);
            if (const BNode* b = def->get("blows")) {
                if (b->kind != BNode::Tab)
                    return "motions." + key + ".blows is a table";
                const BNode* at = b->get("at");
                const BNode* nodes = b->get("nodes");
                if (at == nullptr || nodes == nullptr)
                    return "motions." + key + ".blows needs at = {fractions} and nodes = {skeleton nodes}";
                for (const BNode* v : at->list())
                    m.at.push_back(static_cast<float>(v->num));
                for (const BNode* v : nodes->list())
                    m.nodes.push_back(static_cast<int>(v->num));
                if (!brainNum(b->get("damage"), m.damage) || !brainNum(b->get("radius"), m.radius))
                    return "motions." + key + ".blows: damage and radius are numbers";
                if (const BNode* br = b->get("breaks")) {
                    if (br->kind != BNode::Bool)
                        return "motions." + key + ".blows.breaks is true or false";
                    m.breaks = br->flag;
                }
            }
        }
        m.rec = findMotion(s, m.anim);
        if (m.rec == 0)
            return "motions." + key + ": the colossus has no motion named '" + m.anim + "'";
        if (!m.then.empty() && (m.thenRec = findMotion(s, m.then)) == 0)
            return "motions." + key + ": the colossus has no motion named '" + m.then + "'";
        if (!m.add.empty() && (m.addRec = findMotion(s, m.add)) == 0)
            return "motions." + key + ": the colossus has no motion named '" + m.add + "'";
        if (static_cast<int>(tb->motions.size()) >= kMaxBrainMotions)
            return "at most " + std::to_string(kMaxBrainMotions) + " motions";
        m.bit = 63 - static_cast<int>(tb->motions.size());  // the top bits: the character's own tables use the low
        tb->motions.push_back(m);
        return "";
    };
    if (const BNode* ms = root.get("motions")) {
        if (ms->kind != BNode::Tab)
            return err = "motions is a table", false;
        for (const auto& kv : ms->fields)
            if (!(err = addMotion(kv.first, &kv.second)).empty())
                return false;
    }
    auto motionIndex = [&](const std::string& name) {
        for (std::size_t m = 0; m < tb->motions.size(); ++m)
            if (tb->motions[m].key == name)
                return static_cast<int>(m);
        return -1;
    };
    std::vector<int> modeMotion;
    for (const auto& kv : modes->fields) {
        tb->modeNames.push_back(kv.first);
        int mi = -1;
        if (kv.second.kind != BNode::Tab)
            return err = "modes." + kv.first + " is a table", false;
        if (const BNode* mo = kv.second.get("motion")) {
            if (mo->kind != BNode::Str)
                return err = "modes." + kv.first + ".motion is a name", false;
            mi = motionIndex(mo->str);
            if (mi < 0) {
                if (!(err = addMotion(mo->str, nullptr)).empty())
                    return err = "modes." + kv.first + ": " + err, false;
                mi = static_cast<int>(tb->motions.size()) - 1;
            }
        }
        modeMotion.push_back(mi);
        BrainLook lk;
        if (const BNode* l = kv.second.get("look")) {
            const std::string where = "modes." + kv.first + ".look";
            const std::uint32_t skel =
                static_cast<std::uint32_t>(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(s.obj))->skeleton);
            const int nodes = skel != 0 ? static_cast<int>(rd(skel + 4u)) : 0;
            if (l->kind == BNode::Bool && !l->flag) {
                lk.kind = BrainLook::Off;
            } else if (l->kind == BNode::Str && l->str == "player") {
                lk.kind = BrainLook::Player;
            } else if (l->kind == BNode::Num) {
                lk.kind = BrainLook::Node;
                lk.node = static_cast<int>(l->num);
                if (static_cast<double>(lk.node) != l->num || lk.node < 0 || lk.node >= nodes)
                    return err = where + ": no skeleton node " + std::to_string(l->num) + " (the colossus has " +
                                 std::to_string(nodes) + ")",
                           false;
            } else if (l->kind == BNode::Tab && l->list().size() == 3) {
                lk.kind = BrainLook::Point;
                for (int k = 0; k < 3; ++k) {
                    const BNode* v = l->list()[static_cast<std::size_t>(k)];
                    if (v->kind != BNode::Num)
                        return err = where + ": a point is {x, y, z}", false;
                    lk.p[k] = static_cast<float>(v->num);
                }
            } else {
                return err = where + " is \"player\", {x, y, z}, a skeleton node or false", false;
            }
            tb->lookModes = true;
        }
        tb->looks.push_back(lk);
    }
    auto modeIndex = [&](const std::string& name) {
        for (std::size_t m = 0; m < tb->modeNames.size(); ++m)
            if (tb->modeNames[m] == name)
                return static_cast<int>(m);
        return -1;
    };

    // Count the rows: each function or condition run ends with a zero row, each mode's transitions with the
    // ORIENT_FINISH row.
    auto runLen = [](const BNode* l) { return l != nullptr && l->kind == BNode::Tab ? l->list().size() : 0u; };
    std::size_t nFunc = 0, nCond = 0, nOri = 0;
    auto countFuncs = [&](const BNode* l) {
        if (runLen(l) > 0)
            nFunc += runLen(l) + 1;
    };
    countFuncs(root.get("every_tick"));
    countFuncs(root.get("on_start"));
    for (const auto& kv : modes->fields) {
        for (const char* k : {"on_enter", "every_tick", "on_exit"})
            countFuncs(kv.second.get(k));
        if (const BNode* go = kv.second.get("go")) {
            if (go->kind != BNode::Tab)
                return err = "modes." + kv.first + ".go is a list", false;
            for (const BNode* g : go->list()) {
                const std::size_t n = runLen(g->get("when")) + runLen(g->get("any"));
                if (runLen(g->get("when")) > 0 && runLen(g->get("any")) > 0)
                    return err = "modes." + kv.first + ".go: a transition has when (all) or any, not both", false;
                if (n > 0)
                    nCond += n + 1;
                ++nOri;
            }
            ++nOri;
        }
    }

    const std::uint32_t finishCell = ::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH");
    const std::uint32_t finish = finishCell != 0 ? rd(finishCell) : 0u;
    if (finish == 0)
        return err = "the game's SCRConditionDef_ORIENT_FINISH row is not loaded", false;

    BrainBuilder b;
    if (!b.begin(s))
        return err = "no memory for the brain", false;
    const std::uint32_t nModes = static_cast<std::uint32_t>(tb->modeNames.size());
    const BrainSheet mgr = b.sheet("_SCRDataManager", 84, 1);
    const BrainSheet mode = b.sheet("_SCRModeStatus", 48, nModes);
    // A fix status per mode: its +0x20 is the mode's gaze status, which setSCRGazeStatus applies on entry.
    const BrainSheet fix = b.sheet("_SCRFixStatus", 36, nModes);
    std::uint32_t nLooks = 0;
    for (const BrainLook& lk : tb->looks)
        nLooks += lk.kind != BrainLook::Keep ? 1u : 0u;
    const BrainSheet gaze = nLooks != 0 ? b.sheet("_SCRGazeStatus", 44, nLooks) : BrainSheet{};
    const BrainSheet ori = b.sheet("_SCRModeOrient", 12, static_cast<std::uint32_t>(nOri));
    const BrainSheet cond = b.sheet("_SCRConditionDef", 80, static_cast<std::uint32_t>(nCond));
    const BrainSheet func = b.sheet("_SCRBaseFuncDef", 64, static_cast<std::uint32_t>(nFunc));
    const BrainSheet ctrl = b.sheet("_ScriptCtrlDef", 12, static_cast<std::uint32_t>(tb->motions.size()));
    const BrainSheet fin = b.sheet("_SCRConditionDef", 80, 1, finish);
    std::vector<BrainSheet> mot;
    for (const BrainMotion& m : tb->motions)
        mot.push_back(b.sheet("_MotionKind", kMotionStride, 1, m.rec));
    tb->paramRef = b.take(4, 4);
    BrainBuilder::ref(mgr, 0, tb->paramRef);
    if (!b.err.empty())
        return err = b.err, false;

    for (std::size_t m = 0; m < tb->motions.size(); ++m) {
        const std::uint32_t r = ctrl.data + static_cast<std::uint32_t>(m) * 12u;
        wr(r + 4u, static_cast<std::uint32_t>(tb->motions[m].bit));
        wr(r + 8u, 1u);
    }

    std::uint32_t nextFunc = 0, nextCond = 0, nextOri = 0, nextLook = 0;
    // A function run at `at`: its rows, then a zero row.
    auto funcRun = [&](const BNode* l, std::uint32_t at, const std::string& where) -> bool {
        if (runLen(l) == 0)
            return true;
        BrainBuilder::ref(func, nextFunc, at);
        for (const BNode* e : l->list()) {
            const std::string e2 = brainRow(*tb, *e, false, func.data + nextFunc * 64u, 0, mot);
            if (!e2.empty())
                return err = where + ": " + e2, false;
            ++nextFunc;
        }
        ++nextFunc;
        return true;
    };
    const std::uint32_t mg = mgr.data;
    wr(mg + 0u, 0xFFFFFFFFu);  // no movement control: the host moves the body
    BrainBuilder::ref(mode, static_cast<std::uint32_t>(modeIndex(start->str)), mg + 12u);
    if (!funcRun(root.get("on_start"), mg + 44u, "on_start") ||
        !funcRun(root.get("every_tick"), mg + 52u, "every_tick"))
        return false;

    for (std::uint32_t i = 0; i < nModes; ++i) {
        const std::string& name = tb->modeNames[i];
        const BNode& md = modes->fields.at(name);
        const std::uint32_t r = mode.data + i * 48u;
        tb->modeRecs.push_back(r);
        BrainBuilder::ref(fix, i, r + 0x00u);
        BrainLook& lk = tb->looks[i];
        if (lk.kind != BrainLook::Keep) {
            // _SCRGazeStatus as setSCRGazeStatus reads it: +0 exec, +4 going angle (gazeForBrain), +8 next distance,
            // +0xC target kind (1 the player object, 3 a position the host keeps), +0x10 view judge (0: no perception
            // test), +0x14 root turn, +0x18/+0x1C/+0x20 the limit ratios, +0x24 the bird coefficient, +0x28 no sub
            // parameter (the chain's own).
            const std::uint32_t at = gaze.data + nextLook * 44u;
            lk.status = at;
            wr(at + 0x00u, lk.kind == BrainLook::Off ? 0u : 1u);
            wrf(at + 0x04u, 90.0f);
            wr(at + 0x0Cu, lk.kind == BrainLook::Player ? 1u : lk.kind == BrainLook::Off ? 0u : 3u);
            wrf(at + 0x18u, 1.0f);
            wrf(at + 0x1Cu, 1.0f);
            wrf(at + 0x20u, 1.0f);
            wrf(at + 0x24u, 1.0f);
            BrainBuilder::ref(gaze, nextLook, fix.data + i * 36u + 0x20u);
            ++nextLook;
        }
        const int mi = modeMotion[i];
        if (mi >= 0) {
            BrainBuilder::ref(ctrl, static_cast<std::uint32_t>(mi), r + 0x0Cu);  // held each tick in the mode
            BrainBuilder::ref(ctrl, static_cast<std::uint32_t>(mi), r + 0x14u);  // set on entry, until the motion plays
            BrainBuilder::ref(mot[static_cast<std::size_t>(mi)], 0, r + 0x18u);
        }
        if (!funcRun(md.get("every_tick"), r + 0x08u, "modes." + name + ".every_tick") ||
            !funcRun(md.get("on_enter"), r + 0x10u, "modes." + name + ".on_enter") ||
            !funcRun(md.get("on_exit"), r + 0x1Cu, "modes." + name + ".on_exit"))
            return false;
        const BNode* go = md.get("go");
        if (go == nullptr)
            continue;
        BrainBuilder::ref(ori, nextOri, r + 0x04u);
        int k = 0;
        for (const BNode* g : go->list()) {
            ++k;
            const std::string where = "modes." + name + ".go[" + std::to_string(k) + "]";
            const std::uint32_t o = ori.data + nextOri * 12u;
            const BNode* to = g->get("to");
            const int target = to != nullptr && to->kind == BNode::Str ? modeIndex(to->str) : -1;
            if (target < 0)
                return err = where + ": to names no mode", false;
            BrainBuilder::ref(mode, static_cast<std::uint32_t>(target), o + 4u);
            float after = 0;
            if (!brainNum(g->get("after"), after))
                return err = where + ": after is seconds", false;
            wrf(o + 8u, after);
            const bool any = runLen(g->get("any")) > 0;
            const BNode* l = any ? g->get("any") : g->get("when");
            if (runLen(l) > 0) {
                BrainBuilder::ref(cond, nextCond, o + 0u);
                for (const BNode* e : l->list()) {
                    const std::string e2 = brainRow(*tb, *e, true, cond.data + nextCond * 80u, any ? 2 : 1, mot);
                    if (!e2.empty())
                        return err = where + ": " + e2, false;
                    ++nextCond;
                }
                ++nextCond;
            }
            ++nextOri;
        }
        BrainBuilder::ref(fin, 0, ori.data + nextOri * 12u);
        ++nextOri;
    }
    if (!brainPaths(*tb, root, *modes, mod, err))
        return false;
    if (const BNode* h = root.get("arena")) {
        tb->home = brainNum(h->get("x"), tb->hx) && brainNum(h->get("z"), tb->hz) && brainNum(h->get("r"), tb->hr) &&
                   tb->hr > 0.0f;
        if (!tb->home)
            return err = "arena is { x =, z =, r = }", false;
    }
    if (!b.err.empty())
        return err = b.err, false;
    tb->nOrient = static_cast<int>(nOri);
    tb->nCond = static_cast<int>(nCond);
    tb->nFunc = static_cast<int>(nFunc);
    std::fprintf(stderr,
                 "[brain] %d: %u modes, %zu motions, %zu transitions, %zu condition rows, %zu function rows, %u "
                 "gaze statuses, %u bytes at 0x%08x\n",
                 s.handle, nModes, tb->motions.size(), nOri, nCond, nFunc, nLooks, b.used(), mgr.slot);
    out = tb;
    return true;
}

inline bool gazeForBrain(Slot& s, TableBrain& tb, std::string& err);  // mod_colossus_gaze_backend.h

// `call` is the calling mod, a newline, then the table in the wire form (nothing: stop the brain).
inline bool tableBrainSet(Slot& s, const std::string& call, std::string& err, int& modes) {
    const std::size_t nl = call.find('\n');
    const std::string mod = nl == std::string::npos ? std::string() : call.substr(0, nl);
    const std::string text = nl == std::string::npos ? call : call.substr(nl + 1);
    if (text.empty()) {
        s.brain.reset();
        modes = 0;
        return true;
    }
    BNode root;
    std::size_t i = 0;
    if (!bparse(text, i, root, err, 0))
        return false;
    std::shared_ptr<TableBrain> tb;
    if (!buildTableBrain(s, root, mod, tb, err))
        return false;
    if (tb->lookModes && !gazeForBrain(s, *tb, err))
        return false;
    s.brain = tb;
    modes = static_cast<int>(tb->modeNames.size());
    return true;
}

inline bool tableBrainInited(const Slot& s) {
    return s.brain && s.brain->inited;
}

// On the colossus's fiber, once: initScriptDataSystem over the built records. It yields one tick.
inline void tableBrainInit(Slot& s, void* ctx) {
    std::shared_ptr<TableBrain> tb = s.brain;
    tb->inited = true;
    ::gamecore::initScriptDataSystem(ctx, tb->paramRef);
    eyeAfterBrainInit(s);
    std::fprintf(stderr, "[brain] %d: initScriptDataSystem done, frame %.4f s a tick\n", s.handle,
                 gcGlobal()->animeDelta);
}

inline const char* tableBrainModeName(const TableBrain& tb, std::uint32_t rec) {
    for (std::size_t i = 0; i < tb.modeRecs.size(); ++i)
        if (tb.modeRecs[i] == rec)
            return tb.modeNames[i].c_str();
    return rec == 0 ? "(none)" : "(not this brain's)";
}

inline void tableBrainStart(Slot& s, TableBrain& tb, int k) {
    const BrainMotion& m = tb.motions[static_cast<std::size_t>(k)];
    // A mode whose cycle is the one already playing (shake and calm both stand) keeps its frame, as colossus.motion
    // does: a restart snaps the pose to frame 0 in one tick, under a gripping player.
    const bool same = m.loop && s.motLoop && m.rec == s.motRec && s.thenRec == 0;
    s.motBlend = m.blend;
    s.thenBlend = m.blend;
    s.outBlend = m.blend;
    s.motRec = m.rec;
    s.motLoop = m.loop;
    s.motRate = m.rate;
    if (!same)
        s.motFrame = 0;
    s.motStarted = false;
    s.thenRec = m.loop ? 0u : m.thenRec;
    s.thenRate = m.rate;
    if (m.loop) {
        s.loopRec = m.rec;
        s.loopRate = m.rate;
    }
    tb.active = k;
    if (!m.at.empty())
        eyeOnAttack(s);
    tb.hits.assign(m.at.size(), false);
    tb.addTick = 0;
    tb.lastFrame = -1.0f;
}

// The position a point or node look hands the gaze (kind 3: the game keeps whatever position it was given).
inline bool brainLookPos(const Slot& s, const TableBrain& tb, std::uint32_t modeRec, float out[4]) {
    for (std::size_t i = 0; i < tb.modeRecs.size(); ++i) {
        if (tb.modeRecs[i] != modeRec)
            continue;
        const BrainLook& lk = tb.looks[i];
        out[3] = 1.0f;
        if (lk.kind == BrainLook::Point) {
            std::memcpy(out, lk.p, sizeof lk.p);
            return true;
        }
        return lk.kind == BrainLook::Node && nodeWorld(s, lk.node, out);
    }
    return false;
}

// One tick, between CharaCtrlResetAllScriptCtrlStatus and the host's motion step: the game's script data step, then
// the motion the mode's control bit names.
inline void tableBrainTick(Slot& s, void* ctx, ::manager::CharacterClass* cc, ::manager::AnimationClass* an) {
    std::shared_ptr<TableBrain> tb = s.brain;
    ::gamecore::SCRDataCtrlWork* const w = ::gamecore::getSCRDataCtrlWork(ctx);
    // A point or node look: its position before the step's updateGazeCtrlWork reads it, and again for a mode the step
    // has just entered.
    float lookAt[4];
    if (tb->lookModes && brainLookPos(s, *tb, w->nowMode.addr, lookAt))
        ::gamecore::setPosGazeCtrlWork(&w->gazeCtrlWork, lookAt);
    const std::uint32_t modeBefore = w->nowMode.addr;
    ::gamecore::updateScriptDataSystem(static_cast<std::uint64_t>(addrOf(ctx)));
    ++tb->ticks;
    if (tb->lookModes && w->nowMode.addr != modeBefore && brainLookPos(s, *tb, w->nowMode.addr, lookAt)) {
        ::gamecore::setPosGazeCtrlWork(&w->gazeCtrlWork, lookAt);
        ::gamecore::updateGazeIKWork(cc, lookAt);
    }
    std::uint64_t bits = 0;
    std::memcpy(&bits, &cc->controlDef.scriptCtrlStatus, 8);
    const bool changed = w->modeChanged != 0;
    if (w->nowMode.addr != tb->lastMode) {
        ++tb->modeChanges;
        std::fprintf(stderr, "[brain] %d: tick %d mode %s -> %s, life %.2f%s\n", s.handle, tb->ticks,
                     tableBrainModeName(*tb, tb->lastMode), tableBrainModeName(*tb, w->nowMode.addr),
                     s.work != 0 ? rdf(s.work + 0x44u) : -1.0f,
                     !tb->lookModes              ? ""
                     : w->gazeCtrlWork.exec == 0 ? ", gaze off"
                     : w->gazeCtrlWork.obj != 0  ? ", gaze on the player"
                                                 : ", gaze on a point");
        tb->lastMode = w->nowMode.addr;
    }
    for (std::size_t k = 0; k < tb->motions.size(); ++k) {
        const std::uint64_t bit = std::uint64_t{1} << tb->motions[k].bit;
        if ((bits & bit) != 0 && ((tb->lastBits & bit) == 0 || changed)) {
            tableBrainStart(s, *tb, static_cast<int>(k));
            std::fprintf(stderr, "[brain] %d: tick %d motion %s (%s)\n", s.handle, tb->ticks,
                         tb->motions[k].key.c_str(), tb->motions[k].anim.c_str());
            break;
        }
    }
    tb->lastBits = bits;
    if (tb->active < 0 || (bits & (std::uint64_t{1} << tb->motions[static_cast<std::size_t>(tb->active)].bit)) == 0)
        return;
    const BrainMotion& m = tb->motions[static_cast<std::size_t>(tb->active)];

    // Movement: a mode with a path walks it (mod_colossus_path_backend.h); else turn toward the player at up to `face`
    // degrees a second, walk ahead at `speed` world units a second. A walk starts from where the host left the root
    // (pathBase), so `speed` is the whole walk; read back from the root, the walk motion's own offset is added again
    // each tick. A turn on the spot (`face` alone) keeps the motion's travel.
    float pos[3];
    if (brainPathStep(s, *tb, w->nowMode.addr, m, pos)) {
        if (!tb->home ||
            (pos[0] - tb->hx) * (pos[0] - tb->hx) + (pos[2] - tb->hz) * (pos[2] - tb->hz) < tb->hr * tb->hr)
            writeRoot(s, pos);
        else if (posOf(s.obj, pos))
            writeRoot(s, pos);  // the yaw only: the step would leave the arena
        s.hold[0] = pos[0];
        s.hold[1] = pos[2];
        s.holdOn = true;
    } else if ((m.face > 0.0f || m.speed > 0.0f) && (m.speed > 0.0f ? pathBase(s, pos) : posOf(s.obj, pos))) {
        const float tick = 1.0f / 60.0f;
        float pw[3], pl[3];
        if (m.face > 0.0f && posOf(playerObj(), pw)) {
            worldToLocal(s, pw, pl);
            const float want = std::atan2(pl[0], pl[2]);
            // The turn rate eases toward the facing error, full rate in 0.5 s: a turn that started and stopped at full
            // rate in one tick swung a gripped surface at once.
            const float step = deg2rad(m.face) * tick;
            const float wantRate = std::fmax(-step, std::fmin(step, want * 4.0f * tick));
            const float dr = step * 2.0f * tick;
            tb->turnRate += std::fmax(-dr, std::fmin(dr, wantRate - tb->turnRate));
            s.yaw = wrapPi(s.yaw + tb->turnRate);
            s.yawSet = true;
        } else {
            tb->turnRate = 0.0f;
        }
        if (m.speed > 0.0f) {
            const float nx = pos[0] + std::sin(s.yaw) * m.speed * tick;
            const float nz = pos[2] + std::cos(s.yaw) * m.speed * tick;
            if (!tb->home || (nx - tb->hx) * (nx - tb->hx) + (nz - tb->hz) * (nz - tb->hz) < tb->hr * tb->hr) {
                pos[0] = nx;
                pos[2] = nz;
            }
        }
        writeRoot(s, pos);
        s.hold[0] = pos[0];
        s.hold[1] = pos[2];
        s.holdOn = true;
    }
    // A one-shot keeps its own root travel (an attack's lunge), which carried a twin out of its arena a swing at a
    // time, off the spawn's ground grid: the root goes back onto the circle's edge.
    if (tb->home && posOf(s.obj, pos)) {
        // Outward travel tapers over the circle's outer band, so a lunge slows to the edge instead of stopping there
        // in one tick.
        const float band = 0.15f * tb->hr;
        const float px = s.hold[0] - tb->hx, pz = s.hold[1] - tb->hz, pd = std::sqrt(px * px + pz * pz);
        if (s.holdOn && !s.motLoop && pd > tb->hr - band && pd > 0.0f) {
            const float ux = px / pd, uz = pz / pd;
            const float out = (pos[0] - s.hold[0]) * ux + (pos[2] - s.hold[1]) * uz;
            if (out > 0.0f) {
                const float k = std::fmax(0.0f, (tb->hr - pd) / band) - 1.0f;
                pos[0] += ux * out * k;
                pos[2] += uz * out * k;
                writeRoot(s, pos);
            }
        }
        const float dx = pos[0] - tb->hx, dz = pos[2] - tb->hz, d2 = dx * dx + dz * dz;
        if (d2 > tb->hr * tb->hr) {
            const float k = tb->hr / std::sqrt(d2);
            pos[0] = tb->hx + dx * k;
            pos[2] = tb->hz + dz * k;
            writeRoot(s, pos);
            s.hold[0] = pos[0];
            s.hold[1] = pos[2];
            s.holdOn = true;
        }
    }
    if (m.addRec != 0 && m.addEvery > 0 && tb->addTick++ % m.addEvery == 0)
        ::manager::RequestCharacterClassAdditionMotionChange(reinterpret_cast<std::uint8_t*>(cc),
                                                             static_cast<std::int32_t>(m.addRec));
    // Blows: at each listed fraction of the motion, a blow at the listed node nearest the player.
    if (!m.at.empty() && an != nullptr && an->curAnimation.addr == m.rec) {
        const float frames =
            static_cast<float>(::manager::GetMotionResourceFrames(static_cast<std::int32_t>(m.rec) + 0x50));
        const float frame = an->animationFrame;
        if (frame < tb->lastFrame)
            tb->hits.assign(m.at.size(), false);
        tb->lastFrame = frame;
        float pw[3];
        for (std::size_t k = 0; k < m.at.size() && frames > 0.0f && posOf(playerObj(), pw); ++k) {
            if (tb->hits[k] || frame < m.at[k] * frames)
                continue;
            tb->hits[k] = true;
            int best = -1;
            float bestD = 0, at[3] = {0, 0, 0};
            for (int node : m.nodes) {
                float nw[3];
                if (!nodeWorld(s, node, nw))
                    continue;
                const float d = (nw[0] - pw[0]) * (nw[0] - pw[0]) + (nw[1] - pw[1]) * (nw[1] - pw[1]) +
                                (nw[2] - pw[2]) * (nw[2] - pw[2]);
                if (best < 0 || d < bestD) {
                    best = node;
                    bestD = d;
                    std::memcpy(at, nw, sizeof at);
                }
            }
            if (best < 0)
                continue;
            const float hp0 = ::gamecore::getPlayerHp();
            const float dist = sendBlow(at, m.radius * s.scale, m.damage, 1, 1.0f, 30.0f, 33);
            // The sheet Cenobia's charge breaks the ruins with (CERBERUS_BREAKS_STRUCTURE: table type 21, no damage,
            // reaction 32), from every listed node: what stands in the reach of the limb breaks.
            if (m.breaks)
                for (int node : m.nodes) {
                    float nw[3];
                    if (nodeWorld(s, node, nw))
                        sendBlow(nw, m.radius * s.scale, 0.0f, 21, 1.0f, 0.0f, 32);
                }
            std::fprintf(stderr, "[brain] %d: tick %d blow (%s at %.2f) at node %d, player %.1f from it, hp %.1f\n",
                         s.handle, tb->ticks, m.key.c_str(), m.at[k], best, dist, hp0);
        }
    }
}

inline void tableBrainState(const Slot& s, ColossusCall& c) {
    if (!s.brain) {
        c.outStr = "";
        return;
    }
    const TableBrain& tb = *s.brain;
    const ::gamecore::SCRDataCtrlWork* const w =
        tb.inited ? ::gamecore::getSCRDataCtrlWork(ps2ptr<void>(s.obj)) : nullptr;
    c.outStr = w != nullptr ? tableBrainModeName(tb, w->nowMode.addr) : "";
    c.out.push_back(w != nullptr ? w->modeTime : 0.0f);
    c.out.push_back(tb.ticks);
    c.out.push_back(tb.modeChanges);
}

}  // namespace mod_colossus
}  // namespace gamecore
