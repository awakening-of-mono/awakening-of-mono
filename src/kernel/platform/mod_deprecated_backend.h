#pragma once
// A deprecated mod API call (tools/mod_lua_api.txt "@deprecated: <use instead>, removed in API <n>"): its C function
// calls modDeprecated first, so the first call of it by a mod writes one line to that mod's log naming the
// replacement. tools/gen_mod_lua_annotations.py checks each deprecated block's C function makes this call with the
// block's name, replacement and number, and that no call here lacks its block.
#include <string>

#include "mod_hook_lua_backend.h"
#include "mod_lua_include_backend.h"

namespace kernel {
namespace platform {

inline void modDeprecated(lua_State* L, const char* name, const char* useInstead, int removedIn) {
    // Once per mod state: a reload starts its own state, so it logs again.
    static constexpr const char* kSeen = "aom.deprecated";
    if (lua_getfield(L, LUA_REGISTRYINDEX, kSeen) != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, kSeen);
    }
    const bool seen = lua_getfield(L, -1, name) != LUA_TNIL;
    lua_pop(L, 1);
    if (!seen) {
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, name);
        // The log's line on stderr names the mod: "[mod <id>] warn: ...".
        modWriteLog(L, "warn",
                    std::string(name) + " is deprecated and goes in mod API " + std::to_string(removedIn) + ": use " +
                        useInstead);
    }
    lua_pop(L, 1);
}

}  // namespace platform
}  // namespace kernel
