#pragma once

#include "../player_common_decls.h"
#include "../../script/character_work_retail_layout.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../script/character_work_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include "../../script/scr_mode_status_struct.h"
#include "../../../manager/geometry/geometry_pointer_struct.h"

namespace manager {
inline void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
}

namespace gamecore {
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline bool aom_coopFriendlySword(std::uint32_t obj, bool armed);  // link/bridges/coop_friendly_fire.h

// Exact port of handleCollisionTwoBoneRayWeapon (RETAIL GAMECORE 0x40175018)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016D290 -- clears work +0x170 or +0x178 first, judges with weaponRayJudgeFunc, a 0x24<<50 attribute class also succeeds, copies the hit to work +0xF0 before FinishAttack
// UPGRADED: coop_friendly_fire -- a strike that meets the other player lands on that player and spends the arm (no hit record: no AttackSuccess)
// UPGRADED: mods -- handleCollisionTwoBoneRayWeapon is hookable
inline void handleCollisionTwoBoneRayWeapon(uint64_t playerObj, ::gamecore::PlayerWork* workObj) {
    AOM_MOD_HOOK(handleCollisionTwoBoneRayWeapon, playerObj, workObj);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::importedRecordField;
    void* const obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(playerObj)));
    ::manager::GeometryPointer* const rayP = &workObj->weaponGeometryPointer;  // s1

    if (static_cast<uint32_t>(workObj->weaponRayHit) != 0)
        reinterpret_cast<uint32_t&>(workObj->weaponRayHit) = 0;
    else
        workObj->weaponHitAttr = 0;

    if (aom_coopFriendlySword(static_cast<std::uint32_t>(playerObj),
                              static_cast<int32_t>(workObj->weaponCollisionBusy) == 1))
        workObj->weaponCollisionBusy = 0;

    const bool hit = _SCRGetCollisionTwoBoneRay(
        rayP,
        static_cast<int32_t>(
            importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode))),
        static_cast<int32_t>(
            importedRecordField("SkelFocusDef_PLAYER_SWORDTOP", offsetof(::manager::SkelFocusDef, focusNode))),
        static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
        static_cast<int32_t>(playerObj),
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponRayJudgeFunc))),
        nullptr);  // a3 = gcGlobalVar+0x230
    if (!hit)
        return;

    const uint64_t attr = ::manager::GetGeometryPointerCharColAttr(rayP);  // s2
    const uint64_t cls = attr & ::manager::kCollisionAttrMaterialMask;
    if ((attr & ::manager::kCollisionAttrDamage) == 0 && cls != ::manager::kCollisionMaterialSand &&
        cls != ::manager::kCollisionMaterialSwamp &&
        (attr & ::manager::kCollisionAttrDpMask) != ::manager::kCollisionDpSwordHitOnly) {
        if ((attr & (::manager::kCollisionAttrEtcMask | ::manager::kCollisionAttrDamage)) ==
            ::manager::kCollisionEtcPlayerAttackFail2)
            ::manager::CharaCtrlSetScriptCtrlStatus(
                obj, importedRecordField("ScriptCtrlDef_SCRPlayerAttackFail2",
                                         offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::manager::CharaCtrlSetScriptCtrlStatus(
            obj,
            importedRecordField("ScriptCtrlDef_SCRPlayerAttackFail", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    if (static_cast<int32_t>(workObj->weaponCollisionBusy) == 1) {
        const int32_t target = ::manager::GetGeometryPointerObject(rayP);
        const int weapon = getSelectWeapon();
        ::manager::SendCharaAttackMsg(static_cast<float>(weapon), static_cast<int32_t>(playerObj), target, rayP,
                                      ::manager::kDamageWeaponSword);
        workObj->weaponCollisionBusy = 0;
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(obj, importedRecordField("ScriptCtrlDef_SCRPlayerAttackSuccess",
                                                                     offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    const int32_t hitObj = ::manager::GetGeometryPointerObject(rayP);  // s0
    if (static_cast<uint32_t>(hitObj) !=
        static_cast<uint32_t>(SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)))))  // gcGlobalVar+0x2B8
        return;
    void* const hitObjP = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(hitObj)));
    void* const part = SCRGetBossPartsDamageFromColAttr(static_cast<uint32_t>(attr), hitObjP);
    void* const partDamage = SCRGetBackStageBossPartsDamageFromColAttr(static_cast<uint32_t>(attr), hitObjP);
    if (part == nullptr)
        return;
    const int32_t bossWork = static_cast<int32_t>(SCRGetBossWork(static_cast<const char*>(hitObjP)));
    if (IsBossDeathNextAttack(hitObj, bossWork, static_cast<int32_t>(reinterpret_cast<uintptr_t>(part)),
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(partDamage)), 0) == 0)
        return;
    ::manager::CopyGeometryPointer(&workObj->weaponRayGeometryPointer, rayP);
    ::manager::CharaCtrlSetScriptCtrlStatus(obj, importedRecordField("ScriptCtrlDef_SCRPlayerFinishAttack",
                                                                     offsetof(::gamecore::ScriptCtrlDef, statusBit)));
}

}  // namespace gamecore
