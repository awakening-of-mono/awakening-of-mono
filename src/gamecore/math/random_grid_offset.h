#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../ai/ai_util/animal_work_struct.h"

// Exact port of computeRandomGridOffset (RETAIL GAMECORE 0x401AB858)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019B270 -- retail takes three arguments (preview a0/a3/t0) and wraps the counter at out+0x10 to 100 above 0xFFFFFF.
// UPGRADED: mods -- computeRandomGridOffset is hookable
inline void computeRandomGridOffset(void* outOffset, const ::gamecore::AnimalLayout* layout,
                                    ::gamecore::KitePathWork* kitePathWork) {
    AOM_MOD_HOOK(computeRandomGridOffset, outOffset, layout, kitePathWork);
    using namespace vu0;

    uint8_t* out = reinterpret_cast<uint8_t*>(outOffset);
    const uint8_t* in = reinterpret_cast<const uint8_t*>(layout);

    vec4f origOut = load(out);

    float cellSize = layout->radius;
    cellSize = cellSize * 0.70710677f;  // 0x3f3504f3
    cellSize = cellSize + cellSize;
    cellSize = cellSize * (1.0f / 3.0f);

    int32_t gridCell = kitePathWork->gridCell;

    alignas(16) uint8_t buf1[16];
    alignas(16) uint8_t buf2[16];
    std::memset(buf1, 0, 16);
    std::memset(buf2, 0, 16);
    *reinterpret_cast<float*>(buf1 + 12) = 1.0f;
    *reinterpret_cast<float*>(buf2 + 12) = 1.0f;

    // RETAIL .data 0x40232478; the host maps the preview data image, so the bytes are spelled here.
    static constexpr int32_t table[45] = {2, 2, 2, 2, 7, 3, 3, 3, 3, 6, 8, 8, 8, 8, 3, 7, 7, 7, 7, 8, 1, 3, 5,
                                          7, 7, 1, 1, 1, 1, 0, 0, 0, 0, 0, 5, 5, 5, 5, 5, 2, 6, 6, 6, 6, 1};

    int32_t s0 = gridCell * 5;
    {
        const double r = static_cast<double>(::kernel::iosGetRandom());
        s0 += static_cast<int32_t>(r * 0x1.3f5c28f5c28f5p+2);  // RETAIL .data 0x40232530
    }
    s0 = table[s0];

    {
        float f20 = 0.5f;
        *reinterpret_cast<float*>(buf1 + 0) = ::kernel::iosGetRandom() * cellSize * f20;
        *reinterpret_cast<float*>(buf1 + 8) = ::kernel::iosGetRandom() * cellSize * f20;
    }

    if ((s0 % 3) == 0) {
        *reinterpret_cast<float*>(buf2 + 0) = -cellSize * 1.5f;
    } else if (((s0 - 1) % 3) == 0) {
        *reinterpret_cast<float*>(buf2 + 0) = -cellSize * 0.5f;
    } else {
        *reinterpret_cast<float*>(buf2 + 0) = cellSize * 0.5f;
    }

    if (s0 < 3) {
        *reinterpret_cast<float*>(buf2 + 8) = -cellSize * 1.5f;
    } else if (s0 < 6) {
        *reinterpret_cast<float*>(buf2 + 8) = -cellSize * 0.5f;
    } else {
        *reinterpret_cast<float*>(buf2 + 8) = cellSize * 0.5f;
    }

    vec4f offset = vadd_xyz(load(buf1), load(buf2));

    kitePathWork->gridCell = s0;

    offset.y = (::kernel::iosGetRandom() - 0.5f) * layout->halfHeight * 2.0f;

    vec4f result = vadd_xyz(load(in), offset);

    // 0x401abb58 and 0x401abba8 are bc1tl: each neg.s runs only when its branch is taken.
    float dy = origOut.y - result.y;
    if (dy < 0.0f)
        dy = -dy;

    origOut.y = 0.0f;
    result.y = 0.0f;
    const vec4f diff = vsub(origOut, result);
    float dist = vsqrt(dot3(diff, diff));  // 0x401abb88 vsqrt Q,vf7w

    if (dist < dy) {
        offset.y = (offset.y < 0.0f) ? -dist : dist;
    }

    store(out, vadd_xyz(load(in), offset));

    int32_t count = reinterpret_cast<::gamecore::KitePathPoint*>(out)->pointIdx + 1;
    reinterpret_cast<::gamecore::KitePathPoint*>(out)->pointIdx = count;
    if (0x00FFFFFF < count) {
        reinterpret_cast<::gamecore::KitePathPoint*>(out)->pointIdx = 100;
    }

    {
        float r = ::kernel::iosGetRandom();
        r = r - 0x1.a36e2ep-14f;  // 0x38d1b717
        r = r * 10.0f;
        int32_t idx = static_cast<int32_t>(r) * 4;
        reinterpret_cast<::gamecore::KitePathPoint*>(out)->action =
            *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(kitePathWork->eventIds) + idx);
    }
}
