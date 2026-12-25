// The Lua `ball` table. Built with /EHs like mod_lua_backend.cpp. Each C function
// parses its arguments into a plain buffer and raises only after the call's C++ objects are gone (run), so a Lua
// error never leaves through a frame holding one.
#include "mod_ball_lua_backend.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "mod_lua_include_backend.h"

#include "mod_colossus_lua_backend.h"
#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

constexpr int kMaxOut = 4096;

struct Pod {
    char op[16] = {};
    char label[24] = {};
    int nnum = 0;
    double num[kBallFieldCount] = {};
    char str[768] = {};  // owner, then the name and the object's fields after \x1f each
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
    c.str = p.str;
    const bool ok = modColossusCall(c);
    p.nout = static_cast<int>(c.out.size() < static_cast<std::size_t>(kMaxOut) ? c.out.size() : kMaxOut);
    for (int i = 0; i < p.nout; ++i)
        p.out[i] = c.out[static_cast<std::size_t>(i)];
    std::snprintf(p.outStr, sizeof p.outStr, "%s", c.outStr.c_str());
    if (!ok)
        std::snprintf(p.err, sizeof p.err, "%s: %s", p.label, c.err.empty() ? "failed" : c.err.c_str());
    return ok;
}

void begin(lua_State* L, Pod& p, const char* fn, const char* op, bool game) {
    std::snprintf(p.op, sizeof p.op, "%s", op);
    std::snprintf(p.label, sizeof p.label, "ball.%s", fn);
    if (game && g_modGameContext <= 0)
        luaL_error(L, "ball.%s: only from on_tick, an observer or a hook", fn);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
}
// The owner, then the ball's name.
void named(lua_State* L, Pod& p, const char* name) {
    if (std::strlen(name) == 0 || std::strlen(name) > 63 || std::strchr(name, '\x1f') != nullptr)
        luaL_error(L, "%s: a ball's name is 1 to 63 characters", p.label);
    std::strncat(p.str, "\x1f", sizeof p.str - std::strlen(p.str) - 1);
    std::strncat(p.str, name, sizeof p.str - std::strlen(p.str) - 1);
}
int fail(lua_State* L, const Pod& p) {
    return luaL_error(L, "%s", p.err);
}

// A number field of the table at t into num[i]; NaN when it is left out.
void field(lua_State* L, Pod& p, int t, const char* name, int i) {
    lua_getfield(L, t, name);
    double v = NAN;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "%s: '%s' must be a number", p.label, name);
        v = lua_tonumber(L, -1);
        if (!std::isfinite(v))
            luaL_error(L, "%s: '%s' must be a finite number", p.label, name);
    }
    lua_pop(L, 1);
    p.num[i] = v;
}
// Every number a ball takes, from the table at t.
void fields(lua_State* L, Pod& p, int t) {
    p.nnum = kBallFieldCount;
    static const struct {
        const char* name;
        int i;
    } kFields[] = {{"x", kBallX},
                   {"y", kBallY},
                   {"z", kBallZ},
                   {"vx", kBallVX},
                   {"vy", kBallVY},
                   {"vz", kBallVZ},
                   {"radius", kBallRadius},
                   {"mass", kBallMass},
                   {"bounce", kBallBounce},
                   {"friction", kBallFriction},
                   {"drag", kBallDrag},
                   {"water_drag", kBallWaterDrag},
                   {"buoyancy", kBallBuoyancy},
                   {"push", kBallPush},
                   {"knock", kBallKnock},
                   {"water_fx", kBallWaterFx}};
    for (const auto& f : kFields)
        field(L, p, t, f.name, f.i);
    if (!std::isnan(p.num[kBallRadius]) && (p.num[kBallRadius] < 0.05 || p.num[kBallRadius] > 20))
        luaL_error(L, "%s: 'radius' is 0.05 to 20", p.label);
    if (!std::isnan(p.num[kBallMass]) && p.num[kBallMass] <= 0)
        luaL_error(L, "%s: 'mass' must be above 0", p.label);
    if (!std::isnan(p.num[kBallBounce]) && (p.num[kBallBounce] < 0 || p.num[kBallBounce] > 1))
        luaL_error(L, "%s: 'bounce' is 0 to 1", p.label);
    for (const char* k : {"friction", "drag", "water_drag", "buoyancy", "water_fx"}) {
        lua_getfield(L, t, k);
        const bool neg = lua_isnumber(L, -1) && lua_tonumber(L, -1) < 0;
        lua_pop(L, 1);
        if (neg)
            luaL_error(L, "%s: '%s' must be 0 or more", p.label, k);
    }
    p.num[kBallIndex] = NAN;
    p.num[kBallStage] = NAN;
}
// A string field of the table at t appended to str after a \x1f ("" when left out).
void text(lua_State* L, Pod& p, int t, const char* name) {
    lua_getfield(L, t, name);
    const char* s = "";
    if (!lua_isnil(L, -1)) {
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "%s: '%s' must be a name", p.label, name);
        s = lua_tostring(L, -1);
        if (std::strchr(s, '\x1f') != nullptr || std::strlen(s) > 120)
            luaL_error(L, "%s: '%s' is not a usable name", p.label, name);
    }
    std::strncat(p.str, "\x1f", sizeof p.str - std::strlen(p.str) - 1);
    std::strncat(p.str, s, sizeof p.str - std::strlen(p.str) - 1);
    lua_pop(L, 1);
}

// ball.add(name, {x =, y =, z =, radius =, ..., object =, group = | stage =, part =, index =})
int luaAdd(lua_State* L) {
    Pod p;
    begin(L, p, "add", "bl_add", true);
    named(L, p, luaL_checkstring(L, 1));
    luaL_checktype(L, 2, LUA_TTABLE);
    fields(L, p, 2);
    if (std::isnan(p.num[kBallX]) || std::isnan(p.num[kBallY]) || std::isnan(p.num[kBallZ]))
        return luaL_error(L, "ball.add: a ball needs x, y and z, its centre's place");
    // its drawn object, as placed.add takes a layout object: object, part, then the group's mod and name
    text(L, p, 2, "object");
    text(L, p, 2, "part");
    // the group: "name" (this mod's) or "mod/name", as the group's mod and name
    lua_getfield(L, 2, "group");
    if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TSTRING)
        return luaL_error(L, "ball.add: 'group' must be an asset group's name");
    const char* g = lua_isnil(L, -1) ? nullptr : lua_tostring(L, -1);
    if (g != nullptr && (std::strchr(g, '\x1f') != nullptr || std::strlen(g) > 120))
        return luaL_error(L, "ball.add: 'group' is not a usable name");
    char mod[128] = {}, group[128] = {};
    if (g != nullptr) {
        const char* slash = std::strchr(g, '/');
        if (slash == nullptr) {
            std::snprintf(mod, sizeof mod, "%s", modKeyOf(L).c_str());
            std::snprintf(group, sizeof group, "%s", g);
        } else {
            std::snprintf(mod, sizeof mod, "%.*s", static_cast<int>(slash - g), g);
            std::snprintf(group, sizeof group, "%s", slash + 1);
        }
    }
    lua_pop(L, 1);
    const std::size_t at = std::strlen(p.str);
    std::snprintf(p.str + at, sizeof p.str - at, "\x1f%s\x1f%s", mod, group);
    lua_getfield(L, 2, "index");
    if (!lua_isnil(L, -1) && !lua_isinteger(L, -1))
        return luaL_error(L, "ball.add: 'index' must be a part number from 1");
    p.num[kBallIndex] = static_cast<double>(luaL_optinteger(L, -1, 1) - 1);
    lua_pop(L, 1);
    lua_getfield(L, 2, "stage");
    if (!lua_isnil(L, -1) && !lua_isinteger(L, -1))
        return luaL_error(L, "ball.add: 'stage' must be a stage number");
    p.num[kBallStage] = static_cast<double>(luaL_optinteger(L, -1, -1));
    lua_pop(L, 1);
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// ball.set(name, {x =, ..., vx =, ..., radius =, ...})
int luaSet(lua_State* L) {
    Pod p;
    begin(L, p, "set", "bl_set", true);
    named(L, p, luaL_checkstring(L, 1));
    luaL_checktype(L, 2, LUA_TTABLE);
    fields(L, p, 2);
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

// ball.push(name, x, y, z): an impulse, its velocity changed by (x, y, z) / mass
int luaPush(lua_State* L) {
    Pod p;
    begin(L, p, "push", "bl_push", true);
    named(L, p, luaL_checkstring(L, 1));
    p.nnum = 3;
    for (int i = 0; i < 3; ++i) {
        p.num[i] = luaL_checknumber(L, 2 + i);
        if (!std::isfinite(p.num[i]))
            return luaL_error(L, "ball.push: the push must be finite");
    }
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, 1);
    return 1;
}

void setNum(lua_State* L, const char* k, double v) {
    lua_pushnumber(L, v);
    lua_setfield(L, -2, k);
}
void setInt(lua_State* L, const char* k, double v) {
    lua_pushinteger(L, static_cast<lua_Integer>(v));
    lua_setfield(L, -2, k);
}
void setBool(lua_State* L, const char* k, double v) {
    lua_pushboolean(L, v != 0);
    lua_setfield(L, -2, k);
}

// ball.state(name) -> {x, y, z, vx, vy, vz, speed, spin, on_ground, ground, slope, in_water, surface, depth, asleep,
// drawn, bounces, walls, pushes, knocks, entries, radius, mass, held, meets, turn, object, ripples, wakes, splashes,
// water_fx, fx_live, fx_step, fx_skipped, fx} or nil
int luaState(lua_State* L) {
    Pod p;
    begin(L, p, "state", "bl_state", false);
    named(L, p, luaL_checkstring(L, 1));
    if (!run(p))
        return fail(L, p);
    if (p.nout < kBsCount) {
        lua_pushnil(L);
        return 1;
    }
    const double* v = p.out;
    lua_createtable(L, 0, 35);
    setNum(L, "x", v[kBsX]);
    setNum(L, "y", v[kBsY]);
    setNum(L, "z", v[kBsZ]);
    setNum(L, "vx", v[kBsVX]);
    setNum(L, "vy", v[kBsVY]);
    setNum(L, "vz", v[kBsVZ]);
    setNum(L, "speed", std::sqrt(v[kBsVX] * v[kBsVX] + v[kBsVY] * v[kBsVY] + v[kBsVZ] * v[kBsVZ]));
    setNum(L, "spin", v[kBsSpin]);
    setBool(L, "on_ground", v[kBsOnGround]);
    if (std::isfinite(v[kBsGroundY])) {
        setNum(L, "ground", v[kBsGroundY]);
        setNum(L, "slope", v[kBsSlope]);
    }
    setBool(L, "in_water", v[kBsInWater]);
    if (std::isfinite(v[kBsSurfaceY])) {
        setNum(L, "surface", v[kBsSurfaceY]);
        setNum(L, "depth", v[kBsDepth]);
    }
    setBool(L, "asleep", v[kBsAsleep]);
    setBool(L, "drawn", v[kBsDrawn]);
    setInt(L, "bounces", v[kBsBounces]);
    setInt(L, "walls", v[kBsWalls]);
    setInt(L, "pushes", v[kBsPushes]);
    setInt(L, "knocks", v[kBsKnocks]);
    setInt(L, "entries", v[kBsEntries]);
    setNum(L, "radius", v[kBsRadius]);
    setNum(L, "mass", v[kBsMass]);
    setBool(L, "held", v[kBsHeld]);
    setInt(L, "meets", v[kBsMeets]);
    if (std::isfinite(v[kBsTurnW])) {
        lua_createtable(L, 4, 0);
        for (int k = 0; k < 4; ++k) {
            lua_pushnumber(L, v[kBsTurnX + k]);
            lua_rawseti(L, -2, k + 1);
        }
        lua_setfield(L, -2, "turn");
    }
    if (p.outStr[0] != 0) {
        lua_pushstring(L, p.outStr);
        lua_setfield(L, -2, "object");
    }
    setInt(L, "ripples", v[kBsRipples]);
    setInt(L, "wakes", v[kBsWakes]);
    setInt(L, "splashes", v[kBsSplashes]);
    setNum(L, "water_fx", v[kBsWaterFx]);
    setInt(L, "fx_live", v[kBsFxLive]);
    setInt(L, "fx_step", v[kBsFxStep]);
    setInt(L, "fx_skipped", v[kBsFxSkipped]);
    const int n = static_cast<int>(v[kBsFxCount]);
    lua_createtable(L, n > 0 ? n : 0, 0);
    for (int i = 0; i < n && kBsCount + (i + 1) * kBsFxFields <= p.nout; ++i) {
        const double* f = v + kBsCount + i * kBsFxFields;
        static const char* const kKinds[] = {"", "ring", "wake", "splash"};
        const int kind = static_cast<int>(f[kBfKind]);
        lua_createtable(L, 0, 6);
        lua_pushstring(L, kind >= 1 && kind <= 3 ? kKinds[kind] : "");
        lua_setfield(L, -2, "kind");
        setNum(L, "x", f[kBfX]);
        setNum(L, "y", f[kBfY]);
        setNum(L, "z", f[kBfZ]);
        if (std::isfinite(f[kBfSurface]))
            setNum(L, "surface", f[kBfSurface]);
        setNum(L, "scale", f[kBfScale]);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "fx");
    return 1;
}

// ball.remove(name) -> true if there was one
int luaRemove(lua_State* L) {
    Pod p;
    begin(L, p, "remove", "bl_remove", false);
    named(L, p, luaL_checkstring(L, 1));
    if (!run(p))
        return fail(L, p);
    lua_pushboolean(L, p.nout > 0 && p.out[0] != 0);
    return 1;
}

// ball.clear() -> the count removed
int luaClear(lua_State* L) {
    Pod p;
    begin(L, p, "clear", "bl_clear", false);
    if (!run(p))
        return fail(L, p);
    lua_pushinteger(L, p.nout > 0 ? static_cast<lua_Integer>(p.out[0]) : 0);
    return 1;
}

// ball.list() -> {{name, mod, x, y, z, radius, drawn}}
int luaList(lua_State* L) {
    Pod p;
    begin(L, p, "list", "bl_list", false);
    if (!run(p))
        return fail(L, p);
    constexpr int kRow = 5;
    const int n = p.nout / kRow;
    lua_createtable(L, n, 0);
    const char* at = p.outStr;
    for (int i = 0; i < n && at != nullptr && *at != 0; ++i) {
        const char* sep = std::strchr(at, '\x1f');
        const char* end = std::strchr(at, '\x1e');
        if (sep == nullptr || end == nullptr || sep > end)
            break;
        const double* v = p.out + i * kRow;
        lua_createtable(L, 0, 7);
        lua_pushlstring(L, sep + 1, static_cast<std::size_t>(end - sep - 1));
        lua_setfield(L, -2, "name");
        lua_pushlstring(L, at, static_cast<std::size_t>(sep - at));
        lua_setfield(L, -2, "mod");
        setNum(L, "x", v[0]);
        setNum(L, "y", v[1]);
        setNum(L, "z", v[2]);
        setNum(L, "radius", v[3]);
        setBool(L, "drawn", v[4]);
        lua_rawseti(L, -2, i + 1);
        at = end + 1;
    }
    return 1;
}

}  // namespace

void modBallOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {{"add", luaAdd},       {"set", luaSet},     {"push", luaPush}, {"state", luaState},
                                    {"remove", luaRemove}, {"clear", luaClear}, {"list", luaList}, {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "ball");
}

void modBallForget(lua_State* L) {
    Pod p;
    std::snprintf(p.op, sizeof p.op, "bl_forget");
    std::snprintf(p.label, sizeof p.label, "ball");
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
    run(p);
}

}  // namespace platform
}  // namespace kernel
