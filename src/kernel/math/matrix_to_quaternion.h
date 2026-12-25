#pragma once

#include "../kernel_decls.h"

namespace kernel {

// Exact port of matrixToQuaternionShoemake (PREVIEW KERNEL 0x4000DA90)
// Name invented: not in the binary
// UPGRADED: mods -- matrixToQuaternionShoemake is hookable
inline void matrixToQuaternionShoemake(float* out, const float* m) {
    AOM_MOD_HOOK(matrixToQuaternionShoemake, out, m);
    const float* t0 = m;
    float f0, f1, f2, f3, f4, f5 = 0.0f;

    // Load diagonal elements
    f3 = t0[0];   // M(0,0) at offset 0
    f2 = t0[5];   // M(1,1) at offset 20 / 4 = 5
    f4 = t0[10];  // M(2,2) at offset 40 / 4 = 10

    // Compute trace
    f0 = f3 + f2;
    f1 = f0 + f4;

    if (!(f5 < f1)) {  // bc1f: if trace <= 0
        // Shoemake pivot branch
        uint32_t i = (f3 < f2) ? 1 : 0;

        // Check if M(2,2) > M(i,i)
        uint32_t idx = i * 5;  // i * (4 + 1)
        f0 = t0[idx];
        if (f0 < f4) {
            i = 2;
        }

        // nxt[] table at 0x40033008
        static const uint32_t nxt[3] = {1, 2, 0};

        uint32_t j = nxt[i];
        uint32_t k = nxt[j];

        // Compute s = sqrt((M(i,i) - (M(j,j) + M(k,k))) + 1)
        uint32_t jIdx = j * 5;
        uint32_t kIdx = k * 5;
        f2 = t0[i * 5];  // M(i,i)
        f1 = t0[jIdx];   // M(j,j)
        f0 = t0[kIdx];   // M(k,k)
        f1 = f1 + f0;
        f2 = f2 - f1;
        f2 = f2 + 1.0f;
        f3 = ::vu0::ps2_sqrt(f2);

        // qt[i] = s * 0.5
        uint32_t iOut = i * 4;
        f0 = f3 * 0.5f;
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(out) + iOut) = f0;

        // if (s != 0) s = 0.5 / s
        if (f3 != 0.0f) {
            f4 = ::vu0::ps2_div(0.5f, f3);
        } else {
            f4 = 0.0f;
        }

        // w = (M(j,k) - M(k,j)) * s
        uint32_t jkIdx = j * 4 + k;
        uint32_t kjIdx = k * 4 + j;
        f0 = t0[kjIdx];  // 0x4000DC0C lwc1 f0,0(v1), v1 = (4k + j)*4
        f1 = t0[jkIdx];  // 0x4000DC10 lwc1 f1,0(v0), v0 = (4j + k)*4
        f1 = f1 - f0;    // 0x4000DC20 sub.s f1,f1,f0 = M(j,k) - M(k,j)
        f1 = f1 * f4;
        out[3] = f1;  // w at offset 12

        // qt[j] = (M(i,j) + M(j,i)) * s
        uint32_t ijIdx = i * 4 + j;
        uint32_t jiIdx = j * 4 + i;
        f1 = t0[ijIdx];
        f0 = t0[jiIdx];
        f0 = f0 + f1;
        f0 = f0 * f4;
        uint32_t jOut = j * 4;
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(out) + jOut) = f0;

        // qt[k] = (M(i,k) + M(k,i)) * s
        uint32_t ikIdx = i * 4 + k;
        uint32_t kiIdx = k * 4 + i;
        f1 = t0[ikIdx];
        f0 = t0[kiIdx];
        f1 = f1 + f0;
        f1 = f1 * f4;
        uint32_t kOut = k * 4;
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(out) + kOut) = f1;
        return;
    }

    // Trace > 0 path
    f0 = f1 + 1.0f;
    f3 = ::vu0::ps2_sqrt(f0);

    f2 = f3 * 0.5f;
    f4 = ::vu0::ps2_div(0.5f, f3);

    out[3] = f2;  // w at offset 12

    // x = (M(1,2) - M(2,1)) * inv
    f1 = t0[9];  // M(2,1) at offset 36 / 4 = 9
    f0 = t0[6];  // M(1,2) at offset 24 / 4 = 6
    f0 = f0 - f1;
    f0 = f0 * f4;
    out[0] = f0;

    // y = (M(2,0) - M(0,2)) * inv
    f0 = t0[2];  // M(0,2) at offset 8 / 4 = 2
    f1 = t0[8];  // M(2,0) at offset 32 / 4 = 8
    f1 = f1 - f0;
    f1 = f1 * f4;
    out[1] = f1;

    // z = (M(0,1) - M(1,0)) * inv
    f2 = t0[4];  // M(1,0) at offset 16 / 4 = 4
    f0 = t0[1];  // M(0,1) at offset 4 / 4 = 1
    f0 = f0 - f2;
    f0 = f0 * f4;
    out[2] = f0;
}

}  // namespace kernel
