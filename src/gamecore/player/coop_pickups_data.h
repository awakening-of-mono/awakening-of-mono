#pragma once
// Split-screen co-op (PC upgrade, setting coop; no PS2 equivalent): the extra white-tail lizard spots co-op adds.
// Positions are world coordinates (the game's layout class +0x134 space).
#include <cstdint>

namespace gamecore {
namespace coop_pickups {

// A small-animal point of area `area` at `pos`: a copy of point `templatePoint` of area `templateArea`'s table
// (a lizard), taken the first time that table is resident.
struct ExtraLizard {
    std::int32_t area;
    std::int32_t templateArea;
    std::int32_t templatePoint;
    float pos[3];
};

inline constexpr ExtraLizard kLizards[] = {
    {45, 45, 1, {-288.0f, 11.3f, -262.0f}},
    {55, 45, 1, {-312.0f, -5.0f, 50.0f}},
    {34, 34, 0, {85.0f, -6.8f, -860.0f}},
    {54, 54, 0, {15.0f, 2.7f, 345.0f}},
};

inline constexpr int kLizardCount = static_cast<int>(sizeof(kLizards) / sizeof(kLizards[0]));

}  // namespace coop_pickups
}  // namespace gamecore
