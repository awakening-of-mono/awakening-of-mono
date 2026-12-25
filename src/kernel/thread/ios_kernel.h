#pragma once

#include "../kernel_decls.h"

namespace kernel {
// Exact port of InitDebPc (PREVIEW KERNEL 0x400007D0)
// UPGRADED: mods -- InitDebPc is hookable
// PREVIEW KERNEL 0x400007D0 area
inline void InitDebPc() {
    AOM_MOD_HOOK(InitDebPc);
    /* binary is `jr ra; nop` — faithful, see above */
}

// Exact port of InitDld (PREVIEW KERNEL 0x400095F8)
// UPGRADED: mods -- InitDld is hookable
inline void InitDld() {
    AOM_MOD_HOOK(InitDld);
    iosCdInit();                                                    // 4000960c
    InitStrHash(static_cast<int32_t>(cell::kernel::symbolHash),                  // 40009628 gSymbolHash
                static_cast<int32_t>(::kernel::rootPtn), 0x10000);  //   rootPtn, lui a2,0x0001
    isysInitGroup(static_cast<int32_t>(cell::kernel::executableModuleGroup));               // 40009634
    isysInitGroup(static_cast<int32_t>(cell::kernel::needResolveModuleGroup));               // 40009640
    isysInitGroup(static_cast<int32_t>(cell::kernel::symbolDefModuleGroup));               // 4000964c
    isysCreateExceptionThread();                                    // 40009678 (tail call)
}

// Exact port of InitIopDev (PREVIEW KERNEL 0x4001DAB0)
inline void InitIopDev() {
    iopDevSema() = iosCreateSema(1, 1);  // 4001dac0/dad0
}

// Exact port of initDldSys (PREVIEW KERNEL 0x4000AD20):
// UPGRADED: mods -- initDldSys is hookable
inline void initDldSys() {
    AOM_MOD_HOOK(initDldSys);
    std::int32_t counter = 7;          // 4000ad2c
    std::uint32_t cell = cell::kernel::dldSysTableLast;  // 4000ad20/28/30
    do {
        --counter;                                                                 // 4000ad38
        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell)) = -1;  // 4000ad3c (a0 = -1)
        cell -= 8u;                                                                // 4000ad50 (delay slot)
    } while (counter >= 0);  // 4000ad4c
}

// Exact port of iosGetIopTotalMemSize (PREVIEW KERNEL 0x4001DA40):
// UPGRADED: mods -- iosGetIopTotalMemSize is hookable
inline int32_t iosGetIopTotalMemSize() {
    AOM_MOD_HOOK(iosGetIopTotalMemSize);
    const int32_t cdBootMode = 2;                        // ELF 0x00102fe0: addiu v0,zero,2
    return (cdBootMode != 0) ? 0x00200000 : 0x00800000;  // 4001da58 movn v1,a0,v0
}

// Exact port of iosGetPrintfMode (PREVIEW KERNEL 0x40006208).
// UPGRADED: mods -- iosGetPrintfMode is hookable
inline int32_t* iosGetPrintfMode() {
    AOM_MOD_HOOK(iosGetPrintfMode);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::kernel::printfMode));  // 40006210
}

// Exact port of iosInit (PREVIEW KERNEL 0x40000968)
inline void iosInit() {
    iosInitThreadSystem();
    iosInitMessageSystem();
    iosCreateIdleThread();
    iosCreatePrintMgr();
    iosCreateIopMgr();       // 40000994 j   0x40000FB8  (tail call)
}

// Exact port of _iosAssert (PREVIEW KERNEL 0x40000000)
// UPGRADED: mods -- _iosAssert is hookable
inline void _iosAssert(const char* file, int line, const char* msg) {
    AOM_MOD_HOOK(_iosAssert, file, line, msg);
    iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strAssertFailed)),
                        file, line, msg);
}

// Exact port of iosResetKernel (PREVIEW KERNEL 0x40006CA0):
// UPGRADED: mods -- iosResetKernel is hookable
inline void iosResetKernel() {
    AOM_MOD_HOOK(iosResetKernel);
    iosInit();
}

// Exact port of iosSPrintf (PREVIEW KERNEL 0x40006138)
inline void iosSPrintf(char* dst, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsprintf(dst, fmt, args);
    va_end(args);
}

// Exact port of iosStopPc (PREVIEW KERNEL 0x400007B0)
// `jr ra` + `nop` — empty in the preview KERNEL image.
// UPGRADED: mods -- iosStopPc is hookable
inline void iosStopPc() {
    AOM_MOD_HOOK(iosStopPc);
}

// Exact port of iosInitDebPc (PREVIEW KERNEL 0x400007A8) -- jr ra; nop.
// UPGRADED: mods -- iosInitDebPc is hookable
inline void iosInitDebPc() {
    AOM_MOD_HOOK(iosInitDebPc);
}

}  // namespace kernel
