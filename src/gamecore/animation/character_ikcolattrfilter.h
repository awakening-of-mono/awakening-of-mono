#pragma once
#include "ik_work_decls.h"

namespace gamecore {}  // namespace gamecore

// Exact port of character_ikcolattrfilter (RETAIL GAMECORE 0x4013B4F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135E78 -- surface class 0x24000000 is also rejected
// UPGRADED: mods -- character_ikcolattrfilter is hookable
extern "C" std::int64_t character_ikcolattrfilter(std::int32_t* entry, std::int32_t unread) {
    AOM_MOD_HOOK(character_ikcolattrfilter, entry, unread);
    const uint64_t attr = *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(
        ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry))));

    const uint64_t cls = attr & ::manager::kCollisionAttrActionMask;    // a1 = v1 & 0x7c000000
    const uint64_t field = attr & ::manager::kCollisionAttrCamOptMask;  // a3 = v1 & 0x3c0000000000
    const uint64_t mask2 = attr & ::manager::kCollisionAttrEtcMask;     // v1 = v1 & 0xf80000000 (beq delay slot)

    // Surface-class rejects (bits 26..30) -> v0 = 0
    if (cls == ::manager::kCollisionActGripWall)
        return 0;
    if (cls == ::manager::kCollisionActHorseJump)
        return 0;
    if (cls == ::manager::kCollisionActFallWall)
        return 0;
    if (cls == ::manager::kCollisionActFlyWall)
        return 0;
    if (cls == ::manager::kCollisionActBirdWall)
        return 0;
    if (cls == ::manager::kCollisionActThruByRolling)  // 4013b550
        return 0;

    // Extended-mask rejects (bits 31..35) -> v0 = 0
    if (mask2 == ::manager::kCollisionEtcIkAndEffThrough)
        return 0;
    if (mask2 == ::manager::kCollisionEtcHorseOnlyStop)
        return 0;
    if (mask2 == ::manager::kCollisionEtcHorseStopPasThrough)
        return 0;
    if (mask2 == ::manager::kCollisionEtcHorseAt)
        return 0;
    if (mask2 == ::manager::kCollisionEtcHorseAt2)
        return 0;
    if (mask2 == ::manager::kCollisionEtcArrowThrough)
        return 0;
    if (mask2 == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;

    // Keep (v0 = 1) unless bits 42..45 equal exactly bit 43 (0x80000000000).
    return (field != ::manager::kCollisionCamOptLeave) ? 1 : 0;
}
