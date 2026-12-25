#pragma once
// Exact port of decodeAnimKeyframeQuat (PREVIEW MANAGER 0x4022e1a0): animation
// Name invented: not in the binary

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "anim_key_track_struct.h"

// iosGetSinCosf (0x40010dd8): one `sqc2 vf18,0(a0)` writes a 16-byte QUADWORD
// { cos, sin, 0.0f, 0.0f } -- buf[0]=cos, buf[1]=sin.  The binary's own two slots here are
// 16 bytes each (0x4007ea48 a0=sp, 0x4007ea84 a0=sp+16), so sc[] must be 4 floats.
namespace kernel {
inline void iosGetSinCosf(float* out, float rad);
}  // kernel/math/ios_math.h

enum AnimQuatKeyFormat : std::int32_t {  // guess
    kQuatKeyConstant = 0,                // guess
    kQuatKeyFloat3Stride16 = 1,          // guess
    kQuatKeyAxisAngle = 2,               // guess
    kQuatKeyPacked9ReconX = 3,           // guess
    kQuatKeyPacked9ReconY = 4,           // guess
    kQuatKeyPacked9ReconZ = 5,           // guess
    kQuatKeyPacked9ReconW = 6,           // guess
    kQuatKeyFloat3 = 10,                 // guess
    kQuatKeyInt16x3 = 11,                // guess
    kQuatKeyInt16x3Scaled = 12,          // guess
    kQuatKeyInt16AxisAngle = 13,         // guess
    kQuatKeyPacked32Scaled = 14,         // guess
};

extern "C" {

inline int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData, int32_t frameIdx) {
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* md = reinterpret_cast<uint8_t*>(motionData);
    const ::manager::AnimKeyTrack* const trk = reinterpret_cast<const ::manager::AnimKeyTrack*>(md);
    // The EE forms every row address in 32 bits (sll/addu, e.g. 0x402319ec), so an out-of-range
    // frame wraps inside the PS2 space instead of leaving it.
    const uint32_t mdA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(md));
    const uint32_t fi32 = static_cast<uint32_t>(frameIdx);

    switch (type) {
    case kQuatKeyConstant: {  // uncompressed full quaternion (16-byte copy)
        std::memcpy(out, md, 16);
        return 0;
    }
    case kQuatKeyFloat3Stride16: {  // stride 16: 3 floats at +4/+8/+12, reconstruct w (clamped)
        const float* e = ps2ptr<const float>(mdA + fi32 * 16u);
        float x = e[1], y = e[2], z = e[3];
        float s = ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(x, x), ::vu0::ps2_fmul(y, y)), ::vu0::ps2_fmul(z, z));
        float c = (1.0f < s) ? 1.0f : s;  // 0x4007e21c c.olt.s / bc1fl: s replaces 1.0 unless 1 < s
        float w = ::vu0::ps2_sqrt(::vu0::ps2_fsub(1.0f, c));
        out[0] = x;
        out[1] = y;
        out[2] = z;
        out[3] = w;
        int8_t sb = *reinterpret_cast<const int8_t*>(reinterpret_cast<const uint8_t*>(e) + 1);
        if (sb < 0)
            out[3] = -w;
        return 0;
    }
    case kQuatKeyFloat3: {  // stride 12: 3 floats, reconstruct w
        const float* e = ps2ptr<const float>(mdA + fi32 * 12u);
        out[0] = e[0];
        out[1] = e[1];
        out[2] = e[2];
        uint32_t bits = *reinterpret_cast<const uint32_t*>(e);  // raw bits of e[0]
        {
            const float w = ::vu0::ps2_sqrt(::vu0::ps2_fsub(1.0f, ::vu0::dot3(::vu0::load(out), ::vu0::load(out))));
            out[3] = (bits & 1u) != 0 ? -w : w;
        }
        return 0;
    }
    case kQuatKeyInt16x3: {  // stride 6: 3 int16 * 2^-15, reconstruct w
        const int16_t* e = ps2ptr<const int16_t>(mdA + fi32 * 6u);
        const float SCALE = 3.0518509e-05f;  // 0x38000100
        out[0] = static_cast<float>(e[0]);
        out[1] = static_cast<float>(e[1]);
        out[2] = static_cast<float>(e[2]);
        ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(SCALE)));  // 0x4007e330
        uint16_t bits = *reinterpret_cast<const uint16_t*>(e);
        {
            const float w = ::vu0::ps2_sqrt(::vu0::ps2_fsub(1.0f, ::vu0::dot3(::vu0::load(out), ::vu0::load(out))));
            out[3] = (bits & 1u) != 0 ? -w : w;
        }
        return 0;
    }
    case kQuatKeyInt16x3Scaled: {  // stride 6 (base ptr at md+0x18): 3 int16, per-comp scale+offset
        const int16_t* e = ps2ptr<const int16_t>(trk->scaled.keys + fi32 * 6u);
        const float SC = 3.0518509e-05f;  // 0x38000100 (2^-15)
        out[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[0]), trk->scaled.range[0].scale), SC),
                          trk->scaled.range[0].offset);
        out[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[1]), trk->scaled.range[1].scale), SC),
                          trk->scaled.range[1].offset);
        out[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[2]), trk->scaled.range[2].scale), SC),
                          trk->scaled.range[2].offset);
        uint16_t bits = *reinterpret_cast<const uint16_t*>(e);
        {
            const float w = ::vu0::ps2_sqrt(::vu0::ps2_fsub(1.0f, ::vu0::dot3(::vu0::load(out), ::vu0::load(out))));
            out[3] = (bits & 1u) != 0 ? -w : w;
        }
        return 0;
    }
    case kQuatKeyPacked32Scaled: {  // stride 4 (base ptr at md+0x18): 32-bit packed, 3 fields scale+offset
        uint32_t p = *ps2ptr<uint32_t>(trk->scaled.keys + fi32 * 4u);
        const float SX = 0x1.0040100000000p-10;          // 0x3a802008 (~2^-10)
        const float SY = 0x1.0080400000000p-9;           // 0x3b004020 (~2^-9)
        int rawX = static_cast<int32_t>(p) >> 21;        // top 11 bits, signed
        int rawY = static_cast<int32_t>(p << 11) >> 22;  // 10-bit signed
        int rawZ = static_cast<int32_t>(p << 21) >> 22;  // 10-bit signed
        out[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(rawX), trk->scaled.range[0].scale), SX),
                          trk->scaled.range[0].offset);
        out[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(rawY), trk->scaled.range[1].scale), SY),
                          trk->scaled.range[1].offset);
        out[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(rawZ), trk->scaled.range[2].scale), SY),
                          trk->scaled.range[2].offset);
        float d = ::vu0::ps2_fsub(1.0f, ::vu0::dot3(::vu0::load(out), ::vu0::load(out)));  // 0x4007e9d4..9f8
        if (!(d < 0.0f)) {
            float w = ::vu0::ps2_sqrt(d);
            out[3] = (p & 1u) ? -w : w;
        } else {
            out[3] = 0.0f;
        }
        return 0;
    }
    case kQuatKeyAxisAngle: {  // base quat + sincos scale (axis-angle, full angle)
        std::memcpy(out, md, 16);
        float angle = *ps2ptr<float>(trk->axisAngle.angleKeys + fi32 * 4u);
        float sc[4];  // a 16-byte slot: the callee's sqc2 writes { cos, sin, 0, 0 }
        ::kernel::iosGetSinCosf(sc, angle);
        ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(sc[1])));  // 0x4007ea60
        out[3] = sc[0];
        return 0;
    }
    case kQuatKeyInt16AxisAngle: {  // stride 2: 1 int16 angle (half), axis from md+8, sincos
        const int16_t* e = ps2ptr<const int16_t>(trk->int16AxisAngle.keys + fi32 * 2u);
        const float SC = 3.0518509e-05f;  // 0x38000100
        float angle =
            ps2_fmul(ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[0]), trk->int16AxisAngle.angleRange.scale), SC),
                              trk->int16AxisAngle.angleRange.offset),
                     0.5f);
        float sc[4];  // a 16-byte slot: the callee's sqc2 writes { cos, sin, 0, 0 }
        ::kernel::iosGetSinCosf(sc, angle);
        out[0] = trk->int16AxisAngle.axis[0];
        out[1] = trk->int16AxisAngle.axis[1];
        out[2] = trk->int16AxisAngle.axis[2];
        ::vu0::store(out, ::vu0::vmulbc_xyz_x(::vu0::load(out), ::vu0::qmtc2(sc[1])));  // 0x4007eaec
        out[3] = sc[0];
        return 0;
    }
    case kQuatKeyPacked9ReconX:
    case kQuatKeyPacked9ReconY:
    case kQuatKeyPacked9ReconZ:
    case kQuatKeyPacked9ReconW: {
        uint32_t p = *ps2ptr<uint32_t>(trk->packed9.keys + fi32 * 4u);
        const float INV255 = 0x1.0101000000000p-8;  // 0x3b808080
        const float INV7 = 0x1.2492480000000p-3;    // 0x3e124924

        // Per-type: field shifts (sllA used as (p<<shA)>>23), recon slot, idx shift,
        // sqrt sign bit.
        int shA, shB, shC, idxShift, signBit, reconSlot;
        switch (type) {
        case kQuatKeyPacked9ReconX:
            shA = 5;
            shB = 14;
            shC = 23;
            idxShift = 1;
            signBit = 31;
            reconSlot = 0;
            break;
        case kQuatKeyPacked9ReconY:
            shA = 0;
            shB = 14;
            shC = 23;
            idxShift = 10;
            signBit = 22;
            reconSlot = 1;
            break;
        case kQuatKeyPacked9ReconZ:
            shA = 0;
            shB = 9;
            shC = 23;
            idxShift = 19;
            signBit = 13;
            reconSlot = 2;
            break;
        default: /*6*/
            shA = 0;
            shB = 9;
            shC = 18;
            idxShift = 28;
            signBit = 4;
            reconSlot = 3;
            break;
        }

        int fields[3] = {
            static_cast<int32_t>(p << shA) >> 23,
            static_cast<int32_t>(p << shB) >> 23,
            static_cast<int32_t>(p << shC) >> 23,
        };

        // Fill the three non-reconstructed slots in increasing index order,
        // pairing them with (offset, scale) pairs 0,1,2.
        int fi = 0;
        for (int slot = 0; slot < 4; ++slot) {
            if (slot == reconSlot)
                continue;
            out[slot] =
                ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(fields[fi]), trk->packed9.range[fi].scale), INV255),
                         trk->packed9.range[fi].offset);
            ++fi;
        }

        // ((a*a + b*b) + c*c) over the three decoded slots in slot order, then 1 - s (sub.s).
        float sq[3];
        for (int slot = 0, k = 0; slot < 4; ++slot) {
            if (slot != reconSlot)
                sq[k++] = ps2_fmul(out[slot], out[slot]);
        }
        float d = ::vu0::ps2_fsub(1.0f, ps2_fadd(ps2_fadd(sq[0], sq[1]), sq[2]));

        int idx = static_cast<int32_t>(p << idxShift) >> 28;  // 4-bit signed index
        float base = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(idx), trk->packed9.reconBase.scale), INV7),
                              trk->packed9.reconBase.offset);

        if (d < 0.0f) {
            out[reconSlot] = ps2_fadd(base, 0.0f);  // add.s f0,f1,f4 with f4 = 0
        } else {
            float r = ::vu0::vsqrt(d);  // vsqrt Q,vf1x
            bool neg = (static_cast<uint32_t>(p) >> signBit) & 1u;
            out[reconSlot] = ps2_fadd(neg ? -r : r, base);
        }
        return 0;
    }
    default:  // types 7,8,9 and any index >= 15: identity quaternion
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        out[3] = 1.0f;
        return 1;
    }
}

}  // extern "C"
