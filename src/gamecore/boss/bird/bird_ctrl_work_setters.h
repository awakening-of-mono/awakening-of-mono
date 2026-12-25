#pragma once
#include "bird_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../motion/move_ctrl_work_struct.h"
#include "../../animation/gaze_ctrl_work_struct.h"

namespace gamecore {

// Exact port of setParamBirdCtrlWork (RETAIL GAMECORE 0x40204278)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E4F40 -- one multiply by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- setParamBirdCtrlWork is hookable
// UNRECOVERABLE: where `birdCtrlWork` sits among the ten floats.  GPR and FP arguments
// come from independent PS2 pools, so `f(ptr, 10 floats)` and `f(6 floats, ptr, ...)`
// compile to byte-identical code -- the disassembly cannot decide it.  CHOICE: leave it
// in the 9th position it already occupied, immediately after the eight register floats
// and before the two stack floats.  Tie-breaker: no host call site exists yet, so the
// only constraint is not to disturb the existing declaration order.
inline void setParamBirdCtrlWork(float thrustAccel, float gravityAccel, float dragCoff, float levelMinSpeed,
                                 float minSpeed, float brakeDragCoff, float maxPitchRateDeg, float maxTurnRateDeg,
                                 int birdCtrlWork, float turnRollRatio, float rotInterpTime) {
    AOM_MOD_HOOK(setParamBirdCtrlWork, thrustAccel, gravityAccel, dragCoff, levelMinSpeed, minSpeed, brakeDragCoff,
                 maxPitchRateDeg, maxTurnRateDeg, birdCtrlWork, turnRollRatio, rotInterpTime);
    BirdCtrlWork* const bw = ::kernel::ps2mem::ps2ptr<BirdCtrlWork>(static_cast<std::uint32_t>(birdCtrlWork));
    bw->rotInterpTime = rotInterpTime;
    bw->thrustAccel = thrustAccel;
    bw->gravityAccel = gravityAccel;
    bw->dragCoff = dragCoff;
    bw->levelMinSpeed = levelMinSpeed;
    bw->minSpeed = minSpeed;
    bw->brakeDragCoff = brakeDragCoff;
    bw->turnRollRatio = turnRollRatio;
    bw->maxTurnRate = std::abs(maxTurnRateDeg * 0x1.1df46ap-6f);
    bw->maxPitchRate = std::abs(maxPitchRateDeg * 0x1.1df46ap-6f);
}

// Exact port of setRouteAttackBirdCtrlWork (RETAIL GAMECORE 0x402042C8)
// UPGRADED: mods -- setRouteAttackBirdCtrlWork is hookable
inline void setRouteAttackBirdCtrlWork(uint8_t* birdCtrlWork) {
    AOM_MOD_HOOK(setRouteAttackBirdCtrlWork, birdCtrlWork);
    BirdCtrlWork* const w = reinterpret_cast<BirdCtrlWork*>(birdCtrlWork);
    w->routeAttackMode = 1;
    w->routeAttack = 1;
}

// Exact port of resetRouteAttackBirdCtrlWork (RETAIL GAMECORE 0x402042D8)
// UPGRADED: mods -- resetRouteAttackBirdCtrlWork is hookable
inline void resetRouteAttackBirdCtrlWork(uint8_t* birdCtrlWork) {
    AOM_MOD_HOOK(resetRouteAttackBirdCtrlWork, birdCtrlWork);
    BirdCtrlWork* const w = reinterpret_cast<BirdCtrlWork*>(birdCtrlWork);
    w->routeAttackMode = 0;
    w->routeAttack = 0;
}

// Exact port of setFlapWingBirdCtrlWork (RETAIL GAMECORE 0x402042E8)
// UPGRADED: mods -- setFlapWingBirdCtrlWork is hookable
inline void setFlapWingBirdCtrlWork(int birdCtrlWork, uint32_t flapWing) {
    AOM_MOD_HOOK(setFlapWingBirdCtrlWork, birdCtrlWork, flapWing);
    BirdCtrlWork* const w = ::kernel::ps2mem::ps2ptr<BirdCtrlWork>(static_cast<std::uint32_t>(birdCtrlWork));
    w->flapWing = flapWing;
}

// Exact port of setHoveringBirdCtrlWork (RETAIL GAMECORE 0x402042F0)
// UPGRADED: mods -- setHoveringBirdCtrlWork is hookable
inline void setHoveringBirdCtrlWork(int birdCtrlWork, int hovering) {
    AOM_MOD_HOOK(setHoveringBirdCtrlWork, birdCtrlWork, hovering);
    BirdCtrlWork* const w = ::kernel::ps2mem::ps2ptr<BirdCtrlWork>(static_cast<std::uint32_t>(birdCtrlWork));
    w->hovering = hovering;
}

// Exact port of setHoverAttackBirdCtrlWork (RETAIL GAMECORE 0x402042F8)
// UPGRADED: mods -- setHoverAttackBirdCtrlWork is hookable
inline void setHoverAttackBirdCtrlWork(uint8_t* work, int value) {
    AOM_MOD_HOOK(setHoverAttackBirdCtrlWork, work, value);
    BirdCtrlWork* const w = reinterpret_cast<BirdCtrlWork*>(work);
    w->hoverAttack = value;
}

// Exact port of setBirdModeGazeCtrlWork (RETAIL GAMECORE 0x40208678)
// UPGRADED: mods -- setBirdModeGazeCtrlWork is hookable
inline void setBirdModeGazeCtrlWork(int gazeCtrlWork, uint32_t birdMode) {
    AOM_MOD_HOOK(setBirdModeGazeCtrlWork, gazeCtrlWork, birdMode);
    ::kernel::ps2mem::ps2ptr<GazeCtrlWork>(static_cast<std::uint32_t>(gazeCtrlWork))->birdMode = birdMode;
}

// Exact port of SCRFuncBirdSetAttainFarPosForPathData (RETAIL GAMECORE 0x40135608)
// UPGRADED: mods -- SCRFuncBirdSetAttainFarPosForPathData is hookable
inline void SCRFuncBirdSetAttainFarPosForPathData(intptr_t obj, intptr_t event1, intptr_t event2) {
    AOM_MOD_HOOK(SCRFuncBirdSetAttainFarPosForPathData, obj, event1, event2);
    // retail 40135628 jal; delay slot 4013562C is `daddu s3,a2,zero` -- a0 is unwritten
    // from the entry to the call, so it is obj.
    intptr_t aiWork = reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    intptr_t pathInfo = aiWork + 0x10;

    float pointData1[4];
    float pointData2[4];

    intptr_t point1 =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event1), reinterpret_cast<int32_t*>(pointData1));
    intptr_t point2 =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event2), reinterpret_cast<int32_t*>(pointData2));

    if (point1 == 0) {
        return;
    }

    if (point2 == 0) {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point1));
        return;
    }

    // Get current position
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    float* currentPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objData->posPtr.addr));

    // Compute distance squared (XZ plane only) from current position to point1
    // VU0: vsub.xyzw, vmul.xz, vaddbc.x.z (horizontal sum X+Z only)
    float* p1 = reinterpret_cast<float*>(point1);
    float dx1 = p1[0] - currentPos[0];
    float dz1 = p1[2] - currentPos[2];
    float distSq1 = dx1 * dx1 + dz1 * dz1;

    // Compute distance squared (XZ plane only) from current position to point2
    float* p2 = reinterpret_cast<float*>(point2);
    float dx2 = p2[0] - currentPos[0];
    float dz2 = p2[2] - currentPos[2];
    float distSq2 = dx2 * dx2 + dz2 * dz2;

    // Set attainment to FARTHER point (c.olt.s f0,f1 -> bc1f = if not (dist2 < dist1))
    if (distSq2 < distSq1) {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point1));
    } else {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point2));
    }
}

}  // namespace gamecore
