#pragma once

#include "../player_common_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../script/character_work_struct.h"
#include "../../../manager/character/script_class_struct.h"

namespace gamecore {
// Exact port of SCRPlayerGetWeapon (RETAIL GAMECORE 0x401792B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401707B0 -- the previous weapon (not -1) goes to clearLWSAndSetupWeapon; container tail offsets
// UPGRADED: mods -- SCRPlayerGetWeapon is hookable
inline void SCRPlayerGetWeapon(std::int32_t weaponId) {
    AOM_MOD_HOOK(SCRPlayerGetWeapon, weaponId);
    // gcGlobalVar+0x2B0, the player group handle.
    std::int32_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    if (playerObj == 0) {
        return;
    }

    // Wait for AIWork to be initialized
    ::manager::ScriptCharacterClass* objData;
    while (true) {
        objData =
            ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
        if (static_cast<int>(objData->aiWork.addr) != 0) {
            break;
        }
        ::gamecore::scrRun();
    }

    // Set weapon
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj))))));
    const int oldWeapon = aiWork->weaponType;  // read in setIsWeapon's delay slot
    int weaponResult = static_cast<int>(setIsWeapon(weaponId, 1));
    aiWork->weaponSet = weaponResult;
    aiWork->weaponType = weaponResult;
    clearLWSAndSetupWeapon(static_cast<std::int32_t>(playerObj), oldWeapon);
}

// Exact port of SCRPlayerPickUp (RETAIL GAMECORE 0x4017A830)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171828 -- the weapon word is left to SCRPlayerGetWeapon and a held torch object is deleted; character work offsets
// UPGRADED: mods -- SCRPlayerPickUp is hookable
inline void SCRPlayerPickUp(void* scriptObj) {
    AOM_MOD_HOOK(SCRPlayerPickUp, scriptObj);
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    if (static_cast<std::int32_t>(aiWork->pickUpObj.addr) == 0) {
        return;
    }
    _omakeGetFlagSet(0x10);
    _omakeSelectFlagSet(0x10);
    SCRPlayerGetWeapon(9);
    // The pick-up object is re-loaded after SCRPlayerGetWeapon returns, not cached from the gate.
    ::manager::SetLayoutObjAccessSwitch(static_cast<std::int32_t>(aiWork->pickUpObj.addr), static_cast<char>(0));
    aiWork->pickUpObj.addr = 0;
    const std::int32_t torchObj = static_cast<std::int32_t>(aiWork->torchObj.addr);
    if (torchObj != 0) {
        ::kernel::isysRequestDeleteObj(torchObj);
        aiWork->torchObj.addr = 0;
    }
}

}  // namespace gamecore
