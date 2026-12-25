#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "game_util_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {

// Exact port of playerPlaneJudgeFunc (RETAIL GAMECORE 0x40179B58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171018 -- surface class 0x24000000 is also excluded
// UPGRADED: mods -- playerPlaneJudgeFunc is hookable
inline uint32_t playerPlaneJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(playerPlaneJudgeFunc, collResult);
    const int32_t attr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attr));
    const uint64_t low = value & ::manager::kCollisionAttrActionMask;
    const uint64_t high = value & ::manager::kCollisionAttrEtcMask;
    const uint64_t band = value & ::manager::kCollisionAttrCamOptMask;

    if (low == ::manager::kCollisionActJumpWall || low == ::manager::kCollisionActFallWall ||
        low == ::manager::kCollisionActFlyWall || low == ::manager::kCollisionActBirdWall ||
        low == ::manager::kCollisionActThruByRolling || low == ::manager::kCollisionActNoReactionWall ||
        low == ::manager::kCollisionActGripWall || low == ::manager::kCollisionActHorseJump) {
        return 0;
    }
    if (high == ::manager::kCollisionEtcHorseOnlyStop || high == ::manager::kCollisionEtcHorseStopPasThrough ||
        high == ::manager::kCollisionEtcMizo || high == ::manager::kCollisionEtcHorseAt ||
        high == ::manager::kCollisionEtcHorseAt2 || high == ::manager::kCollisionEtcCameraOnlyStop) {
        return 0;
    }
    return (band != ::manager::kCollisionCamOptLeave) ? 1u : 0u;
}

// Exact port of playerPlaneJudgeFuncCameraFilter (RETAIL GAMECORE 0x40179C50):
// UPGRADED: mods -- playerPlaneJudgeFuncCameraFilter is hookable
inline uint32_t playerPlaneJudgeFuncCameraFilter(void* param) {
    AOM_MOD_HOOK(playerPlaneJudgeFuncCameraFilter, param);
    const int32_t paramAdr = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(param));
    const int32_t flagsAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(paramAdr)));
    uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(flagsAdr));
    uint64_t lowMask = flags & ::manager::kCollisionAttrActionMask;

    if (lowMask == ::manager::kCollisionActThruByRolling) {
        return 1;
    }

    // 40179c84/88: the SECOND call, a0 = s0 = param set in the delay slot; 40179c94 reloads.
    const int32_t flagsAdr2 = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(paramAdr)));
    flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(flagsAdr2));
    lowMask = flags & ::manager::kCollisionAttrActionMask;  // 40179ca4 and a2,v1,s1

    uint64_t midMask = flags & ::manager::kCollisionAttrEtcMask;      // 0xf800 << 20
    uint64_t highMask = flags & ::manager::kCollisionAttrCamOptMask;  // 0xf000 << 30

    // 40179cac..40179ce8: eight `lui`-formed low bands, each -> v1 = 0 -> return 0.
    if (lowMask == ::manager::kCollisionActJumpWall ||        // lui 0x3400
        lowMask == ::manager::kCollisionActFallWall ||        // lui 0x6400
        lowMask == ::manager::kCollisionActFlyWall ||         // lui 0x6800
        lowMask == ::manager::kCollisionActBirdWall ||        // lui 0x6c00
        lowMask == ::manager::kCollisionActThruByRolling ||   // s2 again (redundant but in code, 40179cd0)
        lowMask == ::manager::kCollisionActNoReactionWall ||  // lui 0x4800
        lowMask == ::manager::kCollisionActGripWall ||        // lui 0x3000
        lowMask == ::manager::kCollisionActHorseJump) {       // lui 0x0400
        return 0;
    }

    // 40179cf0..40179d4c: six mid bands. The first five are `beql`, so the
    // `daddu v1,zero,zero` in each delay slot is NULLIFIED when not taken and midMask
    // survives into the next comparison; the sixth is a plain `beq`.
    if (midMask == ::manager::kCollisionEtcHorseOnlyStop ||        // 0x8000 << 18
        midMask == ::manager::kCollisionEtcHorseStopPasThrough ||  // 0xb800 << 20
        midMask == ::manager::kCollisionEtcMizo ||                 // 0x8000 << 16
        midMask == ::manager::kCollisionEtcHorseAt ||              // 0xc000 << 18
        midMask == ::manager::kCollisionEtcHorseAt2 ||             // 0xa000 << 19
        midMask == ::manager::kCollisionEtcCameraOnlyStop) {       // 0xa000 << 18
        return 0;
    }

    return (highMask != ::manager::kCollisionCamOptLeave) ? 1u : 0u;  // 0x8000 << 28
}

// Exact port of pathJudgeFunc (RETAIL GAMECORE 0x401FA3B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB438 -- bit 61 rejects; bands 0x200000000/0xB80000000 and low 0x7C000000 accept; low 0x24000000 replaces 0x04000000 in the rejects
// UPGRADED: mods -- pathJudgeFunc is hookable
inline uint32_t pathJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(pathJudgeFunc, collResult);
    const int32_t attr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attr));
    const uint64_t top = value & ::manager::kCollisionAttrPath;
    const uint64_t high = value & ::manager::kCollisionAttrEtcMask;
    const uint64_t band = value & ::manager::kCollisionAttrCamOptMask;
    const uint64_t low = value & ::manager::kCollisionAttrActionMask;

    if (top != 0)
        return 0;
    if (high == ::manager::kCollisionEtcHorseOnlyStop || high == ::manager::kCollisionEtcHorseStopPasThrough ||
        low == ::manager::kCollisionActHorseStandbyOn)
        return 1;
    if (low == ::manager::kCollisionActFallWall || low == ::manager::kCollisionActFlyWall ||
        low == ::manager::kCollisionActBirdWall || low == ::manager::kCollisionActThruByRolling)
        return 0;
    if (high == ::manager::kCollisionEtcHorseAt || high == ::manager::kCollisionEtcHorseAt2 ||
        high == ::manager::kCollisionEtcCameraOnlyStop || high == ::manager::kCollisionEtcArrowThrough)
        return 0;
    return (band != ::manager::kCollisionCamOptLeave) ? 1u : 0u;
}

// Exact port of weaponRayJudgeFunc (RETAIL GAMECORE 0x4017A238)
// Name invented: not in the binary
// UPGRADED: mods -- weaponRayJudgeFunc is hookable
// The weapon two-bone ray's record judge (t1 of _SCRGetCollisionTwoBoneRay in the sword-hit
// callbacks): playerPlaneJudgeFunc's bands, plus the 0x24000000 low band and the 0x9400<<38 class.
inline uint32_t weaponRayJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(weaponRayJudgeFunc, collResult);
    auto attrOf = [collResult]() -> uint64_t {
        const int32_t attr = ::manager::GetCollisionDBAttributeAdr(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
        return *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attr));
    };
    if ((attrOf() & ::manager::kCollisionAttrDpMask) == ::manager::kCollisionDpSplSwordThrough)
        return 0;
    const uint64_t value = attrOf();
    const uint64_t low = value & ::manager::kCollisionAttrActionMask;
    const uint64_t high = value & ::manager::kCollisionAttrEtcMask;
    const uint64_t band = value & ::manager::kCollisionAttrCamOptMask;
    if (low == ::manager::kCollisionActJumpWall || low == ::manager::kCollisionActFallWall ||
        low == ::manager::kCollisionActFlyWall || low == ::manager::kCollisionActBirdWall ||
        low == ::manager::kCollisionActThruByRolling || low == ::manager::kCollisionActNoReactionWall ||
        low == ::manager::kCollisionActGripWall || low == ::manager::kCollisionActHorseJump) {
        return 0;
    }
    if (high == ::manager::kCollisionEtcHorseOnlyStop || high == ::manager::kCollisionEtcHorseStopPasThrough ||
        high == ::manager::kCollisionEtcMizo || high == ::manager::kCollisionEtcHorseAt ||
        high == ::manager::kCollisionEtcHorseAt2 || high == ::manager::kCollisionEtcCameraOnlyStop) {
        return 0;
    }
    return (band != ::manager::kCollisionCamOptLeave) ? 1u : 0u;
}

}  // namespace gamecore
