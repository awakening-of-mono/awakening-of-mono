#pragma once
// Between mod_lua_backend.cpp and mod_data_lua_backend.cpp: the step 3 data tables (cell, struct, mem, objects)
// and the explorer tabs of the Mods window.
#include <cstdint>

struct lua_State;

namespace kernel {
namespace platform {

// The host pointer of n bytes at a PS2 address when all of them lie in one mapped region, else nullptr.
void* modHostRange(std::uint64_t ps2addr, std::uint32_t n);
// Pushes a view of struct view `view` at addr when the whole struct is mapped; false (nothing pushed) otherwise.
bool modDataPushView(lua_State* L, std::uint64_t addr, int view);
// The PS2 address of the struct view or array at idx; false when it is neither.
bool modDataRefAddress(lua_State* L, int idx, std::uint32_t& addr);
// Adds cell, struct, mem and objects to a new mod state.
void modDataOpen(lua_State* L);
// The Cells, Structs and Objects tabs, inside the Mods window's tab bar; select (0..2) brings one to the front.
void modDataDrawExplorerTabs(int select = -1);
// Opens a struct view in the Structs tab, as its Open button does.
void modDataExplorerOpen(std::uint32_t addr, const char* viewName);

}  // namespace platform
}  // namespace kernel
