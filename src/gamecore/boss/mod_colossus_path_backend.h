#pragma once
// Mods: a colossus walks a path of points while it is not after the player.
// The game's colossi walk their area's line graph through the user path work and a leg control work; a mod colossus
// has neither (its ctrlType is -1, the host moves the body), so the host steers it: a turn toward the next point at the
// path's turn rate, eased as a brain's `face` is, and a walk ahead at the path's speed. A table brain's mode names a
// path (mod_colossus_brain_backend.h); colossus.follow_path runs one under a Lua brain.
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_lua_backend.h"

namespace gamecore {
namespace mod_colossus {

struct PathRun {
    std::string name;
    std::vector<std::array<float, 2>> pts;              // x, z
    int loop = 0;                                       // 0 round, 1 back and forth, 2 once
    float speed = -1.0f, turn = -1.0f, arrive = -1.0f;  // below 0: from the motion (a brain) or the default
    bool resumeNearest = false;
    int start = -1;  // the first point (from 0); -1 the nearest
    // progress
    int target = -1, first = -1, dir = 1, reached = 0, laps = 0, lastTick = -100;
    bool done = false;
    float turnRate = 0.0f;
};

constexpr float kPathSpeed = 5.0f, kPathTurn = 30.0f, kPathArrive = 5.0f;

inline const char* pathLoopName(int loop) {
    return loop == 1 ? "pingpong" : loop == 2 ? "once" : "loop";
}

inline bool pathLoopOf(const BNode* n, int& loop, std::string& err) {
    if (n == nullptr || n->kind == BNode::Nil)
        return true;
    if (n->kind == BNode::Bool) {
        loop = n->flag ? 0 : 2;
        return true;
    }
    if (n->kind == BNode::Str && (n->str == "loop" || n->str == "pingpong" || n->str == "once")) {
        loop = n->str == "pingpong" ? 1 : n->str == "once" ? 2 : 0;
        return true;
    }
    err = "loop is true (round), false (once) or \"pingpong\" (back and forth)";
    return false;
}

// The options a path table and follow_path's opts share: loop, speed, turn, arrive, resume, start.
inline bool pathOptions(const BNode& n, PathRun& r, std::string& err) {
    if (!pathLoopOf(n.get("loop"), r.loop, err))
        return false;
    auto num = [&](const char* k, float& v) {
        const BNode* x = n.get(k);
        if (x == nullptr || x->kind == BNode::Nil)
            return true;
        if (x->kind != BNode::Num || !(x->num > 0.0)) {
            err = std::string(k) + " is a number above 0";
            return false;
        }
        v = static_cast<float>(x->num);
        return true;
    };
    if (!num("speed", r.speed) || !num("turn", r.turn) || !num("arrive", r.arrive))
        return false;
    if (const BNode* x = n.get("resume")) {
        if (x->kind != BNode::Str || (x->str != "next" && x->str != "nearest"))
            return err = "resume is \"next\" or \"nearest\"", false;
        r.resumeNearest = x->str == "nearest";
    }
    if (const BNode* x = n.get("start")) {
        if (x->kind != BNode::Num || x->num < 1.0 || static_cast<double>(static_cast<int>(x->num)) != x->num)
            return err = "start is a point number from 1", false;
        r.start = static_cast<int>(x->num) - 1;
    }
    return true;
}

// A path table: { points = { {x, z} or {x, y, z} or {x =, z =}, ... }, loop, speed, turn, arrive, resume, start }, or
// the list of points alone.
inline bool pathFromNode(const BNode& n, PathRun& r, std::string& err) {
    if (n.kind != BNode::Tab)
        return err = "a path is a table of points", false;
    const BNode* pts = n.get("points");
    if (pts == nullptr)
        pts = &n;
    if (pts->kind != BNode::Tab)
        return err = "points is a list of points", false;
    r.pts.clear();
    int k = 0;
    for (const BNode* p : pts->list()) {
        ++k;
        const std::vector<const BNode*> v = p->list();
        float x = 0, z = 0;
        bool ok = p->kind == BNode::Tab;
        if (ok && (v.size() == 2 || v.size() == 3)) {
            ok = v.front()->kind == BNode::Num && v.back()->kind == BNode::Num;
            x = static_cast<float>(v.front()->num);
            z = static_cast<float>(v.back()->num);
        } else if (ok) {
            const BNode* px = p->get("x");
            const BNode* pz = p->get("z");
            ok = px != nullptr && pz != nullptr && px->kind == BNode::Num && pz->kind == BNode::Num;
            if (ok) {
                x = static_cast<float>(px->num);
                z = static_cast<float>(pz->num);
            }
        }
        if (!ok)
            return err = "point " + std::to_string(k) + " is {x, z}, {x, y, z} or {x =, z =}", false;
        r.pts.push_back({x, z});
    }
    if (r.pts.size() < 2)
        return err = "a path needs at least 2 points", false;
    if (!pathOptions(n, r, err))
        return false;
    if (r.start >= static_cast<int>(r.pts.size()))
        return err = "start is past the last point", false;
    return true;
}

// A path the workbench saved in the mod's data/placement.json: paths.<name>.points (each {x, y, z}) and its loop.
inline bool pathFromPlacement(const std::string& mod, const std::string& name, PathRun& r, std::string& err) {
    std::map<std::string, ::kernel::platform::ModJsonLeaf> f;
    std::string e2;
    if (mod.empty() || !::kernel::platform::modsReadDataJson(mod, "placement.json", f, e2))
        return err = "no path named '" + name + "' (not in the brain's paths, and the mod's data/placement.json " +
                     (mod.empty() ? "is not known here" : "could not be read: " + e2) + ")",
               false;
    const std::string b = "paths." + name + ".";
    auto num = [&](const std::string& k, float& v) {
        auto it = f.find(k);
        if (it == f.end() || it->second.isStr)
            return false;
        v = static_cast<float>(it->second.num);
        return true;
    };
    r.pts.clear();
    for (int i = 1;; ++i) {
        const std::string p = b + "points." + std::to_string(i) + ".";
        float x = 0, z = 0;
        if (!num(p + "1", x) || !num(p + "3", z))
            break;
        r.pts.push_back({x, z});
    }
    if (r.pts.size() < 2)
        return err = "data/placement.json has no path named '" + name + "' with at least 2 points", false;
    auto lp = f.find(b + "loop");
    if (lp != f.end())
        r.loop = lp->second.isStr        ? (lp->second.text == "pingpong" ? 1
                                            : lp->second.text == "once"   ? 2
                                                                          : 0)
                 : lp->second.num != 0.0 ? 0
                                         : 2;
    float v = 0;
    if (num(b + "speed", v) && v > 0.0f)
        r.speed = v;
    if (num(b + "turn", v) && v > 0.0f)
        r.turn = v;
    if (num(b + "arrive", v) && v > 0.0f)
        r.arrive = v;
    return true;
}

inline int pathNearest(const PathRun& r, const float pos[3]) {
    int best = 0;
    float bestD = 0;
    for (std::size_t i = 0; i < r.pts.size(); ++i) {
        const float dx = r.pts[i][0] - pos[0], dz = r.pts[i][1] - pos[2], d = dx * dx + dz * dz;
        if (i == 0 || d < bestD) {
            best = static_cast<int>(i);
            bestD = d;
        }
    }
    return best;
}

// The point after `target` in the path's order; false at the end of a once path.
inline bool pathAdvance(PathRun& r) {
    const int n = static_cast<int>(r.pts.size());
    if (r.loop == 0) {
        r.target = (r.target + 1) % n;
        return true;
    }
    if (r.loop == 1) {
        if (r.target + r.dir < 0 || r.target + r.dir >= n)
            r.dir = -r.dir;
        r.target += r.dir;
        return true;
    }
    if (r.target + 1 >= n) {
        r.done = true;
        return false;
    }
    ++r.target;
    return true;
}

// Where a path step starts: the place the host left the root last tick. The walk's own root travel, which the game
// adds between ticks, is dropped (measured: a straight run at speed 5.5 covered 12 a second, and a slowed turn still
// orbited its point): the path's speed is the whole of the walk.
inline bool pathBase(const Slot& s, float pos[3]) {
    if (!posOf(s.obj, pos))
        return false;
    if (s.holdOn) {
        pos[0] = s.hold[0];
        pos[2] = s.hold[1];
    }
    return true;
}

// One tick of walking the path from `pos` (moved in place). `tick` is the brain's tick count, which tells a resume
// (a tick missed) from a step. speed and turn are the path's own when set, else the given ones. Returns true when
// pos moved; the caller writes the root. The turn eases as a brain's `face` does: full rate in 0.5 s.
inline bool pathSteer(Slot& s, PathRun& r, int tick, float speed, float turnDeg, float pos[3]) {
    const float dt = 1.0f / 60.0f;
    if (r.pts.empty() || r.done)
        return false;
    const bool resumed = r.lastTick != tick - 1;
    r.lastTick = tick;
    if (r.target < 0 || (resumed && r.resumeNearest)) {
        r.target = r.target < 0 && r.start >= 0 ? r.start : pathNearest(r, pos);
        r.dir = 1;
        if (r.first < 0)
            r.first = r.target;
        std::fprintf(
            stderr, "[path] %d: '%s' (%zu points, %s) %s point %d at (%.1f, %.1f), from (%.1f, %.1f)\n", s.handle,
            r.name.c_str(), r.pts.size(), pathLoopName(r.loop), r.reached == 0 ? "joins at" : "back to", r.target + 1,
            r.pts[static_cast<std::size_t>(r.target)][0], r.pts[static_cast<std::size_t>(r.target)][1], pos[0], pos[2]);
    } else if (resumed) {
        std::fprintf(stderr, "[path] %d: '%s' resumes toward point %d at (%.1f, %.1f), from (%.1f, %.1f)\n", s.handle,
                     r.name.c_str(), r.target + 1, r.pts[static_cast<std::size_t>(r.target)][0],
                     r.pts[static_cast<std::size_t>(r.target)][1], pos[0], pos[2]);
    }
    if (resumed)
        r.turnRate = 0.0f;
    const float sp = r.speed > 0.0f ? r.speed : speed > 0.0f ? speed : kPathSpeed;
    const float tr = r.turn > 0.0f ? r.turn : turnDeg > 0.0f ? turnDeg : kPathTurn;
    // A point counts as reached about where the turn to the next must begin (three quarters of the turning radius),
    // so a corner is cut as a walker cuts it instead of overshot and circled back to.
    const float arrive = r.arrive > 0.0f ? r.arrive : std::fmax(kPathArrive, 0.75f * sp / deg2rad(tr));
    const std::array<float, 2>* at = &r.pts[static_cast<std::size_t>(r.target)];
    float dx = (*at)[0] - pos[0], dz = (*at)[1] - pos[2];
    if (dx * dx + dz * dz < arrive * arrive) {
        ++r.reached;
        const int from = r.target;
        if (from == r.first && r.reached > 1)
            ++r.laps;  // back at the point it joined at
        const bool more = pathAdvance(r);
        std::fprintf(stderr, "[path] %d: tick %d reached point %d at (%.1f, %.1f), yaw %.1f, %s\n", s.handle, tick,
                     from + 1, pos[0], pos[2], rad2deg(s.yaw),
                     more ? ("next " + std::to_string(r.target + 1) +
                             (r.laps > 0 ? ", lap " + std::to_string(r.laps) : std::string()))
                                .c_str()
                          : "the end of the path");
        if (!more)
            return false;
        at = &r.pts[static_cast<std::size_t>(r.target)];
        dx = (*at)[0] - pos[0];
        dz = (*at)[1] - pos[2];
    }
    const float err = wrapPi(std::atan2(dx, dz) - s.yaw);
    const float step = deg2rad(tr) * dt;
    const float wantRate = std::fmax(-step, std::fmin(step, err * 4.0f * dt));
    const float dr = step * 2.0f * dt;
    r.turnRate += std::fmax(-dr, std::fmin(dr, wantRate - r.turnRate));
    s.yaw = wrapPi(s.yaw + r.turnRate);
    s.yawSet = true;
    // Slower while the point is off to the side, so a sharp corner is turned near the point instead of circled.
    const float ahead = std::fmax(0.2f, std::cos(std::fmin(1.5707963f, std::fabs(err))));
    pos[0] += std::sin(s.yaw) * sp * ahead * dt;
    pos[2] += std::cos(s.yaw) * sp * ahead * dt;
    return true;
}

// colossus.follow_path under a Lua brain: one tick on the colossus's fiber.
inline void pathLuaTick(Slot& s) {
    float pos[3];
    if (!s.path || !pathBase(s, pos) || !pathSteer(s, *s.path, s.brainTicks, -1.0f, -1.0f, pos))
        return;
    writeRoot(s, pos);
    s.hold[0] = pos[0];
    s.hold[1] = pos[2];
    s.holdOn = true;
}

// A brain's path value: a name (the brain's own `paths`, else the mod's placement) or a table.
inline bool brainPathOf(const BNode& v, const BNode* paths, const std::string& mod, const std::string& where,
                        std::map<std::string, std::shared_ptr<PathRun>>& made, std::shared_ptr<PathRun>& out,
                        std::string& err) {
    std::string name = where;
    const BNode* def = &v;
    if (v.kind == BNode::Str) {
        name = v.str;
        auto it = made.find(name);
        if (it != made.end()) {
            out = it->second;
            return true;
        }
        def = paths != nullptr ? paths->get(name.c_str()) : nullptr;
    }
    auto r = std::make_shared<PathRun>();
    r->name = name;
    std::string e2;
    if (def != nullptr ? !pathFromNode(*def, *r, e2) : !pathFromPlacement(mod, name, *r, e2))
        return err = where + ": " + e2, false;
    made[name] = r;
    out = r;
    return true;
}

// The brain's paths: each mode's `path` (a name in `paths`, else in the mod's data/placement.json, or a table), and
// every entry of `paths` checked even when no mode names it. Modes naming one path share its progress.
inline bool brainPaths(TableBrain& tb, const BNode& root, const BNode& modes, const std::string& mod,
                       std::string& err) {
    const BNode* paths = root.get("paths");
    if (paths != nullptr && paths->kind != BNode::Tab)
        return err = "paths is a table of named paths", false;
    std::map<std::string, std::shared_ptr<PathRun>> made;
    std::shared_ptr<PathRun> r;
    if (paths != nullptr)
        for (const auto& kv : paths->fields) {
            BNode name;
            name.kind = BNode::Str;
            name.str = kv.first;
            if (!brainPathOf(name, paths, mod, "paths." + kv.first, made, r, err))
                return false;
        }
    tb.modePaths.clear();
    for (const std::string& m : tb.modeNames) {
        r.reset();
        if (const BNode* v = modes.fields.at(m).get("path"))
            if (!brainPathOf(*v, paths, mod, "modes." + m + ".path", made, r, err))
                return false;
        tb.modePaths.push_back(r);
    }
    return true;
}

// A table brain's tick in a mode with a path: the step from the root's place into pos. The motion's speed and face
// are the path's speed and turn rate unless the path sets its own.
inline bool brainPathStep(Slot& s, TableBrain& tb, std::uint32_t modeRec, const BrainMotion& m, float pos[3]) {
    for (std::size_t i = 0; i < tb.modeRecs.size() && i < tb.modePaths.size(); ++i)
        if (tb.modeRecs[i] == modeRec)
            return tb.modePaths[i] && pathBase(s, pos) &&
                   pathSteer(s, *tb.modePaths[i], tb.ticks, m.speed, m.face, pos);
    return false;
}

// follow_path(h, path, opts): c.str is the calling mod, a newline, then the path (a name or a table) and the opts
// table in the brain's wire form, as {1 = path, 2 = opts}.
inline bool pathFollowOp(Slot& s, ColossusCall& c) {
    const std::size_t nl = c.str.find('\n');
    const std::string mod = nl == std::string::npos ? std::string() : c.str.substr(0, nl);
    BNode root;
    std::size_t i = 0;
    std::string err;
    if (nl == std::string::npos || !bparse(c.str.substr(nl + 1), i, root, err, 0) || root.kind != BNode::Tab)
        return c.err = err.empty() ? "bad call" : err, false;
    const BNode* path = root.items.count(1) != 0 ? &root.items.at(1) : nullptr;
    if (path == nullptr)
        return c.err = "a path (a table of points, or a name in data/placement.json) is required", false;
    std::map<std::string, std::shared_ptr<PathRun>> made;
    std::shared_ptr<PathRun> r;
    if (!brainPathOf(*path, nullptr, mod, "path", made, r, err))
        return c.err = err, false;
    if (root.items.count(2) != 0) {
        const BNode& o = root.items.at(2);
        if (o.kind != BNode::Tab || !pathOptions(o, *r, err))
            return c.err = "opts: " + (err.empty() ? std::string("a table") : err), false;
        if (r->start >= static_cast<int>(r->pts.size()))
            return c.err = "opts: start is past the last point", false;
    }
    s.path = r;
    c.out.push_back(static_cast<double>(r->pts.size()));
    return true;
}

inline void pathState(const Slot& s, ColossusCall& c) {
    if (!s.path) {
        c.outStr = "";
        return;
    }
    const PathRun& r = *s.path;
    c.outStr = r.name;
    c.out.push_back(r.target + 1);
    c.out.push_back(r.reached);
    c.out.push_back(r.laps);
    c.out.push_back(r.done ? 1 : 0);
}

}  // namespace mod_colossus
}  // namespace gamecore
