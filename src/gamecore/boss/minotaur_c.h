#pragma once
#include "../../manager/collision/collision_db_header_struct.h"

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "boss_common.h"
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);

// Exact port of SCRMinoCSetAddFlag (RETAIL GAMECORE 0x4016A1E0)
// UPGRADED: mods -- SCRMinoCSetAddFlag is hookable
inline void SCRMinoCSetAddFlag(void* selfObj) {
    AOM_MOD_HOOK(SCRMinoCSetAddFlag, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj,
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::minoCSetAddFlag));  // 4016a1f4 tail call
}

// Exact port of nico_BossMinotaurCStart (RETAIL GAMECORE 0x40169628)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161490 -- character work 0x4210 with eight flags cleared (+0x41F8 set); the weapon test reads game flag 319 (was 120) and the fall-mode word is gone; jumps to the retail script loop
// UPGRADED: mods -- nico_BossMinotaurCStart is hookable
inline void nico_BossMinotaurCStart() {
    AOM_MOD_HOOK(nico_BossMinotaurCStart);
    uintptr_t scriptContext = static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    int bossWorkSize = SCRGetSizeOfBossWork(reinterpret_cast<void*>(scriptContext));
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::MinotaurCWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(scriptContext));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(scriptContext)));

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::MinotaurCWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, reinterpret_cast<void*>(scriptContext));
    ::gamecore::MinotaurCWork* const work = static_cast<::gamecore::MinotaurCWork*>(characterWork);
    work->hdr.charaDef.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(reinterpret_cast<void*>(scriptContext),
                                             ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                                 ::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
                                             bossWork);

    void* dataPtr = reinterpret_cast<void*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext))));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(reinterpret_cast<void*>(scriptContext), scriptData);

    work->atkCount = 0;
    work->addFlag = 0;
    work->targetWallChange = 1;
    work->wallCaseFlag = 0;
    work->playerInCorridorFlag = 0;
    work->wallCase = 0;
    work->weaponDropRequest = 0;
    work->atkWallEx = 0;

    if (_gameFlagChk(319) == 0) {
        const std::uint32_t sword =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_MINOTAUR_SWORD"));
        std::int64_t lws =
            _SCRSetupLWSWithTargetNodeParent(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                 "ScriptAnimationObjDef_MINO_C_WEAPON_DEFAULT")),
                                             static_cast<std::uint64_t>(scriptContext), sword);
        work->weaponDefaultLws = static_cast<std::int32_t>(lws);
        ::_SCRStartLWS(static_cast<std::uint32_t>(lws), -1, 2, 0);

        lws = _SCRSetupLWSWithTargetNodeParent(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_MINO_C_WEAPON_FALL")),
            static_cast<std::uint64_t>(scriptContext), sword);
        work->weaponFallLws = static_cast<std::int32_t>(lws);
        ::_SCRStartLWS(static_cast<std::uint32_t>(lws), -1, 1, 0);
    } else {
        work->weaponFallLws = 0;
        work->weaponDefaultLws = 0;
    }

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskMinotaurCBossScriptLoop))),
                                characterWork);
}

// Exact port of minoCRequestWeaponDrop (RETAIL GAMECORE 0x4016A2E8)
// Name invented: not in the binary
inline void minoCRequestWeaponDrop(void* obj) {
    ::gamecore::MinotaurCWork* const aiWork = static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(obj));
    if (_gameFlagChk(319) == 0) {
        aiWork->weaponDropRequest = 1;
    }
}

// Exact port of minoCSetAddFlag (RETAIL GAMECORE 0x4016A360)
// Name invented: not in the binary
inline void minoCSetAddFlag(void*) {
    const std::uint64_t boss =
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (boss != 0) {
        ::gamecore::MinotaurCWork* const aiWork = static_cast<::gamecore::MinotaurCWork*>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(boss))));
        aiWork->addFlag = 1;
    }
}

// Exact port of minoCResetAddFlag (RETAIL GAMECORE 0x4016A398)
// Name invented: not in the binary
inline void minoCResetAddFlag(void*) {
    const std::uint64_t boss =
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (boss != 0) {
        ::gamecore::MinotaurCWork* const aiWork = static_cast<::gamecore::MinotaurCWork*>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(boss))));
        aiWork->addFlag = 0;
    }
}

// Exact port of minoCSetWeaponCollision (RETAIL GAMECORE 0x4016A3D0)
// Name invented: not in the binary
inline void minoCSetWeaponCollision(void* obj) {
    const ::gamecore::MinotaurCWork* const aiWork =
        static_cast<const ::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(obj));
    const std::int32_t weapon = aiWork->weaponFallLws;
    if (weapon == 0) {
        return;
    }
    const std::int32_t child = ::manager::GetScriptAnimationObjChildObjWithName(weapon, "minotaur_C_weapon");
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(child)));
    const std::int32_t coll = static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layout->collisionData.addr)->header20.addr);
    ::manager::ChangeCollisionResourceAttribute(coll, 1, 1, 1, 1, 1, 0);
}

}  // namespace gamecore
