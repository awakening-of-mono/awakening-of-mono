#pragma once

#include <cstdint>
#include <cstring>

// Exact port of debugDrawEllipticalCylinderSectorWire (PREVIEW MANAGER 0x40285540)
// Name invented: not in the binary

namespace manager {

extern void glBlendFunc(int32_t srcFactor, int64_t dstFactor);

inline void debugDrawArcRings(int a0, float f12, float f13, float f14, float f15);
inline void debugDrawArcRingsXY(int a0, float f12, float f13, float f14, float f15);

inline void debugDrawEllipticalCylinderSectorWire(float* vec4_arg3, float* vec2_arg4) {
    uint32_t a0, a1;
    float f20, f21, f22;
    float f12, f13, f14, f15;

    // Prologue - save registers
    // UNRECOVERABLE: arg4 is passed in register $8 (a4 in n64 ABI, shown as t0 in disasm)
    // Load arguments: s0 = vec4_arg4, s1 = vec2_arg3
    float* color = vec4_arg3;       // the vec4 param (its NAME suffix was crossed)
    float* sectorSize = vec2_arg4;  // the vec2 param

    // Push display list layer
    a0 = 23;
    ::kernel::iosDlPushLayer(a0);

    // Load vec4 from s0
    f15 = color[3];
    f12 = color[0];
    f13 = color[1];
    f21 = 1.0f;  // 0x3f800000
    f14 = color[2];

    // Set color
    glColor4f(f12, f13, f14, f15);

    // Begin drawing mode 8
    a0 = 8;
    glBegin(a0);

    // Set blend function
    a0 = 5;
    a1 = 6;
    glBlendFunc(a0, a1);

    glEnd();

    // Setup constants
    f22 = 0.5f;  // 0x3f000000

    // Begin drawing mode 1
    a0 = 1;
    glBegin(a0);

    // Draw first vertex
    f20 = 0.0f;
    f12 = f20;
    f14 = f21;
    f13 = f20;
    glVertex3f(f12, f13, f14);

    // Draw second vertex
    f12 = f20;
    f14 = sectorSize[0];
    f20 = 0x1.41b2f4p-2f;  // 0x3ea0d97a
    f13 = f12;
    glVertex3f(f12, f13, f14);

    glEnd();

    // Draw using unnamed function 0x40284ea0
    f12 = sectorSize[1];
    f13 = f21;
    f14 = f20;
    f15 = f21;
    f12 = f12 * f22;
    a0 = 2;
    debugDrawArcRings(a0, f12, f13, f14, f15);

    // Second call to 0x40284ea0
    f12 = sectorSize[1];
    f13 = sectorSize[0];
    f14 = f20;
    f12 = f12 * f22;
    f15 = f21;
    a0 = 2;
    debugDrawArcRings(a0, f12, f13, f14, f15);

    // Call to 0x40285268
    f14 = sectorSize[1];
    f13 = sectorSize[0];
    f12 = f21;
    f14 = f14 * f22;
    f15 = f21;
    a0 = 2;
    debugDrawArcRingsXY(a0, f12, f13, f14, f15);

    // Second call to 0x40285268
    f14 = sectorSize[1];
    f13 = sectorSize[0];
    f12 = f21;
    f14 = f14 * f22;
    f15 = -1.0f;  // 0xbf800000
    a0 = 2;
    debugDrawArcRingsXY(a0, f12, f13, f14, f15);

    // Epilogue - restore registers and tail call to iosDlPopLayer
    ::kernel::iosDlPopLayer();
}

}  // namespace manager

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

// Exact port of debugDrawConeRing (PREVIEW MANAGER 0x40285680)
// Name invented: not in the binary

namespace manager {

inline void debugDrawConeRing(int num_segments_a0, float end_angle_f12, float radius_f13, float step_f14,
                              int num_rings_a1) {
    alignas(16) float sp[48];  // 192-byte stack frame
    vu0::vec4f vf5, vf6;

    const float angleMax = end_angle_f12;
    const float angleMin = -end_angle_f12;
    const float step = step_f14;
    const float pi = 0x1.921fb4p+1f;  // 0x40490FDA
    const float segStep = ::vu0::ps2_div(pi, static_cast<float>(num_segments_a0));

    float ringAngle = 0.0f;
    do {
        ::kernel::iosGetSinCosf(&sp[0], ringAngle);
        glBegin(2);

        float sweep = angleMin;
        if (sweep < angleMax) {
            do {
                ::kernel::iosGetSinCosf(&sp[4], sweep);
                vf5 = vu0::load(&sp[4]);
                vf6 = vu0::qmtc2(radius_f13);
                vf5 = vu0::vmulbc_xyz_x(vf5, vf6);
                vu0::store(&sp[4], vf5);

                sweep += step;
                glVertex3f(sp[1] * sp[5], sp[0] * sp[5], sp[4]);  // 0x4028D9C8 lwc1 f13,20(sp)
            } while (sweep < angleMax);
        }

        ::kernel::iosGetSinCosf(&sp[4], angleMax);
        vf5 = vu0::load(&sp[4]);
        vf6 = vu0::qmtc2(radius_f13);
        vf5 = vu0::vmulbc_xyz_x(vf5, vf6);
        vu0::store(&sp[4], vf5);

        ringAngle += segStep;
        glVertex3f(sp[1] * sp[5], sp[0] * sp[5], sp[4]);

        glEnd();
    } while (ringAngle < pi);

    ::kernel::iosGetSinCosf(&sp[4], angleMax);
    glBegin(2);
    {
        const float fullCircle = 0x1.921fb4p+2f;  // 0x40C90FDA
        float sweep = 0.0f;
        do {
            ::kernel::iosGetSinCosf(&sp[8], sweep);
            vf5 = vu0::load(&sp[8]);
            vf6 = vu0::qmtc2(radius_f13 * sp[5]);
            vf5 = vu0::vmulbc_xyz_x(vf5, vf6);
            vu0::store(&sp[8], vf5);

            sweep += step;
            glVertex3f(sp[8], sp[9], radius_f13 * sp[4]);
        } while (sweep <= fullCircle);
    }
    glEnd();

    ringAngle = 0.0f;
    const float ringStep = ::vu0::ps2_div(pi, static_cast<float>(num_rings_a1));
    if (ringAngle < angleMax) {
        const float fullCircle = 0x1.921fb4p+2f;  // 0x40C90FDA
        do {
            ::kernel::iosGetSinCosf(&sp[12], ringAngle);
            vf5 = vu0::load(&sp[12]);
            vf6 = vu0::qmtc2(radius_f13);
            vf5 = vu0::vmulbc_xyz_x(vf5, vf6);
            vu0::store(&sp[12], vf5);

            float sweep = 0.0f;
            glBegin(2);
            do {
                const float sampleAngle = sweep;
                sweep += step;
                ::kernel::iosGetSinCosf(&sp[16], sampleAngle);
                glVertex3f(sp[16] * sp[13], sp[17] * sp[13], sp[12]);
            } while (sweep <= fullCircle);
            glEnd();
            ringAngle += ringStep;
        } while (ringAngle < angleMax);
    }
}

}  // namespace manager
