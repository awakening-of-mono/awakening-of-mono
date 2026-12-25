#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/ios_math.h"         // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "ai_util/animal_work_struct.h"

namespace gamecore {
inline void KiteSpecial_SetNewPathPoint(float* outPos, void* specialLayout, ::gamecore::KitePathWork* kiteWork,
                                        float* targetPos);  // wildlife/small_kite_special_path.h
}

// Exact port of computeEntityApproachState (RETAIL GAMECORE 0x4019F850)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40190B68 -- approach work fields moved; state 6 asks KiteSpecial_SetNewPathPoint
// UPGRADED: mods -- computeEntityApproachState is hookable
// Jump table 0x402320F0, indexed by state-1: 1, 2, 3, 4 = the epilogue, 5, 6.
inline void computeEntityApproachState(uint8_t* entity, uint8_t* work) {
    AOM_MOD_HOOK(computeEntityApproachState, entity, work);
    ::gamecore::KiteWork* const entityObj = reinterpret_cast<::gamecore::KiteWork*>(entity);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // work is the entity's own +0x7E0 block (kite_state_machine passes bytes7E0).
    ::gamecore::KiteWork* const blk =
        reinterpret_cast<::gamecore::KiteWork*>(work - offsetof(::gamecore::KiteWork, bytes7E0));
    auto layoutPos = [](std::int32_t obj) {
        return ps2ptr<uint8_t>(static_cast<std::uint32_t>(
            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->posPtr.addr));
    };
    // The shared tail of states 2, 3 and 5: the self position into +0x80, lifted to at least
    // entity +0x54 + work +0x64.
    auto setSelfFloor = [&]() {
        const uint8_t* const pos = layoutPos(::kernel::isysGetThisSubThread());
        const float extra = blk->randomDir[1];
        blk->goalRearmTime = 0.0f;
        std::memcpy(blk->modeGoalFromPos, pos, 16);
        const float top = entityObj->playerAIParam.pos[1] + extra;
        if (blk->modeGoalFromPos[1] < top)
            blk->modeGoalFromPos[1] = top;
    };
    // States 2 and 5: the goal +0x50 = other's position + dir * scale (y = lift) + facing * ramp,
    // kept no steeper than 45 degrees below self; +0x64 becomes its height over the other.
    auto placeGoal = [&](float scale, float lift) {
        const std::int32_t other = entityObj->playerObj;
        const uint8_t* const selfPos = layoutPos(::kernel::isysGetThisSubThread());
        const uint8_t* const otherPos = layoutPos(other);
        float* const goal = blk->approachGoalPos;
        vec4f goalOffset = vmulbc_x(load(blk->randomDir), qmtc2(scale));
        goalOffset.y = lift;
        vec4f goalPos = vadd_xyz(load(otherPos), goalOffset);
        const float k = ::gamecore::AI_GetInterRatioOutCut(blk->smoothedPlayerSpeed, 3.0f, 15.0f, 0.0f, 10.0f);
        vec4f leadStep = load(entityObj->playerVelocity);
        leadStep.y = 0.0f;
        leadStep = vmulbc_x(vmove_xyz(leadStep, vmulq(leadStep, vrsqrt(VF00.w, dot3(leadStep, leadStep)))), qmtc2(k));
        goalPos = vadd_xyz(goalPos, leadStep);
        store(goal, goalPos);
        const vec4f d = vsub(load(goal), load(selfPos));
        const vec4f dh = vmul(d, d);
        const float h = vsqrt(vaddbc_z(dh, dh).x);
        const float selfY = *reinterpret_cast<const float*>(selfPos + 4);
        if (h < selfY - goal[1])
            goal[1] = selfY - h;
        blk->randomDir[1] = goal[1] - *reinterpret_cast<const float*>(otherPos + 4);
    };

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::int32_t state = blk->subState;
    if (blk->prevSubState == state)
        return;
    if (static_cast<std::uint32_t>(state - 1) >= 6u)
        return;
    blk->approachTime = 0.0f;

    switch (state) {
    case ::gamecore::kKiteNearCircle: {
        const float r = ::kernel::iosGetRandom();
        const ::gamecore::KiteEditWorkInitData* p = entityObj->editWorkInitData.get();
        blk->circleTime = p->circleTimeBase + p->circleTimeRand * r;
        return;
    }
    case ::gamecore::kKiteNearOnFoot: {
        float* const dir = blk->randomDir;
        const float r0 = ::kernel::iosGetRandom();
        dir[1] = 0.0f;
        dir[0] = (r0 + r0) - 1.0f;
        const float r1 = ::kernel::iosGetRandom();
        dir[3] = 0.0f;
        dir[2] = r1;
        {
            const vec4f v = load(dir);
            store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
        }
        placeGoal(2.0f, 0.0f);
        setSelfFloor();
        blk->goalPathClear = 1;
        std::memcpy(blk->modeGoalPos, blk->approachGoalPos, 16);
        blk->goalProbeDone = 0;
        store(blk->probeHitPosA, VF00);
        store(blk->probeHitPosB, VF00);
        return;
    }
    case ::gamecore::kKiteNearLeave:
        setSelfFloor();
        std::memcpy(blk->modeGoalPos, blk->modeGoalNextPos, 16);
        std::memcpy(blk->modeGoalNextPos, entityObj->curPathPoint.pos, 16);
        return;
    case ::gamecore::kKiteNearOnHorse: {
        const vec4f d = vsub(load(blk->approachGoalPos), load(layoutPos(self)));
        const vec4f dh = vmul(d, d);
        const float h = vsqrt(vaddbc_z(dh, dh).x);
        const float lift = ::gamecore::AI_GetInterRatioOutCut(h, 10.0f, 30.0f, 0.0f, 3.0f) + 2.0f;
        placeGoal(5.0f, lift);
        setSelfFloor();
        blk->playerTurnRate = 0.0f;
        std::memcpy(blk->modeGoalPos, blk->approachGoalPos, 16);
        return;
    }
    case ::gamecore::kKiteNearLeaveHorse: {
        std::memcpy(blk->modeGoalFromPos, blk->modeGoalPos, 16);
        // sp+0x00..0x2F, the binary's local area: computeRandomGridOffset also writes out+0x10/+0x14.
        alignas(16) float pathPoint[12];
        std::memcpy(pathPoint, layoutPos(::kernel::isysGetThisSubThread()), 16);
        ::gamecore::KiteSpecial_SetNewPathPoint(
            pathPoint, reinterpret_cast<uint8_t*>(&entityObj->kitePathWork.specialLayout.pos[0]),
            &entityObj->kitePathWork, blk->modeGoalFromPos);
        std::memcpy(blk->modeGoalPos, pathPoint, 16);
        return;
    }
    default:
        return;
    }
}

#include "../player/player_common.h"
// === end transitional wrapper ===
