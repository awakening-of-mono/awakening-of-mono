#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

enum FogColFlags : std::uint32_t {
    kFogColBall = 0x1u,          // guess
    kFogColBox = 0x2u,           // guess
    kFogColSplitAmbient = 0x4u,  // guess
    kFogColDirectional = 0x8u,
    kFogColShaped = 0x10u,       // guess
    kFogColPairDone = 0x20u,     // guess
    kFogColPlaced = 0x40u,       // guess
    kFogColExtent = 0x80u,       // guess
    kFogColNamed = 0x100u,       // guess
    kFogColFixed = 0x400u,       // guess
    kFogColEnvelope = 0x800u,    // guess
    kFogColTransient = 0x2000u,  // guess
};

// What GetFogColClass returns: type-0x18 object + 0x20. CreateFogColMan creates the object with base size 0xB0
// (0x20 header) and clears 0x90 bytes here.
struct FogColClass {
    float position[4];           // guess
    float quaternion[4];         // guess
    float inRange[4];            // guess
    float outRange[4];           // guess
    std::uint32_t flags;         // guess
    std::int32_t name;           // guess
    float rangeSq;               // guess
    std::int16_t poolIndex;      // guess
    std::uint8_t colorR;         // guess
    std::uint8_t colorG;         // guess
    std::uint8_t colorB;         // guess
    std::uint8_t dirColorR;      // guess
    std::uint8_t dirColorG;      // guess
    std::uint8_t dirColorB;      // guess
    float distanceSq;            // guess
    float nearDist;              // guess
    float farDist;               // guess
    float offset;                // guess
    float nearRate;              // guess
    float farRate;               // guess
    float unused_fogParam10;     // params[10]; the fog blend sums it into a dead local, never read
    float rate;                  // guess
    float blendWeight;           // guess
    std::int32_t fsEffectIndex;  // guess
    std::int32_t fogMode;        // guess
    std::int32_t available;      // guess
    std::uint8_t pad84[0xC];
};
static_assert(offsetof(FogColClass, position) == 0x00);
static_assert(offsetof(FogColClass, quaternion) == 0x10);
static_assert(offsetof(FogColClass, inRange) == 0x20);
static_assert(offsetof(FogColClass, outRange) == 0x30);
static_assert(offsetof(FogColClass, flags) == 0x40);
static_assert(offsetof(FogColClass, name) == 0x44);
static_assert(offsetof(FogColClass, rangeSq) == 0x48);
static_assert(offsetof(FogColClass, poolIndex) == 0x4C);
static_assert(offsetof(FogColClass, colorR) == 0x4E);
static_assert(offsetof(FogColClass, colorG) == 0x4F);
static_assert(offsetof(FogColClass, colorB) == 0x50);
static_assert(offsetof(FogColClass, dirColorR) == 0x51);
static_assert(offsetof(FogColClass, dirColorG) == 0x52);
static_assert(offsetof(FogColClass, dirColorB) == 0x53);
static_assert(offsetof(FogColClass, distanceSq) == 0x54);
static_assert(offsetof(FogColClass, nearDist) == 0x58);
static_assert(offsetof(FogColClass, farDist) == 0x5C);
static_assert(offsetof(FogColClass, offset) == 0x60);
static_assert(offsetof(FogColClass, nearRate) == 0x64);
static_assert(offsetof(FogColClass, farRate) == 0x68);
static_assert(offsetof(FogColClass, unused_fogParam10) == 0x6C);
static_assert(offsetof(FogColClass, rate) == 0x70);
static_assert(offsetof(FogColClass, blendWeight) == 0x74);
static_assert(offsetof(FogColClass, fsEffectIndex) == 0x78);
static_assert(offsetof(FogColClass, fogMode) == 0x7C);
static_assert(offsetof(FogColClass, available) == 0x80);
static_assert(offsetof(FogColClass, pad84) == 0x84);
static_assert(sizeof(FogColClass) == 0x90);

// Kind 0x18: CreateFogColMan makes 0xB0-byte objects of it (0x402727F8); GetFogColClass returns +0x20.
struct FogColObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    FogColClass fogCol20;
};
static_assert(offsetof(FogColObj, header) == 0x0);
static_assert(offsetof(FogColObj, pad1C) == 0x1C);
static_assert(offsetof(FogColObj, fogCol20) == 0x20);
static_assert(sizeof(FogColObj) == 0xB0);

enum FogColManFlags : std::uint32_t {
    kFogColManAdded = 0x1u,            // guess
    kFogColManRemoved = 0x2u,          // guess
    kFogColManChanged = 0x3u,          // guess
    kFogColManDefaultApplied = 0x20u,  // guess
};

// The fog-colour manager block at the cell fogColMan: a FogColClass (SetInitFogColClassFromStageData writes it),
// the flags and count, three isys groups, then the active-class table. InitFogColMan memsets 0x2B0 of it.
struct FogColMan {
    FogColClass stageFog;             // guess
    std::uint32_t flags;              // guess
    std::int32_t activeCount;         // guess
    std::uint32_t poolGroup;          // guess
    std::uint32_t namedGroup;         // guess
    std::uint32_t activeGroup;        // guess
    std::int32_t activeClasses[128];  // guess
    std::uint8_t pad2A4[0xC];
};
static_assert(offsetof(FogColMan, stageFog) == 0x00);
static_assert(offsetof(FogColMan, flags) == 0x90);
static_assert(offsetof(FogColMan, activeCount) == 0x94);
static_assert(offsetof(FogColMan, poolGroup) == 0x98);
static_assert(offsetof(FogColMan, namedGroup) == 0x9C);
static_assert(offsetof(FogColMan, activeGroup) == 0xA0);
static_assert(offsetof(FogColMan, activeClasses) == 0xA4);
static_assert(offsetof(FogColMan, pad2A4) == 0x2A4);
static_assert(sizeof(FogColMan) == 0x2B0);

inline FogColMan* fogColMan() {
    return ::kernel::ps2mem::ps2ptr<FogColMan>(cell::manager::fogColMan);
}

}  // namespace manager
