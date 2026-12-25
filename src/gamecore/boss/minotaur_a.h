#pragma once

#include <cstdint>
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"

namespace gamecore {

// Exact port of nico_BossMinotaurAStart (RETAIL GAMECORE 0x401690F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401611E0 -- character work size and tail; container tail offsets
// UPGRADED: mods -- nico_BossMinotaurAStart is hookable
inline void nico_BossMinotaurAStart() {
    AOM_MOD_HOOK(nico_BossMinotaurAStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::MinotaurAWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::MinotaurAWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::MinotaurAWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    // a1 is the PS2 code word of SCRReleaseBossWork; the host setter stores it in a 32-bit cell.
    SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(scriptContext, scriptData);

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskMinotaurABossScriptLoop))),  // 401691b8
                                characterWork);
}

}  // namespace gamecore
