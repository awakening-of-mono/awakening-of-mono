#pragma once
// The Lua `creatures` and `agro` tables. The Lua side lives in
// mod_wildlife_lua_backend.cpp (built with /EHs); the game side is gamecore/boss/mod_wildlife_backend.h, reached
// through the colossus dispatch (ops wl_* and ag_*). Without it (test_kernel) every call raises.

struct lua_State;

namespace kernel {
namespace platform {

// Adds `creatures` and `agro` to a new mod state.
void modWildlifeOpen(lua_State* L);
// Before a state closes: its creatures go and the game's own come back.
void modWildlifeForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
