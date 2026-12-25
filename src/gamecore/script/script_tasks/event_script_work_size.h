#pragma once
#include "script_tasks_undef_symbol_decl.h"
#include "../../../manager/input/pad_manager_data.h"
#include "../../../manager/geometry/layout_class_struct.h"

// nico_kimurateststart's `jal` @0x4010A610 relocs R_MIPS_26 name='GetLayoutClass' (sect=0 import,
// preview MANAGER 0x4026F1A0).  GLOBAL scope, so this is ::manager:: and not gamecore::manager::.
namespace manager {
inline int GetScriptObjWorkSize(void* obj);  // 0x40280158
}

namespace gamecore {

// moved: tutorialGripSpriteTask -> see TU restructure pass

// Exact port of getEventScriptObjWorkSize (PREVIEW GAMECORE 0x40208690).
// UPGRADED: mods -- getEventScriptObjWorkSize is hookable
inline int getEventScriptObjWorkSize(uint32_t* scriptDefPtr) {
    AOM_MOD_HOOK(getEventScriptObjWorkSize, scriptDefPtr);
    // sect 5 base 0x40208DF0 + addend 0x1D88 = 0x4020AB78; field at +0x10.
    eventScriptObjDefMain() = *scriptDefPtr;  // 402086ac
    return ::manager::GetScriptObjWorkSize(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::eventScriptObjDef));  // 402086a8
}

// Exact port of nico_kimurateststart (PREVIEW GAMECORE 0x4010A5F8)
// UPGRADED: mods -- nico_kimurateststart is hookable
inline void nico_kimurateststart() {
    AOM_MOD_HOOK(nico_kimurateststart);
    ::manager::LayoutClass* const work = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(::kernel::isysGetThisSubThread())))));                        // 4010a608/10
    ::gamecore::scrRun();                                                                       // 4010a618
    const std::uint32_t* const padFlagWord = &::manager::padManagerData()[1].state.held;    // 4010a620/24
    std::uint32_t rotBits = 0x3B64A5D6u;                                                        // 4010a644/48
    float rot;
    std::memcpy(&rot, &rotBits, sizeof rot);
    for (;;) {
        if ((*padFlagWord & ::kernel::kIosPadR2) != 0) {  // 4010a628/30
            ::manager::LayoutClass* const workAddr = work;
            ::kernel::iosSetCurrentMatrix(  // 4010a63c
                *workAddr->nodeMatrices2.get());
            ::kernel::iosRotCurrentMatrixZ(rot);  // 4010a650
            ::kernel::iosGetCurrentMatrix(        // 4010a658
                *workAddr->nodeMatrices2.get());
        }
        ::gamecore::scrRun();  // 4010a660
    }
}

}  // namespace gamecore
