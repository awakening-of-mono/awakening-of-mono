#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/render/gs_backend.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of gsDrawFilledQuad (PREVIEW MANAGER 0x402CA130)
// (131 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- gsDrawFilledQuad is hookable
// Draws a filled quad using GS primitives. Takes a bbox (4 floats at offsets 0,4,8,12),
// a packed value, and RGBA color bytes (4 bytes at offsets 0,4,8,12).
// Sends two triangle strips (6 vertices total) to the GS via gsReg.
inline void gsDrawFilledQuad(const float* bbox, uint32_t packedValue, const uint32_t* rgbaWords) {
    AOM_MOD_HOOK(gsDrawFilledQuad, bbox, packedValue, rgbaWords);
    // Load bbox values (offsets: 0=f4, 4=f5, 8=f2, 12=f1 in disasm)
    float f4 = bbox[1];  // offset 4
    float f5 = bbox[0];  // offset 0
    float f2 = bbox[2];  // offset 8
    float f1 = bbox[3];  // offset 12

    // Compute sums
    f2 = f5 + f2;  // f2 = bbox[0] + bbox[2]
    f1 = f4 + f1;  // f1 = bbox[1] + bbox[3]

    // Viewport offset constant (2048.0f)
    const float viewportOffset = 2048.0f;  // lui at,0x4500; mtc1 at,f0

    // Fixed-point scale (16.0f) — converts to 12.4 format
    const float fixedScale = 16.0f;  // lui at,0x4180; mtc1 at,f3

    // Load color components
    uint32_t colorB = rgbaWords[2];  // offset 8
    uint32_t colorG = rgbaWords[1];  // offset 4
    uint32_t colorR = rgbaWords[0];  // offset 0
    uint32_t colorA = rgbaWords[3];  // offset 12

    // Apply offset and scale
    f4 = (f4 + viewportOffset) * fixedScale;
    f5 = (f5 + viewportOffset) * fixedScale;
    f2 = (f2 + viewportOffset) * fixedScale;
    f1 = (f1 + viewportOffset) * fixedScale;

    // Convert to integers
    int32_t s0 = static_cast<int32_t>(f4);
    int32_t s2 = static_cast<int32_t>(f5);
    int32_t s1 = static_cast<int32_t>(f2);
    int32_t s3 = static_cast<int32_t>(f1);

    // Build GIF tags
    const uint64_t tag1 = (0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT);  // 0xfe00 << 46, Q = 1.0f
    const uint64_t tag2 = 0xFF00000000000000ULL;

    // Pack color into bits [31:24][23:16][15:8][7:0] = [A][B][G][R]
    colorG = (colorG << 8);
    colorB = (colorB << 16);
    uint64_t v1 = colorR | tag1;
    uint64_t v1_color = v1 | colorB | colorG;  // 0x402D822C or a2,a2,a3: B<<16 | G<<8
    colorA = (colorA << 24);
    uint64_t a1 = v1_color | colorA;

    // Pack coordinates — MIPS dsll32/dsrl32 operations
    uint64_t s4 = static_cast<uint64_t>(static_cast<uint32_t>(packedValue));
    s4 = (s4 << 32);  // dsll32 s4,s4,0

    uint64_t s0_64 = static_cast<uint64_t>(static_cast<uint32_t>(s0));
    s0_64 = (s0_64 << 32);  // dsll32 s0,s0,0
    s0_64 = (s0_64 >> 16);  // dsrl s0,s0,16
    s0_64 = s4 | s0_64;     // or s0,s4,s0

    uint64_t s2_64 = static_cast<uint64_t>(static_cast<uint32_t>(s2));
    s2_64 = (s2_64 << 32);  // dsll32 s2,s2,0
    s2_64 = (s2_64 >> 32);  // dsrl32 s2,s2,0 (note: dsrl32 means >> 32, not >> (32+field))

    uint64_t s1_64 = static_cast<uint64_t>(static_cast<uint32_t>(s1));
    s1_64 = (s1_64 << 32);  // dsll32 s1,s1,0

    uint64_t s3_64 = static_cast<uint64_t>(static_cast<uint32_t>(s3));
    s3_64 = (s3_64 << 32);  // dsll32 s3,s3,0

    uint64_t s6 = s2_64 | s0_64;
    s1_64 = (s1_64 >> 32);
    s3_64 = (s3_64 >> 16);
    s6 = s6 | tag2;
    s4 = s4 | s3_64;
    s0_64 = s1_64 | s0_64;
    s1_64 = s1_64 | s4;

    // First GIF packet
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, a1);   // jal 0x400180e0 with a0=1, a1=packed color
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x4D);  // a0=0, a1=0x4D

    // Prepare remaining registers
    s0_64 = s0_64 | tag2;
    s1_64 = s1_64 | tag2;
    s2_64 = s2_64 | s4;
    s2_64 = s2_64 | tag2;

    // Send vertex data
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s6);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s0_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s1_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s2_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s6);

    // Second GIF packet
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x8A);

    // Build second color value
    uint32_t a_shifted = (rgbaWords[3] << 24);
    uint64_t color2 = (static_cast<uint64_t>(0x3F80) << 32) | 0xA0;
    color2 = (color2 << 16) | 0xA0A0;
    uint64_t a1_2 = static_cast<uint64_t>(a_shifted) | color2;

    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, a1_2);

    // Send vertex data again
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s6);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s0_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s1_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s2_64);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, s6);
}

}  // namespace manager
