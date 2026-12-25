#pragma once
#include <cstddef>
#include <cstdint>

namespace gamecore {

// A row of the scr_interest sheet (_SCRInterest); updateInterestWork walks them at stride 0x18.
// Times are seconds against animeDelta.
struct SCRInterest {
    std::uint8_t pad00[0x4];
    float radius;                // guess
    float duration;              // guess
    std::uint32_t cooldownInit;  // guess
    std::uint32_t scriptRef;     // guess
    float cooldown;              // guess
};
static_assert(offsetof(SCRInterest, pad00) == 0x0);
static_assert(offsetof(SCRInterest, radius) == 0x4);
static_assert(offsetof(SCRInterest, duration) == 0x8);
static_assert(offsetof(SCRInterest, cooldownInit) == 0xC);
static_assert(offsetof(SCRInterest, scriptRef) == 0x10);
static_assert(offsetof(SCRInterest, cooldown) == 0x14);
static_assert(sizeof(SCRInterest) == 0x18);

}  // namespace gamecore
