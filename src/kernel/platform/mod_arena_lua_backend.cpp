// The Lua `arena` table. Built with /EHs like mod_lua_backend.cpp. Every C
// function parses its arguments into a plain buffer first and raises only after the C++ objects of a call are gone
// (runPod), so a Lua error never leaves through a frame holding one.
#include "mod_arena_lua_backend.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "mod_lua_include_backend.h"

#include "../io/nico_overlay_backend.h"
#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

ArenaDispatch g_dispatch = nullptr;
lua_State* g_owner = nullptr;  // the state whose arena stands
bool g_ambient = false;        // its arena.enter set the look (ambient.set), so arena.leave resets it
int g_water = LUA_NOREF;       // the names of the water bodies its arena.enter added (water.add), for arena.leave

constexpr int kMaxPieces = 128;
constexpr int kMaxStages = 8;

struct PodPiece {
    char object[64];
    char part[64];
    int index;
    float pos[3], yaw, pitch, roll, sx, sy, sz;
};
struct Pod {
    char op[16];
    char str[64];
    int nnum;
    double num[16];
    int npieces;
    PodPiece pieces[kMaxPieces];
    int nstages;
    int stages[kMaxStages];
    int nout;
    double out[16];
    char outStr[160];
    char err[256];
};
// One call at a time on the game's thread; too large for a fiber's frame.
Pod& pod() {
    static Pod p;
    return p;
}

bool runPod(Pod& p) {
    if (g_dispatch == nullptr) {
        std::snprintf(p.err, sizeof p.err, "arena.%s: this exe has no arena support", p.op);
        return false;
    }
    ArenaCall c;
    c.op = p.op;
    c.str = p.str;
    c.num.assign(p.num, p.num + p.nnum);
    for (int i = 0; i < p.npieces; ++i) {
        const PodPiece& s = p.pieces[i];
        ArenaPiece a;
        a.object = s.object;
        a.part = s.part;
        a.index = s.index;
        for (int k = 0; k < 3; ++k)
            a.pos[k] = s.pos[k];
        a.yaw = s.yaw;
        a.pitch = s.pitch;
        a.roll = s.roll;
        a.sx = s.sx;
        a.sy = s.sy;
        a.sz = s.sz;
        c.pieces.push_back(a);
    }
    c.stages.assign(p.stages, p.stages + p.nstages);
    const bool ok = g_dispatch(c);
    p.nout = static_cast<int>(c.out.size() < 16 ? c.out.size() : 16);
    for (int i = 0; i < p.nout; ++i)
        p.out[i] = c.out[static_cast<std::size_t>(i)];
    std::snprintf(p.outStr, sizeof p.outStr, "%s", c.outStr.c_str());
    if (!ok)
        std::snprintf(p.err, sizeof p.err, "arena.%s: %s", p.op, c.err.empty() ? "failed" : c.err.c_str());
    return ok;
}

Pod& begin(lua_State* L, const char* op, bool needsGame) {
    Pod& p = pod();
    p.nnum = p.npieces = p.nstages = p.nout = 0;
    p.str[0] = p.outStr[0] = p.err[0] = '\0';
    std::snprintf(p.op, sizeof p.op, "%s", op);
    if (needsGame && g_modGameContext <= 0)
        luaL_error(L, "arena.%s: only from on_tick, an observer or a hook", op);
    return p;
}
void addNum(Pod& p, double v) {
    if (p.nnum < 16)
        p.num[p.nnum++] = v;
}
double field(lua_State* L, int t, const char* name, double def) {
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "arena: field '%s' must be a number", name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}
// Raises on failure, else pushes the results and returns their count.
int callAndPush(lua_State* L, Pod& p) {
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    for (int i = 0; i < p.nout; ++i)
        lua_pushnumber(L, p.out[i]);
    return p.nout;
}
// Nil when the call found nothing (no results), else its results.
int callOrNil(lua_State* L, Pod& p) {
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    if (p.nout == 0) {
        lua_pushnil(L);
        return 1;
    }
    for (int i = 0; i < p.nout; ++i)
        lua_pushnumber(L, p.out[i]);
    return p.nout;
}

void readPiece(lua_State* L, int t, PodPiece& s) {
    std::memset(&s, 0, sizeof s);
    lua_getfield(L, t, "object");
    const char* object = lua_tostring(L, -1);
    if (object == nullptr || std::strlen(object) >= sizeof s.object)
        luaL_error(L, "arena.enter: a piece's 'object' must be a layout object's name such as \"END_HOME_PLAYABLE1\"");
    std::snprintf(s.object, sizeof s.object, "%s", object);
    lua_pop(L, 1);
    lua_getfield(L, t, "part");
    if (lua_type(L, -1) == LUA_TSTRING) {
        const char* part = lua_tostring(L, -1);
        if (std::strlen(part) >= sizeof s.part)
            luaL_error(L, "arena.enter: a piece's 'part' name is too long");
        std::snprintf(s.part, sizeof s.part, "%s", part);
        s.index = 0;
    } else if (lua_isinteger(L, -1)) {
        s.index = static_cast<int>(lua_tointeger(L, -1)) - 1;
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "arena.enter: a piece's 'part' must be a part name or a number from 1");
    }
    lua_pop(L, 1);
    s.pos[0] = static_cast<float>(field(L, t, "x", 0));
    s.pos[1] = static_cast<float>(field(L, t, "y", 0));
    s.pos[2] = static_cast<float>(field(L, t, "z", 0));
    s.yaw = static_cast<float>(field(L, t, "yaw", 0));
    s.pitch = static_cast<float>(field(L, t, "pitch", 0));
    s.roll = static_cast<float>(field(L, t, "roll", 0));
    const double scale = field(L, t, "scale", 1);
    s.sx = static_cast<float>(field(L, t, "sx", scale));
    s.sy = static_cast<float>(field(L, t, "sy", scale));
    s.sz = static_cast<float>(field(L, t, "sz", scale));
    if (!(s.sx > 0 && s.sy > 0 && s.sz > 0))
        luaL_error(L, "arena.enter: a piece's scale must be positive");
}

void enterWater(lua_State* L);

// arena.enter{stages=, groups=, origin={x,y,z}, start={x,[y],z,yaw}, fall=-60, horse=true|{x,z,yaw}, pieces={...}}
int luaArenaEnter(lua_State* L) {
    Pod& p = begin(L, "enter", true);
    luaL_checktype(L, 1, LUA_TTABLE);
    std::snprintf(p.str, sizeof p.str, "%s", modKeyOf(L).c_str());
    lua_getfield(L, 1, "stages");
    if (lua_istable(L, -1)) {
        const int n = static_cast<int>(lua_rawlen(L, -1));
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, -1, i);
            if (!lua_isinteger(L, -1) || p.nstages >= kMaxStages)
                luaL_error(L, "arena.enter: 'stages' must list at most %d stage numbers", kMaxStages);
            p.stages[p.nstages++] = static_cast<int>(lua_tointeger(L, -1));
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "arena.enter: 'stages' must be a list of stage numbers");
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "groups");
    if (lua_istable(L, -1)) {
        const int n = static_cast<int>(lua_rawlen(L, -1));
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, -1, i);
            const char* g = lua_tostring(L, -1);
            if (g == nullptr || p.nstages >= kMaxStages)
                luaL_error(L, "arena.enter: 'groups' must list at most %d asset group names", kMaxStages);
            // An asset group of this mod ("name") or another ("mod/name"), from mod.json "groups".
            char mod[64], name[64];
            const char* slash = std::strchr(g, '/');
            if (slash != nullptr) {
                std::snprintf(mod, sizeof mod, "%.*s", static_cast<int>(slash - g), g);
                std::snprintf(name, sizeof name, "%s", slash + 1);
            } else {
                std::snprintf(mod, sizeof mod, "%s", p.str);
                std::snprintf(name, sizeof name, "%s", g);
            }
            const int segment = nicoOverlay().modGroupSegment(mod, name, nullptr);
            if (segment < 0)
                luaL_error(L,
                           "arena.enter: no asset group '%s/%s' is loaded (mod.json \"groups\" lists them; they load "
                           "when the game starts)",
                           mod, name);
            p.stages[p.nstages++] = segment;
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "arena.enter: 'groups' must be a list of asset group names");
    }
    lua_pop(L, 1);
    double origin[3] = {0, 1500, 0};
    bool hasOrigin = false;
    lua_getfield(L, 1, "origin");
    if (lua_istable(L, -1)) {
        hasOrigin = true;
        origin[0] = field(L, -1, "x", origin[0]);
        origin[1] = field(L, -1, "y", origin[1]);
        origin[2] = field(L, -1, "z", origin[2]);
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "arena.enter: 'origin' must be a table {x=, y=, z=}");
    }
    lua_pop(L, 1);
    for (double v : origin)
        addNum(p, v);
    double start[4] = {0, 0, 0, 0};
    bool hasY = false;
    lua_getfield(L, 1, "start");
    if (lua_istable(L, -1)) {
        start[0] = field(L, -1, "x", 0);
        lua_getfield(L, -1, "y");
        hasY = !lua_isnil(L, -1);
        lua_pop(L, 1);
        start[1] = field(L, -1, "y", 0);
        start[2] = field(L, -1, "z", 0);
        start[3] = field(L, -1, "yaw", 0);
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "arena.enter: 'start' must be a table {x=, [y=], z=, yaw=}");
    }
    lua_pop(L, 1);
    for (double v : start)
        addNum(p, v);
    addNum(p, hasY ? 1 : 0);
    addNum(p, field(L, 1, "fall", -60));
    addNum(p, hasOrigin ? 1 : 0);
    // horse: true brings Agro beside the start, {x=, z=, yaw=} to an arena-local spot; she comes anyway when the
    // player rides her into the arena.
    lua_getfield(L, 1, "horse");
    if (lua_istable(L, -1)) {
        addNum(p, 2);
        addNum(p, field(L, -1, "x", 0));
        addNum(p, field(L, -1, "z", 0));
        addNum(p, field(L, -1, "yaw", start[3]));
    } else if (lua_isboolean(L, -1) || lua_isnil(L, -1)) {
        addNum(p, lua_toboolean(L, -1) ? 1 : 0);
        for (int i = 0; i < 3; ++i)
            addNum(p, 0);
    } else {
        luaL_error(L, "arena.enter: 'horse' must be true, false or a spot {x=, z=, yaw=}");
    }
    lua_pop(L, 1);
    lua_getfield(L, 1, "pieces");
    if (!lua_istable(L, -1))
        luaL_error(L, "arena.enter: 'pieces' must be a list of {object=, [part=], x=, y=, z=, ...}");
    const int n = static_cast<int>(lua_rawlen(L, -1));
    if (n < 1 || n > kMaxPieces)
        luaL_error(L, "arena.enter: 1 to %d pieces", kMaxPieces);
    for (int i = 1; i <= n; ++i) {
        lua_rawgeti(L, -1, i);
        if (!lua_istable(L, -1))
            luaL_error(L, "arena.enter: piece %d is not a table", i);
        readPiece(L, lua_gettop(L), p.pieces[p.npieces++]);
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    // ambient: a look (ambient.set's table) or a game area's set (ambient.use's name), in force while the arena stands
    lua_getfield(L, 1, "ambient");
    int ambientType = lua_type(L, -1);
    // music and sound: the look's music and ambient sound (a shallow copy of the look with them on top)
    lua_getfield(L, 1, "music");
    lua_getfield(L, 1, "sound");
    if (!lua_isnil(L, -1) || !lua_isnil(L, -2)) {
        const int look = lua_gettop(L) - 2;
        lua_newtable(L);
        if (ambientType == LUA_TTABLE) {
            lua_pushnil(L);
            while (lua_next(L, look) != 0) {
                lua_pushvalue(L, -2);
                lua_insert(L, -2);
                lua_settable(L, -4);
            }
        } else if (ambientType == LUA_TSTRING) {
            lua_pushvalue(L, look);
            lua_setfield(L, -2, "use");
        } else if (ambientType != LUA_TNIL) {
            luaL_error(L, "arena.enter: 'ambient' must be a look {fog =, light =, use =, blend =} or a game area's set "
                          "name");
        }
        lua_pushvalue(L, look + 1);
        lua_setfield(L, -2, "music");
        lua_pushvalue(L, look + 2);
        lua_setfield(L, -2, "sound");
        lua_replace(L, look);
        lua_pop(L, 2);
        ambientType = LUA_TTABLE;
    } else {
        lua_pop(L, 2);
    }
    if (ambientType == LUA_TTABLE || ambientType == LUA_TSTRING) {
        lua_getglobal(L, "ambient");
        lua_getfield(L, -1, ambientType == LUA_TSTRING ? "use" : "set");
        lua_pushvalue(L, -3);
        lua_call(L, 1, 0);
        lua_pop(L, 1);
    } else if (ambientType != LUA_TNIL) {
        luaL_error(L,
                   "arena.enter: 'ambient' must be a look {fog =, light =, use =, blend =} or a game area's set name");
    }
    lua_pop(L, 1);
    if (!runPod(p)) {
        if (ambientType != LUA_TNIL) {
            lua_getglobal(L, "ambient");
            lua_getfield(L, -1, "reset");
            lua_pushnumber(L, 0);
            lua_call(L, 1, 0);
            lua_pop(L, 1);
        }
        lua_pushnil(L);
        lua_pushstring(L, p.err);
        return 2;
    }
    g_owner = L;
    g_ambient = ambientType != LUA_TNIL;
    enterWater(L);
    lua_pushboolean(L, 1);
    return 1;
}

// def.water: bodies as water.add takes them, arena-local, keyed by name (or a list of bodies with a name each); each
// goes to water.add moved by the arena's origin, and its name to g_water. The definition table is at index 1.
void enterWater(lua_State* L) {
    lua_getfield(L, 1, "water");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }
    if (!lua_istable(L, -1))
        luaL_error(L, "arena.enter: 'water' must be a table of bodies as water.add takes them, by name");
    const int list = lua_gettop(L);
    lua_getglobal(L, "arena");
    lua_getfield(L, -1, "to_world");
    lua_pushnumber(L, 0);
    lua_pushnumber(L, 0);
    lua_pushnumber(L, 0);
    lua_call(L, 3, 3);
    const lua_Number ox = lua_tonumber(L, -3), oy = lua_tonumber(L, -2), oz = lua_tonumber(L, -1);
    lua_pop(L, 4);
    lua_newtable(L);
    const int names = lua_gettop(L);
    lua_Integer count = 0;
    lua_pushnil(L);
    while (lua_next(L, list) != 0) {
        const int body = lua_gettop(L);
        if (!lua_istable(L, body))
            luaL_error(L, "arena.enter: each water body must be a table");
        if (lua_type(L, body - 1) == LUA_TSTRING)
            lua_pushvalue(L, body - 1);
        else
            lua_getfield(L, body, "name");
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "arena.enter: a water body in a list needs a name");
        const int name = lua_gettop(L);
        // a copy in the world: x, z, y and the points moved by the origin
        lua_newtable(L);
        const int copy = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, body) != 0) {
            lua_pushvalue(L, -2);
            lua_insert(L, -2);
            lua_rawset(L, copy);
        }
        const char* const keys[] = {"x", "y", "z"};
        const lua_Number offs[] = {ox, oy, oz};
        for (int k = 0; k < 3; ++k) {
            lua_getfield(L, body, keys[k]);
            if (lua_isnumber(L, -1)) {
                lua_pushnumber(L, lua_tonumber(L, -1) + offs[k]);
                lua_setfield(L, copy, keys[k]);
            }
            lua_pop(L, 1);
        }
        lua_getfield(L, body, "points");
        if (lua_istable(L, -1)) {
            const int pts = lua_gettop(L);
            lua_newtable(L);
            const lua_Integer n = luaL_len(L, pts);
            for (lua_Integer i = 1; i <= n; ++i) {
                lua_rawgeti(L, pts, i);
                if (!lua_istable(L, -1))
                    luaL_error(L, "arena.enter: a water body's corner must be {x, z}");
                lua_createtable(L, 2, 0);
                lua_rawgeti(L, -2, 1);
                if (lua_isnumber(L, -1)) {
                    lua_pushnumber(L, lua_tonumber(L, -1) + ox);
                    lua_rawseti(L, -3, 1);
                    lua_pop(L, 1);
                    lua_rawgeti(L, -2, 2);
                    lua_pushnumber(L, lua_tonumber(L, -1) + oz);
                    lua_rawseti(L, -3, 2);
                    lua_pop(L, 1);
                } else {
                    lua_pop(L, 1);
                    lua_getfield(L, -2, "x");
                    lua_pushnumber(L, lua_tonumber(L, -1) + ox);
                    lua_setfield(L, -3, "x");
                    lua_pop(L, 1);
                    lua_getfield(L, -2, "z");
                    lua_pushnumber(L, lua_tonumber(L, -1) + oz);
                    lua_setfield(L, -3, "z");
                    lua_pop(L, 1);
                }
                lua_rawseti(L, -3, i);
                lua_pop(L, 1);
            }
            lua_setfield(L, copy, "points");
        }
        lua_pop(L, 1);
        lua_getglobal(L, "water");
        lua_getfield(L, -1, "add");
        lua_pushvalue(L, name);
        lua_pushvalue(L, copy);
        lua_call(L, 2, 0);
        lua_pop(L, 1);
        lua_pushvalue(L, name);
        lua_rawseti(L, names, ++count);
        lua_settop(L, body - 1);
    }
    g_water = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pop(L, 1);
}

// Removes the bodies enterWater added.
void leaveWater(lua_State* L) {
    if (g_water == LUA_NOREF)
        return;
    lua_rawgeti(L, LUA_REGISTRYINDEX, g_water);
    luaL_unref(L, LUA_REGISTRYINDEX, g_water);
    g_water = LUA_NOREF;
    const int names = lua_gettop(L);
    const lua_Integer n = luaL_len(L, names);
    for (lua_Integer i = 1; i <= n; ++i) {
        lua_getglobal(L, "water");
        lua_getfield(L, -1, "remove");
        lua_rawgeti(L, names, i);
        lua_call(L, 1, 0);
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

int luaArenaLeave(lua_State* L) {
    Pod& p = begin(L, "leave", true);
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    if (g_ambient && L == g_owner) {
        g_ambient = false;
        lua_getglobal(L, "ambient");
        lua_getfield(L, -1, "reset");
        lua_call(L, 0, 0);
        lua_pop(L, 1);
    }
    if (L == g_owner)
        leaveWater(L);
    lua_pushboolean(L, 1);
    return 1;
}

int luaArenaState(lua_State* L) {
    Pod& p = begin(L, "state", false);
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    const char* bar = std::strchr(p.outStr, '|');
    if (bar == nullptr) {
        lua_pushstring(L, p.outStr);
        return 1;
    }
    lua_pushlstring(L, p.outStr, static_cast<std::size_t>(bar - p.outStr));
    lua_pushstring(L, bar + 1);
    return 2;
}

int luaArenaInfo(lua_State* L) {
    Pod& p = begin(L, "info", true);
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    lua_createtable(L, 0, 6);
    const char* const names[] = {"x", "y", "z", "pieces", "placed", "falls"};
    for (int i = 0; i < 6 && i < p.nout; ++i) {
        lua_pushnumber(L, p.out[i]);
        lua_setfield(L, -2, names[i]);
    }
    return 1;
}

int luaArenaToWorld(lua_State* L) {
    Pod& p = begin(L, "to_world", true);
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_checknumber(L, 3));
    return callAndPush(L, p);
}

int luaArenaGround(lua_State* L) {
    Pod& p = begin(L, "ground", true);
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    return callOrNil(L, p);
}

int luaArenaRay(lua_State* L) {
    Pod& p = begin(L, "ray", true);
    for (int i = 1; i <= 6; ++i)
        addNum(p, luaL_checknumber(L, i));
    return callOrNil(L, p);
}

int luaArenaPlayer(lua_State* L) {
    Pod& p = begin(L, "player", true);
    if (!runPod(p))
        return luaL_error(L, "%s", p.err);
    lua_createtable(L, 0, 8);
    const char* const names[] = {"x", "y", "z", "yaw", "ground", "gap", "parent"};
    for (int i = 0; i < 7 && i < p.nout; ++i) {
        lua_pushnumber(L, p.out[i]);
        lua_setfield(L, -2, names[i]);
    }
    lua_pushstring(L, p.outStr);
    lua_setfield(L, -2, "mode");
    return 1;
}

int luaArenaPlacePlayer(lua_State* L) {
    Pod& p = begin(L, "place_player", true);
    addNum(p, luaL_checknumber(L, 1));
    addNum(p, luaL_checknumber(L, 2));
    addNum(p, luaL_checknumber(L, 3));
    addNum(p, luaL_optnumber(L, 4, 0));
    return callAndPush(L, p);
}

}  // namespace

void modArenaSetDispatch(ArenaDispatch fn) {
    g_dispatch = fn;
}

void modArenaOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {
        {"enter", luaArenaEnter}, {"leave", luaArenaLeave},      {"state", luaArenaState},
        {"info", luaArenaInfo},   {"to_world", luaArenaToWorld}, {"ground", luaArenaGround},
        {"ray", luaArenaRay},     {"player", luaArenaPlayer},    {"place_player", luaArenaPlacePlayer},
        {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "arena");
}

void modArenaForget(lua_State* L) {
    if (L != g_owner || g_dispatch == nullptr)
        return;
    g_owner = nullptr;
    g_water = LUA_NOREF;  // the state closes with its registry; modWaterForget drops the bodies
    Pod& p = pod();
    p.nnum = p.npieces = p.nstages = p.nout = 0;
    p.str[0] = p.outStr[0] = p.err[0] = '\0';
    std::snprintf(p.op, sizeof p.op, "leave");
    runPod(p);
}

}  // namespace platform
}  // namespace kernel
