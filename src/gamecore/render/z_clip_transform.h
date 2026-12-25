#pragma once

#include <cstdint>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "../horse/horse_cloth_clip_frame_struct.h"

// Unknown GAMECORE functions in 0x40155xxx range

namespace manager {
void clothmath_doubleTensionMove(float* pos1, const float* pos2, const float* anchor, float thresholdSq, float strength,
                                 float minDist);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
}

namespace gamecore {

// Exact port of transformArrayPointsZClip (RETAIL GAMECORE 0x4015C0E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401556B8 -- pins the node byte +0x71 points from the end, two bridle frames (sp+0x00/+0x40 head, +0x80/+0xC0 bit), per-point length clamp, a re-pin and tail pass
// UPGRADED: mods -- transformArrayPointsZClip is hookable
// The bridle's constraint callback. Reads a0 (the chain node) and a2 (nico_execHorseBriddle's frame) only.
// Its outer loop counter starts at 0 and exits at -1, so the body runs once.
inline void transformArrayPointsZClip(std::uintptr_t clothNode, std::uintptr_t clothParams) {
    AOM_MOD_HOOK(transformArrayPointsZClip, clothNode, clothParams);
    using namespace vu0;
    const auto u32At = [](std::uintptr_t a) {
        return static_cast<std::uintptr_t>(*reinterpret_cast<const uint32_t*>(a));
    };
    const auto mul = [](std::uintptr_t m, const vec4f& v) {
        return mat4_mul_vec4(load(reinterpret_cast<const uint8_t*>(m)), load(reinterpret_cast<const uint8_t*>(m + 16)),
                             load(reinterpret_cast<const uint8_t*>(m + 32)),
                             load(reinterpret_cast<const uint8_t*>(m + 48)), v);
    };
    const auto pt = [](std::uintptr_t a) { return reinterpret_cast<uint8_t*>(a); };

    const std::uintptr_t desc = u32At(clothNode);                                               // s8
    const std::uintptr_t holder = u32At(clothNode + offsetof(::manager::ClothChain, strands));  // s5
    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(clothNode);
    uint8_t* const geo =
        pt(clothNode + offsetof(::manager::ClothChain, leafFixGeometryPointer));  // a1 = sp+0x3C / +0x40
    const int32_t count = reinterpret_cast<const ::manager::ClothChainDef*>(desc)->nodeCount;
    const int32_t last = count - 1;  // s7
    const std::uintptr_t cfg = u32At(desc + offsetof(::manager::ClothChainDef, strandAnchorTable));
    const float segLen = reinterpret_cast<const ::manager::ClothStrandAnchorDef*>(cfg)->segmentLength;
    const float invSegLen = reinterpret_cast<const ::manager::ClothStrandAnchorDef*>(cfg)->invSegmentLength;
    const float segLenSq = segLen * segLen;
    const auto arr = [&] { return u32At(holder + offsetof(::manager::ClothStrand, curPositions)); };

    // Pin point (last - geo[0x41]) to the geometry pointer, then tension forward and back from it.
    const auto pinAndRelax = [&] {
        const int32_t pin = last - static_cast<int32_t>(chain->leafFixNodeOffset);
        ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(arr() + pin * 16),
                                              reinterpret_cast<::manager::GeometryPointer*>(geo));
        std::uintptr_t cur = arr() + 16;
        for (int32_t n = pin - 2; n != -1; --n, cur += 16)
            ::manager::clothmath_doubleTensionMove(reinterpret_cast<float*>(cur), reinterpret_cast<float*>(cur + 16),
                                                   reinterpret_cast<float*>(cur - 16), segLenSq, segLen, invSegLen);
        cur = arr() + (pin - 1) * 16;
        for (int32_t n = pin - 2; n != -1; --n, cur -= 16)
            ::manager::clothmath_doubleTensionMove(reinterpret_cast<float*>(cur), reinterpret_cast<float*>(cur - 16),
                                                   reinterpret_cast<float*>(cur + 16), segLenSq, segLen, invSegLen);
    };
    // Pull `p` back to within segLen of `anchor` (vrsqrt Q < invSegLen), keeping anchor's w.
    const auto lengthClamp = [&](std::uintptr_t p, std::uintptr_t anchor) {
        const vec4f d = vsub(load(pt(p)), load(pt(anchor)));
        const float q = vrsqrt(VF00.w, d.x * d.x + d.y * d.y + d.z * d.z);
        if (q < invSegLen) {
            const float s = segLen * q;
            vec4f r = load(pt(anchor));
            r.x = r.x + d.x * s;
            r.y = r.y + d.y * s;
            r.z = r.z + d.z * s;
            store(pt(p), r);
        }
    };

    pinAndRelax();

    const std::uintptr_t frame = clothParams;  // a3
    const float f5 = *reinterpret_cast<const float*>(frame + 0x100);
    const float headDepth = *reinterpret_cast<const float*>(frame + 0x104);
    const int32_t side = *reinterpret_cast<const int32_t*>(frame + 0x108);  // t2, an int cell
    const float nudgeNeg = -0x1.47ae14p-7f;                                 // 0xBC23D70A
    const float nudgePos = 0x1.47ae14p-7f;                                  // 0x3C23D70A
    const float f7 = __builtin_bit_cast(float, 0x3EC28F5Cu);
    const float bitZLimit = __builtin_bit_cast(float, 0x3E4CCCCCu);
    const float bitYLimit = __builtin_bit_cast(float, 0xBE8F5C28u);
    const float headYLimit = __builtin_bit_cast(float, 0xBEC7AE14u);
    const float kBitRadius2 = __builtin_bit_cast(float, 0x3DA0902Bu);
    const float kHeadRadius2 = __builtin_bit_cast(float, 0x3E13DD97u);

    std::uintptr_t node = arr() + (count - 2) * 16;
    for (int32_t nodesLeft = count - 3; nodesLeft != -1; --nodesLeft, node -= 16) {
        // Bit frame: inverse at +0xC0, back out through +0x80.
        vec4f b = mul(frame + 0xC0, load(pt(node)));
        if (b.z < bitZLimit) {
            if (b.x * static_cast<float>(side) < 0.0f && bitYLimit < b.y)
                b.x = (f5 < 0.0f) ? nudgeNeg : nudgePos;
            const float xy = b.x * b.x + b.y * b.y;
            if (xy < kBitRadius2) {
                const float s = ::vu0::ps2_sqrt(::vu0::ps2_div(kBitRadius2, xy));
                b.x *= s;
                b.y *= s;
            }
        }
        store(pt(node), mul(frame + 0x80, b));

        // Head frame: inverse at +0x40, back out through +0x00.
        vec4f h = mul(frame + 0x40, load(pt(node)));
        if (headDepth - f7 < h.z) {
            if (headDepth < h.z) {
                if (headYLimit < h.y && h.x * static_cast<float>(side) < 0.0f)
                    h.x = (f5 < 0.0f) ? nudgeNeg : nudgePos;
                if (0.0f < h.y) {
                    h.x = static_cast<float>(side) * f7;
                    store(pt(node), mul(frame, h));  // 0x4015C458; 0x4015C588 stores it again
                } else {
                    const float xy = h.x * h.x + h.y * h.y;
                    if (xy < kHeadRadius2) {
                        const float s = ::vu0::ps2_sqrt(::vu0::ps2_div(kHeadRadius2, xy));
                        h.x *= s;
                        h.y *= s;
                    }
                }
            } else {
                h.z = h.z - headDepth;
                if (0.0f < h.y) {
                    const float xz = h.x * h.x + h.z * h.z;
                    if (xz < kHeadRadius2) {
                        const float s = ::vu0::ps2_sqrt(::vu0::ps2_div(kHeadRadius2, xz));
                        h.x *= s;
                        h.z *= s;
                    }
                } else {
                    const float xyz = h.x * h.x + h.y * h.y + h.z * h.z;
                    if (xyz < kHeadRadius2) {
                        const float s = ::vu0::ps2_sqrt(::vu0::ps2_div(kHeadRadius2, xyz));
                        h.x *= s;
                        h.y *= s;
                        h.z *= s;
                    }
                }
                h.z = h.z + headDepth;
            }
        }
        store(pt(node), mul(frame, h));

        lengthClamp(node, node + 16);
    }

    pinAndRelax();

    const int32_t k = static_cast<int32_t>(chain->leafFixNodeOffset);
    if (k == 0)
        return;
    ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(arr() + last * 16),
                                          reinterpret_cast<::manager::GeometryPointer*>(geo));
    std::uintptr_t cur = arr() + (reinterpret_cast<const ::manager::ClothChainDef*>(desc)->nodeCount - k) * 16;
    for (int32_t n = k - 1; n != -1; --n, cur += 16) {
        if (n == 0)
            lengthClamp(cur, cur - 16);
        else
            ::manager::clothmath_doubleTensionMove(reinterpret_cast<float*>(cur), reinterpret_cast<float*>(cur + 16),
                                                   reinterpret_cast<float*>(cur - 16), segLenSq, segLen, invSegLen);
    }
}

// Exact port of updateParticleWithFrustumClip (PREVIEW GAMECORE 0x40155d30), unnamed FUN_40155d30
// Name invented: not in the binary
// UPGRADED: mods -- updateParticleWithFrustumClip is hookable
// nico_execHorseCloth's constraint callback for chains 0 and 1.  Reads a0 and a2 only: a1 is
// rewritten at 0x40155d34.
inline void updateParticleWithFrustumClip(std::uintptr_t clothNode, std::uintptr_t clothParams) {
    AOM_MOD_HOOK(updateParticleWithFrustumClip, clothNode, clothParams);
    using namespace vu0;

    uint8_t* a0 = reinterpret_cast<uint8_t*>(clothNode);
    const HorseClothClipFrame* const a2 = reinterpret_cast<const HorseClothClipFrame*>(clothParams);

    uint8_t* chainDef = ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(a0));
    uint8_t* strand = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ClothChain*>(a0)->strands));

    int32_t strandsLeft = reinterpret_cast<::manager::ClothChainDef*>(chainDef)->strandCount - 1;
    const int32_t lastNodeIndex = reinterpret_cast<const ::manager::ClothChainDef*>(chainDef)->nodeCount - 2;
    uint8_t* v1_cfg = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ClothChainDef*>(chainDef)->strandAnchorTable));

    const float invSegLen = reinterpret_cast<::manager::ClothStrandAnchorDef*>(v1_cfg)->invSegmentLength;
    const float segLen = reinterpret_cast<::manager::ClothStrandAnchorDef*>(v1_cfg)->segmentLength;

    // Each clamp scales xy out to the threshold radius and maps it back; nothing when already outside it.

    for (; strandsLeft != -1; --strandsLeft, strand += 0x18) {
        uint8_t* prevNode = ::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ClothStrand*>(strand)->curPositions));

        for (int32_t nodesLeft = lastNodeIndex; nodesLeft != -1; --nodesLeft) {
            uint8_t* node = prevNode + 16;
            const vec4f p = load(node);

            vec4f q = mat4_mul_vec4(load(a2->frame0Inv.m[0]), load(a2->frame0Inv.m[1]), load(a2->frame0Inv.m[2]),
                                    load(a2->frame0Inv.m[3]), p);
            if (q.z < 0.0f) {
                {
                    vec4f qc = q;
                    const float thresh = a2->radiusSq[0];
                    const float len2 = qc.x * qc.x + qc.y * qc.y;
                    if (len2 < thresh) {
                        const float scale = ::vu0::ps2_sqrt(::vu0::ps2_div(thresh, len2));
                        qc.x *= scale;
                        qc.y *= scale;
                        store(node, mat4_mul_vec4(load(a2->frame0.m[0]), load(a2->frame0.m[1]), load(a2->frame0.m[2]),
                                                  load(a2->frame0.m[3]), qc));
                    }
                }
            } else {
                q = mat4_mul_vec4(load(a2->frame1Inv.m[0]), load(a2->frame1Inv.m[1]), load(a2->frame1Inv.m[2]),
                                  load(a2->frame1Inv.m[3]), p);
                if (q.z < 0.0f) {
                    {
                        vec4f qc = q;
                        const float thresh = a2->radiusSq[1];
                        const float len2 = qc.x * qc.x + qc.y * qc.y;
                        if (len2 < thresh) {
                            const float scale = ::vu0::ps2_sqrt(::vu0::ps2_div(thresh, len2));
                            qc.x *= scale;
                            qc.y *= scale;
                            store(node, mat4_mul_vec4(load(a2->frame1.m[0]), load(a2->frame1.m[1]),
                                                      load(a2->frame1.m[2]), load(a2->frame1.m[3]), qc));
                        }
                    }
                } else {
                    q = mat4_mul_vec4(load(a2->frame2Inv.m[0]), load(a2->frame2Inv.m[1]), load(a2->frame2Inv.m[2]),
                                      load(a2->frame2Inv.m[3]), p);
                    {
                        vec4f qc = q;
                        const float thresh = a2->radiusSq[2];
                        const float len2 = qc.x * qc.x + qc.y * qc.y;
                        if (len2 < thresh) {
                            const float scale = ::vu0::ps2_sqrt(::vu0::ps2_div(thresh, len2));
                            qc.x *= scale;
                            qc.y *= scale;
                            store(node, mat4_mul_vec4(load(a2->frame2.m[0]), load(a2->frame2.m[1]),
                                                      load(a2->frame2.m[2]), load(a2->frame2.m[3]), qc));
                        }
                    }
                }
            }

            // Length pull toward the previous node; Q is 1/len (vrsqrt vf0w,vf7x).
            const vec4f anchor = load(prevNode);
            const vec4f d = vsub(load(node), anchor);
            const float q_inv = vrsqrt(1.0f, d.x * d.x + d.y * d.y + d.z * d.z);
            if (q_inv < invSegLen) {
                store(node, vadd_xyz(anchor, vmulbc_xyz_x(d, qmtc2(segLen * q_inv))));
            }

            prevNode = node;
        }
    }
}

}  // namespace gamecore
