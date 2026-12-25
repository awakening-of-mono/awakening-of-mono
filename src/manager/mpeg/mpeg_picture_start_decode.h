#pragma once
#include <cstdint>

namespace manager {

// Exact port of mpegPictureStartDecode (PREVIEW MANAGER 0x402EBBF0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegPictureStartDecode is hookable
inline void mpegPictureStartDecode(uint8_t* a0, int32_t* a1, const int32_t* a2, int32_t a3, int32_t t0) {
    AOM_MOD_HOOK(mpegPictureStartDecode, a0, a1, a2, a3, t0);
    uint32_t v0, v1, v2, v3, a2_val, a3_val;
    int32_t temp;

    // Read mode flag from a0+388
    v1 = *reinterpret_cast<uint32_t*>(a0 + 388);

    if (v1 == 3) {
        // Mode 3: check additional flag at a0+392
        v0 = *reinterpret_cast<uint32_t*>(a0 + 392);

        if (v0 != 0) {
            // Path 1: Full precision mode (0x4013BC0C-0x4013BC94)
            v2 = static_cast<uint32_t>(a2[0]);
            v3 = static_cast<uint32_t>(a2[1]);

            // a1[0] = (a3 <= 0 ? a3/2 : (a3+1)/2) + a2[0]
            if (a3 <= 0) {
                temp = a3 >> 1;
            } else {
                temp = (a3 + 1) >> 1;
            }
            a1[0] = temp + static_cast<int32_t>(v2);

            // a1[1] = (t0 <= 0 ? t0/2 : (t0+1)/2) + a2[1] - 1
            if (t0 <= 0) {
                temp = t0 >> 1;
            } else {
                temp = (t0 + 1) >> 1;
            }
            a1[1] = temp + static_cast<int32_t>(v3) - 1;

            // a1[2] = (a3*2 + a3 + (a3 > 0 ? 1 : 0)) / 2 + a2[0]
            temp = a3 * 2 + a3;
            if (a3 > 0) {
                temp += 1;
            }
            a1[2] = (temp >> 1) + static_cast<int32_t>(v2);

            // a1[3] = (t0*2 + t0 + (t0 > 0 ? 1 : 0)) / 2 + a2[1] + 1
            temp = t0 * 2 + t0;
            if (t0 > 0) {
                temp += 1;
            }
            a1[3] = (temp >> 1) + static_cast<int32_t>(v3) + 1;
            return;
        } else {
            // Path 2: Half resolution mode (0x4013BC98-0x4013BD0C)
            v2 = static_cast<uint32_t>(a2[0]);

            // a1[0] = (a3*2 + (a3 > 0 ? 1 : 0)) / 2 + a2[0]
            v0 = static_cast<uint32_t>(a3 << 1);
            if (a3 > 0) {
                v0 += 1;
            }
            a1[0] = static_cast<int32_t>(v0 >> 1) + static_cast<int32_t>(v2);

            // a1[1] = (t0*3 + (t0 > 0 ? 1 : 0)) / 2 + a2[1] - 1
            v3 = static_cast<uint32_t>(a2[1]);
            temp = t0 * 2 + t0;
            if (t0 > 0) {
                temp += 1;
            }
            a1[1] = (temp >> 1) + static_cast<int32_t>(v3) - 1;

            // a1[2] = (a3 <= 0 ? a3/2 : (a3+1)/2) + a2[0]
            if (a3 <= 0) {
                temp = a3 >> 1;
            } else {
                temp = (a3 + 1) >> 1;
            }
            a1[2] = temp + static_cast<int32_t>(v2);

            // a1[3]: branches merge to common epilogue at 0x4013BC84
            if (t0 <= 0) {
                temp = t0 >> 1;
            } else {
                temp = (t0 + 1) >> 1;
            }
            a2_val = static_cast<uint32_t>(a2[1]);
            a1[3] = temp + static_cast<int32_t>(a2_val) + 1;
            return;
        }
    }

    // Path 3: Default mode (v1 != 3) (0x4013BD10-0x4013BD74)
    v2 = static_cast<uint32_t>(a2[0]);
    a2_val = static_cast<uint32_t>(a2[1]);

    // a1[0] = (a3 <= 0 ? a3/2 : (a3+1)/2) + a2[0]
    if (a3 <= 0) {
        temp = a3 >> 1;
    } else {
        temp = (a3 + 1) >> 1;
    }
    a1[0] = temp + static_cast<int32_t>(v2);

    // a1[1] calculation
    if (t0 <= 0) {
        temp = t0 >> 1;
    } else {
        temp = (t0 + 1) >> 1;
    }
    a3_val = temp + a2_val;
    a1[1] = static_cast<int32_t>(a3_val);

    // Check mode flag again at a0+388
    v0 = *reinterpret_cast<uint32_t*>(a0 + 388);
    if (v0 == 1) {
        a1[1] = static_cast<int32_t>(a3_val) - 1;
    } else {
        a1[1] = static_cast<int32_t>(a3_val) + 1;
    }
}

}  // namespace manager
