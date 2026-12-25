#pragma once

#include "../kernel_decls.h"
#include "../sound/sg2_iop_backend.h"  // sceSifAllocIopHeap / sceSifFreeIopHeap (the IOP heap)

namespace kernel {
// Exact port of copysignf (PREVIEW KERNEL 0x400325C0)
// UPGRADED: mods -- copysignf is hookable
inline float copysignf(float x, float y) {
    AOM_MOD_HOOK(copysignf, x, y);
    uint32_t xBits, yBits;
    memcpy(&xBits, &x, sizeof(float));
    memcpy(&yBits, &y, sizeof(float));
    uint32_t magnitude = xBits & 0x7FFFFFFF;
    uint32_t sign = yBits & 0x80000000;
    uint32_t result = magnitude | sign;
    float resultFloat;
    memcpy(&resultFloat, &result, sizeof(float));
    return resultFloat;
}

// Exact port of scalbnf (PREVIEW KERNEL 0x400324F8)
// UPGRADED: mods -- scalbnf is hookable
float scalbnf(float x, int exp) {
    AOM_MOD_HOOK(scalbnf, x, exp);
    uint32_t xBits;
    memcpy(&xBits, &x, sizeof(float));

    uint32_t magnitude = xBits & 0x7FFFFFFF;

    // 0x40032520 'sltu v1,0x007FFFFF,magnitude' -> denormal or zero returns x unchanged
    if (magnitude <= 0x007FFFFF) {
        return x;
    }

    int exponent = static_cast<int>((magnitude >> 23) + static_cast<uint32_t>(exp));

    // 0x7149F2C9 / 0x0DA2425F, loaded into f20 at 0x4003253C, 0x40032584 and 0x40032598.
    const float kHuge = 0x1.93e592p+99f;
    const float kTiny = 0x1.4484bep-100f;

    // 0x40032530 'slti v0,a1,256' -> overflow
    if (exponent >= 256) {
        return copysignf(kHuge, x) * kHuge;
    }

    // 0x40032550 'blez a1' -> normal range, 1 <= exponent < 256
    if (exponent > 0) {
        uint32_t newExp = (static_cast<uint32_t>(exponent) << 23);
        uint32_t result = (xBits & 0x807FFFFF) | newExp;
        float resultFloat;
        memcpy(&resultFloat, &result, sizeof(float));
        return resultFloat;
    }

    // Underflow.  0x40032578 'slt v0,v0,a0' with v0 = 50000 (0xC350).
    if (exp > 50000) {
        return copysignf(kHuge, x) * kHuge;
    }
    return copysignf(kTiny, x) * kTiny;
}

}  // namespace kernel
