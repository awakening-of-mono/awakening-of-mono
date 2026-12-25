// The Lua `creatures` and `agro` tables. Built with /EHs like
// mod_lua_backend.cpp. Each C function parses its arguments into a plain buffer and raises only after the call's
// C++ objects are gone (run), so a Lua error never leaves through a frame holding one.
#include "mod_wildlife_lua_backend.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "mod_lua_include_backend.h"

#include "../io/nico_overlay_backend.h"
#include "mod_colossus_lua_backend.h"
#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

constexpr int kMaxNum = 16;
constexpr int kMaxOut = 1024;

struct Pod {
    char op[24] = {};
    char label[40] = {};
    int nnum = 0;
    double num[kMaxNum] = {};
    char owner[128] = {};
    char arg[8192] = {};  // agro.mount's "key=value" lines, after the owner
    int nout = 0;
    double out[kMaxOut] = {};
    char outStr[8192] = {};
    char err[320] = {};
};

// The only place a ColossusCall lives; never raises.
bool run(Pod& p) {
    ColossusCall c;
    c.op = p.op;
    c.num.assign(p.num, p.num + p.nnum);
    c.str = p.owner;
    if (p.arg[0] != 0)
        c.str += std::string(1, '\x1f') + p.arg;
    const bool ok = modColossusCall(c);
    p.nout = static_cast<int>(c.out.size() < static_cast<std::size_t>(kMaxOut) ? c.out.size() : kMaxOut);
    for (int i = 0; i < p.nout; ++i)
        p.out[i] = c.out[static_cast<std::size_t>(i)];
    std::snprintf(p.outStr, sizeof p.outStr, "%s", c.outStr.c_str());
    if (!ok)
        std::snprintf(p.err, sizeof p.err, "%s: %s", p.label, c.err.empty() ? "failed" : c.err.c_str());
    return ok;
}

void begin(lua_State* L, Pod& p, const char* table, const char* fn, const char* op) {
    std::snprintf(p.op, sizeof p.op, "%s", op);
    std::snprintf(p.label, sizeof p.label, "%s.%s", table, fn);
    if (g_modGameContext <= 0)
        luaL_error(L, "%s.%s: only from on_tick, an observer or a hook", table, fn);
    std::snprintf(p.owner, sizeof p.owner, "%s", modKeyOf(L).c_str());
}
void add(Pod& p, double v) {
    if (p.nnum < kMaxNum)
        p.num[p.nnum++] = v;
}
int fail(lua_State* L, const Pod& p) {
    return luaL_error(L, "%s", p.err);
}
double optField(lua_State* L, int t, const char* name, double def, const char* label) {
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "%s: field '%s' must be a number", label, name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}
void setNum(lua_State* L, const char* k, double v) {
    lua_pushnumber(L, v);
    lua_setfield(L, -2, k);
}
void setInt(lua_State* L, const char* k, double v) {
    lua_pushinteger(L, static_cast<lua_Integer>(v));
    lua_setfield(L, -2, k);
}

// The kind and name of row `i` of a kinds answer ("kind|name\n" per row).
void rowStrings(const char* s, int i, std::string& kind, std::string& name) {
    kind.clear();
    name.clear();
    const char* at = s;
    for (int k = 0; k < i && at != nullptr; ++k) {
        at = std::strchr(at, '\n');
        if (at != nullptr)
            ++at;
    }
    if (at == nullptr)
        return;
    const char* bar = std::strchr(at, '|');
    const char* end = std::strchr(at, '\n');
    if (bar == nullptr || end == nullptr || bar > end)
        return;
    kind.assign(at, bar);
    name.assign(bar + 1, end);
}

// creatures.kinds() -> {{type, kind, name, tracked, pool, stage, tail_stage, loaded}}
int luaKinds(lua_State* L) {
    Pod p;
    begin(L, p, "creatures", "kinds", "wl_kinds");
    if (!run(p))
        return fail(L, p);
    constexpr int kRow = 6;
    const int n = p.nout / kRow;
    lua_createtable(L, n, 0);
    for (int i = 0; i < n; ++i) {
        const double* v = p.out + i * kRow;
        std::string kind, name;
        rowStrings(p.outStr, i, kind, name);
        lua_createtable(L, 0, 8);
        setInt(L, "type", v[0]);
        lua_pushstring(L, kind.c_str());
        lua_setfield(L, -2, "kind");
        lua_pushstring(L, name.c_str());
        lua_setfield(L, -2, "name");
        lua_pushboolean(L, v[1] != 0);
        lua_setfield(L, -2, "tracked");
        setInt(L, "pool", v[2]);
        setInt(L, "stage", v[3]);
        if (v[4] >= 0)
            setInt(L, "tail_stage", v[4]);
        setInt(L, "loaded", v[5]);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// creatures.list([x, z, r]) -> {{obj, type, kind, x, y, z, area, point, spawn, tail_cut, white_tail, flag, tail,
// tail_x, tail_y, tail_z, tail_landed, model, parked}}
int luaList(lua_State* L) {
    const bool near = !lua_isnoneornil(L, 1);
    const double cx = near ? luaL_checknumber(L, 1) : 0, cz = near ? luaL_checknumber(L, 2) : 0;
    const double r = near ? luaL_checknumber(L, 3) : 0;
    Pod p;
    begin(L, p, "creatures", "list", "wl_list");
    if (!run(p))
        return fail(L, p);
    // kinds are looked up by type from a kinds answer
    Pod k;
    begin(L, k, "creatures", "list", "wl_kinds");
    if (!run(k))
        return fail(L, k);
    constexpr int kRow = 19;
    const int n = p.nout / kRow;
    lua_createtable(L, n, 0);
    int at = 0;
    for (int i = 0; i < n; ++i) {
        const double* v = p.out + i * kRow;
        if (near && (v[5] - cx) * (v[5] - cx) + (v[7] - cz) * (v[7] - cz) > r * r)
            continue;
        std::string kind, name;
        rowStrings(k.outStr, static_cast<int>(v[1]), kind, name);
        lua_createtable(L, 0, 12);
        setInt(L, "obj", v[0]);
        setInt(L, "type", v[1]);
        lua_pushstring(L, kind.c_str());
        lua_setfield(L, -2, "kind");
        lua_pushstring(L, name.c_str());
        lua_setfield(L, -2, "name");
        setNum(L, "x", v[5]);
        setNum(L, "y", v[6]);
        setNum(L, "z", v[7]);
        setInt(L, "area", v[3]);
        setInt(L, "point", v[4]);
        if (v[8] != 0)
            setInt(L, "spawn", v[8]);
        lua_pushboolean(L, v[9] != 0);
        lua_setfield(L, -2, "tail_cut");
        const int type = static_cast<int>(v[1]);
        const bool white = type >= 0 && type * 6 + 1 < k.nout && k.out[type * 6 + 1] != 0;
        lua_pushboolean(L, white);
        lua_setfield(L, -2, "white_tail");
        if (white && v[11] >= 0)
            setInt(L, "flag", v[11]);
        if (v[12] != 0) {
            setInt(L, "tail", v[12]);
            setNum(L, "tail_x", v[15]);
            setNum(L, "tail_y", v[16]);
            setNum(L, "tail_z", v[17]);
            lua_pushboolean(L, v[18] != 0);
            lua_setfield(L, -2, "tail_landed");
        }
        if (v[13] >= 0)
            setInt(L, "model", v[13]);
        lua_pushboolean(L, v[14] != 0);
        lua_setfield(L, -2, "parked");
        lua_rawseti(L, -2, ++at);
    }
    return 1;
}

// creatures.spawn{kind = | type =, white_tail =, persist =, flag =, x, y, z, count = 1, radius =, height =, range =,
// model = {type =} | {stage = | group =, object =}} -> spawn id
int luaSpawn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const char* label = "creatures.spawn";
    double type = -1;
    lua_getfield(L, 1, "type");
    if (!lua_isnil(L, -1))
        type = luaL_checkinteger(L, -1);
    lua_pop(L, 1);
    char kind[32] = {};
    lua_getfield(L, 1, "kind");
    if (lua_type(L, -1) == LUA_TSTRING)
        std::snprintf(kind, sizeof kind, "%s", lua_tostring(L, -1));
    else if (!lua_isnil(L, -1))
        luaL_error(L, "%s: 'kind' must be a name such as \"lizard\"", label);
    lua_pop(L, 1);
    lua_getfield(L, 1, "white_tail");
    const bool white = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    lua_getfield(L, 1, "persist");
    const bool persist = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    double flag = -1;
    lua_getfield(L, 1, "flag");
    if (!lua_isnil(L, -1)) {
        flag = static_cast<double>(luaL_checkinteger(L, -1));
        if (flag < 0 || flag > 63)
            return luaL_error(L, "%s: 'flag' is a flag id, 0 to 63", label);
    }
    lua_pop(L, 1);
    if (white && type < 0) {
        if (kind[0] != 0 && std::strcmp(kind, "lizard") != 0)
            return luaL_error(L, "%s: only a lizard has a white tail", label);
        type = 0;  // ground, model A, tail A
    }
    if (type < 0) {
        static const char* const kKinds[] = {"lizard", "bird", "hawk", "seagull", "catfish", "fish", "bat", "turtle"};
        static const int kTypes[] = {12, 1, 2, 3, 7, 8, 10, 11};
        for (int i = 0; i < 8; ++i)
            if (std::strcmp(kind, kKinds[i]) == 0)
                type = kTypes[i];
        if (type < 0)
            return luaL_error(L,
                              "%s: give a type (creatures.kinds) or a kind: lizard, bird, hawk, seagull, catfish, "
                              "fish, bat or turtle",
                              label);
    }
    for (const char* f : {"x", "y", "z"}) {
        lua_getfield(L, 1, f);
        const bool has = lua_isnumber(L, -1) != 0;
        lua_pop(L, 1);
        if (!has)
            return luaL_error(L, "%s: field '%s' is required", label, f);
    }
    // The model: another creature row's look, or a GameObject of a stage or of an asset group (mod.json "groups").
    double modelType = -1, modelStage = -1;
    char modelObject[96] = {};
    lua_getfield(L, 1, "model");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            return luaL_error(L, "%s: 'model' must be a table: {type =} or {stage = | group =, object =}", label);
        const int mt = lua_gettop(L);
        modelType = optField(L, mt, "type", -1, label);
        modelStage = optField(L, mt, "stage", -1, label);
        lua_getfield(L, mt, "object");
        if (lua_type(L, -1) == LUA_TSTRING)
            std::snprintf(modelObject, sizeof modelObject, "%s", lua_tostring(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, mt, "group");
        if (lua_type(L, -1) == LUA_TSTRING) {
            std::string mod = modKeyOf(L), name = lua_tostring(L, -1);
            if (const std::size_t slash = name.find('/'); slash != std::string::npos) {
                mod = name.substr(0, slash);
                name = name.substr(slash + 1);
            }
            const int segment = nicoOverlay().modGroupSegment(mod, name);
            if (segment < 0)
                return luaL_error(L, "%s: no asset group '%s/%s' is loaded (mod.json \"groups\" lists them)", label,
                                  mod.c_str(), name.c_str());
            modelStage = segment;
        }
        lua_pop(L, 1);
        if (modelType < 0 && (modelStage < 0 || modelObject[0] == 0))
            return luaL_error(L, "%s: 'model' takes type, or stage or group with object", label);
    }
    lua_pop(L, 1);
    Pod p;
    begin(L, p, "creatures", "spawn", "wl_spawn");
    if (modelObject[0] != 0)
        std::snprintf(p.arg, sizeof p.arg, "%s", modelObject);
    add(p, type);
    add(p, optField(L, 1, "x", 0, label));
    add(p, optField(L, 1, "y", 0, label));
    add(p, optField(L, 1, "z", 0, label));
    add(p, optField(L, 1, "count", 1, label));
    add(p, optField(L, 1, "radius", 0, label));
    add(p, optField(L, 1, "height", 0, label));
    add(p, optField(L, 1, "range", 0, label));
    add(p, modelType);
    add(p, modelStage);
    add(p, persist ? 1 : 0);
    add(p, flag);
    if (!run(p))
        return fail(L, p);
    lua_pushinteger(L, static_cast<lua_Integer>(p.out[0]));
    return 1;
}

// creatures.despawn(id)
int luaDespawn(lua_State* L) {
    const lua_Integer id = luaL_checkinteger(L, 1);
    Pod p;
    begin(L, p, "creatures", "despawn", "wl_despawn");
    add(p, static_cast<double>(id));
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// creatures.remove(obj)
int luaRemove(lua_State* L) {
    const lua_Integer obj = luaL_checkinteger(L, 1);
    Pod p;
    begin(L, p, "creatures", "remove", "wl_remove");
    add(p, static_cast<double>(obj));
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// creatures.cut_tail(obj), creatures.eat_tail(obj)
int luaTailOp(lua_State* L, const char* fn, const char* op) {
    const lua_Integer obj = luaL_checkinteger(L, 1);
    Pod p;
    begin(L, p, "creatures", fn, op);
    add(p, static_cast<double>(obj));
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}
int luaCutTail(lua_State* L) {
    return luaTailOp(L, "cut_tail", "wl_cut_tail");
}
int luaEatTail(lua_State* L) {
    return luaTailOp(L, "eat_tail", "wl_eat_tail");
}

// creatures.restore() -> how many changes were undone
int luaRestore(lua_State* L) {
    Pod p;
    begin(L, p, "creatures", "restore", "wl_restore");
    if (!run(p))
        return fail(L, p);
    lua_pushinteger(L, static_cast<lua_Integer>(p.nout > 0 ? p.out[0] : 0));
    return 1;
}

// creatures.state() -> {active, locked, live, spawns, removed, tables, areas}
int luaWildState(lua_State* L) {
    Pod p;
    begin(L, p, "creatures", "state", "wl_state");
    if (!run(p))
        return fail(L, p);
    lua_createtable(L, 0, 7);
    static const char* const kKeys[] = {"active", "locked", "live", "spawns", "removed", "tables", "areas"};
    for (int i = 0; i < 7 && i < p.nout; ++i) {
        if (i < 2) {
            lua_pushboolean(L, p.out[i] != 0);
            lua_setfield(L, -2, kKeys[i]);
        } else {
            setInt(L, kKeys[i], p.out[i]);
        }
    }
    return 1;
}

// agro.state() -> {x, y, z, yaw, speed, riding, called, stand_by, life, player_mode} or nil
int luaAgroState(lua_State* L) {
    Pod p;
    begin(L, p, "agro", "state", "ag_state");
    if (!run(p))
        return fail(L, p);
    if (p.nout < 10 || p.out[0] == 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_createtable(L, 0, 11);
    setInt(L, "obj", p.out[0]);
    setNum(L, "x", p.out[1]);
    setNum(L, "y", p.out[2]);
    setNum(L, "z", p.out[3]);
    setNum(L, "yaw", p.out[4]);
    setNum(L, "speed", p.out[5]);
    lua_pushboolean(L, p.out[6] != 0);
    lua_setfield(L, -2, "riding");
    lua_pushboolean(L, p.out[7] != 0);
    lua_setfield(L, -2, "called");
    lua_pushboolean(L, p.out[8] != 0);
    lua_setfield(L, -2, "stand_by");
    setNum(L, "life", p.out[9]);
    lua_pushstring(L, p.outStr);
    lua_setfield(L, -2, "player_mode");
    return 1;
}

// agro.node(name) -> x, y, z, or nil
int luaAgroNode(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    Pod p;
    begin(L, p, "agro", "node", "ag_node");
    std::snprintf(p.arg, sizeof p.arg, "%s", name);
    if (!run(p))
        return fail(L, p);
    if (p.nout < 3) {
        lua_pushnil(L);
        return 1;
    }
    for (int i = 0; i < 3; ++i)
        lua_pushnumber(L, p.out[i]);
    return 3;
}

// agro.call()
int luaAgroCall(lua_State* L) {
    Pod p;
    begin(L, p, "agro", "call", "ag_call");
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// agro.place(x, y, z, [yaw])
int luaAgroPlace(lua_State* L) {
    const double x = luaL_checknumber(L, 1), y = luaL_checknumber(L, 2), z = luaL_checknumber(L, 3);
    const double yaw = luaL_optnumber(L, 4, 0);
    Pod p;
    begin(L, p, "agro", "place", "ag_place");
    add(p, x);
    add(p, y);
    add(p, z);
    add(p, yaw);
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

void argLine(lua_State* L, Pod& p, const char* key, const char* value) {
    const std::size_t used = std::strlen(p.arg);
    const int n = std::snprintf(p.arg + used, sizeof p.arg - used, "%s=%s\n", key, value);
    if (n < 0 || static_cast<std::size_t>(n) >= sizeof p.arg - used)
        luaL_error(L, "agro.mount: too many settings");
    if (std::strchr(value, '\n') != nullptr || std::strchr(key, '\n') != nullptr)
        luaL_error(L, "agro.mount: a name holds a line break");
}
const char* optString(lua_State* L, int t, const char* name) {
    lua_getfield(L, t, name);
    const char* v = nullptr;
    if (!lua_isnil(L, -1)) {
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "agro.mount: field '%s' must be a string", name);
        v = lua_tostring(L, -1);
    }
    lua_pop(L, 1);
    return v;
}

// agro.mount{ object, stage, motion_stage | group, map = {horse = motion}, gaits = {gait = motion}, hold, seat,
// seat_offset = {x, y, z}, scale, speed, bridle, control, orient, idle, walk, run, back, keys = {key = key name},
// speeds = {motion = play speed}, charge = {motion, speed, time, nodes = {node names}, radius} }
int luaAgroMount(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    Pod p;
    begin(L, p, "agro", "mount", "ag_mount");
    char num[64];
    for (const char* k :
         {"object", "hold", "hold_additive", "seat", "control", "orient", "idle", "walk", "run", "back"})
        if (const char* v = optString(L, 1, k))
            argLine(L, p, k, v);
    // A mod's asset group (mod.json "groups"; "mod/name" for another mod's) holds the model and its motions both.
    if (const char* gv = optString(L, 1, "group")) {
        std::string mod = modKeyOf(L), name = gv;
        if (const std::size_t slash = name.find('/'); slash != std::string::npos) {
            mod = name.substr(0, slash);
            name = name.substr(slash + 1);
        }
        const int segment = nicoOverlay().modGroupSegment(mod, name);
        if (segment < 0)
            luaL_error(L, "agro.mount: no asset group '%s/%s' is loaded (mod.json \"groups\" lists them)", mod.c_str(),
                       name.c_str());
        if (optString(L, 1, "object") == nullptr)
            luaL_error(L, "agro.mount: a group needs 'object', its game object");
        argLine(L, p, "group", (mod + "/" + name).c_str());
        std::snprintf(num, sizeof num, "%d", segment);
        argLine(L, p, "stage", num);
        argLine(L, p, "motion_stage", num);
    } else {
        for (const char* k : {"stage", "motion_stage"}) {
            lua_getfield(L, 1, k);
            if (!lua_isinteger(L, -1))
                luaL_error(L, "agro.mount: field '%s' must be a stage number (or give 'group')", k);
            std::snprintf(num, sizeof num, "%lld", static_cast<long long>(lua_tointeger(L, -1)));
            lua_pop(L, 1);
            argLine(L, p, k, num);
        }
    }
    lua_getfield(L, 1, "speed");
    const bool hasSpeed = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (hasSpeed) {
        std::snprintf(num, sizeof num, "%.6g", optField(L, 1, "speed", 1.0, "agro.mount"));
        argLine(L, p, "speed", num);
    }
    lua_getfield(L, 1, "gaits");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: gaits must be a table of gait = motion names");
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING)
                luaL_error(L, "agro.mount: gaits must be a table of gait = motion names");
            char key[96];
            std::snprintf(key, sizeof key, "g:%s", lua_tostring(L, -2));
            argLine(L, p, key, lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    // control = "colossus": the orient keys by what they ask, each motion's play speed, the charge.
    lua_getfield(L, 1, "keys");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: keys must be a table of key = orient key name");
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING)
                luaL_error(L, "agro.mount: keys must be a table of key = orient key name");
            char key[96];
            std::snprintf(key, sizeof key, "k:%s", lua_tostring(L, -2));
            argLine(L, p, key, lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "speeds");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: speeds must be a table of motion = play speed");
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || !lua_isnumber(L, -1))
                luaL_error(L, "agro.mount: speeds must be a table of motion = play speed");
            char key[96];
            std::snprintf(key, sizeof key, "s:%s", lua_tostring(L, -2));
            std::snprintf(num, sizeof num, "%.6g", lua_tonumber(L, -1));
            argLine(L, p, key, num);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "charge");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: charge must be a table { motion, speed, time, nodes, radius }");
        const int t = lua_gettop(L);
        if (const char* v = optString(L, t, "motion"))
            argLine(L, p, "charge_motion", v);
        if (const char* v = optString(L, t, "button")) {
            // The pad's buttons by the bit the game's button context names them with.
            static const char* const kPadBits[16] = {"l2",    "r2",     "l1",     "r1",  "triangle", "circle",
                                                     "cross", "square", "select", "l3",  "r3",       "start",
                                                     "up",    "right",  "down",   "left"};
            int bit = -1;
            for (int i = 0; i < 16; ++i)
                if (std::strcmp(v, kPadBits[i]) == 0)
                    bit = i;
            if (bit < 0)
                luaL_error(L, "agro.mount: charge.button must be a pad button (l3, r3, up, down, ...)");
            std::snprintf(num, sizeof num, "%d", bit);
            argLine(L, p, "charge_button", num);
        }
        for (const char* k : {"speed", "time", "radius"}) {
            lua_getfield(L, t, k);
            if (!lua_isnil(L, -1)) {
                if (!lua_isnumber(L, -1))
                    luaL_error(L, "agro.mount: charge.%s must be a number", k);
                char key[32];
                std::snprintf(key, sizeof key, "charge_%s", k);
                std::snprintf(num, sizeof num, "%.6g", lua_tonumber(L, -1));
                argLine(L, p, key, num);
            }
            lua_pop(L, 1);
        }
        lua_getfield(L, t, "nodes");
        if (!lua_isnil(L, -1)) {
            if (!lua_istable(L, -1))
                luaL_error(L, "agro.mount: charge.nodes must be a list of node names");
            std::string nodes;
            for (lua_Integer i = 1;; ++i) {
                lua_rawgeti(L, -1, i);
                if (lua_isnil(L, -1)) {
                    lua_pop(L, 1);
                    break;
                }
                if (lua_type(L, -1) != LUA_TSTRING || std::strchr(lua_tostring(L, -1), ',') != nullptr)
                    luaL_error(L, "agro.mount: charge.nodes must be a list of node names");
                nodes += (nodes.empty() ? "" : ",") + std::string(lua_tostring(L, -1));
                lua_pop(L, 1);
            }
            argLine(L, p, "charge_nodes", nodes.c_str());
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "scale");
    const bool hasScale = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (hasScale) {  // left out: the horse's root height / the character's (the game side's default)
        std::snprintf(num, sizeof num, "%.6g", optField(L, 1, "scale", 1.0, "agro.mount"));
        argLine(L, p, "scale", num);
    }
    lua_getfield(L, 1, "bridle");
    if (!lua_isnil(L, -1)) {
        if (!lua_isboolean(L, -1))
            luaL_error(L, "agro.mount: bridle must be true or false");
        argLine(L, p, "bridle", lua_toboolean(L, -1) ? "1" : "0");
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "seat_offset");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: seat_offset must be {x, y, z}");
        double v[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            lua_rawgeti(L, -1, i + 1);
            if (!lua_isnumber(L, -1))
                luaL_error(L, "agro.mount: seat_offset must be {x, y, z}");
            v[i] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        std::snprintf(num, sizeof num, "%.6g,%.6g,%.6g", v[0], v[1], v[2]);
        argLine(L, p, "seat_offset", num);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "bridle_fit");
    if (!lua_isnil(L, -1)) {
        // Three numbers: the reins reach from there to the rider's hands at any length.
        if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 3)
            luaL_error(L, "agro.mount: bridle_fit must be {x, y, z}");
        double v[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            lua_rawgeti(L, -1, i + 1);
            if (!lua_isnumber(L, -1))
                luaL_error(L, "agro.mount: bridle_fit must be {x, y, z}");
            v[i] = lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        std::snprintf(num, sizeof num, "%.6g,%.6g,%.6g", v[0], v[1], v[2]);
        argLine(L, p, "bridle_fit", num);
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "map");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "agro.mount: map must be a table of horse motion = motion names");
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING)
                luaL_error(L, "agro.mount: map must be a table of horse motion = motion names");
            char key[96];
            std::snprintf(key, sizeof key, "m:%s", lua_tostring(L, -2));
            argLine(L, p, key, lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// agro.unmount()
int luaAgroUnmount(lua_State* L) {
    Pod p;
    begin(L, p, "agro", "unmount", "ag_unmount");
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// agro.mount_state() -> {state, object, mapped, held, horse_motions, motions, seat_node} ; state "off" | "loading" |
// "ready" | "failed" (then `reason`)
int luaAgroMountState(lua_State* L) {
    Pod p;
    begin(L, p, "agro", "mount_state", "ag_mount_state");
    if (!run(p))
        return fail(L, p);
    static const char* const kSt[] = {"off", "loading", "ready", "failed"};
    const int st = p.nout > 0 ? static_cast<int>(p.out[0]) : 0;
    lua_createtable(L, 0, 8);
    lua_pushstring(L, kSt[st >= 0 && st < 4 ? st : 0]);
    lua_setfield(L, -2, "state");
    if (st == 3) {
        lua_pushstring(L, p.outStr);
        lua_setfield(L, -2, "reason");
    } else if (st != 0) {
        lua_pushstring(L, p.outStr);
        lua_setfield(L, -2, "object");
    }
    if (p.nout >= 7) {
        setInt(L, "obj", p.out[1]);
        setInt(L, "mapped", p.out[2]);
        setInt(L, "held", p.out[3]);
        setInt(L, "horse_motions", p.out[4]);
        setInt(L, "seat_node", p.out[5]);
        setInt(L, "motions", p.out[6]);
    }
    return 1;
}

}  // namespace

void modWildlifeOpen(lua_State* L) {
    static const luaL_Reg kCreatures[] = {{"kinds", luaKinds},     {"list", luaList},        {"spawn", luaSpawn},
                                          {"despawn", luaDespawn}, {"remove", luaRemove},    {"restore", luaRestore},
                                          {"state", luaWildState}, {"cut_tail", luaCutTail}, {"eat_tail", luaEatTail},
                                          {nullptr, nullptr}};
    luaL_newlib(L, kCreatures);
    lua_setglobal(L, "creatures");
    static const luaL_Reg kAgro[] = {{"state", luaAgroState},
                                     {"node", luaAgroNode},
                                     {"call", luaAgroCall},
                                     {"place", luaAgroPlace},
                                     {"mount", luaAgroMount},
                                     {"unmount", luaAgroUnmount},
                                     {"mount_state", luaAgroMountState},
                                     {nullptr, nullptr}};
    luaL_newlib(L, kAgro);
    lua_setglobal(L, "agro");
}

void modWildlifeForget(lua_State* L) {
    Pod p;
    std::snprintf(p.op, sizeof p.op, "wl_forget");
    std::snprintf(p.label, sizeof p.label, "creatures");
    std::snprintf(p.owner, sizeof p.owner, "%s", modKeyOf(L).c_str());
    run(p);
    Pod q;
    std::snprintf(q.op, sizeof q.op, "ag_forget");
    std::snprintf(q.label, sizeof q.label, "agro");
    std::snprintf(q.owner, sizeof q.owner, "%s", p.owner);
    run(q);
}

}  // namespace platform
}  // namespace kernel
