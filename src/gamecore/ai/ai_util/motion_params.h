#pragma once
#include "ai_util_vector_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "animal_work_struct.h"

namespace gamecore {

int32_t AI_UpdateVelocity(float target, float rate, float* current);
void ::gamecore::AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel,
                                      float* timer, float* elapsed);
void AI_GetMotionBasicVelocity(float* out, const float* velocity, float inputParam);
// ---------------------------------------------------------------------------------------

// Exact port of aiComputeMotionParams (RETAIL GAMECORE 0x401AA1F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40199C50 -- character class offsets
// UPGRADED: mods -- aiComputeMotionParams is hookable
//   AI motion parameter computation â€” calculates velocity, position, and timing parameters.
//   Uses AI_GetRandomVelocity, AI_UpdateVelocity, AI_GetMotionBasicVelocity.
//   aiWork: AI work struct, motionParams: motion params
inline void aiComputeMotionParams(::gamecore::KiteMinoWork* aiWork,
                                  const ::gamecore::SmallAnimalAIParam* motionParams) {
    AOM_MOD_HOOK(aiComputeMotionParams, aiWork, motionParams);
    const int32_t currentObj = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* objWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj))));

    ::gamecore::KiteMinoEditWorkInitData* sourceData =
        aiWork->editWorkInitData.get();  // 40199c88/40199c94 lw v0,52(s2)

    if (aiWork->isLeader == 0) {
        // Active mode: compute random velocity
        ::gamecore::AI_GetRandomVelocity(sourceData->speedRatioMin, sourceData->speedRatioMax,
                                         1.0f,  // scale = 0x3f800000
                                         sourceData->speedRerollTime,
                                         (float*)(reinterpret_cast<uint8_t*>(&aiWork->targetSpeedRatio)),
                                         (float*)(reinterpret_cast<uint8_t*>(&aiWork->speedRerollTimer)),
                                         (float*)(reinterpret_cast<uint8_t*>(&aiWork->speedRerollElapsed)));

        // 40199cd4 f12=*(aiWork+0x2c8) / 40199ce0 f13=*(src+0x4c) / 40199cd8 a0=aiWork+0x2c4
        ::gamecore::AI_UpdateVelocity(aiWork->targetSpeedRatio, sourceData->speedRatioRate,
                                      (float*)(reinterpret_cast<uint8_t*>(&aiWork->motionSpeedRatio)));
    } else {
        // Inactive mode: zero out motion
        reinterpret_cast<int32_t&>(aiWork->speedRerollElapsed) = 0;
        reinterpret_cast<int32_t&>(aiWork->speedRerollTimer) = 0;
        aiWork->motionSpeedRatio = sourceData->leaderSpeedRatio;
    }

    // Interpolate position parameter
    // 40199d08..2c: the product is taken before the division.
    aiWork->targetForwardRatio = ::vu0::ps2_div((aiWork->targetSpeedRatio - sourceData->speedRatioMin) *
                                                    (sourceData->forwardRatioMax - sourceData->forwardRatioMin),
                                                sourceData->speedRatioMax - sourceData->speedRatioMin) +
                                 sourceData->forwardRatioMin;

    float basicVel[4];
    ::gamecore::AI_GetMotionBasicVelocity(basicVel, objWork->motionBasicVelocity, aiWork->motionSpeedRatio);
    reinterpret_cast<int64_t&>(aiWork->basicVelocity[0]) = *(int64_t*)basicVel;
    reinterpret_cast<int64_t&>(aiWork->basicVelocity[2]) = *(int64_t*)(basicVel + 2);

    // Compute scaled velocity
    aiWork->targetForwardSpeed = sourceData->baseForwardSpeed * aiWork->targetForwardRatio;

    // Update velocities
    // 40199d60 f12=*(src+0x54) / 40199d58 f13=*(src+0x50) / 40199d40 a0=s0=aiWork+0x2e0
    ::gamecore::AI_UpdateVelocity(sourceData->forwardAccelTarget, sourceData->forwardAccelRate,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->forwardAccel)));

    // 40199d68 f12=*(aiWork+0x340) / 40199d70 f13=*(aiWork+0x2e0) / 40199d64 a0=aiWork+0x2f8
    ::gamecore::AI_UpdateVelocity(aiWork->targetForwardSpeed, aiWork->forwardAccel,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[2])));

    float scale = sourceData->baseForwardSpeed;
    reinterpret_cast<int32_t&>(aiWork->localVelocity[0]) = 0;
    aiWork->forwardSpeedRatio = ::vu0::ps2_div(aiWork->localVelocity[2], scale);

    // Compute direction factor based on position
    float dirFactor = 1.0f - (motionParams->dirXZDot + 1.0f) * 0.5f;
    if (aiWork->localVelocity[0] < motionParams->quat[0]) {
        dirFactor = -dirFactor;
    }
    aiWork->targetTurn = dirFactor;

    // Update blend parameters
    // 40199dd0 f13=f12=0.5 / 40199dd8 a0=s0=aiWork+0x2dc
    ::gamecore::AI_UpdateVelocity(0.5f, 0.5f,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->verticalAccel)));  // 0x3f000000
    // 40199de0 f12=1.5 / 40199dec f13=*(aiWork+0x2dc) / 40199ddc a0=aiWork+0x2f4
    ::gamecore::AI_UpdateVelocity(1.5f, aiWork->verticalAccel,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[1])));  // 0x3fc00000

    float yDiff = motionParams->dY - sourceData->targetHeightOfs;
    if (yDiff < -sourceData->targetHeightRange) {
        // 40199e20..40199e40: below the negated threshold -> zero velocity
        reinterpret_cast<int32_t&>(aiWork->targetPitch) = 0;  // sw zero,796(s2)
        aiWork->pitchRerollTimer = 3.0f;                      // swc1 f0,628(s2), f0 = 0x40400000
        // 40199e2c f12=*(aiWork+0x31c) (just zeroed) / f13=0.1 / 40199e1c a0=aiWork+0x318
        ::gamecore::AI_UpdateVelocity(aiWork->targetPitch, 0x1.999998p-4f,
                                      (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitch)));  // 0x3dcccccc
    } else {
        // 40199e50..40199eb4: at or above the negated threshold -> random downward velocity
        float* outVel = (float*)(reinterpret_cast<uint8_t*>(&aiWork->targetPitch));
        ::gamecore::AI_GetRandomVelocity(
            -1.0f,                                                             // 40199e54 f12 = 0xbf800000
            1.0f,                                                              // 40199e5c f13 = 0x3f800000
            0x1.999998p-3f,                                                    // 40199e68 f14 = 0x3e4ccccc
            3.0f,                                                              // 40199e78 f15 = 0x40400000
            outVel,                                                            // 40199e64 a0 = s0 = aiWork+0x31c
            (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitchRerollTimer)),   // 40199e74 a1
            (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitchRerollElapsed))  // 40199e84 a2
        );

        // 40199e8c/e90 c.olt.s f0,f12 with f0 = 0 => clamp to non-positive
        if (*outVel > 0.0f) {
            *outVel = 0.0f;
        }

        // 40199ea4 f13=0.1 / 40199eb4 a0=aiWork+0x318 / f12 = the clamped *outVel
        ::gamecore::AI_UpdateVelocity(*outVel, 0x1.999998p-4f,
                                      (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitch)));  // 0x3dcccccc
    }
}

// Exact port of aiSimplifiedMotionCompute (RETAIL GAMECORE 0x401AA480)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40199ED8 -- character class offsets
// UPGRADED: mods -- aiSimplifiedMotionCompute is hookable
//   Simplified AI motion computation (similar to aiComputeMotionParams but no random velocity).
//   Always sets velocity to 1.0, computes interpolated position param.
inline void aiSimplifiedMotionCompute(::gamecore::KiteMinoWork* aiWork,
                                      const ::gamecore::SmallAnimalAIParam* motionParams) {
    AOM_MOD_HOOK(aiSimplifiedMotionCompute, aiWork, motionParams);
    // 40199f14 jal 0x0001c5d8  R_MIPS_26 sym 'isysGetThisSubThread' => KERNEL 0x4001C5D8,
    //                          zero arguments (delay slot 40199f18 `swc1 f20,80(sp)` is the
    //                          callee-saved-register spill, not argument setup).
    const int32_t currentObj = ::kernel::isysGetThisSubThread();
    // 40199f1c jal 0x000419e0  R_MIPS_26 sym 'GetCharacterClass', sym.sect=0 => MANAGER
    //                          import, true address 0x402419E0; delay slot 40199f20
    //                          `daddu a0,v0,zero` forwards the sub-thread handle.
    ::manager::CharacterClass* objWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj))));
    ::gamecore::KiteMinoEditWorkInitData* sourceData = aiWork->editWorkInitData.get();  // 40199f30 lw v0,52(s2)

    // Fixed velocity = 1.0
    aiWork->targetSpeedRatio = 1.0f;  // 40199f34 swc1 f12,712(s2), f12 = 0x3f800000
    // 40199f28 f12=1.0 / 40199f40 f13=*(src+0x4c) / 40199f38 a0=s0=aiWork+0x2c4
    ::gamecore::AI_UpdateVelocity(1.0f, sourceData->speedRatioRate,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->motionSpeedRatio)));

    // Get motion basic velocity
    //   40199f50 a0 = sp ; 40199f44 a1 = s1+0x9d0 = objWork+0x9d0 (the vec4 source) ;
    //   40199f48 f12 = *(s0) = *(aiWork+0x2c4).  Arguments 2 and 3 were SWAPPED here.
    float basicVel[4];
    ::gamecore::AI_GetMotionBasicVelocity(basicVel, objWork->motionBasicVelocity, aiWork->motionSpeedRatio);

    // Compute position parameter
    float posParam;
    if (aiWork->isLeader == 0) {
        // Active mode: use constant from sourceData+0x30
        posParam = sourceData->simplifiedForwardRatio;
    } else {
        // Inactive mode: interpolate between sourceData range
        // 40199f74..98: the product is taken before the division.
        posParam = ::vu0::ps2_div((sourceData->leaderSpeedRatio - sourceData->speedRatioMin) *
                                      (sourceData->forwardRatioMax - sourceData->forwardRatioMin),
                                  sourceData->speedRatioMax - sourceData->speedRatioMin) +
                   sourceData->forwardRatioMin;
    }
    aiWork->targetForwardRatio = posParam;

    // Zero timers
    reinterpret_cast<int32_t&>(aiWork->speedRerollTimer) = 0;
    reinterpret_cast<int32_t&>(aiWork->speedRerollElapsed) = 0;

    // Store basic velocity
    reinterpret_cast<int64_t&>(aiWork->basicVelocity[0]) = *(int64_t*)basicVel;
    reinterpret_cast<int64_t&>(aiWork->basicVelocity[2]) = *(int64_t*)(basicVel + 2);

    // Compute scaled velocity
    aiWork->targetForwardSpeed = sourceData->baseForwardSpeed * posParam;

    // Update velocities
    // 40199fdc f12=*(src+0x5c) / 40199fd4 f13=*(src+0x58) / 40199f5c a0=s3=aiWork+0x2e0
    ::gamecore::AI_UpdateVelocity(sourceData->simplifiedForwardAccelTarget, sourceData->simplifiedForwardAccelRate,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->forwardAccel)));
    // 40199fec f12=*(aiWork+0x340) / 40199fe4 f13=*(aiWork+0x2e0) / 40199fe0 a0=s4=aiWork+0x2f8
    ::gamecore::AI_UpdateVelocity(aiWork->targetForwardSpeed, aiWork->forwardAccel,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[2])));

    float scale = sourceData->baseForwardSpeed;
    reinterpret_cast<int32_t&>(aiWork->targetPitch) = 0;
    reinterpret_cast<int32_t&>(aiWork->pitchRerollTimer) = 0;
    aiWork->forwardSpeedRatio = ::vu0::ps2_div(aiWork->localVelocity[2], scale);

    // Update blend parameters
    // 4019a000 f12=f20=0.5 / 4019a008 f13=f20=0.5 / 40199ff8 a0=s5=aiWork+0x2dc
    ::gamecore::AI_UpdateVelocity(0.5f, 0.5f,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->verticalAccel)));  // 0x3f000000
    // 4019a030 f12=-0.1 / 4019a038 f13=*(aiWork+0x2dc) / 4019a024 a0=aiWork+0x2f4
    ::gamecore::AI_UpdateVelocity(-0x1.999998p-4f, aiWork->verticalAccel,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[1])));  // 0xbdcccccc

    reinterpret_cast<int32_t&>(aiWork->localVelocity[0]) = 0;

    // Compute direction factor with 0.8 scale
    float dirFactor = 1.0f - (motionParams->dirXZDot + 1.0f) * 0.5f;
    if (aiWork->localVelocity[0] < motionParams->quat[0]) {
        dirFactor = -dirFactor;
    }
    aiWork->targetTurn = dirFactor * 0.79999995f;  // 0.8

    // 4019a05c f12=*(aiWork+0x2f0) / 4019a068 f13=0.1 / 4019a03c a0=aiWork+0x318
    ::gamecore::AI_UpdateVelocity(aiWork->localVelocity[0], 0x1.999998p-4f,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitch)));  // 0x3dcccccc
}

// Exact port of aiMinoKiteMotionCompute (RETAIL GAMECORE 0x401AA670)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019A0C8 -- character class offsets
// UPGRADED: mods -- aiMinoKiteMotionCompute is hookable
inline void aiMinoKiteMotionCompute(::gamecore::KiteMinoWork* aiWork,
                                    const ::gamecore::SmallAnimalAIParam* motionParams) {
    AOM_MOD_HOOK(aiMinoKiteMotionCompute, aiWork, motionParams);
    using ::vu0::detail_vu0::bitsToFloat;
    const int32_t currentObj = ::kernel::isysGetThisSubThread();
    ::manager::CharacterClass* objWork = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj))));
    const ::gamecore::KiteMinoEditWorkInitData* src = aiWork->editWorkInitData.get();

    aiWork->targetSpeedRatio = 1.0f;
    ::gamecore::AI_UpdateVelocity(1.0f, src->speedRatioRate,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->motionSpeedRatio)));
    alignas(16) float basicVel[4];  // sp+0x00
    ::gamecore::AI_GetMotionBasicVelocity(basicVel, objWork->motionBasicVelocity, aiWork->motionSpeedRatio);

    float posParam;
    src = aiWork->editWorkInitData.get();
    if (aiWork->isLeader != 0) {
        // 4019a160..84: ((a - lo) * (hiOut - loOut)) / (hi - lo) + loOut
        const float lo = src->speedRatioMin;
        const float loOut = src->forwardRatioMin;
        posParam =
            ::vu0::ps2_div((src->leaderSpeedRatio - lo) * (src->forwardRatioMax - loOut), src->speedRatioMax - lo) +
            loOut;
    } else {
        posParam = src->minoKiteForwardRatio;
    }
    aiWork->targetForwardRatio = posParam;
    reinterpret_cast<int32_t&>(aiWork->speedRerollTimer) = 0;
    reinterpret_cast<int32_t&>(aiWork->speedRerollElapsed) = 0;
    std::memcpy(aiWork->basicVelocity, basicVel, 16);
    aiWork->targetForwardSpeed = src->baseForwardSpeed * aiWork->targetForwardRatio;

    ::gamecore::AI_UpdateVelocity(src->minoKiteForwardAccelTarget, src->minoKiteForwardAccelRate,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->forwardAccel)));
    ::gamecore::AI_UpdateVelocity(aiWork->targetForwardSpeed, 0.5f,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[2])));

    src = aiWork->editWorkInitData.get();
    aiWork->targetPitch = 0.0f;
    aiWork->pitchRerollTimer = 0.0f;
    aiWork->forwardSpeedRatio = ::vu0::ps2_div(aiWork->localVelocity[2], src->baseForwardSpeed);
    ::gamecore::AI_UpdateVelocity(0.5f, 0.5f, (float*)(reinterpret_cast<uint8_t*>(&aiWork->verticalAccel)));
    ::gamecore::AI_UpdateVelocity(0.0f, aiWork->verticalAccel,
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->localVelocity[1])));

    aiWork->localVelocity[0] = 0.0f;
    float bank = 1.0f - (motionParams->dirXZDot + 1.0f) * 0.5f;
    if (0.0f < motionParams->quat[0]) {
        bank = -bank;
    }
    aiWork->targetTurn = bank * bitsToFloat(0x3F4CCCCCu);
    ::gamecore::AI_UpdateVelocity(bitsToFloat(0xBE999999u), bitsToFloat(0x3DCCCCCCu),
                                  (float*)(reinterpret_cast<uint8_t*>(&aiWork->pitch)));
}

// Exact port of aiModeChangeSeedRandomTimer (PREVIEW GAMECORE 0x401997B8)
// Name invented: not in the binary
// UPGRADED: mods -- aiModeChangeSeedRandomTimer is hookable
inline void aiModeChangeSeedRandomTimer(::gamecore::KiteMinoWork* work) {
    AOM_MOD_HOOK(aiModeChangeSeedRandomTimer, work);
    // 0x401997c4 -- the return value is never read; the call itself is the observable effect.
    ::kernel::isysGetThisSubThread();

    const std::int32_t liveMode = work->prevState;                           // 401997cc
    const std::uint32_t wantMode = static_cast<std::uint32_t>(work->state);  // 401997d0
    if (liveMode == static_cast<std::int32_t>(wantMode)) {                   // 401997d4
        return;
    }

    reinterpret_cast<std::int32_t&>(work->stateTime) = 0;           // 401997dc
    work->unused_278 = 0;                                           // 401997e0
    reinterpret_cast<std::int32_t&>(work->speedRerollTimer) = 0;    // 401997e4
    reinterpret_cast<std::int32_t&>(work->unused_modeElapsed) = 0;  // 401997e8
    reinterpret_cast<std::int32_t&>(work->speedRerollElapsed) = 0;  // 401997ec
    reinterpret_cast<std::int32_t&>(work->verticalAccel) = 0;       // 401997f0
    reinterpret_cast<std::int32_t&>(work->forwardAccel) = 0;        // 401997f8

    // 0x401997d8/0x401997f4: the guard is `sltiu`, i.e. UNSIGNED.
    if (wantMode >= 7u) {
        reinterpret_cast<std::int32_t&>(work->stateDuration) = 0;  // 401998e8
        return;
    }

    switch (wantMode) {
    case kMinoKiteStateWait:                                         // 40199818
        work->stateDuration = ::kernel::iosGetRandom() * 0x1.4p+2f;  // 0x40A00000 = 5.0
        return;

    case kMinoKiteStateFly:                                          // 40199830
        reinterpret_cast<std::int32_t&>(work->targetPitch) = 0;      // 40199840
        work->stateDuration = ::kernel::iosGetRandom() * 0x1.4p+3f;  // 0x41200000 = 10.0
        return;

    case kMinoKiteStateSurf: {  // 40199850
        const float r = ::kernel::iosGetRandom();
        work->stateDuration = r + r;  // 40199858
        return;
    }

    case kMinoKiteStateRise: {  // 40199868
        const float r = ::kernel::iosGetRandom();
        work->stateDuration = (r + r) + 0x1p+1f;  // 0x40000000 = 2.0
        return;
    }

    case kMinoKiteStateBossDeathArrived: {  // 40199888
        const float r = ::kernel::iosGetRandom();
        if (r < 0x1.333332p-2f) {         // 0x3E999999 (NOT 0.3f)
            work->deathPointSel = 0;      // 401998b0
        } else if (r < 0x1.333332p-1f) {  // 0x3F199999 (NOT 0.6f)
            work->deathPointSel = 1;      // 401998e4
        } else {
            work->deathPointSel = 2;  // 401998d8
        }
        return;
    }

    case kMinoKiteStateTakeoff:    // -> 401998ec
    case kMinoKiteStateBossDeath:  // -> 401998ec
    default:
        return;
    }
}

}  // namespace gamecore
