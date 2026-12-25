#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The colour block of the light track descriptors: byte 0 is a nibble pair the decoders copy to the frame's
// +0x44/+0x45 bytes (one decoder takes the low nibble through a word load), bytes 1..3 are blue, green, red.
struct AnimTrackLightColor {  // guess
    union {
        std::uint32_t flagNibblesWord;  // the word the decoders take the low nibble through  // guess
        struct {
            std::uint8_t
                flagNibbles;  // high nibble: the light's flag (GameLightClass 0x100, distant 0x1000); low nibble unread  // guess
            std::uint8_t blue;   // guess
            std::uint8_t green;  // guess
            std::uint8_t red;    // guess
        };
    };
};
static_assert(offsetof(AnimTrackLightColor, flagNibblesWord) == 0x0);
static_assert(offsetof(AnimTrackLightColor, flagNibbles) == 0x0);
static_assert(offsetof(AnimTrackLightColor, blue) == 0x1);
static_assert(offsetof(AnimTrackLightColor, green) == 0x2);
static_assert(offsetof(AnimTrackLightColor, red) == 0x3);
static_assert(sizeof(AnimTrackLightColor) == 0x4);

// The quantised position block AnimTrackDesc::posData addresses when the position channel type is 2: per axis an origin
// and a scale, then the int16 x/y/z keys (6 bytes per frame); a key decodes as key * scale * 0x1.0002p-15 + origin.
struct AnimQuantPosKeys {  // guess
    float originX;         // guess
    float scaleX;          // guess
    float originY;         // guess
    float scaleY;          // guess
    float originZ;         // guess
    float scaleZ;          // guess
    std::uint32_t keys;    // guess
};
static_assert(offsetof(AnimQuantPosKeys, originX) == 0x00);
static_assert(offsetof(AnimQuantPosKeys, scaleX) == 0x04);
static_assert(offsetof(AnimQuantPosKeys, originY) == 0x08);
static_assert(offsetof(AnimQuantPosKeys, scaleY) == 0x0C);
static_assert(offsetof(AnimQuantPosKeys, originZ) == 0x10);
static_assert(offsetof(AnimQuantPosKeys, scaleZ) == 0x14);
static_assert(offsetof(AnimQuantPosKeys, keys) == 0x18);
static_assert(sizeof(AnimQuantPosKeys) == 0x1C);

// The per-node track descriptor the interpAnim decoders read (AnimObjResourceNode::nodeData). Word 0 packs the channel types,
// differently per format; +4..+0x10 are the channel data addresses. +0x10.. is read per decoder, i.e. per track type.
struct AnimTrackDesc {
    union {
        std::uint32_t channelTypes;         // the packed per-channel types, by format  // guess
        std::uint8_t channelTypeBytes[4];   // guess
        std::int16_t channelTypeHalves[2];  // guess
    };
    std::int32_t posData;    // guess
    std::int32_t quatData;   // guess
    std::int32_t scaleData;  // event formats: the inline event block starts here  // guess
    union {
        struct {
            float rateScale;  // guess
        } outRange;           // track 24, interpAnimQuatWithOffset; guess
        struct {
            float coneOuterCos;                 // guess
            float coneInnerCos;                 // guess
            float clipRange;                    // guess
            AnimTrackLightColor color;          // guess
        } clipGameLight;                        // tracks 33-35, interpAnimQuatFormat21to23; guess
        AnimTrackLightColor gameLightColor;     // tracks 6, 27, 28, interpAnimQuatFormat6; guess
        AnimTrackLightColor distantLightColor;  // track 26, interpAnimQuatDualFrame; guess
        std::int32_t windEvents;    // tracks 4, 48, interpAnimQuatScale: the inline event block starts here  // guess
        std::int32_t scaleKeys;     // track 29, interpAnimQuatWithEvents  // guess
        std::int32_t channel4Keys;  // tracks 43, 44, 47, interpAnimQuatBitfieldExt  // guess
        std::int32_t blendKeys;     // track 45, interpAnimQuatWithEventExt: one byte per frame  // guess
    };
};
static_assert(offsetof(AnimTrackDesc, channelTypes) == 0x00);
static_assert(offsetof(AnimTrackDesc, channelTypeBytes) == 0x00);
static_assert(offsetof(AnimTrackDesc, channelTypeHalves) == 0x00);
static_assert(offsetof(AnimTrackDesc, posData) == 0x04);
static_assert(offsetof(AnimTrackDesc, quatData) == 0x08);
static_assert(offsetof(AnimTrackDesc, scaleData) == 0x0C);
static_assert(offsetof(AnimTrackDesc, outRange.rateScale) == 0x10);
static_assert(offsetof(AnimTrackDesc, clipGameLight.coneOuterCos) == 0x10);
static_assert(offsetof(AnimTrackDesc, clipGameLight.coneInnerCos) == 0x14);
static_assert(offsetof(AnimTrackDesc, clipGameLight.clipRange) == 0x18);
static_assert(offsetof(AnimTrackDesc, clipGameLight.color) == 0x1C);
static_assert(offsetof(AnimTrackDesc, gameLightColor) == 0x10);
static_assert(offsetof(AnimTrackDesc, distantLightColor) == 0x10);
static_assert(offsetof(AnimTrackDesc, windEvents) == 0x10);
static_assert(offsetof(AnimTrackDesc, scaleKeys) == 0x10);
static_assert(offsetof(AnimTrackDesc, channel4Keys) == 0x10);
static_assert(offsetof(AnimTrackDesc, blendKeys) == 0x10);

// AnimTrackDesc::channelTypes: one type field per channel data address (posData, quatData, scaleData).
// Keyframe formats: pos bits 16..19 (read as channelTypeHalves[1]), quat 8..11, scale 0..3.
// Event formats: pos 12..15, quat 8..11, scale 4..7, event 0..3. Wide format: 5-bit fields, pos 15..19,
// quat 10..14, scale 5..9, channel 4 0..4.
inline constexpr std::uint32_t kAnimChannelTypeMask = 0xfu;
inline constexpr int kAnimQuatTypeShift = 8;
inline constexpr int kAnimEventPosTypeShift = 12;
inline constexpr int kAnimEventScaleTypeShift = 4;
inline constexpr std::uint32_t kAnimWideChannelTypeMask = 0x1fu;
inline constexpr int kAnimWidePosTypeShift = 15;
inline constexpr int kAnimWideQuatTypeShift = 10;
inline constexpr int kAnimWideScaleTypeShift = 5;

}  // namespace manager
