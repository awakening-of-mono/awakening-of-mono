#pragma once
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

int32_t* GetGlDebugSw();

// Exact port of debugDrawConeSectionWire (PREVIEW MANAGER 0x40285938)
// Name invented: not in the binary
// UPGRADED: mods -- debugDrawConeSectionWire is hookable
inline void debugDrawConeSectionWire(uint8_t* colorRgba_a0, float endAngle, float f13, float f14) {
    AOM_MOD_HOOK(debugDrawConeSectionWire, colorRgba_a0, endAngle, f13, f14);
    const float* const color = reinterpret_cast<const float*>(colorRgba_a0);

    // Of the 160-byte frame only sp+0..sp+63 is data: the two iosGetSinCosf quadwords at sp+0
    // and sp+16, and their scaled copies at sp+32 (by f13) and sp+48 (by f14).
    alignas(16) float sinCos0[4];
    alignas(16) float sinCos10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];

    const float f22 = endAngle;
    const float ringStep = 0x1.41b2f4p-2f;     // 0x3EA0D97A @0x400D59A4/A8
    const float quarterTurn = 0x1.921fb4p+0f;  // 0x3FC90FDA @0x400D59C0/C4 -- one ulp below pi/2
    const float fullTurn = 0x1.921fb4p+2f;     // 0x40C90FDA @0x400D59DC/E0 -- one ulp below 2*pi

    ::kernel::iosDlPushLayer(23);

    ::glColor4f(color[0], color[1], color[2], color[3]);

    glBegin(8);
    glBlendFunc(5, 6);
    ::glEnd();

    glBegin(1);
    ::glVertex3f(0.0f, 0.0f, f14);
    ::glVertex3f(0.0f, 0.0f, f13);
    ::glEnd();

    debugDrawConeRing(2, f22, f13, ringStep, 4);
    debugDrawConeRing(2, f22, f14, ringStep, 4);

    float spokeAngle = 0.0f;
    do {
        ::kernel::iosGetSinCosf(sinCos0, spokeAngle);
        ::kernel::iosGetSinCosf(sinCos10, f22);

        glBegin(1);

        // 0x400D5A68/78 `qmtc2 s2,vf6` / `qmtc2 s1,vf6`: s2 and s1 hold the f13 and f14
        // arguments' bit patterns from the entry `mfc1` pair, so only lane .x is consumed.
        vu0::vec4f vf5 = vu0::load(sinCos10);
        vf5 = vu0::vmulbc_xyz_x(vf5, vu0::qmtc2(f13));
        vu0::store(sp20, vf5);

        vf5 = vu0::load(sinCos10);
        vf5 = vu0::vmulbc_xyz_x(vf5, vu0::qmtc2(f14));
        vu0::store(sp30, vf5);

        spokeAngle += quarterTurn;

        ::glVertex3f(sinCos0[1] * sp30[1], sinCos0[0] * sp30[1], sp30[0]);
        ::glVertex3f(sinCos0[1] * sp20[1], sinCos0[0] * sp20[1], sp20[0]);

        ::glEnd();
    } while (spokeAngle < fullTurn);

    ::kernel::iosDlPopLayer();
}

}  // namespace manager
