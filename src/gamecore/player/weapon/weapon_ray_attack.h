#pragma once
#include "weapon_combat_decls.h"
#include <cstdint>
#include "../player_start.h"  // player_start_re::importedRecordField -- the *( *(export) + off )
#include "../../../manager/character/character_class_struct.h"
#include "../../script/character_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include "../weapon_list_struct.h"
// double-deref every sect-0 record import in this file performs.

extern "C" inline float GetWeaponRange();  // GAMECORE 0x401B4A18

namespace manager {
std::int32_t ExecEff(std::uint64_t animeNode, std::int64_t obj, std::uint32_t parentObj, std::uint32_t linkGroup,
                     std::uint64_t geoPtr);
}

namespace gamecore {

// gamecore::DldSysUndefSymbol -- the DldSysUndefSymbol sentinel VALUE (host storage link_globals.cpp)
// -- is already declared by the player_start.h include above, with exactly
// this type.  Not re-declared here: one declaration, no second place to drift.

namespace player_start_re {
void configureSightControlParams(std::uint32_t obj, std::uint32_t aiwork);
}
void manageWeaponLWSMode3(uint32_t targetObj);
inline void setupWeaponLWSMode3Simple(std::int32_t param1);

// Exact port of beginWeaponSightMode (RETAIL GAMECORE 0x4017BCB8), unnamed FUN_4017bcb8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172B08 -- character work offsets (SCRArrowStart forms the retail address)
// UPGRADED: mods -- beginWeaponSightMode is hookable
inline void beginWeaponSightMode(std::int32_t param1) {
    AOM_MOD_HOOK(beginWeaponSightMode, param1);
    uint64_t aiWorkPtr = reinterpret_cast<uint64_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))));

    player_start_re::configureSightControlParams(static_cast<uint32_t>(param1), static_cast<uint32_t>(aiWorkPtr));

    float range = ::GetWeaponRange();
    begin_nico_sight_on(
        range, static_cast<uint32_t>(aiWorkPtr) + static_cast<int>(offsetof(::gamecore::PlayerWork, sightOn190)),
        static_cast<uint32_t>(param1),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->arrowColiGroup)));

    manageWeaponLWSMode3(static_cast<uint32_t>(param1));
}

// Exact port of updateCharaMotionPos (RETAIL GAMECORE 0x4017BD18), unnamed FUN_4017bd18
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172B68 -- character work offsets (SCRHarpoonStart forms the retail address)
// UPGRADED: mods -- updateCharaMotionPos is hookable
inline void updateCharaMotionPos(std::int32_t param1) {
    AOM_MOD_HOOK(updateCharaMotionPos, param1);
    uint64_t aiWorkPtr = reinterpret_cast<uint64_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))));

    player_start_re::configureSightControlParams(static_cast<uint32_t>(param1), static_cast<uint32_t>(aiWorkPtr));

    float range = ::GetWeaponRange();

    // a2 = gcGlobalVar+0x260, f12 = range.
    begin_nico_sight_on(
        range, static_cast<uint32_t>(aiWorkPtr) + static_cast<int>(offsetof(::gamecore::PlayerWork, sightOn190)),
        static_cast<uint32_t>(param1),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->arrowColiGroup)));

    // The tail jump is the single word that distinguishes this function from beginWeaponSightMode.
    setupWeaponLWSMode3Simple(static_cast<std::int32_t>(param1));
}

// Exact port of testWeaponBoneCollision (RETAIL GAMECORE 0x40178190)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172C10 -- the two-bone ray takes weaponRayJudgeFunc as its record judge
// UPGRADED: mods -- testWeaponBoneCollision is hookable
inline void testWeaponBoneCollision(std::int32_t param1) {
    AOM_MOD_HOOK(testWeaponBoneCollision, param1);
    int aiWork = static_cast<int>(reinterpret_cast<std::intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1)))));
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));
    int rayPtr = aiWork + offsetof(::gamecore::PlayerWork, weaponGeometryPointer);

    uint32_t boneA =
        player_start_re::importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode));
    uint32_t boneB = player_start_re::importedRecordField("SkelFocusDef_PLAYER_SWORDTOP",
                                                          offsetof(::manager::SkelFocusDef, focusNode));

    _SCRGetCollisionTwoBoneRay(
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(rayPtr))),
        boneA, boneB, static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), param1,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponRayJudgeFunc))),
        nullptr);  // a3 = gcGlobalVar+0x230

    uint64_t rayFlags = ::manager::GetGeometryPointerCharColAttr(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(rayPtr)));
    if ((rayFlags & 8) == 0) {
        resetAttackPower();
    }

    aiWorkObj->weaponCollisionBusy = 1;

    uint64_t rayData = ::manager::GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(rayPtr)));
    int weaponId = getSelectWeapon();
    ::manager::SendCharaAttackMsg(
        static_cast<float>(weaponId), static_cast<int32_t>(param1), static_cast<int32_t>(rayData),
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(rayPtr))),
        ::manager::kDamageWeaponSword);

    aiWorkObj->weaponCollisionBusy = 0;
}

// Exact port of testWeaponBoneCollisionMode5 (RETAIL GAMECORE 0x40178258)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172CD0 -- the two-bone ray takes weaponRayJudgeFunc as its record judge
// UPGRADED: mods -- testWeaponBoneCollisionMode5 is hookable
inline void testWeaponBoneCollisionMode5(std::int32_t param1) {
    AOM_MOD_HOOK(testWeaponBoneCollisionMode5, param1);
    int aiWork = static_cast<int>(reinterpret_cast<std::intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1)))));
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));
    int rayPtr = aiWork + offsetof(::gamecore::PlayerWork, weaponGeometryPointer);

    uint32_t boneA =
        player_start_re::importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode));
    uint32_t boneB = player_start_re::importedRecordField("SkelFocusDef_PLAYER_SWORDTOP",
                                                          offsetof(::manager::SkelFocusDef, focusNode));

    _SCRGetCollisionTwoBoneRay(
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(rayPtr))),
        boneA, boneB, static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), param1,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponRayJudgeFunc))),
        nullptr);  // a3 = gcGlobalVar+0x230

    uint64_t rayFlags = ::manager::GetGeometryPointerCharColAttr(
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(rayPtr)));
    if ((rayFlags & 8) == 0) {
        resetAttackPower();
    }

    aiWorkObj->weaponCollisionBusy = 1;

    uint64_t rayData = ::manager::GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(rayPtr)));
    int weaponId = getSelectWeapon();
    ::manager::SendCharaAttackMsg(
        static_cast<float>(weaponId), static_cast<int32_t>(param1), static_cast<int32_t>(rayData),
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(rayPtr))),
        ::manager::kDamageWeaponDive);

    aiWorkObj->weaponCollisionBusy = 0;
}

// Exact port of setupWeaponPlayerIfNeeded (PREVIEW GAMECORE 0x40172F20)
// Name invented: not in the binary
// UPGRADED: mods -- setupWeaponPlayerIfNeeded is hookable
//   Sets up weapon player at AIWork+0x78 if not already set. Uses weapon ID from +0x70.
inline void setupWeaponPlayerIfNeeded(std::int32_t param1) {
    AOM_MOD_HOOK(setupWeaponPlayerIfNeeded, param1);
    ::gamecore::PlayerWork* aiWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(reinterpret_cast<std::intptr_t>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))))));

    if (static_cast<int>(aiWork->weaponObj.addr) == 0) {
        uint32_t weaponHandle = static_cast<uint32_t>(::gamecore::weaponfx_re::SCRSetupWeaponPlayer(
            static_cast<std::int32_t>(static_cast<uint32_t>(param1)), static_cast<uint32_t>(aiWork->weaponType)));
        aiWork->weaponObj.addr = weaponHandle;
    }
}

// Exact port of clearWeaponAndResolveRefs (RETAIL GAMECORE 0x4017C090)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172F68 -- character class offsets
// UPGRADED: mods -- clearWeaponAndResolveRefs is hookable
//   Similar to clearLWSForPickupWeapon, but without weapon ID check. If AIWork+0x78 is set, clears it
//   and resolves two packed object references to entity +0x1044 and +0x1048.
inline void clearWeaponAndResolveRefs(std::int32_t param1) {
    AOM_MOD_HOOK(clearWeaponAndResolveRefs, param1);
    ::gamecore::PlayerWork* aiWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(reinterpret_cast<std::intptr_t>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))))));

    if (static_cast<int>(aiWork->weaponObj.addr) == 0) {
        return;
    }

    if (static_cast<int>(aiWork->weaponObj.addr) != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<int32_t>(aiWork->weaponObj.addr));
        aiWork->weaponObj.addr = 0;
    }

    const uint32_t weaponListExport = player_start_re::resolveImport("WeaponList_HAND");
    WeaponList* const weaponList = ::kernel::ps2mem::ps2ptr<WeaponList>(
        weaponListExport ? static_cast<std::uint32_t>(player_start_re::rd32(weaponListExport)) : 0u);

    const int NULL_MARKER = DldSysUndefSymbol;
    ::manager::CharacterClass* entityData =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param1)))));

    uint32_t* ref1Ptr = &weaponList->scriptSwitch0Ref.word;
    uint32_t packed1 = *ref1Ptr;
    uint32_t offset1 = packed1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int resolved1 = 0;

    if (offset1 != 0) {
        int base1 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(ref1Ptr) - offset1);
        if (base1 != 0 && base1 != NULL_MARKER) {
            resolved1 =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base1))->dataAdrs) +
                ((packed1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base1))
                                         ->type->recordSize);
        }
    }
    entityData->scriptSwitches[0] = resolved1;

    entityData = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param1)))));
    uint32_t* ref2Ptr = &weaponList->scriptSwitch1Ref.word;
    uint32_t packed2 = *ref2Ptr;
    uint32_t offset2 = packed2 & ::kernel::ps2mem::kBackRefOffsetMask;
    int resolved2 = 0;

    if (offset2 != 0) {
        int base2 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(ref2Ptr) - offset2);
        if (base2 != 0 && base2 != NULL_MARKER) {
            resolved2 =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base2))->dataAdrs) +
                ((packed2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base2))
                                         ->type->recordSize);
        }
    }
    entityData->scriptSwitches[1] = resolved2;
}
inline void setBossAbsoluteDeath(int32_t bossId);  // boss/boss_weak_point_damage.h

// Exact port of playerSendDamageShift (RETAIL GAMECORE 0x4017BF00)
// Name invented: not in the binary
// UPGRADED: mods -- playerSendDamageShift is hookable
// The SCRPlayerSendDamage motion-shift callback: send the weapon hit through the weapon collision
// geometry pointer with the collision busy flag (+0xE0) held.
inline void playerSendDamageShift(std::int32_t param1) {
    AOM_MOD_HOOK(playerSendDamageShift, param1);
    const int aiWork = static_cast<int>(reinterpret_cast<std::intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1)))));
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));
    const int rayPtr = aiWork + offsetof(::gamecore::PlayerWork, weaponGeometryPointer);
    aiWorkObj->weaponCollisionBusy = 1;
    const uint64_t target = ::manager::GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(rayPtr)));
    const int weaponId = getSelectWeapon();
    ::manager::SendCharaAttackMsg(
        static_cast<float>(weaponId), static_cast<int32_t>(param1), static_cast<int32_t>(target),
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(rayPtr))),
        ::manager::kDamageWeaponSword);
    aiWorkObj->weaponCollisionBusy = 0;
}

// Exact port of playerSendDeathDamageLaterShift (RETAIL GAMECORE 0x4017BF70)
// Name invented: not in the binary
// UPGRADED: mods -- playerSendDeathDamageLaterShift is hookable
// The SCRPlayerSendDeathDamageLater motion-shift callback: the hit goes through the geometry pointer
// at +0xF0, whose object is marked for absolute death first.
inline void playerSendDeathDamageLaterShift(std::int32_t param1) {
    AOM_MOD_HOOK(playerSendDeathDamageLaterShift, param1);
    ::gamecore::PlayerWork* const aiWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(reinterpret_cast<std::intptr_t>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))))));
    ::manager::GeometryPointer* const deathGp = &aiWork->weaponRayGeometryPointer;
    ::manager::GeometryPointer* const rayGp = &aiWork->weaponGeometryPointer;
    ::manager::CopyGeometryPointer(rayGp, deathGp);
    setBossAbsoluteDeath(static_cast<int32_t>(::manager::GetGeometryPointerObject(deathGp)));
    aiWork->weaponCollisionBusy = 1;
    const uint64_t target = ::manager::GetGeometryPointerObject(rayGp);
    const int weaponId = getSelectWeapon();
    ::manager::SendCharaAttackMsg(static_cast<float>(weaponId), static_cast<int32_t>(param1),
                                  static_cast<int32_t>(target), rayGp, ::manager::kDamageWeaponSword);
    aiWork->weaponCollisionBusy = 0;
}

inline uint64_t nico_GetGeometryPointerAttr(void* geo);  // nico/nico_character_attr.h

// Exact port of swordDeathHitEffect (RETAIL GAMECORE 0x40178320)
// Name invented: not in the binary
// UPGRADED: mods -- swordDeathHitEffect is hookable
inline void swordDeathHitEffect(std::int32_t obj) {
    AOM_MOD_HOOK(swordDeathHitEffect, obj);
    namespace xi = ::kernel::xff_import;
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    ::manager::GeometryPointer* const rayGp = &aiWork->weaponGeometryPointer;
    ::manager::CopyGeometryPointer(rayGp, &aiWork->weaponRayGeometryPointer);
    aiWork->weaponRayHit = 1;
    aiWork->weaponHitAttr = nico_GetGeometryPointerAttr(rayGp);
    const int32_t weaponKind = aiWork->weaponType;
    const char* def = "ScriptRequestEffectDef_COM_TORCHHIT";
    if (weaponKind != ::gamecore::kWeaponTorch) {
        // The host resolves an import the XFF linker would have bound to the DldSysUndefSymbol sentinel to 0.
        const uint32_t poseidonHit = xi::resolveImport("SH_ScriptRequestEffectDefPOSEIDON_HIT");
        const bool noPoseidon = poseidonHit == 0u || poseidonHit == static_cast<uint32_t>(DldSysUndefSymbol);
        if (weaponKind == ::gamecore::kWeaponIcoSword)
            def = noPoseidon ? "ScriptRequestEffectDef_ICOSWORDHIT" : "ScriptRequestEffectDef_POSE_ICOSWORDHIT";
        else
            def = noPoseidon ? "ScriptRequestEffectDef_SWORDHIT" : "ScriptRequestEffectDef_POSE_SWORDHIT";
    }
    ::manager::ExecEff(xi::rd32(xi::resolveImport(def)), 0, static_cast<uint32_t>(obj), 0u,
                       static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(rayGp)));
}

// Exact port of swordDiveHitEffect (RETAIL GAMECORE 0x401788B0)
// Name invented: not in the binary
// UPGRADED: mods -- swordDiveHitEffect is hookable
inline void swordDiveHitEffect(std::int32_t obj) {
    AOM_MOD_HOOK(swordDiveHitEffect, obj);
    namespace xi = ::kernel::xff_import;
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const int32_t weaponKind = aiWork->weaponType;
    // The host resolves an import the XFF linker would have bound to the DldSysUndefSymbol sentinel to 0.
    const uint32_t poseidonHit = xi::resolveImport("SH_ScriptRequestEffectDefPOSEIDON_HIT");
    const bool noPoseidon = poseidonHit == 0u || poseidonHit == static_cast<uint32_t>(DldSysUndefSymbol);
    const char* def;
    if (weaponKind == ::gamecore::kWeaponIcoSword)
        def = noPoseidon ? "ScriptRequestEffectDef_ICOSWORDHIT_DIVE" : "ScriptRequestEffectDef_POSE_ICOSWORDHIT_DIVE";
    else
        def = noPoseidon ? "ScriptRequestEffectDef_SWORDHIT_DIVE" : "ScriptRequestEffectDef_POSE_SWORDHIT_DIVE";
    ::manager::ExecEff(xi::rd32(xi::resolveImport(def)), 0, static_cast<uint32_t>(obj), 0u,
                       static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(&aiWork->weaponGeometryPointer)));
}

}  // namespace gamecore
