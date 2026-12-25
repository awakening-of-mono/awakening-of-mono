#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../geometry/geometry_pointer_struct.h"

namespace manager {

struct ParticleEffect;
struct SParticleSheetData;

// The block behind the globalXformMatrix cell: initParticleMatrices clears it, particleCameraWaterSetup fills it.
// Offset names.
struct GlobalXformBlock {
    float matrix00[16];
    float matrix40[16];
    std::int32_t waterFound;     // guess
    float waterSurfaceY;         // guess
    float prevWaterSurfaceY;     // guess
    float waterSurfaceYDelta;    // guess
    std::int32_t fogUnderWater;  // guess
};
static_assert(offsetof(GlobalXformBlock, matrix00) == 0x00);
static_assert(offsetof(GlobalXformBlock, matrix40) == 0x40);
static_assert(offsetof(GlobalXformBlock, waterFound) == 0x80);
static_assert(offsetof(GlobalXformBlock, waterSurfaceY) == 0x84);
static_assert(offsetof(GlobalXformBlock, prevWaterSurfaceY) == 0x88);
static_assert(offsetof(GlobalXformBlock, waterSurfaceYDelta) == 0x8C);
static_assert(offsetof(GlobalXformBlock, fogUnderWater) == 0x90);

// The two words subLinkDeleteParticle receives from SequenceKickParticle.
struct ParticleSubLinkInfo {
    std::uint32_t emitterHandle;  // guess
    std::uint32_t particleId;     // guess
};
static_assert(offsetof(ParticleSubLinkInfo, emitterHandle) == 0x0);
static_assert(offsetof(ParticleSubLinkInfo, particleId) == 0x4);
static_assert(sizeof(ParticleSubLinkInfo) == 0x8);
struct ParticleEmitterList;

// init_particle_manager: 800 records in 0x22600 bytes, stride 176, linked at +0xA8.
struct ParticleRecord {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float pos[4];                  // guess
    float velocity[4];             // guess
    float accel[4];                // guess
    float orientDir[4];            // guess
    float life;                    // guess
    float age;                     // guess
    float followRate;              // guess
    float size;                    // guess
    float sizeVelocity;            // guess
    float alpha;                   // guess
    float fadeInTime;              // guess
    float fadeOutStart;            // guess
    float invFadeInTime;           // guess
    float invFadeOutTime;          // guess
    float colorR;                  // guess
    float colorRVelocity;          // guess
    float colorG;                  // guess
    float colorGVelocity;          // guess
    float colorB;                  // guess
    float colorBVelocity;          // guess
    float orbitSpeed;              // guess
    float unused_84;               // only zeroed
    float emitterVelocityInherit;  // guess
    float gravity;                 // guess
    float atlasCell;               // guess
    float atlasCellVelocity;       // guess
    union {
        struct {
            float angle;            // guess
            float angularVelocity;  // guess
            float spinSign;         // guess
        } rotate;                   // ParticleEffect::orientType 1, 4; guess
        struct {
            float length;          // guess
            float lengthVelocity;  // guess
            float restartAge;      // guess
        } trail;                   // orientType 2; guess
        float spawnPos[3];         // orientType 3; guess
    };
    std::int32_t collided;       // guess
    Ptr32<ParticleRecord> next;  // guess
    std::uint8_t padAC[4];
};
static_assert(offsetof(ParticleRecord, pos) == 0x00);
static_assert(offsetof(ParticleRecord, velocity) == 0x10);
static_assert(offsetof(ParticleRecord, accel) == 0x20);
static_assert(offsetof(ParticleRecord, orientDir) == 0x30);
static_assert(offsetof(ParticleRecord, life) == 0x40);
static_assert(offsetof(ParticleRecord, age) == 0x44);
static_assert(offsetof(ParticleRecord, followRate) == 0x48);
static_assert(offsetof(ParticleRecord, size) == 0x4C);
static_assert(offsetof(ParticleRecord, sizeVelocity) == 0x50);
static_assert(offsetof(ParticleRecord, alpha) == 0x54);
static_assert(offsetof(ParticleRecord, fadeInTime) == 0x58);
static_assert(offsetof(ParticleRecord, fadeOutStart) == 0x5C);
static_assert(offsetof(ParticleRecord, invFadeInTime) == 0x60);
static_assert(offsetof(ParticleRecord, invFadeOutTime) == 0x64);
static_assert(offsetof(ParticleRecord, colorR) == 0x68);
static_assert(offsetof(ParticleRecord, colorRVelocity) == 0x6C);
static_assert(offsetof(ParticleRecord, colorG) == 0x70);
static_assert(offsetof(ParticleRecord, colorGVelocity) == 0x74);
static_assert(offsetof(ParticleRecord, colorB) == 0x78);
static_assert(offsetof(ParticleRecord, colorBVelocity) == 0x7C);
static_assert(offsetof(ParticleRecord, orbitSpeed) == 0x80);
static_assert(offsetof(ParticleRecord, unused_84) == 0x84);
static_assert(offsetof(ParticleRecord, emitterVelocityInherit) == 0x88);
static_assert(offsetof(ParticleRecord, gravity) == 0x8C);
static_assert(offsetof(ParticleRecord, atlasCell) == 0x90);
static_assert(offsetof(ParticleRecord, atlasCellVelocity) == 0x94);
static_assert(offsetof(ParticleRecord, rotate.angle) == 0x98);
static_assert(offsetof(ParticleRecord, rotate.angularVelocity) == 0x9C);
static_assert(offsetof(ParticleRecord, rotate.spinSign) == 0xA0);
static_assert(offsetof(ParticleRecord, trail.length) == 0x98);
static_assert(offsetof(ParticleRecord, trail.lengthVelocity) == 0x9C);
static_assert(offsetof(ParticleRecord, trail.restartAge) == 0xA0);
static_assert(offsetof(ParticleRecord, spawnPos) == 0x98);
static_assert(offsetof(ParticleRecord, collided) == 0xA4);
static_assert(offsetof(ParticleRecord, next) == 0xA8);
static_assert(offsetof(ParticleRecord, padAC) == 0xAC);
static_assert(sizeof(ParticleRecord) == 0xB0);

// The particle list an emitter owns: the walks read count and head, the spawn appends at tail.
struct ParticleList {
    std::int32_t count;
    ::kernel::ps2mem::Ptr32<ParticleRecord> head;
    ::kernel::ps2mem::Ptr32<ParticleRecord> tail;
};
static_assert(offsetof(ParticleList, count) == 0x0);
static_assert(offsetof(ParticleList, head) == 0x4);
static_assert(offsetof(ParticleList, tail) == 0x8);
static_assert(sizeof(ParticleList) == 0xC);

// ParticleEffect::orientType: which ParticleRecord union member the particle steps, and how
// disp_particle_emitter draws it.
// ParticleEffect::attachMode: 1 and 3 spawn at the emitter and drift with followRate; 2 and 3 carry the particle
// with the emitter's node matrix.
enum ParticleAttachMode : std::int32_t {
    kParticleAttachNone = 0,
    kParticleAttachSpawnAtEmitter = 1,
    kParticleAttachFollowNode = 2,
    kParticleAttachSpawnAndFollow = 3,
};

// ParticleEffect::orbitMode: 2 flips the orbit direction at random per particle.
enum ParticleOrbitMode : std::int32_t {
    kParticleOrbitNone = 0,
    kParticleOrbitOn = 1,
    kParticleOrbitRandomDir = 2,
};

// ParticleEffect::ceilingMode / floorMode: where the emitter's Y bound sits.
enum ParticleYBoundMode : std::int32_t {
    kParticleYBoundNone = 0,             // +-10000000
    kParticleYBoundAbsolute = 1,         // ceilingHeight / floorHeight
    kParticleYBoundEmitterRelative = 2,  // plus the emitter's Y
    kParticleYBoundWaterRelative = 3,    // plus the water surface Y under the emitter
};

// ParticleEffectLod::heightSnapMode: what initSpawnedParticle sets a new particle's Y to.
enum ParticleHeightSnapMode : std::int32_t {
    kParticleHeightSnapNone = 0,
    kParticleHeightSnapWater = 1,   // the emitter's water surface Y
    kParticleHeightSnapCamera = 2,  // particleCameraDepth()  // guess
};

enum ParticleOrientType : std::int32_t {
    kParticleOrientNone = 0,      // every reader traps (break)
    kParticleOrientRotate = 1,    // rotate: angle and angular velocity, randomAxis option
    kParticleOrientTrail = 2,     // trail: length along the velocity
    kParticleOrientPoint = 3,     // spawnPos only; disp_particle_emitter draws nothing; guess
    kParticleOrientRotateXY = 4,  // rotate with the XY axis rerolled; parameter-blend draw, layer 19; guess
};

// ParticleManagerState::primMode, ptclmanBuildEnvPacket's texState: the microcode-7 program and the GIF PRIM
// ptclmanBuildVtxPacket tags its vertices with.
enum PtclmanMode : std::int32_t {
    kPtclmanSprite = 0,      // PRIM sprite, 2 vertices; no caller passes it
    kPtclmanCameraCard = 1,  // a card along the camera axes
    kPtclmanMatrixCard = 2,  // a card in the packet matrix's plane
    kPtclmanStreak = 3,      // head to tail, facing the eye
    kPtclmanLitCard = 4,     // kPtclmanMatrixCard lit as a fan
    kPtclmanLitStreak = 5,   // kPtclmanStreak lit as a fan
    kPtclmanNoPrim = 6,      // no vertices (NLOOP 0); no caller passes it
    kPtclmanCellCard = 7,    // kPtclmanMatrixCard with each record's atlas cell origin
    kPtclmanFlat = 8,        // untextured triangle strip (debug_mesh)
};

// recreate_particle_effects allocates count * 0x1BC for ParticleEffectLod::effects; get_particle_effect_from_lod indexes it.
struct ParticleEffect {
    std::int32_t attachMode;  // guess
    std::int32_t spawnLimit;  // guess
    std::int32_t textureId;
    std::int32_t orientType;  // guess
    std::int32_t unlimited;   // guess
    std::int32_t blendFunc;
    float dirSpread;                     // guess
    float spawnRate;                     // guess
    float spawnRateRandom;               // guess
    float life;                          // guess
    float lifeRandom;                    // guess
    float fadeInTime;                    // guess
    float fadeInTimeRandom;              // guess
    float fadeOutTime;                   // guess
    float fadeOutTimeRandom;             // guess
    float speed;                         // guess
    float speedRandom;                   // guess
    float accel;                         // guess
    float velocityDamp;                  // guess
    float emitterVelocityInherit;        // guess
    float gravity;                       // guess
    float size;                          // guess
    float sizeRandom;                    // guess
    float sizeVelocity;                  // guess
    float sizeVelocityRandom;            // guess
    float sizeAccel;                     // guess
    float sizeDamp;                      // guess
    float colorR;                        // guess
    float colorRRandom;                  // guess
    float colorRVelocity;                // guess
    float colorRVelocityRandom;          // guess
    float colorRAccel;                   // guess
    float colorRDamp;                    // guess
    float colorG;                        // guess
    float colorGRandom;                  // guess
    float colorGVelocity;                // guess
    float colorGVelocityRandom;          // guess
    float colorGAccel;                   // guess
    float colorGDamp;                    // guess
    float colorB;                        // guess
    float colorBRandom;                  // guess
    float colorBVelocity;                // guess
    float colorBVelocityRandom;          // guess
    float colorBAccel;                   // guess
    float colorBDamp;                    // guess
    float ceilingHeight;                 // guess
    std::int32_t spawnOffsetOn;          // guess
    float spawnOffsetRandomX;            // guess
    float spawnOffsetRandomY;            // guess
    float spawnOffsetRandomZ;            // guess
    std::int32_t orbitMode;              // guess
    float orbitSpeed;                    // guess
    float orbitSpeedRandom;              // guess
    float orbitAccel;                    // guess
    float orbitDamp;                     // guess
    float rotationVelocity;              // guess
    float rotationVelocityRandom;        // guess
    float rotationAccel;                 // guess
    float rotationDamp;                  // guess
    float trailLength;                   // guess
    float trailLengthRandom;             // guess
    float trailVelocity;                 // guess
    float trailVelocityRandom;           // guess
    float trailAccel;                    // guess
    float trailDamp;                     // guess
    std::int32_t collisionMode;          // guess
    float surfaceRayLength;              // guess
    std::int32_t surfaceRayCount;        // guess
    float surfaceRayInterval;            // guess
    float alpha;                         // guess
    float alphaRandom;                   // guess
    std::int32_t posJitterOn;            // guess
    float posJitter;                     // guess
    float hitRadius;                     // guess
    float bounceVelocityDamp;            // guess
    float bounceAccelDamp;               // guess
    float spawnOffsetX;                  // guess
    float spawnOffsetY;                  // guess
    float spawnOffsetZ;                  // guess
    std::int32_t unused_13C;             // only zeroed
    float floorHeight;                   // guess
    float ceilingVelocityDamp;           // guess
    float ceilingAccelDamp;              // guess
    float ceilingAlphaScale;             // guess
    float floorVelocityDamp;             // guess
    float floorAccelDamp;                // guess
    float floorAlphaScale;               // guess
    std::int32_t ceilingMode;            // guess
    std::int32_t floorMode;              // guess
    std::int32_t angleMode;              // guess
    float startAngle;                    // guess
    std::int32_t killOnHit;              // guess
    std::int32_t rotateBillboard;        // guess
    std::int32_t rerollXYEachStep;       // guess
    float axisXY;                        // guess
    float axisXYRandom;                  // guess
    float innerSizeRatio;                // guess
    float emitterVelocityInheritRandom;  // guess
    float gravityRandom;                 // guess
    std::int32_t randomAxis;             // guess
    float accelSwitchTime;               // guess
    float accelLate;                     // guess
    float velocityDampLate;              // guess
    float sizeSwitchTime;                // guess
    float sizeAccelLate;                 // guess
    float sizeDampLate;                  // guess
    float rotationSwitchTime;            // guess
    float rotationAccelLate;             // guess
    float rotationDampLate;              // guess
    std::int32_t streakFromEmitter;      // guess
    float radiateRangeCoefficient;
};
static_assert(offsetof(ParticleEffect, attachMode) == 0x0);
static_assert(offsetof(ParticleEffect, spawnLimit) == 0x4);
static_assert(offsetof(ParticleEffect, textureId) == 0x8);
static_assert(offsetof(ParticleEffect, orientType) == 0xC);
static_assert(offsetof(ParticleEffect, unlimited) == 0x10);
static_assert(offsetof(ParticleEffect, blendFunc) == 0x14);
static_assert(offsetof(ParticleEffect, dirSpread) == 0x18);
static_assert(offsetof(ParticleEffect, spawnRate) == 0x1C);
static_assert(offsetof(ParticleEffect, spawnRateRandom) == 0x20);
static_assert(offsetof(ParticleEffect, life) == 0x24);
static_assert(offsetof(ParticleEffect, lifeRandom) == 0x28);
static_assert(offsetof(ParticleEffect, fadeInTime) == 0x2C);
static_assert(offsetof(ParticleEffect, fadeInTimeRandom) == 0x30);
static_assert(offsetof(ParticleEffect, fadeOutTime) == 0x34);
static_assert(offsetof(ParticleEffect, fadeOutTimeRandom) == 0x38);
static_assert(offsetof(ParticleEffect, speed) == 0x3C);
static_assert(offsetof(ParticleEffect, speedRandom) == 0x40);
static_assert(offsetof(ParticleEffect, accel) == 0x44);
static_assert(offsetof(ParticleEffect, velocityDamp) == 0x48);
static_assert(offsetof(ParticleEffect, emitterVelocityInherit) == 0x4C);
static_assert(offsetof(ParticleEffect, gravity) == 0x50);
static_assert(offsetof(ParticleEffect, size) == 0x54);
static_assert(offsetof(ParticleEffect, sizeRandom) == 0x58);
static_assert(offsetof(ParticleEffect, sizeVelocity) == 0x5C);
static_assert(offsetof(ParticleEffect, sizeVelocityRandom) == 0x60);
static_assert(offsetof(ParticleEffect, sizeAccel) == 0x64);
static_assert(offsetof(ParticleEffect, sizeDamp) == 0x68);
static_assert(offsetof(ParticleEffect, colorR) == 0x6C);
static_assert(offsetof(ParticleEffect, colorRRandom) == 0x70);
static_assert(offsetof(ParticleEffect, colorRVelocity) == 0x74);
static_assert(offsetof(ParticleEffect, colorRVelocityRandom) == 0x78);
static_assert(offsetof(ParticleEffect, colorRAccel) == 0x7C);
static_assert(offsetof(ParticleEffect, colorRDamp) == 0x80);
static_assert(offsetof(ParticleEffect, colorG) == 0x84);
static_assert(offsetof(ParticleEffect, colorGRandom) == 0x88);
static_assert(offsetof(ParticleEffect, colorGVelocity) == 0x8C);
static_assert(offsetof(ParticleEffect, colorGVelocityRandom) == 0x90);
static_assert(offsetof(ParticleEffect, colorGAccel) == 0x94);
static_assert(offsetof(ParticleEffect, colorGDamp) == 0x98);
static_assert(offsetof(ParticleEffect, colorB) == 0x9C);
static_assert(offsetof(ParticleEffect, colorBRandom) == 0xA0);
static_assert(offsetof(ParticleEffect, colorBVelocity) == 0xA4);
static_assert(offsetof(ParticleEffect, colorBVelocityRandom) == 0xA8);
static_assert(offsetof(ParticleEffect, colorBAccel) == 0xAC);
static_assert(offsetof(ParticleEffect, colorBDamp) == 0xB0);
static_assert(offsetof(ParticleEffect, ceilingHeight) == 0xB4);
static_assert(offsetof(ParticleEffect, spawnOffsetOn) == 0xB8);
static_assert(offsetof(ParticleEffect, spawnOffsetRandomX) == 0xBC);
static_assert(offsetof(ParticleEffect, spawnOffsetRandomY) == 0xC0);
static_assert(offsetof(ParticleEffect, spawnOffsetRandomZ) == 0xC4);
static_assert(offsetof(ParticleEffect, orbitMode) == 0xC8);
static_assert(offsetof(ParticleEffect, orbitSpeed) == 0xCC);
static_assert(offsetof(ParticleEffect, orbitSpeedRandom) == 0xD0);
static_assert(offsetof(ParticleEffect, orbitAccel) == 0xD4);
static_assert(offsetof(ParticleEffect, orbitDamp) == 0xD8);
static_assert(offsetof(ParticleEffect, rotationVelocity) == 0xDC);
static_assert(offsetof(ParticleEffect, rotationVelocityRandom) == 0xE0);
static_assert(offsetof(ParticleEffect, rotationAccel) == 0xE4);
static_assert(offsetof(ParticleEffect, rotationDamp) == 0xE8);
static_assert(offsetof(ParticleEffect, trailLength) == 0xEC);
static_assert(offsetof(ParticleEffect, trailLengthRandom) == 0xF0);
static_assert(offsetof(ParticleEffect, trailVelocity) == 0xF4);
static_assert(offsetof(ParticleEffect, trailVelocityRandom) == 0xF8);
static_assert(offsetof(ParticleEffect, trailAccel) == 0xFC);
static_assert(offsetof(ParticleEffect, trailDamp) == 0x100);
static_assert(offsetof(ParticleEffect, collisionMode) == 0x104);
static_assert(offsetof(ParticleEffect, surfaceRayLength) == 0x108);
static_assert(offsetof(ParticleEffect, surfaceRayCount) == 0x10C);
static_assert(offsetof(ParticleEffect, surfaceRayInterval) == 0x110);
static_assert(offsetof(ParticleEffect, alpha) == 0x114);
static_assert(offsetof(ParticleEffect, alphaRandom) == 0x118);
static_assert(offsetof(ParticleEffect, posJitterOn) == 0x11C);
static_assert(offsetof(ParticleEffect, posJitter) == 0x120);
static_assert(offsetof(ParticleEffect, hitRadius) == 0x124);
static_assert(offsetof(ParticleEffect, bounceVelocityDamp) == 0x128);
static_assert(offsetof(ParticleEffect, bounceAccelDamp) == 0x12C);
static_assert(offsetof(ParticleEffect, spawnOffsetX) == 0x130);
static_assert(offsetof(ParticleEffect, spawnOffsetY) == 0x134);
static_assert(offsetof(ParticleEffect, spawnOffsetZ) == 0x138);
static_assert(offsetof(ParticleEffect, unused_13C) == 0x13C);
static_assert(offsetof(ParticleEffect, floorHeight) == 0x140);
static_assert(offsetof(ParticleEffect, ceilingVelocityDamp) == 0x144);
static_assert(offsetof(ParticleEffect, ceilingAccelDamp) == 0x148);
static_assert(offsetof(ParticleEffect, ceilingAlphaScale) == 0x14C);
static_assert(offsetof(ParticleEffect, floorVelocityDamp) == 0x150);
static_assert(offsetof(ParticleEffect, floorAccelDamp) == 0x154);
static_assert(offsetof(ParticleEffect, floorAlphaScale) == 0x158);
static_assert(offsetof(ParticleEffect, ceilingMode) == 0x15C);
static_assert(offsetof(ParticleEffect, floorMode) == 0x160);
static_assert(offsetof(ParticleEffect, angleMode) == 0x164);
static_assert(offsetof(ParticleEffect, startAngle) == 0x168);
static_assert(offsetof(ParticleEffect, killOnHit) == 0x16C);
static_assert(offsetof(ParticleEffect, rotateBillboard) == 0x170);
static_assert(offsetof(ParticleEffect, rerollXYEachStep) == 0x174);
static_assert(offsetof(ParticleEffect, axisXY) == 0x178);
static_assert(offsetof(ParticleEffect, axisXYRandom) == 0x17C);
static_assert(offsetof(ParticleEffect, innerSizeRatio) == 0x180);
static_assert(offsetof(ParticleEffect, emitterVelocityInheritRandom) == 0x184);
static_assert(offsetof(ParticleEffect, gravityRandom) == 0x188);
static_assert(offsetof(ParticleEffect, randomAxis) == 0x18C);
static_assert(offsetof(ParticleEffect, accelSwitchTime) == 0x190);
static_assert(offsetof(ParticleEffect, accelLate) == 0x194);
static_assert(offsetof(ParticleEffect, velocityDampLate) == 0x198);
static_assert(offsetof(ParticleEffect, sizeSwitchTime) == 0x19C);
static_assert(offsetof(ParticleEffect, sizeAccelLate) == 0x1A0);
static_assert(offsetof(ParticleEffect, sizeDampLate) == 0x1A4);
static_assert(offsetof(ParticleEffect, rotationSwitchTime) == 0x1A8);
static_assert(offsetof(ParticleEffect, rotationAccelLate) == 0x1AC);
static_assert(offsetof(ParticleEffect, rotationDampLate) == 0x1B0);
static_assert(offsetof(ParticleEffect, streakFromEmitter) == 0x1B4);
static_assert(offsetof(ParticleEffect, radiateRangeCoefficient) == 0x1B8);
static_assert(sizeof(ParticleEffect) == 0x1BC);

// get_particle_parameter_blend_doit fills it at the caller's sp+0; the next local is at sp+0x160.
struct ParticleParameter {
    float spawnHeight;                   // guess
    float spawnOffsetScale;              // guess
    std::int32_t spawnLimit;             // guess
    float dirSpread;                     // guess
    float spawnRate;                     // guess
    float spawnRateRandom;               // guess
    float life;                          // guess
    float lifeRandom;                    // guess
    float fadeInTime;                    // guess
    float fadeInTimeRandom;              // guess
    float fadeOutTime;                   // guess
    float fadeOutTimeRandom;             // guess
    float speed;                         // guess
    float speedRandom;                   // guess
    float accel;                         // guess
    float velocityDamp;                  // guess
    float accelSwitchTime;               // guess
    float accelLate;                     // guess
    float velocityDampLate;              // guess
    float emitterVelocityInherit;        // guess
    float gravity;                       // guess
    float size;                          // guess
    float sizeRandom;                    // guess
    float sizeVelocity;                  // guess
    float sizeVelocityRandom;            // guess
    float sizeAccel;                     // guess
    float sizeDamp;                      // guess
    float sizeSwitchTime;                // guess
    float sizeAccelLate;                 // guess
    float sizeDampLate;                  // guess
    float colorR;                        // guess
    float colorRRandom;                  // guess
    float colorRVelocity;                // guess
    float colorRVelocityRandom;          // guess
    float colorRAccel;                   // guess
    float colorRDamp;                    // guess
    float colorG;                        // guess
    float colorGRandom;                  // guess
    float colorGVelocity;                // guess
    float colorGVelocityRandom;          // guess
    float colorGAccel;                   // guess
    float colorGDamp;                    // guess
    float colorB;                        // guess
    float colorBRandom;                  // guess
    float colorBVelocity;                // guess
    float colorBVelocityRandom;          // guess
    float colorBAccel;                   // guess
    float colorBDamp;                    // guess
    float spawnOffsetRandomX;            // guess
    float spawnOffsetRandomY;            // guess
    float spawnOffsetRandomZ;            // guess
    float orbitSpeed;                    // guess
    float orbitSpeedRandom;              // guess
    float orbitAccel;                    // guess
    float orbitDamp;                     // guess
    float rotationVelocity;              // guess
    float rotationVelocityRandom;        // guess
    float rotationAccel;                 // guess
    float rotationDamp;                  // guess
    float rotationSwitchTime;            // guess
    float rotationAccelLate;             // guess
    float rotationDampLate;              // guess
    float trailLength;                   // guess
    float trailLengthRandom;             // guess
    float trailVelocity;                 // guess
    float trailVelocityRandom;           // guess
    float trailAccel;                    // guess
    float trailDamp;                     // guess
    float alpha;                         // guess
    float alphaRandom;                   // guess
    float posJitter;                     // guess
    float bounceVelocityDamp;            // guess
    float bounceAccelDamp;               // guess
    float spawnOffsetX;                  // guess
    float spawnOffsetY;                  // guess
    float spawnOffsetZ;                  // guess
    float ceilingVelocityDamp;           // guess
    float ceilingAccelDamp;              // guess
    float ceilingAlphaScale;             // guess
    float floorVelocityDamp;             // guess
    float floorAccelDamp;                // guess
    float floorAlphaScale;               // guess
    float startAngle;                    // guess
    float axisXY;                        // guess
    float axisXYRandom;                  // guess
    float emitterVelocityInheritRandom;  // guess
    float gravityRandom;                 // guess
    float radiateRangeCoefficient;
};
static_assert(offsetof(ParticleParameter, spawnHeight) == 0x0);
static_assert(offsetof(ParticleParameter, spawnOffsetScale) == 0x4);
static_assert(offsetof(ParticleParameter, spawnLimit) == 0x8);
static_assert(offsetof(ParticleParameter, dirSpread) == 0xC);
static_assert(offsetof(ParticleParameter, spawnRate) == 0x10);
static_assert(offsetof(ParticleParameter, spawnRateRandom) == 0x14);
static_assert(offsetof(ParticleParameter, life) == 0x18);
static_assert(offsetof(ParticleParameter, lifeRandom) == 0x1C);
static_assert(offsetof(ParticleParameter, fadeInTime) == 0x20);
static_assert(offsetof(ParticleParameter, fadeInTimeRandom) == 0x24);
static_assert(offsetof(ParticleParameter, fadeOutTime) == 0x28);
static_assert(offsetof(ParticleParameter, fadeOutTimeRandom) == 0x2C);
static_assert(offsetof(ParticleParameter, speed) == 0x30);
static_assert(offsetof(ParticleParameter, speedRandom) == 0x34);
static_assert(offsetof(ParticleParameter, accel) == 0x38);
static_assert(offsetof(ParticleParameter, velocityDamp) == 0x3C);
static_assert(offsetof(ParticleParameter, accelSwitchTime) == 0x40);
static_assert(offsetof(ParticleParameter, accelLate) == 0x44);
static_assert(offsetof(ParticleParameter, velocityDampLate) == 0x48);
static_assert(offsetof(ParticleParameter, emitterVelocityInherit) == 0x4C);
static_assert(offsetof(ParticleParameter, gravity) == 0x50);
static_assert(offsetof(ParticleParameter, size) == 0x54);
static_assert(offsetof(ParticleParameter, sizeRandom) == 0x58);
static_assert(offsetof(ParticleParameter, sizeVelocity) == 0x5C);
static_assert(offsetof(ParticleParameter, sizeVelocityRandom) == 0x60);
static_assert(offsetof(ParticleParameter, sizeAccel) == 0x64);
static_assert(offsetof(ParticleParameter, sizeDamp) == 0x68);
static_assert(offsetof(ParticleParameter, sizeSwitchTime) == 0x6C);
static_assert(offsetof(ParticleParameter, sizeAccelLate) == 0x70);
static_assert(offsetof(ParticleParameter, sizeDampLate) == 0x74);
static_assert(offsetof(ParticleParameter, colorR) == 0x78);
static_assert(offsetof(ParticleParameter, colorRRandom) == 0x7C);
static_assert(offsetof(ParticleParameter, colorRVelocity) == 0x80);
static_assert(offsetof(ParticleParameter, colorRVelocityRandom) == 0x84);
static_assert(offsetof(ParticleParameter, colorRAccel) == 0x88);
static_assert(offsetof(ParticleParameter, colorRDamp) == 0x8C);
static_assert(offsetof(ParticleParameter, colorG) == 0x90);
static_assert(offsetof(ParticleParameter, colorGRandom) == 0x94);
static_assert(offsetof(ParticleParameter, colorGVelocity) == 0x98);
static_assert(offsetof(ParticleParameter, colorGVelocityRandom) == 0x9C);
static_assert(offsetof(ParticleParameter, colorGAccel) == 0xA0);
static_assert(offsetof(ParticleParameter, colorGDamp) == 0xA4);
static_assert(offsetof(ParticleParameter, colorB) == 0xA8);
static_assert(offsetof(ParticleParameter, colorBRandom) == 0xAC);
static_assert(offsetof(ParticleParameter, colorBVelocity) == 0xB0);
static_assert(offsetof(ParticleParameter, colorBVelocityRandom) == 0xB4);
static_assert(offsetof(ParticleParameter, colorBAccel) == 0xB8);
static_assert(offsetof(ParticleParameter, colorBDamp) == 0xBC);
static_assert(offsetof(ParticleParameter, spawnOffsetRandomX) == 0xC0);
static_assert(offsetof(ParticleParameter, spawnOffsetRandomY) == 0xC4);
static_assert(offsetof(ParticleParameter, spawnOffsetRandomZ) == 0xC8);
static_assert(offsetof(ParticleParameter, orbitSpeed) == 0xCC);
static_assert(offsetof(ParticleParameter, orbitSpeedRandom) == 0xD0);
static_assert(offsetof(ParticleParameter, orbitAccel) == 0xD4);
static_assert(offsetof(ParticleParameter, orbitDamp) == 0xD8);
static_assert(offsetof(ParticleParameter, rotationVelocity) == 0xDC);
static_assert(offsetof(ParticleParameter, rotationVelocityRandom) == 0xE0);
static_assert(offsetof(ParticleParameter, rotationAccel) == 0xE4);
static_assert(offsetof(ParticleParameter, rotationDamp) == 0xE8);
static_assert(offsetof(ParticleParameter, rotationSwitchTime) == 0xEC);
static_assert(offsetof(ParticleParameter, rotationAccelLate) == 0xF0);
static_assert(offsetof(ParticleParameter, rotationDampLate) == 0xF4);
static_assert(offsetof(ParticleParameter, trailLength) == 0xF8);
static_assert(offsetof(ParticleParameter, trailLengthRandom) == 0xFC);
static_assert(offsetof(ParticleParameter, trailVelocity) == 0x100);
static_assert(offsetof(ParticleParameter, trailVelocityRandom) == 0x104);
static_assert(offsetof(ParticleParameter, trailAccel) == 0x108);
static_assert(offsetof(ParticleParameter, trailDamp) == 0x10C);
static_assert(offsetof(ParticleParameter, alpha) == 0x110);
static_assert(offsetof(ParticleParameter, alphaRandom) == 0x114);
static_assert(offsetof(ParticleParameter, posJitter) == 0x118);
static_assert(offsetof(ParticleParameter, bounceVelocityDamp) == 0x11C);
static_assert(offsetof(ParticleParameter, bounceAccelDamp) == 0x120);
static_assert(offsetof(ParticleParameter, spawnOffsetX) == 0x124);
static_assert(offsetof(ParticleParameter, spawnOffsetY) == 0x128);
static_assert(offsetof(ParticleParameter, spawnOffsetZ) == 0x12C);
static_assert(offsetof(ParticleParameter, ceilingVelocityDamp) == 0x130);
static_assert(offsetof(ParticleParameter, ceilingAccelDamp) == 0x134);
static_assert(offsetof(ParticleParameter, ceilingAlphaScale) == 0x138);
static_assert(offsetof(ParticleParameter, floorVelocityDamp) == 0x13C);
static_assert(offsetof(ParticleParameter, floorAccelDamp) == 0x140);
static_assert(offsetof(ParticleParameter, floorAlphaScale) == 0x144);
static_assert(offsetof(ParticleParameter, startAngle) == 0x148);
static_assert(offsetof(ParticleParameter, axisXY) == 0x14C);
static_assert(offsetof(ParticleParameter, axisXYRandom) == 0x150);
static_assert(offsetof(ParticleParameter, emitterVelocityInheritRandom) == 0x154);
static_assert(offsetof(ParticleParameter, gravityRandom) == 0x158);
static_assert(offsetof(ParticleParameter, radiateRangeCoefficient) == 0x15C);
static_assert(sizeof(ParticleParameter) == 0x160);

// create_particle_effect_lod: malloc_from_root_partition(0x140).
struct ParticleEffectLod {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t clipShape;          // guess
    std::int32_t clipRadiusOrSizeX;  // guess
    std::int32_t lodLevelCount;      // guess
    float lod2EnterDist;             // guess
    float lod2LeaveDist;             // guess
    float lod1EnterDist;             // guess
    float lod1LeaveDist;             // guess
    std::int32_t maxParticles;       // guess
    std::int32_t clipCenterScale;    // guess
    float fogRatio;                  // guess
    float fadeInDist;                // guess
    float fadeOutStartDist;          // guess
    float fadeOutEndDist;            // guess
    std::int32_t matrixSelect;       // guess
    std::uint8_t pad38[0x8];
    float polygonDir[4];            // guess
    float polygonScaleX;            // guess
    float polygonScaleY;            // guess
    float alpha1;                   // guess
    float alpha2;                   // guess
    std::int32_t alignToDirection;  // guess
    std::int32_t colorSourceMode;   // guess
    float colorSourceBlend;         // guess
    float colorSourceScale;         // guess
    std::int32_t clipSizeY;         // guess
    std::int32_t clipSizeZ;         // guess
    float spawnHeight;              // guess
    std::int32_t cellColumns;       // guess
    std::int32_t cellRows;          // guess
    std::int32_t cellRandomStart;   // guess
    std::int32_t cellRandomDir;     // guess
    std::int32_t cellLoop;          // guess
    float cellRate;                 // guess
    float cellRateRandom;           // guess
    float cellAccel;                // guess
    float cellDamp;                 // guess
    float cellAnimStartAge;         // guess
    float followRate;               // guess
    float followRateRandom;         // guess
    float spawnOffsetScale;         // guess
    std::int32_t lightMode;         // 1: lit by the scene brightness (batch / motion-blur paths)  // guess
    float envFadeW;         // the w of the lit-fade vector ptclmanBuildEnvPacket takes; 1.0 by default  // guess
    float brightnessScale;  // guess
    std::int32_t cameraFollowAttr;
    std::int32_t dispGateMode;    // guess
    std::int32_t layerSelect;     // guess
    std::int32_t heightSnapMode;  // guess
    std::int32_t yBoundsOn;       // guess
    std::int32_t effectCount;
    Ptr32<ParticleEffect> effects;
    Ptr32<SParticleSheetData> sheet;
    std::int32_t polygonScaled;  // guess
    float polygonScaleRotation[16];
    std::int32_t cellTotal;  // guess
    float cellTotalF;        // guess
    float cellColumnsF;      // guess
    float cellWidthUV;       // guess
    float cellHeightUV;      // guess
    float boundMarginScale;  // guess
    std::uint8_t pad138[0x8];
};
static_assert(offsetof(ParticleEffectLod, clipShape) == 0x0);
static_assert(offsetof(ParticleEffectLod, clipRadiusOrSizeX) == 0x4);
static_assert(offsetof(ParticleEffectLod, lodLevelCount) == 0x8);
static_assert(offsetof(ParticleEffectLod, lod2EnterDist) == 0xC);
static_assert(offsetof(ParticleEffectLod, lod2LeaveDist) == 0x10);
static_assert(offsetof(ParticleEffectLod, lod1EnterDist) == 0x14);
static_assert(offsetof(ParticleEffectLod, lod1LeaveDist) == 0x18);
static_assert(offsetof(ParticleEffectLod, maxParticles) == 0x1C);
static_assert(offsetof(ParticleEffectLod, clipCenterScale) == 0x20);
static_assert(offsetof(ParticleEffectLod, fogRatio) == 0x24);
static_assert(offsetof(ParticleEffectLod, fadeInDist) == 0x28);
static_assert(offsetof(ParticleEffectLod, fadeOutStartDist) == 0x2C);
static_assert(offsetof(ParticleEffectLod, fadeOutEndDist) == 0x30);
static_assert(offsetof(ParticleEffectLod, matrixSelect) == 0x34);
static_assert(offsetof(ParticleEffectLod, polygonDir) == 0x40);
static_assert(offsetof(ParticleEffectLod, polygonScaleX) == 0x50);
static_assert(offsetof(ParticleEffectLod, polygonScaleY) == 0x54);
static_assert(offsetof(ParticleEffectLod, alpha1) == 0x58);
static_assert(offsetof(ParticleEffectLod, alpha2) == 0x5C);
static_assert(offsetof(ParticleEffectLod, alignToDirection) == 0x60);
static_assert(offsetof(ParticleEffectLod, colorSourceMode) == 0x64);
static_assert(offsetof(ParticleEffectLod, colorSourceBlend) == 0x68);
static_assert(offsetof(ParticleEffectLod, colorSourceScale) == 0x6C);
static_assert(offsetof(ParticleEffectLod, clipSizeY) == 0x70);
static_assert(offsetof(ParticleEffectLod, clipSizeZ) == 0x74);
static_assert(offsetof(ParticleEffectLod, spawnHeight) == 0x78);
static_assert(offsetof(ParticleEffectLod, cellColumns) == 0x7C);
static_assert(offsetof(ParticleEffectLod, cellRows) == 0x80);
static_assert(offsetof(ParticleEffectLod, cellRandomStart) == 0x84);
static_assert(offsetof(ParticleEffectLod, cellRandomDir) == 0x88);
static_assert(offsetof(ParticleEffectLod, cellLoop) == 0x8C);
static_assert(offsetof(ParticleEffectLod, cellRate) == 0x90);
static_assert(offsetof(ParticleEffectLod, cellRateRandom) == 0x94);
static_assert(offsetof(ParticleEffectLod, cellAccel) == 0x98);
static_assert(offsetof(ParticleEffectLod, cellDamp) == 0x9C);
static_assert(offsetof(ParticleEffectLod, cellAnimStartAge) == 0xA0);
static_assert(offsetof(ParticleEffectLod, followRate) == 0xA4);
static_assert(offsetof(ParticleEffectLod, followRateRandom) == 0xA8);
static_assert(offsetof(ParticleEffectLod, spawnOffsetScale) == 0xAC);
static_assert(offsetof(ParticleEffectLod, lightMode) == 0xB0);
static_assert(offsetof(ParticleEffectLod, envFadeW) == 0xB4);
static_assert(offsetof(ParticleEffectLod, brightnessScale) == 0xB8);
static_assert(offsetof(ParticleEffectLod, cameraFollowAttr) == 0xBC);
static_assert(offsetof(ParticleEffectLod, dispGateMode) == 0xC0);
static_assert(offsetof(ParticleEffectLod, layerSelect) == 0xC4);
static_assert(offsetof(ParticleEffectLod, heightSnapMode) == 0xC8);
static_assert(offsetof(ParticleEffectLod, yBoundsOn) == 0xCC);
static_assert(offsetof(ParticleEffectLod, effectCount) == 0xD0);
static_assert(offsetof(ParticleEffectLod, effects) == 0xD4);
static_assert(offsetof(ParticleEffectLod, sheet) == 0xD8);
static_assert(offsetof(ParticleEffectLod, polygonScaled) == 0xDC);
static_assert(offsetof(ParticleEffectLod, polygonScaleRotation) == 0xE0);
static_assert(offsetof(ParticleEffectLod, cellTotal) == 0x120);
static_assert(offsetof(ParticleEffectLod, cellTotalF) == 0x124);
static_assert(offsetof(ParticleEffectLod, cellColumnsF) == 0x128);
static_assert(offsetof(ParticleEffectLod, cellWidthUV) == 0x12C);
static_assert(offsetof(ParticleEffectLod, cellHeightUV) == 0x130);
static_assert(offsetof(ParticleEffectLod, boundMarginScale) == 0x134);
static_assert(sizeof(ParticleEffectLod) == 0x140);

// add_particle_segment and get_particle_effect_id_by_name step the segment's records by 0x54.
struct SParticleSheetData {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::uint8_t pad00[0xC];
    std::int32_t mainNpeData;  // load_npe_file_main's buffer (file slot at +0x0)  // guess
    std::uint8_t pad10[0xC];
    std::int32_t subNpeData;  // load_npe_file_sub's buffer (file slot at +0x10)  // guess
    std::uint8_t pad20[0x4];
    Ptr32<const char> name;
    std::int32_t budgetPriority;  // guess
    std::uint32_t joinGroup;      // guess
    float joinRadius;             // guess
    std::int32_t sortKey;         // guess
    std::uint8_t pad38[0xC];
    std::uint32_t damageDefRef;  // guess
    Ptr32<ParticleEffectLod> mainLod;
    Ptr32<ParticleEffectLod> subLod;
    std::uint8_t pad50[0x4];
};
static_assert(offsetof(SParticleSheetData, mainNpeData) == 0xC);
static_assert(offsetof(SParticleSheetData, subNpeData) == 0x1C);
static_assert(offsetof(SParticleSheetData, name) == 0x24);
static_assert(offsetof(SParticleSheetData, budgetPriority) == 0x28);
static_assert(offsetof(SParticleSheetData, joinGroup) == 0x2C);
static_assert(offsetof(SParticleSheetData, joinRadius) == 0x30);
static_assert(offsetof(SParticleSheetData, sortKey) == 0x34);
static_assert(offsetof(SParticleSheetData, damageDefRef) == 0x44);
static_assert(offsetof(SParticleSheetData, mainLod) == 0x48);
static_assert(offsetof(SParticleSheetData, subLod) == 0x4C);
static_assert(sizeof(SParticleSheetData) == 0x54);

// ParticleEmitter::axisMode: the column of the emitter quaternion's matrix emitterQuatToAxis writes to
// direction; 3..5 negate it, and any other value runs 5.
enum ParticleAxisMode : std::int32_t {
    kParticleAxisZ = 0,
    kParticleAxisY = 1,
    kParticleAxisX = 2,
    kParticleAxisNegZ = 3,
    kParticleAxisNegY = 4,
    kParticleAxisNegX = 5,
};

// get_particle_emitter_from_emitter_id returns the record +0x10; ParticleEmitterList::next ends it at +0x1A0.
struct ParticleEmitter {
    float velocity[4];  // guess
    float position[4];
    float quaternion[4];
    float direction[4];       // guess
    float prevPosition[4];    // guess
    float prevQuaternion[4];  // guess
    float prevDirection[4];   // guess
    float color[4];           // guess
    float dispPos[4];         // guess
    float facingDir[4];       // guess
    float surfaceHitPos[4];   // guess
    float surfacePlane[4];
    std::int32_t axisMode;  // guess
    std::int32_t geometryPointerReference;
    std::uint8_t padC8[0x8];
    GeometryPointer geometryPointer;
    std::int32_t dispPosDone;    // guess
    std::int32_t spawnFinished;  // guess
    std::int32_t effectIndex;
    float spawnCarry;           // guess
    std::int32_t spawnedCount;  // guess
    ParticleList particles;
    float cameraDistance;            // guess
    float cameraDepth;               // guess
    float alphaBase;                 // guess
    float distanceFade;              // guess
    float alphaScale;                // guess
    float sizeScale;                 // guess
    std::int32_t waterSurfaceFound;  // guess
    float waterSurfaceY;             // guess
    float ceilingY;                  // guess
    float floorY;                    // guess
    std::int32_t deleteFuncEnable;   // guess
    std::int32_t deleteFunc;         // guess
    std::int32_t subLink;            // guess
    std::int32_t needDisp;
    std::int32_t generateFlag;
    float npeBlendRatio;
    std::uint8_t collisionFinder[20];
    float surfaceRayTimer;     // guess
    std::int32_t surfaceHit;   // guess
    std::int32_t hitEffect;    // guess
    std::int32_t forceSpawn;   // guess
    float cameraAngle;         // guess
    std::int32_t dispEnabled;  // guess
    std::uint8_t pad19C[0x4];
};
static_assert(offsetof(ParticleEmitter, velocity) == 0x0);
static_assert(offsetof(ParticleEmitter, position) == 0x10);
static_assert(offsetof(ParticleEmitter, quaternion) == 0x20);
static_assert(offsetof(ParticleEmitter, direction) == 0x30);
static_assert(offsetof(ParticleEmitter, prevPosition) == 0x40);
static_assert(offsetof(ParticleEmitter, prevQuaternion) == 0x50);
static_assert(offsetof(ParticleEmitter, prevDirection) == 0x60);
static_assert(offsetof(ParticleEmitter, color) == 0x70);
static_assert(offsetof(ParticleEmitter, dispPos) == 0x80);
static_assert(offsetof(ParticleEmitter, facingDir) == 0x90);
static_assert(offsetof(ParticleEmitter, surfaceHitPos) == 0xA0);
static_assert(offsetof(ParticleEmitter, surfacePlane) == 0xB0);
static_assert(offsetof(ParticleEmitter, axisMode) == 0xC0);
static_assert(offsetof(ParticleEmitter, geometryPointerReference) == 0xC4);
static_assert(offsetof(ParticleEmitter, geometryPointer) == 0xD0);
static_assert(offsetof(ParticleEmitter, dispPosDone) == 0x110);
static_assert(offsetof(ParticleEmitter, spawnFinished) == 0x114);
static_assert(offsetof(ParticleEmitter, effectIndex) == 0x118);
static_assert(offsetof(ParticleEmitter, spawnCarry) == 0x11C);
static_assert(offsetof(ParticleEmitter, spawnedCount) == 0x120);
static_assert(offsetof(ParticleEmitter, particles) == 0x124);
static_assert(offsetof(ParticleEmitter, particles.count) == 0x124);
static_assert(offsetof(ParticleEmitter, particles.head) == 0x128);
static_assert(offsetof(ParticleEmitter, particles.tail) == 0x12C);
static_assert(offsetof(ParticleEmitter, cameraDistance) == 0x130);
static_assert(offsetof(ParticleEmitter, cameraDepth) == 0x134);
static_assert(offsetof(ParticleEmitter, alphaBase) == 0x138);
static_assert(offsetof(ParticleEmitter, distanceFade) == 0x13C);
static_assert(offsetof(ParticleEmitter, alphaScale) == 0x140);
static_assert(offsetof(ParticleEmitter, sizeScale) == 0x144);
static_assert(offsetof(ParticleEmitter, waterSurfaceFound) == 0x148);
static_assert(offsetof(ParticleEmitter, waterSurfaceY) == 0x14C);
static_assert(offsetof(ParticleEmitter, ceilingY) == 0x150);
static_assert(offsetof(ParticleEmitter, floorY) == 0x154);
static_assert(offsetof(ParticleEmitter, deleteFuncEnable) == 0x158);
static_assert(offsetof(ParticleEmitter, deleteFunc) == 0x15C);
static_assert(offsetof(ParticleEmitter, subLink) == 0x160);
static_assert(offsetof(ParticleEmitter, needDisp) == 0x164);
static_assert(offsetof(ParticleEmitter, generateFlag) == 0x168);
static_assert(offsetof(ParticleEmitter, npeBlendRatio) == 0x16C);
static_assert(offsetof(ParticleEmitter, collisionFinder) == 0x170);
static_assert(offsetof(ParticleEmitter, surfaceRayTimer) == 0x184);
static_assert(offsetof(ParticleEmitter, surfaceHit) == 0x188);
static_assert(offsetof(ParticleEmitter, hitEffect) == 0x18C);
static_assert(offsetof(ParticleEmitter, forceSpawn) == 0x190);
static_assert(offsetof(ParticleEmitter, cameraAngle) == 0x194);
static_assert(offsetof(ParticleEmitter, dispEnabled) == 0x198);
static_assert(sizeof(ParticleEmitter) == 0x1A0);

// malloc_from_src_partition(.., 0x1C0, ..) at 0x402C7C28, 0x402C7C98, 0x402C7D48; the walks follow next, 0x402C7E04.
struct ParticleEmitterList {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<SParticleSheetData> effectSheet;
    std::uint8_t pad4[0xC];
    ParticleEmitter emitter;
    Ptr32<ParticleEmitterList> next;
    std::uint8_t pad1B4[0xC];
};
static_assert(offsetof(ParticleEmitterList, effectSheet) == 0x0);
static_assert(offsetof(ParticleEmitterList, emitter) == 0x10);
static_assert(offsetof(ParticleEmitterList, next) == 0x1B0);
static_assert(sizeof(ParticleEmitterList) == 0x1C0);

// GetGeoDispClass: the object +0x20 for type 0x24. Offsets clip_particle_geodisp reads and writes.
struct GeoDispClass {
    std::uint8_t pad00[0x4];
    float sortKey;  // guess
    std::uint8_t pad08[0x8];
    float boundSphere[4];  // guess
    float viewZ;           // guess
    float unused_viewZ24;  // getZ result lane 1 (a copy of viewZ), written, never read
    float unused_viewZ28;  // getZ result lane 2 (a copy of viewZ), written, never read
    std::uint8_t pad2C[0x4];
    float clipResult;    // guess
    float transparency;  // ClipLayoutObjModel copies DispModelClass::transparency here  // guess
    std::uint8_t pad38[0x8];
    float normalLightMatrix[16];  // guess
    float lightColorMatrix[16];   // guess
    union {
        std::uint64_t lightFlags;      // guess
        std::uint8_t lightFlagsByte0;  // guess
    };
    std::uint8_t padC8[0x8];
    std::uint32_t dispFunc;        // guess
    std::uint32_t preDispFunc;     // guess
    std::uint32_t clipFunc;        // guess
    std::uint32_t visibilityFunc;  // its non-zero result keeps a layout object drawn  // guess
    std::uint32_t calcLightFunc;   // guess
    std::uint32_t preDispArg;      // the third argument of preDispFunc  // guess
    std::int32_t emitterList;      // guess
    std::int32_t name;             // guess
};
static_assert(offsetof(GeoDispClass, sortKey) == 0x04);
static_assert(offsetof(GeoDispClass, boundSphere) == 0x10);
static_assert(offsetof(GeoDispClass, viewZ) == 0x20);
static_assert(offsetof(GeoDispClass, unused_viewZ24) == 0x24);
static_assert(offsetof(GeoDispClass, unused_viewZ28) == 0x28);
static_assert(offsetof(GeoDispClass, clipResult) == 0x30);
static_assert(offsetof(GeoDispClass, transparency) == 0x34);
static_assert(offsetof(GeoDispClass, normalLightMatrix) == 0x40);
static_assert(offsetof(GeoDispClass, lightColorMatrix) == 0x80);
static_assert(offsetof(GeoDispClass, lightFlags) == 0xC0);
static_assert(offsetof(GeoDispClass, lightFlagsByte0) == 0xC0);
static_assert(offsetof(GeoDispClass, dispFunc) == 0xD0);
static_assert(offsetof(GeoDispClass, preDispFunc) == 0xD4);
static_assert(offsetof(GeoDispClass, clipFunc) == 0xD8);
static_assert(offsetof(GeoDispClass, visibilityFunc) == 0xDC);
static_assert(offsetof(GeoDispClass, calcLightFunc) == 0xE0);
static_assert(offsetof(GeoDispClass, preDispArg) == 0xE4);
static_assert(offsetof(GeoDispClass, emitterList) == 0xE8);
static_assert(offsetof(GeoDispClass, name) == 0xEC);

// GeoDispClass::lightFlags bit 1: the lighting-off path found a point work light and loaded it.
inline constexpr std::uint64_t kGeoDispSinglePointLight = 0x2ull;  // guess

// Kind 0x24: CreateGeoDispObj makes 0x110 bytes; GetGeoDispClass returns +0x20. GeoDispClass has no proven size,
// so neither has this.
struct GeoDispObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    GeoDispClass geoDisp20;
};
static_assert(offsetof(GeoDispObj, header) == 0x0);
static_assert(offsetof(GeoDispObj, geoDisp20) == 0x20);

}  // namespace manager

inline ::manager::ParticleList* particleFreePool() {
    return ::kernel::ps2mem::ps2ptr<::manager::ParticleList>(cell::manager::particleFreePool);
}
