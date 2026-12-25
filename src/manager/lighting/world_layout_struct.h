#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// The world-layout chip record setLightParam reads: stride 0x9C at dispatchWorldLayoutEntry. Offset names.
struct WorldLayout {
    ::kernel::ps2mem::BackRef<void> stageDataRefs[2];       // _StageData rows in the retail data  // guess
    ::kernel::ps2mem::BackRef<void> seamlessLayoutRefs[5];  // _SeamlessLayout rows, by segment variation  // guess
    ::kernel::ps2mem::BackRef<void> treeLayoutRef;  // the area's _TreeLayout rows  // guess
    float fogNearDist;             // guess
    float fogFarDist;              // guess
    float fogNearRate;             // guess
    float fogFarRate;              // guess
    std::uint8_t fogOffset;        // guess
    std::uint8_t fogColorR;        // guess
    std::uint8_t fogColorG;        // guess
    std::uint8_t fogColorB;        // guess
    float specularity;             // guess
    std::int32_t lightSrc0Enable;  // guess
    float lightSrc0Col[3];         // guess
    float lightSrc0Hpb[3];         // guess
    std::int32_t lightSrc1Enable;  // guess
    float lightSrc1Col[3];         // guess
    float lightSrc1Hpb[3];         // guess
    std::int32_t lightSrc2Enable;  // guess
    float lightSrc2Col[3];         // guess
    float lightSrc2Hpb[3];         // guess
    std::int32_t ambientEnable;    // guess
    float ambientColorR;           // guess
    float ambientColorG;           // guess
    float ambientColorB;           // guess
};
static_assert(offsetof(WorldLayout, stageDataRefs) == 0x0);
static_assert(offsetof(WorldLayout, seamlessLayoutRefs) == 0x8);
static_assert(offsetof(WorldLayout, treeLayoutRef) == 0x1C);
static_assert(offsetof(WorldLayout, fogNearDist) == 0x20);
static_assert(offsetof(WorldLayout, fogFarDist) == 0x24);
static_assert(offsetof(WorldLayout, fogNearRate) == 0x28);
static_assert(offsetof(WorldLayout, fogFarRate) == 0x2C);
static_assert(offsetof(WorldLayout, fogOffset) == 0x30);
static_assert(offsetof(WorldLayout, fogColorR) == 0x31);
static_assert(offsetof(WorldLayout, fogColorG) == 0x32);
static_assert(offsetof(WorldLayout, fogColorB) == 0x33);
static_assert(offsetof(WorldLayout, specularity) == 0x34);
static_assert(offsetof(WorldLayout, lightSrc0Enable) == 0x38);
static_assert(offsetof(WorldLayout, lightSrc0Col) == 0x3C);
static_assert(offsetof(WorldLayout, lightSrc0Hpb) == 0x48);
static_assert(offsetof(WorldLayout, lightSrc1Enable) == 0x54);
static_assert(offsetof(WorldLayout, lightSrc1Col) == 0x58);
static_assert(offsetof(WorldLayout, lightSrc1Hpb) == 0x64);
static_assert(offsetof(WorldLayout, lightSrc2Enable) == 0x70);
static_assert(offsetof(WorldLayout, lightSrc2Col) == 0x74);
static_assert(offsetof(WorldLayout, lightSrc2Hpb) == 0x80);
static_assert(offsetof(WorldLayout, ambientEnable) == 0x8C);
static_assert(offsetof(WorldLayout, ambientColorR) == 0x90);
static_assert(offsetof(WorldLayout, ambientColorG) == 0x94);
static_assert(offsetof(WorldLayout, ambientColorB) == 0x98);
static_assert(sizeof(WorldLayout) == 0x9C);

}  // namespace manager
