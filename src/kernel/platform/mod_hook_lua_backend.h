#pragma once
// Between mod_lua_backend.cpp and mod_hook_lua_backend.cpp: the Lua `hook` and `game` tables, the hook dispatch and
// the Hooks tab of the Mods window.
#include <cstdint>
#include <string>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// ---- mod_hook_lua_backend.cpp, for mod_lua_backend.cpp

// Whether this exe carries the hook lines. Without them hooks register but never fire, and
// game.call raises.
bool modHooksBuilt();
// Adds `hook` and `game` to a new mod state.
void modHooksOpen(lua_State* L);
// Drops every hook, rule and observer a state registered, before the state closes.
void modHooksForget(lua_State* L);
// Once per tick, before on_tick: observers get the tick's calls.
void modHooksTick();
// Once per game frame, mods or not: the per-frame peaks of AOM_MOD_CALL_COUNTS.
void modHooksFrame();
// The Hooks tab, inside the Mods window's tab bar.
void modHooksDrawTab();

// For tests and the Mods window: trace one function's calls (by its Lua name), and the trace so far.
bool modHooksSetTraced(const char* name, bool on);
struct ModHookTraceLine {
    unsigned tick;
    std::string text;
};
std::vector<ModHookTraceLine> modHooksTrace();
struct ModHookCounts {
    unsigned long long calls = 0, skips = 0, busy = 0;
    int hooks = 0, rules = 0, observers = 0;
};
ModHookCounts modHooksCounts(const char* name);

#if AOM_MOD_HOOKS
// A host hook (the colossus module, mod_colossus_backend.h): one C++ function per hookable function, run before
// the rules and Lua pre hooks. Returning true skips the body, the argument rules and the Lua pre hooks, with f.ret
// as the result. nullptr removes it. False when the name is not hookable in this exe.
namespace modhook {
struct Frame;
}
using ModHostHook = bool (*)(modhook::Frame& f);
bool modHooksSetHost(const char* name, ModHostHook fn);
// A host hook run after the body (or after a pre hook skipped it), before the Lua post hooks; its result is ignored.
bool modHooksSetHostAfter(const char* name, ModHostHook fn);
#endif

// ---- mod_lua_backend.cpp, for mod_hook_lua_backend.cpp

// A protected call of the function under nargs arguments on L's stack top, with a fresh instruction budget unless
// it nests inside another call on the same state. nresults stay on the stack on success.
bool modCallProtected(lua_State* L, int nargs, int nresults, std::string& err);
// The error goes to the mod's error list and log, as a callback's does.
void modReportError(lua_State* L, const std::string& where, const std::string& err);
void modWriteLog(lua_State* L, const char* level, const std::string& text);
const std::string& modKeyOf(lua_State* L);
// The running state of the enabled mod with this key (its id), or nullptr.
lua_State* modStateOf(const std::string& key);
// True while L runs Lua on another fiber: a hook arriving now on this fiber must not enter it.
bool modStateBusyElsewhere(lua_State* L);
// Above 0 while on_tick, an observer or a hook runs: the only places game.call may run a game function.
extern int g_modGameContext;

}  // namespace platform
}  // namespace kernel
