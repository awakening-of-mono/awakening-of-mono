#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "player_start.h"                  // kernel::xff_import rd32 / resolveImport
#include "../../kernel/pad/pad.h"          // kernel::getPadSystem (host pad backend) — leaf #5 seam
#include "../../kernel/math/quaternion.h"  // kernel::SetQuaternionByAxisRotate (0x4000F8B8)
#include "../../kernel/kernel.h"           // kernel::isysGroupForFirst / isysGroupForExit (player-obj fallback)
#include "../../manager/character/character_class_struct.h"

extern "C" {

// Exact port of GAMEUTIL_is_swimming_now (RETAIL GAMECORE 0x401093D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108A50 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_is_swimming_now is hookable
inline std::int64_t GAMEUTIL_is_swimming_now(std::uint64_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_is_swimming_now, obj);
    namespace X = ::kernel::xff_import;
    if (::GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(obj)) != 1)  // 0x40108a5c
        return 0;
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::uint32_t mode = cc->controlMode;  // 0x40108a7c
    if (mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_MOVE")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_DASH")))
        return 1;
    return 0;
}

// Exact port of GAMEUTIL_is_floating_now (RETAIL GAMECORE 0x40109440)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108AC0 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_is_floating_now is hookable
inline std::int64_t GAMEUTIL_is_floating_now(std::uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_is_floating_now, obj);
    namespace X = ::kernel::xff_import;
    if (::manager::GAMEUTIL_check_parent_flag(static_cast<std::int32_t>(obj)) != 0)  // 0x40108acc
        return 0;
    if (::GAMEUTIL_is_player_obj(obj) != 1)  // 0x40108adc
        return 1;
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::uint32_t mode = cc->controlMode;  // 0x40108afc
    if (mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_MOVE")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_DASH")))
        return 0;
    return 1;
}

}  // extern "C"

namespace gamecore {

// Exact port of nico_playerIsSwimmingNow (RETAIL GAMECORE 0x401795A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170A90 -- character class offsets
// UPGRADED: mods -- nico_playerIsSwimmingNow is hookable
inline std::int64_t nico_playerIsSwimmingNow(std::uint32_t obj) {
    AOM_MOD_HOOK(nico_playerIsSwimmingNow, obj);
    namespace X = ::kernel::xff_import;
    if (::GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(obj)) != 1)  // 0x40170a9c
        return 0;
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::uint32_t mode = cc->controlMode;  // 0x40170abc
    if (mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_MOVE")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_SWIM_DASH")))
        return 1;
    return 0;
}

}  // namespace gamecore
