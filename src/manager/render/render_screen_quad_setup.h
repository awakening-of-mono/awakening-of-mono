#pragma once
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/render/gs_reglist_begin.h"
#include "../../kernel/render/gs_backend.h"
#include "../../kernel/kernel_decls.h"
#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of renderScreenQuadSetup (PREVIEW MANAGER 0x40213F20)
// Name invented: not in the binary
// UPGRADED: mods -- renderScreenQuadSetup is hookable
inline void renderScreenQuadSetup(float* pos,        // input: starting position [x, y, ...]
                                  const char* text,  // input: text string to measure
                                  const ::kernel::FontInfo* fontInfo) {
    AOM_MOD_HOOK(renderScreenQuadSetup, pos, text, fontInfo);
    // Declare all MIPS registers once at function scope
    uint32_t v0, v1, a0_reg, a1_reg, a2_reg, a3_reg, a4, a6, a7;
    uint64_t a5;
    uint32_t t0, t1, t2, t3, t4, t5, t6, t7, t8, t9;
    uint32_t s0, s1;
    uint64_t s1_64;
    float f0, f1, f2, f3, f20, f21;

    // Load initial position
    f21 = pos[0];  // c6150000 lwc1 f21,0(s0)
    f20 = pos[1];  // c6140004 lwc1 f20,4(s0)

    // Read first character
    v1 = *reinterpret_cast<const uint8_t*>(text);  // 90a30000 lbu v1,0(a1)

    // Initialize tracking variables
    f3 = f21;  // 4600a8c6 mov.s f3,f21
    f1 = f21;  // 4600a846 mov.s f1,f21
    f2 = f20;  // 4600a086 mov.s f2,f20

    if (v1 != 0) {
        // Character processing loop
        t1 = 9;       // 24090009 addiu t1,zero,9
        t0 = 10;      // 2408000a addiu t0,zero,10
        a3_reg = 32;  // 24070020 addiu a3,zero,32

        do {
            a4 = v1 & 0xFF;          // 306400ff andi a0,v1,0x00ff
            v0 = (a4 < 32) ? 1 : 0;  // 2c820020 sltiu v0,a0,32

            bool addWidth = true;
            if (v0 != 0) {                                     // 10400014 beq v0,zero (to the printable arm)
                v0 = *reinterpret_cast<const uint8_t*>(text);  // 90a20000 lbu v0,0(a1)
                if (v0 == t1) {                                // 5049000b beql v0,t1
                    // Tab: four half-widths; the <<2 is the delay slot of this arm's branch only.
                    v0 = static_cast<uint32_t>(fontInfo->glyphWidth);
                    v1 = static_cast<uint32_t>(fontInfo->advanceTrim);
                    v0 = (v0 << 1) - v1;
                    v0 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 1);
                    v0 <<= 2;
                } else {
                    addWidth = false;
                    if (v0 == t0) {  // any other control character adds nothing
                        v0 = fontInfo->glyphHeight;
                        f1 = f3;
                        v1 = fontInfo->lineTrim;
                        v0 -= v1;
                        f0 = static_cast<float>(static_cast<int32_t>(v0));
                        f2 += f0;
                    }
                }
            } else {
                v0 = (v1 + 224) & 0xFF;
                v0 = (v0 < 96) ? 1 : 0;
                if (v0 == 0) {  // a two-byte character, full width
                    text++;
                    v1 = static_cast<uint32_t>(fontInfo->advanceTrim);
                    v0 = static_cast<uint32_t>(fontInfo->glyphWidth);
                    v0 = (v0 << 1) - v1;
                } else {
                    // Space and the other one-byte characters take the same half width (0x40214E90 / 0x40214EA8).
                    v0 = static_cast<uint32_t>(fontInfo->glyphWidth);
                    v1 = static_cast<uint32_t>(fontInfo->advanceTrim);
                    v0 = (v0 << 1) - v1;
                    v0 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 1);
                }
            }
            if (addWidth) {
                f0 = static_cast<float>(static_cast<int32_t>(v0));  // 44820000 mtc1 v0,f0; 46800020 cvt.s.w f0,f0
                f1 += f0;                                           // 46000840 add.s f1,f1,f0
            }

            // Update max bounds
            if (f1 > f21) {  // 4601a834 c.olt.s f21,f1; 45000002 bc1f 0x40064034
                f21 = f1;    // 46000d46 mov.s f21,f1
            }

            if (f2 > f20) {  // 4602a034 c.olt.s f20,f2; 45030001 bc1tl 0x40064040
                f20 = f2;    // 46001506 mov.s f20,f2
            }

            text++;                                        // 24a50001 addiu a1,a1,1
            v1 = *reinterpret_cast<const uint8_t*>(text);  // 90a30000 lbu v1,0(a1)
        } while (v1 != 0);  // 1460ffc8 bne v1,zero,0x40063f68
    }
    // Check if last character was newline
    v1 = *reinterpret_cast<const uint8_t*>(text - 1);  // 90a3ffff lbu v1,-1(a1)
    v0 = 10;                                           // 2402000a addiu v0,zero,10

    if (v1 != v0) {
        // Add final line height
        v0 = fontInfo->lineTrim;
        v1 = fontInfo->glyphHeight;
        v1 -= v0;
        f0 = static_cast<float>(static_cast<int32_t>(v1));
        f20 += f0;
    }
    // Begin GS rendering
    ::kernel::gsRegBegin();  // 0c0057f2 jal 0x40015fc8 (gsRegBegin)

    // Reload original position and prepare bounding box
    f1 = pos[0];  // c6010000 lwc1 f1,0(s0)
    f2 = pos[1];  // c6020004 lwc1 f2,4(s0)

    // Build constants
    s0 = 0x8000;                            // 34108000 ori s0,zero,0x8000
    uint32_t half = 0x3FC00000;             // 3c013fc0 lui at,0x3fc0
    f0 = *reinterpret_cast<float*>(&half);  // 44810000 mtc1 at,f0

    s1_64 = 0xFFFFFFFFULL << 32;  // 2411ffff addiu s1,zero,-1; 0011883c dsll32 s1,s1,0

    // Adjust bounds by 0.5
    f3 = f20 + f0;
    f1 += f0;
    f2 += f0;
    f0 = f21 + f0;

    // Store bounding box on stack  (sp layout: sp+0=f1, sp+4=f2, sp+8=f0, sp+12=f3)
    float bbox[4];
    bbox[3] = f3;
    bbox[0] = f1;
    bbox[1] = f2;
    bbox[2] = f0;

    // Convert to integer coordinates
    int32_t bbox_int[4];
    ::kernel::iosFTOI4Vector(bbox_int, bbox);  // 0c0045c4 jal 0x40011710

    // Send GS register commands
    uint64_t regData =
        (128ULL << ::kernel::gsp1::ALPHA_FIX_SHIFT) | (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::
             ALPHA_D_SHIFT);  // 24050080 addiu a1,zero,128; 0005283c dsll32 a1,a1,0; 34a50044 ori a1,a1,0x0044
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    static_cast<int64_t>(regData));  // 0c006038 jal 0x400180e0; 24040042 addiu a0,zero,66

    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x4E);  // 0c006038 jal 0x400180e0; 2405004e addiu a1,zero,78

    regData = (0x3F800000ULL << 32) | 0x60000000;  // 3c053f80 lui a1,0x3f80; shifts and ors
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>(regData));  // 0c006038 jal 0x400180e0; 24040001 addiu a0,zero,1

    // Send first corner coordinates
    v0 = bbox_int[1] + static_cast<int32_t>(s0);  // 8fa20014 lw v0,20(sp); 00501021 addu v0,v0,s0
    a5 = static_cast<uint64_t>(static_cast<int64_t>(bbox_int[0] + static_cast<int32_t>(s0)));
    a5 |= static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v0))) << 16;  // 00021438 dsll v0,v0,16
    a5 |= s1_64;                                                                        // 00b12825 or a1,a1,s1
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(a5));  // 0c006038 jal 0x400180e0; 24040004 addiu a0,zero,4

    // Send second corner coordinates
    v0 = bbox_int[3] + static_cast<int32_t>(s0);  // 8fa2001c lw v0,28(sp); 00501021 addu v0,v0,s0
    a5 = static_cast<uint64_t>(static_cast<int64_t>(bbox_int[2] + static_cast<int32_t>(s0)));
    a5 |= static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v0))) << 16;  // 00021438 dsll v0,v0,16
    a5 |= s1_64;                                                                        // 00b12825 or a1,a1,s1
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(a5));  // 0c006038 jal 0x400180e0; 24040004 addiu a0,zero,4

    // End GS rendering
    ::kernel::gsRegEnd();  // 0c00582c jal 0x400160b0

    return;  // 03e00008 jr ra
}

}  // namespace manager
