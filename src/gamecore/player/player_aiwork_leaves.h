#pragma once
#include "../../kernel/memory/ps2_memory.h"
#include "player_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../script/character_work_struct.h"

namespace gamecore {

// Exact port of player_IsSwiming (PREVIEW GAMECORE 0x40170E60):
// UPGRADED: mods -- player_IsSwiming is hookable
inline std::int64_t player_IsSwiming(std::uint64_t obj) {
    AOM_MOD_HOOK(player_IsSwiming, obj);
    return GAMEUTIL_is_swimming_now(obj);
}

// Exact port of player_getWeaponType (PREVIEW GAMECORE 0x40170F98):
// UPGRADED: mods -- player_getWeaponType is hookable
inline int32_t player_getWeaponType(void* scriptObj) {
    AOM_MOD_HOOK(player_getWeaponType, scriptObj);
    const ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<const ::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    return aiWork->weaponType;
}

// Exact port of isWeaponTargetMarker (PREVIEW GAMECORE 0x401713C0)
// UPGRADED: mods -- isWeaponTargetMarker is hookable
inline uint8_t isWeaponTargetMarker(void* scriptObj) {
    AOM_MOD_HOOK(isWeaponTargetMarker, scriptObj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(scriptObj)));
    return aiWork->weaponTargetMarker;
}

// Exact port of nico_playeGripDamage (PREVIEW GAMECORE 0x401720D8)
// UPGRADED: mods -- nico_playeGripDamage is hookable
inline void nico_playeGripDamage(int playerSlot) {
    AOM_MOD_HOOK(nico_playeGripDamage, playerSlot);
    ::manager::RequestCharacterMotionShiftFunc(
        reinterpret_cast<void*>(static_cast<uintptr_t>(playerSlot)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopCollisionCallback));
}

// Exact port of player_weapon_collision_busy_on (PREVIEW GAMECORE 0x40172bc8), unnamed FUN_40172bc8
// Name invented: not in the binary
// UPGRADED: mods -- player_weapon_collision_busy_on is hookable
inline void player_weapon_collision_busy_on(void* obj) {
    AOM_MOD_HOOK(player_weapon_collision_busy_on, obj);
    ::gamecore::PlayerWork* work =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(obj)));
    work->weaponCollisionBusy = 1;
}

// Exact port of nico_playerGetExpression (RETAIL GAMECORE 0x40179618)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170B00 -- character work offsets
// UPGRADED: mods -- nico_playerGetExpression is hookable
void* nico_playerGetExpression(void* obj) {
    AOM_MOD_HOOK(nico_playerGetExpression, obj);
    return reinterpret_cast<std::uint8_t*>(
        &reinterpret_cast<::gamecore::PlayerWork*>(static_cast<std::uint8_t*>(GetSCRCharaAIWorkPtr(obj)))
             ->expression5E0);
}

// Exact port of nico_playerGetExpressionChange (RETAIL GAMECORE 0x40179638)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170B20 -- character work offsets
// UPGRADED: mods -- nico_playerGetExpressionChange is hookable
void* nico_playerGetExpressionChange(void* obj) {
    AOM_MOD_HOOK(nico_playerGetExpressionChange, obj);
    return reinterpret_cast<std::uint8_t*>(
        &reinterpret_cast<::gamecore::PlayerWork*>(static_cast<std::uint8_t*>(GetSCRCharaAIWorkPtr(obj)))
             ->expressionChangeD10);
}

// Exact port of init_player_expression (PREVIEW GAMECORE 0x401754F8):
// UPGRADED: mods -- init_player_expression is hookable
inline void init_player_expression(uint32_t objRef) {
    AOM_MOD_HOOK(init_player_expression, objRef);
    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(objRef));
    void* expression = nico_playerGetExpression(obj);
    ::init_expression(reinterpret_cast<::gamecore::ExpressionWork*>(expression), objRef);

    static const char* const kNodes[19] = {
        "SkelFocusDef_PLAYER_HARA",        "SkelFocusDef_PLAYER_MUNE",          "SkelFocusDef_PLAYER_KUBI",
        "SkelFocusDef_PLAYER_HEAD",        "SkelFocusDef_PLAYER_LEFT_SHOULDER", "SkelFocusDef_PLAYER_JOWA_L",
        "SkelFocusDef_PLAYER_UDE_L",       "SkelFocusDef_PLAYER_HAND_A_L",      "SkelFocusDef_PLAYER_RIGHT_SHOULDER",
        "SkelFocusDef_PLAYER_JOWA_R",      "SkelFocusDef_PLAYER_UDE_R",         "SkelFocusDef_PLAYER_HAND_A_R",
        "SkelFocusDef_PLAYER_RIGHT_WAIST", "SkelFocusDef_PLAYER_MOMO_L",        "SkelFocusDef_PLAYER_MOMO_R",
        "SkelFocusDef_PLAYER_SUNE_L",      "SkelFocusDef_PLAYER_SUNE_R",        "SkelFocusDef_PLAYER_TOE_L",
        "SkelFocusDef_PLAYER_TOE_R",
    };
    for (const char* node : kNodes) {
        add_node_expression(expression, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(node)));
    }

    void* expressionChange = nico_playerGetExpressionChange(obj);
    constructor_expression_change(static_cast<uint32_t*>(expressionChange));
}

// Exact port of player_SetGripDamage (RETAIL GAMECORE 0x40179E00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171168 -- character work offsets
// UPGRADED: mods -- player_SetGripDamage is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so
// (float, uint32_t) and (uint32_t, float) compile to byte-identical PS2 code and the source
// order is undecidable from the binary.  CHOICE: keep (float damage, uint32_t obj) — the
// tie-breaker is that the call sites (player/player_grip_damage_conditions.h,
// script/scr_func/sound_cmds.h) and declarations (player/player_common_decls.h,
// script/scr_functions_decls.h) already spell it that way.
inline void player_SetGripDamage(float damage, uint32_t obj) {
    AOM_MOD_HOOK(player_SetGripDamage, damage, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));  // 40171174, a0 forwarded
    // Host low-memory guard: the binary stores unconditionally, and a null aiWork would write
    // [0,0x10000) on the host.
    if (aiWork == nullptr)
        return;
    aiWork->gripDamage = damage;
}
}  // namespace gamecore
