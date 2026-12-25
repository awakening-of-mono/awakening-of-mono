#pragma once

#include <cstddef>
#include <cstdint>

// A loaded NMO model (modelInitialize, modelCreatePacketTransPacket, modelClipSolid). Offset names.
namespace manager {

// NmoModelData::lodDistanceMode: the distance modelClipSolid / modelClipSkin compare against the
// LOD thresholds; 0..2 take a DispModelClass::lodDistances slot.
enum NmoLodDistanceMode : std::uint32_t {
    kNmoLodDistanceSlot1 = 0,
    kNmoLodDistanceSlot2 = 1,
    kNmoLodDistanceSlot0 = 2,
    kNmoLodDistanceCameraXZ = 3,  // to the camera position, height dropped
    kNmoLodDistanceCamera = 4,
};

// What NmoModelHeader::data addresses once modelInitialize has stored it: the LOD selection data.
struct NmoModelData {
    std::uint8_t pad00[0x14];
    std::uint32_t lodDistanceMode;  // guess
    float lodThresholds[3];         // guess
    float lodHysteresis;            // guess
    std::int32_t cullPastLastLod;   // guess
    float lightColorScale;          // buildLayoutSortPacket's pass 2 scales lightColor[3] by it  // guess
    float nearClipDistance;         // guess
    float radiusScale;              // scales the bound-sphere radius in modelClipSkin  // guess
    std::uint32_t dlClassFlag;      // guess
    std::int32_t
        screenScaledClip;  // non-zero: the solid clip scale divides by the eye-to-screen distance (500 x wide ratio) // guess
};
static_assert(offsetof(NmoModelData, lodDistanceMode) == 0x14);
static_assert(offsetof(NmoModelData, lodThresholds) == 0x18);
static_assert(offsetof(NmoModelData, lodHysteresis) == 0x24);
static_assert(offsetof(NmoModelData, cullPastLastLod) == 0x28);
static_assert(offsetof(NmoModelData, lightColorScale) == 0x2C);
static_assert(offsetof(NmoModelData, nearClipDistance) == 0x30);
static_assert(offsetof(NmoModelData, radiusScale) == 0x34);
static_assert(offsetof(NmoModelData, dlClassFlag) == 0x38);
static_assert(offsetof(NmoModelData, screenScaledClip) == 0x3C);

// One entry of NmoModelHeader::groups, stride 0x20. texture holds a texture reference, resolved by modelInitialize.
struct NmoGroup {
    std::uint8_t pad00[0x10];
    std::int32_t texture;  // guess
    std::uint8_t pad14[0xC];
};
static_assert(offsetof(NmoGroup, texture) == 0x10);
static_assert(sizeof(NmoGroup) == 0x20);

// One entry of NmoModelHeader::surfaces, stride 0x120 (`surf += 0x120`). +0x18 is read both as a 64-bit flag word and,
// at +0x1C, as a 32-bit word.
struct NmoSurface {
    std::uint8_t pad00[0x18];
    union {
        std::uint64_t flags;  // guess
        struct {
            std::uint32_t flagsLo;   // guess
            std::int32_t layerMode;  // picks the display-list layer with the flag bits  // guess
        };
    };
    std::uint8_t pad20[0xC];
    std::uint32_t textureGroup0;  // NmoModelHeader::groups index modelSetSurface requests  // guess
    std::uint8_t pad30[0xC];
    std::uint32_t textureGroup1;   // the second group of a multi-texture surface  // guess
    std::int32_t layerTableIndex;  // used while flags bit 5 is set  // guess
    std::uint8_t pad44[0xC8];
    std::uint32_t alpha;  // guess
    std::uint8_t pad110[0x10];
};
static_assert(offsetof(NmoSurface, flags) == 0x18);
static_assert(offsetof(NmoSurface, flagsLo) == 0x18);
static_assert(offsetof(NmoSurface, layerMode) == 0x1C);
static_assert(offsetof(NmoSurface, textureGroup0) == 0x2C);
static_assert(offsetof(NmoSurface, textureGroup1) == 0x3C);
static_assert(offsetof(NmoSurface, layerTableIndex) == 0x40);
static_assert(offsetof(NmoSurface, alpha) == 0x10C);
static_assert(sizeof(NmoSurface) == 0x120);

// NmoSurface::flags: display-list init folds bit 4 into kDispModelLightCalc and bit 12 into kDispModelUnlit.
inline constexpr int kNmoSurfaceLightCalcShift = 4;
inline constexpr int kNmoSurfaceLayerTableShift = 5;  // layerTableIndex is read while it is set  // guess
inline constexpr int kNmoSurfaceUnlitShift = 12;

// One entry of NmoModelHeader::subGeometries, stride 0x20 (`sg += 8` over 32-bit words).
struct NmoSubGeometry {
    std::uint32_t byteSize;      // guess
    std::uint32_t lod;           // modelDisp draws the entry only at this LOD level  // guess
    std::uint32_t surfaceIndex;  // guess
    std::uint32_t lodBoxIndex;   // -1, or an entry of lodBoxes[lod] (stride 0x30) whose +0x2C modelDisp tests  // guess
    std::uint32_t stripData;     // guess
    std::uint8_t pad14[0x8];
    std::uint32_t dmaChain;  // guess
};
static_assert(offsetof(NmoSubGeometry, byteSize) == 0x00);
static_assert(offsetof(NmoSubGeometry, lod) == 0x04);
static_assert(offsetof(NmoSubGeometry, surfaceIndex) == 0x08);
static_assert(offsetof(NmoSubGeometry, lodBoxIndex) == 0x0C);
static_assert(offsetof(NmoSubGeometry, stripData) == 0x10);
static_assert(offsetof(NmoSubGeometry, pad14) == 0x14);
static_assert(offsetof(NmoSubGeometry, dmaChain) == 0x1C);
static_assert(sizeof(NmoSubGeometry) == 0x20);

// NmoModelHeader::distanceFade: four (distance, value) keys modelClipDistanceFade interpolates between.
struct NmoDistanceFadeKey {  // guess
    float distance;          // guess
    float value;             // guess
};
static_assert(offsetof(NmoDistanceFadeKey, distance) == 0x0);
static_assert(offsetof(NmoDistanceFadeKey, value) == 0x4);
static_assert(sizeof(NmoDistanceFadeKey) == 0x8);

struct NmoDistanceFadeCurve {    // guess
    NmoDistanceFadeKey keys[4];  // guess
};
static_assert(offsetof(NmoDistanceFadeCurve, keys) == 0x0);
static_assert(sizeof(NmoDistanceFadeCurve) == 0x20);

// The 8-byte block modelCreatePacketTransPacket allocates for NmoModelHeader::packetInfo.
struct NmoPacketInfo {                 // guess
    std::uint32_t subGeometryPackets;  // one packet per sub-geometry  // guess
    std::uint32_t surfacePackets;      // 0x40 bytes per surface  // guess
};
static_assert(offsetof(NmoPacketInfo, subGeometryPackets) == 0x0);
static_assert(offsetof(NmoPacketInfo, surfacePackets) == 0x4);
static_assert(sizeof(NmoPacketInfo) == 0x8);

// NmoModelHeader::flags bits 3..5: the distance modelClipDistanceFade feeds the distanceFade curve.
enum NmoDistanceFadeMode : std::uint32_t {
    kNmoDistanceFadeNone = 0,      // the LOD value passes through
    kNmoDistanceFadeSlot1 = 1,     // DispModelClass::lodDistances[1]
    kNmoDistanceFadeCameraXZ = 2,  // to the camera position, height dropped
    kNmoDistanceFadeCamera = 3,
    kNmoDistanceFadeCameraX = 4,  // |x - camera x|
    kNmoDistanceFadeCameraY = 5,
    kNmoDistanceFadeCameraZ = 6,
};

// +0x18 is read both as a 64-bit flag word and, at +0x18/+0x1C, as 32-bit words.
struct NmoModelHeader {
    std::uint8_t pad00[0x08];
    std::uint32_t data;         // guess
    std::int32_t distanceFade;  // guess
    std::uint8_t pad10[0x4];
    std::uint32_t packetInfo;  // guess
    union {
        std::uint64_t flags;  // guess
        struct {
            std::uint32_t flagsLo;  // guess
            std::int32_t lodCount;  // guess
        };
    };
    float boundSphere[4];       // guess
    std::uint32_t lodBoxes[4];  // guess
    std::uint32_t groups;       // guess
    std::uint32_t groupCount;   // guess
    std::uint8_t pad48[0x8];
    std::uint32_t surfaces;      // guess
    std::uint32_t surfaceCount;  // guess
    std::uint8_t pad58[0x8];
    std::uint32_t subGeometries;     // guess
    std::uint32_t subGeometryCount;  // guess
    std::uint8_t pad68[0x8];
    std::int32_t name;  // guess
};
static_assert(offsetof(NmoModelHeader, data) == 0x08);
static_assert(offsetof(NmoModelHeader, distanceFade) == 0x0C);
static_assert(offsetof(NmoModelHeader, packetInfo) == 0x14);
static_assert(offsetof(NmoModelHeader, flags) == 0x18);
static_assert(offsetof(NmoModelHeader, flagsLo) == 0x18);
static_assert(offsetof(NmoModelHeader, lodCount) == 0x1C);
static_assert(offsetof(NmoModelHeader, boundSphere) == 0x20);
static_assert(offsetof(NmoModelHeader, lodBoxes) == 0x30);
static_assert(offsetof(NmoModelHeader, groups) == 0x40);
static_assert(offsetof(NmoModelHeader, groupCount) == 0x44);
static_assert(offsetof(NmoModelHeader, surfaces) == 0x50);
static_assert(offsetof(NmoModelHeader, surfaceCount) == 0x54);
static_assert(offsetof(NmoModelHeader, subGeometries) == 0x60);
static_assert(offsetof(NmoModelHeader, subGeometryCount) == 0x64);
static_assert(offsetof(NmoModelHeader, name) == 0x70);
// NmoModelHeader::flags bits 9..23: the link count modelGetLinkCount / modelIncLinkCount / modelDecLinkCount keep.
inline constexpr int kNmoModelLinkCountShift = 9;
inline constexpr std::uint32_t kNmoModelLinkCountMask = 0x7fffu;

}  // namespace manager
