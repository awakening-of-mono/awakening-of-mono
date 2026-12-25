#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../script/geometry_work_block_struct.h"

// The discharge effect's work: getDischargeSize returns count * 112 + 32, and dischargeInit builds the
// records from +0x20. SpecialEffectObj is the isys type name; its definition record is what the layout
// hands createSpecialEffectObj. SpecialEffectSysWork sits at +0x10 of the fallen-leaf and arrow-water works and is
// what initGeometryWorkBlock fills.
namespace gamecore {

struct DischargeRingSlot {  // guess
    float sinCosA[4];       // guess
    float sinCosB[4];       // guess
    float dir[4];           // guess
    float rotMatrix[16];    // guess
};
static_assert(offsetof(DischargeRingSlot, sinCosA) == 0x0);
static_assert(offsetof(DischargeRingSlot, sinCosB) == 0x10);
static_assert(offsetof(DischargeRingSlot, dir) == 0x20);
static_assert(offsetof(DischargeRingSlot, rotMatrix) == 0x30);
static_assert(sizeof(DischargeRingSlot) == 0x70);

struct DischargeWork {
    float scaleX;                                     // guess
    float scaleY;                                     // guess
    std::int32_t particleCount;                       // guess
    ::kernel::ps2mem::Ptr32<DischargeRingSlot> ring;  // guess
    std::uint32_t lws;                                // guess
    std::uint8_t pad14[0xC];
};
static_assert(offsetof(DischargeWork, scaleX) == 0x0);
static_assert(offsetof(DischargeWork, scaleY) == 0x4);
static_assert(offsetof(DischargeWork, particleCount) == 0x8);
static_assert(offsetof(DischargeWork, ring) == 0xC);
static_assert(offsetof(DischargeWork, lws) == 0x10);
static_assert(sizeof(DischargeWork) == 0x20);

// The block getEditWorkInitData returns for a discharge; the fields are the offsets its readers use.
struct DischargeEditWorkInitData {
    float color[4];
    float devideNum;
    float maxSize;
    float minSize;
    float offsetY;
    float secandRadiusCoff;
    float secandSizeCoff;
};
static_assert(offsetof(DischargeEditWorkInitData, color) == 0x0);
static_assert(offsetof(DischargeEditWorkInitData, devideNum) == 0x10);
static_assert(offsetof(DischargeEditWorkInitData, maxSize) == 0x14);
static_assert(offsetof(DischargeEditWorkInitData, minSize) == 0x18);
static_assert(offsetof(DischargeEditWorkInitData, offsetY) == 0x1C);
static_assert(offsetof(DischargeEditWorkInitData, secandRadiusCoff) == 0x20);
static_assert(offsetof(DischargeEditWorkInitData, secandSizeCoff) == 0x24);

struct SpecialEffectDef {
    std::uint8_t pad00[0x8];
    std::uint32_t editWorkDef;  // guess
    std::uint32_t initFunc;     // PS2 code address createSpecialEffectObj calls with the new object  // guess
    std::uint32_t updateFunc;  // PS2 code address updateSpecialEffectManager calls with the object  // guess
    std::uint32_t workSizeFunc;                  // PS2 code address returning the sub-allocation size  // guess
    ::kernel::ps2mem::BackRef<void> texListRef;  // guess
    ::kernel::ps2mem::BackRef<void> groupRef;    // guess
    float gridWidth;           // guess
    float gridDepth;           // guess
    std::int32_t gridColumns;  // guess
    std::int32_t gridRows;     // guess
    std::int32_t circleMode;   // guess
    float minRadius;           // guess
    float maxRadius;           // guess
    std::int32_t circleCount;  // guess
};
static_assert(offsetof(SpecialEffectDef, gridWidth) == 0x20);
static_assert(offsetof(SpecialEffectDef, gridDepth) == 0x24);
static_assert(offsetof(SpecialEffectDef, gridColumns) == 0x28);
static_assert(offsetof(SpecialEffectDef, gridRows) == 0x2C);
static_assert(offsetof(SpecialEffectDef, circleMode) == 0x30);
static_assert(offsetof(SpecialEffectDef, circleCount) == 0x3C);
static_assert(offsetof(SpecialEffectDef, editWorkDef) == 0x8);
static_assert(offsetof(SpecialEffectDef, initFunc) == 0xC);
static_assert(offsetof(SpecialEffectDef, updateFunc) == 0x10);
static_assert(offsetof(SpecialEffectDef, workSizeFunc) == 0x14);
static_assert(offsetof(SpecialEffectDef, texListRef) == 0x18);
static_assert(offsetof(SpecialEffectDef, groupRef) == 0x1C);
static_assert(offsetof(SpecialEffectDef, minRadius) == 0x34);
static_assert(offsetof(SpecialEffectDef, maxRadius) == 0x38);

struct SpecialEffectObj {
    std::uint8_t pad00[0x1C];
    ::kernel::ps2mem::Ptr32<SpecialEffectDef> def;  // guess
    float pos[4];                                   // guess
    std::int32_t work;                              // getSpecialEffectObjWork returns it  // guess
};
static_assert(offsetof(SpecialEffectObj, def) == 0x1C);
static_assert(offsetof(SpecialEffectObj, pos) == 0x20);
static_assert(offsetof(SpecialEffectObj, work) == 0x30);

// What SpecialEffectSysWork::editData (getEditWorkInitData(def->editWorkDef)) addresses: the fallen-leaf and
// arrow-water copies of +0x10..+0x24, and updateTimedWorkBlock / updateAttractionForces.
struct SpecialEffectEditData {  // guess
    std::uint8_t pad00[0x10];
    float sizeMin;              // guess
    float sizeMax;              // guess
    float jitterStrength;       // guess
    float drag;                 // guess
    float forceScale;           // guess
    float returnPull;           // guess
    std::int32_t spinEnabled;   // guess
    float spinPush;             // guess
    float drawDistance;         // guess
    float spawnRadius;          // guess
    float spawnDistance;        // guess
    float spawnSpeedFactor;     // guess
    float burstLimit;           // guess
    float spawnCount;           // guess
    float nodeLifetime;         // guess
    float nodeFadeInTime;       // guess
    float nodeFadeOutTime;      // guess
    float nodePeakAlpha;        // guess
    float nodeScaleSpeed;       // guess
    float nodeStartScaleSpeed;  // guess
    float nodeScaleAccel;       // guess
    float burstTravelScale;     // guess
    float spawnSpeed;           // guess
    float jitter;               // guess
    float offsetX;              // guess
    float offsetZ;              // guess
};
static_assert(offsetof(SpecialEffectEditData, sizeMin) == 0x10);
static_assert(offsetof(SpecialEffectEditData, sizeMax) == 0x14);
static_assert(offsetof(SpecialEffectEditData, jitterStrength) == 0x18);
static_assert(offsetof(SpecialEffectEditData, drag) == 0x1C);
static_assert(offsetof(SpecialEffectEditData, forceScale) == 0x20);
static_assert(offsetof(SpecialEffectEditData, returnPull) == 0x24);
static_assert(offsetof(SpecialEffectEditData, spinEnabled) == 0x28);
static_assert(offsetof(SpecialEffectEditData, spinPush) == 0x2C);
static_assert(offsetof(SpecialEffectEditData, drawDistance) == 0x30);
static_assert(offsetof(SpecialEffectEditData, spawnRadius) == 0x34);
static_assert(offsetof(SpecialEffectEditData, spawnDistance) == 0x38);
static_assert(offsetof(SpecialEffectEditData, spawnSpeedFactor) == 0x3C);
static_assert(offsetof(SpecialEffectEditData, burstLimit) == 0x40);
static_assert(offsetof(SpecialEffectEditData, spawnCount) == 0x44);
static_assert(offsetof(SpecialEffectEditData, nodeLifetime) == 0x48);
static_assert(offsetof(SpecialEffectEditData, nodeFadeInTime) == 0x4C);
static_assert(offsetof(SpecialEffectEditData, nodeFadeOutTime) == 0x50);
static_assert(offsetof(SpecialEffectEditData, nodePeakAlpha) == 0x54);
static_assert(offsetof(SpecialEffectEditData, nodeScaleSpeed) == 0x58);
static_assert(offsetof(SpecialEffectEditData, nodeStartScaleSpeed) == 0x5C);
static_assert(offsetof(SpecialEffectEditData, nodeScaleAccel) == 0x60);
static_assert(offsetof(SpecialEffectEditData, burstTravelScale) == 0x64);
static_assert(offsetof(SpecialEffectEditData, spawnSpeed) == 0x68);
static_assert(offsetof(SpecialEffectEditData, jitter) == 0x6C);
static_assert(offsetof(SpecialEffectEditData, offsetX) == 0x70);
static_assert(offsetof(SpecialEffectEditData, offsetZ) == 0x74);

struct SpecialEffectSysWork {  // guess
    std::int32_t entryCount;   // guess
    std::uint8_t pad04[0xC];
    GeometryWorkSample entries10[7];
    float leashRadius;           // guess
    std::int32_t particleCount;  // guess
    std::int32_t groupCount;     // guess
    float sizeMin;               // guess
    float sizeMax;               // guess
    float jitterStrength;  // guess
    float drag;            // guess
    float forceScale;      // guess
    float returnPull;      // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectEditData> editData;  // guess
    std::int32_t activeCount;                                 // guess
    std::int32_t nodeDrawCount;                               // guess
    std::int32_t nodeCount;                                   // guess
    std::int32_t freeNode;                                    // guess
    std::uint8_t pad128[0x8];
    float unused_130[4];       // initGeometryWorkBlock seeds (0,0,0,1); written, never read
    float force[4];            // guess
    std::int32_t probeCursor;  // guess
};
static_assert(offsetof(SpecialEffectSysWork, entryCount) == 0x00);
static_assert(offsetof(SpecialEffectSysWork, entries10) == 0x10);
static_assert(offsetof(SpecialEffectSysWork, leashRadius) == 0xF0);
static_assert(offsetof(SpecialEffectSysWork, particleCount) == 0xF4);
static_assert(offsetof(SpecialEffectSysWork, groupCount) == 0xF8);
static_assert(offsetof(SpecialEffectSysWork, sizeMin) == 0xFC);
static_assert(offsetof(SpecialEffectSysWork, sizeMax) == 0x100);
static_assert(offsetof(SpecialEffectSysWork, jitterStrength) == 0x104);
static_assert(offsetof(SpecialEffectSysWork, drag) == 0x108);
static_assert(offsetof(SpecialEffectSysWork, forceScale) == 0x10C);
static_assert(offsetof(SpecialEffectSysWork, returnPull) == 0x110);
static_assert(offsetof(SpecialEffectSysWork, editData) == 0x114);
static_assert(offsetof(SpecialEffectSysWork, activeCount) == 0x118);
static_assert(offsetof(SpecialEffectSysWork, nodeDrawCount) == 0x11C);
static_assert(offsetof(SpecialEffectSysWork, nodeCount) == 0x120);
static_assert(offsetof(SpecialEffectSysWork, freeNode) == 0x124);
static_assert(offsetof(SpecialEffectSysWork, unused_130) == 0x130);
static_assert(offsetof(SpecialEffectSysWork, force) == 0x140);
static_assert(offsetof(SpecialEffectSysWork, probeCursor) == 0x150);

// A particle of the fallen-leaf and arrow-water effects: 128 bytes (count << 7); +0 is the owning work.
// Both effects step it with updateAttractionForces.
struct SpecialEffectParticle {                            // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectSysWork> owner;  // guess
    float randomFactor;                                   // guess
    float distanceTravelled;  // guess
    float speed;              // guess
    float alpha;              // guess
    std::int32_t burstCount;  // guess
    float spin;               // guess
    float heading;            // guess
    float pos[4];             // guess
    float headingCos;         // guess
    float headingSin;         // guess
    std::int32_t unused_texOffsetU;  // only zeroed; draw word 10, a mode-7 ST offset these mode-2 draws skip; guess
    std::int32_t unused_texOffsetV;  // only zeroed; draw word 11, the same in V; guess
    float spawnPos[4];          // guess
    float velocity[4];          // guess
    float jitterForce[4];       // guess
    float jitterPeriod;         // guess
    float jitterTimer;          // guess
    std::int32_t jitterActive;  // guess
    std::uint8_t pad7C[0x4];
};
static_assert(offsetof(SpecialEffectParticle, owner) == 0x0);
static_assert(offsetof(SpecialEffectParticle, randomFactor) == 0x4);
static_assert(offsetof(SpecialEffectParticle, distanceTravelled) == 0x8);
static_assert(offsetof(SpecialEffectParticle, speed) == 0xC);
static_assert(offsetof(SpecialEffectParticle, alpha) == 0x10);
static_assert(offsetof(SpecialEffectParticle, burstCount) == 0x14);
static_assert(offsetof(SpecialEffectParticle, spin) == 0x18);
static_assert(offsetof(SpecialEffectParticle, heading) == 0x1C);
static_assert(offsetof(SpecialEffectParticle, pos) == 0x20);
static_assert(offsetof(SpecialEffectParticle, headingCos) == 0x30);
static_assert(offsetof(SpecialEffectParticle, headingSin) == 0x34);
static_assert(offsetof(SpecialEffectParticle, unused_texOffsetU) == 0x38);
static_assert(offsetof(SpecialEffectParticle, unused_texOffsetV) == 0x3C);
static_assert(offsetof(SpecialEffectParticle, spawnPos) == 0x40);
static_assert(offsetof(SpecialEffectParticle, velocity) == 0x50);
static_assert(offsetof(SpecialEffectParticle, jitterForce) == 0x60);
static_assert(offsetof(SpecialEffectParticle, jitterPeriod) == 0x70);
static_assert(offsetof(SpecialEffectParticle, jitterTimer) == 0x74);
static_assert(offsetof(SpecialEffectParticle, jitterActive) == 0x78);
static_assert(offsetof(SpecialEffectParticle, pad7C) == 0x7C);
static_assert(sizeof(SpecialEffectParticle) == 0x80);

// A node of the chain that follows the particle array (stride 0x40); updateTimedWorkBlock advances it and links a
// finished one back onto SpecialEffectSysWork::freeNode.
struct SpecialEffectNode {  // guess
    float pos[4];           // guess
    float sinCos[4];        // guess
    std::int32_t active;    // guess
    float alpha;            // guess
    float scale;            // guess
    float scaleSpeed;       // guess
    float age;              // guess
    std::int32_t particle;  // guess
    std::int32_t next;      // guess
    std::uint8_t pad3C[0x4];
};
static_assert(offsetof(SpecialEffectNode, pos) == 0x0);
static_assert(offsetof(SpecialEffectNode, sinCos) == 0x10);
static_assert(offsetof(SpecialEffectNode, active) == 0x20);
static_assert(offsetof(SpecialEffectNode, alpha) == 0x24);
static_assert(offsetof(SpecialEffectNode, scale) == 0x28);
static_assert(offsetof(SpecialEffectNode, scaleSpeed) == 0x2C);
static_assert(offsetof(SpecialEffectNode, age) == 0x30);
static_assert(offsetof(SpecialEffectNode, particle) == 0x34);
static_assert(offsetof(SpecialEffectNode, next) == 0x38);
static_assert(offsetof(SpecialEffectNode, pad3C) == 0x3C);
static_assert(sizeof(SpecialEffectNode) == 0x40);

// The sheet element of the effect's texture list; word0C goes to texTransRequest.
struct DischargeTexRec {
    std::uint8_t pad00[0xC];
    std::uint32_t texObj;  // guess
};
static_assert(offsetof(DischargeTexRec, texObj) == 0xC);

// The sheet element renderParticleEffectsVariant decodes the texture list from.
struct DischargeGroupRec {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> texListRef;  // guess
};
static_assert(offsetof(DischargeGroupRec, texListRef) == 0x4);

}  // namespace gamecore
