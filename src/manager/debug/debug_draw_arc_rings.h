#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {
int32_t glBegin(int32_t mode);  // 0x40212588

// Forward declarations of the mutually recursive functions
void debugDrawArcRings(int count, float angle, float scaleFactor, float yComponent, float increment);
void debugDrawArcRingsXY(int count, float xScale, float yScale, float angle, float yComponent);

// Exact port of debugDrawArcRings (PREVIEW MANAGER 0x40284EA0)
// Name invented: not in the binary
// UPGRADED: mods -- debugDrawArcRings is hookable
inline void debugDrawArcRings(int count, float angle, float scaleFactor, float yComponent, float increment) {
    AOM_MOD_HOOK(debugDrawArcRings, count, angle, scaleFactor, yComponent, increment);
    alignas(16) float sinCos0[4];
    alignas(16) float sinCos10[4];
    alignas(16) float sinCos20[4];
    alignas(16) float sinCos30[4];
    alignas(16) float sinCos40[4];
    alignas(16) float sinCos50[4];
    alignas(16) float sinCos60[4];
    alignas(16) float sinCos70[4];

    // Register allocation from disassembly (400d4ea4-400d4ef8)
    float f22 = angle;
    float f26 = -f22;  // 400d4eb0: neg.s f26,f22
    float f21 = increment;
    float f24 = yComponent;
    float f20 = f26;  // 400d4ed8: mov.s f20,f26
    int s2 = count;
    float f23, f25;

    glBegin(2);  // 400d4ef4: jal glBegin, a0=2

    // First loop: 400d4efc-400d4f48 (iterate from f26 to f22 by f21 steps)
    if (f26 < f22) {  // 400d4efc: c.olt.s f26,f22; bc1f skip
        do {
            ::kernel::iosGetSinCosf(sinCos0, f20);  // 400d4f10: jal iosGetSinCosf, a0=sp

            vu0::vec4f vf5 = vu0::load(sinCos0);       // 400d4f18: lqc2 vf5,0(sp)
            vu0::vec4f vf6 = vu0::qmtc2(scaleFactor);  // 400d4f1c: qmtc2 s0,vf6
            vf5 = vu0::vmulbc_xyz_x(vf5, vf6);         // 400d4f20: vmulbc.xyz.x vf5,vf5,vf6
            vu0::store(sinCos0, vf5);                  // 400d4f24: sqc2 vf5,0(sp)

            f20 += f21;              // 400d4f28: add.s f20,f20,f21
            float f12 = sinCos0[1];  // 400d4f2c: lwc1 f12,4(sp)
            float f14 = sinCos0[0];  // 400d4f30: lwc1 f14,0(sp)

            glVertex3f(f14, f24, f12);  // 400d4f34: jal glVertex3f, f13=f24

        } while (f20 < f22);  // 400d4f3c: c.olt.s f20,f22; bc1t loop
    }

    // Vertex at exact angle: 400d4f4c-400d4f78
    ::kernel::iosGetSinCosf(sinCos10, f22);  // 400d4f4c-400d4f54

    vu0::vec4f vf5_2 = vu0::load(sinCos10);      // 400d4f58: lqc2 vf5,0(v0), v0=sp+16
    vu0::vec4f vf6_2 = vu0::qmtc2(scaleFactor);  // 400d4f5c: qmtc2 s0,vf6
    vf5_2 = vu0::vmulbc_xyz_x(vf5_2, vf6_2);     // 400d4f60: vmulbc.xyz.x
    vu0::store(sinCos10, vf5_2);                 // 400d4f64: sqc2

    float f12_2 = sinCos10[1];  // 400d4f68
    float f14_2 = sinCos10[0];  // 400d4f70
    f23 = -f24;                 // 400d4f74: neg.s f23,f24

    glVertex3f(f14_2, f23, f12_2);  // 400d4f78

    glEnd();  // 400d4f80

    // Second glBegin(2) and loop: 400d4f88-400d4fe4
    glBegin(2);  // 400d4f8c
    f20 = f26;   // 400d4f7c: mov.s f20,f26

    if (f26 < f22) {  // 400d4f94: c.olt.s f26,f22; bc1f skip
        do {
            ::kernel::iosGetSinCosf(sinCos20, f20);  // 400d4fa8

            vu0::vec4f vf5_3 = vu0::load(sinCos20);      // 400d4fb0
            vu0::vec4f vf6_3 = vu0::qmtc2(scaleFactor);  // 400d4fb4
            vf5_3 = vu0::vmulbc_xyz_x(vf5_3, vf6_3);     // 400d4fb8
            vu0::store(sinCos20, vf5_3);                 // 400d4fbc

            f20 += f21;                 // 400d4fc0
            float f12_3 = sinCos20[1];  // 400d4fc4
            float f14_3 = sinCos20[0];  // 400d4fc8

            glVertex3f(f14_3, f23, f12_3);  // 400d4fcc

        } while (f20 < f22);  // 400d4fd4
    }

    // Vertex at exact angle: 400d4fe4-400d5010
    ::kernel::iosGetSinCosf(sinCos30, f22);  // 400d4fe4-400d4fec

    vu0::vec4f vf5_4 = vu0::load(sinCos30);      // 400d4ff0
    vu0::vec4f vf6_4 = vu0::qmtc2(scaleFactor);  // 400d4ff4
    vf5_4 = vu0::vmulbc_xyz_x(vf5_4, vf6_4);     // 400d4ff8
    vu0::store(sinCos30, vf5_4);                 // 400d4ffc

    float f12_4 = sinCos30[1];  // 400d5000
    float f14_4 = sinCos30[0];  // 400d5010
    f21 = 0.0f;                 // 400d5008: mtc1 zero,f21

    glVertex3f(f14_4, f23, f12_4);  // 400d500c

    glEnd();  // 400d5014

    // Calculate PI / count: 400d501c-400d5038
    float f1 = static_cast<float>(s2);  // 400d501c-400d5020: mtc1 s2,f1; cvt.s.w
    union {
        float f;
        uint32_t i;
    } pi_const;
    pi_const.i = 0x40490fda;               // 400d5024-400d502c: lui/ori PI constant
    f25 = ::vu0::ps2_div(pi_const.f, f1);  // 400d5038: div.s f25,f0,f1

    glBegin(1);  // 400d503c

    // Third loop: 400d5044-400d50d0 (iterate from 0 to f22 by f25 steps)
    if (f21 < f22) {  // 400d5044: c.olt.s f21,f22; bc1f skip
        do {
            ::kernel::iosGetSinCosf(sinCos40, f21);  // 400d505c-400d5064

            vu0::vec4f vf5_5 = vu0::load(sinCos40);      // 400d5068
            vu0::vec4f vf6_5 = vu0::qmtc2(scaleFactor);  // 400d506c
            vf5_5 = vu0::vmulbc_xyz_x(vf5_5, vf6_5);     // 400d5070
            vu0::store(sinCos40, vf5_5);                 // 400d5074

            float f12_5 = sinCos40[1];  // 400d5078
            float f14_5 = sinCos40[0];  // 400d5080-400d5084

            glVertex3f(f14_5, f24, f12_5);  // 400d5080

            ::kernel::iosGetSinCosf(sinCos50, f21);  // 400d5088-400d5090

            vu0::vec4f vf5_6 = vu0::load(sinCos50);      // 400d5094
            vu0::vec4f vf6_6 = vu0::qmtc2(scaleFactor);  // 400d5098
            vf5_6 = vu0::vmulbc_xyz_x(vf5_6, vf6_6);     // 400d509c
            vu0::store(sinCos50, vf5_6);                 // 400d50a0

            f21 += f25;                 // 400d50a4
            float f12_6 = sinCos50[1];  // 400d50a8
            float f14_6 = sinCos50[0];  // 400d50ac-400d50b0

            glVertex3f(f14_6, f23, f12_6);  // 400d50ac

        } while (f21 < f22);  // 400d50b4
    }

    // Fourth loop with epsilon: 400d50d0-400d51c0
    union {
        float f;
        uint32_t i;
    } eps;
    eps.i = 0x3727c5ac;  // 400d50d4-400d50dc: epsilon (0.00001)
    f21 = eps.f;

    if (f21 < f22) {  // 400d50e0: c.olt.s; bc1f skip
        do {
            f20 = -f21;  // 400d5154: neg.s f20,f21

            ::kernel::iosGetSinCosf(sinCos60, f20);  // 400d515c-400d5164

            vu0::vec4f vf5_7 = vu0::load(sinCos60);      // 400d5164
            vu0::vec4f vf6_7 = vu0::qmtc2(scaleFactor);  // 400d5168
            vf5_7 = vu0::vmulbc_xyz_x(vf5_7, vf6_7);     // 400d516c
            vu0::store(sinCos60, vf5_7);                 // 400d5170

            float f12_7 = sinCos60[1];  // 400d5174
            float f14_7 = sinCos60[0];  // 400d517c-400d5180

            glVertex3f(f14_7, f24, f12_7);  // 400d517c

            ::kernel::iosGetSinCosf(sinCos70, f20);  // 400d5184-400d518c

            vu0::vec4f vf5_8 = vu0::load(sinCos70);      // 400d5190
            vu0::vec4f vf6_8 = vu0::qmtc2(scaleFactor);  // 400d5194
            vf5_8 = vu0::vmulbc_xyz_x(vf5_8, vf6_8);     // 400d5198
            vu0::store(sinCos70, vf5_8);                 // 400d519c

            f21 += f25;                 // 400d51a0
            float f12_8 = sinCos70[1];  // 400d51a4
            float f14_8 = sinCos70[0];  // 400d51a8-400d51b0

            glVertex3f(f14_8, f23, f12_8);  // 400d51ac

        } while (f21 < f22);  // 400d51b4: c.olt.s; bc1tl (LIKELY)
    }

    // Final two vertices: 400d51c8-400d5224
    ::kernel::iosGetSinCosf(sinCos60, f26);  // 400d51cc-400d51d4

    vu0::vec4f vf5_9 = vu0::load(sinCos60);      // 400d51d8
    vu0::vec4f vf6_9 = vu0::qmtc2(scaleFactor);  // 400d51dc
    vf5_9 = vu0::vmulbc_xyz_x(vf5_9, vf6_9);     // 400d51e0
    vu0::store(sinCos60, vf5_9);                 // 400d51e4

    float f12_9 = sinCos60[1];  // 400d51e8
    float f14_9 = sinCos60[0];  // 400d51f0-400d51f4

    glVertex3f(f14_9, f24, f12_9);  // 400d51f0

    ::kernel::iosGetSinCosf(sinCos70, f26);  // 400d51f8-400d5200

    vu0::vec4f vf5_10 = vu0::load(sinCos70);      // 400d5204
    vu0::vec4f vf6_10 = vu0::qmtc2(scaleFactor);  // 400d5208
    vf5_10 = vu0::vmulbc_xyz_x(vf5_10, vf6_10);   // 400d520c
    vu0::store(sinCos70, vf5_10);                 // 400d5210

    float f12_10 = sinCos70[1];  // 400d5214
    float f14_10 = sinCos70[0];  // 400d521c-400d5220

    glVertex3f(f14_10, f23, f12_10);  // 400d521c

    glEnd();  // 400d5224

    // Epilogue (register restores): 400d522c-400d5260, jr ra at 400d5260, delay slot at 400d5264
}

// Exact port of debugDrawArcRingsXY (PREVIEW MANAGER 0x40285268)
// Name invented: not in the binary
// UPGRADED: mods -- debugDrawArcRingsXY is hookable
inline void debugDrawArcRingsXY(int count, float xScale, float yScale, float angle, float yComponent) {
    AOM_MOD_HOOK(debugDrawArcRingsXY, count, xScale, yScale, angle, yComponent);
    alignas(16) float sinCos0[4];
    alignas(16) float sinCos10[4];
    alignas(16) float sinCos20[4];
    alignas(16) float sinCos30[4];
    alignas(16) float sinCos40[4];
    alignas(16) float sinCos50[4];

    // Register allocation (400d526c-400d52ac)
    int s0 = count;
    float f23 = angle;
    float f22 = yComponent;
    float f20, f21, f24;

    glBegin(1);  // 400d52a8: jal glBegin, a0=1

    // Six initial glVertex3f calls: 400d52b0-400d53d0
    // Call 1: angle with xScale
    ::kernel::iosGetSinCosf(sinCos0, f23);  // 400d52b4-400d52b8

    vu0::vec4f vf5_1 = vu0::load(sinCos0);    // 400d52bc
    vu0::vec4f vf6_1 = vu0::qmtc2(xScale);    // 400d52c0: qmtc2 s1,vf6
    vf5_1 = vu0::vmulbc_xyz_x(vf5_1, vf6_1);  // 400d52c4
    vu0::store(sinCos0, vf5_1);               // 400d52c8

    float f12_1 = sinCos0[1];  // 400d52cc
    float f14_1 = sinCos0[0];  // 400d52d8

    glVertex3f(f14_1, f22, f12_1);  // 400d52d4

    // Call 2: angle with yScale
    ::kernel::iosGetSinCosf(sinCos10, f23);  // 400d52e0-400d52e8

    vu0::vec4f vf5_2 = vu0::load(sinCos10);   // 400d52ec
    vu0::vec4f vf6_2 = vu0::qmtc2(yScale);    // 400d52f0: qmtc2 s2,vf6
    vf5_2 = vu0::vmulbc_xyz_x(vf5_2, vf6_2);  // 400d52f4
    vu0::store(sinCos10, vf5_2);              // 400d52f8

    f20 = -f23;                 // 400d52fc: neg.s f20,f23
    float f12_2 = sinCos10[1];  // 400d5300
    float f14_2 = sinCos10[0];  // 400d5304

    glVertex3f(f14_2, f22, f12_2);  // 400d5308

    // Call 3: -angle with xScale
    ::kernel::iosGetSinCosf(sinCos20, f20);  // 400d5314-400d5318

    vu0::vec4f vf5_3 = vu0::load(sinCos20);   // 400d531c
    vu0::vec4f vf6_3 = vu0::qmtc2(xScale);    // 400d5324
    vf5_3 = vu0::vmulbc_xyz_x(vf5_3, vf6_3);  // 400d5328
    vu0::store(sinCos20, vf5_3);              // 400d532c

    float f12_3 = sinCos20[1];  // 400d5330
    float f14_3 = sinCos20[0];  // 400d533c

    glVertex3f(f14_3, f22, f12_3);  // 400d5338

    // Call 4: -angle with yScale
    ::kernel::iosGetSinCosf(sinCos30, f20);  // 400d5344-400d5348

    vu0::vec4f vf5_4 = vu0::load(sinCos30);   // 400d534c
    vu0::vec4f vf6_4 = vu0::qmtc2(yScale);    // 400d5354
    vf5_4 = vu0::vmulbc_xyz_x(vf5_4, vf6_4);  // 400d5358
    vu0::store(sinCos30, vf5_4);              // 400d535c

    float f12_4 = sinCos30[1];  // 400d5360
    float f14_4 = sinCos30[0];  // 400d536c

    glVertex3f(f14_4, f22, f12_4);  // 400d5368

    // Call 5: zero angle with xScale
    ::kernel::iosGetSinCosf(sinCos40, 0.0f);  // 400d5374-400d5378, f12=0 at 400d5370

    vu0::vec4f vf5_5 = vu0::load(sinCos40);   // 400d537c
    vu0::vec4f vf6_5 = vu0::qmtc2(xScale);    // 400d5384
    vf5_5 = vu0::vmulbc_xyz_x(vf5_5, vf6_5);  // 400d5388
    vu0::store(sinCos40, vf5_5);              // 400d538c

    float f12_5 = sinCos40[1];  // 400d5390
    float f14_5 = sinCos40[0];  // 400d539c

    glVertex3f(f14_5, f22, f12_5);  // 400d5398

    // Call 6: zero angle with yScale
    ::kernel::iosGetSinCosf(sinCos50, 0.0f);  // 400d53a4-400d53a8, f12=0 at 400d53a0

    vu0::vec4f vf5_6 = vu0::load(sinCos50);   // 400d53ac
    vu0::vec4f vf6_6 = vu0::qmtc2(yScale);    // 400d53b4
    vf5_6 = vu0::vmulbc_xyz_x(vf5_6, vf6_6);  // 400d53b8
    vu0::store(sinCos50, vf5_6);              // 400d53bc

    float f12_6 = sinCos50[1];  // 400d53c0
    f21 = 0.0f;                 // 400d53c8: mtc1 zero,f21
    float f14_6 = sinCos50[0];  // 400d53d0

    glVertex3f(f14_6, f22, f12_6);  // 400d53cc

    glEnd();  // 400d53d4

    // Calculate PI / count: 400d53dc-400d53f8
    float f1 = static_cast<float>(s0);  // 400d53dc-400d53e0: mtc1 s0,f1; cvt.s.w
    union {
        float f;
        uint32_t i;
    } pi_const;
    pi_const.i = 0x40490fda;               // 400d53e4-400d53ec: PI
    f24 = ::vu0::ps2_div(pi_const.f, f1);  // 400d53f8: div.s f24,f0,f1

    glBegin(1);  // 400d53fc

    // First loop: 400d5404-400d5478 (iterate from 0 to f23 by f24 steps)
    if (f21 < f23) {  // 400d5404: c.olt.s f21,f23; bc1f skip
        do {
            ::kernel::iosGetSinCosf(sinCos0, f21);  // 400d5418-400d541c

            vu0::vec4f vf5_7 = vu0::load(sinCos0);    // 400d5420
            vu0::vec4f vf6_7 = vu0::qmtc2(xScale);    // 400d5424
            vf5_7 = vu0::vmulbc_xyz_x(vf5_7, vf6_7);  // 400d5428
            vu0::store(sinCos0, vf5_7);               // 400d542c

            float f12_7 = sinCos0[1];  // 400d5430
            float f14_7 = sinCos0[0];  // 400d543c

            glVertex3f(f14_7, f22, f12_7);  // 400d5438

            ::kernel::iosGetSinCosf(sinCos10, f21);  // 400d5444-400d5448

            vu0::vec4f vf5_8 = vu0::load(sinCos10);   // 400d544c
            vu0::vec4f vf6_8 = vu0::qmtc2(yScale);    // 400d5450
            vf5_8 = vu0::vmulbc_xyz_x(vf5_8, vf6_8);  // 400d5454
            vu0::store(sinCos10, vf5_8);              // 400d5458

            f21 += f24;                 // 400d545c
            float f12_8 = sinCos10[1];  // 400d5460
            float f14_8 = sinCos10[0];  // 400d5464

            glVertex3f(f14_8, f22, f12_8);  // 400d5468

        } while (f21 < f23);  // 400d5470
    }

    // Epsilon loop: 400d547c-400d5508
    union {
        float f;
        uint32_t i;
    } eps;
    eps.i = 0x3727c5ac;  // 400d547c-400d5484: epsilon
    f21 = eps.f;

    if (f21 < f23) {  // 400d5488: c.olt.s; bc1f skip
        do {
            f20 = -f21;  // 400d5498: neg.s f20,f21

            ::kernel::iosGetSinCosf(sinCos0, f20);  // 400d54a4-400d54a8

            vu0::vec4f vf5_9 = vu0::load(sinCos0);    // 400d54ac
            vu0::vec4f vf6_9 = vu0::qmtc2(xScale);    // 400d54b0
            vf5_9 = vu0::vmulbc_xyz_x(vf5_9, vf6_9);  // 400d54b4
            vu0::store(sinCos0, vf5_9);               // 400d54b8

            float f12_9 = sinCos0[1];  // 400d54bc
            float f14_9 = sinCos0[0];  // 400d54c8

            glVertex3f(f14_9, f22, f12_9);  // 400d54c4

            ::kernel::iosGetSinCosf(sinCos10, f20);  // 400d54cc-400d54d4

            vu0::vec4f vf5_10 = vu0::load(sinCos10);     // 400d54d8
            vu0::vec4f vf6_10 = vu0::qmtc2(yScale);      // 400d54dc
            vf5_10 = vu0::vmulbc_xyz_x(vf5_10, vf6_10);  // 400d54e0
            vu0::store(sinCos10, vf5_10);                // 400d54e4

            f21 += f24;                  // 400d54e8
            float f12_10 = sinCos10[1];  // 400d54ec
            float f14_10 = sinCos10[0];  // 400d54f0

            glVertex3f(f14_10, f22, f12_10);  // 400d54f4

        } while (f21 < f23);  // 400d54fc: c.olt.s; bc1tl (LIKELY)
    }

    glEnd();  // 400d5508

    // Epilogue (register restores): 400d5510-400d5534, jr ra at 400d5538, delay slot at 400d553c
}

}  // namespace manager
