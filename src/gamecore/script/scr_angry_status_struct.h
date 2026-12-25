#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A row of the scr_angry_status sheet (_SCRAngryStatus, 0x10): what updateAngryWork adds to or drains from
// SCRDataCtrlWork::angryValue per hit kind and per frame.
struct SCRAngryStatus {
    float decayRate;             // per second, scaled by animeDelta  // guess
    float hitGain;               // weapon types 1, 2, 4  // guess
    float strongHitGain;         // weapon types 0, 5  // guess
    std::int32_t sameTypeGains;  // non-zero: a weapon type equal to the damage type adds hitGain  // guess
};
static_assert(offsetof(SCRAngryStatus, decayRate) == 0x0);
static_assert(offsetof(SCRAngryStatus, hitGain) == 0x4);
static_assert(offsetof(SCRAngryStatus, strongHitGain) == 0x8);
static_assert(offsetof(SCRAngryStatus, sameTypeGains) == 0xC);
static_assert(sizeof(SCRAngryStatus) == 0x10);

}  // namespace gamecore
