#pragma once

// Exact port of checkCharacterAttackAttr (RETAIL GAMECORE 0x401C4118), unnamed FUN_401c4118
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AF3E8 -- any of attribute bits 0x0023800000000000 passes first; class 0x24000000 fails
// UPGRADED: mods -- checkCharacterAttackAttr is hookable
inline uint32_t checkCharacterAttackAttr(int32_t collResult) {
    AOM_MOD_HOOK(checkCharacterAttackAttr, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 401c4128 ld

    const uint64_t cls = value & ::manager::kCollisionAttrActionMask;
    const uint64_t group = value & ::manager::kCollisionAttrEtcMask;
    const uint64_t kind = value & ::manager::kCollisionAttrCamOptMask;

    if ((value & 0x0023800000000000ULL) != 0)  // 401c4130..58: 0x8e00 << 38
        return 1;
    if (cls == ::manager::kCollisionActHorseJump || cls == ::manager::kCollisionActFallWall ||
        cls == ::manager::kCollisionActFlyWall || cls == ::manager::kCollisionActBirdWall ||
        cls == ::manager::kCollisionActThruByRolling)
        return 0;
    if (group == ::manager::kCollisionEtcArrowThrough || group == ::manager::kCollisionEtcHorseOnlyStop ||
        group == ::manager::kCollisionEtcHorseStopPasThrough || group == ::manager::kCollisionEtcHorseAt ||
        group == ::manager::kCollisionEtcHorseAt2 || group == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;
    return (kind != ::manager::kCollisionCamOptLeave) ? 1u : 0u;  // 401c41f4
}

// Exact port of isPickupCollisionAttr (PREVIEW GAMECORE 0x401B3000)
// Name invented: not in the binary
// UPGRADED: mods -- isPickupCollisionAttr is hookable
inline bool isPickupCollisionAttr(int32_t collResult) {
    AOM_MOD_HOOK(isPickupCollisionAttr, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));  // 401b3008
    const uint64_t attr = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 401b3010 ld
    return (attr & ::manager::kCollisionAttrPartsMask) == ::manager::kCollisionPartsBreastR;  // 401b3018/301c/3020
}
