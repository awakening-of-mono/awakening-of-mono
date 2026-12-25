// The Lua `player` table. Built with /EHs like mod_lua_backend.cpp. The
// C functions fill one static call and raise only from frames that hold no C++ object, so a Lua error never leaves
// through a frame with a destructor to run.
#include "mod_player_lua_backend.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "mod_lua_include_backend.h"

#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

PlayerDispatch g_dispatch = nullptr;

PlayerCall& call() {
    static PlayerCall c;
    return c;
}
char g_err[320];

PlayerCall& begin(lua_State* L, const char* op) {
    PlayerCall& c = call();
    c.op = op;
    c.owner = L != nullptr ? modKeyOf(L) : std::string();
    c.name.clear();
    c.value = 0;
    c.hasValue = false;
    c.on = true;
    c.args.clear();
    c.out.clear();
    c.outNames.clear();
    c.outStr.clear();
    c.outStr2.clear();
    c.err.clear();
    return c;
}

// False with g_err set: the caller raises it.
bool run(PlayerCall& c) {
    if (g_dispatch == nullptr) {
        std::snprintf(g_err, sizeof g_err, "player.%s: this exe has no player support", c.op.c_str());
        return false;
    }
    if (!g_dispatch(c)) {
        std::snprintf(g_err, sizeof g_err, "player.%s: %s", c.op.c_str(), c.err.empty() ? "failed" : c.err.c_str());
        return false;
    }
    return true;
}
int raise(lua_State* L) {
    return luaL_error(L, "%s", g_err);
}

// An item argument: its name, or the game's item number.
bool itemArg(lua_State* L, int i, PlayerCall& c) {
    if (lua_type(L, i) == LUA_TNUMBER) {
        if (!lua_isinteger(L, i)) {
            std::snprintf(g_err, sizeof g_err, "player.%s: an item number is a whole number", c.op.c_str());
            return false;
        }
        c.value = static_cast<double>(lua_tointeger(L, i));
        c.hasValue = true;
        return true;
    }
    if (lua_type(L, i) != LUA_TSTRING) {
        std::snprintf(g_err, sizeof g_err, "player.%s: the item is a name (\"sun_sword\") or the game's item number",
                      c.op.c_str());
        return false;
    }
    c.name = lua_tostring(L, i);
    return true;
}

bool setOne(lua_State* L, const char* name, int vi) {
    if (!lua_isnumber(L, vi)) {
        std::snprintf(g_err, sizeof g_err, "player.set: '%s' must be a number", name);
        return false;
    }
    const double v = lua_tonumber(L, vi);
    if (!std::isfinite(v)) {
        std::snprintf(g_err, sizeof g_err, "player.set: '%s' must be a finite number", name);
        return false;
    }
    PlayerCall& c = begin(L, "set");
    c.name = name;
    c.value = v;
    c.hasValue = true;
    return run(c);
}

// player.get(): every value as the game holds it now, and the player's mode
int luaGet(lua_State* L) {
    PlayerCall& c = begin(L, "get");
    if (!run(c))
        return raise(L);
    lua_createtable(L, 0, static_cast<int>(c.outNames.size()) + 1);
    for (std::size_t i = 0; i < c.outNames.size() && i < c.out.size(); ++i) {
        lua_pushnumber(L, c.out[i]);
        lua_setfield(L, -2, c.outNames[i].c_str());
    }
    lua_pushstring(L, c.outStr.c_str());
    lua_setfield(L, -2, "mode");
    lua_pushstring(L, c.outStr2.c_str());
    lua_setfield(L, -2, "motion");
    return 1;
}
// player.set(name, value) or player.set({name = value, ...})
int luaSet(lua_State* L) {
    if (lua_istable(L, 1)) {
        lua_pushnil(L);
        while (lua_next(L, 1) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING) {
                std::snprintf(g_err, sizeof g_err, "player.set: the table's keys are value names");
                return raise(L);
            }
            const char* name = lua_tostring(L, -2);
            if (!setOne(L, name, lua_gettop(L)))
                return raise(L);
            lua_pop(L, 1);
        }
        lua_pushboolean(L, 1);
        return 1;
    }
    const char* name = luaL_checkstring(L, 1);
    if (lua_isnoneornil(L, 2)) {
        std::snprintf(g_err, sizeof g_err, "player.set: '%s' needs a value (player.reset puts the game's back)", name);
        return raise(L);
    }
    if (!setOne(L, name, 2))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}
// player.reset([name]): the game's own value back, for one value or every value this mod set
int luaReset(lua_State* L) {
    PlayerCall& c = begin(L, "reset");
    if (!lua_isnoneornil(L, 1))
        c.name = luaL_checkstring(L, 1);
    if (!run(c))
        return raise(L);
    lua_pushinteger(L, c.out.empty() ? 0 : static_cast<lua_Integer>(c.out[0]));
    return 1;
}
// player.arrows(): the arrows in the air or stuck, each {kind, state, x, y, z, vx, vy, vz, age, straight, power,
// dropping, in_water}
int luaArrows(lua_State* L) {
    PlayerCall& c = begin(L, "arrows");
    if (!run(c))
        return raise(L);
    static const char* const kFields[] = {"x",   "y",        "z",     "vx",       "vy",      "vz",
                                          "age", "straight", "power", "dropping", "in_water"};
    constexpr std::size_t kNum = sizeof kFields / sizeof kFields[0];
    constexpr std::size_t kStride = kNum + 2;  // kind, state, then the fields
    const std::size_t n = c.out.size() / kStride;
    lua_createtable(L, static_cast<int>(n), 0);
    for (std::size_t i = 0; i < n; ++i) {
        const double* v = c.out.data() + kStride * i;
        lua_createtable(L, 0, static_cast<int>(kStride));
        lua_pushstring(L, i < c.outNames.size() ? c.outNames[i].c_str() : "?");
        lua_setfield(L, -2, "kind");
        lua_pushinteger(L, static_cast<lua_Integer>(v[1]));
        lua_setfield(L, -2, "state");
        for (std::size_t k = 0; k < kNum; ++k) {
            if (k >= 9)
                lua_pushboolean(L, v[2 + k] != 0);
            else
                lua_pushnumber(L, v[2 + k]);
            lua_setfield(L, -2, kFields[k]);
        }
        lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}
// player.items(): every item the game has, each {name, number, kind, owned, equipped, held, by}
int luaItems(lua_State* L) {
    PlayerCall& c = begin(L, "items");
    if (!run(c))
        return raise(L);
    // out per item: number, owned, equipped, held; outNames per item: name, kind, by
    const std::size_t n = c.out.size() / 4;
    lua_createtable(L, static_cast<int>(n), 0);
    for (std::size_t i = 0; i < n && 3 * i + 2 < c.outNames.size(); ++i) {
        const double* v = c.out.data() + 4 * i;
        lua_createtable(L, 0, 7);
        lua_pushstring(L, c.outNames[3 * i].c_str());
        lua_setfield(L, -2, "name");
        lua_pushinteger(L, static_cast<lua_Integer>(v[0]));
        lua_setfield(L, -2, "number");
        lua_pushstring(L, c.outNames[3 * i + 1].c_str());
        lua_setfield(L, -2, "kind");
        lua_pushboolean(L, v[1] != 0);
        lua_setfield(L, -2, "owned");
        lua_pushboolean(L, v[2] != 0);
        lua_setfield(L, -2, "equipped");
        lua_pushboolean(L, v[3] != 0);
        lua_setfield(L, -2, "held");
        if (!c.outNames[3 * i + 2].empty()) {
            lua_pushstring(L, c.outNames[3 * i + 2].c_str());
            lua_setfield(L, -2, "by");
        }
        lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}
// player.give(item): the player owns it, as a Time Attack reward makes it owned
int luaGive(lua_State* L) {
    luaL_checkany(L, 1);
    PlayerCall& c = begin(L, "give");
    if (!itemArg(L, 1, c) || !run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}
// player.take(item): the player no longer owns it
int luaTake(lua_State* L) {
    luaL_checkany(L, 1);
    PlayerCall& c = begin(L, "take");
    if (!itemArg(L, 1, c) || !run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}
// player.equip(item[, on]): ticks or unticks an owned item, as the item menu does
int luaEquip(lua_State* L) {
    luaL_checkany(L, 1);
    PlayerCall& c = begin(L, "equip");
    if (!itemArg(L, 1, c))
        return raise(L);
    c.on = lua_isnoneornil(L, 2) ? true : lua_toboolean(L, 2) != 0;
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// A string field of the spec table at index 1; false with g_err set when it is there but not a string.
bool specString(lua_State* L, const char* key, bool needed, std::string& out) {
    lua_getfield(L, 1, key);
    const int t = lua_type(L, -1);
    if (t == LUA_TSTRING)
        out = lua_tostring(L, -1);
    lua_pop(L, 1);
    if (t == LUA_TSTRING || (t == LUA_TNIL && !needed))
        return true;
    std::snprintf(g_err, sizeof g_err, "player.motions: field '%s' must be a name", key);
    return false;
}

// The spec table at index 1 as the game side reads it: group, orient, motions, modes, then CELL=row (0-based) per
// replaced mode, '\x1f' apart. False with g_err set.
bool motionSpec(lua_State* L, std::string& spec) {
    std::string group, orient, motions, modes;
    if (!specString(L, "group", true, group) || !specString(L, "orient", true, orient) ||
        !specString(L, "motions", true, motions) || !specString(L, "modes", false, modes))
        return false;
    spec = group + '\x1f' + orient + '\x1f' + motions + '\x1f' + modes;
    lua_getfield(L, 1, "replace");
    bool ok = true;
    if (lua_istable(L, -1)) {
        lua_pushnil(L);
        while (ok && lua_next(L, -2) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || !lua_isinteger(L, -1) || lua_tointeger(L, -1) < 1) {
                std::snprintf(g_err, sizeof g_err,
                              "player.motions: 'replace' maps a control mode's name to a row of 'modes' (from 1)");
                ok = false;
                lua_pop(L, 2);
                break;
            }
            spec += '\x1f';
            spec += lua_tostring(L, -2);
            spec += '=';
            spec += std::to_string(lua_tointeger(L, -1) - 1);
            lua_pop(L, 1);
        }
    } else if (!lua_isnil(L, -1)) {
        std::snprintf(g_err, sizeof g_err, "player.motions: 'replace' must be a table");
        ok = false;
    }
    if (ok)
        lua_pop(L, 1);
    return ok;
}

// player.motions{group, orient, motions, modes, replace = {[game mode cell] = mod mode row (from 1)}} or
// player.motions(nil)
int luaPlayerMotions(lua_State* L) {
    if (lua_isnoneornil(L, 1)) {
        PlayerCall& c = begin(L, "motions_off");
        if (!run(c))
            return raise(L);
        lua_pushboolean(L, !c.out.empty() && c.out[0] != 0);
        return 1;
    }
    luaL_checktype(L, 1, LUA_TTABLE);
    PlayerCall& c = begin(L, "motions");
    if (!motionSpec(L, c.name) || !run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}
// player.motion_state() -> {state, motion, frame, mode, entered, reason}
int luaPlayerMotionState(lua_State* L) {
    PlayerCall& c = begin(L, "motion_state");
    if (!run(c))
        return raise(L);
    static const char* const kStates[] = {"off", "loading", "ready", "failed"};
    const int st = c.out.empty() ? 0 : static_cast<int>(c.out[0]);
    lua_createtable(L, 0, 6);
    lua_pushstring(L, kStates[st >= 0 && st < 4 ? st : 0]);
    lua_setfield(L, -2, "state");
    if (c.out.size() >= 5) {
        if (c.out[1] >= 0) {
            lua_pushinteger(L, static_cast<lua_Integer>(c.out[1]) + 1);
            lua_setfield(L, -2, "motion");
        }
        lua_pushnumber(L, c.out[2]);
        lua_setfield(L, -2, "frame");
        if (c.out[3] >= 0) {
            lua_pushinteger(L, static_cast<lua_Integer>(c.out[3]) + 1);
            lua_setfield(L, -2, "mode");
        }
        lua_pushinteger(L, static_cast<lua_Integer>(c.out[4]));
        lua_setfield(L, -2, "entered");
    }
    if (!c.outStr.empty()) {
        lua_pushstring(L, c.outStr.c_str());
        lua_setfield(L, -2, "reason");
    }
    return 1;
}

// A number field of the spot table at index 2 into c.args; false with g_err set when it is missing (and needed) or
// not a finite number.
bool spotNumber(lua_State* L, const char* key, bool needed, double fallback, PlayerCall& c) {
    lua_getfield(L, 2, key);
    const int t = lua_type(L, -1);
    double v = fallback;
    if (t == LUA_TNUMBER)
        v = lua_tonumber(L, -1);
    lua_pop(L, 1);
    if ((t == LUA_TNIL && !needed) || (t == LUA_TNUMBER && std::isfinite(v))) {
        c.args.push_back(v);
        return true;
    }
    std::snprintf(g_err, sizeof g_err, "player.rest_spot: field '%s' must be a %snumber", key,
                  t == LUA_TNIL ? "" : "finite ");
    return false;
}
// player.rest_spot(name, {x, y, z, yaw, reach}) or player.rest_spot(name, nil)
int luaRestSpot(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    PlayerCall& c = begin(L, "rest_spot");
    c.name = name;
    if (c.name.empty() || c.name.size() > 64) {
        std::snprintf(g_err, sizeof g_err, "player.rest_spot: the name is 1 to 64 characters");
        return raise(L);
    }
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        if (!spotNumber(L, "x", true, 0, c) || !spotNumber(L, "y", true, 0, c) || !spotNumber(L, "z", true, 0, c) ||
            !spotNumber(L, "yaw", true, 0, c) || !spotNumber(L, "reach", false, 1.5, c))
            return raise(L);
        if (!(c.args[4] > 0 && c.args[4] <= 10)) {
            std::snprintf(g_err, sizeof g_err, "player.rest_spot: 'reach' is more than 0 and at most 10");
            return raise(L);
        }
    }
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}
// player.resting() -> name, phase, mod; nothing when the player rests on no spot
int luaResting(lua_State* L) {
    PlayerCall& c = begin(L, "resting");
    if (!run(c))
        return raise(L);
    if (c.outNames.size() < 3)
        return 0;
    lua_pushstring(L, c.outNames[0].c_str());
    lua_pushstring(L, c.outNames[2].c_str());
    lua_pushstring(L, c.outNames[1].c_str());
    return 3;
}

}  // namespace

void modPlayerSetDispatch(PlayerDispatch fn) {
    g_dispatch = fn;
}
void modPlayerOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {{"get", luaGet},
                                    {"set", luaSet},
                                    {"reset", luaReset},
                                    {"arrows", luaArrows},
                                    {"items", luaItems},
                                    {"give", luaGive},
                                    {"take", luaTake},
                                    {"equip", luaEquip},
                                    {"motions", luaPlayerMotions},
                                    {"motion_state", luaPlayerMotionState},
                                    {"rest_spot", luaRestSpot},
                                    {"resting", luaResting},
                                    {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "player");
}
void modPlayerForget(lua_State* L) {
    if (g_dispatch == nullptr)
        return;
    PlayerCall& c = begin(L, "forget");
    g_dispatch(c);
}
void modPlayerTick() {
    if (g_dispatch == nullptr)
        return;
    PlayerCall& c = begin(nullptr, "tick");
    g_dispatch(c);
}
void modPlayerStoryChanged() {
    if (g_dispatch == nullptr)
        return;
    PlayerCall& c = begin(nullptr, "story");
    g_dispatch(c);
}

}  // namespace platform
}  // namespace kernel
