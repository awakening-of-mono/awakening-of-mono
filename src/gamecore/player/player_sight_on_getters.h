#pragma once

#include <cstdint>
#include <cstring>

#include "player_start.h"  // kernel::xff_import rd32 / resolveImport
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"

// ::manager:: faithful bodies these reproductions reference (all already in the TU
// via the manager game_util.h aggregate include far above link/bridges/prelude_includes.h).
namespace manager {
float GAMEUTIL_increase_pitch_limit_clip(float pitch, float delta, float maxUp, float maxDown, int* outChanged,
                                         bool clampToLimit);  // 0x40205480
float GAMEUTIL_increase_yaw_limit_extend(                     // 0x40201b90 base-angle wrap
    float currentYaw, float increment, float boundA, float boundB, uint32_t* outMoved, int32_t clipToA, int32_t clipToB,
    int32_t allowCross);
inline float GAMEUTIL_increase_yaw_limit_clip_extend(int p1, uint32_t p2, uint32_t p3, int p4, float baseYaw,
                                                     float offsetYaw, float maxYaw, float minYaw);  // 0x402051C8
inline void boot_camera_lws_animation_by_script(int32_t resObj);                                    // 0x402DAEA8
}  // namespace manager

namespace gamecore {
// Body: horse/gameutil_get_riding_horse_object.h (0x40108F38).
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);
}  // namespace gamecore

extern "C" {

// Exact port of GAMEUTIL_is_player_obj (RETAIL GAMECORE 0x401095A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108C28 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_is_player_obj is hookable
inline std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_is_player_obj, obj);
    std::int32_t type = -1000000;  // 0xfff0bdc0 sentinel
    if (obj != 0) {
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (cc != 0)
            type = cc->characterType;
    }
    return (type == 2) ? 1 : 0;
}

// Exact port of GAMEUTIL_is_player_obj_standing_on_horse (RETAIL GAMECORE 0x401095F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108C60 -- class offsets; a zero object skips GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_is_player_obj_standing_on_horse is hookable
inline std::int32_t GAMEUTIL_is_player_obj_standing_on_horse(std::uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_is_player_obj_standing_on_horse, obj);
    namespace X = ::kernel::xff_import;
    std::int32_t type = -1000000;
    if (obj != 0) {
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (cc != 0)
            type = cc->characterType;
    }
    if (type != 2)
        return 0;

    ::manager::CharacterClass* cc2 =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::uint32_t mode = cc2->controlMode;
    if (mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDING_STAND")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDING_STAND_END")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDINGSTAND_WEAPON")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDING_STD_BOW")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDING_STD_BOW_NO_SYNC")) ||
        mode == X::rd32(X::resolveImport("ControlMode_PLAYER_RIDING_STD_BOW_CANCEL")))
        return 1;
    return 0;
}

}  // extern "C"

namespace gamecore {

// Exact port of GAMEUTIL_get_horse_move_status (RETAIL GAMECORE 0x401099F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109020 -- class offsets; a zero horse skips GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_get_horse_move_status is hookable
inline std::int64_t GAMEUTIL_get_horse_move_status(std::uint8_t* outStruct, std::uint32_t horse) {
    AOM_MOD_HOOK(GAMEUTIL_get_horse_move_status, outStruct, horse);
    namespace X = ::kernel::xff_import;
    std::int32_t status = 0;  // s1
    bool found = false;       // s2

    std::int32_t type = -1000000;
    if (horse != 0) {
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse)));
        if (cc != 0)
            type = cc->characterType;
    }
    if (type == 3) {
        ::manager::CharacterClass* cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse)));
        const std::uint32_t mode = cc2->controlMode;  // lw +0x740
        if (mode == X::rd32(X::resolveImport("ControlMode_HORSE_WALK")) ||
            mode == X::rd32(X::resolveImport("ControlMode_HORSE_TURN_WALK"))) {
            status = 2;
            found = true;
        } else if (mode == X::rd32(X::resolveImport("ControlMode_HORSE_RUN_N")) ||
                   mode == X::rd32(X::resolveImport("ControlMode_HORSE_TURN_RUN_N"))) {
            status = 3;
            found = true;
        } else if (mode == X::rd32(X::resolveImport("ControlMode_HORSE_RUN")) ||
                   mode == X::rd32(X::resolveImport("ControlMode_HORSE_TURN_RUN"))) {
            status = 4;
            found = true;
        } else {
            status = 1;
        }
    }
    if (outStruct != nullptr)
        *reinterpret_cast<std::int32_t*>(outStruct) = status;
    return found;
}

void* GetSCRCharaAIWorkPtr(void* obj);

// Exact port of nico_playerGetSightOn (RETAIL GAMECORE 0x40179408)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401708F0 -- character work offsets
// UPGRADED: mods -- nico_playerGetSightOn is hookable
inline void* nico_playerGetSightOn(std::uint32_t obj) {
    AOM_MOD_HOOK(nico_playerGetSightOn, obj);
    if (::GAMEUTIL_is_player_obj(obj) != 1) {
        return nullptr;
    }
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    return reinterpret_cast<void*>(&aiWork->sightOn190);
}

// Exact port of SCRPlayerRotateStop (PREVIEW GAMECORE 0x401717F0).
// UPGRADED: mods -- SCRPlayerRotateStop is hookable
inline void SCRPlayerRotateStop(std::uint32_t obj) {
    AOM_MOD_HOOK(SCRPlayerRotateStop, obj);
    uint8_t* const lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 401717f8
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
    if (lc == 0)
        return;                                             // low-memory guard, see above
    const std::uint32_t rotCtrl = lcObj->geoDynamics.addr;  // 40171800
    if (rotCtrl == 0)
        return;                                               // low-memory guard
    float* const speed = lcObj->geoDynamics->groundRotSpeed;  // 4017180c
    *speed = *speed * 0.5f;                                   // 40171814 mul.s / 40171818 swc1
}

// Exact port of SCRPlayerReset (PREVIEW GAMECORE 0x40171930).
// UNRECOVERABLE: the ARITY.  An empty function reads no register, so its own code cannot say
// whether it declared a parameter, and it has no call
// sites (it is a NICO-script entry reached through the VM's table, not by `jal`).  CHOICE: one
// script-object parameter.  Tie-breaker -- every neighbouring SCRPlayer*/SCR* entry in this
// address block takes it in a0 and forwards it: SCRPlayerRotateStop 0x401717F0 (`nop` delay slot
// into GetLayoutClass), SCRPlayerPickUp 0x40171828 and SCRPlayerCallHorseEnd 0x401718F0 (both `nop`
// into GetSCRCharaAIWorkPtr), and SCRWeaponReload 0x40171938 / SCRFoodTakeBegin 0x40171958, which
// set only a1 and tail-jump with a0 untouched.
inline void SCRPlayerReset([[maybe_unused]] std::uint32_t obj) {
    // 0x40171930: `jr ra` / `nop` -- the binary's body is empty.
}

// Exact port of SCRPlayerBeginAccumulateAttack (RETAIL GAMECORE 0x4017AA18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401719D8 -- character work offsets
// UPGRADED: mods -- SCRPlayerBeginAccumulateAttack is hookable
// The tail-call argument is the word at the sect-0 import SCameraLwsAnimationParam_PLAYER_ACCUMULATE_ATTACK_CAM_VIB.
inline void SCRPlayerBeginAccumulateAttack(std::uint32_t obj) {
    AOM_MOD_HOOK(SCRPlayerBeginAccumulateAttack, obj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    aiWork->accumulateAttack = 1;
    ::manager::boot_camera_lws_animation_by_script(static_cast<std::int32_t>(::gamecore::player_start_re::rd32(
        ::gamecore::player_start_re::resolveImport("SCameraLwsAnimationParam_PLAYER_ACCUMULATE_ATTACK_CAM_VIB"))));
}

// Exact port of player_weapon_collision_busy_off (PREVIEW GAMECORE 0x40172BF0), unnamed FUN_40172bf0
// Name invented: not in the binary
// UPGRADED: mods -- player_weapon_collision_busy_off is hookable
// Unnamed in every table; a motion-shift callback (SCRPlayerSendDamageEnd installs 0x40172BF0).
// a0 is forwarded to GetSCRCharaAIWorkPtr (nop delay slot at 0x40172BFC).
inline void player_weapon_collision_busy_off(std::uint32_t obj) {
    AOM_MOD_HOOK(player_weapon_collision_busy_off, obj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    aiWork->weaponCollisionBusy = 0;
}

extern "C" std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);  // GAMECORE 0x40164C70
// Exact port of nico_playerIsActingSightOn (RETAIL GAMECORE 0x40179450)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170938 -- character work offsets
// UPGRADED: mods -- nico_playerIsActingSightOn is hookable
inline std::int64_t nico_playerIsActingSightOn(std::uint32_t obj) {
    AOM_MOD_HOOK(nico_playerIsActingSightOn, obj);
    if (::GAMEUTIL_is_player_obj(obj) != 1) {
        return 0;
    }
    void* aiWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj));
    const std::uint32_t sightWork = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(aiWork)) +
                                    static_cast<int>(offsetof(::gamecore::PlayerWork, sightOn190));
    return is_doing_nico_sight_on(sightWork);
}

}  // namespace gamecore
