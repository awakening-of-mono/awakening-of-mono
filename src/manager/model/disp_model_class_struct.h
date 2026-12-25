#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// The 0x290 block LayoutClass::dispBlock points at: motrootdyn_common_setup allocates it
// (`addiu a1,zero,656`) and modelInitDispModelClass fills it.
namespace manager {

// One of the two 0x110 VIF packets at +0x10 (the init loop steps `addiu a3,a3,272`): a DMA next tag (QWC 15), then
// UNPACK V4-32 of 14 qwords to VU1 0x3D8 (+0x10..+0xEF) and MSCAL 8 padded by three VIF NOPs.
struct DispModelPacket {
    std::uint64_t dmaTag;
    std::uint32_t vifStcycl;
    std::uint32_t vifUnpack;
    float lightVector[4][4];        // setLight's second argument; glSetLightVector reads it
    float lightColor[4][4];         // setLight's first argument; glSetLightColor reads it
    float unused_unitMatrix[4][4];  // unpacked to VU1 992..995; no retail microcode reads it
    float shadingParams[4];         // x morph weight, y/z specular, w > 0 lit  // guess
    float unused_vu1Vec997[4];      // VF00 unpacked to VU1 997; no retail microcode reads it
    std::uint32_t vifMscal;
    std::uint32_t vifNop0;
    std::uint32_t vifNop1;
    std::uint32_t vifNop2;
    std::uint32_t matrixPacket;  // guess
    std::uint32_t nodeMatrices;  // guess
    std::uint8_t pad108[0x08];
};
static_assert(offsetof(DispModelPacket, dmaTag) == 0x00);
static_assert(offsetof(DispModelPacket, vifStcycl) == 0x08);
static_assert(offsetof(DispModelPacket, vifUnpack) == 0x0C);
static_assert(offsetof(DispModelPacket, lightVector) == 0x10);
static_assert(offsetof(DispModelPacket, lightColor) == 0x50);
static_assert(offsetof(DispModelPacket, unused_unitMatrix) == 0x90);
static_assert(offsetof(DispModelPacket, shadingParams) == 0xD0);
static_assert(offsetof(DispModelPacket, unused_vu1Vec997) == 0xE0);
static_assert(offsetof(DispModelPacket, vifMscal) == 0xF0);
static_assert(offsetof(DispModelPacket, vifNop0) == 0xF4);
static_assert(offsetof(DispModelPacket, vifNop1) == 0xF8);
static_assert(offsetof(DispModelPacket, vifNop2) == 0xFC);
static_assert(offsetof(DispModelPacket, matrixPacket) == 0x100);
static_assert(offsetof(DispModelPacket, nodeMatrices) == 0x104);
static_assert(offsetof(DispModelPacket, pad108) == 0x108);
static_assert(sizeof(DispModelPacket) == 0x110);

enum DispModelFlags : std::uint64_t {     // guess
    kDispModelLightCalc = 0x2ull,         // guess
    kDispModelUnlit = 0x4ull,             // guess
    kDispModelSinglePointLight = 0x8ull,  // copy of GeoDispClass::lightFlags bit 1
    kDispModelHidden = 0x10ull,           // guess
    kDispModelHideModel = 0x20ull,        // guess
    kDispModelAnyHide = 0x30ull,          // guess
    kDispModelHideShadow = 0x40ull,       // guess
    kDispModelHideCloth = 0x80ull,        // guess
    kDispModelCameraHidden = 0x400ull,    // guess
};

// +0x250 and +0x260 are also read and written as 64-bit words (`ld`/`sd`); those sites pun scale and
// keep their width.
struct DispModelClass {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<void> model;                 // guess
    std::uint32_t unused_meshPacket;   // the model packetInfo[0] (modelInitDispModelClass); written, never read; guess
    std::uint32_t unused_nodePackets;  // the model packetInfo[1]; written, never read; guess
    Ptr32<DispModelPacket> currentPacket;  // modelInitDispModelClass: &packet10[0]  // guess
    DispModelPacket packet10[2];
    float lodDistances[4];  // guess
    std::uint8_t pad240[0x04];
    float transparency;         // guess
    float fadeTransparency;     // guess
    float morphWeight;          // guess
    float scale;                // guess
    std::uint32_t clipFlags;    // guess
    std::uint32_t dlLayerMask;  // guess
    std::uint8_t pad25C[0x04];
    std::uint64_t dispFlags;  // guess
    std::uint8_t pad268[0x08];
    std::uint8_t unused_boundSphere[0x10];  // written, never read
    Ptr32<void> shadowModel;                // guess
    std::uint8_t pad284[0x04];
    float shadowLength;       // motrootdyn_common_setup stores GetShadowLength's result
    float shadowLengthScale;  // guess
};
static_assert(offsetof(DispModelClass, model) == 0x00);
static_assert(offsetof(DispModelClass, unused_meshPacket) == 0x04);
static_assert(offsetof(DispModelClass, unused_nodePackets) == 0x08);
static_assert(offsetof(DispModelClass, currentPacket) == 0x0C);
static_assert(offsetof(DispModelClass, packet10) == 0x10);
static_assert(offsetof(DispModelClass, lodDistances) == 0x230);
static_assert(offsetof(DispModelClass, pad240) == 0x240);
static_assert(offsetof(DispModelClass, transparency) == 0x244);
static_assert(offsetof(DispModelClass, fadeTransparency) == 0x248);
static_assert(offsetof(DispModelClass, morphWeight) == 0x24C);
static_assert(offsetof(DispModelClass, scale) == 0x250);
static_assert(offsetof(DispModelClass, clipFlags) == 0x254);
static_assert(offsetof(DispModelClass, dlLayerMask) == 0x258);
static_assert(offsetof(DispModelClass, pad25C) == 0x25C);
static_assert(offsetof(DispModelClass, dispFlags) == 0x260);
static_assert(offsetof(DispModelClass, pad268) == 0x268);
static_assert(offsetof(DispModelClass, unused_boundSphere) == 0x270);
static_assert(offsetof(DispModelClass, shadowModel) == 0x280);
static_assert(offsetof(DispModelClass, pad284) == 0x284);
static_assert(offsetof(DispModelClass, shadowLength) == 0x288);
static_assert(offsetof(DispModelClass, shadowLengthScale) == 0x28C);
static_assert(sizeof(DispModelClass) == 0x290);

// DispModelClass::clipFlags bits 8..10: the clip level modelClipSolid returns, read back sign-extended.
inline constexpr int kDispModelClipLevelShift = 8;
inline constexpr std::uint32_t kDispModelClipLevelMask = 7u;
// Bit 43 of the doubleword at +0x250 (clipFlags bit 11): layoutObjModelDrawType36 / Type10 set it once the node
// matrices are transformed for this frame, and a shared model transforms its source while it is clear; the layout sort
// clears it every frame.
inline constexpr std::uint64_t kDispModelMatricesDone = 0x80000000000ull;

}  // namespace manager
