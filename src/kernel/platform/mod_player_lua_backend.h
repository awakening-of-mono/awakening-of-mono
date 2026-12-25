#pragma once
// The Lua `player` table: the player's ability numbers, the bow's
// arrows, and the game's own items. The Lua side lives in mod_player_lua_backend.cpp (built with /EHs); the game side
// is gamecore/player/mod_player_backend.h in main.cpp's unity build, which registers its
// dispatch. Without one (test_kernel) every call raises.
#include <string>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// One request from Lua to the game side.
struct PlayerCall {
    std::string op;
    std::string owner;  // the mod's key
    std::string name;   // a value's or an item's name
    double value = 0;
    bool hasValue = false;
    bool on = true;
    std::vector<double> args;  // numbers in: a rest spot's x, y, z, yaw, reach
    std::vector<double> out;
    std::vector<std::string> outNames;
    std::string outStr;
    std::string outStr2;  // get: the animation the player's motion plays
    std::string err;
};
using PlayerDispatch = bool (*)(PlayerCall& c);

void modPlayerSetDispatch(PlayerDispatch fn);
// Adds `player` to a new mod state.
void modPlayerOpen(lua_State* L);
// Before a state closes: its values and items go back to the game's.
void modPlayerForget(lua_State* L);
// Once per tick, before on_tick: the values in force are written where the game reads them.
void modPlayerTick();
// A New Game or a loaded save: the items mods gave or took go back to that story's, before on_state_loaded runs.
void modPlayerStoryChanged();

}  // namespace platform
}  // namespace kernel
