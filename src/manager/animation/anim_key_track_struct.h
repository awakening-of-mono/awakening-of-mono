#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One (offset, scale) dequantisation pair of a quantised quaternion track: value = key * scale * k + offset.
struct AnimKeyRange {  // guess
    float offset;      // guess
    float scale;       // guess
};
static_assert(offsetof(AnimKeyRange, offset) == 0x0);
static_assert(offsetof(AnimKeyRange, scale) == 0x4);
static_assert(sizeof(AnimKeyRange) == 0x8);

// The header of a key track (decodeAnimKeyframeQuat; position format 2 uses `scaled`); its layout depends on the format
// (AnimQuatKeyFormat). Formats 0, 1, 10 and 11 have no header: the keys start at the track address.
struct AnimKeyTrack {  // guess
    union {
        struct {
            AnimKeyRange range[3];  // x, y, z  // guess
            std::uint32_t keys;     // guess
        } scaled;                   // kQuatKeyInt16x3Scaled, kQuatKeyPacked32Scaled  // guess
        struct {
            float axis[3];            // the base quaternion is the whole first 16 bytes  // guess
            std::uint32_t angleKeys;  // guess
        } axisAngle;                  // kQuatKeyAxisAngle  // guess
        struct {
            AnimKeyRange angleRange;  // guess
            float axis[3];            // guess
            std::uint32_t keys;       // guess
        } int16AxisAngle;             // kQuatKeyInt16AxisAngle  // guess
        struct {
            AnimKeyRange range[3];   // the three stored components, in slot order  // guess
            AnimKeyRange reconBase;  // offset of the reconstructed component, in 1/7 steps  // guess
            std::uint32_t keys;      // guess
        } packed9;                   // kQuatKeyPacked9Recon*  // guess
    };
};
static_assert(offsetof(AnimKeyTrack, scaled.range) == 0x00);
static_assert(offsetof(AnimKeyTrack, scaled.keys) == 0x18);
static_assert(offsetof(AnimKeyTrack, axisAngle.axis) == 0x00);
static_assert(offsetof(AnimKeyTrack, axisAngle.angleKeys) == 0x0C);
static_assert(offsetof(AnimKeyTrack, int16AxisAngle.angleRange) == 0x00);
static_assert(offsetof(AnimKeyTrack, int16AxisAngle.axis) == 0x08);
static_assert(offsetof(AnimKeyTrack, int16AxisAngle.keys) == 0x14);
static_assert(offsetof(AnimKeyTrack, packed9.range) == 0x00);
static_assert(offsetof(AnimKeyTrack, packed9.reconBase) == 0x18);
static_assert(offsetof(AnimKeyTrack, packed9.keys) == 0x20);

}  // namespace manager
