#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include "xff.h"
#include "../../kernel/math/quat.h"

namespace manager {

struct BoneAnimation {
    std::vector<math::Quat> keyframes;  // standard (x,y,z,w) after IJKS->WXYZ
};

struct Animation {
    uint32_t poseCount = 0;
    std::vector<BoneAnimation> bones;
};

namespace detail {

// Type 0: static quaternion
inline void decodeQuat0(const uint8_t* rd, size_t pos, uint32_t poseCount, std::vector<math::Quat>& out) {
    float qi = readF32(rd + pos);
    float qj = readF32(rd + pos + 4);
    float qk = readF32(rd + pos + 8);
    float qs = readF32(rd + pos + 12);
    math::Quat q(qi, qj, qk, qs);  // x=I, y=J, z=K, w=S (standard)
    out.assign(poseCount, q);
}

// Types 3-6: 9-bit packed (dormin-exact port of anb.ml quat3456)
inline void decodeQuat3456(const uint8_t* rd, size_t pos, uint32_t poseCount, int flag, std::vector<math::Quat>& out) {
    // 8 floats = 3 bias/scale pairs (indices 0-5), pair 3 unused
    float floats[8];
    for (int i = 0; i < 8; i++)
        floats[i] = readF32(rd + pos + i * 4);

    // Packed data at separate offset (byte 32 of header)
    uint32_t packedOff = readU32(rd + pos + 32);

    out.resize(poseCount);
    for (uint32_t f = 0; f < poseCount; f++) {
        uint32_t cq = readU32(rd + packedOff + f * 4);

        // nbf: extract 9-bit signed field, apply bias/scale
        auto nbf = [&](int shift, int n) -> float {
            int raw = static_cast<int>((cq >> shift) & 0x1FF);
            if (raw & 0x100)
                raw -= 512;
            float fv = raw / 256.0f;
            return fv * floats[n * 2 + 1] + floats[n * 2];
        };

        // omsqrt: reconstruct 4th component
        auto omsqrt = [&](float a, float b, float c, int bitno) -> float {
            float v = 1.0f - (a * a + b * b + c * c);
            if (v > 1e-9f) {
                float r = ::vu0::ps2_sqrt(v);
                return ((cq >> bitno) & 1) ? -r : r;
            }
            return 0.0f;
        };

        float qi, qj, qk, qs;
        switch (flag) {
        case 3: {  // I reconstructed
            float j = nbf(18, 0), k = nbf(9, 1), s = nbf(0, 2);
            qi = omsqrt(j, k, s, 31);
            qj = j;
            qk = k;
            qs = s;
        } break;
        case 4: {  // J reconstructed
            float i = nbf(23, 0), k = nbf(9, 1), s = nbf(0, 2);
            qi = i;
            qj = omsqrt(i, k, s, 22);
            qk = k;
            qs = s;
        } break;
        case 5: {  // K reconstructed
            float i = nbf(23, 0), j = nbf(14, 1), s = nbf(0, 2);
            qi = i;
            qj = j;
            qk = omsqrt(i, j, s, 13);
            qs = s;
        } break;
        case 6: {  // S reconstructed
            float i = nbf(23, 0), j = nbf(14, 1), k = nbf(5, 2);
            qi = i;
            qj = j;
            qk = k;
            qs = omsqrt(i, j, k, 4);
        } break;
        default:
            qi = qj = qk = 0;
            qs = 1;
            break;
        }
        // Convert (I,J,K,S) -> standard (x=I, y=J, z=K, w=S)
        out[f] = math::Quat(qi, qj, qk, qs);
    }
}

// Type 12: 16-bit per axis (data at separate offset, like types 3-6)
inline void decodeQuat12(const uint8_t* rd, size_t pos, uint32_t poseCount, std::vector<math::Quat>& out) {
    float pairs[6];
    for (int i = 0; i < 6; i++)
        pairs[i] = readF32(rd + pos + i * 4);
    uint32_t dataPos = readU32(rd + pos + 24);  // separate data offset

    out.resize(poseCount);
    for (uint32_t f = 0; f < poseCount; f++) {
        int16_t a = readS16(rd + dataPos);
        int16_t b = readS16(rd + dataPos + 2);
        int16_t c = readS16(rd + dataPos + 4);
        dataPos += 6;

        int signBit = a & 1;
        int16_t aClean = a & ~1;

        float x = (aClean / 32768.0f) * pairs[1] + pairs[0];
        float y = (b / 32768.0f) * pairs[3] + pairs[2];
        float z = (c / 32768.0f) * pairs[5] + pairs[4];

        float mag = x * x + y * y + z * z;
        float w = ::vu0::ps2_sqrt(std::max(0.0f, 1.0f - mag));
        if (signBit)
            w = -w;

        out[f] = math::Quat(x, y, z, w);  // I,J,K stored; S reconstructed
    }
}

// Type 13: axis-angle (data at separate offset, like types 3-6)
inline void decodeQuat13(const uint8_t* rd, size_t pos, uint32_t poseCount, std::vector<math::Quat>& out) {
    float bias = readF32(rd + pos);
    float scale = readF32(rd + pos + 4);
    float ax = readF32(rd + pos + 8);
    float ay = readF32(rd + pos + 12);
    float az = readF32(rd + pos + 16);
    uint32_t dataPos = readU32(rd + pos + 20);  // separate data offset

    out.resize(poseCount);
    for (uint32_t f = 0; f < poseCount; f++) {
        int16_t raw = readS16(rd + dataPos);
        dataPos += 2;

        float angle = (raw / 32768.0f) * scale + bias;
        float half = angle * 0.5f;
        float s = std::sin(half);
        float w = std::cos(half);
        // Axis-angle produces standard (x,y,z,w) directly
        out[f] = math::Quat(ax * s, ay * s, az * s, w);
    }
}

}  // namespace detail

inline bool loadAnb(const uint8_t* fileData, size_t fileSize, Animation& anim) {
    XffContainer xff;
    if (!xff.parse(fileData, fileSize))
        return false;

    const uint8_t* rd = xff.rodata();
    size_t rdLen = xff.rodataLen();
    size_t entryOff = xff.entryOffset();

    if (entryOff + 24 > rdLen)
        return false;

    uint32_t signature = readU32(rd + entryOff);
    if (signature != 12)
        return false;

    anim.poseCount = readU32(rd + entryOff + 4) & 0xFFFF;
    uint32_t flagsOff = readU32(rd + entryOff + 8);
    uint32_t dataOff = readU32(rd + entryOff + 16);
    uint32_t boneCount = readU32(rd + entryOff + 20);

    if (boneCount == 0 || boneCount > 256)
        return false;

    anim.bones.resize(boneCount);

    for (uint32_t i = 0; i < boneCount; i++) {
        uint8_t flag = (flagsOff + i < rdLen) ? rd[flagsOff + i] : 0;
        uint32_t doff = (dataOff + i * 4 + 4 <= rdLen) ? readU32(rd + dataOff + i * 4) : 0;

        switch (flag) {
        case 0:
            detail::decodeQuat0(rd, doff, anim.poseCount, anim.bones[i].keyframes);
            break;
        case 3:
        case 4:
        case 5:
        case 6:
            detail::decodeQuat3456(rd, doff, anim.poseCount, flag, anim.bones[i].keyframes);
            break;
        case 12:
            detail::decodeQuat12(rd, doff, anim.poseCount, anim.bones[i].keyframes);
            break;
        case 13:
            detail::decodeQuat13(rd, doff, anim.poseCount, anim.bones[i].keyframes);
            break;
        default:
            // Unknown type: fill with identity
            anim.bones[i].keyframes.assign(anim.poseCount, math::Quat::identity());
            break;
        }
    }

    return true;
}

}  // namespace manager
