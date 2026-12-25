#pragma once

#include "../kernel_decls.h"
#include "ios_dc_struct.h"
#include "gs_hw_fields.h"

namespace kernel {
// Exact port of gsReglist (PREVIEW KERNEL 0x40018138) -- TWO instructions (`jr ra`/`nop`), and
// UPGRADED: mods -- gsReglist is hookable
inline void gsReglist() {
    AOM_MOD_HOOK(gsReglist);
}

// Exact port of iosGsInitDC (PREVIEW KERNEL 0x40015938) -- FIFTEEN instructions, extent
// UPGRADED: mods -- iosGsInitDC is hookable
inline void iosGsInitDC() {
    AOM_MOD_HOOK(iosGsInitDC);
    const int32_t base = screenDCArray();
    iosResetDC(base + 400 * iosDlGetWorkBufId());  // 0x190 stride; 4001596c tail call
}

// Exact port of iosSetClearColor (RETAIL KERNEL 0x40016268)
// UPGRADED: mods -- iosSetClearColor is hookable
inline void iosSetClearColor(int32_t r, int32_t g, int32_t b) {
    AOM_MOD_HOOK(iosSetClearColor, r, g, b);
    const int32_t bufId = iosDlGetWorkBufId();
    // .bss 0x40039440 + 0x1F098: the DC base; .data 0x40035280: the three components as words.
    const std::int32_t base = screenDCArray();
    std::int32_t* rgb = &screenClearColor();
    IosDC* const dc = ::kernel::ps2mem::ps2ptr<IosDC>(static_cast<std::uint32_t>(base + 400 * bufId));
    rgb[0] = r;
    rgb[1] = g;
    rgb[2] = b;
    if ((dc->flagsLo & 1) == 0)
        return;

    // G and B go back through the DC bytes; A is forced to 0x80 and Q to 1.0f (0x3F800000).
    dc->clearR = static_cast<std::uint8_t>(rgb[0]);
    dc->clearG = static_cast<std::uint8_t>(rgb[1]);
    dc->clearB = static_cast<std::uint8_t>(rgb[2]);
    dc->clearA = 0x80;
    dc->clearRgbaq = static_cast<std::uint64_t>(rgb[0] & 0xFF) |
                     (static_cast<std::uint64_t>(dc->clearG) << gsp1::RGBAQ_G_SHIFT) |
                     (static_cast<std::uint64_t>(dc->clearB) << gsp1::RGBAQ_B_SHIFT) |
                     (0x80ull << gsp1::RGBAQ_A_SHIFT) | (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);
}

// UNRECOVERABLE: nothing in the preview image fixes these two functions' host shape, because
// preview does not contain them.  Choice (and it IS a choice): value-returning, because the
// retail pointer form would hand out a writable alias of GSState that could not propagate back
// to the PS2 cell.  Tie-breaker: 0 call sites today, so no caller constrains it.
// ⚠ THE BANNERS BELOW SIT OVER A DELIBERATE SHAPE DEVIATION -- read this line with them.  Both
// retail bodies are POINTER accessors and both hosts are VALUE getters; the UNRECOVERABLE note
// above records that as a choice with its tie-breaker, and the anchors exist so the rows are
// visible to a banner-keyed audit, NOT to certify a byte-for-byte match.  Reloc-confirmed cells
// (retail KERNEL.XFF, sym.sect=5, symBase 0x40034CD0, LO16 addends 0x608/0x60C; no HI16 carry):
//   getCRTCoffsetU -> 0x400352D8      getCRTCoffsetV -> 0x400352DC

// Exact port of getCRTCoffsetU (RETAIL KERNEL 0x40016540) -- value form, see the line above.
// UPGRADED: mods -- getCRTCoffsetU is hookable
inline int32_t getCRTCoffsetU() {
    AOM_MOD_HOOK(getCRTCoffsetU);
    return getGSState().screenOffsetX;
}

// Exact port of getCRTCoffsetV (RETAIL KERNEL 0x40016550) -- value form, see the line above.
// UPGRADED: mods -- getCRTCoffsetV is hookable
inline int32_t getCRTCoffsetV() {
    AOM_MOD_HOOK(getCRTCoffsetV);
    return getGSState().screenOffsetY;
}

// Exact port of getDispBufferAddressFBP (RETAIL KERNEL 0x40015A30)
// UPGRADED: mods -- getDispBufferAddressFBP is hookable
inline int32_t getDispBufferAddressFBP() {
    AOM_MOD_HOOK(getDispBufferAddressFBP);
    return 0;
}

// Exact port of getDispBufferAddressTBP (RETAIL KERNEL 0x40015A28)
// UPGRADED: mods -- getDispBufferAddressTBP is hookable
inline int32_t getDispBufferAddressTBP() {
    AOM_MOD_HOOK(getDispBufferAddressTBP);
    return 0;
}

// Exact port of getDispScreenHeight (RETAIL KERNEL 0x40015968) -- reads d+0x04.
// UPGRADED: mods -- getDispScreenHeight is hookable
inline int32_t getDispScreenHeight() {
    AOM_MOD_HOOK(getDispScreenHeight);
    return getGSState().dispHeight;
}

// Exact port of getDispScreenWidth (RETAIL KERNEL 0x40015958) -- reads d+0x00.
// UPGRADED: mods -- getDispScreenWidth is hookable
inline int32_t getDispScreenWidth() {
    AOM_MOD_HOOK(getDispScreenWidth);
    return getGSState().dispWidth;
}

// Exact port of getDrawBufferAddressFBP (RETAIL KERNEL 0x40015A68)
// UPGRADED: mods -- getDrawBufferAddressFBP is hookable
inline int32_t getDrawBufferAddressFBP() {
    AOM_MOD_HOOK(getDrawBufferAddressFBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult1
    return (disp >> 11) + (draw >> 11);
}

// Exact port of getDrawBufferAddressTBP (RETAIL KERNEL 0x40015A38)
// UPGRADED: mods -- getDrawBufferAddressTBP is hookable
// Byte-identical to the FBP twin
// above except that both shifts are 6 (GS block) rather than 11 (GS page).
inline int32_t getDrawBufferAddressTBP() {
    AOM_MOD_HOOK(getDrawBufferAddressTBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult1
    return (disp >> 6) + (draw >> 6);
}

// Exact port of getDrawScreenHeight (RETAIL KERNEL 0x40015988) -- reads d+0x0C.
// UPGRADED: mods -- getDrawScreenHeight is hookable
inline int32_t getDrawScreenHeight() {
    AOM_MOD_HOOK(getDrawScreenHeight);
    return getGSState().screenHeight;
}

// Exact port of getDrawScreenWidth (RETAIL KERNEL 0x40015978) -- reads d+0x08.
// UPGRADED: mods -- getDrawScreenWidth is hookable
inline int32_t getDrawScreenWidth() {
    AOM_MOD_HOOK(getDrawScreenWidth);
    return getGSState().screenWidth;
}

// Exact port of getFrameBufferSize (RETAIL KERNEL 0x40015998)
// UPGRADED: mods -- getFrameBufferSize is hookable
// PORTED 2026-09-04; it had been an
inline int32_t getFrameBufferSize() {
    AOM_MOD_HOOK(getFrameBufferSize);
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult1
    return disp + (draw << 1);
}

// Exact port of getFrameBufferSizeFBP (RETAIL KERNEL 0x400159C8)
// UPGRADED: mods -- getFrameBufferSizeFBP is hookable
inline int32_t getFrameBufferSizeFBP() {
    AOM_MOD_HOOK(getFrameBufferSizeFBP);
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult1
    return (disp + (draw << 1)) >> 11;
}

// Exact port of getFrameBufferSizeTBP (RETAIL KERNEL 0x400159F8)
// UPGRADED: mods -- getFrameBufferSizeTBP is hookable
// Byte-identical to the FBP twin
// above except for the final `sra v0,v0,6`.
inline int32_t getFrameBufferSizeTBP() {
    AOM_MOD_HOOK(getFrameBufferSizeTBP);
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult1
    return (disp + (draw << 1)) >> 6;
}

// Exact port of getProgressiveMode (RETAIL KERNEL 0x40015B78) -- value form, see the line above.
// UPGRADED: mods -- getProgressiveMode is hookable
// and carry an explicit UNRECOVERABLE: note recording the value-returning choice and its
// tie-breaker.  This one made the same choice silently, which is the defect.)
// UNRECOVERABLE: nothing in the preview image fixes this function's host shape, because
// preview does not contain it at all (see the PROVENANCE block above -- getProgressiveMode is
// retail-only, inserted between getAntiAlias and iosResetGraph, which are +0x10 adjacent in
// preview).  Choice (and it IS a choice): keep the value-returning form, for the same reason
// getCRTCoffsetU/V did -- a pointer into GSState would be a writable alias that could not
// propagate back to the PS2 cell.  Tie-breaker: every existing host call site reads a value.
inline int32_t getProgressiveMode() {
    AOM_MOD_HOOK(getProgressiveMode);
    return getGSState().progressive ? 1 : 0;
}

// Exact port of getTextureAreaAddressFBP (RETAIL KERNEL 0x40015B10)
// UPGRADED: mods -- getTextureAreaAddressFBP is hookable
inline int32_t getTextureAreaAddressFBP() {
    AOM_MOD_HOOK(getTextureAreaAddressFBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult1
    const int32_t d = draw >> 11;
    return (disp >> 11) + d + d;  // addu twice -- see above
}

// Exact port of getTextureAreaAddressTBP (RETAIL KERNEL 0x40015AD8)
// UPGRADED: mods -- getTextureAreaAddressTBP is hookable
// Byte-identical to the FBP twin
// above except for the two `sra ...,6`, and it carries the SAME doubled add at 0x40015B08.
inline int32_t getTextureAreaAddressTBP() {
    AOM_MOD_HOOK(getTextureAreaAddressTBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;      // mult
    const int32_t draw = getGSState().screenWidth * getGSState().screenHeight;  // mult1
    const int32_t d = draw >> 6;
    return (disp >> 6) + d + d;  // addu twice -- see above
}

// Exact port of getZBufferAddressFBP (RETAIL KERNEL 0x40015AB8)
// UPGRADED: mods -- getZBufferAddressFBP is hookable
// The shortest of the run: it reads
inline int32_t getZBufferAddressFBP() {
    AOM_MOD_HOOK(getZBufferAddressFBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;  // mult
    return disp >> 11;
}

// Exact port of getZBufferAddressTBP (RETAIL KERNEL 0x40015A98)
// UPGRADED: mods -- getZBufferAddressTBP is hookable
// Same three working instructions as
// the FBP twin above with `sra v0,v0,6`.
inline int32_t getZBufferAddressTBP() {
    AOM_MOD_HOOK(getZBufferAddressTBP);
    const int32_t disp = getGSState().dispWidth * getGSState().dispHeight;  // mult
    return disp >> 6;
}

namespace platform {
// Exact port of set_nowloadingflag (RETAIL KERNEL 0x40016A10)
// UPGRADED: mods -- set_nowloadingflag is hookable
inline void set_nowloadingflag(int flag) {
    AOM_MOD_HOOK(set_nowloadingflag, flag);
    auto& kp = getKernelPlatform();

    const int32_t cur = kp.nowLoadingFlag;
    if (cur != 1 && flag != 0) {
        // 40016a74..40016a94: lazily allocate the block the first time through.
        if (kp.nowLoadingVerts == nullptr) {
            // 40016a80/84 a0 = rootPtn ; 40016a7c a1 = 512 ; 40016a8c a2 = 16
            kp.nowLoadingVerts = static_cast<int32_t*>(iosMallocAlign(::kernel::rootPtn, 512, 16));
        }
        // 40016a90 reloads the same cell; 40016a98 `bnel a0,zero` stores the argument and leaves.
        if (cur != 0) {
            kp.nowLoadingFlag = flag;  // 40016a9c sw s5,21264(s6)
            return;
        }

        // 40016aa0..40016ad4: the five single-precision constants held in f21..f25.
        const float kPi = 3.14159274f;  // 40016aa0/a4 lui 0x4049 / ori 0x0fda -> f25
        const float kInv16 = 0.0625f;   // 40016ab0    lui 0x3d80              -> f24
        const float kHalf = 0.5f;       // 40016abc    lui 0x3f00              -> f23
        const float k20 = 20.0f;        // 40016ac4    lui 0x41a0              -> f22
        const float k16 = 16.0f;        // 40016acc    lui 0x4180              -> f21

        for (int32_t i = 0; i < 16; ++i) {  // 40016ad8 loop head, 40016bb4 bne a0,zero
            // 40016ad8/adc mtc1 s3,f20 + cvt.s.w ; 40016ae4 sll s2,s3,5 -> the entry byte offset.
            const int32_t byteOff = i << 5;
            float angle = static_cast<float>(i);
            const int32_t drawW0 = getDrawScreenWidth();  // 40016ae0 jal, result -> s0
            angle = angle * kPi;                          // 40016af0 mul.s f20,f20,f25
            angle = angle + angle;                        // 40016af4 add.s f20,f20,f20
            angle = angle * kInv16;                       // 40016af8 mul.s f20,f20,f24

            const float c = iosGetCosf(angle);  // 40016afc jal, f12 = angle
            int32_t* entry =
                reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(kp.nowLoadingVerts) + byteOff);  // 40016b04/14

            float x = static_cast<float>(drawW0);  // 40016b08/0c mtc1 + cvt.s.w
            const float cx = c * k20;
            x = x * kHalf;
            x = x - k20;
            x = x - k16;
            x = x + cx;
            x = x * k16;
            entry[0] = static_cast<int32_t>(x);    // 40016b2c cvt.w.s / 40016b30 swc1

            const int32_t drawH = getDrawScreenHeight();  // 40016b34 jal, result -> s1
            float s = iosGetSinf(angle);                  // 40016b40 jal, f12 = angle (40016b3c)
            const int32_t dispW = getDispScreenWidth();   // 40016b48 jal, result -> s0
            const int32_t drawW1 = getDrawScreenWidth();  // 40016b50 jal, result -> v0

            s = s * k20;                                        // 40016b58 mul.s f20,f20,f22
            float y = static_cast<float>(drawH);                // 40016b6c/70 mtc1 + cvt.s.w
            s = s * static_cast<float>(dispW);
            y = y * kHalf;
            s = ::vu0::ps2_div(s, static_cast<float>(drawW1));
            y = y - k20;
            y = y - k16;
            y = y + s;
            y = y * k16;
            entry[1] = static_cast<int32_t>(y);                 // 40016ba4 cvt.w.s / 40016ba8 swc1 +4

            // 40016bb8 `sw zero,16(s2)` sits in the loop branch's delay slot, so it runs on
            // every iteration including the last (s2 was re-based to the entry at 40016bb0).
            entry[4] = 0;
        }

        kp.nowLoadingPhase = 0;    // 40016bc0 sw zero,21272(v0)
        kp.nowLoadingFlag = flag;  // 40016bc8 sw s5,21264(s6)
        return;
    }

    // 40016bd0: reached when the cell already reads 1, or when the argument is 0.
    const int32_t v = kp.nowLoadingFlag;  // 40016bd0 lw v0,0(v1)
    if (v == 0)
        return;  // 40016bd4 beq v0,zero
    if (flag != 0) {
        // 40016bdc `bnel s5,zero` -> 40016bf0 with v0 = -1 from its delay slot; the `beql`
        // there stores 0 when the argument IS -1 and otherwise falls through to the epilogue.
        if (flag == -1)
            kp.nowLoadingFlag = 0;  // 40016bf4 sw zero,0(v1)
        return;
    }
    kp.nowLoadingFlag = v + 1;  // 40016be4/ec addiu + sw
}

// Exact port of drawNowLoadingIndicator (RETAIL KERNEL 0x40016620), unnamed FUN_40016620
// Name invented: not in the binary
// UPGRADED: mods -- drawNowLoadingIndicator is hookable
inline void drawNowLoadingIndicator() {
    AOM_MOD_HOOK(drawNowLoadingIndicator);
    using namespace ::vu0;
    auto& kp = getKernelPlatform();

    float step = ps2_fmul(iosGetSecondFromTCount(iosGetTCount() - kp.nowLoadingTCount), 30.0f);  // 40016648..6c
    if (3.0f < step || step < 0.0f)
        step = 0.0f;                       // 4001668c
    kp.nowLoadingTCount = iosGetTCount();  // 40016690 / 4001669c sd

    bool fadeIn = true;
    if (kp.nowLoadingFlag >= 2 && kp.nowLoadingVerts != nullptr) {  // 400166a8 / 400166bc
        kp.nowLoadingAlpha -= 4;                                    // 400166cc / 400166d4
        if (kp.nowLoadingAlpha <= 0) {
            kp.nowLoadingAlpha = 0;  // 400166fc
            kp.nowLoadingFlag = 0;   // 40016700
            return;
        }
        fadeIn = false;
    }
    if (fadeIn && kp.nowLoadingFlag != 0) {  // 40016714
        kp.nowLoadingAlpha += 4;             // 40016724
        if (kp.nowLoadingAlpha >= 128)
            kp.nowLoadingAlpha = 128;  // 40016738
    }
    if (kp.nowLoadingFlag != 0) {
        {
            const float before = kp.nowLoadingPhase;
            const float after = ps2_fadd(before, step);  // 40016750
            int32_t next = ps2_cvt_w_s(before) + 1;      // 40016754 / 40016764
            kp.nowLoadingPhase = after;                  // 40016770 (delay slot)
            if (ps2_cvt_w_s(after) >= next) {
                uint8_t* const verts = reinterpret_cast<uint8_t*>(kp.nowLoadingVerts);
                do {
                    for (int32_t j = 0; j < 16; ++j) {  // 40016790..c0
                        int32_t* const glow = reinterpret_cast<int32_t*>(verts + j * 32 + 16);
                        *glow -= 16;
                        if (*glow <= 0)
                            *glow = 0;
                    }
                    int32_t lit = next;
                    if (lit >= 16) {
                        do
                            lit -= 16;  // 400167d4 / 400167f0
                        while (lit >= 16);
                    }
                    ++next;                                                    // 400167fc
                    *reinterpret_cast<int32_t*>(verts + lit * 32 + 16) = 255;  // 40016804
                } while (ps2_cvt_w_s(kp.nowLoadingPhase) >= next);  // 40016808..18
            }
            if (16.0f <= kp.nowLoadingPhase) {  // 40016830
                float p = ps2_fsub(kp.nowLoadingPhase, 16.0f);
                while (16.0f <= p)
                    p = ps2_fsub(p, 16.0f);
                kp.nowLoadingPhase = p;  // 4001685c
            }
        }
    }
    iosDlPushLayer(31);  // 40016864
    gsRegBegin();        // 4001686c
    gsReg(::kernel::gsp1::R_ALPHA_1,
          (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
              (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
              (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // ALPHA_1, 40016880
    gsReg(::kernel::gsp1::R_TEST_1, 0x31001);                                // TEST_1, 40016890
    gsReg(::kernel::gsp1::R_FBA_1, 0);                                       // 400168a8
    gsReg(::kernel::gsp1::R_PRIM, 0x49);                                     // PRIM, 400168b8
    const int64_t z = 0x00FFFFFF00000000LL;                                  // 4001689c..a4 s3
    const uint8_t* const verts = reinterpret_cast<const uint8_t*>(kp.nowLoadingVerts);
    for (int32_t i = 0; i < 16; ++i) {  // 400168d0..c4
        const int32_t* const e = reinterpret_cast<const int32_t*>(verts + i * 32);
        const int64_t glow = e[4];
        const int64_t rgbaq = glow | (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | ((glow << 16) | (glow << 8)) |
                              (static_cast<int64_t>(kp.nowLoadingAlpha) << 24);
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);  // RGBAQ, 40016908
        auto xy = [&](int32_t dx, int32_t dy) {
            const int64_t x = static_cast<int32_t>(static_cast<uint32_t>(e[0]) + static_cast<uint32_t>(dx));
            const int64_t y = static_cast<int32_t>(static_cast<uint32_t>(e[1]) + static_cast<uint32_t>(dy));
            return x | static_cast<int64_t>(static_cast<uint64_t>(y) << 16) | z;
        };
        gsReg(::kernel::gsp1::R_XYZ2, xy(0x7FF0, 0x8000));  // XYZ2, 40016934
        gsReg(::kernel::gsp1::R_XYZ2, xy(0x8010, 0x8000));  // 40016960
        gsReg(::kernel::gsp1::R_XYZ2, xy(0x8000, 0x7FF0));  // 4001698c
        gsReg(::kernel::gsp1::R_XYZ2, xy(0x8000, 0x8010));  // 400169b8
    }
    gsReg(::kernel::gsp1::R_TEST_1, 0x5164D);  // TEST_1, 400169d4
    gsRegEnd();                                // 400169dc
    iosDlPopLayer();                           // 40016a08 j
}
}  // namespace platform

}  // namespace kernel
