#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "boss_common.h"
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../stage/stage_layout_struct.h"

namespace gamecore {

// Forward declarations for functions used in nico_KnightBossStart

// Exact port of nico_KnightBossStart (RETAIL GAMECORE 0x40161040)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A428 -- game flags 266 / 267 (preview 0x6B / 0x6C); container and character work offsets
// UPGRADED: mods -- nico_KnightBossStart is hookable
inline void nico_KnightBossStart() {
    AOM_MOD_HOOK(nico_KnightBossStart);
    uintptr_t scriptContext = static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    int bossWorkSize = SCRGetSizeOfBossWork(reinterpret_cast<void*>(scriptContext));
    // 0x40003BF0 iosCreatePartition(a0=parent partition, a1=size).
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::KnightWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(scriptContext));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(scriptContext)));

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::KnightWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, reinterpret_cast<void*>(scriptContext));
    static_cast<::gamecore::KnightWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(reinterpret_cast<void*>(scriptContext),
                                             ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                                                 ::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
                                             bossWork);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(scriptContext));

    void* dataPtr = reinterpret_cast<void*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext))));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(reinterpret_cast<void*>(scriptContext), scriptData);

    ::gamecore::KnightWork* const charWork = static_cast<::gamecore::KnightWork*>(characterWork);
    charWork->keyFlags = 0;
    charWork->walkTimer = 0;
    charWork->shakeStopTimer = 0;

    if (_gameFlagChk(0x10a) != 0) {  // 40161108
        ::_SCRStartLWS(::kernel::xff_import::importedRecordField("GameObject_KNIGHT_ARM_PARTS",
                                                                 offsetof(::gamecore::GameObject, loadedObj)),
                       -1, 1, 0);
        ::_SCRStartLWS(::kernel::xff_import::importedRecordField("GameObject_KNIGHT_ARM_BREAK",
                                                                 offsetof(::gamecore::GameObject, loadedObj)),
                       -1, 1, 0);
    }

    if (_gameFlagChk(0x10b) != 0) {  // 40161154
        ::_SCRStartLWS(::kernel::xff_import::importedRecordField("GameObject_KNIGHT_NECK_PARTS",
                                                                 offsetof(::gamecore::GameObject, loadedObj)),
                       -1, 1, 0);
        ::_SCRStartLWS(::kernel::xff_import::importedRecordField("GameObject_KNIGHT_NECK_BREAK",
                                                                 offsetof(::gamecore::GameObject, loadedObj)),
                       -1, 1, 0);
    }

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskKnightBossScriptLoop))),
                                characterWork);
}

// Exact port of SCRFuncKnightSetStand (RETAIL GAMECORE 0x401618E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015ACA8 -- character work offsets
// UPGRADED: mods -- SCRFuncKnightSetStand is hookable
inline void SCRFuncKnightSetStand(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncKnightSetStand, aiWork);
    reinterpret_cast<::gamecore::KnightWork*>(aiWork)->keyFlags |= ::gamecore::kKnightKeyStand;
}

// Exact port of SCRFuncKnightSetWalk (RETAIL GAMECORE 0x40161908)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015ACD0 -- character work offsets
// UPGRADED: mods -- SCRFuncKnightSetWalk is hookable
inline void SCRFuncKnightSetWalk(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncKnightSetWalk, aiWork);
    uint32_t* flags = &reinterpret_cast<::gamecore::KnightWork*>(aiWork)->keyFlags;
    if ((*flags & ::gamecore::kKnightKeyShakeStop) == 0)
        *flags |= ::gamecore::kKnightKeyWalk;
}

// Exact port of SCRFuncKnightSetShakeStop (RETAIL GAMECORE 0x40161940)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015AD08 -- character work offsets
// UPGRADED: mods -- SCRFuncKnightSetShakeStop is hookable
inline void SCRFuncKnightSetShakeStop(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncKnightSetShakeStop, aiWork);
    uint32_t* flags = &reinterpret_cast<::gamecore::KnightWork*>(aiWork)->keyFlags;
    if ((*flags & ::gamecore::kKnightKeyShakeStop) == 0)
        *flags |= ::gamecore::kKnightKeyShakeStop;
}

}  // namespace gamecore
