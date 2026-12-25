#pragma once
#include "boss_decls.h"

namespace gamecore {

// --- IK Work Size Functions ---
// These return the size of various IK (Inverse Kinematics) work buffers.
// Used by boss character animations for limbs, beards, tails, etc.

// Exact port of getSizeAimIKWork (RETAIL GAMECORE 0x402244F0)
// UPGRADED: mods -- getSizeAimIKWork is hookable
//   Returns size of aim IK work buffer (48 bytes).
inline uint32_t getSizeAimIKWork() {
    AOM_MOD_HOOK(getSizeAimIKWork);
    return 0x30;
}

// Exact port of getSizeAttackIKWork (RETAIL GAMECORE 0x40224E30)
// UPGRADED: mods -- getSizeAttackIKWork is hookable
//   Returns size of attack IK work buffer (48 bytes).
inline uint32_t getSizeAttackIKWork() {
    AOM_MOD_HOOK(getSizeAttackIKWork);
    return 0x30;
}

// Exact port of getSizeBeardIKWork (RETAIL GAMECORE 0x40225F48)
// UPGRADED: mods -- getSizeBeardIKWork is hookable
//   Returns size of beard IK work buffer (976 bytes).
inline uint32_t getSizeBeardIKWork() {
    AOM_MOD_HOOK(getSizeBeardIKWork);
    return 0x3d0;
}

// Exact port of getSizeTailIKWork (RETAIL GAMECORE 0x40229018)
// UPGRADED: mods -- getSizeTailIKWork is hookable
//   Returns size of tail IK work buffer (976 bytes).
inline uint32_t getSizeTailIKWork() {
    AOM_MOD_HOOK(getSizeTailIKWork);
    return 0x3d0;
}

// --- Worm Boss Control Work Functions ---
// Control work setters for worm-type colossus (likely Phalanx or sandworm).

// Exact port of deleteWormCtrlWork (PREVIEW GAMECORE 0x401F3008):
// UPGRADED: mods -- deleteWormCtrlWork is hookable
// Empty destructor/cleanup function (no-op).
inline void deleteWormCtrlWork(void) {
    AOM_MOD_HOOK(deleteWormCtrlWork);
    return;
}

// Exact port of resetVelocityWormCtrlWork (RETAIL GAMECORE 0x40213B58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F30B8 -- worm ctrl work offsets
// UPGRADED: mods -- resetVelocityWormCtrlWork is hookable
// Clears velocity-related scalar fields and stores vf0 ({0,0,0,1}) at +0xa0.
inline void resetVelocityWormCtrlWork(uint64_t selfObj, int wormCtrlWork) {
    AOM_MOD_HOOK(resetVelocityWormCtrlWork, selfObj, wormCtrlWork);
    ::gamecore::WormCtrlWork* const workObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::WormCtrlWork>(static_cast<std::uint32_t>(wormCtrlWork));
    workObj->moveSpeed = 0.0f;
    workObj->moveAccel = 0.0f;
    workObj->fallSpeed = 0.0f;
    vu0::store(workObj->rotRateQuat, vu0::VF00);
}

}  // namespace gamecore
