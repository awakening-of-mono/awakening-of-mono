#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

enum TimeAttackCloseFlags : std::uint32_t {  // guess
    kTaCloseIn = 0x2u,                       // guess
    kTaClosePause = 0x4u,                    // guess
    kTaCloseRetry = 0x8u,                    // guess
    kTaCloseEnd = 0x10u,                     // guess
    kTaCloseTime = 0x20u,                    // guess
    kTaCloseOver = 0x40u,                    // guess
    kTaCloseOverBg = 0x80u,                  // guess
    kTaCloseAll = 0xFEu,                     // guess
};

// g_TimeAttack, 0x20 bytes by its retail symbol size; g_Replay follows it.
struct TimeAttack {
    std::uint8_t pad00[0x4];
    std::int32_t menuState;  // guess
    std::int32_t inOverMenu;   // guess
    std::uint32_t closeFlags;  // guess
    std::int32_t timeAttackTimeFlag;
    float timeLimit;  // guess
    float timeAttackTimer;
    std::uint8_t pad1C[0x4];
};

static_assert(sizeof(TimeAttack) == 0x20);
static_assert(offsetof(TimeAttack, menuState) == 0x04);
static_assert(offsetof(TimeAttack, inOverMenu) == 0x08);
static_assert(offsetof(TimeAttack, closeFlags) == 0x0C);
static_assert(offsetof(TimeAttack, timeAttackTimeFlag) == 0x10);
static_assert(offsetof(TimeAttack, timeLimit) == 0x14);
static_assert(offsetof(TimeAttack, timeAttackTimer) == 0x18);

}  // namespace gamecore

inline ::gamecore::TimeAttack* g_TimeAttack() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::TimeAttack>(cell::gamecore::g_TimeAttack);
}
