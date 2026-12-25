#pragma once

#include "demo_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {
inline void bgmPlay(float vol, char* bgmWork);  // audio/bgm_play.h
// Exact port of activedemoflowDemoEnd (PREVIEW GAMECORE 0x4010E130):
// UPGRADED: mods -- activedemoflowDemoEnd is hookable
inline void activedemoflowDemoEnd() {
    AOM_MOD_HOOK(activedemoflowDemoEnd);
    g_activeDemoFlags |= 2;  // Set end flag (bit 1)
}

// Exact port of activeDemoStandby (RETAIL GAMECORE 0x4010EB58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E270 -- activedemoInfo is 0x10 bytes: id at +8, handle at +0xC (preview +4/+8); the cancel-bit clear is gone
// UPGRADED: mods -- activeDemoStandby is hookable
inline void activeDemoStandby(uint32_t demoId) {
    AOM_MOD_HOOK(activeDemoStandby, demoId);
    if (g_activeDemoHandle == 0) {  // 4010eb68 / 70
        g_activeDemoId = demoId;    // 4010eba4 (the jal's delay slot)
        // Create demo task: func at 0x4010e3a0, param1=0, rootPtn, flags=0x1000, ..., priority=1
        g_activeDemoHandle = createScriptObj(
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::stageCoreLoadUnloadLoop),  // demo script function
            0,
            ::kernel::rootPtn,    // &rootPtn (4010e294/9c HI16/LO16 name='rootPtn')
            0x1000, 0, 1, 0, 0);  // 4010eba0
    }
}

// Exact port of activeDemoCancel (RETAIL GAMECORE 0x4010EBC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E2E8 -- activedemoInfo is 0x10 bytes: id at +8, handle at +0xC (preview +4/+8)
// UPGRADED: mods -- activeDemoCancel is hookable
inline void activeDemoCancel(int demoId) {
    AOM_MOD_HOOK(activeDemoCancel, demoId);
    if (g_activeDemoHandle != 0 && g_activeDemoId == static_cast<uint32_t>(demoId)) {
        g_activeDemoFlags |= 4;  // Set cancel flag (bit 2)
    }
}

// Exact port of activeDemoStart (RETAIL GAMECORE 0x4010EBF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E320 -- activedemoInfo is 0x10 bytes: id at +8, handle at +0xC (preview +4/+8); plays the demo BGM first, no cancel-bit clear
// UPGRADED: mods -- activeDemoStart is hookable
inline void activeDemoStart(uint32_t demoId) {
    AOM_MOD_HOOK(activeDemoStart, demoId);
    // 4010ebfc/ec10: the work stageCoreLoadUnloadLoop parks in .bss 0x40233FB0; f12 = 100.0 (4010ec08).
    bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(activeDemoBgm())));  // 4010ec1c
    if (g_activeDemoHandle == 0) {             // 4010ec34 lw v0,12(s0) / 4010ec54 bne
        g_activeDemoId = demoId;               // 4010ec60 sw s1,8(s0)  (the jal's delay slot)
        g_activeDemoHandle = createScriptObj(  // 4010ec5c jal createScriptObj
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::
                    stageCoreLoadUnloadLoop),  // a0  the demo script entry (LO16 sect=1 truetarget, and the very
                                               //     function whose prologue closes this one's extent)
            0,                                 // a1  4010ec40 daddu a1,zero,zero
            ::kernel::rootPtn,                 // a2  &rootPtn (4010ec30/3c, import by name)
            0x1000,                            // a3  4010ec44 addiu a3,zero,4096
            0,                                 // t0  4010ec48
            1,                                 // t1  4010ec4c addiu t1,zero,1
            0,                                 // t2  4010ec50
            0);                                // t3  4010ec58
    }
    // 4010ec68/70 read the WORD AT ScrIntrDef_START_ACTIVE_DEMO, not its address; 4010ec7c is a
    // TAIL `j`, which is why this is the last statement and nothing follows it.
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_START_ACTIVE_DEMO")));  // 4010ec7c
}
}  // namespace gamecore
