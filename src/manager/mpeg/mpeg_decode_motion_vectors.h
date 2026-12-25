#pragma once

#include <cstdint>

#include "mpeg_decode_motion_vector.h"  // mpegDecodeMotionVector, _sceMpegNextBit

namespace manager {

// Exact port of mpegDecodeMotionVectors (RETAIL MANAGER 0x402FAA40)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDecodeMotionVectors is hookable
inline void mpegDecodeMotionVectors(std::uint8_t* mpegObj, std::int32_t* mvBase, std::int32_t* out, std::int32_t* flags,
                                    std::int32_t idx, std::int32_t mode, std::int32_t secondPass, std::int32_t rSize0,
                                    std::int32_t rSize1, std::int32_t decodeDmv, std::int32_t halveField) {
    AOM_MOD_HOOK(mpegDecodeMotionVectors, mpegObj, mvBase, out, flags, idx, mode, secondPass, rSize0, rSize1, decodeDmv,
                 halveField);
    if (mode == 1) {                                               // 402ED760
        if (secondPass == 0 && decodeDmv == 0) {                   // 402ED768/770
            const std::int32_t bit = _sceMpegNextBit(mpegObj, 1);  // 402ED778
            flags[idx + 2] = bit;                                  // 402ED784..78C
            flags[idx + 0] = bit;                                  // 402ED794
        }
        std::int32_t* const mv = mvBase + idx * 2;  // 402ED840/848
        mpegDecodeMotionVector(mpegObj, mv, out, rSize0, rSize1, decodeDmv, halveField, 0);
        // 402ED864
        mv[4] = mv[0];  // 402ED86C/874
        mv[5] = mv[1];  // 402ED870/878
        return;
    }

    const std::int32_t bit0 = _sceMpegNextBit(mpegObj, 1);  // 402ED79C
    flags[idx + 0] = bit0;                                  // 402ED7AC/7B8/7C0
    mpegDecodeMotionVector(mpegObj, mvBase + idx * 2, out, rSize0, rSize1, decodeDmv, halveField, 0);
    // 402ED7D4
    const std::int32_t bit1 = _sceMpegNextBit(mpegObj, 1);  // 402ED7E0
    flags[idx + 2] = bit1;                                  // 402ED7EC
    mpegDecodeMotionVector(mpegObj, mvBase + idx * 2 + 4, out, rSize0, rSize1, decodeDmv, halveField, 0);
    // 402ED838 (tail call)
}

}  // namespace manager
