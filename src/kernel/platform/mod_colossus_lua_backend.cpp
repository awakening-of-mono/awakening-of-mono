// The Lua `colossus` table. Built with /EHs like
// mod_lua_backend.cpp. Every C function here parses its arguments into plain buffers first and raises only after
// the C++ objects of a call are gone (runPod), so a Lua error never leaves through a frame holding one.
#include "mod_colossus_lua_backend.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mod_lua_include_backend.h"

#include "../io/nico_overlay_backend.h"
#include "mod_deprecated_backend.h"
#include "mod_hook_lua_backend.h"
#include "mod_interface_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

ColossusDispatch g_dispatch = nullptr;

constexpr int kMaxNum = 64;
constexpr int kMaxOut = 1024;

struct Pod {
    char op[24] = {};
    int handle = 0;
    int nnum = 0;
    double num[kMaxNum] = {};
    char str[1024] = {};
    int nout = 0;
    double out[kMaxOut] = {};
    char outStr[2048] = {};
    char err[256] = {};
    char label[32] = {};  // "world.sword_target" and the like; empty: "colossus.<op>"
};

// The only place a ColossusCall lives; never raises.
bool runPod(Pod& p) {
    if (g_dispatch == nullptr) {
        std::snprintf(p.err, sizeof p.err, "colossus.%s: this exe has no colossus support", p.op);
        return false;
    }
    ColossusCall c;
    c.op = p.op;
    c.handle = p.handle;
    c.num.assign(p.num, p.num + p.nnum);
    c.str = p.str;
    const bool ok = g_dispatch(c);
    p.nout = static_cast<int>(c.out.size() < static_cast<std::size_t>(kMaxOut) ? c.out.size() : kMaxOut);
    for (int i = 0; i < p.nout; ++i)
        p.out[i] = c.out[static_cast<std::size_t>(i)];
    std::snprintf(p.outStr, sizeof p.outStr, "%s", c.outStr.c_str());
    if (!ok && p.label[0] != 0)
        std::snprintf(p.err, sizeof p.err, "%s: %s", p.label, c.err.empty() ? "failed" : c.err.c_str());
    else if (!ok)
        std::snprintf(p.err, sizeof p.err, "colossus.%s: %s", p.op, c.err.empty() ? "failed" : c.err.c_str());
    return ok;
}

// The handle each mod state spawned, so events and unloads find their owner.
std::map<int, lua_State*>& owners() {
    static std::map<int, lua_State*> m;
    return m;
}
std::vector<lua_State*>& states() {
    static std::vector<lua_State*> v;
    return v;
}

void begin(lua_State* L, Pod& p, const char* op, bool needsGame) {
    std::snprintf(p.op, sizeof p.op, "%s", op);
    if (needsGame && g_modGameContext <= 0)
        luaL_error(L, "colossus.%s: only from on_tick, an observer or a hook", op);
}
void addNum(Pod& p, double v) {
    if (p.nnum < kMaxNum)
        p.num[p.nnum++] = v;
}
int handleArg(lua_State* L, int idx) {
    return static_cast<int>(luaL_checkinteger(L, idx));
}
double field(lua_State* L, int t, const char* name, double def, bool required = false) {
    lua_getfield(L, t, name);
    double v = def;
    if (lua_isnil(L, -1)) {
        if (required)
            luaL_error(L, "colossus.spawn: field '%s' is required", name);
    } else {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "colossus.spawn: field '%s' must be a number", name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}
int fail(lua_State* L, const Pod& p) {
    return luaL_error(L, "%s", p.err);
}
// Runs the call; raises on failure, else pushes the first `n` results (or all with n < 0) and returns their count.
int callAndPush(lua_State* L, Pod& p, int n) {
    if (!runPod(p))
        return fail(L, p);
    const int k = n < 0 || n > p.nout ? p.nout : n;
    for (int i = 0; i < k; ++i)
        lua_pushnumber(L, p.out[i]);
    return k;
}

// The GameObject entries of a packed group blob (u32 n; n x {type, hash, size, payload size}; n x {u32 name length,
// u32 def size, name, def}), by name.
std::vector<std::string> groupGameObjects(const std::vector<std::uint8_t>& b) {
    std::vector<std::string> out;
    auto u32 = [&](std::size_t at) {
        std::uint32_t v = 0;
        if (at + 4 <= b.size())
            std::memcpy(&v, b.data() + at, 4);
        return v;
    };
    const std::uint32_t n = u32(0);
    if (n == 0 || n > 0x10000 || 4 + 16ull * n > b.size())
        return out;
    std::size_t at = 4 + 16ull * n;
    for (std::uint32_t i = 0; i < n && at + 8 <= b.size(); ++i) {
        const std::uint32_t type = u32(4 + 16 * i), size = u32(4 + 16 * i + 8), nameLen = u32(at);
        if ((type & 0x3FFu) == 17u && nameLen > 1 && at + 8 + nameLen <= b.size())
            out.emplace_back(reinterpret_cast<const char*>(b.data() + at + 8), nameLen - 1);
        at += size;
    }
    return out;
}

// colossus.spawn{stage= | group=, object=, x=, z=, [y=], scale=1, yaw=0, sole=5.3, clearance=0.4, life=100, points=6,
// grid=60}; with a group, `object` may be left out when the group holds one GameObject.
int luaSpawn(lua_State* L) {
    Pod p;
    begin(L, p, "spawn", true);
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "object");
    const char* object = lua_tostring(L, -1);
    if (object == nullptr) {
        lua_getfield(L, 1, "group");
        const bool grouped = !lua_isnil(L, -1);
        lua_pop(L, 1);
        if (!grouped)
            return luaL_error(L, "colossus.spawn: field 'object' must be a name such as \"DORMIN_P\"");
    } else if (std::strlen(object) >= sizeof p.str - 1) {
        return luaL_error(L, "colossus.spawn: field 'object' must be a name such as \"DORMIN_P\"");
    } else {
        std::snprintf(p.str, sizeof p.str, "%s", object);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "group");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        addNum(p, field(L, 1, "stage", 0, true));
    } else {
        // An asset group of this mod ("name") or another ("mod/name"), from mod.json "groups"; its stage segment is
        // the one the overlay added at startup.
        const char* g = lua_tostring(L, -1);
        if (g == nullptr)
            return luaL_error(L, "colossus.spawn: field 'group' must be a name such as \"dormin\"");
        std::string mod = modKeyOf(L), name = g;
        if (const std::size_t slash = name.find('/'); slash != std::string::npos) {
            mod = name.substr(0, slash);
            name = name.substr(slash + 1);
        }
        lua_pop(L, 1);
        NicoOverlay::ModGroup mg;
        const int segment = nicoOverlay().modGroupSegment(mod, name, &mg);
        if (segment < 0)
            return luaL_error(L,
                              "colossus.spawn: no asset group '%s/%s' is loaded (mod.json \"groups\" lists them; they "
                              "load when the game starts)",
                              mod.c_str(), name.c_str());
        if (p.str[0] == '\0') {
            const std::vector<std::string> objs = mg.blob ? groupGameObjects(*mg.blob) : std::vector<std::string>{};
            if (objs.size() != 1 || objs[0].size() >= sizeof p.str - 1)
                return luaL_error(L, "colossus.spawn: asset group '%s/%s' holds %d GameObjects; name one with 'object'",
                                  mod.c_str(), name.c_str(), static_cast<int>(objs.size()));
            std::snprintf(p.str, sizeof p.str, "%s", objs[0].c_str());
        }
        std::fprintf(stderr, "[colossus] spawn %s from asset group %s/%s: stage segment %d, group %d, built from %s\n",
                     p.str, mod.c_str(), name.c_str(), segment, mg.group, mg.source.c_str());
        std::fflush(stderr);
        addNum(p, segment);
    }
    addNum(p, field(L, 1, "x", 0, true));
    addNum(p, field(L, 1, "z", 0, true));
    lua_getfield(L, 1, "y");
    const bool hasY = !lua_isnil(L, -1);
    lua_pop(L, 1);
    addNum(p, hasY ? 1 : 0);
    addNum(p, field(L, 1, "y", 0));
    addNum(p, field(L, 1, "scale", 1));
    addNum(p, field(L, 1, "yaw", 0));
    addNum(p, field(L, 1, "sole", 5.3));
    addNum(p, field(L, 1, "clearance", 0.4));
    addNum(p, field(L, 1, "life", 100));
    addNum(p, field(L, 1, "points", 6));
    addNum(p, field(L, 1, "grid", 60));
    lua_getfield(L, 1, "follow");
    addNum(p, lua_isnil(L, -1) || lua_toboolean(L, -1) ? 1 : 0);
    lua_pop(L, 1);
    lua_getfield(L, 1, "feet");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            return luaL_error(L, "colossus.spawn: field 'feet' must be a list of skeleton node numbers");
        const int n = static_cast<int>(lua_rawlen(L, -1));
        if (n > 8)
            return luaL_error(L, "colossus.spawn: at most 8 feet");
        addNum(p, n);
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, -1, i);
            if (!lua_isinteger(L, -1))
                return luaL_error(L, "colossus.spawn: field 'feet' must be a list of skeleton node numbers");
            addNum(p, static_cast<double>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
    } else {
        addNum(p, 0);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "texture_stages");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            return luaL_error(L, "colossus.spawn: field 'texture_stages' must be a list of stage numbers");
        const int n = static_cast<int>(lua_rawlen(L, -1));
        if (n > 8)
            return luaL_error(L, "colossus.spawn: at most 8 texture stages");
        addNum(p, n);
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, -1, i);
            if (!lua_isinteger(L, -1))
                return luaL_error(L, "colossus.spawn: field 'texture_stages' must be a list of stage numbers");
            addNum(p, static_cast<double>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    if (!runPod(p)) {
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    const int h = static_cast<int>(p.out[0]);
    // The mod's main thread: spawn may run inside a coroutine, whose state cannot take the events.
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
    owners()[h] = lua_tothread(L, -1);
    lua_pop(L, 1);
    lua_pushinteger(L, h);
    return 1;
}

int luaSimple(lua_State* L, const char* op, int nresults) {
    Pod p;
    begin(L, p, op, true);
    p.handle = handleArg(L, 1);
    return callAndPush(L, p, nresults);
}

int luaDespawn(lua_State* L) {
    Pod p;
    begin(L, p, "despawn", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

int luaState(lua_State* L) {
    Pod p;
    begin(L, p, "state", false);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    const char* bar = std::strchr(p.outStr, '|');
    if (bar == nullptr) {
        lua_pushstring(L, p.outStr);
        return 1;
    }
    lua_pushlstring(L, p.outStr, static_cast<std::size_t>(bar - p.outStr));
    lua_pushstring(L, bar + 1);
    return 2;
}

int luaPosition(lua_State* L) {
    return luaSimple(L, "position", 4);
}

// colossus.move(h, x, z [, yaw])
int luaMove(lua_State* L) {
    Pod p;
    begin(L, p, "move", true);
    p.handle = handleArg(L, 1);
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_checknumber(L, 3));
    addNum(p, lua_isnoneornil(L, 4) ? 0 : 1);
    addNum(p, luaL_optnumber(L, 4, 0));
    return callAndPush(L, p, 0);
}

// colossus.place(h, {x=, z=, [y=], [yaw=]}): the root there now; without y, height-fitted to the ground there
int luaPlace(lua_State* L) {
    Pod p;
    begin(L, p, "place", true);
    p.handle = handleArg(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    for (const char* k : {"x", "z"}) {
        lua_getfield(L, 2, k);
        if (!lua_isnumber(L, -1))
            return luaL_error(L, "colossus.place: field '%s' must be a number", k);
        addNum(p, lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    for (const char* k : {"y", "yaw"}) {
        lua_getfield(L, 2, k);
        const bool has = !lua_isnil(L, -1);
        if (has && !lua_isnumber(L, -1))
            return luaL_error(L, "colossus.place: field '%s' must be a number", k);
        addNum(p, has ? 1 : 0);
        addNum(p, has ? lua_tonumber(L, -1) : 0);
        lua_pop(L, 1);
    }
    return callAndPush(L, p, 0);
}

// colossus.focus() -> the handle the game's one-boss state follows (life bar, camera, boss row), or nil
int luaFocus(lua_State* L) {
    Pod p;
    begin(L, p, "focus", false);
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 1)
        return 0;
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    return 1;
}

// colossus.follow_ground(h, on [, clearance])
int luaFollow(lua_State* L) {
    Pod p;
    begin(L, p, "follow", true);
    p.handle = handleArg(L, 1);
    addNum(p, lua_toboolean(L, 2) ? 1 : 0);
    addNum(p, lua_isnoneornil(L, 3) ? -1 : luaL_checknumber(L, 3));
    return callAndPush(L, p, 0);
}

double optField(lua_State* L, int t, const char* name, double def) {
    if (!lua_istable(L, t))
        return def;
    lua_getfield(L, t, name);
    const double v = lua_isnil(L, -1) ? def : luaL_checknumber(L, -1);
    lua_pop(L, 1);
    return v;
}
bool optBool(lua_State* L, int t, const char* name, bool def) {
    if (!lua_istable(L, t))
        return def;
    lua_getfield(L, t, name);
    const bool v = lua_isnil(L, -1) ? def : lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}
void appendStr(Pod& p, const char* s) {
    const std::size_t at = std::strlen(p.str);
    std::snprintf(p.str + at, sizeof p.str - at, "%s", s);
}

// colossus.motion(h, name [, {rate, loop, blend}]): an option left out is the motion's group default (group.json
// "motion_options") or rate 0.225, loop true, blend 0. Sent as NaN / -1 when left out.
int luaMotion(lua_State* L) {
    Pod p;
    begin(L, p, "motion", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    const double unset = std::numeric_limits<double>::quiet_NaN();
    addNum(p, optField(L, 3, "rate", unset));
    bool hasLoop = false;
    if (lua_istable(L, 3)) {
        lua_getfield(L, 3, "loop");
        hasLoop = !lua_isnil(L, -1);
        lua_pop(L, 1);
    }
    addNum(p, hasLoop ? (optBool(L, 3, "loop", true) ? 1 : 0) : -1);
    addNum(p, optField(L, 3, "blend", unset));
    return callAndPush(L, p, 0);
}

// colossus.measure_motion(h, name [, {loop=true}])
int luaMeasureMotion(lua_State* L) {
    Pod p;
    begin(L, p, "measure", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    addNum(p, optBool(L, 3, "loop", true) ? 1 : 0);
    return callAndPush(L, p, 0);
}

// colossus.motion_info(h, name) -> {done, frames, root_forward, root_side, root_turn, foot_forward, foot_side,
// stance_ticks}: per motion frame, body-local units at scale 1, turn in degrees
int luaMotionInfo(lua_State* L) {
    Pod p;
    begin(L, p, "motion_info", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    if (!runPod(p))
        return fail(L, p);
    static const char* const kKeys[] = {"done",      "frames",       "root_forward", "root_side",
                                        "root_turn", "foot_forward", "foot_side",    "stance_ticks"};
    lua_createtable(L, 0, 8);
    for (int i = 0; i < 8 && i < p.nout; ++i) {
        if (i == 0)
            lua_pushboolean(L, p.out[0] != 0);
        else
            lua_pushnumber(L, p.out[i]);
        lua_setfield(L, -2, kKeys[i]);
    }
    return 1;
}

// colossus.node(h, i) -> x, y, z of a skeleton node (a collision group's node shares its number)
int luaNode(lua_State* L) {
    Pod p;
    begin(L, p, "node", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    return callAndPush(L, p, 3);
}

// colossus.on_pose(h, fn | nil): fn(h) between the motion's final pose and the world matrices, each geometry update.
int luaOnPose(lua_State* L) {
    Pod p;
    begin(L, p, "on_pose", true);
    p.handle = handleArg(L, 1);
    const bool on = !lua_isnoneornil(L, 2);
    if (on)
        luaL_checktype(L, 2, LUA_TFUNCTION);
    addNum(p, on ? 1 : 0);
    if (!runPod(p))
        return fail(L, p);
    if (lua_getfield(L, LUA_REGISTRYINDEX, "aom.colossus.pose") != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, "aom.colossus.pose");
    }
    if (on)
        lua_pushvalue(L, 2);
    else
        lua_pushnil(L);
    lua_rawseti(L, -2, p.handle);
    lua_pop(L, 1);
    return 0;
}

// colossus.pose_node(h, i) -> x, y, z: node i's world place under the pose being built (inside on_pose only)
int luaPoseNode(lua_State* L) {
    Pod p;
    begin(L, p, "pose_node", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    return callAndPush(L, p, 3);
}

// colossus.pose_rotate(h, i, ax, ay, az, degrees) -> ok: turns node i about a world axis (inside on_pose only)
int luaPoseRotate(lua_State* L) {
    Pod p;
    begin(L, p, "pose_rotate", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    for (int k = 3; k <= 6; ++k)
        addNum(p, luaL_checknumber(L, k));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    return 1;
}

// colossus.game_ik(h, [on]) -> on: the game's own leg IK (data written by tools/import_gltf.py "ik_legs")
int luaGameIk(lua_State* L) {
    Pod p;
    begin(L, p, "game_ik", true);
    p.handle = handleArg(L, 1);
    addNum(p, lua_isnoneornil(L, 2) ? -1 : (lua_toboolean(L, 2) ? 1 : 0));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    return 1;
}

// colossus.foot_ik(h, {legs = {{upper, lower, foot [, pole = {x, y, z}]}, ...}, solve = true, lowest = true, lift,
// weight = 1, smooth = 0.5, max_up = 0, max_down = 0, log = 0, plant = false, step = {reach, time = 0.35, height,
// lead = 0.5, max_swing, stride = true, band = 0.15}}) or colossus.foot_ik(h, false)
int luaFootIk(lua_State* L) {
    Pod p;
    begin(L, p, "foot_ik", true);
    p.handle = handleArg(L, 1);
    if (lua_isboolean(L, 2) && !lua_toboolean(L, 2)) {
        addNum(p, 0);
        return callAndPush(L, p, 0);
    }
    luaL_checktype(L, 2, LUA_TTABLE);
    const auto flag = [&](const char* name, bool def) {
        lua_getfield(L, 2, name);
        const bool v = lua_isnil(L, -1) ? def : lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        return v;
    };
    const auto number = [&](const char* name, double def) {
        lua_getfield(L, 2, name);
        double v = def;
        if (!lua_isnil(L, -1)) {
            if (!lua_isnumber(L, -1))
                luaL_error(L, "colossus.foot_ik: field '%s' must be a number", name);
            v = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
        return v;
    };
    addNum(p, 1);
    addNum(p, flag("solve", true) ? 1 : 0);
    lua_getfield(L, 2, "lowest");
    addNum(p, lua_isnil(L, -1) ? -1 : (lua_toboolean(L, -1) ? 1 : 0));
    lua_pop(L, 1);
    addNum(p, number("lift", -1));
    addNum(p, number("weight", 1));
    addNum(p, number("smooth", 0.5));
    addNum(p, number("max_up", 0));
    addNum(p, number("max_down", 0));
    addNum(p, number("log", 0));
    lua_getfield(L, 2, "legs");
    if (!lua_istable(L, -1))
        return luaL_error(L, "colossus.foot_ik: field 'legs' must be a list of {upper, lower, foot} node numbers");
    const int n = static_cast<int>(lua_rawlen(L, -1));
    if (n < 1 || n > 8)
        return luaL_error(L, "colossus.foot_ik: 1 to 8 legs");
    addNum(p, n);
    std::vector<double> poles;
    for (int i = 1; i <= n; ++i) {
        lua_rawgeti(L, -1, i);
        if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 3)
            return luaL_error(L, "colossus.foot_ik: leg %d must be {upper, lower, foot}", i);
        for (int j = 1; j <= 3; ++j) {
            lua_rawgeti(L, -1, j);
            if (!lua_isinteger(L, -1))
                return luaL_error(L, "colossus.foot_ik: leg %d must hold skeleton node numbers", i);
            addNum(p, static_cast<double>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
        lua_getfield(L, -1, "pole");
        if (lua_isnil(L, -1)) {
            poles.insert(poles.end(), {0, 0, 0, 0});
        } else {
            if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 3)
                return luaL_error(L, "colossus.foot_ik: leg %d's pole must be {x, y, z}", i);
            poles.push_back(1);
            for (int j = 1; j <= 3; ++j) {
                lua_rawgeti(L, -1, j);
                if (!lua_isnumber(L, -1))
                    return luaL_error(L, "colossus.foot_ik: leg %d's pole must be {x, y, z}", i);
                poles.push_back(lua_tonumber(L, -1));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    addNum(p, flag("plant", false) ? 1 : 0);
    lua_getfield(L, 2, "step");
    const bool step = lua_istable(L, -1);
    if (!step && !lua_isnil(L, -1))
        return luaL_error(L, "colossus.foot_ik: field 'step' must be a table");
    const auto stepNum = [&](const char* name, double def) {
        if (!step)
            return def;
        lua_getfield(L, -1, name);
        double v = def;
        if (!lua_isnil(L, -1)) {
            if (!lua_isnumber(L, -1))
                luaL_error(L, "colossus.foot_ik: step.%s must be a number", name);
            v = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
        return v;
    };
    addNum(p, stepNum("reach", 0));
    addNum(p, stepNum("time", 0.35));
    addNum(p, stepNum("height", 0));
    addNum(p, stepNum("lead", 0.5));
    addNum(p, stepNum("max_swing", 0));
    bool stride = true;
    if (step) {
        lua_getfield(L, -1, "stride");
        stride = lua_isnil(L, -1) || lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
    }
    addNum(p, stride ? 1 : 0);
    addNum(p, stepNum("band", 0.15));
    lua_pop(L, 1);
    for (double v : poles)
        addNum(p, v);
    return callAndPush(L, p, 0);
}

// upvalue: the handle. Calls the handle's on_pose callback.
int luaRunPose(lua_State* L) {
    const lua_Integer h = lua_tointeger(L, lua_upvalueindex(1));
    if (lua_getfield(L, LUA_REGISTRYINDEX, "aom.colossus.pose") != LUA_TTABLE)
        return 0;
    if (lua_rawgeti(L, -1, h) != LUA_TFUNCTION)
        return 0;
    lua_pushinteger(L, h);
    lua_call(L, 1, 0);
    return 0;
}

int luaPlayerLocal(lua_State* L) {
    return luaSimple(L, "player_local", 3);
}

// colossus.hurt_player(h, {node = i | at = {x, y, z}, radius = 4, damage = 10, type = 1, power = 1, frames = 30,
// reaction = 33}) -> the player's distance from the sphere's centre
int luaHurtPlayer(lua_State* L) {
    Pod p;
    begin(L, p, "hurt_player", true);
    p.handle = handleArg(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 2, "at");
    if (lua_istable(L, -1)) {
        addNum(p, 1);
        for (int k = 1; k <= 3; ++k) {
            lua_rawgeti(L, -1, k);
            addNum(p, luaL_checknumber(L, -1));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    } else {
        lua_pop(L, 1);
        lua_getfield(L, 2, "node");
        if (!lua_isinteger(L, -1))
            return luaL_error(L, "colossus.hurt_player: give node = i or at = {x, y, z}");
        addNum(p, 0);
        addNum(p, static_cast<double>(lua_tointeger(L, -1)));
        lua_pop(L, 1);
        addNum(p, 0);
        addNum(p, 0);
    }
    addNum(p, optField(L, 2, "radius", 4.0));
    addNum(p, optField(L, 2, "damage", 10.0));
    addNum(p, optField(L, 2, "type", 1.0));
    addNum(p, optField(L, 2, "power", 1.0));
    addNum(p, optField(L, 2, "frames", 30.0));
    addNum(p, optField(L, 2, "reaction", 33.0));
    return callAndPush(L, p, 1);
}

// colossus.effect(h, name, {at = {x, y, z}} | {node = i} | {world = {x, y, z}} [, yaw]) -> true, x, y, z | false, why
int luaEffect(lua_State* L) {
    Pod p;
    begin(L, p, "effect", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    luaL_checktype(L, 3, LUA_TTABLE);
    bool placed = false;
    for (const auto& [key, where] : {std::pair<const char*, int>{"at", 1}, {"world", 2}}) {
        lua_getfield(L, 3, key);
        if (!placed && lua_istable(L, -1)) {
            placed = true;
            addNum(p, where);
            for (int k = 1; k <= 3; ++k) {
                lua_rawgeti(L, -1, k);
                addNum(p, luaL_checknumber(L, -1));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    if (!placed) {
        lua_getfield(L, 3, "node");
        if (!lua_isinteger(L, -1))
            return luaL_error(L, "colossus.effect: give at = {x, y, z}, world = {x, y, z} or node = i");
        addNum(p, 0);
        addNum(p, static_cast<double>(lua_tointeger(L, -1)));
        addNum(p, 0);
        addNum(p, 0);
        lua_pop(L, 1);
    }
    addNum(p, luaL_optnumber(L, 4, 0.0));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 4 || p.out[0] == 0) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, p.outStr);
        return 2;
    }
    lua_pushboolean(L, 1);
    for (int i = 1; i < 4; ++i)
        lua_pushnumber(L, p.out[i]);
    return 4;
}

// colossus.effects() -> {"SHEET/ROW", ...}: every row of the particle sheets loaded now
int luaEffects(lua_State* L) {
    lua_newtable(L);
    for (int i = 0;; ++i) {
        Pod p;
        begin(L, p, "effects", true);
        addNum(p, i);
        if (!runPod(p))
            return fail(L, p);
        if (p.outStr[0] == '\0' || i >= 4096)
            break;
        lua_pushstring(L, p.outStr);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// colossus.sticks{lx = 0, ly = 0, rx = 0, ry = 0, ticks = n}: pad 0's sticks held, -1..1 (y down positive)
int luaSticks(lua_State* L) {
    Pod p;
    begin(L, p, "sticks", true);
    luaL_checktype(L, 1, LUA_TTABLE);
    for (const char* k : {"lx", "ly", "rx", "ry"})
        addNum(p, optField(L, 1, k, 0.0));
    addNum(p, optField(L, 1, "ticks", 1.0));
    return callAndPush(L, p, 0);
}

// colossus.list() -> {h, ...}: every colossus ready, whichever mod spawned it
int luaList(lua_State* L) {
    Pod p;
    begin(L, p, "list", true);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout, 0);
    for (int i = 0; i < p.nout; ++i) {
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// colossus.music(name [, fade]) is music.play's track started at once; colossus.music(nil [, fade]) is music.stop
int luaMusic(lua_State* L) {
    modDeprecated(L, "colossus.music", "music.play and music.stop", 3);
    Pod p;
    begin(L, p, "music", true);
    if (!lua_isnoneornil(L, 1))
        std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 1));
    addNum(p, luaL_optnumber(L, 2, 1.0));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    return 1;
}

// colossus.sword_light() -> {entries, prox_entries, hits, hoisting}, counted while a fight is on
int luaSwordLight(lua_State* L) {
    Pod p;
    begin(L, p, "sword_light", true);
    if (!runPod(p))
        return fail(L, p);
    static const char* const kKeys[] = {"entries", "prox_entries", "hits", "hoisting"};
    lua_createtable(L, 0, 4);
    for (int i = 0; i < 4 && i < p.nout; ++i) {
        lua_pushnumber(L, p.out[i]);
        lua_setfield(L, -2, kKeys[i]);
    }
    return 1;
}

// colossus.fade(to_black, seconds)
int luaFade(lua_State* L) {
    Pod p;
    begin(L, p, "fade", true);
    addNum(p, lua_toboolean(L, 1) ? 1 : 0);
    addNum(p, luaL_optnumber(L, 2, 1.0));
    return callAndPush(L, p, 0);
}

// colossus.results{title = "...", lines = {"...", ...}, timeout = 20}: the results popup, closed by a confirm
int luaResults(lua_State* L) {
    Pod p;
    begin(L, p, "results", true);
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "title");
    appendStr(p, luaL_checkstring(L, -1));
    lua_pop(L, 1);
    lua_getfield(L, 1, "lines");
    if (lua_istable(L, -1)) {
        const lua_Integer n = luaL_len(L, -1);
        for (lua_Integer k = 1; k <= n; ++k) {
            lua_rawgeti(L, -1, k);
            appendStr(p, "\x1f");
            appendStr(p, luaL_checkstring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    addNum(p, optField(L, 1, "timeout", 20.0));
    return callAndPush(L, p, 0);
}

// colossus.results_open() -> open, results shown since boot, title frames seen, title list open
int luaResultsOpen(lua_State* L) {
    Pod p;
    begin(L, p, "results_state", false);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, std::strcmp(p.outStr, "open") == 0);
    lua_pushinteger(L, static_cast<lua_Integer>(p.nout > 0 ? p.out[0] : 0));
    lua_pushinteger(L, static_cast<lua_Integer>(p.nout > 1 ? p.out[1] : 0));
    lua_pushboolean(L, p.nout > 2 && p.out[2] != 0);
    return 4;
}

// colossus.register_fight{id = "...", name = "...", entry = "title" | "save", hp = 100, grip = 100, info = "..."}:
// a row of the title's Custom Colossi list. Callable from the main chunk.
int luaRegisterFight(lua_State* L) {
    Pod p;
    begin(L, p, "register", false);
    luaL_checktype(L, 1, LUA_TTABLE);
    for (const char* k : {"id", "name", "info"}) {
        lua_getfield(L, 1, k);
        const char* v = lua_tostring(L, -1);
        if (v == nullptr && std::strcmp(k, "info") != 0)
            return luaL_error(L, "colossus.register_fight: field '%s' is required", k);
        if (std::strcmp(k, "id") != 0)
            appendStr(p, "\x1f");
        appendStr(p, v != nullptr ? v : "");
        lua_pop(L, 1);
    }
    lua_getfield(L, 1, "entry");
    const char* entry = luaL_optstring(L, -1, "title");
    const bool save = std::strcmp(entry, "save") == 0;
    if (!save && std::strcmp(entry, "title") != 0)
        return luaL_error(L, "colossus.register_fight: entry is \"title\" or \"save\"");
    lua_pop(L, 1);
    addNum(p, save ? 1 : 0);
    addNum(p, optField(L, 1, "hp", 100.0));
    addNum(p, optField(L, 1, "grip", 100.0));
    return callAndPush(L, p, 0);
}

// colossus.entry() -> nil, or {id, entry, hp, grip} of the fight chosen on the title list, until entry_done(id)
int luaEntry(lua_State* L) {
    Pod p;
    begin(L, p, "entry", false);
    if (!runPod(p))
        return fail(L, p);
    if (p.outStr[0] == 0 || p.nout < 3) {
        lua_pushnil(L);
        return 1;
    }
    lua_createtable(L, 0, 4);
    lua_pushstring(L, p.outStr);
    lua_setfield(L, -2, "id");
    lua_pushstring(L, p.out[0] != 0 ? "save" : "title");
    lua_setfield(L, -2, "entry");
    lua_pushnumber(L, p.out[1]);
    lua_setfield(L, -2, "hp");
    lua_pushnumber(L, p.out[2]);
    lua_setfield(L, -2, "grip");
    return 1;
}
int luaEntryDone(lua_State* L) {
    Pod p;
    begin(L, p, "entry_done", false);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 1));
    return callAndPush(L, p, 0);
}
int luaGlobal(lua_State* L, const char* op) {
    Pod p;
    begin(L, p, op, true);
    return callAndPush(L, p, 0);
}
int luaReminBegin(lua_State* L) {
    return luaGlobal(L, "remin_begin");
}
int luaReminEnd(lua_State* L) {
    return luaGlobal(L, "remin_end");
}
int luaToTitle(lua_State* L) {
    return luaGlobal(L, "to_title");
}

int luaMotionState(lua_State* L) {
    Pod p;
    begin(L, p, "motion_state", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_pushstring(L, p.outStr);
    lua_pushnumber(L, p.out[0]);
    lua_pushnumber(L, p.out[1]);
    lua_pushboolean(L, p.nout > 2 && p.out[2] != 0);
    return 4;
}

int luaAddMotion(lua_State* L) {
    Pod p;
    begin(L, p, "add_motion", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    return callAndPush(L, p, 0);
}

// colossus.shake(h, grip_damage [, every [, motion]]); colossus.shake(h, nil) stops it.
int luaShake(lua_State* L) {
    Pod p;
    begin(L, p, "shake", true);
    p.handle = handleArg(L, 1);
    const bool on = !lua_isnoneornil(L, 2);
    addNum(p, on ? 1 : 0);
    addNum(p, on ? luaL_checknumber(L, 2) : 0);
    addNum(p, luaL_optnumber(L, 3, 40));
    std::snprintf(p.str, sizeof p.str, "%s", luaL_optstring(L, 4, "add_common_reaction"));
    return callAndPush(L, p, 0);
}

int luaCollapse(lua_State* L) {
    return luaSimple(L, "collapse", 0);
}

// colossus.camera_shake(name): an SCameraLwsAnimationParam_<name> record; true when it was loaded.
int luaCameraShake(lua_State* L) {
    Pod p;
    begin(L, p, "camera_shake", true);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 1));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    return 1;
}

int luaFightBegin(lua_State* L) {
    return luaSimple(L, "fight_begin", 0);
}
int luaFightEnd(lua_State* L) {
    return luaSimple(L, "fight_end", 0);
}
int luaLife(lua_State* L) {
    return luaSimple(L, "life", 2);
}

// colossus.weak_define(h, i, {groups = {g, ...}}), (h, i, {part = n}) (the triangles an import tagged as weak
// point n) or (h, i, {near = {x, y, z}, radius = r}), body-local units.
int luaWeakDefine(lua_State* L) {
    Pod p;
    begin(L, p, "weak_define", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    luaL_checktype(L, 3, LUA_TTABLE);
    lua_getfield(L, 3, "part");
    if (!lua_isnil(L, -1)) {
        const lua_Integer part = luaL_checkinteger(L, -1);
        if (part < 1 || part > 63)
            return luaL_error(L, "colossus.weak_define: part is 1..63");
        addNum(p, 2);
        addNum(p, static_cast<double>(part));
        lua_pop(L, 1);
        return callAndPush(L, p, 1);
    }
    lua_pop(L, 1);
    lua_getfield(L, 3, "groups");
    if (lua_istable(L, -1)) {
        addNum(p, 0);
        const lua_Integer n = luaL_len(L, -1);
        for (lua_Integer k = 1; k <= n && p.nnum < kMaxNum; ++k) {
            lua_rawgeti(L, -1, k);
            addNum(p, static_cast<double>(luaL_checkinteger(L, -1)));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    } else {
        lua_pop(L, 1);
        lua_getfield(L, 3, "near");
        if (!lua_istable(L, -1))
            return luaL_error(L, "colossus.weak_define: give groups = {...} or near = {x, y, z} with radius");
        addNum(p, 1);
        for (int k = 1; k <= 3; ++k) {
            lua_rawgeti(L, -1, k);
            addNum(p, luaL_checknumber(L, -1));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        lua_getfield(L, 3, "radius");
        addNum(p, luaL_optnumber(L, -1, 1.0));
        lua_pop(L, 1);
    }
    return callAndPush(L, p, 1);
}

// colossus.weak_open(h, {i, ...}): exactly those points open, at most 3.
int luaWeakOpen(lua_State* L) {
    Pod p;
    begin(L, p, "weak_open", true);
    p.handle = handleArg(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua_Integer n = luaL_len(L, 2);
    for (lua_Integer k = 1; k <= n && p.nnum < kMaxNum; ++k) {
        lua_rawgeti(L, 2, k);
        addNum(p, static_cast<double>(luaL_checkinteger(L, -1)));
        lua_pop(L, 1);
    }
    return callAndPush(L, p, 0);
}

// colossus.weak_damage(h, i, {w1, w2, w3, w4}): the strike weights, the sword's first.
int luaWeakDamage(lua_State* L) {
    Pod p;
    begin(L, p, "weak_damage", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    luaL_checktype(L, 3, LUA_TTABLE);
    for (int k = 1; k <= 4; ++k) {
        lua_rawgeti(L, 3, k);
        addNum(p, luaL_optnumber(L, -1, 0.0));
        lua_pop(L, 1);
    }
    return callAndPush(L, p, 0);
}

// colossus.weak_state(h, i) -> remaining, life, open
int luaWeakState(lua_State* L) {
    Pod p;
    begin(L, p, "weak_state", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    if (!runPod(p))
        return fail(L, p);
    lua_pushnumber(L, p.out[0]);
    lua_pushnumber(L, p.out[1]);
    lua_pushboolean(L, p.out[2] != 0);
    if (p.nout < 6)
        return 3;
    for (int k = 3; k < 6; ++k)
        lua_pushnumber(L, p.out[k]);
    return 6;
}

// colossus.weak_glow(h, on [, strength])
int luaWeakGlow(lua_State* L) {
    Pod p;
    begin(L, p, "weak_glow", true);
    p.handle = handleArg(L, 1);
    addNum(p, lua_toboolean(L, 2) ? 1 : 0);
    addNum(p, luaL_optnumber(L, 3, 1.0));
    return callAndPush(L, p, 0);
}

// colossus.groups(h) -> {{group=, triangles=, x=, y=, z=}, ...}, centres in body-local units
int luaGroups(lua_State* L) {
    Pod p;
    begin(L, p, "groups", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout / 5, 0);
    for (int i = 0; i + 4 < p.nout; i += 5) {
        lua_createtable(L, 0, 5);
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_setfield(L, -2, "group");
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i + 1]));
        lua_setfield(L, -2, "triangles");
        lua_pushnumber(L, p.out[i + 2]);
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, p.out[i + 3]);
        lua_setfield(L, -2, "y");
        lua_pushnumber(L, p.out[i + 4]);
        lua_setfield(L, -2, "z");
        lua_rawseti(L, -2, i / 5 + 1);
    }
    return 1;
}

int luaPlayerOn(lua_State* L) {
    Pod p;
    begin(L, p, "player_on", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    if (p.out[0] == 0)
        return 1;
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[1]));
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[2]));
    return 3;
}
int luaReleasePlayer(lua_State* L) {
    Pod p;
    begin(L, p, "release_player", true);
    return callAndPush(L, p, 0);
}
int luaCapturePlayer(lua_State* L) {
    return luaSimple(L, "capture_player", 0);
}
int luaRestorePlayer(lua_State* L) {
    return luaSimple(L, "restore_player", 0);
}

// colossus.player() -> x, y, z, yaw, hp, grip, mode name
int luaPlayer(lua_State* L) {
    Pod p;
    begin(L, p, "player", true);
    if (!runPod(p))
        return fail(L, p);
    for (int i = 0; i < 6; ++i)
        lua_pushnumber(L, p.out[i]);
    lua_pushstring(L, p.outStr);
    return 7;
}

// colossus.place_player(x, y, z [, yaw])
int luaPlacePlayer(lua_State* L) {
    Pod p;
    begin(L, p, "place_player", true);
    for (int k = 1; k <= 3; ++k)
        addNum(p, luaL_checknumber(L, k));
    addNum(p, luaL_optnumber(L, 4, 0));
    return callAndPush(L, p, 0);
}

// colossus.press(buttons, ticks): "r1+square" held on pad 0 through the pad driver, as a player would
int luaPress(lua_State* L) {
    Pod p;
    begin(L, p, "press", true);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 1));
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    return callAndPush(L, p, 0);
}

// colossus.surface(h, y [, turn]) -> x, y, z, dx, dz, group: a body point hit by a level ray toward the body
int luaSurface(lua_State* L) {
    Pod p;
    begin(L, p, "surface", true);
    p.handle = handleArg(L, 1);
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, static_cast<double>(luaL_optinteger(L, 3, 0)));
    if (!runPod(p))
        return fail(L, p);
    if (p.out[0] == 0) {
        lua_pushnil(L);
        return 1;
    }
    for (int i = 1; i <= 6; ++i)
        lua_pushnumber(L, p.out[i]);
    return 6;
}

// colossus.terrain(h, x, z) -> y or nil: the pre-spawn grid, else a live ray that ignores the colossus
int luaTerrain(lua_State* L) {
    Pod p;
    begin(L, p, "terrain", true);
    p.handle = static_cast<int>(luaL_optinteger(L, 1, 0));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_checknumber(L, 3));
    if (!runPod(p))
        return fail(L, p);
    if (p.out[0] == 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, p.out[1]);
    return 1;
}

int luaStoryHash(lua_State* L) {
    Pod p;
    begin(L, p, "story_hash", true);
    addNum(p, lua_toboolean(L, 1) ? 1.0 : 0.0);
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    return 1;
}
int luaMemory(lua_State* L) {
    Pod p;
    begin(L, p, "memory", true);
    return callAndPush(L, p, 4);
}

int addCallback(lua_State* L, const char* key) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_getfield(L, LUA_REGISTRYINDEX, key);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, key);
    }
    lua_pushvalue(L, 1);
    lua_rawseti(L, -2, luaL_len(L, -2) + 1);
    lua_pop(L, 1);
    return 0;
}
int luaOnDefeated(lua_State* L) {
    return addCallback(L, "aom.colossus.defeated");
}
int luaOnPlayerDied(lua_State* L) {
    return addCallback(L, "aom.colossus.died");
}

// upvalues: the callback list key, the handle. Calls each callback with the handle.
int luaRunEvent(lua_State* L) {
    const char* key = lua_tostring(L, lua_upvalueindex(1));
    const lua_Integer h = lua_tointeger(L, lua_upvalueindex(2));
    lua_getfield(L, LUA_REGISTRYINDEX, key);
    if (!lua_istable(L, -1))
        return 0;
    const lua_Integer n = luaL_len(L, -1);
    for (lua_Integer k = 1; k <= n; ++k) {
        lua_rawgeti(L, -1, k);
        lua_pushinteger(L, h);
        lua_call(L, 1, 0);
    }
    return 0;
}

// The wire form of a brain table for the game side (gamecore/boss/mod_colossus_brain_backend.h): n<number>;
// s<len>:<bytes>, b0/b1, {<key><value>...}. Never raises; false with `err` set.
bool serialize(lua_State* L, int idx, int depth, std::string& out, std::string& err) {
    idx = lua_absindex(L, idx);
    switch (lua_type(L, idx)) {
    case LUA_TNUMBER: {
        char buf[40];
        std::snprintf(buf, sizeof buf, "n%.9g;", lua_tonumber(L, idx));
        out += buf;
        return true;
    }
    case LUA_TSTRING: {
        std::size_t n = 0;
        const char* str = lua_tolstring(L, idx, &n);
        out += "s" + std::to_string(n) + ":";
        out.append(str, n);
        return true;
    }
    case LUA_TBOOLEAN:
        out += lua_toboolean(L, idx) ? "b1" : "b0";
        return true;
    case LUA_TTABLE:
        break;
    default:
        err = std::string("a brain holds numbers, strings, booleans and tables, not a ") + luaL_typename(L, idx);
        return false;
    }
    if (depth > 16 || !lua_checkstack(L, 4)) {
        err = "the brain's tables are nested too deep (or a table holds itself)";
        return false;
    }
    out += "{";
    lua_pushnil(L);
    while (lua_next(L, idx) != 0) {
        const int kt = lua_type(L, -2);
        if (kt != LUA_TSTRING && kt != LUA_TNUMBER) {
            lua_pop(L, 2);
            err = "a brain table's keys are strings or numbers";
            return false;
        }
        if (!serialize(L, -2, depth + 1, out, err) || !serialize(L, -1, depth + 1, out, err)) {
            lua_pop(L, 2);
            return false;
        }
        lua_pop(L, 1);
    }
    out += "}";
    return true;
}

// colossus.brain(h, table | nil): lays the table out as the game's script records and runs them on the colossus.
// nil stops it. Returns the number of modes.
int luaBrain(lua_State* L) {
    Pod p;
    begin(L, p, "brain", true);
    p.handle = handleArg(L, 1);
    if (!lua_isnoneornil(L, 2))
        luaL_checktype(L, 2, LUA_TTABLE);
    bool ok = false;
    {
        std::string text, err;
        if (lua_isnoneornil(L, 2) || serialize(L, 2, 0, text, err)) {
            if (g_dispatch == nullptr) {
                err = "this exe has no colossus support";
            } else {
                ColossusCall c;
                c.op = "brain";
                c.handle = p.handle;
                c.str = modKeyOf(L) + "\n" + text;  // the mod: a mode's path may name one in its placement.json
                ok = g_dispatch(c);
                if (ok && !c.out.empty())
                    p.out[p.nout++] = c.out[0];
                err = c.err;
            }
        }
        if (!ok)
            std::snprintf(p.err, sizeof p.err, "colossus.brain: %s", err.empty() ? "failed" : err.c_str());
    }
    if (!ok)
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// colossus.brain_state(h): the mode the table brain is in, its seconds in it, the brain's ticks and mode changes;
// nil without a brain.
int luaBrainState(lua_State* L) {
    Pod p;
    begin(L, p, "brain_state", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    if (p.outStr[0] == '\0' && p.nout == 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, p.outStr);
    for (int i = 0; i < 3; ++i)
        lua_pushnumber(L, i < p.nout ? p.out[i] : 0.0);
    return 4;
}

// colossus.follow_path(h, path | name [, opts]): the host walks the colossus along the path each tick
// (gamecore/boss/mod_colossus_path_backend.h). Returns the number of points.
int luaFollowPath(lua_State* L) {
    Pod p;
    begin(L, p, "follow_path", true);
    p.handle = handleArg(L, 1);
    if (lua_type(L, 2) != LUA_TSTRING)
        luaL_checktype(L, 2, LUA_TTABLE);
    if (!lua_isnoneornil(L, 3))
        luaL_checktype(L, 3, LUA_TTABLE);
    bool ok = false;
    {
        // {1 = path, 2 = opts} in the brain's wire form
        lua_createtable(L, 2, 0);
        lua_pushvalue(L, 2);
        lua_rawseti(L, -2, 1);
        if (!lua_isnoneornil(L, 3)) {
            lua_pushvalue(L, 3);
            lua_rawseti(L, -2, 2);
        }
        std::string text, err;
        if (serialize(L, -1, 0, text, err)) {
            if (g_dispatch == nullptr) {
                err = "this exe has no colossus support";
            } else {
                ColossusCall c;
                c.op = "follow_path";
                c.handle = p.handle;
                c.str = modKeyOf(L) + "\n" + text;
                ok = g_dispatch(c);
                if (ok && !c.out.empty())
                    p.out[p.nout++] = c.out[0];
                err = c.err;
            }
        }
        lua_pop(L, 1);
        if (!ok)
            std::snprintf(p.err, sizeof p.err, "colossus.follow_path: %s", err.empty() ? "failed" : err.c_str());
    }
    if (!ok)
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// colossus.stop_path(h): the colossus stands where it is; its motion is the mod's.
int luaStopPath(lua_State* L) {
    Pod p;
    begin(L, p, "stop_path", true);
    p.handle = handleArg(L, 1);
    return callAndPush(L, p, 0);
}

// colossus.path_state(h): the path's name, the point it heads for (from 1), points reached, laps and whether a once
// path has ended; nil when it follows none.
int luaPathState(lua_State* L) {
    Pod p;
    begin(L, p, "path_state", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    if (p.outStr[0] == '\0' && p.nout == 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, p.outStr);
    for (int i = 0; i < 3; ++i)
        lua_pushinteger(L, i < p.nout ? static_cast<lua_Integer>(p.out[i]) : 0);
    lua_pushboolean(L, p.nout > 3 && p.out[3] != 0.0);
    return 5;
}

// colossus.look_at(h, target [, opts]): target "player", {x, y, z} or nil (the head goes back to rest); opts as
// aom.LookOptions, read in the order the game side takes them.
double lookOpt(lua_State* L, int t, const char* name, double def) {
    if (t == 0)
        return def;
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "colossus.look_at: opts.%s must be a number", name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}
// opts.face: "pose" (default) or "rest"; 1 for rest.
double lookFace(lua_State* L, int t) {
    if (t == 0)
        return 0;
    lua_getfield(L, t, "face");
    double v = 0;
    if (!lua_isnil(L, -1)) {
        const char* s = lua_tostring(L, -1);
        if (s == nullptr || (std::strcmp(s, "pose") != 0 && std::strcmp(s, "rest") != 0))
            luaL_error(L, "colossus.look_at: opts.face is \"pose\" or \"rest\"");
        v = std::strcmp(s, "rest") == 0 ? 1 : 0;
    }
    lua_pop(L, 1);
    return v;
}
int luaLookAt(lua_State* L) {
    Pod p;
    begin(L, p, "look_at", true);
    p.handle = handleArg(L, 1);
    double target = 0, x = 0, y = 0, z = 0;
    if (lua_type(L, 2) == LUA_TSTRING) {
        if (std::strcmp(lua_tostring(L, 2), "player") != 0)
            return luaL_error(L, "colossus.look_at: the target is \"player\", {x, y, z} or nil");
        target = 1;
    } else if (lua_istable(L, 2)) {
        double v[3];
        for (int i = 0; i < 3; ++i) {
            lua_rawgeti(L, 2, i + 1);
            if (!lua_isnumber(L, -1))
                return luaL_error(L, "colossus.look_at: a point target is {x, y, z}");
            v[i] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        target = 2, x = v[0], y = v[1], z = v[2];
    } else if (!lua_isnoneornil(L, 2)) {
        return luaL_error(L, "colossus.look_at: the target is \"player\", {x, y, z} or nil");
    }
    int t = 0;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        t = 3;
    }
    for (double v :
         {target, x, y, z, lookOpt(L, t, "node", -1), lookOpt(L, t, "depth", -1), lookOpt(L, t, "up", 25),
          lookOpt(L, t, "down", 47), lookOpt(L, t, "turn", 60), lookOpt(L, t, "speed", 60),
          lookOpt(L, t, "smooth", 0.5), lookOpt(L, t, "range", 90), lookOpt(L, t, "hold", 1),
          lookOpt(L, t, "height", 0), lookOpt(L, t, "aim_node", -1), lookOpt(L, t, "back", 4.5), lookFace(L, t)})
        addNum(p, v);
    return callAndPush(L, p, 0);
}

// colossus.look_state(h): the gaze work's exec and executed flags, its turn and pitch in degrees, the channel's
// turn and pitch (-1..1), the IK passes the host chain ran, the measured node and its angle off the target.
int luaLookState(lua_State* L) {
    Pod p;
    begin(L, p, "look_state", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, 0, 10);
    static const char* const kNames[] = {"exec",          "executed",  "turn", "pitch", "channel_turn",
                                         "channel_pitch", "ik_passes", "node", "error", "yaw_error"};
    for (int i = 0; i < 10; ++i) {
        if (i < 2)
            lua_pushboolean(L, i < p.nout && p.out[i] != 0);
        else
            lua_pushnumber(L, i < p.nout ? p.out[i] : 0.0);
        lua_setfield(L, -2, kNames[i]);
    }
    return 1;
}

// The texture names of opts.texture or a weak_texture list: one name or a list of names, one a line in p.str.
void textureNames(lua_State* L, int idx, Pod& p, const char* fn, int most) {
    if (lua_type(L, idx) == LUA_TSTRING) {
        appendStr(p, lua_tostring(L, idx));
        return;
    }
    if (!lua_istable(L, idx))
        luaL_error(L, "colossus.%s: a texture is a name or a list of names", fn);
    const lua_Integer n = luaL_len(L, idx);
    if (n > most)
        luaL_error(L, "colossus.%s: at most %d textures", fn, most);
    for (lua_Integer k = 1; k <= n; ++k) {
        lua_rawgeti(L, idx, k);
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "colossus.%s: a texture is a name", fn);
        if (k > 1)
            appendStr(p, "\n");
        appendStr(p, lua_tostring(L, -1));
        lua_pop(L, 1);
    }
}
// An eye colour: {r, g, b[, a]} as CLUT scales, a 1 by default.
void eyeColour(lua_State* L, int t, const char* name, const double def[4], Pod& p) {
    lua_getfield(L, t, name);
    double v[4] = {def[0], def[1], def[2], def[3]};
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "colossus.eye: opts.%s is {r, g, b[, a]}", name);
        v[3] = 1.0;
        for (int k = 0; k < 4; ++k) {
            lua_rawgeti(L, -1, k + 1);
            if (lua_isnumber(L, -1))
                v[k] = lua_tonumber(L, -1);
            else if (k < 3 || !lua_isnil(L, -1))
                luaL_error(L, "colossus.eye: opts.%s is {r, g, b[, a]}", name);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    for (double x : v)
        addNum(p, x);
}
// colossus.eye(h, mode [, opts]): mode "calm", "angry", "off", "dead" or nil (opts only).
int luaEye(lua_State* L) {
    Pod p;
    begin(L, p, "eye", true);
    p.handle = handleArg(L, 1);
    double mode = -1;
    if (!lua_isnoneornil(L, 2)) {
        const char* m = luaL_checkstring(L, 2);
        mode = std::strcmp(m, "off") == 0     ? 0
               : std::strcmp(m, "calm") == 0  ? 1
               : std::strcmp(m, "angry") == 0 ? 2
               : std::strcmp(m, "dead") == 0  ? 3
                                              : -2;
        if (mode < -1)
            return luaL_error(L, "colossus.eye: the mode is \"calm\", \"angry\", \"off\" or \"dead\"");
    }
    addNum(p, mode);
    if (lua_isnoneornil(L, 3)) {
        addNum(p, 0);
        return callAndPush(L, p, 0);
    }
    luaL_checktype(L, 3, LUA_TTABLE);
    addNum(p, 1);
    // Valus's cyan and orange (retail _SCREyeStatusALWAYS rows 4 and 8), the floats his records hold.
    static const double kCalm[4] = {0.678431332f, 0.992156804f, 0.913725436f, 1.0f},
                        kAngry[4] = {1.0f, 0.682352901f, 0.505882323f, 1.0f}, kOff[4] = {0.0, 0.0, 0.0, 0.0};
    eyeColour(L, 3, "calm", kCalm, p);
    eyeColour(L, 3, "angry", kAngry, p);
    eyeColour(L, 3, "off", kOff, p);
    addNum(p, optField(L, 3, "fade", 0.5));
    addNum(p, optField(L, 3, "hold", 5.0));
    addNum(p, optBool(L, 3, "on_hit", true) ? 1 : 0);
    addNum(p, optBool(L, 3, "on_attack", true) ? 1 : 0);
    // sight: true (Valus's sight), false (calm from the start), or {distance, angle, near, lose}.
    lua_getfield(L, 3, "sight");
    double sight[5] = {1, -1, -1, -1, -1};
    if (lua_isboolean(L, -1)) {
        sight[0] = lua_toboolean(L, -1) ? 1 : 0;
    } else if (lua_istable(L, -1)) {
        const char* const keys[4] = {"distance", "angle", "near", "lose"};
        for (int k = 0; k < 4; ++k) {
            sight[1 + k] = optField(L, lua_gettop(L), keys[k], -1.0);
            if (sight[1 + k] < 0 && sight[1 + k] != -1.0)
                return luaL_error(L, "colossus.eye: opts.sight.%s must be 0 or more", keys[k]);
        }
    } else if (!lua_isnil(L, -1)) {
        return luaL_error(L, "colossus.eye: opts.sight is true, false or {distance, angle, near, lose}");
    }
    lua_pop(L, 1);
    for (double v : sight)
        addNum(p, v);
    eyeColour(L, 3, "dead", kOff, p);
    addNum(p, optField(L, 3, "dead_fade", 3.0));
    addNum(p, optBool(L, 3, "on_death", true) ? 1 : 0);
    const double wake = optField(L, 3, "wake", 3.0);
    if (wake < 0)
        return luaL_error(L, "colossus.eye: opts.wake must be 0 or more");
    addNum(p, wake);
    addNum(p, optField(L, 3, "follow", 0.0));
    lua_getfield(L, 3, "texture");
    if (!lua_isnil(L, -1))
        textureNames(L, lua_gettop(L), p, "eye", 5);
    lua_pop(L, 1);
    return callAndPush(L, p, 0);
}
// colossus.eye_state(h) -> mode, seconds in it, the CLUT scale r, g, b, a; nil before the eye has modes.
int luaEyeState(lua_State* L) {
    Pod p;
    begin(L, p, "eye_state", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    if (p.outStr[0] == '\0') {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, p.outStr);
    for (int i = 0; i < 5; ++i)
        lua_pushnumber(L, i < p.nout ? p.out[i] : 0.0);
    return 6;
}
// colossus.sees_player(h) -> seen, in view now, near now: the game's sight check on this colossus (turned on by the
// first call when colossus.eye has not turned it on).
int luaSeesPlayer(lua_State* L) {
    Pod p;
    begin(L, p, "sees_player", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    for (int i = 0; i < 3; ++i)
        lua_pushboolean(L, i < p.nout && p.out[i] != 0.0);
    return 3;
}
// colossus.weak_texture(h, i, textures): the textures whose alpha point i's glow scales; {} or nil clears.
int luaWeakTexture(lua_State* L) {
    Pod p;
    begin(L, p, "weak_texture", true);
    p.handle = handleArg(L, 1);
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2)));
    if (!lua_isnoneornil(L, 3))
        textureNames(L, 3, p, "weak_texture", 4);
    return callAndPush(L, p, 0);
}

}  // namespace

void modColossusSetDispatch(ColossusDispatch fn) {
    g_dispatch = fn;
}

// ------------------------------------------------ the `workbench` table (gamecore/boss/mod_workbench_backend.h)

// The fields of a "|"-joined outStr.
std::vector<std::string> splitBars(const char* s) {
    std::vector<std::string> v(1);
    for (; *s; ++s) {
        if (*s == '|')
            v.emplace_back();
        else
            v.back() += *s;
    }
    return v;
}

// workbench.spawn(spec): colossus.spawn's spec without x and z: beside the player, facing them, `distance` away.
int luaWbSpawn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    Pod p;
    begin(L, p, "wb_beside", true);
    addNum(p, field(L, 1, "distance", -1));
    addNum(p, field(L, 1, "scale", 1));
    if (!runPod(p)) {
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    lua_newtable(L);
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_settable(L, -4);
    }
    lua_pushnumber(L, p.out[0]);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, p.out[1]);
    lua_setfield(L, -2, "z");
    lua_getfield(L, 1, "yaw");
    const bool hasYaw = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (!hasYaw) {
        lua_pushnumber(L, p.out[2]);
        lua_setfield(L, -2, "yaw");
    }
    lua_replace(L, 1);
    lua_settop(L, 1);
    return luaSpawn(L);
}

int luaWbReload(lua_State* L) {
    Pod p;
    begin(L, p, "wb_reload", true);
    p.handle = handleArg(L, 1);
    if (!runPod(p)) {
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    lua_pushboolean(L, 1);
    return 1;
}

// workbench.reload_state() -> phase, message, handle
int luaWbReloadState(lua_State* L) {
    Pod p;
    begin(L, p, "wb_reload_state", false);
    if (!runPod(p))
        return fail(L, p);
    const std::vector<std::string> f = splitBars(p.outStr);
    lua_pushstring(L, f[0].c_str());
    lua_pushstring(L, f.size() > 1 ? f[1].c_str() : "");
    lua_pushinteger(L, static_cast<lua_Integer>(p.nout > 0 ? p.out[0] : 0));
    return 3;
}

int luaWbOnReloaded(lua_State* L) {
    return addCallback(L, "aom.workbench.reloaded");
}

// workbench.time([{scale=, paused=, step=}]) -> scale, paused
int luaWbTime(lua_State* L) {
    Pod p;
    begin(L, p, "wb_time", false);
    double scale = std::numeric_limits<double>::quiet_NaN(), paused = -1, step = 0;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_getfield(L, 1, "scale");
        if (!lua_isnil(L, -1))
            scale = luaL_checknumber(L, -1);
        lua_getfield(L, 1, "paused");
        if (!lua_isnil(L, -1))
            paused = lua_toboolean(L, -1) ? 1 : 0;
        lua_getfield(L, 1, "step");
        if (!lua_isnil(L, -1))
            step = static_cast<double>(luaL_checkinteger(L, -1));
        lua_pop(L, 3);
    }
    addNum(p, scale);
    addNum(p, paused);
    addNum(p, step);
    if (!runPod(p))
        return fail(L, p);
    lua_pushnumber(L, p.out[0]);
    lua_pushboolean(L, p.out[1] != 0);
    return 2;
}

int luaWbFreeCamera(lua_State* L) {
    Pod p;
    begin(L, p, "wb_free_camera", false);
    addNum(p, lua_isnoneornil(L, 1) ? -1 : (lua_toboolean(L, 1) ? 1 : 0));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    return 1;
}

int luaWbBrainPause(lua_State* L) {
    Pod p;
    begin(L, p, "wb_brain_pause", false);
    p.handle = handleArg(L, 1);
    addNum(p, lua_isnoneornil(L, 2) ? -1 : (lua_toboolean(L, 2) ? 1 : 0));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.out[0] != 0);
    return 1;
}

// workbench.toggles([{no_damage=, infinite_grip=, hold_stuck=}]) -> the three as a table
int luaWbToggles(lua_State* L) {
    static const char* const kNames[] = {"no_damage", "infinite_grip", "hold_stuck"};
    Pod p;
    begin(L, p, "wb_toggles", false);
    if (!lua_isnoneornil(L, 1))
        luaL_checktype(L, 1, LUA_TTABLE);
    for (const char* n : kNames) {
        double v = -1;
        if (!lua_isnoneornil(L, 1)) {
            lua_getfield(L, 1, n);
            if (!lua_isnil(L, -1))
                v = lua_toboolean(L, -1) ? 1 : 0;
            lua_pop(L, 1);
        }
        addNum(p, v);
    }
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, 0, 3);
    for (int i = 0; i < 3; ++i) {
        lua_pushboolean(L, p.nout > i && p.out[i] != 0);
        lua_setfield(L, -2, kNames[i]);
    }
    return 1;
}

int luaWbMotions(lua_State* L) {
    Pod p;
    begin(L, p, "wb_motions", false);
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    const std::vector<std::string> f = splitBars(p.outStr);
    lua_createtable(L, static_cast<int>(f.size()), 0);
    int k = 0;
    for (const std::string& s : f)
        if (!s.empty()) {
            lua_pushstring(L, s.c_str());
            lua_rawseti(L, -2, ++k);
        }
    return 1;
}

// workbench.motion_frame(h, name, frame): holds the motion at that frame.
int luaWbMotionFrame(lua_State* L) {
    Pod p;
    begin(L, p, "wb_motion_frame", true);
    p.handle = handleArg(L, 1);
    std::snprintf(p.str, sizeof p.str, "%s", luaL_checkstring(L, 2));
    addNum(p, luaL_checknumber(L, 3));
    return callAndPush(L, p, 0);
}

// workbench.grab(h, {group=, tri=} | {point=})
int luaWbGrab(lua_State* L) {
    Pod p;
    begin(L, p, "wb_grab", true);
    p.handle = handleArg(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    addNum(p, field(L, 2, "group", -1));
    addNum(p, field(L, 2, "tri", 0));
    addNum(p, field(L, 2, "point", 0));
    if (!runPod(p)) {
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    lua_pushboolean(L, 1);
    return 1;
}

// workbench.grab_result() -> nil before any grab, else the last grab's table (state "running" until it ends)
int luaWbGrabResult(lua_State* L) {
    Pod p;
    begin(L, p, "wb_grab_result", false);
    if (!runPod(p))
        return fail(L, p);
    const std::vector<std::string> f = splitBars(p.outStr);
    if (f[0].empty() || f[0] == "idle") {
        lua_pushnil(L);
        return 1;
    }
    lua_createtable(L, 0, 12);
    static const char* const kStr[] = {"state", "mode", "target_class", "held_class"};
    for (std::size_t i = 0; i < 4; ++i) {
        lua_pushstring(L, i < f.size() ? f[i].c_str() : "");
        lua_setfield(L, -2, kStr[i]);
    }
    static const char* const kNum[] = {"held",  "group",        "tri",        "point",
                                       "ticks", "target_group", "target_tri", "distance"};
    for (int i = 0; i < 8; ++i) {
        if (i == 0)
            lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
        else
            lua_pushnumber(L, p.nout > i ? p.out[i] : 0);
        lua_setfield(L, -2, kNum[i]);
    }
    return 1;
}

// workbench.climb_check(h [, file]) -> findings, warnings, overlay layers
int luaWbClimbCheck(lua_State* L) {
    Pod p;
    begin(L, p, "wb_climb_check", false);
    p.handle = handleArg(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        const std::filesystem::path f = modFolderOf(L) / std::filesystem::u8path(luaL_checkstring(L, 2));
        const std::u8string u = f.u8string();
        std::snprintf(p.str, sizeof p.str, "%s", std::string(u.begin(), u.end()).c_str());
    }
    if (!runPod(p)) {
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[1]));
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[2]));
    return 3;
}

namespace {

// ---- the placement editor and the cutscene director (gamecore/boss/mod_workbench_scene_backend.h)

// Sends op with the calling mod, `extra` and the table at tableIdx (0: none) in the brain's wire form; the reply is a
// Lua table constructor (or a quoted string), which is returned as a value. Raises on failure.
int wbTableCall(lua_State* L, const char* op, int handle, int tableIdx, const char* extra) {
    bool ok = false;
    {
        std::string wire, err;
        if (tableIdx > 0 && !serialize(L, tableIdx, 0, wire, err)) {
            lua_pushfstring(L, "workbench: %s", err.c_str());
        } else if (g_dispatch == nullptr) {
            lua_pushstring(L, "workbench: this exe has no colossus support");
        } else {
            ColossusCall c;
            c.op = op;
            c.handle = handle;
            c.str = modKeyOf(L) + "\n" + extra + "\n" + wire;
            ok = g_dispatch(c);
            if (ok) {
                const std::string chunk = "return " + c.outStr;
                lua_pushlstring(L, chunk.data(), chunk.size());
            } else {
                lua_pushfstring(L, "workbench.%s: %s", op + 3, c.err.empty() ? "failed" : c.err.c_str());
            }
        }
    }
    if (!ok)
        return lua_error(L);
    std::size_t n = 0;
    const char* chunk = lua_tolstring(L, -1, &n);
    if (luaL_loadbufferx(L, chunk, n, "=workbench", "t") != LUA_OK)
        return lua_error(L);
    lua_call(L, 0, 1);
    return 1;
}

// workbench.placement([tbl]) -> the placement being edited (items given in tbl set first; false clears one)
int luaWbPlacement(lua_State* L) {
    if (!lua_isnoneornil(L, 1))
        luaL_checktype(L, 1, LUA_TTABLE);
    return wbTableCall(L, "wb_placement", 0, lua_isnoneornil(L, 1) ? 0 : 1, "");
}
// workbench.place(item [, spec]) -> the placement; without spec, from the view (the free camera, else the player)
int luaWbPlace(lua_State* L) {
    const char* item = luaL_checkstring(L, 1);
    if (g_modGameContext <= 0)
        return luaL_error(L, "workbench.place: only from on_tick, an observer or a hook");
    if (!lua_isnoneornil(L, 2))
        luaL_checktype(L, 2, LUA_TTABLE);
    return wbTableCall(L, "wb_place", 0, lua_isnoneornil(L, 2) ? 0 : 2, item);
}
int luaWbPlacementSave(lua_State* L) {
    return wbTableCall(L, "wb_placement_save", 0, 0, "");
}
int luaWbPlacementLoad(lua_State* L) {
    return wbTableCall(L, "wb_placement_load", 0, 0, "");
}
// workbench.placement_preview(h) -> the placement: colossus h placed at the spawn spot, facing its way
int luaWbPlacementPreview(lua_State* L) {
    const int h = handleArg(L, 1);
    if (g_modGameContext <= 0)
        return luaL_error(L, "workbench.placement_preview: only from on_tick, an observer or a hook");
    return wbTableCall(L, "wb_placement_preview", h, 0, "");
}
// workbench.camera([pose]) -> the free camera's pose {x, y, z, yaw, pitch (degrees), on}
int luaWbCamera(lua_State* L) {
    if (!lua_isnoneornil(L, 1))
        luaL_checktype(L, 1, LUA_TTABLE);
    return wbTableCall(L, "wb_camera", 0, lua_isnoneornil(L, 1) ? 0 : 1, "");
}
// workbench.director([tbl]) -> the cut being edited
int luaWbDirector(lua_State* L) {
    if (!lua_isnoneornil(L, 1))
        luaL_checktype(L, 1, LUA_TTABLE);
    return wbTableCall(L, "wb_director", 0, lua_isnoneornil(L, 1) ? 0 : 1, "");
}
// workbench.director_key([spec]) -> the cut; a key from the free camera, or the one spec gives
int luaWbDirectorKey(lua_State* L) {
    if (!lua_isnoneornil(L, 1))
        luaL_checktype(L, 1, LUA_TTABLE);
    if (g_modGameContext <= 0)
        return luaL_error(L, "workbench.director_key: only from on_tick, an observer or a hook");
    return wbTableCall(L, "wb_director_key", 0, lua_isnoneornil(L, 1) ? 0 : 1, "");
}
int luaWbDirectorDelete(lua_State* L) {
    const lua_Integer i = luaL_checkinteger(L, 1);
    char extra[24];
    std::snprintf(extra, sizeof extra, "%lld", static_cast<long long>(i));
    return wbTableCall(L, "wb_director_delete", 0, 0, extra);
}
// workbench.director_scrub(t) -> {t, at, look, fov}: the cut's pose at t, the free camera put there
int luaWbDirectorScrub(lua_State* L) {
    const double t = luaL_checknumber(L, 1);
    if (g_modGameContext <= 0)
        return luaL_error(L, "workbench.director_scrub: only from on_tick, an observer or a hook");
    char extra[48];
    std::snprintf(extra, sizeof extra, "%.6f", t);
    return wbTableCall(L, "wb_director_scrub", 0, 0, extra);
}
int luaWbDirectorSave(lua_State* L) {
    return wbTableCall(L, "wb_director_save", 0, 0, "");
}
int luaWbDirectorLoad(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    char extra[64];
    std::snprintf(extra, sizeof extra, "%s", name);
    return wbTableCall(L, "wb_director_load", 0, 0, extra);
}

// ---- trigger zones: a circle on the map; on_trigger callbacks run when the player walks into one

struct Zone {
    std::string name;
    double x = 0, z = 0, r = 0, yMin = -1e30, yMax = 1e30;
    bool inside = false;
};
std::map<lua_State*, std::vector<Zone>>& zones() {
    static std::map<lua_State*, std::vector<Zone>> m;
    return m;
}

// colossus.trigger(name [, {x =, z =, r = [, y_min =] [, y_max =]}]): watch (or with no zone, stop watching) a zone
int luaTrigger(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (!lua_isnoneornil(L, 2))
        luaL_checktype(L, 2, LUA_TTABLE);
    Zone z;
    if (!lua_isnoneornil(L, 2)) {
        const char* const keys[5] = {"x", "z", "r", "y_min", "y_max"};
        double* const out[5] = {&z.x, &z.z, &z.r, &z.yMin, &z.yMax};
        for (int k = 0; k < 5; ++k) {
            lua_getfield(L, 2, keys[k]);
            if (lua_isnumber(L, -1))
                *out[k] = lua_tonumber(L, -1);
            else if (k < 3 || !lua_isnil(L, -1))
                return luaL_error(L, "colossus.trigger: field '%s' must be a number", keys[k]);
            lua_pop(L, 1);
        }
        if (!(z.r > 0))
            return luaL_error(L, "colossus.trigger: r must be above 0");
    }
    // Kept by the mod's main state (a call from a coroutine names the coroutine).
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
    lua_State* const main = lua_tothread(L, -1);
    lua_pop(L, 1);
    std::vector<Zone>& list = zones()[main != nullptr ? main : L];
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].name == name) {
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    if (!lua_isnoneornil(L, 2)) {
        z.name = name;
        list.push_back(z);
    }
    return 0;
}
int luaOnTrigger(lua_State* L) {
    return addCallback(L, "aom.colossus.trigger");
}
// upvalue: the zone's name. Calls each on_trigger callback with it.
int luaRunTrigger(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "aom.colossus.trigger");
    if (!lua_istable(L, -1))
        return 0;
    const lua_Integer n = luaL_len(L, -1);
    for (lua_Integer k = 1; k <= n; ++k) {
        lua_rawgeti(L, -1, k);
        lua_pushvalue(L, lua_upvalueindex(1));
        lua_call(L, 1, 0);
    }
    return 0;
}
void tickZones() {
    bool any = false;
    for (const auto& kv : zones())
        any = any || !kv.second.empty();
    if (!any)
        return;
    Pod p;
    std::snprintf(p.op, sizeof p.op, "player");
    if (!runPod(p) || p.nout < 3)
        return;
    const double px = p.out[0], py = p.out[1], pz = p.out[2];
    for (lua_State* L : std::vector<lua_State*>(states())) {
        auto it = zones().find(L);
        if (it == zones().end() || modStateBusyElsewhere(L))
            continue;
        std::vector<std::string> entered;
        for (Zone& z : it->second) {
            const double dx = px - z.x, dz = pz - z.z;
            const bool in = dx * dx + dz * dz <= z.r * z.r && py >= z.yMin && py <= z.yMax;
            if (in && !z.inside)
                entered.push_back(z.name);
            z.inside = in;
        }
        for (const std::string& name : entered) {
            lua_pushlstring(L, name.data(), name.size());
            lua_pushcclosure(L, luaRunTrigger, 1);
            std::string err;
            ++g_modGameContext;
            const bool ok = modCallProtected(L, 0, 0, err);
            --g_modGameContext;
            if (!ok)
                modReportError(L, "colossus.on_trigger", err);
        }
    }
}

// ------------------------------------------------ world and map

// The world and map calls: op wd_<name>, the mod's id first in str. Raises outside the game's context.
void beginWorld(lua_State* L, Pod& p, const char* table, const char* fn, const char* op = nullptr) {
    std::snprintf(p.op, sizeof p.op, "wd_%s", op != nullptr ? op : fn);
    std::snprintf(p.label, sizeof p.label, "%s.%s", table, fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "%s.%s: only from on_tick, an observer or a hook", table, fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
double numAt(lua_State* L, int t, int i, const char* key, double def) {
    lua_rawgeti(L, t, i);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_getfield(L, t, key);
    }
    const double v = lua_isnil(L, -1) ? def : luaL_checknumber(L, -1);
    lua_pop(L, 1);
    return v;
}

// world.sword_target(nil | {x, y, z} | colossus handle | {colossus = h, up = n})
int luaWorldSwordTarget(lua_State* L) {
    Pod p;
    beginWorld(L, p, "world", "sword_target");
    if (lua_isnoneornil(L, 1)) {
        addNum(p, 0);
    } else if (lua_isinteger(L, 1)) {
        addNum(p, 2);
        addNum(p, static_cast<double>(lua_tointeger(L, 1)));
        addNum(p, 0);
    } else {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_getfield(L, 1, "colossus");
        const bool isColossus = !lua_isnil(L, -1);
        const lua_Integer h = isColossus ? luaL_checkinteger(L, -1) : 0;
        lua_pop(L, 1);
        if (isColossus) {
            addNum(p, 2);
            addNum(p, static_cast<double>(h));
            addNum(p, optField(L, 1, "up", 0.0));
        } else {
            addNum(p, 1);
            addNum(p, numAt(L, 1, 1, "x", 0.0));
            addNum(p, numAt(L, 1, 2, "y", 0.0));
            addNum(p, numAt(L, 1, 3, "z", 0.0));
        }
    }
    return callAndPush(L, p, 0);
}

// world.sword_state() -> {target, x, y, z, calls, pointing_calls, angle, pointing, hoisting, owner}
int luaWorldSwordState(lua_State* L) {
    Pod p;
    beginWorld(L, p, "world", "sword_state");
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, 0, 10);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    lua_setfield(L, -2, "target");
    static const char* const kKeys[] = {nullptr, "x", "y", "z", "calls", "pointing_calls", "angle"};
    for (int i = 1; i < 7 && i < p.nout; ++i) {
        lua_pushnumber(L, p.out[i]);
        lua_setfield(L, -2, kKeys[i]);
    }
    lua_pushboolean(L, p.nout > 6 && p.out[6] < 0.01);
    lua_setfield(L, -2, "pointing");
    lua_pushboolean(L, p.nout > 7 && p.out[7] != 0);
    lua_setfield(L, -2, "hoisting");
    if (p.nout > 11) {
        lua_createtable(L, 3, 0);
        for (int k = 0; k < 3; ++k) {
            lua_pushnumber(L, p.out[9 + k]);
            lua_rawseti(L, -2, k + 1);
        }
        lua_setfield(L, -2, "from");
    }
    if (p.outStr[0] != 0)
        lua_pushstring(L, p.outStr);
    else
        lua_pushnil(L);
    lua_setfield(L, -2, "owner");
    return 1;
}

// map.marker{id, x, y, z | pos = {x, y, z} | colossus = h, kind = "colossus", icon = 1, label = "", color =
// 0xFFFFFF, scale = 1, pulse = false}
int luaMapMarker(lua_State* L) {
    Pod p;
    beginWorld(L, p, "map", "marker");
    luaL_checktype(L, 1, LUA_TTABLE);
    char id[72] = {}, kind[24] = {}, label[136] = {};
    lua_getfield(L, 1, "id");
    const char* s = luaL_checkstring(L, -1);
    if (std::strlen(s) == 0 || std::strlen(s) > 64 || std::strchr(s, '\x1f') != nullptr)
        return luaL_error(L, "map.marker: id must be 1 to 64 bytes");
    std::snprintf(id, sizeof id, "%s", s);
    lua_pop(L, 1);
    lua_getfield(L, 1, "kind");
    std::snprintf(kind, sizeof kind, "%s", lua_isnil(L, -1) ? "colossus" : luaL_checkstring(L, -1));
    lua_pop(L, 1);
    lua_getfield(L, 1, "label");
    if (!lua_isnil(L, -1)) {
        s = luaL_checkstring(L, -1);
        if (std::strlen(s) > 128 || std::strchr(s, '\x1f') != nullptr)
            return luaL_error(L, "map.marker: label is at most 128 bytes");
        std::snprintf(label, sizeof label, "%s", s);
    }
    lua_pop(L, 1);
    double x = optField(L, 1, "x", 0.0), y = optField(L, 1, "y", 0.0), z = optField(L, 1, "z", 0.0);
    lua_getfield(L, 1, "pos");
    if (lua_istable(L, -1)) {
        const int t = lua_gettop(L);
        x = numAt(L, t, 1, "x", 0.0);
        y = numAt(L, t, 2, "y", 0.0);
        z = numAt(L, t, 3, "z", 0.0);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "colossus");
    const double handle = lua_isnil(L, -1) ? 0.0 : static_cast<double>(luaL_checkinteger(L, -1));
    lua_pop(L, 1);
    appendStr(p, "\x1f");
    appendStr(p, id);
    appendStr(p, "\x1f");
    appendStr(p, kind);
    appendStr(p, "\x1f");
    appendStr(p, label);
    for (double v : {x, y, z, optField(L, 1, "icon", 1.0), optField(L, 1, "color", 16777215.0),
                     optField(L, 1, "scale", 1.0), optBool(L, 1, "pulse", false) ? 1.0 : 0.0, handle})
        addNum(p, v);
    return callAndPush(L, p, 0);
}

// map.remove([id]) -> how many went: that marker, or all of this mod's
int luaMapRemove(lua_State* L) {
    Pod p;
    beginWorld(L, p, "map", "remove", "marker_remove");
    if (!lua_isnoneornil(L, 1)) {
        appendStr(p, "\x1f");
        appendStr(p, luaL_checkstring(L, 1));
    }
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// map.markers() -> {{id, drawn}, ...}: this mod's markers and the map frames each was drawn on
int luaMapMarkers(lua_State* L) {
    Pod p;
    beginWorld(L, p, "map", "markers");
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout, 0);
    const char* at = p.outStr;
    for (int i = 0; i < p.nout; ++i) {
        const char* bar = std::strchr(at, '\x1f');
        const std::size_t n = bar != nullptr ? static_cast<std::size_t>(bar - at) : std::strlen(at);
        lua_createtable(L, 0, 2);
        lua_pushlstring(L, at, n);
        lua_setfield(L, -2, "id");
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_setfield(L, -2, "drawn");
        lua_rawseti(L, -2, i + 1);
        at = bar != nullptr ? bar + 1 : at + n;
    }
    return 1;
}

// ------------------------------------------------ terrain

void beginTerrain(lua_State* L, Pod& p, const char* fn) {
    std::snprintf(p.op, sizeof p.op, "tr_%s", fn);
    std::snprintf(p.label, sizeof p.label, "terrain.%s", fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "terrain.%s: only from on_tick, an observer or a hook", fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
void addStr(lua_State* L, Pod& p, const char* s, const char* what) {
    const std::size_t have = std::strlen(p.str), n = std::strlen(s);
    if (std::strchr(s, '\x1f') != nullptr || have + 1 + n >= sizeof p.str)
        luaL_error(L, "%s is too long", what);
    p.str[have] = '\x1f';
    std::memcpy(p.str + have + 1, s, n + 1);
}

// terrain.watch(on)
int luaTerrainWatch(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "watch");
    addNum(p, lua_toboolean(L, 1) ? 1 : 0);
    return callAndPush(L, p, 0);
}

// terrain.replace{x, z, group, model = nil, collision = nil, layers = nil}
int luaTerrainReplace(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "replace");
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "group");
    const char* g = lua_tostring(L, -1);
    if (g == nullptr)
        return luaL_error(L, "terrain.replace: field 'group' must be an asset group's name");
    std::string mod = modKeyOf(L), name = g;
    lua_pop(L, 1);
    if (const std::size_t slash = name.find('/'); slash != std::string::npos) {
        mod = name.substr(0, slash);
        name = name.substr(slash + 1);
    }
    addStr(L, p, mod.c_str(), "terrain.replace: group");
    addStr(L, p, name.c_str(), "terrain.replace: group");
    for (const char* key : {"model", "collision"}) {
        lua_getfield(L, 1, key);
        const char* s = lua_isnil(L, -1) ? "" : lua_tostring(L, -1);
        if (s == nullptr)
            return luaL_error(L, "terrain.replace: field '%s' must be a name", key);
        addStr(L, p, s, key);
        lua_pop(L, 1);
    }
    for (const char* key : {"x", "z"}) {
        lua_getfield(L, 1, key);
        if (!lua_isinteger(L, -1))
            return luaL_error(L, "terrain.replace: field '%s' must be a chip number (0..59)", key);
        addNum(p, static_cast<double>(lua_tointeger(L, -1)));
        lua_pop(L, 1);
    }
    unsigned mask = 3;
    lua_getfield(L, 1, "layers");
    if (lua_istable(L, -1)) {
        mask = 0;
        const int n = static_cast<int>(lua_rawlen(L, -1));
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, -1, i);
            const lua_Integer l = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : -1;
            if (l != 0 && l != 1)
                return luaL_error(L, "terrain.replace: 'layers' lists 0 and/or 1");
            mask |= 1u << l;
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        return luaL_error(L, "terrain.replace: 'layers' must be a list such as {0, 1}");
    }
    lua_pop(L, 1);
    if (mask == 0)
        return luaL_error(L, "terrain.replace: 'layers' lists 0 and/or 1");
    addNum(p, mask);
    return callAndPush(L, p, 0);
}

// terrain.restore([x, z]) -> how many chips
int luaTerrainRestore(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "restore");
    if (!lua_isnoneornil(L, 1)) {
        addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
        const lua_Integer z = luaL_optinteger(L, 2, -1);
        if (z < 0)
            return luaL_error(L, "terrain.restore: give both x and z, or neither");
        addNum(p, static_cast<double>(z));
    }
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// terrain.chips() -> {{x, z, layers, ready, loads, unloads, resident, collision, carved}}
int luaTerrainChips(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "chips");
    if (!runPod(p))
        return fail(L, p);
    constexpr int kStride = 12;
    lua_createtable(L, p.nout / kStride, 0);
    for (int i = 0, k = 1; i + kStride <= p.nout; i += kStride, ++k) {
        const double* v = p.out + i;
        lua_createtable(L, 0, 9);
        lua_pushinteger(L, static_cast<lua_Integer>(v[0]));
        lua_setfield(L, -2, "x");
        lua_pushinteger(L, static_cast<lua_Integer>(v[1]));
        lua_setfield(L, -2, "z");
        lua_createtable(L, 2, 0);
        for (int l = 0, n = 1; l < 2; ++l)
            if ((static_cast<unsigned>(v[2]) >> l) & 1u) {
                lua_pushinteger(L, l);
                lua_rawseti(L, -2, n++);
            }
        lua_setfield(L, -2, "layers");
        lua_pushstring(L, v[3] > 0 ? "ready" : (v[3] < 0 ? "failed" : "loading"));
        lua_setfield(L, -2, "state");
        for (int pair = 0; pair < 3; ++pair) {
            static const char* const kKeys[] = {"loads", "unloads", "resident"};
            lua_createtable(L, 2, 0);
            for (int l = 0; l < 2; ++l) {
                if (pair == 2)
                    lua_pushboolean(L, v[8 + l] != 0);
                else
                    lua_pushinteger(L, static_cast<lua_Integer>(v[4 + 2 * pair + l]));
                lua_rawseti(L, -2, l + 1);
            }
            lua_setfield(L, -2, kKeys[pair]);
        }
        lua_pushboolean(L, v[10] != 0);
        lua_setfield(L, -2, "collision");
        lua_pushinteger(L, static_cast<lua_Integer>(v[11]));
        lua_setfield(L, -2, "carved");
        lua_rawseti(L, -2, k);
    }
    return 1;
}

// terrain.place{name, group, object, model = nil, x, y, z, yaw = 0, mode = "replace", chips = nil}
//   -> {x0, z0, x1, z1} (the chips it covers), in_grid
int luaTerrainPlace(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "place");
    luaL_checktype(L, 1, LUA_TTABLE);
    auto field = [&](const char* key, bool need) -> std::string {
        lua_getfield(L, 1, key);
        const char* s = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : nullptr;
        if (s == nullptr && (need || !lua_isnil(L, -1)))
            luaL_error(L, "terrain.place: field '%s' must be a name", key);
        std::string v = s != nullptr ? s : "";
        lua_pop(L, 1);
        return v;
    };
    const std::string name = field("name", true), g = field("group", true), object = field("object", true),
                      model = field("model", false), mode = field("mode", false);
    std::string mod = modKeyOf(L), group = g;
    if (const std::size_t slash = group.find('/'); slash != std::string::npos) {
        mod = group.substr(0, slash);
        group = group.substr(slash + 1);
    }
    if (!mode.empty() && mode != "replace" && mode != "add")
        return luaL_error(L, "terrain.place: 'mode' is \"replace\" or \"add\"");
    for (const std::string& s : {name, mod, group, model, object})
        addStr(L, p, s.c_str(), "terrain.place: a name");
    for (const char* key : {"x", "y", "z", "yaw"}) {
        lua_getfield(L, 1, key);
        if (!lua_isnumber(L, -1) && !(std::strcmp(key, "yaw") == 0 && lua_isnil(L, -1)))
            return luaL_error(L, "terrain.place: field '%s' must be a number", key);
        addNum(p, lua_isnil(L, -1) ? 0.0 : lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    addNum(p, mode == "add" ? 0 : 1);
    lua_getfield(L, 1, "chips");
    if (lua_istable(L, -1)) {
        if (lua_rawlen(L, -1) != 4)
            return luaL_error(L, "terrain.place: 'chips' is {x0, z0, x1, z1}");
        for (int i = 1; i <= 4; ++i) {
            lua_rawgeti(L, -1, i);
            if (!lua_isinteger(L, -1))
                return luaL_error(L, "terrain.place: 'chips' is {x0, z0, x1, z1}, chip numbers");
            addNum(p, static_cast<double>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        return luaL_error(L, "terrain.place: 'chips' is {x0, z0, x1, z1}");
    }
    lua_pop(L, 1);
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 5)
        return luaL_error(L, "terrain.place: no answer");
    lua_createtable(L, 4, 0);
    for (int i = 0; i < 4; ++i) {
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_rawseti(L, -2, i + 1);
    }
    lua_pushboolean(L, p.out[4] != 0);
    return 2;
}

// terrain.remove([name]) -> how many sets
int luaTerrainRemove(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "remove");
    if (!lua_isnoneornil(L, 1))
        addStr(L, p, luaL_checkstring(L, 1), "terrain.remove: name");
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// terrain.sets() -> {{name, state, error, chips, standing, placements, removals, loads, unloads, hidden, carved,
// resident, mode, reach}}
int luaTerrainSets(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "sets");
    if (!runPod(p))
        return fail(L, p);
    constexpr int kStride = 14;
    lua_createtable(L, p.nout / kStride, 0);
    const char* at = p.outStr;
    for (int i = 0, k = 1; i + kStride <= p.nout; i += kStride, ++k) {
        const double* v = p.out + i;
        const char* end = std::strchr(at, '\x1e');
        const std::string rec(at, end != nullptr ? static_cast<std::size_t>(end - at) : std::strlen(at));
        at = end != nullptr ? end + 1 : at + rec.size();
        const std::size_t b1 = rec.find('\x1f'), b2 = rec.find('\x1f', b1 + 1);
        lua_createtable(L, 0, 13);
        lua_pushstring(L, rec.substr(0, b1).c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L, rec.substr(b1 + 1, b2 - b1 - 1).c_str());
        lua_setfield(L, -2, "state");
        if (b2 != std::string::npos && b2 + 1 < rec.size()) {
            lua_pushstring(L, rec.substr(b2 + 1).c_str());
            lua_setfield(L, -2, "error");
        }
        lua_createtable(L, 4, 0);
        for (int j = 0; j < 4; ++j) {
            lua_pushinteger(L, static_cast<lua_Integer>(v[j]));
            lua_rawseti(L, -2, j + 1);
        }
        lua_setfield(L, -2, "chips");
        lua_pushboolean(L, v[4] != 0);
        lua_setfield(L, -2, "standing");
        static const char* const kKeys[] = {"placements", "removals", "loads",   "unloads",
                                            "hidden",     "carved",   "resident"};
        for (int j = 0; j < 7; ++j) {
            lua_pushinteger(L, static_cast<lua_Integer>(v[5 + j]));
            lua_setfield(L, -2, kKeys[j]);
        }
        lua_pushstring(L, v[12] != 0 ? "replace" : "add");
        lua_setfield(L, -2, "mode");
        lua_pushnumber(L, v[13]);
        lua_setfield(L, -2, "reach");
        lua_rawseti(L, -2, k);
    }
    return 1;
}

// terrain.ground(x, z[, top]) -> height, source ("set <name>", "chip <x>,<z>", "game"), or nil
int luaTerrainGround(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "ground");
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_optnumber(L, 3, 4000.0));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 1) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, p.out[0]);
    lua_pushstring(L, p.outStr);
    return 2;
}

// ------------------------------------------------ placed

void beginPlaced(lua_State* L, Pod& p, const char* fn) {
    std::snprintf(p.op, sizeof p.op, "po_%s", fn);
    std::snprintf(p.label, sizeof p.label, "placed.%s", fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "placed.%s: only from on_tick, an observer or a hook", fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
// An id "<stage>#<row>" (a game's row) into the stage and row.
void placedId(lua_State* L, Pod& p, int idx, const char* fn) {
    const std::string id = luaL_checkstring(L, idx);
    const std::size_t hash = id.rfind('#');
    if (hash == std::string::npos || hash == 0 || hash + 1 >= id.size())
        luaL_error(L, "placed.%s: '%s' is not a game object's id (placed.near lists them)", fn, id.c_str());
    addStr(L, p, id.substr(0, hash).c_str(), "id");
    addNum(p, std::strtod(id.c_str() + hash + 1, nullptr));
}

// placed.watch(on)
int luaPlacedWatch(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "watch");
    addNum(p, lua_toboolean(L, 1) ? 1 : 0);
    return callAndPush(L, p, 0);
}

// placed.near(x, z[, radius]) -> {{id, object, kind, def, part, x, y, z, hidden, moved, added, resident, breakable,
// broken, script, shown, story_flag}, ...}, more
int luaPlacedNear(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "near");
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_optnumber(L, 3, 150.0));
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout / 5, 0);
    const char* at = p.outStr;
    for (int i = 0, k = 1; i + 5 <= p.nout; i += 5, ++k) {
        const char* end = std::strchr(at, '\x1e');
        const std::string rec(at, end != nullptr ? static_cast<std::size_t>(end - at) : std::strlen(at));
        at = end != nullptr ? end + 1 : at + rec.size();
        lua_createtable(L, 0, 12);
        std::size_t from = 0;
        for (const char* key : {"id", "object", "kind", "def", "part"}) {
            const std::size_t bar = rec.find('\x1f', from);
            lua_pushstring(L, rec.substr(from, bar == std::string::npos ? std::string::npos : bar - from).c_str());
            lua_setfield(L, -2, key);
            from = bar == std::string::npos ? rec.size() : bar + 1;
        }
        const double* v = p.out + i;
        lua_pushnumber(L, v[0]);
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, v[1]);
        lua_setfield(L, -2, "y");
        lua_pushnumber(L, v[2]);
        lua_setfield(L, -2, "z");
        const unsigned f = static_cast<unsigned>(v[4]);
        const char* const kFlags[] = {"hidden", "moved",  "added", "resident",  "breakable",
                                      "broken", "script", "shown", "story_flag"};
        for (int b = 0; b < 9; ++b) {
            lua_pushboolean(L, (f >> b) & 1u);
            lua_setfield(L, -2, kFlags[b]);
        }
        lua_rawseti(L, -2, k);
    }
    lua_pushboolean(L, std::strchr(p.outStr, '\x1d') != nullptr);
    return 2;
}

// placed.hide(id)
int luaPlacedHide(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "hide");
    placedId(L, p, 1, "hide");
    return callAndPush(L, p, 0);
}

// placed.move(id, {x, y, z, rot = {x, y, z}})
int luaPlacedMove(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "move");
    placedId(L, p, 1, "move");
    luaL_checktype(L, 2, LUA_TTABLE);
    for (const char* key : {"x", "y", "z"}) {
        lua_getfield(L, 2, key);
        if (!lua_isnumber(L, -1))
            return luaL_error(L, "placed.move: field '%s' must be a number", key);
        addNum(p, lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    lua_getfield(L, 2, "rot");
    if (lua_istable(L, -1)) {
        for (int i = 1; i <= 3; ++i) {
            lua_rawgeti(L, -1, i);
            addNum(p, luaL_optnumber(L, -1, 0.0));
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        return luaL_error(L, "placed.move: 'rot' must be {x, y, z} in degrees");
    }
    lua_pop(L, 1);
    return callAndPush(L, p, 0);
}

// A list of the player's attack kinds into the host's mask (mod_placed_backend.h kAttack*); nil is none.
unsigned attackKinds(lua_State* L, int idx, const char* what) {
    if (lua_isnoneornil(L, idx))
        return 0;
    if (!lua_istable(L, idx))
        luaL_error(L, "%s must be a list of the player's attacks, such as {\"sword\"}", what);
    const int at = lua_absindex(L, idx);
    unsigned m = 0;
    for (lua_Integer i = 1;; ++i) {
        lua_rawgeti(L, at, i);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            return m;
        }
        const char* k = lua_tostring(L, -1);
        const std::string s = k != nullptr ? k : "";
        lua_pop(L, 1);
        if (s == "sword")
            m |= 1u;
        else if (s == "arrow")
            m |= 2u;
        else
            luaL_error(L, "%s: '%s' is not an attack a ruin can take (\"sword\", \"arrow\")", what, s.c_str());
    }
}

// placed.add{object, part = nil, index = 1, stage = nil, group = nil, x, y, z, rot = {x, y, z}, scale = 1,
// broken = false, breaks_by = nil} -> id
int luaPlacedAdd(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "add");
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "object");
    const char* o = lua_tostring(L, -1);
    if (o == nullptr)
        return luaL_error(L, "placed.add: field 'object' must be an object's name");
    addStr(L, p, o, "placed.add: object");
    lua_pop(L, 1);
    lua_getfield(L, 1, "part");
    const char* part = lua_isnil(L, -1) ? "" : lua_tostring(L, -1);
    if (part == nullptr)
        return luaL_error(L, "placed.add: field 'part' must be a name");
    addStr(L, p, part, "placed.add: part");
    lua_pop(L, 1);
    std::string mod, group;
    lua_getfield(L, 1, "group");
    if (!lua_isnil(L, -1)) {
        const char* g = lua_tostring(L, -1);
        if (g == nullptr)
            return luaL_error(L, "placed.add: field 'group' must be an asset group's name");
        group = g;
        mod = modKeyOf(L);
        if (const std::size_t slash = group.find('/'); slash != std::string::npos) {
            mod = group.substr(0, slash);
            group = group.substr(slash + 1);
        }
    }
    lua_pop(L, 1);
    addStr(L, p, mod.c_str(), "placed.add: group");
    addStr(L, p, group.c_str(), "placed.add: group");
    lua_getfield(L, 1, "stage");
    const bool stageNamed = lua_type(L, -1) == LUA_TSTRING;
    addStr(L, p, stageNamed ? lua_tostring(L, -1) : "", "placed.add: stage");
    lua_pop(L, 1);
    lua_getfield(L, 1, "companions");
    addStr(L, p, lua_toboolean(L, -1) ? "1" : "0", "placed.add: companions");
    lua_pop(L, 1);
    for (const char* key : {"x", "y", "z"}) {
        lua_getfield(L, 1, key);
        if (!lua_isnumber(L, -1))
            return luaL_error(L, "placed.add: field '%s' must be a number", key);
        addNum(p, lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    double rot[3] = {0, 0, 0};
    lua_getfield(L, 1, "rot");
    if (lua_istable(L, -1)) {
        for (int i = 1; i <= 3; ++i) {
            lua_rawgeti(L, -1, i);
            rot[i - 1] = luaL_optnumber(L, -1, 0.0);
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        return luaL_error(L, "placed.add: 'rot' must be {x, y, z} in degrees");
    }
    lua_pop(L, 1);
    for (double r : rot)
        addNum(p, r);
    lua_getfield(L, 1, "scale");
    addNum(p, luaL_optnumber(L, -1, 1.0));
    lua_pop(L, 1);
    lua_getfield(L, 1, "index");
    addNum(p, static_cast<double>(luaL_optinteger(L, -1, 1) - 1));
    lua_pop(L, 1);
    lua_getfield(L, 1, "stage");
    if (!lua_isnil(L, -1) && !lua_isinteger(L, -1) && !stageNamed)
        return luaL_error(L, "placed.add: field 'stage' must be a stage number or name");
    addNum(p, stageNamed ? -1.0 : static_cast<double>(luaL_optinteger(L, -1, -1)));
    lua_pop(L, 1);
    lua_getfield(L, 1, "broken");
    addNum(p, lua_toboolean(L, -1) ? 1 : 0);
    lua_pop(L, 1);
    lua_getfield(L, 1, "breaks_by");
    const unsigned kinds = attackKinds(L, -1, "placed.add: field 'breaks_by'");
    lua_pop(L, 1);
    if (!runPod(p))
        return fail(L, p);
    const std::string id = p.outStr;
    if (kinds != 0) {
        Pod b;
        beginPlaced(L, b, "breaks_by");
        addStr(L, b, id.c_str(), "placed.add: id");
        addNum(b, kinds);
        if (!runPod(b))
            return fail(L, b);
    }
    lua_pushstring(L, id.c_str());
    return 1;
}

// placed.breaks_by(id, kinds) with kinds of {"sword", "arrow"}; nil or {} lets the player's attacks
// break it no more
int luaPlacedBreaksBy(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "breaks_by");
    addStr(L, p, luaL_checkstring(L, 1), "placed.breaks_by: id");
    addNum(p, attackKinds(L, 2, "placed.breaks_by: kinds"));
    return callAndPush(L, p, 0);
}

// placed.destruct(id[, {instant = false, radius = 1}]) -> true the first time, false when it was broken already; and
// a note when the fall could not play and the ruin was broken at once instead
int luaPlacedDestruct(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "destruct");
    addStr(L, p, luaL_checkstring(L, 1), "placed.destruct: id");
    bool instant = false;
    double radius = 1.0;
    if (lua_istable(L, 2)) {
        lua_getfield(L, 2, "instant");
        instant = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        lua_getfield(L, 2, "radius");
        radius = luaL_optnumber(L, -1, 1.0);
        lua_pop(L, 1);
    } else if (!lua_isnoneornil(L, 2)) {
        return luaL_error(L, "placed.destruct: the second argument is {instant = true|false, radius = number}");
    }
    addNum(p, instant ? 1 : 0);
    addNum(p, radius);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    if (p.outStr[0] == '\0')
        return 1;
    lua_pushstring(L, p.outStr);
    return 2;
}

// placed.apply(changes) -> ids, errors: each change of the list made by the call it names (placed.add for an entry with
// `object`; placed.hide, placed.move and placed.destruct{instant = true} for one of the game's by `id`); ids and
// errors by the list's index
int luaPlacedApply(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    if (g_modGameContext <= 0)
        return luaL_error(L, "placed.apply: only from on_tick, an observer or a hook");
    lua_settop(L, 1);
    lua_newtable(L);  // 2: ids
    lua_newtable(L);  // 3: errors
    const lua_Integer n = luaL_len(L, 1);
    for (lua_Integer i = 1; i <= n; ++i) {
        lua_rawgeti(L, 1, i);
        const int e = lua_gettop(L);
        auto failed = [&](const char* why) {
            lua_pushstring(L, why);
            lua_rawseti(L, 3, i);
            lua_settop(L, 3);
        };
        if (!lua_istable(L, e)) {
            failed("a change is a table");
            continue;
        }
        lua_getfield(L, e, "id");
        const bool hasId = lua_type(L, -1) == LUA_TSTRING;
        lua_getfield(L, e, "object");
        const bool hasObject = lua_type(L, -1) == LUA_TSTRING;
        lua_getfield(L, e, "hide");
        const bool hide = lua_toboolean(L, -1) != 0;
        lua_getfield(L, e, "broken");
        const bool broken = lua_toboolean(L, -1) != 0;
        lua_getfield(L, e, "x");
        const bool hasPos = lua_isnumber(L, -1) != 0;
        lua_pop(L, 5);
        if (hasId == hasObject) {
            failed("a change has an id (one of the game's objects) or an object (one to add)");
            continue;
        }
        // the calls in order: the function, and what follows the id (the entry, or {instant = true})
        struct Step {
            lua_CFunction fn;
            bool entry, instant;
        };
        Step steps[2] = {};
        int count = 0;
        if (hasObject)
            steps[count++] = {&luaPlacedAdd, true, false};
        else if (hide)
            steps[count++] = {&luaPlacedHide, false, false};
        else {
            if (hasPos)
                steps[count++] = {&luaPlacedMove, true, false};
            if (broken)
                steps[count++] = {&luaPlacedDestruct, false, true};
        }
        if (count == 0) {
            failed("the change names nothing to do: hide, x, y and z, or broken");
            continue;
        }
        bool ok = true;
        for (int s = 0; s < count && ok; ++s) {
            lua_pushcfunction(L, steps[s].fn);
            int args = 1;
            if (hasObject) {
                lua_pushvalue(L, e);
            } else {
                lua_getfield(L, e, "id");
                if (steps[s].entry) {
                    lua_pushvalue(L, e);
                    ++args;
                } else if (steps[s].instant) {
                    lua_createtable(L, 0, 1);
                    lua_pushboolean(L, 1);
                    lua_setfield(L, -2, "instant");
                    ++args;
                }
            }
            if (lua_pcall(L, args, 1, 0) != LUA_OK) {
                lua_rawseti(L, 3, i);
                ok = false;
            } else if (hasObject) {
                lua_rawseti(L, 2, i);
            } else {
                lua_pop(L, 1);
            }
        }
        if (ok && hasId) {
            lua_getfield(L, e, "id");
            lua_rawseti(L, 2, i);
        }
        lua_settop(L, 3);
    }
    return 2;
}

// ---------------------------------------------------------------- effect: particle effects of a mod's own
// (gamecore/boss/mod_effect_backend.h). The field keys in the order effect.info reports them (fx::kFields).
const char* const kFxFields[] = {
    "count",          "endless",        "rate",           "rate_random",    "life",
    "life_random",    "fade_in",        "fade_in_random", "fade_out",       "fade_out_random",
    "speed",          "speed_random",   "accel",          "drag",           "spread",
    "gravity",        "gravity_random", "size",           "size_random",    "grow",
    "grow_random",    "grow_accel",     "color_r",        "color_g",        "color_b",
    "color_r_random", "color_g_random", "color_b_random", "color_r_change", "color_g_change",
    "color_b_change", "alpha",          "alpha_random",   "spin",           "spin_random",
    "blend",          "attach",         "orient",         "texture_slot"};
constexpr int kFxFieldCount = static_cast<int>(sizeof kFxFields / sizeof kFxFields[0]);

void beginEffect(lua_State* L, Pod& p, const char* fn) {
    std::snprintf(p.op, sizeof p.op, "fx_%s", fn);
    std::snprintf(p.label, sizeof p.label, "effect.%s", fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "effect.%s: only from on_tick, an observer or a hook", fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
bool fxIsField(const std::string& k) {
    for (const char* f : kFxFields)
        if (k == f && k != "texture_slot")
            return true;
    return false;
}
// One emitter's overrides (the table at idx) into the pod: "key" or "<emitter>:key" strings, their values as numbers.
void fxSets(lua_State* L, Pod& p, int idx, int emitter) {
    const std::string pre = emitter > 0 ? std::to_string(emitter) + ":" : "";
    auto put = [&](const std::string& key, double v) {
        addStr(L, p, (pre + key).c_str(), "effect.define: fields");
        addNum(p, v);
    };
    lua_pushnil(L);
    while (lua_next(L, idx) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            lua_pop(L, 1);
            continue;
        }
        const std::string k = lua_tostring(L, -2);
        if (k == "base" || k == "texture" || k == "max_live" || k == "emitters") {
            if (emitter > 0)
                luaL_error(L, "effect.define: '%s' belongs to the whole effect, not to emitters[%d]", k.c_str(),
                           emitter);
        } else if (k == "color" || k == "color_change") {
            if (!lua_istable(L, -1))
                luaL_error(L, "effect.define: '%s' is {r, g, b}", k.c_str());
            const char* const ch[] = {"r", "g", "b"};
            for (int i = 0; i < 3; ++i) {
                lua_rawgeti(L, -1, i + 1);
                if (lua_isnil(L, -1)) {
                    lua_pop(L, 1);
                    lua_getfield(L, -1, ch[i]);
                }
                if (!lua_isnil(L, -1))
                    put(std::string("color_") + ch[i] + (k == "color" ? "" : "_change"), luaL_checknumber(L, -1));
                lua_pop(L, 1);
            }
        } else if (k == "color_random") {
            for (const char* ch : {"r", "g", "b"})
                put(std::string("color_") + ch + "_random", luaL_checknumber(L, -1));
        } else if (k == "endless") {
            put(k, lua_toboolean(L, -1) ? 1 : 0);
        } else if (fxIsField(k)) {
            put(k, luaL_checknumber(L, -1));
        } else {
            luaL_error(L, "effect.define: no effect field '%s'", k.c_str());
        }
        lua_pop(L, 1);
    }
}

// effect.define(name, {base = "ROW", texture = nil, max_live = nil, <field> = v, ..., emitters = {{...}, ...}})
// -> true | false, why (the definition is kept either way; false when its base is not loaded now)
int luaEffectDefine(lua_State* L) {
    Pod p;
    beginEffect(L, p, "define");
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    addStr(L, p, name, "effect.define: name");
    lua_getfield(L, 2, "base");
    const char* base = lua_tostring(L, -1);
    if (base == nullptr)
        return luaL_error(L, "effect.define: field 'base' must name a game particle row (\"ROW\" or \"SHEET/ROW\")");
    addStr(L, p, base, "effect.define: base");
    lua_pop(L, 1);
    lua_getfield(L, 2, "texture");
    const char* tex = lua_isnil(L, -1) ? "" : lua_tostring(L, -1);
    if (tex == nullptr)
        return luaL_error(L, "effect.define: field 'texture' must be a texture's name");
    addStr(L, p, tex, "effect.define: texture");
    lua_pop(L, 1);
    lua_getfield(L, 2, "max_live");
    addNum(p, lua_isnil(L, -1) ? -1.0 : static_cast<double>(luaL_checkinteger(L, -1)));
    lua_pop(L, 1);
    fxSets(L, p, 2, 0);
    lua_getfield(L, 2, "emitters");
    if (lua_istable(L, -1)) {
        const int t = lua_gettop(L);
        const int n = static_cast<int>(lua_rawlen(L, t));
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, t, i);
            if (lua_istable(L, -1))
                fxSets(L, p, lua_gettop(L), i);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    if (p.outStr[0] == '\0')
        return 1;
    lua_pushstring(L, p.outStr);
    return 2;
}

// effect.forget(name) -> how many definitions dropped
int luaEffectForget(lua_State* L) {
    Pod p;
    beginEffect(L, p, "forget_one");
    addStr(L, p, luaL_checkstring(L, 1), "effect.forget: name");
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

bool fxNum3(lua_State* L, int t, const char* key, double out[3]) {
    lua_getfield(L, t, key);
    const bool have = lua_istable(L, -1);
    for (int k = 0; k < 3; ++k) {
        out[k] = 0.0;
        if (have) {
            lua_rawgeti(L, -1, k + 1);
            out[k] = luaL_checknumber(L, -1);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    return have;
}

// effect.play(name, {world = {x, y, z}} | {player = true, node = -2, at = {x, y, z}} | {colossus = h, node = -2,
// at = {x, y, z}}, yaw = 0) -> id, x, y, z | nil, why
int luaEffectPlay(lua_State* L) {
    Pod p;
    beginEffect(L, p, "play");
    addStr(L, p, luaL_checkstring(L, 1), "effect.play: name");
    luaL_checktype(L, 2, LUA_TTABLE);
    double xyz[3];
    int where = 0;
    double handle = 0, node = -2;
    if (!fxNum3(L, 2, "world", xyz)) {
        lua_getfield(L, 2, "player");
        const bool player = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        lua_getfield(L, 2, "colossus");
        const bool coloss = lua_isinteger(L, -1) != 0;
        handle = coloss ? static_cast<double>(lua_tointeger(L, -1)) : 0.0;
        lua_pop(L, 1);
        if (!player && !coloss)
            return luaL_error(L, "effect.play: give world = {x, y, z}, player = true or colossus = h");
        where = player ? 1 : 2;
        lua_getfield(L, 2, "node");
        node = lua_isnil(L, -1) ? -2.0 : static_cast<double>(luaL_checkinteger(L, -1));
        lua_pop(L, 1);
        fxNum3(L, 2, "at", xyz);
    }
    addNum(p, where);
    addNum(p, handle);
    addNum(p, node);
    for (double v : xyz)
        addNum(p, v);
    lua_getfield(L, 2, "yaw");
    addNum(p, luaL_optnumber(L, -1, 0.0));
    lua_pop(L, 1);
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 4 || p.out[0] == 0) {
        lua_pushnil(L);
        lua_pushstring(L, p.outStr);
        return 2;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    for (int i = 1; i < 4; ++i)
        lua_pushnumber(L, p.out[i]);
    return 4;
}

// effect.stop(id[, now]) -> whether its emitter was still up
int luaEffectStop(lua_State* L) {
    Pod p;
    beginEffect(L, p, "stop");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    addNum(p, lua_toboolean(L, 2) ? 1 : 0);
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    return 1;
}

void fxSetNum(lua_State* L, const char* k, double v) {
    lua_pushnumber(L, v);
    lua_setfield(L, -2, k);
}

// effect.state(id) -> {alive, emitters, live, spawned, finished, record, free_particles, records_seen, records_free,
// records_reused, particles = {{life, age, size, color = {r, g, b}, alpha, pos = {x, y, z}}, ...}}
int luaEffectState(lua_State* L) {
    Pod p;
    beginEffect(L, p, "state");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 10)
        return luaL_error(L, "effect.state: bad reply");
    lua_createtable(L, 0, 11);
    lua_pushboolean(L, p.out[0] != 0);
    lua_setfield(L, -2, "alive");
    const char* const keys[] = {"emitters",       "live",         "spawned",      "finished",      "record",
                                "free_particles", "records_seen", "records_free", "records_reused"};
    for (int i = 0; i < 9; ++i)
        fxSetNum(L, keys[i], p.out[i + 1]);
    lua_newtable(L);
    for (int i = 10, n = 1; i + 10 <= p.nout; i += 10, ++n) {
        lua_createtable(L, 0, 6);
        fxSetNum(L, "life", p.out[i]);
        fxSetNum(L, "age", p.out[i + 1]);
        fxSetNum(L, "size", p.out[i + 2]);
        lua_createtable(L, 3, 0);
        for (int k = 0; k < 3; ++k) {
            lua_pushnumber(L, p.out[i + 3 + k]);
            lua_rawseti(L, -2, k + 1);
        }
        lua_setfield(L, -2, "color");
        fxSetNum(L, "alpha", p.out[i + 6]);
        lua_createtable(L, 3, 0);
        for (int k = 0; k < 3; ++k) {
            lua_pushnumber(L, p.out[i + 7 + k]);
            lua_rawseti(L, -2, k + 1);
        }
        lua_setfield(L, -2, "pos");
        lua_rawseti(L, -2, n);
    }
    lua_setfield(L, -2, "particles");
    return 1;
}

// effect.info(name) -> {record, game_record, main = {max_live, emitters = {{<field> = v, ..., texture = name}, ...}},
// sub = {...} | nil} | nil, why
int luaEffectInfo(lua_State* L) {
    Pod p;
    beginEffect(L, p, "info");
    addStr(L, p, luaL_checkstring(L, 1), "effect.info: name");
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 2) {
        lua_pushnil(L);
        lua_pushstring(L, p.outStr);
        return 2;
    }
    std::vector<std::string> tex;
    {
        const std::string s = p.outStr;
        std::size_t at = 0, e;
        while ((e = s.find('\x1f', at)) != std::string::npos) {
            tex.push_back(s.substr(at, e - at));
            at = e + 1;
        }
    }
    lua_createtable(L, 0, 4);
    fxSetNum(L, "record", p.out[0]);
    fxSetNum(L, "game_record", p.out[1]);
    int i = 2;
    std::size_t t = 0;
    for (const char* lodKey : {"main", "sub"}) {
        if (i + 2 > p.nout)
            break;
        const double maxLive = p.out[i], n = p.out[i + 1];
        i += 2;
        if (maxLive < 0)
            continue;
        lua_createtable(L, 0, 2);
        fxSetNum(L, "max_live", maxLive);
        lua_newtable(L);
        for (int e = 0; e < static_cast<int>(n) && i + kFxFieldCount <= p.nout; ++e) {
            lua_createtable(L, 0, kFxFieldCount + 1);
            for (int f = 0; f < kFxFieldCount; ++f)
                fxSetNum(L, kFxFields[f], p.out[i + f]);
            i += kFxFieldCount;
            lua_pushstring(L, t < tex.size() ? tex[t].c_str() : "");
            ++t;
            lua_setfield(L, -2, "texture");
            lua_rawseti(L, -2, e + 1);
        }
        lua_setfield(L, -2, "emitters");
        lua_setfield(L, -2, lodKey);
    }
    return 1;
}

// effect.pool([users]) -> {free_particles, built, freed, held, plays, users = {{row, name, owner, attach, emitters,
// records, x, y, z}, ...} with users}
int luaEffectPool(lua_State* L) {
    Pod p;
    beginEffect(L, p, "pool");
    const bool users = lua_toboolean(L, 1) != 0;
    addNum(p, users ? 1 : 0);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, 0, 6);
    const char* const keys[] = {"free_particles", "built", "freed", "held", "plays"};
    for (int i = 0; i < 5 && i < p.nout; ++i)
        fxSetNum(L, keys[i], p.out[i]);
    if (users && p.nout > 5) {
        const std::string names = p.outStr;
        std::size_t at = 0;
        const int n = static_cast<int>(p.out[5]);
        lua_createtable(L, n, 0);
        const char* const ukeys[] = {"row", "owner", "attach", "emitters", "records", "x", "y", "z"};
        for (int u = 0, i = 6; u < n && i + 8 <= p.nout; ++u, i += 8) {
            lua_createtable(L, 0, 9);
            for (int k = 0; k < 8; ++k)
                fxSetNum(L, ukeys[k], p.out[i + k]);
            const std::size_t e = names.find('\x1f', at);
            lua_pushstring(L, e == std::string::npos ? "" : names.substr(at, e - at).c_str());
            lua_setfield(L, -2, "name");
            if (e != std::string::npos)
                at = e + 1;
            lua_rawseti(L, -2, u + 1);
        }
        lua_setfield(L, -2, "users");
    }
    return 1;
}

// ---------------------------------------------------------------- cloth: the game's cloth chains and a mod's own
// (gamecore/boss/mod_cloth_backend.h). The five values, in the order the game side takes them.
const char* const kClKeys[5] = {"pull", "gravity", "damping", "stiffness", "wind"};

void beginCloth(lua_State* L, Pod& p, const char* fn) {
    std::snprintf(p.op, sizeof p.op, "cl_%s", fn);
    std::snprintf(p.label, sizeof p.label, "cloth.%s", fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "cloth.%s: only from on_tick, an observer or a hook", fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
// The five values of the table at idx (NaN for each one left out).
void clValues(lua_State* L, Pod& p, int idx, const char* fn) {
    for (const char* k : kClKeys) {
        lua_getfield(L, idx, k);
        double v = std::numeric_limits<double>::quiet_NaN();
        if (!lua_isnil(L, -1)) {
            if (!lua_isnumber(L, -1))
                luaL_error(L, "cloth.%s: '%s' is a number", fn, k);
            v = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
        addNum(p, v);
    }
}
// The table at idx's "air": {x, y, z} (1 and the three), false (-1: the body's wind again), or nothing (0).
void clAir(lua_State* L, Pod& p, int idx, const char* fn) {
    lua_getfield(L, idx, "air");
    if (lua_isnil(L, -1)) {
        addNum(p, 0);
    } else if (lua_isboolean(L, -1) && !lua_toboolean(L, -1)) {
        addNum(p, -1);
    } else {
        if (!lua_istable(L, -1))
            luaL_error(L, "cloth.%s: 'air' is {x, y, z} or false", fn);
        addNum(p, 1);
        for (int k = 1; k <= 3; ++k) {
            lua_rawgeti(L, -1, k);
            if (!lua_isnumber(L, -1))
                luaL_error(L, "cloth.%s: 'air' is {x, y, z} or false", fn);
            addNum(p, lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
}
// The table at idx's "weight": the player's weight on the chain while they hold its bones (NaN: left as it is).
void clWeight(lua_State* L, Pod& p, int idx, const char* fn) {
    lua_getfield(L, idx, "weight");
    double v = std::numeric_limits<double>::quiet_NaN();
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1) || lua_tonumber(L, -1) < 0)
            luaL_error(L, "cloth.%s: 'weight' is a number, 0 or more", fn);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    addNum(p, v);
}
void clPoint(lua_State* L, const double* v) {
    lua_createtable(L, 3, 0);
    for (int k = 0; k < 3; ++k) {
        lua_pushnumber(L, v[k]);
        lua_rawseti(L, -2, k + 1);
    }
}

// cloth.list() -> {{object, chain, name, type, strands, nodes, segment, pull, gravity, damping, stiffness, wind,
// custom, tuned}, ...}: every chain of the objects the game is stepping now
int luaClothList(lua_State* L) {
    Pod p;
    beginCloth(L, p, "list");
    if (!runPod(p))
        return fail(L, p);
    std::vector<std::string> names;
    {
        std::string cur;
        for (const char* s = p.outStr;; ++s) {
            if (*s == '\x1f' || *s == 0) {
                names.push_back(cur);
                cur.clear();
                if (*s == 0)
                    break;
            } else {
                cur += *s;
            }
        }
    }
    constexpr int kW = 13;
    lua_newtable(L);
    for (int i = 0, n = 1; i + kW <= p.nout; i += kW, ++n) {
        const double* o = p.out + i;
        lua_createtable(L, 0, 14);
        lua_pushinteger(L, static_cast<lua_Integer>(o[0]));
        lua_setfield(L, -2, "object");
        lua_pushinteger(L, static_cast<lua_Integer>(o[1]) + 1);
        lua_setfield(L, -2, "chain");
        lua_pushstring(L, n - 1 < static_cast<int>(names.size()) ? names[static_cast<std::size_t>(n - 1)].c_str() : "");
        lua_setfield(L, -2, "name");
        lua_pushinteger(L, static_cast<lua_Integer>(o[2]));
        lua_setfield(L, -2, "type");
        lua_pushinteger(L, static_cast<lua_Integer>(o[3]));
        lua_setfield(L, -2, "strands");
        lua_pushinteger(L, static_cast<lua_Integer>(o[4]));
        lua_setfield(L, -2, "nodes");
        fxSetNum(L, "segment", o[5]);
        for (int k = 0; k < 5; ++k)
            fxSetNum(L, kClKeys[k], o[6 + k]);
        lua_pushboolean(L, o[11] != 0);
        lua_setfield(L, -2, "custom");
        lua_pushboolean(L, o[12] != 0);
        lua_setfield(L, -2, "tuned");
        lua_rawseti(L, -2, n);
    }
    return 1;
}

// cloth.tune(object, chain, {pull, gravity, damping, stiffness, wind}) -> true: writes a game chain's def values
int luaClothTune(lua_State* L) {
    Pod p;
    beginCloth(L, p, "tune");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2) - 1));
    luaL_checktype(L, 3, LUA_TTABLE);
    clValues(L, p, 3, "tune");
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// cloth.reset([object[, chain]]) -> how many chains got their values back (one chain, an object's, or every one)
int luaClothReset(lua_State* L) {
    Pod p;
    beginCloth(L, p, "reset");
    if (lua_isnoneornil(L, 1)) {
        addNum(p, -1);
    } else {
        addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
        addNum(p, static_cast<double>(luaL_optinteger(L, 2, 0) - 1));
    }
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// cloth.nodes(object, chain[, strand]) -> {{x, y, z}, ...}: a game chain's nodes now
int luaClothNodes(lua_State* L) {
    Pod p;
    beginCloth(L, p, "nodes");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2) - 1));
    addNum(p, static_cast<double>(luaL_optinteger(L, 3, 1) - 1));
    if (!runPod(p))
        return fail(L, p);
    lua_newtable(L);
    for (int i = 0, n = 1; i + 3 <= p.nout; i += 3, ++n) {
        clPoint(L, p.out + i);
        lua_rawseti(L, -2, n);
    }
    return 1;
}

// cloth.skeleton(h) -> {parent of node 0, of node 1, ...} (-1 for the root); node numbers as colossus.node takes
int luaClothSkeleton(lua_State* L) {
    Pod p;
    beginCloth(L, p, "skeleton");
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout, 0);
    for (int i = 0; i < p.nout; ++i) {
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// cloth.chain{colossus = h, from = node, to = node, nodes = n, pull, gravity, damping, stiffness, wind,
// colliders = {{from = node, to = node, radius = r}, ...}} -> id, or nil and why
int luaClothChain(lua_State* L) {
    Pod p;
    beginCloth(L, p, "chain");
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "colossus");
    if (!lua_isinteger(L, -1))
        return luaL_error(L, "cloth.chain: 'colossus' is a colossus handle");
    p.handle = static_cast<int>(lua_tointeger(L, -1));
    lua_pop(L, 1);
    for (const char* k : {"from", "to", "nodes"}) {
        lua_getfield(L, 1, k);
        if (lua_isnil(L, -1) && std::strcmp(k, "nodes") == 0)
            addNum(p, 0);
        else if (lua_isinteger(L, -1))
            addNum(p, static_cast<double>(lua_tointeger(L, -1)));
        else
            return luaL_error(L, "cloth.chain: '%s' is a skeleton node number", k);
        lua_pop(L, 1);
    }
    clValues(L, p, 1, "chain");
    lua_getfield(L, 1, "colliders");
    const int ci = lua_gettop(L);
    if (lua_isnil(L, ci)) {
        addNum(p, 0);
    } else {
        luaL_checktype(L, ci, LUA_TTABLE);
        const lua_Integer n = luaL_len(L, ci);
        if (n > 16)
            return luaL_error(L, "cloth.chain: at most 16 colliders");
        addNum(p, static_cast<double>(n));
        for (lua_Integer i = 1; i <= n; ++i) {
            lua_rawgeti(L, ci, i);
            if (!lua_istable(L, -1))
                return luaL_error(L, "cloth.chain: colliders[%d] is {from = node, to = node, radius = r}",
                                  static_cast<int>(i));
            for (const char* k : {"from", "to", "radius"}) {
                lua_getfield(L, -1, k);
                if (!lua_isnumber(L, -1))
                    return luaL_error(L, "cloth.chain: colliders[%d].%s is a number", static_cast<int>(i), k);
                addNum(p, lua_tonumber(L, -1));
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    clAir(L, p, 1, "chain");
    clWeight(L, p, 1, "chain");
    if (!runPod(p)) {
        lua_pushnil(L);
        const char* why = std::strchr(p.err, ':');
        lua_pushstring(L, why != nullptr ? why + 2 : p.err);
        return 2;
    }
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// cloth.chains(h) -> {id, ...}: the chains on a colossus (its group's and every mod's)
int luaClothChains(lua_State* L) {
    Pod p;
    beginCloth(L, p, "chains");
    p.handle = handleArg(L, 1);
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout, 0);
    for (int i = 0; i < p.nout; ++i) {
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[i]));
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// cloth.chain_set(id, {pull, gravity, damping, stiffness, wind, air, weight}) -> true
int luaClothChainSet(lua_State* L) {
    Pod p;
    beginCloth(L, p, "set");
    std::snprintf(p.label, sizeof p.label, "cloth.chain_set");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    luaL_checktype(L, 2, LUA_TTABLE);
    clValues(L, p, 2, "chain_set");
    clAir(L, p, 2, "chain_set");
    clWeight(L, p, 2, "chain_set");
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// cloth.remove(id) -> true: a chain of this mod taken off; its bones go back to the motion
int luaClothRemove(lua_State* L) {
    Pod p;
    beginCloth(L, p, "remove");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    if (!runPod(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// The contacts at p.out[at] (a count, then 10 each) as a list of {strand, node, collider, along, along_after, length,
// radius, before, pushed, after}, strands, nodes and colliders 1-based; at is moved past them.
void clContacts(lua_State* L, const Pod& p, int& at) {
    const int n = at < p.nout ? static_cast<int>(p.out[at]) : 0;
    ++at;
    lua_createtable(L, n, 0);
    static const char* const kKeys[7] = {"along", "along_after", "length", "radius", "before", "pushed", "after"};
    for (int i = 0; i < n && at + 10 <= p.nout; ++i, at += 10) {
        lua_createtable(L, 0, 10);
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[at]) + 1);
        lua_setfield(L, -2, "strand");
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[at + 1]) + 1);
        lua_setfield(L, -2, "node");
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[at + 2]) + 1);
        lua_setfield(L, -2, "collider");
        for (int k = 0; k < 7; ++k)
            fxSetNum(L, kKeys[k], p.out[at + 3 + k]);
        lua_rawseti(L, -2, i + 1);
    }
}

// cloth.contacts(object, chain) -> {{strand, node, collider, along, along_after, length, radius, before, pushed,
// after}, ...}, steps: a game chain's nodes against its collider cylinders at its last constrained step
int luaClothContacts(lua_State* L) {
    Pod p;
    beginCloth(L, p, "contacts");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    addNum(p, static_cast<double>(luaL_checkinteger(L, 2) - 1));
    if (!runPod(p))
        return fail(L, p);
    int at = 1;
    clContacts(L, p, at);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 2;
}

// cloth.chain_state(id) -> {built, steps, colossus, pull, gravity, damping, stiffness, wind, target = {x, y, z}, dt,
// rate, own_wind, wind_now = {x, y, z}, gust, air = {x, y, z} (when set), colliders, weight, held, held_node, grip,
// grip_rope, grip_motion, grip_along, grip_slip (while held), grabs, push, push_from (after a grab),
// capsules = {{from, to, radius}}, contacts = {{strand, node, collider, along, along_after, length, radius, before, pushed,
// after}, ...},
// nodes = {{x, y, z}, ...}, joints = {{x, y, z}, ...}}
int luaClothChainState(lua_State* L) {
    Pod p;
    beginCloth(L, p, "state");
    std::snprintf(p.label, sizeof p.label, "cloth.chain_state");
    addNum(p, static_cast<double>(luaL_checkinteger(L, 1)));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 43)
        return luaL_error(L, "cloth.chain_state: bad reply");
    const int nodes = static_cast<int>(p.out[3]), bones = static_cast<int>(p.out[4]);
    lua_createtable(L, 0, 12);
    lua_pushboolean(L, p.out[0] != 0);
    lua_setfield(L, -2, "built");
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[1]));
    lua_setfield(L, -2, "steps");
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[2]));
    lua_setfield(L, -2, "colossus");
    for (int k = 0; k < 5; ++k)
        fxSetNum(L, kClKeys[k], p.out[5 + k]);
    clPoint(L, p.out + 10);
    lua_setfield(L, -2, "target");
    fxSetNum(L, "dt", p.out[13]);
    fxSetNum(L, "rate", p.out[14]);
    lua_pushboolean(L, p.out[15] != 0);
    lua_setfield(L, -2, "own_wind");
    clPoint(L, p.out + 16);
    lua_setfield(L, -2, "wind_now");
    fxSetNum(L, "gust", p.out[19]);
    if (p.out[20] != 0) {
        clPoint(L, p.out + 21);
        lua_setfield(L, -2, "air");
    }
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[24]));
    lua_setfield(L, -2, "colliders");
    fxSetNum(L, "weight", p.out[25]);
    lua_pushboolean(L, p.out[26] != 0);
    lua_setfield(L, -2, "held");
    if (p.out[26] != 0 && p.out[27] >= 0) {
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[27]) + 1);
        lua_setfield(L, -2, "held_node");
        clPoint(L, p.out + 29);
        lua_setfield(L, -2, "grip");
        if (p.out[32] >= 0)
            fxSetNum(L, "grip_rope", p.out[32]);
        if (p.out[33] >= 0)
            fxSetNum(L, "grip_motion", p.out[33]);
        if (p.out[34] >= 0)
            fxSetNum(L, "grip_along", p.out[34]);
        if (p.out[35] >= 0)
            fxSetNum(L, "grip_slip", p.out[35]);
    }
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[28]));
    lua_setfield(L, -2, "grabs");
    if (p.out[28] > 0) {
        clPoint(L, p.out + 36);
        lua_setfield(L, -2, "push");
        clPoint(L, p.out + 39);
        lua_setfield(L, -2, "push_from");
    }
    const int caps = static_cast<int>(p.out[42]);
    int at = 43;
    lua_createtable(L, caps, 0);
    for (int i = 0; i < caps && at + 7 <= p.nout; ++i, at += 7) {
        lua_createtable(L, 0, 3);
        clPoint(L, p.out + at);
        lua_setfield(L, -2, "from");
        clPoint(L, p.out + at + 3);
        lua_setfield(L, -2, "to");
        fxSetNum(L, "radius", p.out[at + 6]);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "capsules");
    clContacts(L, p, at);
    lua_setfield(L, -2, "contacts");
    lua_createtable(L, nodes, 0);
    for (int i = 0; i < nodes && at + 3 <= p.nout; ++i, at += 3) {
        clPoint(L, p.out + at);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "nodes");
    lua_createtable(L, bones + 1, 0);
    for (int i = 0; i <= bones && at + 3 <= p.nout; ++i, at += 3) {
        clPoint(L, p.out + at);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "joints");
    return 1;
}

// placed.restore([id]) -> how many changes and added objects
int luaPlacedRestore(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "restore");
    if (!lua_isnoneornil(L, 1))
        addStr(L, p, luaL_checkstring(L, 1), "placed.restore: id");
    if (!runPod(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// placed.ground(x, z[, top]) -> the height of the first collision below top (default 4000), or nil
int luaPlacedGround(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "ground");
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_optnumber(L, 3, 4000.0));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout > 0)
        lua_pushnumber(L, p.out[0]);
    else
        lua_pushnil(L);
    return 1;
}

// placed.stage_at(x, z) -> the stage number of the ground piece at a place, or nil
int luaPlacedStageAt(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "stage_at");
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout > 0)
        lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    else
        lua_pushnil(L);
    return 1;
}

// placed.ray(x0, y0, z0, x1, y1, z1) -> the first point of the world's collision on the segment (x, y, z), or nil
int luaPlacedRay(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "ray");
    for (int i = 1; i <= 6; ++i)
        addNum(p, luaL_checknumber(L, i));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 3) {
        lua_pushnil(L);
        return 1;
    }
    for (int i = 0; i < 3; ++i)
        lua_pushnumber(L, p.out[i]);
    return 3;
}

// placed.added() -> {{id, area, kind, placed, placements, removals, state, error, breakable, broken, companions}, ...}
int luaPlacedAdded(lua_State* L) {
    Pod p;
    beginPlaced(L, p, "added");
    if (!runPod(p))
        return fail(L, p);
    lua_createtable(L, p.nout / 7, 0);
    const char* at = p.outStr;
    for (int i = 0, k = 1; i + 7 <= p.nout; i += 7, ++k) {
        const char* end = std::strchr(at, '\x1e');
        const std::string rec(at, end != nullptr ? static_cast<std::size_t>(end - at) : std::strlen(at));
        at = end != nullptr ? end + 1 : at + rec.size();
        const std::size_t b1 = rec.find('\x1f'), b2 = rec.find('\x1f', b1 + 1), b3 = rec.find('\x1f', b2 + 1);
        lua_createtable(L, 0, 10);
        lua_pushstring(L, rec.substr(0, b1).c_str());
        lua_setfield(L, -2, "id");
        lua_pushstring(L, rec.substr(b1 + 1, b2 - b1 - 1).c_str());
        lua_setfield(L, -2, "area");
        lua_pushstring(L, rec.substr(b2 + 1, b3 - b2 - 1).c_str());
        lua_setfield(L, -2, "kind");
        lua_pushstring(L, rec.substr(b3 + 1).c_str());
        lua_setfield(L, -2, "error");
        const double* v = p.out + i;
        lua_pushboolean(L, v[0] != 0);
        lua_setfield(L, -2, "placed");
        lua_pushinteger(L, static_cast<lua_Integer>(v[1]));
        lua_setfield(L, -2, "placements");
        lua_pushinteger(L, static_cast<lua_Integer>(v[2]));
        lua_setfield(L, -2, "removals");
        lua_pushstring(L, v[3] > 0 ? "ready" : (v[3] < 0 ? "failed" : "loading"));
        lua_setfield(L, -2, "state");
        lua_pushboolean(L, v[4] != 0);
        lua_setfield(L, -2, "breakable");
        lua_pushboolean(L, v[5] != 0);
        lua_setfield(L, -2, "broken");
        lua_pushinteger(L, static_cast<lua_Integer>(v[6]));
        lua_setfield(L, -2, "companions");
        lua_rawseti(L, -2, k);
    }
    return 1;
}

// terrain.chip_at(x, z) -> chip x, chip z, {x0, x1, z0, z1}
int luaTerrainChipAt(lua_State* L) {
    Pod p;
    beginTerrain(L, p, "chip_at");
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    if (!runPod(p))
        return fail(L, p);
    if (p.nout < 6)
        return luaL_error(L, "terrain.chip_at: no answer");
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[1]));
    lua_createtable(L, 4, 0);
    for (int i = 0; i < 4; ++i) {
        lua_pushnumber(L, p.out[2 + i]);
        lua_rawseti(L, -2, i + 1);
    }
    return 3;
}

}  // namespace

void modColossusOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {{"spawn", luaSpawn},
                                    {"despawn", luaDespawn},
                                    {"state", luaState},
                                    {"position", luaPosition},
                                    {"move", luaMove},
                                    {"follow_ground", luaFollow},
                                    {"place", luaPlace},
                                    {"focus", luaFocus},
                                    {"motion", luaMotion},
                                    {"motion_state", luaMotionState},
                                    {"add_motion", luaAddMotion},
                                    {"shake", luaShake},
                                    {"collapse", luaCollapse},
                                    {"camera_shake", luaCameraShake},
                                    {"fight_begin", luaFightBegin},
                                    {"fight_end", luaFightEnd},
                                    {"life", luaLife},
                                    {"weak_define", luaWeakDefine},
                                    {"weak_open", luaWeakOpen},
                                    {"weak_damage", luaWeakDamage},
                                    {"weak_state", luaWeakState},
                                    {"weak_glow", luaWeakGlow},
                                    {"groups", luaGroups},
                                    {"player_on", luaPlayerOn},
                                    {"release_player", luaReleasePlayer},
                                    {"capture_player", luaCapturePlayer},
                                    {"restore_player", luaRestorePlayer},
                                    {"player", luaPlayer},
                                    {"place_player", luaPlacePlayer},
                                    {"press", luaPress},
                                    {"surface", luaSurface},
                                    {"terrain", luaTerrain},
                                    {"story_hash", luaStoryHash},
                                    {"memory", luaMemory},
                                    {"on_defeated", luaOnDefeated},
                                    {"on_player_died", luaOnPlayerDied},
                                    {"measure_motion", luaMeasureMotion},
                                    {"motion_info", luaMotionInfo},
                                    {"node", luaNode},
                                    {"on_pose", luaOnPose},
                                    {"pose_node", luaPoseNode},
                                    {"pose_rotate", luaPoseRotate},
                                    {"foot_ik", luaFootIk},
                                    {"game_ik", luaGameIk},
                                    {"player_local", luaPlayerLocal},
                                    {"hurt_player", luaHurtPlayer},
                                    {"effect", luaEffect},
                                    {"effects", luaEffects},
                                    {"sticks", luaSticks},
                                    {"list", luaList},
                                    {"music", luaMusic},
                                    {"sword_light", luaSwordLight},
                                    {"fade", luaFade},
                                    {"results", luaResults},
                                    {"results_open", luaResultsOpen},
                                    {"register_fight", luaRegisterFight},
                                    {"entry", luaEntry},
                                    {"entry_done", luaEntryDone},
                                    {"reminiscence_begin", luaReminBegin},
                                    {"reminiscence_end", luaReminEnd},
                                    {"to_title", luaToTitle},
                                    {"brain", luaBrain},
                                    {"brain_state", luaBrainState},
                                    {"follow_path", luaFollowPath},
                                    {"stop_path", luaStopPath},
                                    {"path_state", luaPathState},
                                    {"look_at", luaLookAt},
                                    {"look_state", luaLookState},
                                    {"eye", luaEye},
                                    {"eye_state", luaEyeState},
                                    {"sees_player", luaSeesPlayer},
                                    {"weak_texture", luaWeakTexture},
                                    {"trigger", luaTrigger},
                                    {"on_trigger", luaOnTrigger},
                                    {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "colossus");
    static const luaL_Reg kWorkbench[] = {{"spawn", luaWbSpawn},
                                          {"reload", luaWbReload},
                                          {"reload_state", luaWbReloadState},
                                          {"on_reloaded", luaWbOnReloaded},
                                          {"time", luaWbTime},
                                          {"free_camera", luaWbFreeCamera},
                                          {"brain_pause", luaWbBrainPause},
                                          {"toggles", luaWbToggles},
                                          {"motions", luaWbMotions},
                                          {"motion_frame", luaWbMotionFrame},
                                          {"grab", luaWbGrab},
                                          {"grab_result", luaWbGrabResult},
                                          {"climb_check", luaWbClimbCheck},
                                          {"placement", luaWbPlacement},
                                          {"place", luaWbPlace},
                                          {"placement_save", luaWbPlacementSave},
                                          {"placement_load", luaWbPlacementLoad},
                                          {"placement_preview", luaWbPlacementPreview},
                                          {"camera", luaWbCamera},
                                          {"director", luaWbDirector},
                                          {"director_key", luaWbDirectorKey},
                                          {"director_delete", luaWbDirectorDelete},
                                          {"director_scrub", luaWbDirectorScrub},
                                          {"director_save", luaWbDirectorSave},
                                          {"director_load", luaWbDirectorLoad},
                                          {nullptr, nullptr}};
    luaL_newlib(L, kWorkbench);
    lua_setglobal(L, "workbench");
    static const luaL_Reg kWorld[] = {
        {"sword_target", luaWorldSwordTarget}, {"sword_state", luaWorldSwordState}, {nullptr, nullptr}};
    luaL_newlib(L, kWorld);
    lua_setglobal(L, "world");
    static const luaL_Reg kMap[] = {
        {"marker", luaMapMarker}, {"remove", luaMapRemove}, {"markers", luaMapMarkers}, {nullptr, nullptr}};
    luaL_newlib(L, kMap);
    lua_setglobal(L, "map");
    static const luaL_Reg kTerrain[] = {{"watch", luaTerrainWatch},     {"replace", luaTerrainReplace},
                                        {"restore", luaTerrainRestore}, {"chips", luaTerrainChips},
                                        {"chip_at", luaTerrainChipAt},  {"place", luaTerrainPlace},
                                        {"remove", luaTerrainRemove},   {"sets", luaTerrainSets},
                                        {"ground", luaTerrainGround},   {nullptr, nullptr}};
    luaL_newlib(L, kTerrain);
    lua_setglobal(L, "terrain");
    static const luaL_Reg kPlaced[] = {
        {"watch", luaPlacedWatch},        {"near", luaPlacedNear},     {"hide", luaPlacedHide},
        {"move", luaPlacedMove},          {"add", luaPlacedAdd},       {"restore", luaPlacedRestore},
        {"added", luaPlacedAdded},        {"ground", luaPlacedGround}, {"ray", luaPlacedRay},
        {"destruct", luaPlacedDestruct},  {"apply", luaPlacedApply},   {"stage_at", luaPlacedStageAt},
        {"breaks_by", luaPlacedBreaksBy}, {nullptr, nullptr}};
    luaL_newlib(L, kPlaced);
    lua_setglobal(L, "placed");
    static const luaL_Reg kEffect[] = {
        {"define", luaEffectDefine}, {"forget", luaEffectForget}, {"play", luaEffectPlay}, {"stop", luaEffectStop},
        {"state", luaEffectState},   {"info", luaEffectInfo},     {"pool", luaEffectPool}, {nullptr, nullptr}};
    luaL_newlib(L, kEffect);
    lua_setglobal(L, "effect");
    static const luaL_Reg kCloth[] = {
        {"list", luaClothList},         {"tune", luaClothTune},          {"reset", luaClothReset},
        {"nodes", luaClothNodes},       {"skeleton", luaClothSkeleton},  {"chain", luaClothChain},
        {"chains", luaClothChains},     {"chain_set", luaClothChainSet}, {"chain_state", luaClothChainState},
        {"contacts", luaClothContacts}, {"remove", luaClothRemove},      {nullptr, nullptr}};
    luaL_newlib(L, kCloth);
    lua_setglobal(L, "cloth");
    states().push_back(L);
}

std::vector<std::string> modGroupGameObjects(const std::vector<std::uint8_t>& blob) {
    return groupGameObjects(blob);
}

bool modColossusCall(ColossusCall& c) {
    if (g_dispatch == nullptr) {
        c.err = "this exe has no colossus support";
        return false;
    }
    return g_dispatch(c);
}

void modColossusForget(lua_State* L) {
    zones().erase(L);
    auto& st = states();
    for (std::size_t i = 0; i < st.size(); ++i)
        if (st[i] == L) {
            st.erase(st.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    auto& own = owners();
    for (auto it = own.begin(); it != own.end();) {
        if (it->second != L) {
            ++it;
            continue;
        }
        Pod p;
        std::snprintf(p.op, sizeof p.op, "forget");
        p.handle = it->first;
        runPod(p);
        it = own.erase(it);
    }
    // Its sword target and map markers go with it.
    Pod w;
    std::snprintf(w.op, sizeof w.op, "wd_forget");
    std::snprintf(w.str, sizeof w.str, "%s", modKeyOf(L).c_str());
    runPod(w);
    // And its terrain chips and watch.
    Pod t;
    std::snprintf(t.op, sizeof t.op, "tr_forget");
    std::snprintf(t.str, sizeof t.str, "%s", modKeyOf(L).c_str());
    runPod(t);
    // And its placed objects: hidden and moved rows back, added objects taken away.
    Pod po;
    std::snprintf(po.op, sizeof po.op, "po_forget");
    std::snprintf(po.str, sizeof po.str, "%s", modKeyOf(L).c_str());
    runPod(po);
    // And its particle effects: their emitters taken away, their records freed.
    Pod fx;
    std::snprintf(fx.op, sizeof fx.op, "fx_forget");
    std::snprintf(fx.str, sizeof fx.str, "%s", modKeyOf(L).c_str());
    runPod(fx);
    // And its cloth: the game chains it tuned get their values back, its own chains come off.
    Pod cl;
    std::snprintf(cl.op, sizeof cl.op, "cl_forget");
    std::snprintf(cl.str, sizeof cl.str, "%s", modKeyOf(L).c_str());
    runPod(cl);
}

void modColossusTick() {
    if (g_dispatch == nullptr)
        return;
    Pod p;
    std::snprintf(p.op, sizeof p.op, "events");
    if (!runPod(p))
        return;
    for (int i = 0; i + 1 < p.nout; i += 2) {
        const int h = static_cast<int>(p.out[i]);
        const int kind = static_cast<int>(p.out[i + 1]);
        auto it = owners().find(h);
        if (it == owners().end())
            continue;
        lua_State* L = it->second;
        const char* key = kind == kColossusDefeated   ? "aom.colossus.defeated"
                          : kind == kColossusReloaded ? "aom.workbench.reloaded"
                                                      : "aom.colossus.died";
        lua_pushstring(L, key);
        lua_pushinteger(L, h);
        lua_pushcclosure(L, luaRunEvent, 2);
        std::string err;
        ++g_modGameContext;
        const bool ok = modCallProtected(L, 0, 0, err);
        --g_modGameContext;
        if (!ok)
            modReportError(L,
                           kind == kColossusDefeated   ? "colossus.on_defeated"
                           : kind == kColossusReloaded ? "workbench.on_reloaded"
                                                       : "colossus.on_player_died",
                           err);
    }
    tickZones();
}

void modColossusRunPose(int handle) {
    auto it = owners().find(handle);
    if (it == owners().end())
        return;
    lua_State* L = it->second;
    if (modStateBusyElsewhere(L))
        return;
    lua_pushinteger(L, handle);
    lua_pushcclosure(L, luaRunPose, 1);
    std::string err;
    ++g_modGameContext;
    const bool ok = modCallProtected(L, 0, 0, err);
    --g_modGameContext;
    if (ok)
        return;
    modReportError(L, "colossus.on_pose (now off)", err);
    if (lua_getfield(L, LUA_REGISTRYINDEX, "aom.colossus.pose") == LUA_TTABLE) {
        lua_pushnil(L);
        lua_rawseti(L, -2, handle);
    }
    lua_pop(L, 1);
}

namespace {
std::mutex& motionDefaultsMutex() {
    static std::mutex m;
    return m;
}
std::map<std::pair<std::string, std::string>, ModMotionDefaults>& motionDefaultsMap() {
    static std::map<std::pair<std::string, std::string>, ModMotionDefaults> m;
    return m;
}
}  // namespace

void modMotionDefaultsClear() {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    motionDefaultsMap().clear();
}
void modMotionDefaultsSet(const std::string& object, const std::string& motion, const ModMotionDefaults& d) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    motionDefaultsMap()[{object, motion}] = d;
}
bool modMotionDefaults(const std::string& object, const std::string& motion, ModMotionDefaults& out) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    auto it = motionDefaultsMap().find({object, motion});
    if (it == motionDefaultsMap().end())
        return false;
    out = it->second;
    return true;
}

namespace {
std::map<std::string, std::vector<ModChainSpec>>& groupChainsMap() {
    static std::map<std::string, std::vector<ModChainSpec>> m;
    return m;
}
}  // namespace

void modGroupChainsClear() {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    groupChainsMap().clear();
}
void modGroupChainsSet(const std::string& object, const std::vector<ModChainSpec>& chains) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    groupChainsMap()[object] = chains;
}
bool modGroupChains(const std::string& object, std::vector<ModChainSpec>& out) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    auto it = groupChainsMap().find(object);
    if (it == groupChainsMap().end() || it->second.empty())
        return false;
    out = it->second;
    return true;
}

namespace {
std::set<std::pair<std::string, std::string>>& groupImportedSet() {
    static std::set<std::pair<std::string, std::string>> s;
    return s;
}
}  // namespace

void modGroupImportedClear() {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    groupImportedSet().clear();
}
void modGroupImportedSet(const std::string& mod, const std::string& group, bool on) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    if (on)
        groupImportedSet().insert({mod, group});
    else
        groupImportedSet().erase({mod, group});
}
bool modGroupImported(int stage) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    for (const auto& [mod, group] : groupImportedSet())
        if (nicoOverlay().modGroupSegment(mod, group) == stage)
            return true;
    return false;
}

namespace {
std::map<std::string, std::vector<std::vector<std::string>>>& groupWeakTexturesMap() {
    static std::map<std::string, std::vector<std::vector<std::string>>> m;
    return m;
}
}  // namespace

void modGroupWeakTexturesClear() {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    groupWeakTexturesMap().clear();
}
void modGroupWeakTexturesSet(const std::string& object, const std::vector<std::vector<std::string>>& points) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    groupWeakTexturesMap()[object] = points;
}
bool modGroupWeakTextures(const std::string& object, std::vector<std::vector<std::string>>& out) {
    std::lock_guard<std::mutex> lock(motionDefaultsMutex());
    auto it = groupWeakTexturesMap().find(object);
    if (it == groupWeakTexturesMap().end() || it->second.empty())
        return false;
    out = it->second;
    return true;
}

}  // namespace platform
}  // namespace kernel
