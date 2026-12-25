#pragma once

#include "../kernel_decls.h"
#include "../render/ios_dc_struct.h"

extern "C" void FlushCache(int32_t mode);  // boot ELF import, platform/platform_backend.h

namespace kernel {
// Exact port of InitDL (PREVIEW KERNEL 0x40013388)
// UPGRADED: mods -- InitDL is hookable
inline void InitDL(int32_t dlPacketQwords, int32_t dlLayerMax) {
    AOM_MOD_HOOK(InitDL, dlPacketQwords, dlLayerMax);
    initDLChainContext(static_cast<uint32_t>(dlPacketQwords),  // 40013390
                          static_cast<uint32_t>(dlLayerMax));
    iosSignalSema(ivArbitrationSema());
    dlInitDone() = 1;
}

// Exact port of iFinish (PREVIEW KERNEL 0x40015E80)
// UPGRADED: mods -- iFinish is hookable
inline void iFinish() {
    AOM_MOD_HOOK(iFinish);
    DLState::CallbackFn hook = getDLState().iFinishFunc;  // 40015e80/88 lw v0,0x40033200
    if (hook != nullptr) {                                // 40015e8c beq v0,zero,40015e9c
        hook();                                           // 40015e94 jalr ra,v0
    }
    gpFinishSignaled() = 1;  // 40015ea4/a8/ac sw v1,0(v0)
}

// Exact port of iStart (PREVIEW KERNEL 0x40015E58)
// UPGRADED: mods -- iStart is hookable
// Calls the hook registered at DLState::iStartFunc (PS2 cell 0x400331FC, written by
// iosSetIStartFunc) if non-null, and does nothing else -- no sub-thread-table walk, which the
// old body invented. See iFinish above for the adjacent hook cell and the shape they share.
inline void iStart() {
    AOM_MOD_HOOK(iStart);
    DLState::CallbackFn hook = getDLState().iStartFunc;  // 40015e58/60 lw v0,0x400331FC
    if (hook != nullptr) {                               // 40015e64 beq v0,zero,40015e74
        hook();                                          // 40015e6c jalr ra,v0
    }
}

// Exact port of iosGPFrameInit (RETAIL KERNEL 0x40016F20)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40015C90 -- a set 0x40035328 skips the frame-buffer copy once; draws the now-loading dots
// UPGRADED: mods -- iosGPFrameInit is hookable
inline void iosGPFrameInit() {
    AOM_MOD_HOOK(iosGPFrameInit);
    iosGsInitDC();  // 40016f28
    std::int32_t* const skipCopy = &gpSkipFrameCopy();
    const bool skip = *skipCopy != 0;  // 40016f38, initially 1
    if (skip)
        *skipCopy = 0;  // 40016f4c (delay slot)
    else
        iosCopyFrameBuffer();  // 40016f98

    const DLState::CallbackFn hook = getDLState().dlTransFunc;  // 0x40035300
    if (hook) {
        hook();  // 40016f50 / 40016fb0 jalr
    }

    iosGsResetCRTC();  // 40016f58 / 40016fb8
    gpTransInFlight() = 1;

    const int imr = sceGsGetIMR();
    sceGsPutIMR(imr & -513);

    iosDlSwap();
    iosDlTrans();  // 40016f90 j / 40016fec jal
    if (skip)
        return;
    if (platform::getKernelPlatform().nowLoadingFlag != 0)  // 40016ff8 lw 0x40035310
        platform::drawNowLoadingIndicator();             // 40017004
}

// Exact port of iosSyncGP (RETAIL KERNEL 0x40016C38)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40015A30 -- the 0x40035328 skip and the now-loading dots of iosGPFrameInit, then a second swap
// UPGRADED: mods -- iosSyncGP is hookable
inline void iosSyncGP() {
    AOM_MOD_HOOK(iosSyncGP);
    FlushCache(0);  // 40016c48
    iosGsInitDC();  // 40016c50
    std::int32_t* const skipCopy = &gpSkipFrameCopy();
    const bool skip = *skipCopy != 0;  // 40016c60
    if (skip)
        *skipCopy = 0;  // 40016c6c
    else
        iosCopyFrameBuffer();  // 40016cc8
    if (const DLState::CallbackFn hook = getDLState().dlTransFunc)
        hook();        // 40016c80 / 40016cdc jalr
    iosGsResetCRTC();  // 40016c88 / 40016ce4
    gpTransInFlight() = 1;
    sceGsPutIMR(sceGsGetIMR() & -513);
    iosDlSwap();
    iosDlTrans();                                                    // 40016cb8 / 40016d14
    if (!skip && platform::getKernelPlatform().nowLoadingFlag != 0)  // 40016d20 lw 0x40035310
        platform::drawNowLoadingIndicator();                      // 40016d2c

    FlushCache(0);  // 40016d34
    if (const DLState::CallbackFn hook = getDLState().dlTransFunc)
        hook();        // 40016d48 jalr
    iosGsResetCRTC();  // 40016d50
    gpTransInFlight() = 1;
    sceGsPutIMR(sceGsGetIMR() & -513);
    iosDlSwap();    // 40016d78
    iosDlTrans();   // 40016d80
    iosSyncPath();  // 40016d8c, a0 = a1 = 0
    iosSyncV();     // 40016da4 j, a0 = 1
}

// Exact port of iosReleaseDC (PREVIEW KERNEL 0x40012010).  PORTED 2026-09-01 (KERNEL skip second pass).
// UPGRADED: mods -- iosReleaseDC is hookable
inline void iosReleaseDC(int32_t dcId) {
    AOM_MOD_HOOK(iosReleaseDC, dcId);
    if (dcId == 0)
        return;                                                                      // 4001201c beq s0,zero,0x40012048
    _isysDeleteGroup(dcId, static_cast<std::int32_t>(cell::kernel::dcGroup), 0);  // 4001202c, a1 = sect11+0x1EAC8
    isysRequestDeleteObj(dcId);                                                      // 40012040 j (tail call)
}

// Exact port of iosResetDC (PREVIEW KERNEL 0x40012348)
// UPGRADED: mods -- iosResetDC is hookable
inline void iosResetDC(int32_t dc) {
    AOM_MOD_HOOK(iosResetDC, dc);
    // 4001236c/40012354/40012368: v1 = 0x40030000, `sw s0,12596(v1)` -> 0x40033134 = a0
    ::rootDC() = dc;
    std::int32_t* counter = &dcStackDepth();
    *counter = 0;
    iosDlPushLayer(0);

    // sect-11 NOBITS +0x1E6C8 = 0x40055308 (HI16 addend 0x00020000, LO16 -6456 = -0x1938),
    // the same stack[] _iosPushDC writes.
    std::int32_t* stack = ::dcStack();
    const IosDC* const p = ::kernel::ps2mem::ps2ptr<const IosDC>(static_cast<std::uint32_t>(dc));

    if ((p->flagsLo & 1) != 0) {
        const std::int32_t d = *counter;  // 40012388
        *counter = d + 1;                 // 4001238c / 40012394
        stack[d] = dc;                    // 40012390 sll v0,v0,2 / 400123a0 sw s0,-6456(at)
        iosDlChainTailCurrent(dc);        // 400123a4, delay slot is a nop -> a0 still = dc
        // 400123ac RE-READS the same field after the call -- kept, not hoisted, because the
        // callee may have changed it. 400123b4 beq v0,zero,0x400123f4, delay slot
        // 400123b8 `addiu a0,s0,208` runs either way.
        if ((p->flagsLo & 1) != 0) {
            iosDlChainTailCurrent(dc + 0xD0);  // 400123bc
        }
    } else {
        const std::int32_t d = *counter;  // 400123d0
        *counter = d + 1;                 // 400123d4 / 400123dc
        stack[d] = dc;                    // 400123e8
        iosDlChainTailCurrent(dc);        // 400123ec, delay slot 400123f0 `daddu a0,s0,zero`
    }

    ::currentDC() = dc;
    iosDlPopLayer();
}

// Exact port of iosUsedPacketBufferSize (PREVIEW KERNEL 0x40012AE8)
// UPGRADED: mods -- iosUsedPacketBufferSize is hookable
inline float iosUsedPacketBufferSize() {
    AOM_MOD_HOOK(iosUsedPacketBufferSize);
    DlStateRecord* dls = dlState();                                                           // 40012ae8/aec
    const std::int32_t idx = dls->workBufId;                                                     // 40012af0
    const std::int32_t wp = dls->packetPtrPath1;                                                 // 40012af4
    const std::int32_t base = dls->bufferBase[idx];                                              // 40012af8/afc/b00
    const std::uint32_t used = static_cast<std::uint32_t>(wp - base);                            // 40012b04
    const std::int32_t sizeG = ::dlPacketQwords();                                              // 40012b38
    return static_cast<float>(used)                                     // 40012b08..b34
           / static_cast<float>(sizeG << 4);                            // 40012b3c..b50
}

}  // namespace kernel
