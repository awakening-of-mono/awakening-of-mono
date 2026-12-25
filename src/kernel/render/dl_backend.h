#pragma once

#include "../kernel_decls.h"

namespace kernel {
// Host equivalent of iosCheckDrawFinish (PREVIEW KERNEL 0x40015870)
inline std::int32_t iosCheckDrawFinish() {
    return 1;  // bgfx is synchronous: VIF1/GIF/VU are never busy
}

// Host equivalent of iosChkGpDlTransExec (PREVIEW KERNEL 0x40015C50)
inline std::int32_t iosChkGpDlTransExec() {
    return 0;  // bgfx transfers are synchronous: neither STR bit can be set
}

// Host equivalent of iosDlChainHead (PREVIEW KERNEL 0x40012C40)
inline int32_t iosDlChainHead(int32_t /*chainIndex*/, int32_t /*chainTarget*/) {
    return 0;
}

// Host equivalent of iosDlChainHeadCurrent (PREVIEW KERNEL 0x40012DD0)
inline int32_t iosDlChainHeadCurrent(int32_t /*chainTarget*/) {
    return 0;
}

extern "C" void aom_dlChainTailIndexedHost(int32_t chainIndex, int32_t chainTarget);
inline void (*g_gsPath1ChainHook)(uint32_t target, int32_t layer) = nullptr;
// Host equivalent of iosDlChainTail (PREVIEW KERNEL 0x40012D08)
inline int32_t iosDlChainTail(int32_t chainIndex, int32_t chainTarget) {
    aom_dlChainTailIndexedHost(chainIndex, chainTarget);
    if (g_gsPath1ChainHook)
        g_gsPath1ChainHook(static_cast<uint32_t>(chainTarget), chainIndex);
    return 0;
}

extern "C" void aom_dlChainTailHost(int32_t chainTarget);
// Host equivalent of iosDlChainTailCurrent (PREVIEW KERNEL 0x40012E98)
inline int32_t iosDlChainTailCurrent(int32_t chainTarget) {
    aom_dlChainTailHost(chainTarget);
    if (g_gsPath1ChainHook)
        g_gsPath1ChainHook(static_cast<uint32_t>(chainTarget), iosDlGetLayer());
    return 0;
}

// Host equivalent of iosDlTrans (PREVIEW KERNEL 0x40013068): submit DMA chain to GS
inline void iosDlTrans() {
    auto& s = getDLState();
    if (s.dlTransFunc)
        s.dlTransFunc();
}

// Host equivalent of iosDlTransNow (PREVIEW KERNEL 0x400134B8): immediate DMA submit
inline void iosDlTransNow() {
    auto& s = getDLState();
    if (s.dlTransFunc)
        s.dlTransFunc();
}

// Host equivalent of iosDmaSendPath1 (PREVIEW KERNEL 0x40015010)
inline void iosDmaSendPath1(void* /*data*/, int32_t /*size*/) { /* bgfx replaces DMA path 1 */ }

// Host equivalent of iosDmaSendPath2 (PREVIEW KERNEL 0x400150F8)
// Same family as iosDmaSendPath1 above (58 instructions, structurally identical): kicks DMAC
// channel 1 (VIF1) -- MADR 0x10009010, QWC 0x10009020, CHCR 0x10009000 = 0x101 -- before
// FlushCache. a0/a1 match the binary's MADR/QWC arguments.
inline void iosDmaSendPath2(void* /*data*/, int32_t /*size*/) { /* bgfx replaces DMA path 2 */ }

// Host equivalent of iosDmaSendPath3 (PREVIEW KERNEL 0x400151E0)
// Same 58-instruction family as Path2 above, kicking DMAC channel 2 (GIF) instead: MADR
// 0x1000A010, QWC 0x1000A020, CHCR 0x1000A000 = 0x141.
inline void iosDmaSendPath3(void* /*data*/, int32_t /*size*/) { /* bgfx replaces DMA path 3 */ }

// Host equivalent of iosDmaSendSChainPath1 (PREVIEW KERNEL 0x400152C8)
inline void iosDmaSendSChainPath1(void* /*tag*/) { /* bgfx replaces DMA source chain */ }

// Host equivalent of iosDmaSendSChainPath2 (PREVIEW KERNEL 0x400153A0)
// Same 54-instruction family as SChainPath1 above (KERNEL 0x400153A0): same DMAC/VIF1/GIF
// register set plus a `cfc2 vc29` VU0 control-register read inside the poll loop.
inline void iosDmaSendSChainPath2(void* /*tag*/) { /* bgfx replaces DMA source chain */ }

// Host equivalent of iosDmaSendSChainPath3 (PREVIEW KERNEL 0x40015478)
// Same 54-instruction family as SChainPath1/2 above (KERNEL 0x40015478): kicks DMAC channel 2
// (MADR 0x1000A010=0, QWC 0x1000A020=tag&0x7FFFFFFF, CHCR 0x1000A000=0x105) after FlushCache.
inline void iosDmaSendSChainPath3(void* /*tag*/) { /* bgfx replaces DMA source chain */ }

// Host equivalent of iosDumpDMAStatus (PREVIEW KERNEL 0x40013518)
inline void iosDumpDMAStatus() { /* PS2 DMAC ch1 (VIF1) + ch2 (GIF) registers, 0x10009000/0x1000A000 */ }

// Host equivalent of iosDumpGIFStatus (PREVIEW KERNEL 0x40013BF8)
// Same family as iosDumpDMAStatus above; retail address 0x40014450.
inline void iosDumpGIFStatus() { /* PS2 GIF status registers at 0x10003000 */ }

// Host equivalent of iosDumpVIF1Status (PREVIEW KERNEL 0x40013858)
inline void iosDumpVIF1Status() { /* PS2 VIF1 status registers at 0x10003C00 */ }

}  // namespace kernel

#include "ios_dl.h"
