#pragma once
#include "../../debug/debug_hooks_backend.h"

#include "../kernel_decls.h"
#include "gs_hw_fields.h"
#include "gs_psm.h"
#include <cstdio>  // AOM_DIAG_DCBASE probe only (see iosSetScreenEnv)
#include <cstring>
#include <cstdlib>  // AOM_DIAG_DCBASE probe only (see iosSetScreenEnv)

namespace kernel {
// Host equivalent of iosGetField (PREVIEW KERNEL 0x40015608)
inline int32_t iosGetField() {
    return 0;
}

// Host equivalent of iosGsChange480PMode (PREVIEW KERNEL 0x40015630)
// next symbol iosSetBGColor
inline void iosGsChange480PMode() {
    getGSState().progressive = (getAntiAlias() != 0);
}

// Host equivalent of iosGsChangeScreenOffset (PREVIEW KERNEL 0x40015A18): re-apply the screen offset to the CRTC.
inline void iosGsChangeScreenOffset() {
    auto& gs = getGSState();
    gs.screenOffsetX = getScreenOffsetX();
    gs.screenOffsetY = getScreenOffsetY();
}

// Host equivalent of iosGsResetCRTC (RETAIL KERNEL 0x40016340)
// Copies the anti-alias bit into bits 0 and 5 of both display records' +8 word; the screen size,
// offsets and progressive mode are not touched. The records are the host's (env + 0x10, stride 56).
inline void iosGsResetCRTC() {
    std::uint8_t* const env = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::kernel::screenEnv));
    std::uint8_t* rec = env + 16;   // 40016358
    for (int i = 1; i >= 0; --i) {  // 4001635c / 94
        const std::uint32_t aa = static_cast<std::uint32_t>(*reinterpret_cast<const std::int32_t*>(env + 160)) & 1u;
        std::uint32_t& w = *reinterpret_cast<std::uint32_t*>(rec + 8);
        w = (w & ~1u) | aa;            // 40016360..78
        w = (w & ~0x20u) | (aa << 5);  // 4001637c..90
        rec += 56;                     // 40016398 (delay)
    }
    // 400163a0 `j 0x40014de8`: the PMODE/DISPLAY register upload -- rule 4(a).
}

// Host equivalent of iosGsSetDrawContext (PREVIEW KERNEL 0x40014808)
inline void iosGsSetDrawContext() {
    /* rule 4(a): VIF1/GIF/VU0 idle poll, GS CSR FIELD read, CRTC upload and a GIF DMA kick.
       bgfx owns the swap chain and the field/context selection; there is no host residue. */
}

// Exact port of iosGsSetMode (RETAIL KERNEL 0x40014EA8)
// d is the screen env (retail .bss + 0x1F010; the host keeps it at 0x40058450): +0/+4 the display
// size, +8/+0xC the draw size, +0xA0 interlace. d+0xA4 is getProgressiveMode's host value. The
// three words at 0x40035270 are sceGsResetGraph's interlace, mode and field arguments.
inline void iosGsSetMode() {
    std::uint8_t* const d = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::kernel::screenEnv));
    auto W = [d](int off) -> std::int32_t& { return *reinterpret_cast<std::int32_t*>(d + off); };
    std::int32_t* const interlace = &gsInterlace();
    std::int32_t* const gsMode = &gsVideoMode();
    std::int32_t* const ffMode = &gsFieldFrameMode();
    if (getProgressiveMode() != 0) {  // 480p
        W(4) = 448;
        *gsMode = 0x50;
        *ffMode = 1;
        W(8) = 512;
        W(12) = 416;
        W(0) = 640;
        *interlace = 0;
        W(160) = 0;
        return;
    }
    W(160) = 1;
    if (platform::displaymode() == 1) {  // PAL
        W(4) = 512;
        W(12) = 416;
        W(8) = 512;
        W(0) = 512;
    } else {
        W(4) = 448;
        W(0) = 512;
        W(8) = 512;
        W(12) = 448;
    }
    *gsMode = (platform::displaymode() ^ 1) != 0 ? 2 : 3;  // NTSC : PAL
    *interlace = 1;
    *ffMode = W(160) != 0 ? 0 : 1;
}

// Host equivalent of iosSetScreenEnv (RETAIL KERNEL 0x400157E8)
inline void iosSetScreenEnv() {
    std::int32_t* const bg = &screenClearColor();  // 400157f0
    bg[2] = 0;                                     // 40015800
    bg[1] = 0;                                     // 40015820
    bg[0] = 0;                                     // 40015838
    bg[3] = 128;                                   // 4001583c
    // 40015840..90: the GIF/VIF/DMA/VU0 idle wait -- rule 4(a).
    waitVscheduler();  // 40015894
    // 40015898..a0 and 400158c4..d4: the GS CSR reset and sceGsResetGraph -- rule 4(a).
    iosGsSetMode();  // 400158a4
    std::uint8_t* const env = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::kernel::screenEnv));
    *reinterpret_cast<std::int32_t*>(env + 176) = 0;
    *reinterpret_cast<std::int32_t*>(env + 172) = 0;

    auto& gs = getGSState();
    gs.dispWidth = *reinterpret_cast<const std::int32_t*>(env + 0);
    gs.dispHeight = *reinterpret_cast<const std::int32_t*>(env + 4);
    gs.screenWidth = *reinterpret_cast<const std::int32_t*>(env + 8);
    gs.screenHeight = *reinterpret_cast<const std::int32_t*>(env + 12);
    const std::int32_t w = gs.dispWidth, h = gs.dispHeight;

    iosBuildScreenDCs();  // 400158dc
    iosSetRootContext();  // 400158e4
    // 400158ec..4c: the per-field interlace bits and the 40014de8 register upload -- rule 4(a).

    if (AOM_DBG_ON(DiagDcbase)) {
        const std::int32_t dcBase = screenDCArray();
        std::fprintf(stderr,
                     "AOM_DIAG_DCBASE iosSetScreenEnv(%d,%d): *0x40056020 = 0x%08X"
                     "  dc[0]=0x%08X dc[1]=0x%08X  env{w=%d h=%d aa=%d ofsX=%d ofsY=%d}\n",
                     w, h, static_cast<unsigned>(dcBase), static_cast<unsigned>(dcBase),
                     static_cast<unsigned>(dcBase + 400), *reinterpret_cast<const std::int32_t*>(env + 0),
                     *reinterpret_cast<const std::int32_t*>(env + 4), *reinterpret_cast<const std::int32_t*>(env + 160),
                     *reinterpret_cast<const std::int32_t*>(env + 172),
                     *reinterpret_cast<const std::int32_t*>(env + 176));
    }
}

inline void iosGsSetReg(int32_t reg, int32_t val) {
    // This is the same as gsReg, but with int32_t signature for compatibility
    // with existing call sites. On PS2, the values are promoted to 64-bit by
    // the sd instruction; on PC, bgfx interprets the register writes.
    gsReg(reg, static_cast<int64_t>(val));
}

// Exact port of iosTransTex (RETAIL KERNEL 0x40019458)
inline void iosTransTex(int32_t src, int32_t dbp, int32_t w, int32_t h, int32_t psm) {
    const int32_t packet = iosGetPacketPtrPath1();
    if (packet == 0)
        return;
    auto q = [&](int32_t off) {
        return reinterpret_cast<std::uint64_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(packet + off)));
    };
    auto w32 = [&](int32_t off) {
        return reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(packet + off)));
    };
    *q(0) = 0x10000005ull;  // cnt, 5 qwords
    *w32(8) = 0;
    *w32(12) = 0x50000005u;  // DIRECT 5
    *q(16) = 0x1000000000008004ull;
    *q(24) = 0x0Eull;  // A+D
    *q(32) = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(dbp)) << 32) |
             (static_cast<std::uint64_t>(static_cast<std::uint32_t>(w >> 6)) << 48) |
             (static_cast<std::uint64_t>(static_cast<std::uint32_t>(psm)) << 56);
    *q(40) = 0x50;  // BITBLTBUF
    *q(48) = 0;
    *q(56) = 0x51;  // TRXPOS
    *q(64) = static_cast<std::uint64_t>(static_cast<std::uint32_t>(w)) |
             (static_cast<std::uint64_t>(static_cast<std::uint32_t>(h)) << 32);
    *q(72) = 0x52;  // TRXREG
    *q(80) = 0;
    *q(88) = 0x53;  // TRXDIR

    int32_t bytes;
    switch (psm) {  // the jump table at 0x40037960
    case gslm::PSMCT32:
        bytes = w * h * 4;
        break;
    case gslm::PSMCT24:
        bytes = w * h * 3;
        break;
    case gslm::PSMCT16:
    case gslm::PSMCT16S:
        bytes = w * h * 2;
        break;
    case gslm::PSMT8:
    case gslm::PSMT8H:
        bytes = w * h;
        break;
    case gslm::PSMT4:
    case gslm::PSMT4HL:
    case gslm::PSMT4HH:
        bytes = (w * h) >> 1;
        break;
    default:
        bytes = -1;
        break;
    }
    const std::int64_t qwc = bytes >> 4;

    *q(96) = 0x10000001ull;   // cnt, 1 qword
    *w32(104) = 0x11000000u;  // FLUSH
    *w32(108) = 0x50000001u;  // DIRECT 1
    *q(112) = static_cast<std::uint64_t>(qwc | gsp1::GIFTAG_EOP) |
              (static_cast<std::uint64_t>(gsp1::FLG_IMAGE) << gsp1::GIFTAG_FLG_SHIFT);  // IMAGE, EOP
    *q(120) = 0;
    *q(128) = static_cast<std::uint64_t>(qwc | (gsp1::DMA_REF << gsp1::DMATAG_ID_SHIFT)) |
              (static_cast<std::uint64_t>(static_cast<std::uint32_t>(src)) << gsp1::DMATAG_ADDR_SHIFT);  // ref
    *w32(136) = 0;
    *w32(140) = static_cast<std::uint32_t>(qwc | (gsp1::VIF_DIRECT << gsp1::VIFCODE_CMD_SHIFT));  // DIRECT qwc
    // The 48-byte .data trailer at 0x40035340: ret 2, DIRECT 2, TEXFLUSH.
    std::memcpy(q(144), reinterpret_cast<const void*>(&transTexPacketTail()), 48);
    iosSetPacketPtrPath1(packet + 192);
    iosDlChainTailCurrent(packet);
}

}  // namespace kernel

#include "ios_gs.h"
