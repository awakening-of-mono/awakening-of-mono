#pragma once
// What ambient.use("<colossus>") and ambient.use("underwater") mean: the look the game draws at each colossus's fight, its fog volumes included
// (an arena's look is its fog volumes, not its area's record). Data, measured on the retail PAL disc with
// tests/mods/ambient_looks_probe: from a New Game, --warp <colossus> (the colossus's restart point), the fog target and
// the light ambient.capture() reads there once the fog has settled.
#include <cstdint>

namespace kernel {
namespace platform {

struct AmbientColossusLook {
    const char* name;
    std::int32_t fogColor[3];
    float fogNear, fogFar, fogNearRate, fogFarRate;
    std::int32_t fogOffset;
};
inline constexpr AmbientColossusLook kAmbientColossusLooks[] = {
    {"valus", {126, 130, 107}, 4, 1200, 255, 64, 32},
    {"quadratus", {76, 90, 87}, 20, 1200, 255, 64, 23},
    {"gaius", {90, 85, 80}, 10, 1200, 255, 32, 29},
    {"phaedra", {125, 140, 115}, 16, 1200, 255, 15, 11},
    {"avion", {77, 90, 82}, 10, 1200, 255, 32, 29},
    {"barba", {80, 92, 88}, 7, 1200, 255, 96, 14},
    {"hydrus", {86, 90, 77}, 13, 1200, 255, 32, 10},
    {"kuromori", {230, 255, 225}, 25, 1200, 255, 37, 17},
    {"basaran", {55, 65, 55}, 45, 300, 255, 10, 64},
    {"dirge", {180, 190, 160}, 15, 1200, 255, 64, 14},
    {"celosia", {60, 60, 50}, 5, 400, 255, 64, 10},
    {"pelagia", {65, 75, 70}, 15, 2400, 255, 16, 29},
    {"phalanx", {239, 229, 199}, 20, 2400, 192, 64, 35},
    {"cenobia", {78, 90, 82}, 10, 100, 255, 32, 32},
    {"argus", {100, 110, 117}, 7, 1200, 255, 64, 23},
    {"malus", {14, 22, 15}, 15, 1200, 128, 32, 14},
    // under Pelagia's lake: the player held on its deepest bed sampled (-895, -7.31, -1522), the game camera at
    // (-894.4, -5.3, -1526.4), the game's underwater flag up (tests/mods/water_look_probe); water.add's default look
    {"underwater", {20, 30, 30}, 5, 400, 255, 0, 59},
};

// The light at every one of those spots: the same as every area record's (ambient, then the three distant lights'
// colour and heading, pitch, bank in degrees).
inline constexpr float kAmbientColossusAmbient[3] = {1.0f, 1.0f, 1.0f};
inline constexpr float kAmbientColossusLightColor[3][3] = {
    {1.5f, 1.5f, 1.5f}, {0.624f, 0.542f, 0.588f}, {0.288f, 0.328f, 0.374f}};
inline constexpr float kAmbientColossusLightDir[3][3] = {
    {20.0f, 33.0f, 0.0f}, {-60.0f, 0.0f, 0.0f}, {180.0f, -22.5f, 0.0f}};

}  // namespace platform
}  // namespace kernel
