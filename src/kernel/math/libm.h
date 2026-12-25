#pragma once
#include "../kernel_decls.h"

namespace kernel {
inline float __ieee754_acosf(float x);
inline float __ieee754_asinf(float x);
inline float __ieee754_atan2f(float y, float x);
inline float __ieee754_sqrtf(float x);
inline float atanf(float x);
inline float fabsf(float x);

inline float __ieee754_fmodf(float x, float y) {
    return std::fmodf(x, y);
}

// Exact port of __ieee754_powf (PREVIEW KERNEL 0x40030D00)
// fdlibm powf(x,y) = x**y.
// UPGRADED: mods -- __ieee754_powf is hookable
inline float __ieee754_powf(float x, float y) {
    AOM_MOD_HOOK(__ieee754_powf, x, y);
    // 40030d00-40030d10: prologue; f20 = x, f21 = y.
    std::int32_t hx, hy;
    std::memcpy(&hx, &x, sizeof hx);  // 40030d2c mfc1 s3,f20  -- bits of X
    std::memcpy(&hy, &y, sizeof hy);  // 40030d30 mfc1 s2,f21  -- bits of Y

    const std::int32_t iy = hy & 0x7FFFFFFF;  // 40030d44 and s0,s2,0x7fffffff
    const std::int32_t ix = hx & 0x7FFFFFFF;  // 40030d58 and s1,s3,0x7fffffff (delay slot)

    constexpr std::int32_t one_bits = 0x3F800000;
    float one;
    std::memcpy(&one, &one_bits, sizeof one);  // 40030d4c/50 lui at,0x3f80 / mtc1 -> f0

    if (iy <= 0x007FFFFF)
        return one;

    std::int32_t yisint = 0;                           // 40030d60 daddu s4,zero,zero (delay slot)
    if (hx < 0) {                                      // 40030d5c bgez s3 -- skips the whole block
        if (iy > 0x4B7FFFFF) {                         // 40030d64/6c/70
            yisint = 2;                                // 40030d7c addiu s4,zero,2
        } else if (iy > 0x3F7FFFFF) {                  // 40030d74/80/84/88
            const std::int32_t sh = 150 - (iy >> 23);  // 40030d90 sra v1,s0,23 / 94 / 98 subu
            const std::int32_t j = iy >> sh;           // 40030d9c srav a0,s0,v0
            if ((j << sh) == iy) {                     // 40030da0 sllv / 40030da4 bne v0,s0
                yisint = 2 - (j & 1);                  // 40030dac/b0/b4
            }
        }
    }

    if (iy == 0x3F800000) {  // 40030dbc bnel s0,0x3f800000
        if (hy >= 0)
            return x;                   // 40030dc4 bgezl s2, delay mov.s f0,f20
        return ::vu0::ps2_div(one, x);  // 40030dcc..ddc  div.s f0,1.0,f20
    }
    if (hy == 0x40000000)
        return x * x;                       // 40030de8 bne s2 / 40030df4 mul.s f0,f20,f20
    if (hy == 0x3F000000 && hx >= 0) {      // 40030df8 bne s2 / 40030e00 bltz s3
        return kernel::__ieee754_sqrtf(x);  // 40030e28 j 0x40031890 -- tail call
    }

    const float ax = kernel::fabsf(x);  // 40030e30 jal 0x4002fcb0, delay mov.s f12,f20

    if (ix <= 0x007FFFFF || ix == 0x3F800000) {
        float z = ax;  // 40030e48 / 40030e5c mov.s f4,f12
        if (hy < 0)
            z = ::vu0::ps2_div(one, z);               // 40030e58 bgez s2 / 40030e70 div.s f4,f0,f4
        if (hx < 0) {                                 // 40030e74 bgez s3 -> straight to the return
            if (((ix - 0x3F800000) | yisint) == 0) {  // 40030e7c lui 0xc080 / 80 addu s1 / 84 or / 88
                const float t = z - z;                // 40030e90 sub.s f0,f4,f4
                return ::vu0::ps2_div(t, t);          // 40030e9c div.s f4,f0,f0
            }
            if (yisint == 1)
                z = -z;  // 40030ea8 beql s4,1 / 40030eac neg.s f4
        }
        return z;  // -> 400314b8
    }

    if (((static_cast<std::int32_t>(static_cast<std::uint32_t>(hx) >> 31) - 1) | yisint) == 0) {
        const float t = x - x;        // 40030ec8 sub.s f0,f20,f20
        return ::vu0::ps2_div(t, t);  // 40030ed4 div.s f0,f0,f0
    }

    // 40030f0c / 40030f2c  lwc1 f0,26500(0x40030000) = *(float*)0x40036784 = 0x7F7FFFFF, FLT_MAX.
    constexpr std::int32_t huge_bits = 0x7F7FFFFF;
    float huge;
    std::memcpy(&huge, &huge_bits, sizeof huge);

    // .rodata 0x40036700 bp[2], 0x40036708 dp_h[2], 0x40036710 dp_l[2].
    static constexpr std::uint32_t bp_bits[2] = {0x3F800000u, 0x3FC00000u};
    static constexpr std::uint32_t dp_h_bits[2] = {0x00000000u, 0x3F15C000u};
    static constexpr std::uint32_t dp_l_bits[2] = {0x00000000u, 0x35D1CFDCu};
    const auto fb = [](std::uint32_t b) {
        float f;
        std::memcpy(&f, &b, sizeof f);
        return f;
    };
    const auto bf = [](float f) {
        std::uint32_t b;
        std::memcpy(&b, &f, sizeof b);
        return b;
    };

    float t1, t2;                   // f6, f2 at 0x4003120c
    if (iy > 0x4D000000) {          // 40030ee0 slt 0x4d000000,s0 / 40030ee4 beq
        if (ix > 0x3F7FFFF7) {      // 40030ef4 slt 0x3f7ffff7,s1 / 40030ef8 bne
            if (ix > 0x3F800007) {  // 40030f10/14 slt 0x3f800007,s1 / 40030f18 beq
                if (hy > 0)
                    return huge;  // 40030f20 blez s2 -> the 0.0f arm
                return 0.0f;      // 40030f30 mtc1 zero,f0
            }
        } else {
            if (hy < 0)
                return huge;  // 40030f00 bgez s2 -> the 0.0f arm
            return 0.0f;      // 40030f30 mtc1 zero,f0
        }
        // 40030f40: |1-x| tiny.  f20 is x, not ax.
        const float t = x - one;                                                    // 40030f50
        const float w = (t * t) * (fb(0x3F000000u)                                  // 40030f90/a8
                                   - t * (fb(0x3EAAAAAAu) - t * fb(0x3E800000u)));  // 40030f80..a4
        const float u = t * fb(0x3FB8AA00u);                                        // 40030f98 ivln2_h
        const float v = t * fb(0x36ECA56Fu) - w * fb(0x3FB8AA3Au);                  // 40030f94/ac/b0
        t1 = fb(bf(u + v) & 0xFFFFF000u);                                           // 40030fb4..c4
        t2 = v - (t1 - u);                                                          // 40030fc8/d0
    } else {
        // 40030fd8: log2(ax) = n + dp_h + z_h + z_l.
        const std::int32_t j = ix & 0x007FFFFF;  // 40030fd8
        std::int32_t n = (ix >> 23) - 127;       // 40030fe0/e8
        std::int32_t ixn = j | 0x3F800000;       // 40030fec
        std::int32_t k = 0;
        if (j > 0x1CC471) {                                     // 40030fe4/f0
            k = 1;                                              // 40031008
            if (j > 0x5DB3D6) {                                 // 40031000/04
                n = (ix >> 23) - 126;                           // 40031010
                ixn += static_cast<std::int32_t>(0xFF800000u);  // 40031014
                k = 0;                                          // 40031018
            }
        }
        const float axn = fb(static_cast<std::uint32_t>(ixn));  // 4003101c
        const float bpk = fb(bp_bits[k]);                       // 40031034
        const float u = axn - bpk;                              // 4003103c f16
        const float v = ::vu0::ps2_div(one, (axn + bpk));       // 40031038/48 f13
        const float s = u * v;                                  // 4003104c f20
        const float s_h = fb(bf(s) & 0xFFFFF000u);              // 40031054..64 f5
        float t_h = fb(static_cast<std::uint32_t>(              // 40031068..84 f15
            ((ixn >> 1) | 0x20000000) + (k << 21) + 0x00040000));
        const float t_l = axn - (t_h - bpk);                               // 40031088/cc
        const float s_l = v * ((u - s_h * t_h) - s_h * t_l);               // 400310dc..108
        float s2 = s * s;                                                  // 400310bc f14
        const float s4 = s2 * s2;                                          // 400310f8 f7
        float r = s2 * fb(0x3E53F142u) + fb(0x3E6C3254u);                  // 400310ec/fc
        r = s2 * r + fb(0x3E8BA304u);                                      // 40031104/0c
        r = s2 * r + fb(0x3EAAAAABu);                                      // 40031114/18
        r = s2 * r + fb(0x3EDB6DB7u);                                      // 4003111c/20
        r = s2 * r + fb(0x3F199999u);                                      // 40031124/2c
        r = s4 * r + s_l * (s_h + s);                                      // 400310e8/110/134/138
        s2 = s_h * s_h;                                                    // 40031128 f14
        t_h = fb(bf((s2 + fb(0x40400000u)) + r) & 0xFFFFF000u);            // 40031130/3c..4c
        const float t_l2 = r - ((t_h - fb(0x40400000u)) - s2);             // 40031150/54/60
        const float u2 = s_h * t_h;                                        // 4003115c f16
        const float v2 = s_l * t_h + t_l2 * s;                             // 40031158/64/68 f13
        const float p_h = fb(bf(u2 + v2) & 0xFFFFF000u);                   // 4003116c..7c f8
        const float p_l = v2 - (p_h - u2);                                 // 40031180/a8 f7
        const float z_h = p_h * fb(0x3F763800u);                           // 400311c8 cp_h
        const float z_l = (p_h * fb(0x369DC39Fu) + p_l * fb(0x3F76384Eu))  // 400311b8/d4/d8
                          + fb(dp_l_bits[k]);                              // 400311dc
        const float tn = static_cast<float>(n);                            // 400311cc/d0
        const float dph = fb(dp_h_bits[k]);                                // 400311b4
        t1 = fb(bf(((z_h + z_l) + dph) + tn) & 0xFFFFF000u);               // 400311e0..f8
        t2 = z_l - (((t1 - tn) - dph) - z_h);                              // 400311fc..208
    }

    // 4003120c: sign of the result, -1 for (-ve)**(odd int).
    float sgn = one;
    if (((static_cast<std::int32_t>(static_cast<std::uint32_t>(hx) >> 31) - 1) | (yisint - 1)) == 0) {
        sgn = fb(0xBF800000u);  // 40031228/2c
    }
    const float y1 = fb(bf(y) & 0xFFFFF000u);                  // 40031230..40
    const float p_l = (y - y1) * t1 + y * t2;                  // 40031244..54 f7
    float p_h = y1 * t1;                                       // 40031250 f8
    const float z = p_l + p_h;                                 // 40031258 f4
    const std::int32_t jz = static_cast<std::int32_t>(bf(z));  // 4003125c..64
    const std::int32_t iz = jz & 0x7FFFFFFF;                   // 40031274
    const float hugev = fb(0x7149F2C9u), tinyv = fb(0x0DA2425Fu);
    if (jz > 0) {  // 40031270 blez
        if (iz > 0x43010000)
            return (sgn * hugev) * hugev;                               // 4003127c..98, 40031318
        if (iz == 0x43010000 && (z - p_h) < (p_l + fb(0x3338AA3Bu))) {  // 400312a0..c0
            return (sgn * hugev) * hugev;
        }
    } else {
        if (iz > 0x42FC0000)
            return (sgn * tinyv) * tinyv;            // 400312e4..e8, 40031308
        if (iz == 0x42FC0000 && p_l <= (z - p_h)) {  // 400312f0..300
            return (sgn * tinyv) * tinyv;
        }
    }

    // 40031320: 2**(p_h+p_l).
    std::int32_t n = 0;           // 4003132c
    std::uint32_t tbits = bf(z);  // a3 = bits(z)
    if (iz > 0x3F000000) {        // 40031324/28
        const std::int32_t k = (iz >> 23) - 127;
        n = jz + (0x00800000 >> ((k + 1) & 31));  // 40031330..3c srav
        const std::int32_t k2 =
            static_cast<std::int32_t>((static_cast<std::uint32_t>(n) >> 23) & 0xFF) - 127;  // 40031340..48
        const float t = fb(static_cast<std::uint32_t>(n & ~(0x007FFFFF >> (k2 & 31))));     // 4003134c..60
        n = ((n & 0x007FFFFF) | 0x00800000) >> ((23 - k2) & 31);                            // 40031364..7c
        if (jz < 0)
            n = -n;             // 40031378/80/88 movn
        p_h -= t;               // 4003136c
        tbits = bf(p_l + p_h);  // 40031384/8c
    }
    const float t = fb(tbits & 0xFFFFF000u);                                           // 40031390..9c f12
    const float u = t * fb(0x3F317200u);                                               // 400313d4 lg2_h
    const float v = (p_l - (t - p_h)) * fb(0x3F317217u)                                // 400313b8/f4/420
                    + t * fb(0x35BFBE8Cu);                                             // 400313e4/424
    float zz = u + v;                                                                  // 40031428 f4
    const float w = v - (zz - u);                                                      // 40031430/38 f1
    const float tt = zz * zz;                                                          // 4003142c f12
    float q = tt * fb(0x3331BB4Bu) + fb(0xB5DDEA0Eu);                                  // 40031434/3c
    q = tt * q + fb(0x388AB354u);                                                      // 40031444/4c
    q = tt * q + fb(0xBB360B60u);                                                      // 40031450/54
    q = tt * q + fb(0x3E2AAAAAu);                                                      // 40031458/5c
    const float tq = zz - tt * q;                                                      // 40031460/64 f6
    const float r = ::vu0::ps2_div((zz * tq), (tq - fb(0x40000000u))) - (w + zz * w);  // 40031440/48/68..7c
    zz = one - (r - zz);                                                               // 40031480/84
    const std::int32_t jr = static_cast<std::int32_t>(bf(zz) + (static_cast<std::uint32_t>(n) << 23));  // 40031488..90
    if ((jr >> 23) <= 0) {            // 40031494/98 bgtz
        zz = kernel::scalbnf(zz, n);  // 400314a0 jal scalbnf
    } else {
        zz = fb(static_cast<std::uint32_t>(jr));  // 400314b0
    }
    return sgn * zz;  // 400314b4
}

// Exact port of __ieee754_rem_pio2f (PREVIEW KERNEL 0x400314E0)
// fdlibm/newlib argument reduction: returns n (the pi/2 quadrant count, signed) with y[0]+y[1] == x - n*(pi/2).
// UPGRADED: mods -- __ieee754_rem_pio2f is hookable
// This build has NO `ix>=0x7f800000` inf/NaN arm -- the EE FPU has neither, and the
// 0x400314E0..0x40031890 body contains no 0x7f800000 immediate.
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so
// (float x, float* y) [x in f12, y in a0] and (float* y, float x) compile byte-identically.
// Choice: (float x, float* y) -- the fdlibm order, matching the kernel_decls.h declaration.
inline int __ieee754_rem_pio2f(float x, float* y) {
    AOM_MOD_HOOK(__ieee754_rem_pio2f, x, y);
    std::int32_t hx;  // 400314f8 mfc1 s2,f1
    std::memcpy(&hx, &x, sizeof hx);
    const std::int32_t ix = hx & 0x7FFFFFFF;  // 4003150c and s0,s2,0x7fffffff

    if (ix <= 0x3F490FD8) {
        y[0] = x;     // 4003151c swc1 f1,0(s1)
        y[1] = 0.0f;  // 40031528 sw zero,4(s1)
        return 0;     // 40031520 daddu v0,zero,zero
    }

    // Rodata pool 0x40036B2C..0x40036B44; the code materialises them as lui/ori immediates.
    // Each is 1 ULP off the canonical fdlibm hex because the SCE build rounded the DECIMAL
    // source literals -- these bit patterns, not the fdlibm comments, are what the game runs.
    const float invpio2 = 0.636619806f;     // 0x3F22F984  (4003164c)
    const float pio2_1 = 1.57078552f;       // 0x3FC90F80  (4003154c)
    const float pio2_1t = 1.08043332e-05f;  // 0x37354442  (4003156c)
    const float pio2_2 = 1.08042723e-05f;   // 0x373543FF  (40031580)
    const float pio2_2t = 6.07709993e-11f;  // 0x2E85A308  (4003158c)
    const float pio2_3 = 6.07709438e-11f;   // 0x2E85A300  (40031750)
    const float pio2_3t = 6.12323360e-17f;  // 0x248D3131  (40031760)

    if (ix <= 0x4016CBE3) {
        if (hx > 0) {              // 40031544 blez s2
            float z = x - pio2_1;  // 40031568 sub.s f12,f1,f0
            if ((ix & -16) != 0x3FC90FD0) {
                y[0] = z - pio2_1t;           // 4003157c sub.s f1,f12,f2
                y[1] = (z - y[0]) - pio2_1t;  // 400315a0 / 400315a8
            } else {                          // 33+33+53 bit pi
                z -= pio2_2;                  // 40031598 sub.s f12,f12,f0
                y[0] = z - pio2_2t;           // 4003159c
                y[1] = (z - y[0]) - pio2_2t;
            }
            return 1;  // 400315b4 addiu v0,zero,1
        }
        float z = x + pio2_1;             // 400315d4 add.s f12,f1,f0
        if ((ix & -16) != 0x3FC90FD0) {   // 400315c8 / 400315d0
            y[0] = z + pio2_1t;           // 400315e8 add.s f1,f12,f2
            y[1] = (z - y[0]) + pio2_1t;  // 40031610 / 40031618
        } else {
            z += pio2_2;         // 40031608 add.s f12,f12,f0
            y[0] = z + pio2_2t;  // 4003160c
            y[1] = (z - y[0]) + pio2_2t;
        }
        return -1;  // 40031624 addiu v0,zero,-1
    }

    if (ix <= 0x43490F80) {
        // 0x40036AA0: high words of 1..32 * (pi/2), low byte cleared. The binary folds the
        // fdlibm `[n-1]` into the displacement (lw at 0x40036A9C + 4n); n >= 2 on this path
        // (|x| > 3pi/4 => t*invpio2 + 0.5 > 2), so the index is always in range.
        static const std::int32_t npio2_hw[32] = {
            0x3FC90F00, 0x40490F00, 0x4096CB00, 0x40C90F00, 0x40FB5300, 0x4116CB00, 0x412FED00, 0x41490F00,
            0x41623100, 0x417B5300, 0x418A3A00, 0x4196CB00, 0x41A35C00, 0x41AFED00, 0x41BC7E00, 0x41C90F00,
            0x41D5A000, 0x41E23100, 0x41EEC200, 0x41FB5300, 0x4203F200, 0x420A3A00, 0x42108300, 0x4216CB00,
            0x421D1400, 0x42235C00, 0x4229A500, 0x422FED00, 0x42363600, 0x423C7E00, 0x4242C700, 0x42490F00};

        const float t = kernel::fabsf(x);                                      // 40031638 jal 0x4002fcb0
        const std::int32_t n = static_cast<std::int32_t>(t * invpio2 + 0.5f);  // 40031678 cvt.w.s
        const float fn = static_cast<float>(n);                                // 40031684 cvt.s.w
        float r = t - fn * pio2_1;                                             // 40031698 sub.s f4,f5,f1
        float w = fn * pio2_1t;                                                // 40031690 mul.s f3,f6,f3

        if (n < 32 && (ix & -256) != npio2_hw[n - 1]) {
            y[0] = r - w;  // 400316b8 / 400316c0
        } else {
            const std::int32_t j = ix >> 23;  // 400316cc sra a0,s0,23
            y[0] = r - w;                     // 400316c8 / 400316d0
            std::uint32_t high;
            std::memcpy(&high, &y[0], sizeof high);  // 400316d4 / 400316d8
            std::int32_t i = j - static_cast<std::int32_t>((high >> 23) & 0xFF);
            if (i > 8) {                                 // 400316e8 slti 9 -- 2nd iteration, good to 57 bits
                const float t2 = r;                      // 40031700 mov.s f5,f4
                w = fn * pio2_2;                         // 40031710 mul.s f3,f6,f0
                r = t2 - w;                              // 40031718 sub.s f4,f4,f3
                w = fn * pio2_2t - ((t2 - r) - w);       // 40031714/1c/20/24
                y[0] = r - w;                            // 40031728 / 4003172c
                std::memcpy(&high, &y[0], sizeof high);  // 40031730 / 40031734
                i = j - static_cast<std::int32_t>((high >> 23) & 0xFF);
                if (i > 25) {                           // 40031744 slti 26 -- 3rd iteration, 74 bits
                    const float t3 = r;                 // 4003175c mov.s f5,f4
                    w = fn * pio2_3;                    // 4003176c
                    r = t3 - w;                         // 40031774
                    w = fn * pio2_3t - ((t3 - r) - w);  // 40031770/78/7c/80
                    y[0] = r - w;                       // 40031784 / 40031788
                }
            }
        }
        y[1] = (r - y[0]) - w;  // 40031790/94/9c
        if (hx < 0) {           // 40031798 bgez s2
            y[0] = -y[0];
            y[1] = -y[1];  // 400317a0 / 4003186c
            return -n;     // 400317a8 subu v0,zero,a1
        }
        return n;  // 400317b4
    }

    // 0x40036788: two_over_pi, 8 bits of 2/pi per int32 word (198 words).
    static const int two_over_pi[198] = {
        0xA2, 0xF9, 0x83, 0x6E, 0x4E, 0x44, 0x15, 0x29, 0xFC, 0x27, 0x57, 0xD1, 0xF5, 0x34, 0xDD, 0xC0, 0xDB, 0x62,
        0x95, 0x99, 0x3C, 0x43, 0x90, 0x41, 0xFE, 0x51, 0x63, 0xAB, 0xDE, 0xBB, 0xC5, 0x61, 0xB7, 0x24, 0x6E, 0x3A,
        0x42, 0x4D, 0xD2, 0xE0, 0x06, 0x49, 0x2E, 0xEA, 0x09, 0xD1, 0x92, 0x1C, 0xFE, 0x1D, 0xEB, 0x1C, 0xB1, 0x29,
        0xA7, 0x3E, 0xE8, 0x82, 0x35, 0xF5, 0x2E, 0xBB, 0x44, 0x84, 0xE9, 0x9C, 0x70, 0x26, 0xB4, 0x5F, 0x7E, 0x41,
        0x39, 0x91, 0xD6, 0x39, 0x83, 0x53, 0x39, 0xF4, 0x9C, 0x84, 0x5F, 0x8B, 0xBD, 0xF9, 0x28, 0x3B, 0x1F, 0xF8,
        0x97, 0xFF, 0xDE, 0x05, 0x98, 0x0F, 0xEF, 0x2F, 0x11, 0x8B, 0x5A, 0x0A, 0x6D, 0x1F, 0x6D, 0x36, 0x7E, 0xCF,
        0x27, 0xCB, 0x09, 0xB7, 0x4F, 0x46, 0x3F, 0x66, 0x9E, 0x5F, 0xEA, 0x2D, 0x75, 0x27, 0xBA, 0xC7, 0xEB, 0xE5,
        0xF1, 0x7B, 0x3D, 0x07, 0x39, 0xF7, 0x8A, 0x52, 0x92, 0xEA, 0x6B, 0xFB, 0x5F, 0xB1, 0x1F, 0x8D, 0x5D, 0x08,
        0x56, 0x03, 0x30, 0x46, 0xFC, 0x7B, 0x6B, 0xAB, 0xF0, 0xCF, 0xBC, 0x20, 0x9A, 0xF4, 0x36, 0x1D, 0xA9, 0xE3,
        0x91, 0x61, 0x5E, 0xE6, 0x1B, 0x08, 0x65, 0x99, 0x85, 0x5F, 0x14, 0xA0, 0x68, 0x40, 0x8D, 0xFF, 0xD8, 0x80,
        0x4D, 0x73, 0x27, 0x31, 0x06, 0x06, 0x15, 0x56, 0xCA, 0x73, 0xA8, 0xC9, 0x60, 0xE2, 0x7B, 0xC0, 0x8C, 0x6B};

    // All other (large) arguments: set z = scalbn(|x|, ilogb(x)-7).
    const std::int32_t e0 = (ix >> 23) - 134;  // 40031634 sra / 400317b8 addiu -134
    float z;
    {
        const std::int32_t zb = ix - (e0 << 23);  // 400317bc sll / 400317c0 subu
        std::memcpy(&z, &zb, sizeof z);           // 400317c4 mtc1 s0,f12
    }

    float tx[3];
    for (int i = 0; i < 2; i++) {                                  // 400317d0 addiu v1,1 .. 400317f8 bgez
        tx[i] = static_cast<float>(static_cast<std::int32_t>(z));  // 400317d8 cvt.w.s / 400317e8
        z = (z - tx[i]) * 256.0f;                                  // 400317fc mul.s f12,f1,f2 (two8 0x43800000)
    }
    tx[2] = z;  // 40031808 swc1 f12,8(sp)

    int nx = 3;  // 40031814 addiu a3,zero,3
    while (tx[nx - 1] == 0.0f)
        nx--;  // 4003180c..40031838 (skip zero terms)

    const std::int32_t n = kernel::__kernel_rem_pio2f(tx, y, e0, nx, 2, two_over_pi);
    if (hx < 0) {  // 40031854 bgez s2
        y[0] = -y[0];
        y[1] = -y[1];  // 40031868 / 4003186c
        return -n;     // 40031860 subu v0,zero,a1
    }
    return n;
}

// Host equivalent of __ieee754_sqrt (PREVIEW KERNEL 0x4002FE68)
inline double __ieee754_sqrt(double x) {
    return std::sqrt(x);
}

inline float __ieee754_sqrtf(float x) {
    return ::vu0::ps2_sqrtf(x);
}

// Exact port of __kernel_cosf (PREVIEW KERNEL 0x40031960) -- fdlibm `k_cosf`, all 84
// UPGRADED: mods -- __kernel_cosf is hookable
inline float __kernel_cosf(float x, float y) {
    AOM_MOD_HOOK(__kernel_cosf, x, y);
    const float C1 = 0x1.555554p-5f;    // 3D2AAAAA @0x40031A10/14
    const float C2 = -0x1.6c16cp-10f;   // BAB60B60 @0x400319FC/A00
    const float C3 = 0x1.a01ap-16f;     // 37D00D00 @0x400319E8/EC
    const float C4 = -0x1.27e4f6p-22f;  // B493F27B @0x400319D4/D8
    const float C5 = 0x1.1ee9eap-29f;   // 310F74F5 @0x400319C0/C4
    const float C6 = -0x1.8fae9cp-37f;  // AD47D74E @0x400319B4/B8
    const float one = 0x1p+0f;          // 3F800000 @0x400319A0, A3C, A88
    const float half = 0x1p-1f;         // 3F000000 @0x40031A30, A78

    std::int32_t ix;
    std::memcpy(&ix, &x, sizeof ix);
    ix &= 0x7FFFFFFF;  // 0x4003196C/7C lui/ori 0x7FFFFFFF,
                       // 0x40031984 and v1,a2,v1

    // 0x40031980/8C lui/ori 0x31FFFFFF / 0x40031994 slt v0,v0,v1 / 0x40031998 bne (NOT likely,
    // so its delay slot 0x4003199C `slt a0,a0,v1` -- the 0.3 test read further down -- always
    // runs; a0 is computed here and consumed at 0x40031A24).
    if (ix < 0x32000000) {  // |x| < 2**-27
        if (static_cast<int>(x) == 0) {
            return one;
        }
    }

    const float z = x * x;  // 0x400319B0 mul.s f4,f12,f12

    const float r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));

    if (ix < 0x3E99999A) {  // |x| < 0.3
        return one - (half * z - (z * r - x * y));
    }

    // 0x40031A5C/60 lui/mtc1 0x3E900000 loads 0.28125f into f5 UNCONDITIONALLY, and the
    // else-arm below overwrites it -- so the preload is the `ix > 0x3F480000` value.
    // 0x40031A58 lui v0,0x3F48 / 0x40031A64 slt v0,v0,v1 / 0x40031A68 bne v0,zero,0x40031A78.
    float qx = 0x1.2p-2f;    // 3E900000 = 0.28125f @0x40031A5C/60
    if (ix <= 0x3F480000) {  // |x| <= 0.78125
        const std::int32_t qxi = ix - 0x01000000;
        std::memcpy(&qx, &qxi, sizeof qx);
    }
    const float hz = half * z - qx;
    const float a = one - qx;  // 0x40031A94 sub.s f1,f1,f5
    return a - (hz - (z * r - x * y));
}

// Exact port of __kernel_rem_pio2f (PREVIEW KERNEL 0x40031AB0)
// UPGRADED: mods -- __kernel_rem_pio2f is hookable
inline int __kernel_rem_pio2f(float* x, float* y, int e0, int nx, int prec, const int* ipio2) {
    AOM_MOD_HOOK(__kernel_rem_pio2f, x, y, e0, nx, prec, ipio2);
    // 0x40036B70; the 4th word (0x40036B7C) reads 0 -- prec==3 is dispatched by the tail
    // switch, and the load at 40031ae8 is unbounded, so the padding word is reachable.
    static const int init_jk[4] = {4, 7, 9, 0};
    // 0x40036B80..0x40036BA8. Verbatim bit patterns: several entries are 1 ULP below the
    // canonical fdlibm hex (0x37D9FFFF not 0x37DA0000, 0x2E83FFFF not 0x2E840000, ...)
    // because the SCE build rounded the decimal source literals.
    static const float PIo2[11] = {
        1.5703125f,       // 0x3FC90000
        0.000457763672f,  // 0x39F00000
        2.59876233e-05f,  // 0x37D9FFFF
        7.54371285e-08f,  // 0x33A20000
        6.00266434e-11f,  // 0x2E83FFFF
        7.38964391e-13f,  // 0x2B4FFFFF
        5.38458125e-15f,  // 0x27C1FFFF
        5.63785088e-18f,  // 0x22CFFFFF
        8.30092288e-20f,  // 0x1FC40000
        3.27563497e-22f,  // 0x1BC5FFFF
        6.33310156e-25f   // 0x17440000
    };
    const float two8 = 256.0f;        // 0x43800000 (40031c08)
    const float twon8 = 0.00390625f;  // 0x3B800000 (40031bfc)

    std::int32_t jz, jx, jv, jp, jk, carry, n, iq[20], i, j, k, m, q0, ih;
    float z, fw, f[20], fq[20], q[20];

    jk = init_jk[prec];  // 40031ae8 lw s4,0x6b70(prec*4)
    jp = jk;

    jx = nx - 1;  // 40031af4 addiu s2,a3,-1
    jv = (e0 - 3) / 8;
    if (jv < 0)
        jv = 0;              // 40031ad8 movn s7,zero,v0
    q0 = e0 - 8 * (jv + 1);  // 40031af8 subu / 40031b04 addiu -8

    // 40031b48 bltzl -- f[i] = 0 for the j<0 prefix, else (float)ipio2[j].
    j = jv - jx;  // 40031b14 subu a1,s7,s2
    m = jx + jk;  // 40031afc addu v1,s2,s4
    for (i = 0; i <= m; i++, j++)
        f[i] = (j < 0) ? 0.0f : static_cast<float>(ipio2[j]);

    for (i = 0; i <= jk; i++) {  // 40031b88..40031bdc
        for (j = 0, fw = 0.0f; j <= jx; j++)
            fw += x[j] * f[jx + i - j];
        q[i] = fw;
    }

    jz = jk;  // 40031be0 daddu s0,s4,zero

    for (;;) {  // recompute: 40031be4
        // Distill q[] into iq[] reversingly.                40031c18..40031c50
        for (i = 0, j = jz, z = q[jz]; j > 0; i++, j--) {
            fw = static_cast<float>(static_cast<std::int32_t>(twon8 * z));
            iq[i] = static_cast<std::int32_t>(z - two8 * fw);
            z = q[j - 1] + fw;
        }

        z = kernel::scalbnf(z, q0);
        z -= 8.0f * kernel::floorf(z * 0.125f);
        n = static_cast<std::int32_t>(z);
        z -= static_cast<float>(n);
        ih = 0;
        if (q0 > 0) {
            i = (iq[jz - 1] >> (8 - q0));
            n += i;
            iq[jz - 1] -= i << (8 - q0);         // 40031cc0 sllv / 40031cc8 subu
            ih = iq[jz - 1] >> (7 - q0);         // 40031cd4 srav s6,v1,a0
        } else if (q0 == 0) {                    // 40031cd8 bne s1,zero
            ih = iq[jz - 1] >> 8;                // 40031ce8 sra s6,v1,8
        } else if (z >= 0.5f) {                  // 40031cf8 c.ole.s 0.5,f20 / bc1tl
            ih = 2;                              // 40031d00 (LIKELY delay slot)
        }

        if (ih > 0) {                   // 40031d04 blez s6
            n += 1;                     // 40031d0c addiu s5,s5,1
            carry = 0;                  // 40031d14 daddu a3,zero,zero
            for (i = 0; i < jz; i++) {  // 40031d28..40031d58: compute 1-q
                j = iq[i];
                if (carry == 0) {
                    if (j != 0) {
                        carry = 1;
                        iq[i] = 0x100 - j;
                    }  // 40031d34 subu v0,t0,a1
                } else {
                    iq[i] = 0xFF - j;  // 40031d40 subu v0,a0,a1
                }
            }
            if (q0 > 0) {  // 40031d5c blez s1
                switch (q0) {
                case 1:
                    iq[jz - 1] &= 0x7F;
                    break;  // 40031d90 andi 0x7f
                case 2:
                    iq[jz - 1] &= 0x3F;
                    break;  // 40031da0 andi 0x3f
                }
            }
            if (ih == 2) {     // 40031dac bne s6,v0(=2)
                z = 1.0f - z;  // 40031dc0 sub.s f20,f12,f20
                if (carry != 0)
                    z -= kernel::scalbnf(1.0f, q0);  // 40031dc4 / 40031dcc
            }
        }

        // Check if recomputation is needed.                 40031dd4 c.eq.s f20,0
        if (z == 0.0f) {
            j = 0;  // 40031de8 daddu a1,zero,zero
            for (i = jz - 1; i >= jk; i--)
                j |= iq[i];  // 40031df8..40031e10
            if (j == 0) {    // 40031e14 bne a1,zero
                for (k = 1; iq[jk - k] == 0; k++) {
                }  // 40031e28..40031e58
                for (i = jz + 1; i <= jz + k; i++) {  // 40031ea8..40031f08
                    f[jx + i] = static_cast<float>(ipio2[jv + i]);
                    for (j = 0, fw = 0.0f; j <= jx; j++)
                        fw += x[j] * f[jx + i - j];
                    q[i] = fw;
                }
                jz += k;   // 40031e6c / 40031f10
                continue;  // 40031f0c beq zero,zero,0x40031be4
            }
        }
        break;
    }

    // Chop off zero terms, or break z into 8-bit chunks.  40031f1c re-tests the same cc.
    if (z == 0.0f) {
        jz -= 1;
        q0 -= 8;  // 40031f28 / 40031f3c
        while (iq[jz] == 0) {
            jz--;
            q0 -= 8;
        }  // 40031f48..40031f60
    } else {
        z = kernel::scalbnf(z, -q0);                                        // 40031f70 jal / 40031f74 subu
        if (z >= two8) {                                                    // 40031f84 c.ole.s f1(=256),f20
            fw = static_cast<float>(static_cast<std::int32_t>(twon8 * z));  // 40031fa4..40031fb8
            iq[jz] = static_cast<std::int32_t>(z - two8 * fw);              // 40031fc4 / 40031fc8
            jz += 1;
            q0 += 8;                                 // 40031f98 / 40031fd8
            iq[jz] = static_cast<std::int32_t>(fw);  // 40031fcc / 40031fd0
        } else {
            iq[jz] = static_cast<std::int32_t>(z);  // 40031fe0 / 40031fe4
        }
    }

    // Convert the integer "bit" chunks back to floating point.  40032018..4003203c
    fw = kernel::scalbnf(1.0f, q0);  // 40031ff0 jal 0x400324f8
    for (i = jz; i >= 0; i--) {
        q[i] = fw * static_cast<float>(iq[i]);
        fw *= twon8;
    }

    // Compute PIo2[0..jp] * q[jz..0].                    40032060..400320d4
    for (i = jz; i >= 0; i--) {
        for (fw = 0.0f, k = 0; k <= jp && k <= jz - i; k++)
            fw += PIo2[k] * q[i + k];
        fq[jz - i] = fw;
    }

    switch (prec) {  // 400320d8..40032110 dispatch
    case 0:
        fw = 0.0f;
        for (i = jz; i >= 0; i--)
            fw += fq[i];              // 40032130..40032148
        y[0] = (ih == 0) ? fw : -fw;  // 4003214c..4003215c
        break;
    case 1:
    case 2:
        fw = 0.0f;
        for (i = jz; i >= 0; i--)
            fw += fq[i];              // 40032178..40032190
        y[0] = (ih == 0) ? fw : -fw;  // 40032194..400321a0
        fw = fq[0] - fw;              // 400321ac sub.s f2,f0,f2
        for (i = 1; i <= jz; i++)
            fw += fq[i];              // 400321b8..400321d0
        y[1] = (ih == 0) ? fw : -fw;  // 400321d4..400321e4
        break;
    case 3:                         // painful
        for (i = jz; i > 0; i--) {  // 40032200..40032224
            fw = fq[i - 1] + fq[i];
            fq[i] += fq[i - 1] - fw;  // reads the OLD fq[i-1]: the store is next
            fq[i - 1] = fw;
        }
        for (i = jz; i > 1; i--) {  // 40032248..40032270
            fw = fq[i - 1] + fq[i];
            fq[i] += fq[i - 1] - fw;
            fq[i - 1] = fw;
        }
        for (fw = 0.0f, i = jz; i >= 2; i--)
            fw += fq[i];  // 40032290..400322a8
        if (ih == 0) {    // 400322ac bne s6,zero
            y[0] = fq[0];
            y[1] = fq[1];
            y[2] = fw;  // 400322d0..400322d8
        } else {
            y[0] = -fq[0];
            y[1] = -fq[1];
            y[2] = -fw;  // 400322c0..400322cc
        }
        break;
    }
    return n & 7;  // 400322dc andi v0,s5,0x0007
}

// Exact port of __kernel_sinf (PREVIEW KERNEL 0x40032318) -- fdlibm `k_sinf`, all 65
// UPGRADED: mods -- __kernel_sinf is hookable
inline float __kernel_sinf(float x, float y, int iy) {
    AOM_MOD_HOOK(__kernel_sinf, x, y, iy);
    // -1.6666667163e-01 in fdlibm's source; this build's word is one ULP toward zero.
    const float S1 = -0x1.555554p-3f;   // BE2AAAAA @0x400323C4/C8 & 0x400323EC/F0
    const float S2 = 0x1.111112p-7f;    // 3C088889 @0x400323A8/AC
    const float S3 = -0x1.a01a02p-13f;  // B9500D01 @0x40032394/98
    const float S4 = 0x1.71de34p-19f;   // 3638EF1A @0x40032380/84
    const float S5 = -0x1.ae5e68p-26f;  // B2D72F34 @0x40032368/6C
    const float S6 = 0x1.5d93a4p-33f;   // 2F2EC9D2 @0x4003235C/60
    const float half = 0x1p-1f;         // 3F000000 @0x400323E0

    std::int32_t ix;
    std::memcpy(&ix, &x, sizeof ix);
    ix &= 0x7FFFFFFF;  // 0x40032324/34 lui/ori 0x7FFFFFFF,
                       // 0x4003233C and v1,a2,v1

    if (ix < 0x32000000) {  // |x| < 2**-27
        if (static_cast<int>(x) == 0) {
            return x;  // 0x40032354 mov.s f0,f12 [delay slot]
        }
        // 0x40032354 is an ordinary (non-likely) delay slot, so that `mov.s f0,f12` also runs on
        // the fall-through -- but f0 is overwritten by the polynomial below, so it is dead there.
    }

    const float z = x * x;  // 0x4003234C / 0x40032358 mul.s f3,f12,f12
    const float v = z * x;  // 0x40032378 mul.s f4,f3,f12

    const float r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));

    if (iy == 0) {
        return x + v * (S1 + z * r);
    }
    return x - ((z * (half * y - v * r) - y) - v * S1);
}

// Exact port of acosf (PREVIEW KERNEL 0x4002FDD8)
// UPGRADED: mods -- acosf is hookable
inline float acosf(float x) {
    AOM_MOD_HOOK(acosf, x);
    return kernel::__ieee754_acosf(x);
}

// Exact port of asinf (PREVIEW KERNEL 0x4002FDF0)
// UPGRADED: mods -- asinf is hookable
inline float asinf(float x) {
    AOM_MOD_HOOK(asinf, x);
    return kernel::__ieee754_asinf(x);
}

// Exact port of atan2f (PREVIEW KERNEL 0x4002FE08)
// UPGRADED: mods -- atan2f is hookable
inline float atan2f(float y, float x) {
    AOM_MOD_HOOK(atan2f, y, x);
    return kernel::__ieee754_atan2f(y, x);
}

// Exact port of atanf (PREVIEW KERNEL 0x4002F948) -- fdlibm `s_atanf`, all 164 instructions
// UPGRADED: mods -- atanf is hookable
inline float atanf(float x) {
    AOM_MOD_HOOK(atanf, x);
    std::int32_t hx;
    std::memcpy(&hx, &x, sizeof hx);          // 0x4002F958 mfc1 s1,f13
    const std::int32_t ix = hx & 0x7FFFFFFF;  // 0x4002F95C/64 lui/ori 0x7FFFFFFF,
                                              // 0x4002F96C and s0,s1,v1

    static const float atanhi[4] = {
        0x1.dac67p-2f,   // 3EED6338 @0x400365F8  atan(0.5)hi
        0x1.921fb4p-1f,  // 3F490FDA @0x400365FC  atan(1.0)hi
        0x1.f730bap-1f,  // 3F7B985D @0x40036600  atan(1.5)hi
        0x1.921fb4p+0f,  // 3FC90FDA @0x40036604  atan(inf)hi
    };
    static const float atanlo[4] = {
        0x1.586ed2p-28f,  // 31AC3769 @0x40036608  atan(0.5)lo
        0x1.4442cep-25f,  // 33222167 @0x4003660C  atan(1.0)lo
        0x1.281f68p-25f,  // 33140FB4 @0x40036610  atan(1.5)lo
        0x1.4442dp-24f,   // 33A22168 @0x40036614  atan(inf)lo
    };
    static const float aT[11] = {
        0x1.555556p-2f,   // 3EAAAAAB @0x40036618
        -0x1.999998p-3f,  // BE4CCCCC @0x4003661C
        0x1.249248p-3f,   // 3E124924 @0x40036620
        -0x1.c71c7p-4f,   // BDE38E38 @0x40036624
        0x1.745cdcp-4f,   // 3DBA2E6E @0x40036628
        -0x1.3b0f2ap-4f,  // BD9D8795 @0x4003662C
        0x1.10d668p-4f,   // 3D886B34 @0x40036630
        -0x1.dde2d4p-5f,  // BD6EF16A @0x40036634
        0x1.97b4b2p-5f,   // 3D4BDA59 @0x40036638
        -0x1.2b4442p-5f,  // BD15A221 @0x4003663C
        0x1.0ad3aep-6f,   // 3C8569D7 @0x40036640
    };

    // 0x4002F960/68 lui/ori 0x507FFFFF / 0x4002F970 slt v0,v0,s0 / 0x4002F974 beq -- |x| >= 2^33.
    if (ix > 0x507FFFFF) {
        if (hx > 0)
            return atanhi[3] + atanlo[3];  // 0x4002F988/8C lwc1 / 0x4002F994 add.s
        return -atanhi[3] - atanlo[3];     // 0x4002F9A4 neg.s / 0x4002F9AC sub.s
    }

    std::int32_t id;
    if (ix <= 0x3EDFFFFF) {      // 0x4002F9B8 slt v0,0x3EDFFFFF,s0 / BC bne
        if (ix <= 0x30FFFFFF) {  // 0x4002F9C8 slt v0,0x30FFFFFF,s0 / CC bne
            // |x| < 2^-29.  fdlibm's `huge+x>one` exists only to raise INEXACT, but the binary
            // really does evaluate it -- huge is materialised as an immediate pair, not loaded --
            // so it is kept rather than folded away.
            constexpr std::int32_t huge_bits = 0x7149F2C9;  // 0x4002F9D4/D8 lui 0x7149/ori 0xF2C9
            float huge;
            std::memcpy(&huge, &huge_bits, sizeof huge);  // 0x4002F9DC mtc1 at,f1
            if (huge + x > 1.0f)
                return x;  // 0x4002F9F4 mov.s f0,f13 [delay slot]
        }
        id = -1;  // 0x4002F9D0 addiu v1,zero,-1 -- the delay
                  // slot of 0x4002F9CC, so it runs on both
                  // arms above
    } else {
        x = kernel::fabsf(x);
        if (ix <= 0x3F97FFFF) {
            if (ix <= 0x3F2FFFFF) {
                x = ::vu0::ps2_div((x + x - 1.0f), (x + 2.0f));
                id = 0;  // 0x4002FA5C daddu v1,zero,zero [delay slot]
            } else {
                // 11/16 <= |x| < 19/16.  0x4002FA68 add.s f1,f13,f0 / 0x4002FA6C sub.s f0,f13,f0
                // (f0 = 1.0f) / 0x4002FA78 div.s f13,f0,f1.
                x = ::vu0::ps2_div((x - 1.0f), (x + 1.0f));
                id = 1;  // 0x4002FA80 addiu v1,zero,1 [delay slot]
            }
        } else {
            if (ix <= 0x401BFFFF) {                                 // |x| < 2.4375
                x = ::vu0::ps2_div((x - 1.5f), (x * 1.5f + 1.0f));  // 0x4002FAC0 div.s f13,f0,f1
                id = 2;                                             // 0x4002FAC8 addiu v1,zero,2 [delay slot]
            } else {
                x = ::vu0::ps2_div(-1.0f, x);  // 0x4002FAD0 lui at,0xBF80 /
                id = 3;                        // 0x4002FA98 [likely-branch delay slot]
            }
        }
    }

    // End of argument reduction.  0x4002FAE4 mul.s f12,f13,f13 -- and note that 0x4002F9F8
    // branches to 0x4002FAE8 instead, having already computed the same product in its delay slot.
    const float z = x * x;
    const float w = z * z;  // 0x4002FAF8 mul.s f0,f12,f12

    // 0x4002FAF0..0x4002FB68: the odd/even split of sum(aT[i] * z**(i+1)) for i = 0..10, emitted
    // as two interleaved Horner chains.  Both are evaluated innermost-first, exactly as below.
    const float s1 = z * (aT[0] + w * (aT[2] + w * (aT[4] + w * (aT[6] + w * (aT[8] + w * aT[10])))));
    const float s2 = w * (aT[1] + w * (aT[3] + w * (aT[5] + w * (aT[7] + w * aT[9]))));

    if (id < 0) {
        return x - x * (s1 + s2);  // 0x4002FB74 add.s / 78 mul.s / 80 sub.s
    }
    const float zi = atanhi[id] - ((x * (s1 + s2) - atanlo[id]) - x);
    return (hx < 0) ? -zi : zi;  // 0x4002FBBC neg.s f0,f0
}

// The shared fdlibm `e_acosf` / `e_asinf` rational approximation R(z) = p(z) / q(z): both Horner
// chains run innermost-first, p ending in z*(pS0+...), q in 1+z*(qS1+...).
namespace libm_detail {
inline float fromBits(std::uint32_t b) {
    float f;
    std::memcpy(&f, &b, sizeof f);
    return f;
}
inline std::int32_t toBits(float f) {
    std::int32_t b;
    std::memcpy(&b, &f, sizeof b);
    return b;
}
inline float asinfP(float z) {
    const float pS0 = fromBits(0x3E2AAAAAu);
    const float pS1 = fromBits(0xBEA6B08Fu);
    const float pS2 = fromBits(0x3E4E0AA8u);
    const float pS3 = fromBits(0xBD241146u);
    const float pS4 = fromBits(0x3A4F7F04u);
    const float pS5 = fromBits(0x3811EF08u);
    return z * (pS0 + z * (pS1 + z * (pS2 + z * (pS3 + z * (pS4 + z * pS5)))));
}
inline float asinfQ(float z) {
    const float qS1 = fromBits(0xC019D138u);
    const float qS2 = fromBits(0x4001572Cu);
    const float qS3 = fromBits(0xBF303360u);
    const float qS4 = fromBits(0x3D9DC62Du);
    return 1.0f + z * (qS1 + z * (qS2 + z * (qS3 + z * qS4)));
}
}  // namespace libm_detail

// Exact port of __ieee754_acosf (RETAIL KERNEL 0x400318D8)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40030188 -- fdlibm e_acosf in place of the host libm
// |x| == 1 answers 0 or pi alone and |x| < 2^-57 answers pio2_hi alone: fdlibm's `+ 2*pio2_lo` is absent.
// UPGRADED: mods -- __ieee754_acosf is hookable
inline float __ieee754_acosf(float x) {
    AOM_MOD_HOOK(__ieee754_acosf, x);
    using namespace libm_detail;
    const float pi = fromBits(0x40490FDAu);
    const float pio2_hi = fromBits(0x3FC90FDAu);
    const float pio2_lo = fromBits(0x33A22168u);
    const std::int32_t hx = toBits(x);
    const std::int32_t ix = hx & 0x7FFFFFFF;
    if (ix == 0x3F800000)
        return hx > 0 ? 0.0f : pi;
    if (ix > 0x3F800000)
        return ::vu0::ps2_div(x - x, x - x);
    if (ix <= 0x3EFFFFFF) {
        if (ix <= 0x23000000)
            return pio2_hi;
        const float z = x * x;
        const float r = ::vu0::ps2_div(asinfP(z), asinfQ(z));
        return pio2_hi - (x - (pio2_lo - x * r));
    }
    if (hx < 0) {
        const float z = (x + 1.0f) * 0.5f;
        const float p = asinfP(z);
        const float q = asinfQ(z);
        const float s = __ieee754_sqrtf(z);
        const float r = ::vu0::ps2_div(p, q);
        const float w = r * s - pio2_lo;
        const float t = s + w;
        return pi - (t + t);
    }
    const float z = (1.0f - x) * 0.5f;
    const float s = __ieee754_sqrtf(z);
    const float df = fromBits(static_cast<std::uint32_t>(toBits(s)) & 0xFFFFF000u);
    const float c = ::vu0::ps2_div(z - df * df, s + df);
    const float p = asinfP(z);
    const float q = asinfQ(z);
    const float r = ::vu0::ps2_div(p, q);
    const float t = df + (r * s + c);
    return t + t;
}

// Exact port of __ieee754_asinf (RETAIL KERNEL 0x40031D00)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x400305B0 -- fdlibm e_asinf in place of the host libm
// UPGRADED: mods -- __ieee754_asinf is hookable
inline float __ieee754_asinf(float x) {
    AOM_MOD_HOOK(__ieee754_asinf, x);
    using namespace libm_detail;
    const float pio2_hi = fromBits(0x3FC90FDAu);
    const float pio2_lo = fromBits(0x33A22168u);
    const float pio4_hi = fromBits(0x3F490FDAu);
    const std::int32_t hx = toBits(x);
    const std::int32_t ix = hx & 0x7FFFFFFF;
    if (ix == 0x3F800000)
        return x * pio2_hi + x * pio2_lo;
    if (ix > 0x3F800000)
        return ::vu0::ps2_div(x - x, x - x);
    if (ix <= 0x3EFFFFFF) {
        if (ix > 0x31FFFFFF) {
            const float t = x * x;
            const float w = ::vu0::ps2_div(asinfP(t), asinfQ(t));
            return x + x * w;
        }
        // 0x40031DC4: fdlibm's inexact test; when it fails the binary branches into the |x| >= 0.5 arm.
        if (1.0f < x + fromBits(0x7149F2C9u))
            return x;
    }
    const float t = (1.0f - fabsf(x)) * 0.5f;
    const float p = asinfP(t);
    const float q = asinfQ(t);
    const float s = __ieee754_sqrtf(t);
    float res;
    if (ix > 0x3F799999) {
        const float w = ::vu0::ps2_div(p, q);
        const float u = s + s * w;
        res = pio2_hi - ((u + u) - pio2_lo);
    } else {
        const float df = fromBits(static_cast<std::uint32_t>(toBits(s)) & 0xFFFFF000u);
        const float c = ::vu0::ps2_div(t - df * df, s + df);
        const float r = ::vu0::ps2_div(p, q);
        const float pp = (s + s) * r - (pio2_lo - (c + c));
        const float qq = pio4_hi - (df + df);
        res = pio4_hi - (pp - qq);
    }
    return hx > 0 ? res : -res;
}

// Exact port of __ieee754_atan2f (RETAIL KERNEL 0x400320A0)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40030950 -- a reduced fdlibm e_atan2f in place of the host libm
// UPGRADED: mods -- __ieee754_atan2f is hookable
// No NaN or infinity arms: a zero is |bits| < 0x00800000, and |y/x| beyond 2^60 answers pio2_hi alone.
inline float __ieee754_atan2f(float y, float x) {
    AOM_MOD_HOOK(__ieee754_atan2f, y, x);
    using namespace libm_detail;
    const float pi = fromBits(0x40490FDAu);
    const float pi_lo = fromBits(0x34222168u);
    const float pio2_hi = fromBits(0x3FC90FDAu);
    const std::int32_t hx = toBits(x);
    const std::int32_t ix = hx & 0x7FFFFFFF;
    const std::int32_t hy = toBits(y);
    const std::int32_t iy = hy & 0x7FFFFFFF;
    if (hx == 0x3F800000)
        return atanf(y);
    const std::int32_t m = ((hx >> 30) & 2) | static_cast<std::int32_t>(static_cast<std::uint32_t>(hy) >> 31);
    if (iy <= 0x007FFFFF) {
        if (m == 2)
            return pi;
        if (m < 3)
            return y;
        if (m == 3)
            return -pi;
    }
    if (ix <= 0x007FFFFF)
        return hy < 0 ? -pio2_hi : pio2_hi;
    const std::int32_t k = (iy - ix) >> 23;
    float z = pio2_hi;
    if (k < 61) {
        if (hx < 0 && k < -60)
            z = 0.0f;
        else
            z = atanf(fabsf(::vu0::ps2_div(y, x)));
    }
    switch (m) {
    case 0:
        return z;
    case 1:
        return fromBits(static_cast<std::uint32_t>(toBits(z)) ^ 0x80000000u);
    case 2:
        return pi - (z - pi_lo);
    default:
        return (z - pi_lo) - pi;
    }
}

// Exact port of cosf (PREVIEW KERNEL 0x4002FBD8) -- fdlibm `s_cosf`, all 53 instructions
// UPGRADED: mods -- cosf is hookable
inline float cosf(float x) {
    AOM_MOD_HOOK(cosf, x);
    std::int32_t ix;
    std::memcpy(&ix, &x, sizeof ix);
    ix &= 0x7FFFFFFF;  // 0x4002FBE8/F4 lui/ori 0x7FFFFFFF,
                       // 0x4002FBFC and v0,a0,v0

    // 0x4002FBEC/F8 lui/ori 0x3F490FD8 (PI/4) / 0x4002FC00 slt v1,v1,v0 / 0x4002FC04 bne.
    if (ix <= 0x3F490FD8) {
        return kernel::__kernel_cosf(x, 0.0f);  // 0x4002FC10 jal 0x40031960
    }

    float y[2];
    const int n = kernel::__ieee754_rem_pio2f(x, y);  // 0x4002FC20 jal 0x400314E0

    switch (n & 3) {
    case 0:
        return kernel::__kernel_cosf(y[0], y[1]);  // 0x4002FC60 jal 0x40031960
    case 1:
        return -kernel::__kernel_sinf(y[0], y[1], 1);  // 0x4002FC78 jal 0x40032318
    case 2:
        return -kernel::__kernel_cosf(y[0], y[1]);  // 0x4002FC88 jal 0x40031960
    default:
        return kernel::__kernel_sinf(y[0], y[1], 1);  // 0x4002FC98 jal 0x40032318
    }
}

// Replaces div (KERNEL 0x4002F8C0, 34 insn):
inline div_t div(int numer, int denom) {
    return std::div(numer, denom);
}

// Replaces fabsf (KERNEL 0x4002FCB0; retail 0x40031400):
inline float fabsf(float x) {
    return std::fabsf(x);
}

// Exact port of floorf (PREVIEW KERNEL 0x40032420)
// UPGRADED: mods -- floorf is hookable
inline float floorf(float x) {
    AOM_MOD_HOOK(floorf, x);
    std::int32_t bits;  // 40032420 mfc1 v1,f12
    std::memcpy(&bits, &x, sizeof bits);

    const std::int32_t mag = bits & 0x7FFFFFFF;  // 40032430 and a2,a0,v0
    const std::int32_t exp = (mag >> 23) - 127;  // 40032434 srl / 40032438 addiu a1,v1,-127

    if (exp >= 23)
        return x;  // 40032444 mov.s f0,f12 (delay slot)

    if (exp < 0) {  // 40032448 bgezl a1,0x40032498
        // |x| < 1. The binary adds 1e30 (0x7149F2C9) and tests 0 < x+1e30 purely to raise the
        // INEXACT flag; the comparison cannot change the result for any finite x, so the host
        // keeps only the value semantics.
        if (bits < 0) {                             // 40032470 bltz a0
            return (mag > 0x007FFFFF) ? -1.0f : x;  // 4003248c lui a0,0xbf80
        }
        return 0.0f;  // 4003247c daddu a0,zero,zero
    }

    // 4003249c srav a2,0x007FFFFF,a1 -- the fraction-bit mask at this exponent.
    const std::int32_t fracMask = 0x007FFFFF >> exp;
    if ((bits & fracMask) == 0)
        return x;  // 400324a4 beq v1,zero -> already integral

    if (bits < 0)
        bits += (0x00800000 >> exp);  // 400324d8 srav / 400324dc addu
    bits &= ~fracMask;                // 400324e4 and a0,a0,v0

    float result;  // 400324e8 mtc1 a0,f12 / mtc1 a0,f0
    std::memcpy(&result, &bits, sizeof result);
    return result;
}

// Replaces fmodf (KERNEL 0x4002FE20; retail 0x40031570):
inline float fmodf(float x, float y) {
    return std::fmodf(x, y);
}

// Exact port of powf (PREVIEW KERNEL 0x4002FE38), all five instructions:
// UPGRADED: mods -- powf is hookable
inline float powf(float x, float y) {
    AOM_MOD_HOOK(powf, x, y);
    return kernel::__ieee754_powf(x, y);
}

// Exact port of sinf (PREVIEW KERNEL 0x4002FCD8) -- fdlibm `s_sinf`, all 58 instructions
// UPGRADED: mods -- sinf is hookable
inline float sinf(float x) {
    AOM_MOD_HOOK(sinf, x);
    std::int32_t ix;
    std::memcpy(&ix, &x, sizeof ix);
    ix &= 0x7FFFFFFF;  // 0x4002FCE8/F4 lui/ori 0x7FFFFFFF,
                       // 0x4002FCFC and v0,a0,v0

    // 0x4002FCEC/F8 lui/ori 0x3F490FD8 (PI/4) / 0x4002FD00 slt v1,v1,v0 / 0x4002FD04 bne.
    if (ix <= 0x3F490FD8) {
        return kernel::__kernel_sinf(x, 0.0f, 0);  // 0x4002FD10 jal 0x40032318
    }

    float y[2];
    const int n = kernel::__ieee754_rem_pio2f(x, y);  // 0x4002FD20 jal 0x400314E0

    switch (n & 3) {
    case 0:
        return kernel::__kernel_sinf(y[0], y[1], 1);  // 0x4002FD64 jal 0x40032318
    case 1:
        return kernel::__kernel_cosf(y[0], y[1]);  // 0x4002FD7C jal 0x40031960
    case 2:
        return -kernel::__kernel_sinf(y[0], y[1], 1);  // 0x4002FD94 jal 0x40032318
    default:
        return -kernel::__kernel_cosf(y[0], y[1]);  // 0x4002FDA8 jal 0x40031960
    }
    // 0x4002FD48 `beq zero,zero,0x4002FDA8` is emitted as the fallthrough of the `a0 == 0` test
    // but is UNREACHABLE: n&3 == 1 was already taken at 0x4002FD30 and n&3 >= 2 at 0x4002FD38, so
    // a0 can only be 0 there.  Recorded rather than ported -- it has no reachable behaviour.
}

inline double sqrt(double x) {
    return std::sqrt(x);
}

inline float sqrtf(float x) {
    return ::vu0::ps2_sqrtf(x);
}

}  // namespace kernel
