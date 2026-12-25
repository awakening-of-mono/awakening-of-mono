#pragma once
// The Lua `ambient` table: an area's fog and light. The Lua side lives in
// mod_ambient_lua_backend.cpp (built with /EHs); the game side is gamecore/stage/mod_ambient_backend.h in main.cpp's
// unity build, which registers its dispatch. Without one (test_kernel) every
// call raises.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "mod_ambient_colossus_looks_backend.h"

struct lua_State;

namespace kernel {
namespace platform {

// A look: the fields a mod sets, each with its bit in a mask; a field left out stays the game's.
struct AmbientLook {
    enum : std::uint32_t {
        kFogColor = 1u,
        kFogNear = 2u,
        kFogFar = 4u,
        kFogNearRate = 8u,
        kFogFarRate = 16u,
        kFogOffset = 32u,
    };
    enum : std::uint32_t { kAmbient = 1u, kAmbientOn = 2u, kSpecularity = 4u };
    static constexpr std::uint32_t lightColor(int i) { return 1u << (3 + 3 * i); }
    static constexpr std::uint32_t lightDir(int i) { return 1u << (4 + 3 * i); }
    static constexpr std::uint32_t lightOn(int i) { return 1u << (5 + 3 * i); }

    std::uint32_t fogMask = 0;
    std::int32_t fogColor[3] = {0, 0, 0};
    float fogNear = 0, fogFar = 0, fogNearRate = 0, fogFarRate = 0;
    std::int32_t fogOffset = 0;

    std::uint32_t lightMask = 0;
    float ambient[3] = {0, 0, 0};
    std::int32_t ambientOn = 1;
    float specularity = 0;
    float color[3][3] = {};
    float dir[3][3] = {};  // heading, pitch, bank in degrees, as the game's light angles
    std::int32_t on[3] = {0, 0, 0};

    // The sky, the storm's lightning and the rain (mod_sky_backend.h): sky "world", "malus", "none" or "model" (a
    // mod's model in place of the world's dome: skyObject, skyPart / skyIndex, of the asset group skyMod/skyGroup);
    // lightning and rain on or off.
    enum : std::uint32_t { kSky = 1u, kLightning = 2u, kRain = 4u };
    std::uint32_t skyMask = 0;
    std::string sky;
    std::int32_t lightning = 0;
    std::int32_t rain = 0;
    std::string skyObject, skyPart, skyMod, skyGroup;
    std::int32_t skyIndex = 0;
    float skyScale = 1.0f;

    // Music and ambient sound (gamecore/stage/mod_sound_backend.h): `music` a track that plays while the look holds
    // ("" none; either way the game's fight music is held back), `fightMusic` the track the game's fight plays in place
    // of its own ("" none), `sound` the ambient set: a game area's, one stream, or "" none.
    enum : std::uint32_t { kMusic = 1u, kFightMusic = 2u, kSound = 4u };
    std::uint32_t soundMask = 0;
    std::string music, fightMusic, sound;
    float musicVolume = 1.0f, soundVolume = 1.0f;
};

// The sky sets a look's `sky` takes: the game's own dome, Malus's dark dome over it, or no dome.
inline constexpr const char* kSkySets[] = {"world", "malus", "none"};

// A zone: a circle (r > 0) or an axis-aligned box (w, d > 0) on the ground, world x and z.
struct AmbientZone {
    float x = 0, z = 0, r = 0, w = 0, d = 0;
};

// One request from Lua to the game side.
struct AmbientCall {
    std::string op;
    std::string owner;  // the mod's key
    std::string name;   // a zone's name
    std::string use;    // a game area's set to start from: "H4", "47", "avion", "here"
    AmbientLook look;
    AmbientZone zone;
    double blend = 0;  // seconds
    // weather.lightning's place and length (has_at: x and z given; seconds 0: one pass of the game's animation)
    bool hasAt = false;
    double x = 0, z = 0, seconds = 0;
    // music.play / music.stop: the track ("" stop), its volume (0..1) and fade in or out (seconds; < 0: the default)
    std::string track;
    double volume = 1, fade = -1;
    std::vector<double> out;
    std::string outStr;
    std::string err;
};
using AmbientDispatch = bool (*)(AmbientCall& c);

// The names `use` takes besides a square or an area number, with the area each stands in:
// a colossus's name means the look drawn at its fight
// (mod_ambient_colossus_looks_backend.h), "underwater" the look under Pelagia's lake (the same table), "shrine" its
// area's record.
struct AmbientNamedSet {
    const char* name;
    int area;
};
inline constexpr AmbientNamedSet kAmbientNamedSets[] = {
    {"valus", 55},   {"quadratus", 35}, {"gaius", 24},   {"phaedra", 56}, {"avion", 47},   {"barba", 63},
    {"hydrus", 13},  {"kuromori", 66},  {"basaran", 33}, {"dirge", 41},   {"celosia", 15}, {"pelagia", 26},
    {"phalanx", 64}, {"cenobia", 22},   {"argus", 16},   {"malus", 85},   {"shrine", 45},  {"underwater", 26}};

// A mod's music file, named "<mod id>:<track>": <mod>/music/<track>.ogg, .wav or .mp3 (the first there, in that
// order), and the loop music.define gave it (loopSet false: the file's own loop tags, else the whole file). `gen`
// changes when music.define changes the loop.
struct ModMusicFile {
    std::filesystem::path path;
    bool loopSet = false, loop = true;
    double loopStart = 0, loopEnd = -1;
    std::uint32_t gen = 0;
};
// False with err when the name is not "<id>:<track>" of an enabled mod's file.
bool modMusicFile(const std::string& name, ModMusicFile& out, std::string& err);
// The folder of the enabled mod with this key, or empty (mod_lua_backend.cpp).
std::filesystem::path modFolderOfKey(const std::string& key);

// A water body's look under its surface (water.add's `underwater`, gamecore/stage/mod_water_backend.h) by default:
// the named set "underwater" (the game's look under Pelagia's lake, kAmbientColossusLooks), and its blend in seconds
// (short: the camera crosses the surface in a frame or two, and a blend of 0 would snap foginterp's mode word).
inline constexpr const char* kUnderwaterLook = "underwater";
inline constexpr double kUnderwaterBlend = 0.1;

// A look's fields from the Lua table at t into c (look, use, blend), as ambient.set reads them; raises a Lua error
// ("ambient.<what>: ...") on a bad field.
void modAmbientReadLook(lua_State* L, int t, AmbientCall& c, const char* what);

void modAmbientSetDispatch(AmbientDispatch fn);
// A request from host code (the workbench's preview); false with c.err set, or when there is no game side.
bool modAmbientRun(AmbientCall& c);
// Adds `ambient`, `weather` and `music` to a new mod state.
void modAmbientOpen(lua_State* L);
// Before a state closes: its look and its zones go, the game's own look back.
void modAmbientForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
