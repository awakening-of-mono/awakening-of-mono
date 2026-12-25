#pragma once

#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of bgEnd (RETAIL MANAGER 0x40209B20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40209A90 -- draw size, source record on the draw buffer, scratch at the frame-buffer end
// UPGRADED: mods -- bgEnd is hookable
inline void bgEnd() {
    AOM_MOD_HOOK(bgEnd);
    using ::kernel::getDrawScreenWidth;
    using ::kernel::getDrawScreenHeight;
    using ::kernel::gsReg;
    using ::kernel::gsRegBegin;
    using ::kernel::gsRegEnd;
    using ::kernel::iosDlPushLayer;
    using ::kernel::iosDlPopLayer;
    using ::kernel::iosSetRootDC;
    using ::kernel::spriteNoTexFast;
    using ::kernel::spriteTexFastDraw;

    // Stack frame locals (sp-224, addresses relative to NEW sp)
    alignas(16) std::int32_t sp0[14];
    alignas(16) std::int32_t sp40[16];
    alignas(16) std::int32_t sp80[4];
    alignas(16) std::int32_t sp90[4];
    alignas(16) std::int32_t spA0[4];

    // 40059aac/ab4: First screen dimension query
    int32_t screenW = getDrawScreenWidth();
    int32_t screenH = getDrawScreenHeight();

    // sp+64..+72: the draw buffer as the source record {psm 0, fbp, tbp}.
    sp40[0] = 0;
    sp40[1] = ::kernel::getDrawBufferAddressFBP();
    sp40[2] = ::kernel::getDrawBufferAddressTBP();

    // 40059ad0-40059afc: Find power-of-2 >= s4 (width)
    // Loop: a4=0, a6=1; while ((1<<a4) < s4 && a4 < 11) a4++
    int32_t widthLog2 = -1;  // default if width >= 1024
    for (int32_t log2W = 0; log2W < 11; ++log2W) {
        if ((1 << log2W) >= screenW) {
            widthLog2 = log2W;
            break;
        }
    }
    sp40[3] = widthLog2;  // 40059b00 sw a5,76(sp)

    // 40059b04-40059b34: Find power-of-2 >= s3 (height)
    int32_t heightLog2 = -1;  // default if height >= 1024
    for (int32_t log2H = 0; log2H < 11; ++log2H) {
        if ((1 << log2H) >= screenH) {
            heightLog2 = log2H;
            break;
        }
    }
    sp40[4] = heightLog2;  // 40059b38 sw a5,80(sp)
    sp40[5] = screenW;     // 40059b3c sw s4,84(sp)
    sp40[6] = screenH;     // 40059b40 sw s3,88(sp)
    sp40[7] = 0;           // 40059b48 sw zero,92(sp)

    // The 256x256 scratch record at the end of the frame buffer.
    sp40[8] = ::kernel::getFrameBufferSizeFBP();
    sp40[9] = ::kernel::getFrameBufferSizeTBP();
    sp40[11] = 8;
    sp40[13] = 256;
    sp40[10] = 8;
    sp40[12] = 256;

    // 40059b88-40059bc0: Load global data from 0x40315630
    // lui v1,0x4031 + addiu v1,v1,22064 = 0x40315630
    const uint8_t* globals =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::bgEndRgba));
    uint64_t g0, g8;
    std::memcpy(&g0, globals + 0, 8);  // 40059bbc ld v0,0(v1)
    std::memcpy(&g8, globals + 8, 8);  // 40059ba8 ld a3,8(v1)

    // 40059bc4-40059c3c: Copy 56 bytes from sp+64 to sp+0 via unaligned loads/stores
    // This is a memcpy(sp+0, sp+64, 56) expressed as ldl/ldr/sdl/sdr pairs
    std::memcpy(sp0, sp40, 56);

    // Doubleword stores: sp+64..79 becomes the copy's RGBA quad, 0x40315630 = (128,128,128,128).
    std::memcpy(&sp40[2], &g8, 8);  // 40059c34 sd a3,72(sp)
    std::memcpy(sp40, &g0, 8);      // 40059c3c sd v0,64(sp)

    // 40059c38: memset(sp+80, 0, 16) — zero sp+80..+95
    std::memset(&sp40[4], 0, 16);  // jal 0x401283d0

    sp40[7] = 128;  // 40059c48 sw v0,92(sp)

    // 40059c48-40059c50: iosDlPushLayer(1)
    iosDlPushLayer(1);  // 40059c48 jal 0x40013220, a4=1

    // 40059c50-40059c78: gsRegBegin() + first gsReg pair
    gsRegBegin();  // 40059c50 jal 0x40015fc8

    // 40059c58-40059c68: gsReg(0x42, 0x0000008000000044)
    int64_t reg42 = (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                    (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT);  // 40059c58-c60: a5 = 128 << 32 | 0x44
    gsReg(::kernel::gsp1::R_ALPHA_1, reg42);                                      // 40059c64 jal 0x400180e0, a4=0x42

    // 40059c6c-40059c78: gsReg(0x47, 0x00031001)
    gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);  // 40059c74 jal, a5 = 0x00031001

    // 40059c7c-40059d24: Complex register calculations from stack data
    // Load sp+20,24,52,48,28,32 and build packed register values
    const int32_t sp5 = sp0[5];    // sp+20
    const int32_t sp6 = sp0[6];    // sp+24
    const int32_t sp13 = sp0[13];  // sp+52
    const int32_t sp12 = sp0[12];  // sp+48
    const int32_t sp7 = sp0[7];    // sp+28
    const int32_t sp8 = sp0[8];    // sp+32

    // 40059c88-40059cb0: Build 64-bit values from stack locals
    // This complex sequence builds GS register values from screen dimensions
    int32_t fbOfsX = FBOfs()[0];  // 40059c90 lw t0,0(v1)
    int32_t fbOfsY = FBOfs()[1];  // 40059c88 lw t1,4(v1)

    int32_t a5_calc = sp5 << 4;  // 40059c94 sll a5,sp5,4
    int32_t v2_calc = sp6 << 4;  // 40059ca4 sll v0,sp6,4

    sp90[0] = fbOfsX;   // 40059c9c sw t0,144(sp)
    sp90[1] = fbOfsY;   // 40059ca0 sw t1,148(sp)
    sp90[2] = a5_calc;  // 40059ca8 sw a5,152(sp)
    sp90[3] = v2_calc;  // 40059cb0 sw v0,156(sp)

    uint64_t packed1, packed2;
    std::memcpy(&packed1, sp90, 8);
    std::memcpy(&packed2, &sp90[2], 8);
    std::memcpy(sp80, &packed1, 8);  // the copy's UV quad
    std::memcpy(&sp80[2], &packed2, 8);

    // 40059cc8-40059d20: More calculations
    int32_t v2_shl3 = sp13 << 3;
    int32_t a7_shl3 = sp12 << 3;
    fbOfsY -= v2_shl3;
    fbOfsX -= a7_shl3;

    int32_t fbWidth64 = sp12 >> 6;                               // 40059cd8 sra a2,v1,6
    fbWidth64 &= 0x3F;                                           // 40059cf0 andi a2,a2,0x003f
    int64_t a6_shifted = static_cast<int64_t>(fbWidth64) << 16;  // 40059cf8 dsll a2,a2,16

    int32_t v2_masked = sp7 & 0x0F;                              // 40059d00 andi v0,v0,0x000f
    int64_t v2_shifted = static_cast<int64_t>(v2_masked) << 24;  // 40059d08 dsll v0,v0,24

    int32_t a5_reg = sp8;                                    // 40059d04 lw a5,32(sp)
    int64_t a5_combined = a5_reg | a6_shifted | v2_shifted;  // 40059d14/18

    spA0[0] = fbOfsX;     // 40059ce8 sw t0,160(sp)
    spA0[1] = fbOfsY;     // 40059cec sw t1,164(sp)
    spA0[3] = sp13 << 4;  // 40059cf4 sw a5,172(sp)
    spA0[2] = sp12 << 4;  // 40059cfc sw v1,168(sp)

    uint64_t a7_ld, v3_ld;
    std::memcpy(&a7_ld, spA0, 8);
    std::memcpy(&v3_ld, &spA0[2], 8);
    std::memcpy(sp90, &a7_ld, 8);  // the copy's destination
    std::memcpy(&sp90[2], &v3_ld, 8);

    // 40059d20: gsReg(0x4C, a5_combined)
    gsReg(::kernel::gsp1::R_FRAME_1, a5_combined);  // 40059d20 jal 0x400180e0, a4=0x4C

    // 40059d28-40059d88: More gsReg calls with calculated values
    const int32_t sp13_again = sp0[13];
    const int32_t sp12_again = sp0[12];

    // 40059d38-40059d68: Centered coordinate calculation
    int32_t v2_rshift = static_cast<uint32_t>(sp13_again) >> 31;                             // 40059d38 srl v0,a5,31
    int32_t v3_rshift = static_cast<uint32_t>(sp12_again) >> 31;                             // 40059d3c srl v1,a2,31
    int32_t a5_centered = (sp13_again + v2_rshift) >> 1;                                     // 40059d40/48
    int32_t a6_centered = (sp12_again + v3_rshift) >> 1;                                     // 40059d44/4c
    a5_centered = 2048 - a5_centered;                                                        // 40059d50 subu
    a5_centered <<= 4;                                                                       // 40059d54 sll a5,a5,4
    int32_t a7_calc = 2048 - a6_centered;                                                    // 40059d58 subu
    a7_calc <<= 4;                                                                           // 40059d5c sll a3,a3,4
    int64_t a5_final = (static_cast<int64_t>(a5_centered) << 32) | (a7_calc & 0xFFFFFFFFu);  // 40059d60/68

    gsReg(::kernel::gsp1::R_XYOFFSET_1, a5_final);  // 40059d64 jal 0x400180e0, a4=0x18

    // 40059d6c-40059d8c: gsReg(0x40, bounds)
    int32_t scissorX1 = sp12_again - 1;  // 40059d78 addiu v0,v0,-1
    int32_t scissorY1 = sp13_again - 1;  // 40059d7c addiu a5,a5,-1
    int64_t bounds =
        (static_cast<int64_t>(scissorX1) << 16) | ((static_cast<int64_t>(scissorY1) << 16) << 32);  // 40059d80/84
    gsReg(::kernel::gsp1::R_SCISSOR_1, bounds);  // 40059d88 jal 0x400180e0, a4=0x40

    // 40059d90-40059dc0: First spriteNoTexFast call
    // Loads: sp+48,52 -> a6,a7; negated/shifted for coordinates
    const int32_t a6_sprite = sp0[12];
    const int32_t a7_sprite = sp0[13];
    int32_t a4_neg = -(a6_sprite);
    int32_t a5_neg = -(a7_sprite);
    int32_t a6_shl4 = a6_sprite << 4;
    int32_t a7_shl4 = a7_sprite << 4;
    a4_neg <<= 3;
    a5_neg <<= 3;

    // 40059d90/db4: t0 = 0x00FFFFFF (color stored as z), 40059d98: t1 = sp+80, 40059da0: t2 = 0
    const int32_t color1 = 0x00FFFFFF;  // 40059d90 lui + 40059db4 ori
    spriteNoTexFast(a4_neg, a5_neg, a6_shl4, a7_shl4, color1, reinterpret_cast<const int32_t*>(&sp40[4]),
                    0);  // 40059dbc jal 0x400176f0

    // 40059dc4-40059e0c: Build register value and call gsReg(6, ...)
    int32_t t8_val = 0x8000;                                  // 40059dc4 ori t0,zero,0x8000
    int64_t t8_shifted = static_cast<int64_t>(t8_val) << 19;  // 40059dc8 dsll t0,t0,19

    int32_t a7_sp3 = sp0[3];                                 // 40059dcc lw a3,12(sp)
    int32_t a6_sp0 = sp0[0];                                 // 40059dd4 lw a2,0(sp)
    int32_t a5_sp5 = sp0[5];                                 // 40059dd8 lw a5,20(sp)
    int64_t a7_shft26 = static_cast<int64_t>(a7_sp3) << 26;
    int32_t v2_sp2 = sp0[2];
    int64_t a6_shft20 = static_cast<int64_t>(a6_sp0) << 20;
    int32_t v3_sp4 = sp0[4];
    int64_t a5_shft6 = static_cast<int64_t>(a5_sp5) >> 6;    // 40059dec dsra a5,a5,6
    int64_t a7_combined = a7_shft26 | a6_shft20;             // 40059df0 or a3,a3,a2
    int64_t v2_combined = v2_sp2 | t8_shifted;               // 40059df4 or v0,v0,t0
    int64_t v3_shft30 = static_cast<int64_t>(v3_sp4) << 30;  // 40059df8 dsll v1,v1,30
    int64_t a5_shft14 = a5_shft6 << 14;                      // 40059dfc dsll a5,a5,14
    int64_t v2_final = v2_combined | a7_combined;            // 40059e00 or v0,v0,a3
    int64_t a5_final2 = a5_shft14 | v3_shft30;               // 40059e04 or a5,a5,v1
    int64_t reg6_val = v2_final | a5_final2;                 // 40059e0c or a5,v0,a1

    gsReg(::kernel::gsp1::R_TEX0_1, reg6_val);  // 40059e08 jal 0x400180e0, a4=6

    // 40059e10-40059e34: spriteTexFastDraw call
    // Load sp+144,148,152,156 -> a4,a5,a6,a7
    const int32_t a4_tex = sp90[0];
    const int32_t a5_tex = sp90[1];
    const int32_t a6_tex = sp90[2];
    const int32_t a7_tex = sp90[3];

    // spriteTexFastDraw(x, y, w, h, color, buf1=sp+128, buf2=sp+64, t3=0)
    spriteTexFastDraw(a4_tex, a5_tex, a6_tex, a7_tex, 0x00FFFFFF, reinterpret_cast<uint8_t*>(sp80),
                      reinterpret_cast<uint8_t*>(sp40), 0);  // 40059e30 jal 0x40017b28

    // 40059e38-40059e48: gsRegEnd() + iosSetRootDC()
    gsRegEnd();      // 40059e38 jal 0x400160b0
    iosSetRootDC();  // 40059e40 jal 0x400122f8

    // 40059e48-40059ea0: Begin second pass
    gsRegBegin();  // 40059e48 jal 0x40015fc8

    // 40059e50-40059e9c: Calculate negative/centered coordinates
    int32_t v3_neg = -screenW;                             // 40059e50 subu v1,zero,s4
    int32_t v2_neg = -screenH;                             // 40059e54 subu v0,zero,s3
    int32_t a4_rsh = static_cast<uint32_t>(v3_neg) >> 31;  // 40059e58
    int32_t a5_rsh = static_cast<uint32_t>(v2_neg) >> 31;  // 40059e5c
    v3_neg = (v3_neg + a4_rsh) >> 1;                       // 40059e60/6c
    v2_neg = (v2_neg + a5_rsh) >> 1;                       // 40059e64/70
    v3_neg <<= 4;
    int32_t a7_s4 = screenW << 4;
    int32_t t8_s3 = screenH << 4;
    v2_neg <<= 4;

    sp40[10] = a7_s4;
    sp40[11] = t8_s3;
    sp40[8] = v3_neg;
    sp40[9] = v2_neg;

    // 40059e9c: memset(sp+112, 0, 16)
    std::memset(&sp40[12], 0, 16);  // jal 0x401283d0

    // 40059ea4-40059eb0: gsReg(0x47, 0x00032001)
    gsReg(::kernel::gsp1::R_TEST_1, 0x00032001);  // 40059eac jal, a5=0x00032001

    // 40059eb4-40059ed0: Second spriteNoTexFast
    const int32_t a4_sp2 = sp40[8];
    const int32_t a5_sp2 = sp40[9];
    const int32_t a6_sp2 = sp40[10];
    const int32_t a7_sp2 = sp40[11];

    const int32_t color2 = 1;  // 40059eb4 addiu t0,zero,1
    spriteNoTexFast(a4_sp2, a5_sp2, a6_sp2, a7_sp2, color2, reinterpret_cast<const int32_t*>(&sp40[12]),
                    color2);  // 40059ecc jal 0x400176f0

    // 40059ed4-40059ef4: More gsReg calls
    gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 40059ee0 jal
    gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);                                                        // 40059ef0 jal

    // 40059ef8-40059f04: gsRegEnd() + iosDlPopLayer()
    gsRegEnd();       // 40059ef8 jal 0x400160b0
    iosDlPopLayer();  // 40059f00 jal 0x400128d0
}

// Exact port of bgDraw (RETAIL MANAGER 0x40209F90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40209F28 -- draw-size getters, TEX0 at getFrameBufferSizeTBP
// UPGRADED: mods -- bgDraw is hookable
inline void bgDraw() {
    AOM_MOD_HOOK(bgDraw);
    // KERNEL function calls (callee names from the MANAGER.XFF relocation table)
    using ::kernel::getDrawScreenWidth;
    using ::kernel::getDrawScreenHeight;
    using ::kernel::iosSetRootDC;
    using ::kernel::gsRegBegin;
    using ::kernel::gsReg;
    using ::kernel::spriteTexFastDraw;
    using ::kernel::gsRegEnd;

    int32_t screenW = getDrawScreenWidth();
    int32_t screenH = getDrawScreenHeight();

    // 0x40059f44-98: Calculate centered sprite coordinates and save texture state
    int32_t negH = -screenH;
    int32_t heightFix = screenH << 4;
    int32_t negW = -screenW;
    int32_t widthFix = screenW << 4;
    int32_t negWSign = (negW >> 31);
    int32_t negHSign = (negH >> 31);

    int32_t originX = negW + negWSign;
    int32_t originY = negH + negHSign;
    originX = (originX >> 1) << 4;
    originY = (originY >> 1) << 4;

    // 0x40059f5c-6c: Load texture state globals (hardcoded addresses)
    const uint8_t* texState1 =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::bgDrawRgba));
    const uint8_t* texState2 =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::bgDrawUvRect));
    alignas(8) uint8_t snapState1[16];              // sp+16
    alignas(8) uint8_t snapState2[16];              // sp+32
    std::memcpy(snapState1 + 0, texState1 + 0, 8);  // 40059f70 / 40059fa0
    std::memcpy(snapState1 + 8, texState1 + 8, 8);  // 40059f78 / 40059fa4
    std::memcpy(snapState2 + 0, texState2 + 0, 8);  // 40059f84 / 40059fa8
    std::memcpy(snapState2 + 8, texState2 + 8, 8);  // 40059f7c / 40059fac

    iosSetRootDC();
    gsRegBegin();

    // TEX0_1 of bgEnd's 256x256 target at the end of the frame buffer.
    int32_t tex0Lo = ::kernel::getFrameBufferSizeTBP() | 0x20110000;
    // 40059fd8 `ori a1,zero,0x8000` + 40059fdc `dsll a1,a1,18` = 0x8000 << 18 = 2^33.
    // The port had 0x0000200000000000 -- the right digits at the wrong shift.
    int64_t regVal = static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(tex0Lo)) |
                                          0x0000000200000000ull);  // 40059ff8 `or a1,v0,a1`
    gsReg(::kernel::gsp1::R_TEX0_1, regVal);                       // 40059ff4 jal 0x400180e0

    // 4005a000 `dsll32 a1,a1,0` shifts by 32 -- the 32 is in the MNEMONIC, not the operand.
    gsReg(::kernel::gsp1::R_TEX1_1, static_cast<int64_t>(0xFFFFFFCE00000360ull));  // 4005a008 jal, a0=20
    gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);                                   // 4005a018 jal, a0=71
    gsReg(::kernel::gsp1::R_ALPHA_1,
          (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
              (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
              (::kernel::gsp1::ALPHA_AD << ::kernel::gsp1::ALPHA_C_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4005a02c jal, a0=66

    // 0x4005a054: Sprite draw with UV mapping
    uint32_t spriteColor = 0x00FFFFFFu;
    spriteTexFastDraw(originX, originY, widthFix, heightFix, spriteColor, snapState2, snapState1,
                      1);  // t1=sp+32, t2=sp+16 (4005a044 / 4005a04c)

    // 0x4005a05c-a07c: Restore GS registers
    gsReg(::kernel::gsp1::R_ALPHA_1,
          (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
              (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
              (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
              (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4005a068 jal, a0=66
    gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);                             // 4005a078 jal, a0=71

    gsRegEnd();
    texResetVRAMRequest(0);
}

inline void bgBegin() {
    ::kernel::iosDlPushLayer(1);
    texResetVRAMRequest(1024);
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();    // 4005a0c4  j   0x400128d0  TAIL CALL
}

}  // namespace manager
