// The Lua `ambient` table. Built with /EHs like mod_lua_backend.cpp. The C
// functions fill one static call and raise only from frames that hold no C++ object, so a Lua error never leaves
// through a frame with a destructor to run.
#include "mod_ambient_lua_backend.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "mod_lua_include_backend.h"

#include "mod_hook_lua_backend.h"
#include "mod_sound_tables_backend.h"

namespace kernel {
namespace platform {

namespace {

AmbientDispatch g_dispatch = nullptr;

AmbientCall& call() {
    static AmbientCall c;
    return c;
}
char g_err[320];

AmbientCall& begin(lua_State* L, const char* op) {
    AmbientCall& c = call();
    c.op = op;
    c.owner = modKeyOf(L);
    c.name.clear();
    c.use.clear();
    c.look = AmbientLook{};
    c.zone = AmbientZone{};
    c.blend = 0;
    c.hasAt = false;
    c.x = c.z = c.seconds = 0;
    c.track.clear();
    c.volume = 1;
    c.fade = -1;
    c.out.clear();
    c.outStr.clear();
    c.err.clear();
    return c;
}

// "ambient.set", or "weather.get" for a weather_* operation, "music.play" for a music_* one.
std::string label(const std::string& op) {
    if (op.rfind("music_", 0) == 0)
        return "music." + op.substr(6);
    return op.rfind("weather_", 0) == 0 ? "weather." + op.substr(8) : "ambient." + op;
}

bool lookEmpty(const AmbientCall& c) {
    return c.use.empty() && c.look.fogMask == 0 && c.look.lightMask == 0 && c.look.skyMask == 0 &&
           c.look.soundMask == 0;
}

// False with g_err set: the caller raises it.
bool run(AmbientCall& c) {
    if (g_dispatch == nullptr) {
        std::snprintf(g_err, sizeof g_err, "%s: this exe has no ambient support", label(c.op).c_str());
        return false;
    }
    if (!g_dispatch(c)) {
        std::snprintf(g_err, sizeof g_err, "%s: %s", label(c.op).c_str(), c.err.empty() ? "failed" : c.err.c_str());
        return false;
    }
    return true;
}

bool needsGame(const char* op) {
    if (g_modGameContext > 0)
        return true;
    std::snprintf(g_err, sizeof g_err, "%s: only from on_tick, an observer or a hook", label(op).c_str());
    return false;
}

double num(lua_State* L, int t, const char* name, double def, const char* what) {
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "ambient.%s: '%s' must be a number", what, name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}
bool has(lua_State* L, int t, const char* name) {
    lua_getfield(L, t, name);
    const bool h = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return h;
}
// {a, b, c}: n numbers (`need` of them required) into out; false when the field is absent.
bool triple(lua_State* L, int t, const char* name, float* out, int n, int need, const char* what) {
    lua_getfield(L, t, name);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return false;
    }
    if (!lua_istable(L, -1))
        luaL_error(L, "ambient.%s: '%s' must be a list of %d numbers", what, name, need);
    const int v = lua_gettop(L);
    for (int i = 0; i < n; ++i) {
        lua_rawgeti(L, v, i + 1);
        if (lua_isnil(L, -1)) {
            if (i < need)
                luaL_error(L, "ambient.%s: '%s' must be a list of %d numbers", what, name, need);
        } else if (!lua_isnumber(L, -1)) {
            luaL_error(L, "ambient.%s: '%s' must be a list of numbers", what, name);
        } else {
            out[i] = static_cast<float>(lua_tonumber(L, -1));
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return true;
}

// One light's {color =, dir =, on =} into slot i.
void readLight(lua_State* L, int t, int i, AmbientLook& k, const char* what) {
    if (triple(L, t, "color", k.color[i], 3, 3, what))
        k.lightMask |= AmbientLook::lightColor(i);
    if (triple(L, t, "dir", k.dir[i], 3, 2, what))
        k.lightMask |= AmbientLook::lightDir(i);
    lua_getfield(L, t, "on");
    if (!lua_isnil(L, -1)) {
        k.on[i] = lua_toboolean(L, -1) ? 1 : 0;
        k.lightMask |= AmbientLook::lightOn(i);
    }
    lua_pop(L, 1);
}

// A look's fields from table t: fog, light, use, blend.
void readLook(lua_State* L, int t, AmbientCall& c, const char* what) {
    AmbientLook& k = c.look;
    lua_getfield(L, t, "fog");
    if (lua_istable(L, -1)) {
        const int f = lua_gettop(L);
        float col[3] = {0, 0, 0};
        if (triple(L, f, "color", col, 3, 3, what)) {
            for (int i = 0; i < 3; ++i) {
                if (col[i] < 0 || col[i] > 255)
                    luaL_error(L, "ambient.%s: fog color values are 0 to 255", what);
                k.fogColor[i] = static_cast<std::int32_t>(col[i] + 0.5f);
            }
            k.fogMask |= AmbientLook::kFogColor;
        }
        struct F {
            const char* name;
            float* v;
            std::uint32_t bit;
        } fields[] = {{"near", &k.fogNear, AmbientLook::kFogNear},
                      {"far", &k.fogFar, AmbientLook::kFogFar},
                      {"near_rate", &k.fogNearRate, AmbientLook::kFogNearRate},
                      {"far_rate", &k.fogFarRate, AmbientLook::kFogFarRate}};
        for (const F& x : fields)
            if (has(L, f, x.name)) {
                *x.v = static_cast<float>(num(L, f, x.name, 0, what));
                k.fogMask |= x.bit;
            }
        if (has(L, f, "offset")) {
            k.fogOffset = static_cast<std::int32_t>(num(L, f, "offset", 0, what));
            k.fogMask |= AmbientLook::kFogOffset;
        }
        if ((k.fogMask & (AmbientLook::kFogNear | AmbientLook::kFogFar)) ==
                (AmbientLook::kFogNear | AmbientLook::kFogFar) &&
            !(k.fogFar > k.fogNear))
            luaL_error(L, "ambient.%s: fog far must be beyond fog near", what);
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "ambient.%s: 'fog' must be a table {color =, near =, far =}", what);
    }
    lua_pop(L, 1);

    lua_getfield(L, t, "light");
    if (lua_istable(L, -1)) {
        const int g = lua_gettop(L);
        if (triple(L, g, "ambient", k.ambient, 3, 3, what))
            k.lightMask |= AmbientLook::kAmbient;
        lua_getfield(L, g, "ambient_on");
        if (!lua_isnil(L, -1)) {
            k.ambientOn = lua_toboolean(L, -1) ? 1 : 0;
            k.lightMask |= AmbientLook::kAmbientOn;
        }
        lua_pop(L, 1);
        lua_getfield(L, g, "lights");
        if (lua_istable(L, -1)) {
            const int ls = lua_gettop(L);
            const int n = static_cast<int>(lua_rawlen(L, ls));
            if (n > 3)
                luaL_error(L, "ambient.%s: 'lights' holds at most 3 lights", what);
            for (int i = 0; i < n; ++i) {
                lua_rawgeti(L, ls, i + 1);
                if (!lua_istable(L, -1))
                    luaL_error(L, "ambient.%s: light %d must be a table {color =, dir =, on =}", what, i + 1);
                readLight(L, lua_gettop(L), i, k, what);
                lua_pop(L, 1);
            }
        } else if (!lua_isnil(L, -1)) {
            luaL_error(L, "ambient.%s: 'lights' must be a list of up to 3 lights", what);
        }
        lua_pop(L, 1);
        // sun and sun_dir: the first light's.
        if (triple(L, g, "sun", k.color[0], 3, 3, what))
            k.lightMask |= AmbientLook::lightColor(0);
        if (triple(L, g, "sun_dir", k.dir[0], 3, 2, what))
            k.lightMask |= AmbientLook::lightDir(0);
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "ambient.%s: 'light' must be a table {ambient =, sun =, sun_dir =}", what);
    }
    lua_pop(L, 1);

    lua_getfield(L, t, "use");
    if (lua_type(L, -1) == LUA_TSTRING || lua_isinteger(L, -1)) {
        c.use = lua_tostring(L, -1);
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L,
                   "ambient.%s: 'use' must be a game area's set: a square such as \"H4\", an area number, a "
                   "colossus's name or \"here\"",
                   what);
    }
    lua_pop(L, 1);
    c.blend = num(L, t, "blend", 1, what);
    if (c.blend < 0)
        luaL_error(L, "ambient.%s: 'blend' is seconds, 0 or more", what);

    lua_getfield(L, t, "sky");
    if (lua_type(L, -1) == LUA_TSTRING) {
        k.sky = lua_tostring(L, -1);
        bool known = false;
        for (const char* n : kSkySets)
            known = known || k.sky == n;
        if (!known)
            luaL_error(L, "ambient.%s: 'sky' is \"world\", \"malus\", \"none\" or a model {object =, group =}", what);
        k.skyMask |= AmbientLook::kSky;
    } else if (lua_istable(L, -1)) {
        // a mod's model in place of the world's dome: {object =, group = "name" | "mod/name", part =, index =, scale =}
        const int m = lua_gettop(L);
        lua_getfield(L, m, "object");
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "ambient.%s: a sky model names its 'object'", what);
        k.skyObject = lua_tostring(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, m, "group");
        if (lua_type(L, -1) != LUA_TSTRING)
            luaL_error(L, "ambient.%s: a sky model names its asset 'group' (\"name\" or \"mod/name\")", what);
        const char* g = lua_tostring(L, -1);
        const char* slash = std::strchr(g, '/');
        k.skyMod = slash != nullptr ? std::string(g, static_cast<std::size_t>(slash - g)) : c.owner;
        k.skyGroup = slash != nullptr ? slash + 1 : g;
        lua_pop(L, 1);
        lua_getfield(L, m, "part");
        if (lua_type(L, -1) == LUA_TSTRING)
            k.skyPart = lua_tostring(L, -1);
        else if (!lua_isnil(L, -1))
            luaL_error(L, "ambient.%s: a sky model's 'part' is a name", what);
        lua_pop(L, 1);
        k.skyIndex = static_cast<std::int32_t>(num(L, m, "index", 1, what)) - 1;
        k.skyScale = static_cast<float>(num(L, m, "scale", 1, what));
        if (k.skyIndex < 0 || k.skyScale <= 0)
            luaL_error(L, "ambient.%s: a sky model's 'index' is 1 or more and its 'scale' above 0", what);
        k.sky = "model";
        k.skyMask |= AmbientLook::kSky;
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "ambient.%s: 'sky' is \"world\", \"malus\", \"none\" or a model {object =, group =}", what);
    }
    lua_pop(L, 1);
    lua_getfield(L, t, "rain");
    if (lua_isboolean(L, -1)) {
        k.rain = lua_toboolean(L, -1) ? 1 : 0;
        k.skyMask |= AmbientLook::kRain;
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "ambient.%s: 'rain' is true or false", what);
    }
    lua_pop(L, 1);
    lua_getfield(L, t, "lightning");
    if (lua_isboolean(L, -1)) {
        k.lightning = lua_toboolean(L, -1) ? 1 : 0;
        k.skyMask |= AmbientLook::kLightning;
    } else if (!lua_isnil(L, -1)) {
        luaL_error(L, "ambient.%s: 'lightning' is true or false", what);
    }
    lua_pop(L, 1);

    // music, fight_music and sound: a name, or false for none (the names are checked on the game side)
    struct S {
        const char* field;
        std::string* out;
        std::uint32_t bit;
    } sounds[] = {{"music", &k.music, AmbientLook::kMusic},
                  {"fight_music", &k.fightMusic, AmbientLook::kFightMusic},
                  {"sound", &k.sound, AmbientLook::kSound}};
    for (const S& x : sounds) {
        lua_getfield(L, t, x.field);
        if (lua_type(L, -1) == LUA_TSTRING || lua_isinteger(L, -1)) {
            *x.out = lua_tostring(L, -1);
            if (*x.out == "none")
                x.out->clear();
            k.soundMask |= x.bit;
        } else if (lua_isboolean(L, -1) && !lua_toboolean(L, -1)) {
            x.out->clear();
            k.soundMask |= x.bit;
        } else if (!lua_isnil(L, -1)) {
            luaL_error(L, "ambient.%s: '%s' is a name or false", what, x.field);
        }
        lua_pop(L, 1);
    }
    k.musicVolume = static_cast<float>(num(L, t, "music_volume", 1, what));
    k.soundVolume = static_cast<float>(num(L, t, "sound_volume", 1, what));
    if (k.musicVolume < 0 || k.musicVolume > 1 || k.soundVolume < 0 || k.soundVolume > 1)
        luaL_error(L, "ambient.%s: 'music_volume' and 'sound_volume' are 0 to 1", what);
}

int raise(lua_State* L) {
    return luaL_error(L, "%s", g_err);
}

// ambient.set{fog =, light =, use =, blend =}
int luaSet(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    AmbientCall& c = begin(L, "set");
    readLook(L, 1, c, "set");
    if (lookEmpty(c))
        return luaL_error(L, "ambient.set: name fog, light, sky, lightning, rain, music, fight_music, sound or use; "
                             "ambient.reset() goes back to the game's");
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// ambient.use(name, [blend])
int luaUse(lua_State* L) {
    if (lua_type(L, 1) != LUA_TSTRING && !lua_isinteger(L, 1))
        return luaL_error(L, "ambient.use: name a game area's set: a square such as \"H4\", an area number, a "
                             "colossus's name or \"here\"");
    const double blend = luaL_optnumber(L, 2, 1);
    if (blend < 0)
        return luaL_error(L, "ambient.use: the blend is seconds, 0 or more");
    AmbientCall& c = begin(L, "use");
    c.use = lua_tostring(L, 1);
    c.blend = blend;
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// ambient.reset([blend])
int luaReset(lua_State* L) {
    const double blend = luaL_optnumber(L, 1, 1);
    if (blend < 0)
        return luaL_error(L, "ambient.reset: the blend is seconds, 0 or more");
    AmbientCall& c = begin(L, "reset");
    c.blend = blend;
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// ambient.zone(name, {x =, z =, r = | w =, d =, fog =, light =, use =, blend =}) or (name, nil)
int luaZone(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (std::strlen(name) == 0 || std::strlen(name) > 63)
        return luaL_error(L, "ambient.zone: a zone's name is 1 to 63 characters");
    AmbientCall& c = begin(L, "zone");
    c.name = name;
    if (lua_isnoneornil(L, 2)) {
        c.op = "zone_off";
    } else {
        luaL_checktype(L, 2, LUA_TTABLE);
        if (!has(L, 2, "x") || !has(L, 2, "z"))
            return luaL_error(L, "ambient.zone: a zone needs x and z (world)");
        c.zone.x = static_cast<float>(num(L, 2, "x", 0, "zone"));
        c.zone.z = static_cast<float>(num(L, 2, "z", 0, "zone"));
        c.zone.r = static_cast<float>(num(L, 2, "r", 0, "zone"));
        c.zone.w = static_cast<float>(num(L, 2, "w", 0, "zone"));
        c.zone.d = static_cast<float>(num(L, 2, "d", 0, "zone"));
        if (!(c.zone.r > 0) && !(c.zone.w > 0 && c.zone.d > 0))
            return luaL_error(L, "ambient.zone: a zone is a circle (r) or a box (w and d), sizes above 0");
        readLook(L, 2, c, "zone");
        if (lookEmpty(c))
            return luaL_error(
                L, "ambient.zone: a zone names fog, light, sky, lightning, rain, music, fight_music, sound or "
                   "use");
    }
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

void pushTriple(lua_State* L, const double* v) {
    lua_createtable(L, 3, 0);
    for (int i = 0; i < 3; ++i) {
        lua_pushnumber(L, v[i]);
        lua_rawseti(L, -2, i + 1);
    }
}
// The 8 fog numbers from v: r, g, b, near, far, near_rate, far_rate, offset.
void pushFog(lua_State* L, const double* v) {
    lua_createtable(L, 0, 6);
    pushTriple(L, v);
    lua_setfield(L, -2, "color");
    const char* const names[] = {"near", "far", "near_rate", "far_rate", "offset"};
    for (int i = 0; i < 5; ++i) {
        lua_pushnumber(L, v[3 + i]);
        lua_setfield(L, -2, names[i]);
    }
}
constexpr int kFogN = 8;
// The 26 light numbers from v: ambient r g b, ambient on, specularity, then per light on, color r g b, dir h p b.
// The specularity is not handed to Lua: the frame's screen-effect records set that cell each frame (effectSet).
constexpr int kLightN = 5 + 3 * 7;
void pushLight(lua_State* L, const double* v) {
    lua_createtable(L, 0, 5);
    pushTriple(L, v);
    lua_setfield(L, -2, "ambient");
    lua_pushboolean(L, v[3] != 0);
    lua_setfield(L, -2, "ambient_on");
    lua_createtable(L, 3, 0);
    for (int i = 0; i < 3; ++i) {
        const double* l = v + 5 + 7 * i;
        lua_createtable(L, 0, 3);
        lua_pushboolean(L, l[0] != 0);
        lua_setfield(L, -2, "on");
        pushTriple(L, l + 1);
        lua_setfield(L, -2, "color");
        pushTriple(L, l + 4);
        lua_setfield(L, -2, "dir");
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "lights");
    pushTriple(L, v + 6);
    lua_setfield(L, -2, "sun");
    pushTriple(L, v + 9);
    lua_setfield(L, -2, "sun_dir");
}

// ambient.get()
int luaGet(lua_State* L) {
    if (!needsGame("get"))
        return raise(L);
    AmbientCall& c = begin(L, "get");
    if (!run(c))
        return raise(L);
    // out: area, fog current (8), fog target (8), timer, light (26), the layer's kind; outStr "square|layer|zone"
    if (c.out.size() < static_cast<std::size_t>(1 + 2 * kFogN + 1 + kLightN + 1)) {
        std::snprintf(g_err, sizeof g_err, "ambient.get: short answer");
        return raise(L);
    }
    const double* v = c.out.data();
    lua_createtable(L, 0, 8);
    lua_pushinteger(L, static_cast<lua_Integer>(v[0]));
    lua_setfield(L, -2, "area");
    pushFog(L, v + 1);
    lua_setfield(L, -2, "fog");
    pushFog(L, v + 1 + kFogN);
    lua_setfield(L, -2, "fog_target");
    lua_pushinteger(L, static_cast<lua_Integer>(v[1 + 2 * kFogN]));
    lua_setfield(L, -2, "fog_frames");
    pushLight(L, v + 2 + 2 * kFogN);
    lua_setfield(L, -2, "light");
    lua_pushinteger(L, static_cast<lua_Integer>(v[2 + 2 * kFogN + kLightN]));
    lua_setfield(L, -2, "fog_volumes");
    // then: the camera's eye the underwater looks test (3), the game's underwater flag (getFogUnderWater)
    if (c.out.size() >= static_cast<std::size_t>(1 + 2 * kFogN + 1 + kLightN + 1 + 4)) {
        const double* e = v + 3 + 2 * kFogN + kLightN;
        lua_createtable(L, 3, 0);
        for (int i = 0; i < 3; ++i) {
            lua_pushnumber(L, e[i]);
            lua_rawseti(L, -2, i + 1);
        }
        lua_setfield(L, -2, "camera");
        lua_pushboolean(L, e[3] != 0);
        lua_setfield(L, -2, "under_water");
    }
    const std::string& s = c.outStr;
    const std::size_t a = s.find('|'), b = a == std::string::npos ? a : s.find('|', a + 1);
    lua_pushlstring(L, s.data(), a == std::string::npos ? s.size() : a);
    lua_setfield(L, -2, "square");
    if (b != std::string::npos) {
        lua_pushlstring(L, s.data() + a + 1, b - a - 1);
        lua_setfield(L, -2, "layer");
        if (b + 1 < s.size()) {
            lua_pushstring(L, s.c_str() + b + 1);
            lua_setfield(L, -2, "zone");
        }
    }
    return 1;
}

// ambient.capture(): the look drawn now (the fog it blends to, fog volumes included, and the light) as ambient.set
// takes it.
int luaCapture(lua_State* L) {
    lua_settop(L, 0);
    luaGet(L);
    const int g = lua_gettop(L);
    lua_createtable(L, 0, 2);
    lua_getfield(L, g, "fog_target");
    lua_setfield(L, -2, "fog");
    lua_getfield(L, g, "light");
    const int l = lua_gettop(L);
    lua_createtable(L, 0, 3);
    for (const char* k : {"ambient", "ambient_on", "lights"}) {
        lua_getfield(L, l, k);
        lua_setfield(L, -2, k);
    }
    lua_setfield(L, -3, "light");
    lua_pop(L, 1);
    return 1;
}

// ambient.sets()
int luaSets(lua_State* L) {
    if (!needsGame("sets"))
        return raise(L);
    AmbientCall& c = begin(L, "sets");
    if (!run(c))
        return raise(L);
    constexpr int kRow = 1 + kFogN + kLightN;
    const int n = static_cast<int>(c.out.size() / kRow);
    lua_createtable(L, n, 0);
    for (int i = 0; i < n; ++i) {
        const double* v = c.out.data() + static_cast<std::size_t>(i) * kRow;
        lua_createtable(L, 0, 4);
        lua_pushinteger(L, static_cast<lua_Integer>(v[0]));
        lua_setfield(L, -2, "area");
        const int area = static_cast<int>(v[0]);
        char sq[8];
        std::snprintf(sq, sizeof sq, "%c%d", 'A' + area % 10, area / 10);
        lua_pushstring(L, sq);
        lua_setfield(L, -2, "square");
        pushFog(L, v + 1);
        lua_setfield(L, -2, "fog");
        pushLight(L, v + 1 + kFogN);
        lua_setfield(L, -2, "light");
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// weather.get(): the sky and the storm's lightning in force, and the game's sky and weather objects standing now.
int luaWeatherGet(lua_State* L) {
    if (!needsGame("weather_get"))
        return raise(L);
    AmbientCall& c = begin(L, "weather_get");
    if (!run(c))
        return raise(L);
    // out: lightning on, mod lightning passes, rain on, thunder kicks, dome moves, the camera's x y z, then per
    // object x y z; outStr:
    // "sky|layer|object|...", each object its name, by and state 0x1f-separated
    if (c.out.size() < 8) {
        std::snprintf(g_err, sizeof g_err, "weather.get: short answer");
        return raise(L);
    }
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t bar = c.outStr.find('|', at);
        parts.push_back(c.outStr.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (bar == std::string::npos)
            break;
        at = bar + 1;
    }
    lua_createtable(L, 0, 6);
    lua_pushstring(L, parts.size() > 0 ? parts[0].c_str() : "");
    lua_setfield(L, -2, "sky");
    lua_pushstring(L, parts.size() > 1 ? parts[1].c_str() : "");
    lua_setfield(L, -2, "layer");
    lua_pushboolean(L, c.out[0] != 0);
    lua_setfield(L, -2, "lightning");
    lua_pushinteger(L, static_cast<lua_Integer>(c.out[1]));
    lua_setfield(L, -2, "passes");
    lua_pushboolean(L, c.out[2] != 0);
    lua_setfield(L, -2, "rain");
    lua_pushinteger(L, static_cast<lua_Integer>(c.out[3]));
    lua_setfield(L, -2, "thunder");
    lua_pushinteger(L, static_cast<lua_Integer>(c.out[4]));
    lua_setfield(L, -2, "dome_moves");
    lua_createtable(L, 3, 0);
    for (int k = 0; k < 3; ++k) {
        lua_pushnumber(L, c.out[5 + static_cast<std::size_t>(k)]);
        lua_rawseti(L, -2, k + 1);
    }
    lua_setfield(L, -2, "camera");
    const int n = static_cast<int>(parts.size()) - 2;
    lua_createtable(L, n > 0 ? n : 0, 0);
    for (int i = 0; i < n; ++i) {
        const std::string& e = parts[static_cast<std::size_t>(i) + 2];
        const std::size_t a = e.find(''), b = a == std::string::npos ? a : e.find('', a + 1);
        lua_createtable(L, 0, 6);
        lua_pushstring(L, e.substr(0, a).c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L,
                       a == std::string::npos ? "" : e.substr(a + 1, b == std::string::npos ? b : b - a - 1).c_str());
        lua_setfield(L, -2, "by");
        lua_pushstring(L, b == std::string::npos ? "" : e.substr(b + 1).c_str());
        lua_setfield(L, -2, "state");
        const std::size_t v = 8 + 3 * static_cast<std::size_t>(i);
        if (v + 2 < c.out.size()) {
            const char* const xyz[] = {"x", "y", "z"};
            for (int k = 0; k < 3; ++k) {
                lua_pushnumber(L, c.out[v + static_cast<std::size_t>(k)]);
                lua_setfield(L, -2, xyz[k]);
            }
        }
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "objects");
    return 1;
}

// weather.lightning([{x =, z =, seconds =}]): the storm's lightning over Malus's shrine, played once here.
int luaWeatherLightning(lua_State* L) {
    AmbientCall& c = begin(L, "weather_lightning");
    if (!lua_isnoneornil(L, 1)) {
        if (!lua_istable(L, 1))
            return luaL_error(L, "weather.lightning: takes nothing or a table {x =, z =, seconds =}");
        const bool hx = has(L, 1, "x"), hz = has(L, 1, "z");
        if (hx != hz)
            return luaL_error(L, "weather.lightning: give both x and z, or neither");
        c.hasAt = hx;
        c.x = num(L, 1, "x", 0, "lightning");
        c.z = num(L, 1, "z", 0, "lightning");
        c.seconds = num(L, 1, "seconds", 0, "lightning");
        if (c.seconds < 0)
            return luaL_error(L, "weather.lightning: 'seconds' is 0 or more (0: one pass of the game's animation)");
    }
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// music.play(name, [{volume =, fade =}]): one of the game's tracks by name, faded in; it holds back the game's fight
// music until music.stop.
int luaMusicPlay(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    AmbientCall& c = begin(L, "music_play");
    c.track = name;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        c.volume = num(L, 2, "volume", 1, "play");
        c.fade = num(L, 2, "fade", -1, "play");
    }
    if (c.track.empty() || c.volume < 0 || c.volume > 1)
        return luaL_error(L, "music.play: a track's name, and a volume 0 to 1");
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// The loops music.define gave, by "<id>:<track>".
struct MusicDef {
    bool loop = true;
    double start = 0, end = -1;
    std::uint32_t gen = 0;
};
std::map<std::string, MusicDef>& musicDefs() {
    static std::map<std::string, MusicDef> d;
    return d;
}
bool musicPart(const std::string& s) {
    if (s.empty() || s == "." || s == "..")
        return false;
    for (const char ch : s)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
              ch == '-' || ch == '.'))
            return false;
    return true;
}

// music.define(track, [{loop =, loop_start =, loop_end =}]): the mod's music/<track>.ogg, .wav or .mp3 as
// "<id>:<track>", converted now; its loop from the fields (seconds), else from the file's tags, else the whole file.
int luaMusicDefine(lua_State* L) {
    const char* track = luaL_checkstring(L, 1);
    if (!musicPart(track))
        return luaL_error(L, "music.define: '%s' is not a track's name (letters, digits, '_', '-' and '.')", track);
    AmbientCall& c = begin(L, "music_define");
    c.track = c.owner + ":" + track;
    MusicDef d;
    bool set = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_getfield(L, 2, "loop");
        if (!lua_isnil(L, -1)) {
            d.loop = lua_toboolean(L, -1) != 0;
            set = true;
        }
        lua_pop(L, 1);
        set = set || has(L, 2, "loop_start") || has(L, 2, "loop_end");
        d.start = num(L, 2, "loop_start", 0, "define");
        d.end = num(L, 2, "loop_end", -1, "define");
        if (d.start < 0 || (d.end >= 0 && d.end <= d.start))
            return luaL_error(L, "music.define: 'loop_start' is 0 or more and 'loop_end' after it (seconds)");
    }
    std::map<std::string, MusicDef>& defs = musicDefs();
    static std::uint32_t s_gen = 0;
    if (set) {
        d.gen = ++s_gen;
        const auto it = defs.find(c.track);
        if (it != defs.end() && it->second.loop == d.loop && it->second.start == d.start && it->second.end == d.end)
            d.gen = it->second.gen;
        defs[c.track] = d;
    } else {
        defs.erase(c.track);
    }
    if (!run(c))
        return raise(L);
    lua_pushstring(L, c.track.c_str());
    return 1;
}

// music.stop([fade]): the track music.play started fades out; the look's music or the game's comes back.
int luaMusicStop(lua_State* L) {
    AmbientCall& c = begin(L, "music_stop");
    c.fade = luaL_optnumber(L, 1, -1);
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

// music.ambient(level, [fade]): the game's own ambient sound at `level` of its volume, reached over fade seconds.
int luaMusicAmbient(lua_State* L) {
    AmbientCall& c = begin(L, "music_ambient");
    c.volume = luaL_checknumber(L, 1);
    c.fade = luaL_optnumber(L, 2, -1);
    if (c.volume < 0 || c.volume > 1)
        return luaL_error(L, "music.ambient: a level 0 to 1");
    if (!run(c))
        return raise(L);
    lua_pushboolean(L, 1);
    return 1;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v;
    std::size_t at = 0;
    for (;;) {
        const std::size_t e = s.find(sep, at);
        v.push_back(s.substr(at, e == std::string::npos ? std::string::npos : e - at));
        if (e == std::string::npos)
            return v;
        at = e + 1;
    }
}
void pushNames(lua_State* L, const std::string& csv) {
    lua_newtable(L);
    int n = 0;
    for (const std::string& x : split(csv, ','))
        if (!x.empty()) {
            lua_pushstring(L, x.c_str());
            lua_rawseti(L, -2, ++n);
        }
}

// music.get(): the game's music and ambient sound now: its three stream channels, the sound packages standing, and
// the mod's layers.
int luaMusicGet(lua_State* L) {
    if (!needsGame("music_get"))
        return raise(L);
    AmbientCall& c = begin(L, "music_get");
    if (!run(c))
        return raise(L);
    // outStr: lines of \x1f-separated fields, the first naming the line: layer, chan, pkg
    lua_createtable(L, 0, 9);
    const int top = lua_gettop(L);
    lua_newtable(L);
    const int chans = lua_gettop(L);
    lua_newtable(L);
    const int pkgs = lua_gettop(L);
    lua_newtable(L);
    const int streams = lua_gettop(L);
    int nc = 0, np = 0, ns = 0;
    for (const std::string& line : split(c.outStr, '\n')) {
        const std::vector<std::string> f = split(line, '\x1f');
        if (f[0] == "layer" && f.size() >= 7) {
            const char* const keys[] = {"music_layer", "music", "sound_layer", "sound", "fight_music", "play"};
            for (int i = 0; i < 6; ++i) {
                lua_pushstring(L, f[static_cast<std::size_t>(i) + 1].c_str());
                lua_setfield(L, top, keys[i]);
            }
        } else if (f[0] == "chan" && f.size() >= 10) {
            lua_createtable(L, 0, 9);
            lua_pushinteger(L, std::atoi(f[1].c_str()));
            lua_setfield(L, -2, "state");
            lua_pushinteger(L, std::atoi(f[2].c_str()));
            lua_setfield(L, -2, "priority");
            lua_pushstring(L, f[3].c_str());
            lua_setfield(L, -2, "track");
            lua_pushstring(L, f[4].c_str());
            lua_setfield(L, -2, "by");
            lua_pushnumber(L, std::atof(f[5].c_str()) / 100.0);
            lua_setfield(L, -2, "volume");
            lua_pushnumber(L, std::atof(f[6].c_str()) / 100.0);
            lua_setfield(L, -2, "target");
            lua_pushnumber(L, std::atof(f[7].c_str()) / 100.0);
            lua_setfield(L, -2, "step");
            lua_pushinteger(L, std::atoi(f[8].c_str()));
            lua_setfield(L, -2, "stream_state");
            lua_pushboolean(L, f[9] == "1");
            lua_setfield(L, -2, "ambient");
            lua_pushnumber(L, f.size() >= 11 ? std::atof(f[10].c_str()) : 1.0);
            lua_setfield(L, -2, "level");
            lua_rawseti(L, chans, ++nc);
        } else if (f[0] == "slot" && f.size() >= 5) {
            lua_createtable(L, 0, 4);
            lua_pushinteger(L, std::atoi(f[1].c_str()));
            lua_setfield(L, -2, "state");
            lua_pushstring(L, f[2].c_str());
            lua_setfield(L, -2, "track");
            lua_pushnumber(L, std::atof(f[3].c_str()) / 100.0);
            lua_setfield(L, -2, "volume");
            lua_pushnumber(L, std::atof(f[4].c_str()) / 100.0);
            lua_setfield(L, -2, "target");
            lua_rawseti(L, streams, ++ns);
        } else if (f[0] == "colossus" && f.size() >= 4) {
            lua_createtable(L, 0, 3);
            const char* const xyz[] = {"x", "y", "z"};
            for (int i = 0; i < 3; ++i) {
                lua_pushnumber(L, std::atof(f[static_cast<std::size_t>(i) + 1].c_str()));
                lua_setfield(L, -2, xyz[i]);
            }
            lua_setfield(L, top, "colossus");
        } else if (f[0] == "pkg" && f.size() >= 5) {
            lua_createtable(L, 0, 4);
            lua_pushstring(L, f[1].c_str());
            lua_setfield(L, -2, "kind");
            lua_pushstring(L, f[2].c_str());
            lua_setfield(L, -2, "name");
            lua_pushstring(L, f[3].c_str());
            lua_setfield(L, -2, "square");
            pushNames(L, f[4]);
            lua_setfield(L, -2, "tracks");
            lua_rawseti(L, pkgs, ++np);
        }
    }
    lua_pushvalue(L, chans);
    lua_setfield(L, top, "channels");
    lua_pushvalue(L, pkgs);
    lua_setfield(L, top, "packages");
    lua_pushvalue(L, streams);
    lua_setfield(L, top, "streams");
    lua_settop(L, top);
    return 1;
}

// music.tracks(): every stream on the disc by name, whether it is resident from the start, and where the game uses
// it (the colossus fights and the squares' ambient sets).
int luaMusicTracks(lua_State* L) {
    lua_createtable(L, static_cast<int>(sizeof kSoundSeqNames / sizeof kSoundSeqNames[0]), 0);
    int n = 0;
    for (const SoundSeqName& q : kSoundSeqNames) {
        lua_createtable(L, 0, 4);
        lua_pushstring(L, q.name);
        lua_setfield(L, -2, "name");
        lua_pushboolean(L, q.boot);
        lua_setfield(L, -2, "resident");
        lua_newtable(L);
        int k = 0;
        for (const SoundFightList& f : kSoundFights)
            for (const char* t : f.tracks)
                if (t != nullptr && std::strcmp(t, q.name) == 0) {
                    lua_pushstring(L, f.colossus);
                    lua_rawseti(L, -2, ++k);
                    break;
                }
        lua_setfield(L, -2, "fights");
        lua_newtable(L);
        k = 0;
        for (const SoundEnvSet& e : kSoundEnvSets)
            for (int i = 0; i < e.count; ++i)
                if (std::strcmp(kSoundEnvRecords[e.first + i].seq, q.name) == 0) {
                    lua_pushstring(L, e.square);
                    lua_rawseti(L, -2, ++k);
                    break;
                }
        lua_setfield(L, -2, "squares");
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}

}  // namespace

bool modMusicFile(const std::string& name, ModMusicFile& out, std::string& err) {
    const std::size_t colon = name.find(':');
    const std::string id = colon == std::string::npos ? std::string() : name.substr(0, colon);
    const std::string track = colon == std::string::npos ? std::string() : name.substr(colon + 1);
    if (id.empty() || !musicPart(track)) {
        err = "\"" + name + "\" is not a mod's track (\"<mod id>:<track>\")";
        return false;
    }
    const std::filesystem::path folder = modFolderOfKey(id);
    if (folder.empty()) {
        err = "\"" + name + "\": no enabled mod is named " + id;
        return false;
    }
    out = ModMusicFile{};
    std::error_code ec;
    for (const char* ext : {".ogg", ".wav", ".mp3"}) {
        const std::filesystem::path p = folder / "music" / std::filesystem::u8path(track + ext);
        if (std::filesystem::is_regular_file(p, ec)) {
            out.path = p;
            break;
        }
    }
    if (out.path.empty()) {
        err = "\"" + name + "\": the mod " + id + " has no music/" + track + ".ogg, music/" + track + ".wav or music/" +
              track + ".mp3";
        return false;
    }
    const auto it = musicDefs().find(id + ":" + track);
    if (it != musicDefs().end()) {
        out.loopSet = true;
        out.loop = it->second.loop;
        out.loopStart = it->second.start;
        out.loopEnd = it->second.end;
        out.gen = it->second.gen;
    }
    return true;
}

void modAmbientReadLook(lua_State* L, int t, AmbientCall& c, const char* what) {
    readLook(L, t, c, what);
}

void modAmbientSetDispatch(AmbientDispatch fn) {
    g_dispatch = fn;
}

bool modAmbientRun(AmbientCall& c) {
    if (g_dispatch == nullptr) {
        c.err = "this exe has no ambient support";
        return false;
    }
    return g_dispatch(c);
}

void modAmbientOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {{"set", luaSet}, {"use", luaUse},         {"reset", luaReset}, {"zone", luaZone},
                                    {"get", luaGet}, {"capture", luaCapture}, {"sets", luaSets},   {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "ambient");
    static const luaL_Reg kWeather[] = {{"get", luaWeatherGet}, {"lightning", luaWeatherLightning}, {nullptr, nullptr}};
    luaL_newlib(L, kWeather);
    lua_setglobal(L, "weather");
    static const luaL_Reg kMusic[] = {
        {"play", luaMusicPlay}, {"stop", luaMusicStop},     {"define", luaMusicDefine}, {"ambient", luaMusicAmbient},
        {"get", luaMusicGet},   {"tracks", luaMusicTracks}, {nullptr, nullptr}};
    luaL_newlib(L, kMusic);
    lua_setglobal(L, "music");
}

void modAmbientForget(lua_State* L) {
    if (g_dispatch == nullptr)
        return;
    AmbientCall& c = begin(L, "forget");
    g_dispatch(c);
}

}  // namespace platform
}  // namespace kernel
