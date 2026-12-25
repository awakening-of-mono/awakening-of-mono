#pragma once
// The Lua `cutscene` table. The C functions and the timeline runner live in
// mod_cutscene_lua_backend.cpp (built with /EHs); the game side is gamecore/boss/mod_cutscene_backend.h, reached
// through the colossus module's dispatch. Without it (test_kernel) cutscene.play raises.

#include <string>

struct lua_State;

namespace kernel {
namespace platform {

// Adds `cutscene` to a new mod state.
void modCutsceneOpen(lua_State* L);
// Before a state closes: a cutscene it plays ends at once, its mode and camera back to the game's.
void modCutsceneForget(lua_State* L);
// Once per tick, after the colossus module's events and before on_tick: the playing cutscene's next step.
void modCutsceneTick();
// The workbench's cutscene director: on the next tick, mod `mod`'s state runs
// cutscene.play(cutscene.load(name, {colossus = handle})) (handle 0: no colossus).
void modCutscenePreview(const std::string& mod, const std::string& name, int handle);
// That request: "" none yet, "queued", "playing", "done" or "failed: <why>".
std::string modCutscenePreviewState();

}  // namespace platform
}  // namespace kernel
