// The Lua `water` table. Built with /EHs like mod_lua_backend.cpp. The C functions
// fill one static call and raise only from frames that hold no C++ object, so a Lua error never leaves through a frame
// with a destructor to run.
#include "mod_water_lua_backend.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "mod_lua_include_backend.h"

#include "mod_ambient_lua_backend.h"
#include "mod_deprecated_backend.h"
#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

WaterDispatch g_dispatch = nullptr;

WaterCall& call() {
    static WaterCall c;
    return c;
}
char g_err[320];

WaterCall& begin(lua_State* L, const char* op) {
    WaterCall& c = call();
    c.op = op;
    c.owner = modKeyOf(L);
    c.name.clear();
    c.body = WaterBody{};
    c.x = c.z = 0;
    c.out.clear();
    c.outNames.clear();
    c.outStr.clear();
    c.err.clear();
    return c;
}

// False with g_err set: the caller raises it.
bool run(WaterCall& c) {
    if (g_dispatch == nullptr) {
        std::snprintf(g_err, sizeof g_err, "water.%s: this exe has no water support", c.op.c_str());
        return false;
    }
    if (!g_dispatch(c)) {
        std::snprintf(g_err, sizeof g_err, "water.%s: %s", c.op.c_str(), c.err.empty() ? "failed" : c.err.c_str());
        return false;
    }
    return true;
}
int raise(lua_State* L) {
    return luaL_error(L, "%s", g_err);
}

bool needsGame(const char* op) {
    if (g_modGameContext > 0)
        return true;
    std::snprintf(g_err, sizeof g_err, "water.%s: only from on_tick, an observer or a hook", op);
    return false;
}

bool has(lua_State* L, int t, const char* name) {
    lua_getfield(L, t, name);
    const bool h = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return h;
}
float num(lua_State* L, int t, const char* name, float def) {
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "water.add: '%s' must be a number", name);
        v = lua_tonumber(L, -1);
        if (!std::isfinite(v))
            luaL_error(L, "water.add: '%s' must be a finite number", name);
    }
    lua_pop(L, 1);
    return static_cast<float>(v);
}
// {x, z} or {x = , z = } at the stack top.
void pair(lua_State* L, const char* what, float& x, float& z) {
    const int t = lua_gettop(L);
    if (!lua_istable(L, t))
        luaL_error(L, "water.add: %s must be {x, z}", what);
    lua_rawgeti(L, t, 1);
    lua_rawgeti(L, t, 2);
    if (lua_isnumber(L, -2) && lua_isnumber(L, -1)) {
        x = static_cast<float>(lua_tonumber(L, -2));
        z = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 2);
        return;
    }
    lua_pop(L, 2);
    if (!has(L, t, "x") || !has(L, t, "z"))
        luaL_error(L, "water.add: %s must be {x, z}", what);
    x = num(L, t, "x", 0);
    z = num(L, t, "z", 0);
}

// The body's fields from the table at t: an area (w and d, r, or points), y, and an optional current.
void readBody(lua_State* L, int t, WaterBody& b) {
    if (!has(L, t, "y"))
        luaL_error(L, "water.add: a body needs y, the surface's height");
    b.y = num(L, t, "y", 0);
    lua_getfield(L, t, "points");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "water.add: 'points' must be a list of {x, z} corners");
        const int pt = lua_gettop(L);
        const lua_Integer n = luaL_len(L, pt);
        if (n < 3 || n > 256)
            luaL_error(L, "water.add: a polygon has 3 to 256 corners");
        b.kind = WaterBody::kPolygon;
        for (lua_Integer i = 1; i <= n; ++i) {
            lua_rawgeti(L, pt, i);
            float x = 0, z = 0;
            pair(L, "each corner", x, z);
            lua_pop(L, 1);
            b.pts.push_back(x);
            b.pts.push_back(z);
        }
        lua_pop(L, 1);
    } else {
        lua_pop(L, 1);
        if (!has(L, t, "x") || !has(L, t, "z"))
            luaL_error(L, "water.add: a body needs x and z (its centre) and w and d or r, or points");
        b.x = num(L, t, "x", 0);
        b.z = num(L, t, "z", 0);
        b.r = num(L, t, "r", 0);
        b.w = num(L, t, "w", 0);
        b.d = num(L, t, "d", 0);
        if (b.r > 0) {
            b.kind = WaterBody::kCircle;
        } else if (b.w > 0 && b.d > 0) {
            b.kind = WaterBody::kBox;
        } else {
            luaL_error(L, "water.add: a body is a box (w and d), a circle (r) or a polygon (points), sizes above 0");
        }
    }
    lua_getfield(L, t, "current");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "water.add: 'current' must be {x, z} in units a second, or {dir =, speed =}");
        const int ct = lua_gettop(L);
        if (has(L, ct, "speed")) {
            // dir: degrees, as the game's yaw: 0 along +z, 90 along +x
            const float dir = num(L, ct, "dir", 0) * 3.14159265358979f / 180.0f;
            const float speed = num(L, ct, "speed", 0);
            b.currentX = std::sin(dir) * speed;
            b.currentZ = std::cos(dir) * speed;
        } else {
            pair(L, "'current'", b.currentX, b.currentZ);
        }
    }
    lua_pop(L, 1);
    lua_getfield(L, t, "bed");
    if (lua_type(L, -1) == LUA_TSTRING) {
        if (std::string(lua_tostring(L, -1)) != "lake")
            luaL_error(L, "water.add: 'bed' must be \"lake\" (or false: the covered ground keeps its own)");
        b.bedLake = true;
    } else if (!lua_isnil(L, -1) && !(lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0)) {
        luaL_error(L, "water.add: 'bed' must be \"lake\" (or false: the covered ground keeps its own)");
    }
    lua_pop(L, 1);
    if (has(L, t, "draw"))
        luaL_error(L, "water.add: 'draw' is not a field; 'surface' names the surface's model (see the water tutorial)");
    lua_getfield(L, t, "surface");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1))
            luaL_error(L, "water.add: 'surface' must be {object =, group = | stage =, part =, index =}, as placed.add "
                          "takes a layout object, or {lake = true}");
        const int s = lua_gettop(L);
        b.hasSurface = true;
        lua_getfield(L, s, "lake");
        if (lua_type(L, -1) == LUA_TSTRING) {
            const std::string k = lua_tostring(L, -1);
            if (k != "pelagia" && k != "hydrus" && k != "avion")
                luaL_error(L, "water.add: the surface's 'lake' must be true, false, \"pelagia\" or \"avion\"");
            if (k == "hydrus")
                modDeprecated(L, "aom.WaterSurface.lake = \"hydrus\"", "\"pelagia\"", 3);
            b.surfLake = true;
            b.surfLakeSet = k == "avion" ? WaterBody::kLakeAvion : WaterBody::kLakePelagia;
        } else {
            if (!lua_isnil(L, -1) && !lua_isboolean(L, -1))
                luaL_error(L, "water.add: the surface's 'lake' must be true, false, \"pelagia\" or \"avion\"");
            b.surfLake = lua_toboolean(L, -1) != 0;
        }
        lua_pop(L, 1);
        lua_getfield(L, s, "texture_stages");
        if (!lua_isnil(L, -1)) {
            if (!lua_istable(L, -1))
                luaL_error(L, "water.add: the surface's 'texture_stages' must be a list of stage numbers");
            const int ts = lua_gettop(L);
            const lua_Integer n = luaL_len(L, ts);
            if (n > 8)
                luaL_error(L, "water.add: at most 8 texture_stages");
            for (lua_Integer i = 1; i <= n; ++i) {
                lua_rawgeti(L, ts, i);
                if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0)
                    luaL_error(L, "water.add: the surface's 'texture_stages' must be a list of stage numbers");
                b.texStages.push_back(static_cast<std::int32_t>(lua_tointeger(L, -1)));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
        lua_getfield(L, s, "object");
        if (lua_isnil(L, -1) && b.surfLake && b.surfLakeSet != WaterBody::kLakeShore) {
            luaL_error(L, "water.add: lake = \"pelagia\" or \"avion\" takes an object imported with that lake's "
                          "material (aom_water \"pelagia\" or \"avion\"): the game has no placeable surface with "
                          "those layers");
        }
        if (lua_isnil(L, -1) && b.surfLake) {
            lua_pop(L, 2);  // the game's own lake surface (mod_water_backend.h)
            return;
        }
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "water.add: the surface's 'object' must be a layout object's name (or leave it out with "
                          "lake = true)");
        b.surfObject = lua_tostring(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, s, "part");
        if (!lua_isnil(L, -1)) {
            if (lua_type(L, -1) != LUA_TSTRING)
                luaL_error(L, "water.add: the surface's 'part' must be a name");
            b.surfPart = lua_tostring(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, s, "index");
        if (!lua_isnil(L, -1) && !lua_isinteger(L, -1))
            luaL_error(L, "water.add: the surface's 'index' must be a part number from 1");
        b.surfIndex = static_cast<std::int32_t>(luaL_optinteger(L, -1, 1) - 1);
        lua_pop(L, 1);
        lua_getfield(L, s, "stage");
        if (!lua_isnil(L, -1) && !lua_isinteger(L, -1))
            luaL_error(L, "water.add: the surface's 'stage' must be a stage number");
        b.surfStage = static_cast<std::int32_t>(luaL_optinteger(L, -1, -1));
        lua_pop(L, 1);
        lua_getfield(L, s, "group");
        if (!lua_isnil(L, -1)) {
            if (lua_type(L, -1) != LUA_TSTRING)
                luaL_error(L, "water.add: the surface's 'group' must be an asset group's name");
            const std::string g = lua_tostring(L, -1);
            const std::size_t slash = g.find('/');
            b.surfMod = slash == std::string::npos ? modKeyOf(L) : g.substr(0, slash);
            b.surfGroup = slash == std::string::npos ? g : g.substr(slash + 1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

// The body's underwater look from the table at t into ambientCall(): nil the default ("underwater", the game's look
// under Pelagia's lake), false none, a table a look as ambient.set takes it. False when the body has none.
AmbientCall& ambientCall() {
    static AmbientCall c;
    return c;
}
bool readUnderwater(lua_State* L, int t) {
    AmbientCall& a = ambientCall();
    a = AmbientCall{};
    a.owner = modKeyOf(L);
    lua_getfield(L, t, "underwater");
    const int u = lua_gettop(L);
    bool on = true;
    if (lua_isnil(L, u)) {
        a.use = kUnderwaterLook;
        a.blend = kUnderwaterBlend;
    } else if (lua_isboolean(L, u) && !lua_toboolean(L, u)) {
        on = false;
    } else if (lua_istable(L, u)) {
        modAmbientReadLook(L, u, a, "underwater");
        if (!has(L, u, "blend"))
            a.blend = kUnderwaterBlend;
        if (a.use.empty() && a.look.fogMask == 0 && a.look.lightMask == 0 && a.look.skyMask == 0 &&
            a.look.soundMask == 0)
            luaL_error(L, "water.add: 'underwater' names fog, light, sky, music, sound or use (false: none)");
    } else {
        luaL_error(L, "water.add: 'underwater' must be a look as ambient.set takes it, or false");
    }
    lua_pop(L, 1);
    return on;
}

// water.add(name, {x =, z =, w =, d = | r = | points =, y =, current =})
int luaAdd(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (std::strlen(name) == 0 || std::strlen(name) > 63)
        return luaL_error(L, "water.add: a body's name is 1 to 63 characters");
    luaL_checktype(L, 2, LUA_TTABLE);
    WaterCall& c = begin(L, "add");
    c.name = name;
    readBody(L, 2, c.body);
    c.body.owner = c.owner;
    c.body.name = c.name;
    const bool look = readUnderwater(L, 2);
    if (!run(c))
        return raise(L);
    // the look under its surface (mod_ambient_backend.h): the body's own, or none
    AmbientCall& a = ambientCall();
    a.op = look ? "water_look" : "water_look_off";
    a.name = c.name;
    if (!modAmbientRun(a)) {
        std::snprintf(g_err, sizeof g_err, "water.add: underwater: %s", a.err.empty() ? "failed" : a.err.c_str());
        WaterCall& r = begin(L, "remove");
        r.name = name;
        run(r);
        return raise(L);
    }
    lua_pushboolean(L, 1);
    return 1;
}
// The body's underwater look goes with it ("" every body of the mod).
void dropLook(lua_State* L, const char* name) {
    AmbientCall& a = ambientCall();
    a = AmbientCall{};
    a.owner = modKeyOf(L);
    a.op = name != nullptr ? "water_look_off" : "water_looks_clear";
    a.name = name != nullptr ? name : "";
    modAmbientRun(a);
}
// water.remove(name)
int luaRemove(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    WaterCall& c = begin(L, "remove");
    c.name = name;
    if (!run(c))
        return raise(L);
    dropLook(L, name);
    lua_pushboolean(L, c.out.empty() ? 0 : c.out[0] != 0);
    return 1;
}
// water.clear()
int luaClear(lua_State* L) {
    WaterCall& c = begin(L, "clear");
    if (!run(c))
        return raise(L);
    dropLook(L, nullptr);
    lua_pushinteger(L, c.out.empty() ? 0 : static_cast<lua_Integer>(c.out[0]));
    return 1;
}
// water.list(): every body, each {name, mod, kind, y, current = {x, z}, surface}
int luaList(lua_State* L) {
    WaterCall& c = begin(L, "list");
    if (!run(c))
        return raise(L);
    // out per body: kind, y, current x, current z; outNames: owner, name, surface model's id per body
    const std::size_t n = c.out.size() / 4;
    lua_createtable(L, static_cast<int>(n), 0);
    for (std::size_t i = 0; i < n && 3 * i + 2 < c.outNames.size(); ++i) {
        const double* v = c.out.data() + 4 * i;
        lua_createtable(L, 0, 6);
        lua_pushstring(L, c.outNames[3 * i + 1].c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L, c.outNames[3 * i].c_str());
        lua_setfield(L, -2, "mod");
        if (!c.outNames[3 * i + 2].empty()) {
            lua_pushstring(L, c.outNames[3 * i + 2].c_str());
            lua_setfield(L, -2, "surface");
        }
        const int kind = static_cast<int>(v[0]);
        lua_pushstring(L, kind == WaterBody::kBox ? "box" : kind == WaterBody::kCircle ? "circle" : "polygon");
        lua_setfield(L, -2, "kind");
        lua_pushnumber(L, v[1]);
        lua_setfield(L, -2, "y");
        lua_createtable(L, 2, 0);
        lua_pushnumber(L, v[2]);
        lua_rawseti(L, -2, 1);
        lua_pushnumber(L, v[3]);
        lua_rawseti(L, -2, 2);
        lua_setfield(L, -2, "current");
        lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}
// water.at(x, z): the surface of the mod body there and its name, nil when none
int luaAt(lua_State* L) {
    const double x = luaL_checknumber(L, 1);
    const double z = luaL_checknumber(L, 2);
    WaterCall& c = begin(L, "at");
    c.x = static_cast<float>(x);
    c.z = static_cast<float>(z);
    if (!run(c))
        return raise(L);
    if (c.out.empty()) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, c.out[0]);
    lua_pushstring(L, c.outStr.c_str());
    return 2;
}
// water.state(): the player's water as the game holds it
int luaPlayerState(lua_State* L) {
    if (!needsGame("state"))
        return raise(L);
    WaterCall& c = begin(L, "state");
    if (!run(c))
        return raise(L);
    // out: in, surface, depth, intrusion, x, y, z; outStr "mode|body"
    if (c.out.size() < 7) {
        std::snprintf(g_err, sizeof g_err, "water.state: short answer");
        return raise(L);
    }
    const double* v = c.out.data();
    lua_createtable(L, 0, 8);
    lua_pushboolean(L, v[0] != 0);
    lua_setfield(L, -2, "in_water");
    lua_pushnumber(L, v[1]);
    lua_setfield(L, -2, "surface");
    lua_pushnumber(L, v[2]);
    lua_setfield(L, -2, "depth");
    lua_pushnumber(L, v[3]);
    lua_setfield(L, -2, "intrusion");
    lua_pushnumber(L, v[4]);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, v[5]);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, v[6]);
    lua_setfield(L, -2, "z");
    const std::string& s = c.outStr;
    const std::size_t bar = s.find('|');
    lua_pushlstring(L, s.data(), bar == std::string::npos ? s.size() : bar);
    lua_setfield(L, -2, "mode");
    if (bar != std::string::npos && bar + 1 < s.size()) {
        lua_pushstring(L, s.c_str() + bar + 1);
        lua_setfield(L, -2, "body");
    }
    return 1;
}

}  // namespace

void modWaterSetDispatch(WaterDispatch fn) {
    g_dispatch = fn;
}
bool modWaterRun(WaterCall& c) {
    if (g_dispatch == nullptr) {
        c.err = "this exe has no water support";
        return false;
    }
    return g_dispatch(c);
}
void modWaterOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {{"add", luaAdd}, {"remove", luaRemove},     {"clear", luaClear}, {"list", luaList},
                                    {"at", luaAt},   {"state", luaPlayerState}, {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "water");
}
void modWaterForget(lua_State* L) {
    if (g_dispatch == nullptr)
        return;
    WaterCall& c = begin(L, "clear");
    g_dispatch(c);
}

}  // namespace platform
}  // namespace kernel
