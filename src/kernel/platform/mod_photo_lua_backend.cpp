// The Lua `photo` table. Built with /EHs like mod_lua_backend.cpp. Nothing here
// raises: a definition the game side refuses is logged in the mod's log and returned as nil, why, so a mistake in one
// filter or preset never stops the mod.
#include "mod_photo_lua_backend.h"

#include <cstdio>
#include <string>

#include "mod_lua_include_backend.h"

#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

PhotoDispatch g_dispatch = nullptr;

PhotoCall& call() {
    static PhotoCall c;
    return c;
}

PhotoCall& begin(lua_State* L, const char* op) {
    PhotoCall& c = call();
    c.op = op;
    c.owner = L != nullptr ? modKeyOf(L) : std::string();
    c.fields.clear();
    c.names.clear();
    c.out = false;
    c.err.clear();
    return c;
}

// The definition table at index 1 into c; false with c.err set.
bool readTable(lua_State* L, PhotoCall& c) {
    if (!lua_istable(L, 1)) {
        c.err = "the definition is a table";
        return false;
    }
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            lua_pop(L, 2);
            c.err = "the table's keys are field names";
            return false;
        }
        const char* key = lua_tostring(L, -2);
        const int t = lua_type(L, -1);
        if (std::string(key) == "name" && t == LUA_TTABLE) {
            lua_pushnil(L);
            while (lua_next(L, -2) != 0) {
                if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING) {
                    lua_pop(L, 4);
                    c.err = "name is a text, or a table of language code = text";
                    return false;
                }
                c.names.emplace_back(lua_tostring(L, -2), lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        } else if (std::string(key) == "name" && t == LUA_TSTRING) {
            c.names.emplace_back(std::string(), lua_tostring(L, -1));
        } else if (t == LUA_TNUMBER) {
            PhotoField f;
            f.kind = PhotoField::Number;
            f.key = key;
            f.num = lua_tonumber(L, -1);
            c.fields.push_back(f);
        } else if (t == LUA_TSTRING) {
            PhotoField f;
            f.kind = PhotoField::String;
            f.key = key;
            f.str = lua_tostring(L, -1);
            c.fields.push_back(f);
        } else if (t == LUA_TBOOLEAN) {
            PhotoField f;
            f.kind = PhotoField::Boolean;
            f.key = key;
            f.num = lua_toboolean(L, -1) != 0 ? 1.0 : 0.0;
            c.fields.push_back(f);
        } else {
            c.err = std::string("'") + key + "' is a " + lua_typename(L, t) + "; a field is a number, text or boolean";
            lua_pop(L, 2);
            return false;
        }
        lua_pop(L, 1);
    }
    return true;
}

bool run(PhotoCall& c) {
    if (g_dispatch == nullptr) {
        c.err = "this exe has no photo mode support";
        return false;
    }
    return g_dispatch(c);
}

// add_filter and add_preset: true, or nil and why, the refusal logged.
int add(lua_State* L, const char* op) {
    PhotoCall& c = begin(L, op);
    if (readTable(L, c) && run(c)) {
        lua_pushboolean(L, 1);
        return 1;
    }
    if (c.err.empty())
        c.err = "refused";
    modWriteLog(L, "warn", std::string("photo.") + op + ": rejected: " + c.err);
    lua_pushnil(L);
    lua_pushstring(L, c.err.c_str());
    return 2;
}

// photo.add_filter(def): a filter after the game's own in photo mode's Filter list
int luaAddFilter(lua_State* L) {
    return add(L, "add_filter");
}
// photo.add_preset(def): a preset after the player's own in photo mode's Preset list
int luaAddPreset(lua_State* L) {
    return add(L, "add_preset");
}
// photo.is_open(): photo mode is open now
int luaIsOpen(lua_State* L) {
    PhotoCall& c = begin(L, "is_open");
    lua_pushboolean(L, g_dispatch != nullptr && g_dispatch(c) && c.out ? 1 : 0);
    return 1;
}

}  // namespace

void modPhotoSetDispatch(PhotoDispatch fn) {
    g_dispatch = fn;
}
void modPhotoOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {
        {"add_filter", luaAddFilter}, {"add_preset", luaAddPreset}, {"is_open", luaIsOpen}, {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "photo");
}
void modPhotoForget(lua_State* L) {
    if (g_dispatch == nullptr)
        return;
    PhotoCall& c = begin(L, "forget");
    g_dispatch(c);
}

}  // namespace platform
}  // namespace kernel
