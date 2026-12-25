#pragma once

#include "../../manager/character/script_class_header_struct.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/script_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"

// Forward declarations
namespace gamecore {
extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);
}  // namespace gamecore

#include "../nico/nico_common.h"
#include "../script/character_work_retail_layout.h"
// === end transitional wrapper ===

// Exact port of nico_mammothArmRightTexEnd (PREVIEW GAMECORE 0x4015BC70):
// UPGRADED: mods -- nico_mammothArmRightTexEnd is hookable
inline void nico_mammothArmRightTexEnd() {
    AOM_MOD_HOOK(nico_mammothArmRightTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    // goalAlpha=0.0f, step=0xbd4ccccc (-0.05f), ownerThread=obj, animWork=the cell
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmRightTexAnim));
    // ArmRight ctx
}

// Exact port of nico_mammothArmRightTexStart (PREVIEW GAMECORE 0x4015BCA8):
// UPGRADED: mods -- nico_mammothArmRightTexStart is hookable
inline void nico_mammothArmRightTexStart() {
    AOM_MOD_HOOK(nico_mammothArmRightTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmRightTexAnim));
    // ArmRight ctx
}

// Exact port of nico_mammothArmLeftTexEnd (PREVIEW GAMECORE 0x4015BCE8):
// UPGRADED: mods -- nico_mammothArmLeftTexEnd is hookable
inline void nico_mammothArmLeftTexEnd() {
    AOM_MOD_HOOK(nico_mammothArmLeftTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmLeftTexAnim));
    // ArmLeft ctx
}

// Exact port of nico_mammothArmLeftTexStart (PREVIEW GAMECORE 0x4015BD20):
// UPGRADED: mods -- nico_mammothArmLeftTexStart is hookable
inline void nico_mammothArmLeftTexStart() {
    AOM_MOD_HOOK(nico_mammothArmLeftTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmLeftTexAnim));
    // ArmLeft ctx
}

// Exact port of nico_mammothLegRightTexEnd (PREVIEW GAMECORE 0x4015BD60):
// UPGRADED: mods -- nico_mammothLegRightTexEnd is hookable
inline void nico_mammothLegRightTexEnd() {
    AOM_MOD_HOOK(nico_mammothLegRightTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegRightTexAnim));
    // LegRight ctx
}

// Exact port of nico_mammothLegRightTexStart (PREVIEW GAMECORE 0x4015BD98):
// UPGRADED: mods -- nico_mammothLegRightTexStart is hookable
inline void nico_mammothLegRightTexStart() {
    AOM_MOD_HOOK(nico_mammothLegRightTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegRightTexAnim));
    // LegRight ctx
}

// Exact port of nico_mammothLegLeftTexEnd (PREVIEW GAMECORE 0x4015BDD8):
// UPGRADED: mods -- nico_mammothLegLeftTexEnd is hookable
inline void nico_mammothLegLeftTexEnd() {
    AOM_MOD_HOOK(nico_mammothLegLeftTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegLeftTexAnim));
    // LegLeft ctx
}

// Exact port of nico_mammothLegLeftTexStart (PREVIEW GAMECORE 0x4015BE10):
// UPGRADED: mods -- nico_mammothLegLeftTexStart is hookable
inline void nico_mammothLegLeftTexStart() {
    AOM_MOD_HOOK(nico_mammothLegLeftTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegLeftTexAnim));
    // LegLeft ctx
}

// Exact port of nico_mammothAllTexEnd (PREVIEW GAMECORE 0x4015BE50):
// UPGRADED: mods -- nico_mammothAllTexEnd is hookable
inline void nico_mammothAllTexEnd() {
    AOM_MOD_HOOK(nico_mammothAllTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    // Call 4 times for all texture layers (goalAlpha=0.0f, step=0xbd4ccccc=-0.05f)
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmRightTexAnim));
    // ArmRight ctx
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothArmLeftTexAnim));
    // ArmLeft ctx
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegRightTexAnim));
    // LegRight ctx
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::mammothLegLeftTexAnim));
    // LegLeft ctx
}

// Exact port of nico_mammosBossStart (RETAIL GAMECORE 0x40162C50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015BB28 -- character work size and tail; container tail offsets
// UPGRADED: mods -- nico_mammosBossStart is hookable
inline void nico_mammosBossStart() {
    AOM_MOD_HOOK(nico_mammosBossStart);
    uintptr_t scriptContext = static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    int bossWorkSize = ::gamecore::SCRGetSizeOfBossWork(reinterpret_cast<void*>(scriptContext));
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::MammothWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(scriptContext));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(scriptContext));

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext)));
    void* characterWork = ::gamecore::_SCRMallocAlign(bossMemory, sizeof(::gamecore::MammothWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = ::gamecore::SCRCharaInitBossWork(bossMemory, reinterpret_cast<void*>(scriptContext));
    static_cast<::gamecore::MammothWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        reinterpret_cast<void*>(scriptContext),
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork)),
        bossWork);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(scriptContext));

    void* dataPtr = reinterpret_cast<void*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptContext))));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    gamecore::initScriptDataSystem(reinterpret_cast<void*>(scriptContext), scriptData);

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskMammosBossScriptLoop))),
                                characterWork);
}
