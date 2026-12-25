#pragma once
// The Lua `colossus` table. The Lua side lives in
// mod_colossus_lua_backend.cpp (built with /EHs); the game side is gamecore/boss/mod_colossus_backend.h in main.cpp's
// unity build, which registers its dispatch. Without one (test_kernel) every
// call raises.
#include <cstdint>
#include <string>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// One request from Lua to the game side: an operation name, a handle, numbers and one string in; numbers and one
// string out. False with `err` set on failure.
struct ColossusCall {
    std::string op;
    int handle = 0;
    std::vector<double> num;
    std::string str;
    std::vector<double> out;
    std::string outStr;
    std::string err;
};
using ColossusDispatch = bool (*)(ColossusCall& c);

// kColossusReloaded: the workbench's hot reload spawned the colossus again (workbench.on_reloaded).
enum ColossusEventKind { kColossusDefeated = 1, kColossusPlayerDied = 2, kColossusReloaded = 3 };

void modColossusSetDispatch(ColossusDispatch fn);
// One call through the game side's dispatch, for the other Lua tables that reach it (cutscene); false with c.err set
// when there is no game side (test_kernel) or the call failed.
bool modColossusCall(ColossusCall& c);
// Adds `colossus` to a new mod state.
void modColossusOpen(lua_State* L);
// Before a state closes: its callbacks go, and the colossi it spawned are despawned on the next tick.
void modColossusForget(lua_State* L);
// Once per tick, before on_tick: the game side's events reach the callbacks of the mod that spawned the colossus.
void modColossusTick();
// From the game side's pose window: runs the on_pose callback of the mod that spawned colossus `handle`, on the
// fiber posing it. A callback that errors is turned off.
void modColossusRunPose(int handle);
// The GameObject names a packed group blob holds.
std::vector<std::string> modGroupGameObjects(const std::vector<std::uint8_t>& blob);

// A mod group's group.json "motion_options" ({game object: {motion: {loop, rate, blend_in, blend_out, look}}},
// written by tools/import_gltf.py): what colossus.motion takes for an option its caller leaves out. rate is a speed
// (1 = the default step), blends are frames; look false keeps colossus.look_at's gaze off the head while the motion
// plays. hasX false: not given.
struct ModMotionDefaults {
    bool hasLoop = false, hasRate = false, hasBlendIn = false, hasBlendOut = false, hasLook = false;
    bool loop = true, look = true;
    float rate = 1.0f, blendIn = 0.0f, blendOut = 0.0f;
};
void modMotionDefaultsClear();
void modMotionDefaultsSet(const std::string& object, const std::string& motion, const ModMotionDefaults& d);
bool modMotionDefaults(const std::string& object, const std::string& motion, ModMotionDefaults& out);

// A mod group's group.json "chains" ({game object: [{from, to, nodes, pull, gravity, damping, stiffness, wind,
// colliders: [{from, to, radius}]}]}, written by tools/import_gltf.py from the bones' aom_chain extras): the cloth chains
// a colossus of that object gets when it spawns (gamecore/boss/mod_cloth_backend.h). v: pull, gravity, damping,
// stiffness, wind, NaN where not given; nodes 0: one per bone and one for the tip.
struct ModChainSpec {
    struct Collider {
        int from = -1, to = -1;
        float radius = 0.0f;
    };
    int from = -1, to = -1, nodes = 0;
    float v[5] = {0, 0, 0, 0, 0};
    std::vector<Collider> colliders;
};
void modGroupChainsClear();
void modGroupChainsSet(const std::string& object, const std::vector<ModChainSpec>& chains);
bool modGroupChains(const std::string& object, std::vector<ModChainSpec>& out);

// A mod group's group.json "weak_textures" ({game object: {point: [texture, ...]}}, written by tools/import_gltf.py
// from the materials marked aom_weak_texture): what colossus.weak_texture names for each point of a colossus of that
// object when it spawns, unless the mod names its own. points[i] is point i + 1's, empty for none.
void modGroupWeakTexturesClear();
void modGroupWeakTexturesSet(const std::string& object, const std::vector<std::vector<std::string>>& points);
bool modGroupWeakTextures(const std::string& object, std::vector<std::vector<std::string>>& out);

// A mod group whose group.json says "imported": true (tools/import_gltf.py wrote its colossus model), by the stage
// segment it loads as: such a colossus is lit the same at every scale (mod_colossus_backend.h).
void modGroupImportedClear();
void modGroupImportedSet(const std::string& mod, const std::string& group, bool on);
bool modGroupImported(int stage);

}  // namespace platform
}  // namespace kernel
