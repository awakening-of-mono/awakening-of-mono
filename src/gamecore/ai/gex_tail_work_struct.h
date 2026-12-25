#pragma once

#include <cstddef>
#include <cstdint>
#include "ai_util/animal_work_struct.h"

// The cut gex tail's work, as runBowDamageLoop and its state helpers use it. No sizeof assert: the routines fix
// members up to +0x7F only.
namespace gamecore {

// GexTailWork::state / nextState (gexTailUpdateState's jump table at 0x40232710).
enum GexTailState : std::int32_t {
    kGexTailLoose = 0,     // nico_SmallLizardTailStart without a parent geometry; no arm; guess
    kGexTailAttached = 1,  // leaves when the owner flags the cut
    kGexTailFalling = 2,   // entered with SCRTailDamage; leaves on landing or ControlMode_GEX_TAIL_DEATH
    kGexTailLanded = 3,    // entered with SCRDeath
    kGexTailDone = 4,      // guess
};

struct GexTailWork {
    std::uint8_t pad00[0x14];
    AnimalOptimize optimize;  // the record AI_OptFloatFrameSample fills
    std::uint32_t ownerObj;   // guess
    std::int32_t state;       // guess
    std::int32_t nextState;   // guess
    std::int32_t landed;      // guess
    float landPos[4];         // guess
    float landNormal[4];      // guess
    float rayBase[4];         // guess
    float attachedQuat[4];    // gextailSetLandQuat / gextailStopColProc copy it to the layout  // guess
    float attachBaseQuat[4];  // layout quat at attach; gextailUpdateQuat rebuilds attachedQuat from its axes  // guess
};
static_assert(offsetof(GexTailWork, optimize) == 0x14);
static_assert(offsetof(GexTailWork, ownerObj) == 0x20);
static_assert(offsetof(GexTailWork, state) == 0x24);
static_assert(offsetof(GexTailWork, nextState) == 0x28);
static_assert(offsetof(GexTailWork, landed) == 0x2C);
static_assert(offsetof(GexTailWork, landPos) == 0x30);
static_assert(offsetof(GexTailWork, landNormal) == 0x40);
static_assert(offsetof(GexTailWork, rayBase) == 0x50);
static_assert(offsetof(GexTailWork, attachedQuat) == 0x60);
static_assert(offsetof(GexTailWork, attachBaseQuat) == 0x70);

}  // namespace gamecore
