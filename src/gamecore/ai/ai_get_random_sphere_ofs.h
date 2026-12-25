#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL

namespace gamecore {
// Exact port of AI_GetRandomSphereOfs (PREVIEW GAMECORE 0x40189A90):
// UPGRADED: mods -- AI_GetRandomSphereOfs is hookable
inline void AI_GetRandomSphereOfs(float minRadius, float maxRadius, float* out) {
    AOM_MOD_HOOK(AI_GetRandomSphereOfs, minRadius, maxRadius, out);
    // 40189ab0/bc/c4 -- f24 = minRadius, f22 = maxRadius, then f22 = maxRadius - minRadius.
    const float range = maxRadius - minRadius;  // 40189ac4 sub.s f22,f22,f24

    // Draw 1 -> azimuth.  The doubling sits in the SECOND jal's delay slot, so it consumes the
    // FIRST call's f0: the classic "delay slot captures the previous result" shape.
    const float rnd1 = iosGetRandom();  // 40189ac8 jal 40011f8 iosGetRandom
    float azimuth = rnd1 + rnd1;        // 40189ad4 add.s f21,f0,f0

    const float rnd2 = iosGetRandom();  // 40189ad0 jal iosGetRandom
    float elevation = rnd2 + rnd2;      // 40189ad8 add.s f20,f0,f0

    // The three FPU constants, built by lui/ori into f0, f23, f25.
    const float kOne = 1.0f;       // 40189adc/e0  0x3F800000
    const float kPi = 3.1415925f;  // 40189ae4/e8/ec 0x40490FDA
    const float k32k = 32768.0f;   // 40189af0/f4  0x47000000

    azimuth = azimuth * kPi;  // 40189af8 mul.s f21,f21,f23

    // Draw 3 -> radius.  Again the delay slot runs BEFORE the call lands, so `elevation - 1.0f`
    // uses the 1.0f still in f0, and only the instruction after the call sees the new draw.
    const float rnd3 = iosGetRandom();        // 40189afc jal iosGetRandom
    elevation = elevation - kOne;
    const float scaled = range * rnd3;
    azimuth = azimuth * k32k;
    elevation = elevation * kPi;
    const float radius = minRadius + scaled;

    // Multiply by pi then divide by pi again.  Kept exactly as emitted rather than cancelled:
    // these are single-precision ops, so the round trip is not the identity and folding it would
    // change the low bits that decide which of the 65536 table slots the angle lands in.
    azimuth = ::vu0::ps2_div(azimuth, kPi);      // 40189b1c div.s f21,f21,f23
    elevation = elevation * k32k;                // 40189b20 mul.s f20,f20,f25
    elevation = ::vu0::ps2_div(elevation, kPi);  // 40189b2c div.s f20,f20,f23

    // cvt.w.s + mfc1 + `sll 16` / `sra 16` == truncate to int32, then narrow to int16.  The EE
    // FPU's rounding mode is fixed at round-toward-zero, so a C cast is the exact conversion.
    const int16_t elevAngle = static_cast<int16_t>(static_cast<int32_t>(elevation));  // 40189b30..3c -> s0
    const int16_t azimAngle = static_cast<int16_t>(static_cast<int32_t>(azimuth));    // 40189b4c..58 -> s1

    // KERNEL table trig on a 16-bit angle (0x10000 == one full turn), NOT libm on radians.
    // iosGetTableSin (0x40011530) is iosGetTableCos (0x40011580) with a -0x4000 bias applied to
    // the index, which is why the entry sequences differ by exactly that `lui v0,0xc000` pair.
    float acc = iosGetTableSin(elevAngle);  // 40189b40 jal iosGetTableSin (a0=s0)
    acc = acc * iosGetTableSin(azimAngle);  // 40189b5c jal (a0=s1) / 40189b68 mul
    acc = acc * radius;                     // 40189b6c mul.s f20,f20,f24
    out[0] = acc;                           // 40189b74 swc1 f20,0(s2)

    out[1] = iosGetTableSin(elevAngle) * radius;  // 40189b70 jal / b7c mul / b84 store

    float zAcc = iosGetTableSin(elevAngle);   // 40189b80 jal, result taken in the
                                              //   NEXT jal's delay slot (40189b90)
    zAcc = zAcc * iosGetTableCos(azimAngle);  // 40189b8c jal cos / 40189b94 mul
    zAcc = zAcc * radius;                     // 40189ba8 mul.s f20,f20,f24
    out[2] = zAcc;                            // 40189bbc swc1 f20,8(s2)

    // `sw zero,12(s2)` -- an INTEGER zero store, not swc1.  Same bit pattern as 0.0f.
    out[3] = 0.0f;  // 40189b9c sw zero,12(s2)
}

}  // namespace gamecore
