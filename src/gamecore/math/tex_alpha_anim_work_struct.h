#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The 24-byte work bootTexAlphaAnim hands its stepValueToGoal child task: the task steps alpha toward goalAlpha by
// step, applying it to the texture texName names.
struct TexAlphaAnimWork {   // guess
    std::int32_t running;   // bootTexAlphaAnim spawns the task only while it is 0  // guess
    float alpha;            // guess
    float goalAlpha;        // guess
    float step;             // guess
    std::uint32_t texName;  // guess
    std::uint8_t pad14[0x4];
};
static_assert(offsetof(TexAlphaAnimWork, running) == 0x0);
static_assert(offsetof(TexAlphaAnimWork, alpha) == 0x4);
static_assert(offsetof(TexAlphaAnimWork, goalAlpha) == 0x8);
static_assert(offsetof(TexAlphaAnimWork, step) == 0xC);
static_assert(offsetof(TexAlphaAnimWork, texName) == 0x10);
static_assert(sizeof(TexAlphaAnimWork) == 0x18);

}  // namespace gamecore
