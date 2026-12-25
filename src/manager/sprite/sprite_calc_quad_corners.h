#pragma once

#include <cstdint>

namespace manager {

// Exact port of spriteCalcQuadCorners (RETAIL MANAGER 0x40226EB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40224F88 -- reads the retail object (+0x38/+0x40, +0x3C/+0x44)
// UPGRADED: mods -- spriteCalcQuadCorners is hookable
inline void spriteCalcQuadCorners(float* output, const float* input, int32_t selector) {
    AOM_MOD_HOOK(spriteCalcQuadCorners, output, input, selector);
    // 40074f8c/90 nor v1,zero,a2 ; movz a2,a3,v1 -- a3 = 4, so selector -1 becomes 4,
    // i.e. q = r = 1: centred on both axes.  Every live call site passes 0xFFFFFFFF.
    if (selector == -1) {
        selector = 4;
    }

    const float f_1_0 = 1.0f;        // 40074f9c/a0 lui at,0x3f80 ; mtc1 at,f3
    const int32_t q = selector / 3;  // 40074fa4 div a2,v0 -> mflo (40074fd0)
    const int32_t r = selector % 3;  //                    -> mfhi (40074fcc)

    const float* const table1 =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::spriteQuadCornerTableX));
    const float* const table2 =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::spriteQuadCornerTableY));

    const float w = input[14] * input[16];  // 40226ee0/e4 texWidth  * scaleX
    const float h = input[15] * input[17];  // 40226f28/2c texHeight * scaleY

    output[0] = w * table1[r];   // 40074fe4 lwc1 f1,0(t0) -- t0 = t1 + mfhi
    output[1] = h * table1[q];   // 40075000 lwc1 f2,0(v1) -- v1 = t1 + mflo
    output[2] = f_1_0;           // 40075008
    output[3] = w * table2[r];   // 4007501c lwc1 f2,0(a3) -- a3 = t2 + mfhi
    output[4] = h * table1[q];   // 40075034
    output[5] = f_1_0;           // 4007503c
    output[6] = w * table1[r];   // 40075050
    output[7] = h * table2[q];   // 40075068 lwc1 f2,0(a2) -- a2 = t2 + mflo
    output[8] = f_1_0;           // 40075070
    output[9] = w * table2[r];   // 40075084
    output[10] = h * table2[q];  // 4007509c
    output[11] = f_1_0;          // 400750b0 (jr ra delay slot)
}

}  // namespace manager
