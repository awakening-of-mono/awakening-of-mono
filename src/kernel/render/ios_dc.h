#pragma once

#include "../kernel_decls.h"
#include "ios_dc_struct.h"

namespace kernel {
// Exact port of iosCreateDC (PREVIEW KERNEL 0x40011F38) -- FIFTY-THREE instructions, extent
// UPGRADED: mods -- iosCreateDC is hookable
inline int32_t iosCreateDC(int32_t partition, int32_t count) {
    AOM_MOD_HOOK(iosCreateDC, partition, count);
    const std::int32_t arrayBytes = static_cast<std::int32_t>(count * 400);  // 40011f4c..40011f68

    const std::int32_t obj = _isysCreateObj(                        // 40011f78
        partition, ::kernel::kDrawContextObj, 36, arrayBytes + 51,  // 40011f6c/64/7c
        static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::nopRenderCallback0)),
        16);                        // 40011f54/5c
    isysSetObjImmediateDeleteFunc(  // 40011f8c
        obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                 ::kernel::name_registry::fn::kernel::nopRenderCallback1))));  // 40011f90

    std::uint8_t* const o = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj));
    IosDCObj* const dcObj = reinterpret_cast<IosDCObj*>(o);
    dcObj->dcCount = count;  // 40011f94

    void* const arr = iosMallocAlign(                                      // 40011fa0
        static_cast<Partition>(reinterpret_cast<IsysObj*>(o)->partition),  // 40011f98 lw a0,0(s1)
        static_cast<std::size_t>(arrayBytes), 16);                         // 40011f9c/fa4
    const std::int32_t dcArray = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(arr));
    dcObj->dcArray = static_cast<std::uint32_t>(dcArray);                                  // 40011fac
    ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dcArray))->ownerObj = obj;  // 40011fb4

    {  // 40011fc4..40011fd8: re-load obj+0x1C, clear bit 0 of the flag doubleword.
        IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(dcObj->dcArray);
        std::int64_t f = p->flags;
        f &= ~static_cast<std::int64_t>(1);
        p->flags = f;
    }
    {  // 40011fdc..40011fec: re-load it again, clear bit 1 (the sd is the jal's delay slot).
        IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(dcObj->dcArray);
        std::int64_t f = p->flags;
        f &= ~static_cast<std::int64_t>(2);
        p->flags = f;
    }

    isysAddGroupWithLinkParam(obj, static_cast<std::int32_t>(cell::kernel::dcGroup), 0, 0);  // 40011fe8
    return obj;                                                                              // 40011ff0
}

// Exact port of iosGetCurrentDC (PREVIEW KERNEL 0x40012318) -- THREE instructions, read straight
// UPGRADED: mods -- iosGetCurrentDC is hookable
inline int32_t iosGetCurrentDC() {
    AOM_MOD_HOOK(iosGetCurrentDC);
    return ::currentDC();
}

// Exact port of iosGetDCGroup (PREVIEW KERNEL 0x40012430) -- THREE instructions, extent
// UPGRADED: mods -- iosGetDCGroup is hookable
inline int32_t iosGetDCGroup() {
    AOM_MOD_HOOK(iosGetDCGroup);
    return static_cast<int32_t>(cell::kernel::dcGroup);
}

// Exact port of iosGetRootDC (PREVIEW KERNEL 0x400122E8) -- three instructions:
// UPGRADED: mods -- iosGetRootDC is hookable
inline int32_t iosGetRootDC() {
    AOM_MOD_HOOK(iosGetRootDC);
    return ::rootDC();
}

// Exact port of iosInitDC (PREVIEW KERNEL 0x40012410) -- SEVEN instructions, extent
// UPGRADED: mods -- iosInitDC is hookable
inline void iosInitDC() {
    AOM_MOD_HOOK(iosInitDC);
    isysInitGroup(static_cast<int32_t>(cell::kernel::dcGroup));  // 40012424 j isysInitGroup (tail call)
}

// Exact port of iosPopDC (PREVIEW KERNEL 0x40012298) -- NINETEEN instructions, extent
// UPGRADED: mods -- iosPopDC is hookable
inline void iosPopDC() {
    AOM_MOD_HOOK(iosPopDC);
    std::int32_t* depth = &dcStackDepth();
    const std::int32_t d = *depth - 1;            // 400122ac / 400122b0
    *depth = d;                                   // 400122b4
    const std::int32_t dc = dcStackPopBase()[d];  // 400122c4
    iosDlChainTailCurrent(dc);                    // 400122c8 / 400122cc
    ::currentDC() = dc;                           // 400122d4
}

// Exact port of iosPushDC (PREVIEW KERNEL 0x40012240) -- TWENTY-ONE instructions, extent
// UPGRADED: mods -- iosPushDC is hookable
inline void iosPushDC(int32_t dc) {
    AOM_MOD_HOOK(iosPushDC, dc);
    std::int32_t* depth = &dcStackDepth();
    const std::int32_t d = *depth;  // 40012258
    *depth = d + 1;                 // 4001225c / 40012264
    ::dcStack()[d] = dc;            // 40012270
    iosDlChainTailCurrent(dc);      // 40012274, delay slot is a nop
    ::currentDC() = dc;             // 40012280
}

// Exact port of iosSetCurrentDC (PREVIEW KERNEL 0x40012328) -- SEVEN instructions, extent
// UPGRADED: mods -- iosSetCurrentDC is hookable
inline void iosSetCurrentDC() {
    AOM_MOD_HOOK(iosSetCurrentDC);
    iosDlChainTailCurrent(::currentDC());
}

// Exact port of iosSetDC (PREVIEW KERNEL 0x400121F8) -- SEVENTEEN instructions, extent
// UPGRADED: mods -- iosSetDC is hookable
inline void iosSetDC(int32_t dc) {
    AOM_MOD_HOOK(iosSetDC, dc);
    iosDlChainTailCurrent(dc);  // 40012204 / 40012208
    const IosDC* const p = ::kernel::ps2mem::ps2ptr<const IosDC>(static_cast<std::uint32_t>(dc));
    if ((p->flagsLo & 1) != 0) {           // 4001220c / 40012210
        iosDlChainTailCurrent(dc + 0xD0);  // 40012218 / 40012224
    }
}

// Exact port of iosBuildDCPacket (PREVIEW KERNEL 0x40011C28)
// Name invented: not in the binary
// UPGRADED: mods -- iosBuildDCPacket is hookable
// the UNNAMED PREVIEW KERNEL function at 0x40011C28 -- 195 instructions, extent
inline void iosBuildDCPacket(int32_t dc) {
    AOM_MOD_HOOK(iosBuildDCPacket, dc);
    IosDC* const t8 = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dc));  // 40011c28 daddu t8,a0,zero
    // 40011c30..40011c7c / 40011f08..40011f30: the frame set-up, the nine `sd sX,off(sp)` saves
    // and their nine `ld` restores are callee-saved-register bookkeeping the host compiler owns.

    // 40011c34 por v0,zero,zero / 40011c80 sq v0,16(t8) -- zero the whole GIFtag qword first.
    t8->gifTag = 0;
    t8->gifTagRegs = 0;

    const std::uint32_t width = t8->width;
    const std::uint32_t height = t8->height;
    const std::int64_t frameW = t8->frameWord;
    const std::int64_t zbufW = t8->zbufWord;

    // 40011c90..40011cc4: GIFtag low word, read-modify-written over the qword just zeroed.
    std::uint64_t gifTagLo = t8->gifTag;
    gifTagLo &= ~gsp1::GIFTAG_NLOOP_MASK;
    gifTagLo |= 10u;  // NLOOP
    gifTagLo |= gsp1::GIFTAG_EOP;
    gifTagLo &= ~(gsp1::GIFTAG_NREG_MASK << gsp1::GIFTAG_NREG_SHIFT);
    gifTagLo |= (1ull << gsp1::GIFTAG_NREG_SHIFT);

    // 40011cd0..40011d28/40011d60: the DMAtag QWC and the DIRECT immediate, both (v1 & 0xA) + 1.
    std::uint64_t dmaQwc = gifTagLo & 0xAull;                                        // 40011cd0 andi t1,v1,0xa
    std::int32_t directImm = static_cast<std::int32_t>(dmaQwc);                      // 40011cec/f0 dsll32/dsra32
    dmaQwc = dmaQwc + 1u;                                                            // 40011cf4 daddiu t1,t1,1
    directImm = directImm + 1;                                                       // 40011d14 addiu  t3,t3,1
    const std::uint64_t dmaTag = dmaQwc | (gsp1::DMA_RET << gsp1::DMATAG_ID_SHIFT);  // 40011d60 or t1,t1,s8
    const std::uint32_t vifCode =
        static_cast<std::uint32_t>(directImm) | (gsp1::VIF_DIRECT << gsp1::VIFCODE_CMD_SHIFT);  // 40011d28 or t3,t3,v0

    // 40011c94/40011ccc/40011cd4/40011cf8/40011d00: FRAME value, FBW = (width >> 6) & 0x3F.
    const std::uint64_t frameVal =
        static_cast<std::uint64_t>(frameW) |
        (static_cast<std::uint64_t>((width >> 6) & gsp1::FRAME_FBW_MASK) << gsp1::FRAME_FBW_SHIFT);
    // 40011d40: ZBUF value.
    const std::uint64_t zbufVal = static_cast<std::uint64_t>(zbufW) | (gslm::PSMZ24 << gsp1::ZBUF_PSM_SHIFT);

    // 40011ce0..40011d44: XYOFFSET value -- OFX = (2048 - width/2) * 16, OFY = (2048 - height/2) * 16.
    const std::int32_t halfW = static_cast<std::int32_t>(width >> 1);
    const std::int32_t halfH = static_cast<std::int32_t>(height >> 1);
    const std::int64_t ofx = static_cast<std::int32_t>(2048 - halfW);
    const std::int64_t ofy = static_cast<std::int32_t>(2048 - halfH);
    const std::uint64_t xyOffsetVal = (static_cast<std::uint64_t>(ofx) << 4) | (static_cast<std::uint64_t>(ofy) << 36);

    // 40011ce8..40011d4c: SCISSOR value -- SCAX0 = 0, SCAX1 = width-1, SCAY0 = 0, SCAY1 = height-1.
    const std::int64_t scaX1 = static_cast<std::int32_t>(width - 1u);
    const std::int64_t scaY1 = static_cast<std::int32_t>(height - 1u);
    const std::uint64_t scissorVal =
        (static_cast<std::uint64_t>(scaX1) << 16) | (static_cast<std::uint64_t>(scaY1) << 48);

    // 40011cd8/40011d20/40011d54: GIFtag REGS = A+D, again read-modify-written over the zeroed qword.
    std::uint64_t gifTagRegsWord = t8->gifTagRegs;   // 40011cd8 ld t4,24(t8)
    gifTagRegsWord &= ~gsp1::GIFTAG_REGS_DESC_MASK;  // 40011d20 and t4,t4,t0 (-16)
    gifTagRegsWord |= gsp1::PK_AD;                   // 40011d54 or  t4,t4,v0 (14)

    // 40011cdc/40011d38/40011d3c/40011d5c: DTHE value = bit 1 of the flag doubleword at +0x170.
    std::int64_t dtheBits = t8->flags;
    dtheBits = static_cast<std::int64_t>(static_cast<std::uint64_t>(dtheBits) << 31);
    dtheBits = dtheBits >> 32;
    const std::uint64_t dtheVal = static_cast<std::uint64_t>(dtheBits) & 1ull;

    // 40011d68..40011ddc + the delay slot at 40011de4, in the binary's own store order.
    t8->frame1Addr = 76;              // 40011d68 FRAME_1
    t8->frame2Addr = 77;              // 40011d6c FRAME_2
    t8->frame1 = frameVal;            // 40011d70
    t8->zbuf1Addr = 78;               // 40011d74 ZBUF_1
    t8->zbuf2Addr = 79;               // 40011d78 ZBUF_2
    t8->zbuf1 = zbufVal;              // 40011d7c
    t8->xyOffset1Addr = 24;           // 40011d80 XYOFFSET_1
    t8->xyOffset2Addr = 25;           // 40011d84 XYOFFSET_2
    t8->xyOffset1 = xyOffsetVal;      // 40011d88
    t8->scissor1Addr = 64;            // 40011d8c SCISSOR_1
    t8->scissor2Addr = 65;            // 40011d90 SCISSOR_2
    t8->scissor1 = scissorVal;        // 40011d94
    t8->dtheAddr = 69;                // 40011d98 DTHE
    t8->dthe = dtheVal;               // 40011d9c
    t8->prmodecontAddr = 26;          // 40011da0 PRMODECONT
    t8->gifTagRegs = gifTagRegsWord;  // 40011da4
    t8->dmaTag = dmaTag;              // 40011da8
    const std::int32_t clearOn =      // 40011dac lw v0,368(t8)
        t8->flagsLo & 1;              // 40011db4 andi v0,v0,1
    t8->frame2 = frameVal;            // 40011db0
    t8->zbuf2 = zbufVal;              // 40011db8
    t8->xyOffset2 = xyOffsetVal;      // 40011dbc
    t8->scissor2 = scissorVal;        // 40011dc0
    t8->prmodecont = 1;               // 40011dc4
    t8->gifTag = gifTagLo;            // 40011dc8
    t8->vifFlush = 0x11000000u;       // 40011dcc sw s6
    t8->vifDirect = vifCode;          // 40011dd0 sw t3
    t8->endDmaTagLo = 0;              // 40011dd4
    t8->endDmaTagHi = 0;              // 40011dd8
    t8->endVifNop = 0;                // 40011ddc
    t8->endVifFlush = 0x11000000u;    // 40011de4 -- PLAIN beq delay slot,
                                      //   always runs, so it is above the test

    if (clearOn == 0)
        return;  // 40011de0 beq v0,zero,0x40011f08 (straight to the epilogue)

    // ---- the clear packet, 40011de8..40011f04 ----
    // 40011de8 por v1,zero,zero / 40011df0 sq v1,224(t8)
    t8->clearGifTag = 0;
    t8->clearGifTagRegs = 0;

    std::uint64_t cv0 = t8->clearGifTag;
    cv0 &= ~gsp1::GIFTAG_NLOOP_MASK;
    cv0 |= 6u;  // NLOOP
    cv0 |= gsp1::GIFTAG_EOP;
    cv0 &= ~(gsp1::GIFTAG_NREG_MASK << gsp1::GIFTAG_NREG_SHIFT);
    cv0 |= (1ull << gsp1::GIFTAG_NREG_SHIFT);

    std::uint64_t ct1 = t8->clearGifTagRegs;  // 40011e34 ld t1,232(t8)
    ct1 &= ~gsp1::GIFTAG_REGS_DESC_MASK;      // 40011e6c and t1,t1,v1   (-16)
    ct1 |= gsp1::PK_AD;                       // 40011ea0 or  t1,t1,v1   (REGS = A+D)

    // 40011e54..40011e94/40011eb0: this packet's DMAtag QWC and DIRECT immediate, both (cv0 & 0x7FFF) + 1.
    std::uint64_t ca2 = cv0 & 0x7FFFull;                                               // 40011e54 andi a2,v0,0x7fff
    std::int32_t ct0 = static_cast<std::int32_t>(ca2);                                 // 40011e58/5c dsll32/dsra32
    ca2 = ca2 + 1u;                                                                    // 40011e60 daddiu a2,a2,1
    ct0 = ct0 + 1;                                                                     // 40011e8c addiu  t0,t0,1
    const std::uint64_t clearDmaTag = ca2 | (gsp1::DMA_RET << gsp1::DMATAG_ID_SHIFT);  // 40011eb0 or a2,a2,s8
    const std::uint32_t clearVifCode =
        static_cast<std::uint32_t>(ct0) | (gsp1::VIF_DIRECT << gsp1::VIFCODE_CMD_SHIFT);  // 40011e94

    // 40011e0c..40011e78: RGBAQ, packed from the four bytes at +0x16C..+0x16F.
    const std::uint64_t c1 = t8->clearG;  // 40011e0c lbu
    const std::uint64_t c2 = t8->clearB;  // 40011e18 lbu
    const std::uint64_t c3 = t8->clearA;  // 40011e20 lbu
    const std::uint64_t c0 = t8->clearR;  // 40011e40 lbu
    const std::uint64_t rgbaq = c0 | (c1 << 8) | (c2 << 16) | (c3 << 24);

    // 40011e08/40011e10/40011e68..40011e90: the two XYZ2 corners, 12.4 fixed point about the
    // 2048-centred primitive origin -- (-w/2, -h/2) then (+w/2, +h/2).
    const std::int64_t negHalfW = static_cast<std::int32_t>(0 - halfW);
    const std::int64_t negHalfH = static_cast<std::int32_t>(0 - halfH);
    const std::uint64_t xyz2Lo =
        (static_cast<std::uint64_t>(negHalfW) << 4) | (static_cast<std::uint64_t>(negHalfH) << 20);
    const std::uint64_t xyz2Hi = (static_cast<std::uint64_t>(halfW) << 4) | (static_cast<std::uint64_t>(halfH) << 20);

    // 40011eb4..40011f04, in the binary's own store order.
    t8->clearVifFlush = 0x11000000u;       // 40011eb4 sw s6
    t8->clearTest = 0x00030000ull;         // 40011eb8 TEST_1 value (ZTE, ZTST=ALWAYS)
    t8->clearRgbaqAddr = 1;                // 40011ebc RGBAQ
    t8->clearRgbaq = rgbaq;                // 40011ec0
    t8->clearXyz2Lo = xyz2Lo;              // 40011ec4
    t8->clearXyz2HiAddr = 4;               // 40011ec8 XYZ2
    t8->clearXyz2Hi = xyz2Hi;              // 40011ecc
    t8->clearTestRestoreAddr = 71;         // 40011ed0 TEST_1
    t8->clearTestRestore = 0x0005000Dull;  // 40011ed4
    t8->clearGifTagRegs = ct1;             // 40011ed8
    t8->clearDmaTag = clearDmaTag;         // 40011edc
    t8->clearVifDirect = clearVifCode;     // 40011ee0 sw t0
    t8->clearTestAddr = 71;                // 40011ee4 TEST_1
    t8->clearPrimAddr = 0;                 // 40011ee8 PRIM
    t8->clearPrim = 6;                     // 40011eec sprite
    t8->clearXyz2LoAddr = 4;               // 40011ef0 XYZ2
    t8->clearGifTag = cv0;                 // 40011ef4
    t8->clearVifNop = 0;                   // 40011ef8
    t8->clearEndDmaTagLo = 0;              // 40011efc
    t8->clearEndDmaTagHi = 0;              // 40011f00
    t8->clearEndVifNop = 0;                // 40011f04
}

// Exact port of iosSetDCClearParam (PREVIEW KERNEL 0x40012080) -- SIXTEEN instructions, extent
// UPGRADED: mods -- iosSetDCClearParam is hookable
inline void iosSetDCClearParam(int32_t dc, int32_t clearEnable, int32_t r, int32_t g, int32_t b, int32_t a) {
    AOM_MOD_HOOK(iosSetDCClearParam, dc, clearEnable, r, g, b, a);
    IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dc));  // 40012084 daddu v1,a0,zero
    p->clearA = static_cast<std::uint8_t>(a);                                          // 40012094 sb t1
    std::int64_t flags = p->flags;                                                     // 40012098 ld
    flags &= ~static_cast<std::int64_t>(1);                                            // 400120a0 and (t2 = -2)
    p->clearR = static_cast<std::uint8_t>(r);                                          // 400120a4 sb a2
    flags |= static_cast<std::int64_t>(clearEnable & 1);                               // 40012090/400120a8
    p->clearG = static_cast<std::uint8_t>(g);                                          // 400120ac sb a3
    p->flags = flags;                                                                  // 400120b0 sd
    p->clearB = static_cast<std::uint8_t>(b);                                          // 400120b4 sb t0
    iosBuildDCPacket(dc);                                                              // 400120b8 j (tail call)
}

// Exact port of iosSetDCParam (PREVIEW KERNEL 0x40012058) -- TEN instructions, extent
// UPGRADED: mods -- iosSetDCParam is hookable
inline void iosSetDCParam(int32_t dc, int32_t frameWord, int32_t zbufWord, int32_t width, int32_t height) {
    AOM_MOD_HOOK(iosSetDCParam, dc, frameWord, zbufWord, width, height);
    IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dc));  // 4001205c daddu v0,a0,zero
    p->height = static_cast<std::uint16_t>(height);                                    // 40012064 sh
    p->frameWord = frameWord;                                                          // 4001206c sw
    p->zbufWord = zbufWord;                                                            // 40012070 sw
    p->width = static_cast<std::uint16_t>(width);                                      // 40012074 sh
    iosBuildDCPacket(dc);                                                              // 40012078 j (tail call)
}

// Exact port of iosSetDCViewPort (PREVIEW KERNEL 0x400120C0) -- FORTY-THREE instructions, extent
// UPGRADED: mods -- iosSetDCViewPort is hookable
inline void iosSetDCViewPort(int32_t dc, int32_t x, int32_t y, int32_t w, int32_t h) {
    AOM_MOD_HOOK(iosSetDCViewPort, dc, x, y, w, h);
    IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dc));

    // 400120C0..40012124: XYOFFSET value, OFX in the low half, OFY in the high half.
    const std::int32_t ofxRaw = static_cast<std::int32_t>((2048 - x - (w / 2)) * 16);  // 400120dc/ec/fc + 40012118 sll
    const std::int32_t ofyRaw = static_cast<std::int32_t>((2048 - y - (h / 2)) * 16);  // 400120d4/d8/f0 + 40012104 sll
    const std::uint64_t xyOffsetVal =
        (static_cast<std::uint64_t>(static_cast<std::int64_t>(ofyRaw)) << 32)  // 4001211c dsll32
        | static_cast<std::uint64_t>(static_cast<std::int64_t>(ofxRaw));       // 40012124 or

    // 400120E4..40012128: SCISSOR value -- SCAX0 = x, SCAX1 = x+w-1, SCAY0 = y, SCAY1 = y+h-1.
    const std::int64_t scaX1 = static_cast<std::int32_t>(x + w - 1);  // 400120e4 addu / 400120f8 addiu
    const std::int64_t scaY1 = static_cast<std::int32_t>(y + h - 1);  // 400120e8 addu / 400120f4 addiu
    const std::uint64_t scissorVal =
        static_cast<std::uint64_t>(static_cast<std::int64_t>(x))            // 40012120 or t2,a1,t2
        | (static_cast<std::uint64_t>(scaX1) << 16)                         // 40012100 dsll
        | (static_cast<std::uint64_t>(static_cast<std::int64_t>(y)) << 32)  // 4001210c dsll32
        | (static_cast<std::uint64_t>(scaY1) << 48);                        // 40012108 dsll32

    p->scissor1 = scissorVal;    // 40012138
    p->xyOffset1Addr = 24;       // 4001213c XYOFFSET_1
    p->xyOffset2Addr = 25;       // 40012140 XYOFFSET_2
    p->xyOffset1 = xyOffsetVal;  // 40012144
    p->scissor1Addr = 64;        // 40012148 SCISSOR_1
    p->scissor2Addr = 65;        // 4001214c SCISSOR_2
    p->viewX = x;                // 40012150
    p->viewY = y;                // 40012154
    p->viewW = w;                // 40012158
    p->viewH = h;                // 4001215c
    p->xyOffset2 = xyOffsetVal;  // 40012160
    p->scissor2 = scissorVal;    // 40012168 (jr ra delay slot)
}

// Exact port of iosSetDCViewPortCenter (PREVIEW KERNEL 0x40012170) -- THIRTY-THREE instructions,
// UPGRADED: mods -- iosSetDCViewPortCenter is hookable
inline void iosSetDCViewPortCenter(int32_t dc, int32_t x, int32_t y, int32_t w, int32_t h, int32_t ofsx, int32_t ofsy) {
    AOM_MOD_HOOK(iosSetDCViewPortCenter, dc, x, y, w, h, ofsx, ofsy);
    IosDC* const p = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(dc));

    // 40012178..400121AC: XYOFFSET value, OFX in the low half, OFY in the high half.
    const std::int32_t ofxRaw = static_cast<std::int32_t>((ofsx + 2048) * 16);  // 40012184 / 400121a0
    const std::int32_t ofyRaw = static_cast<std::int32_t>((ofsy + 2048) * 16);  // 40012178 / 4001218c
    const std::uint64_t xyOffsetVal =
        (static_cast<std::uint64_t>(static_cast<std::int64_t>(ofyRaw)) << 32)  // 400121a4 dsll32
        | static_cast<std::uint64_t>(static_cast<std::int64_t>(ofxRaw));       // 400121ac or

    // 40012170..400121B0: SCISSOR value -- SCAX0 = x, SCAX1 = x+w-1, SCAY0 = y, SCAY1 = y+h-1.
    const std::int64_t scaX1 = static_cast<std::int32_t>(x + w - 1);  // 40012170 addu / 40012180 addiu
    const std::int64_t scaY1 = static_cast<std::int32_t>(y + h - 1);  // 40012174 addu / 4001217c addiu
    const std::uint64_t scissorVal =
        static_cast<std::uint64_t>(static_cast<std::int64_t>(x))            // 400121a8 or t3,a1,t3
        | (static_cast<std::uint64_t>(scaX1) << 16)                         // 40012188 dsll
        | (static_cast<std::uint64_t>(static_cast<std::int64_t>(y)) << 32)  // 40012194 dsll32
        | (static_cast<std::uint64_t>(scaY1) << 48);                        // 40012190 dsll32

    p->scissor1 = scissorVal;    // 400121c0
    p->xyOffset1Addr = 24;       // 400121c4 XYOFFSET_1
    p->xyOffset2Addr = 25;       // 400121c8 XYOFFSET_2
    p->xyOffset1 = xyOffsetVal;  // 400121cc
    p->scissor1Addr = 64;        // 400121d0 SCISSOR_1
    p->scissor2Addr = 65;        // 400121d4 SCISSOR_2
    p->viewX = x;                // 400121d8
    p->viewY = y;                // 400121dc
    p->viewW = w;                // 400121e0
    p->viewH = h;                // 400121e4
    p->xyOffset2 = xyOffsetVal;  // 400121e8
    p->scissor2 = scissorVal;    // 400121f0 (jr ra delay slot)
}

// Exact port of iosSetDCWithClear (PREVIEW KERNEL 0x40012450) -- TWENTY-THREE instructions,
// UPGRADED: mods -- iosSetDCWithClear is hookable
inline void iosSetDCWithClear(int32_t dc, int32_t chainSub) {
    AOM_MOD_HOOK(iosSetDCWithClear, dc, chainSub);
    iosDlChainTailCurrent(dc);  // 40012464 / 40012468
    const IosDC* const p = ::kernel::ps2mem::ps2ptr<const IosDC>(static_cast<std::uint32_t>(dc));
    if ((p->flagsLo & 1) != 0 && chainSub != 0) {
        iosDlChainTailCurrent(dc + 0xD0);  // 40012480 / 40012490
    }
}

// Exact port of iosSetRootDC (PREVIEW KERNEL 0x400122F8)
// UPGRADED: mods -- iosSetRootDC is hookable
inline void iosSetRootDC() {
    AOM_MOD_HOOK(iosSetRootDC);
    iosDlChainTailCurrent(::rootDC());
}

}  // namespace kernel
