#pragma once
// The Lua `arena` table. The Lua side lives in mod_arena_lua_backend.cpp
// (built with /EHs); the game side is gamecore/stage/mod_arena_backend.h in main.cpp's unity build, which registers its dispatch. Without one (test_kernel) every call raises.
#include <string>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// One placed object: a LayoutObjDef by name and its part (by name, else row `index`), arena-local.
struct ArenaPiece {
    std::string object, part;
    int index = 0;
    float pos[3] = {0, 0, 0};
    float yaw = 0, pitch = 0, roll = 0;  // degrees
    float sx = 1, sy = 1, sz = 1;
};

// One request from Lua to the game side, as ColossusCall, plus an arena's pieces and stage segments.
struct ArenaCall {
    std::string op;
    std::string str;
    std::vector<double> num;
    std::vector<ArenaPiece> pieces;
    std::vector<int> stages;
    std::vector<double> out;
    std::string outStr;
    std::string err;
};
using ArenaDispatch = bool (*)(ArenaCall& c);

void modArenaSetDispatch(ArenaDispatch fn);
// Adds `arena` to a new mod state.
void modArenaOpen(lua_State* L);
// Before a state closes: an arena it entered is left.
void modArenaForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
