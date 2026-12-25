#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// MissileWork::missileType: the boss that fires it (SCRSetupMissile1's caller) and the LWS each type plays.
enum MissileType : std::int32_t {
    kMissileRejected = -1,
    kMissileTortoise = 0,      // Basaran, tortoiseLaunchMissile; TTS_PLS_SHOOT
    kMissilePoseidon = 1,      // Pelagia, computeNormalizedDirectionQuat; PSD_PLS_SHOOT
    kMissileBuddha = 2,        // Malus, SCRFuncBuddhaMissileMain; BUDDHA_SHOOT, homes on the player
    kMissileBuddha2 = 3,       // Malus, SCRFuncBuddhaMissileMain2; BUDDHA_SHOOT
    kMissileYamoriBreath = 4,  // Kuromori, computeAimDirectionAndFireMissile; YAMORI_B_BREATH_BALL
};

// The 0x20-byte work nico_missile1start allocates and hands to extractProjectileDirection /
// projectileUpdateCoroutine as their sub-thread argument.
struct MissileWork {  // guess
    std::uint8_t pad00[0x10];
    std::int32_t missileType;  // nico_missile1start's argument; -1 once extractProjectileDirection rejects it  // guess
    std::uint8_t pad14[0xC];
};
static_assert(offsetof(MissileWork, missileType) == 0x10);
static_assert(sizeof(MissileWork) == 0x20);

}  // namespace gamecore
