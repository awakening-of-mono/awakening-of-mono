#pragma once

// Exact port of GAMEUTIL_inc_or_dec_for_near_to_aim_pitch (RETAIL MANAGER 0x40202760)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40202660 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_inc_or_dec_for_near_to_aim_pitch is hookable
inline int32_t GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(float currentPitch, float speed, float targetPitch,
                                                         float boundPos, float boundNeg, float* outPitch,
                                                         int32_t allowCross) {
    AOM_MOD_HOOK(GAMEUTIL_inc_or_dec_for_near_to_aim_pitch, currentPitch, speed, targetPitch, boundPos, boundNeg,
                 outPitch, allowCross);
    constexpr float kEps = 0.0001f;                // 0x38d1b717
    constexpr float kPitchLimit = 0x1.7bc89cp+0f;  // 0x3FBDE44E

    int32_t result = 0;
    float selected = currentPitch;

    if (currentPitch != targetPitch) {
        bool speedNearZero = (speed < 0.0f) ? (-speed <= kEps) : (speed <= kEps);
        float actualSpeed = speedNearZero ? 1.0f : speed;
        float negStep = -actualSpeed;

        // Clamp the pitch limits to +/-85 degrees. Faithful quirk (0x40052738):
        // only one side is clamped depending on whether the upper limit exceeds
        // +85 deg — when it does, the lower limit is left unclamped.
        float posBound = boundPos;
        float negBound = boundNeg;
        if (kPitchLimit < boundPos) {
            posBound = kPitchLimit;
        } else if (boundNeg < -kPitchLimit) {
            negBound = -kPitchLimit;
        }

        // Positive-step candidate: bound-clamped step with +actualSpeed (0x4005272c).
        float posCand = currentPitch;
        {
            float step = actualSpeed;
            if (posBound < currentPitch) {
                if (step < 0.0f) {
                    posCand = currentPitch + step;
                    if (posCand < posBound && allowCross != 0)
                        posCand = posBound;
                }
            } else {
                if (currentPitch >= negBound) {
                    posCand = currentPitch + step;
                    if (posBound < posCand)
                        posCand = posBound;
                    else if (posCand < negBound)
                        posCand = negBound;
                } else {
                    if (step > 0.0f) {
                        posCand = currentPitch + step;
                        if (negBound < posCand && allowCross != 0)
                            posCand = negBound;
                    }
                }
            }
        }

        // Negative-step candidate: bound-clamped step with -actualSpeed (0x40052850).
        float negCand = currentPitch;
        {
            float step = negStep;
            if (posBound < currentPitch) {
                if (step < 0.0f) {
                    negCand = currentPitch + step;
                    if (negCand < posBound && allowCross != 0)
                        negCand = posBound;
                }
            } else {
                if (currentPitch >= negBound) {
                    negCand = currentPitch + step;
                    if (posBound < negCand)
                        negCand = posBound;
                    else if (negCand < negBound)
                        negCand = negBound;
                } else {
                    if (step > 0.0f) {
                        negCand = currentPitch + step;
                        if (negBound < negCand && allowCross != 0)
                            negCand = negBound;
                    }
                }
            }
        }

        // Pick the candidate closer to the target (plain linear distance, no wrap).
        float posDist = targetPitch - posCand;
        if (posDist < 0.0f)
            posDist = -posDist;
        float negDist = targetPitch - negCand;
        if (negDist < 0.0f)
            negDist = -negDist;

        if (posDist < negDist) {
            result = 1;
            selected = posCand;
        } else {
            result = -1;
            selected = negCand;
        }

        // selectByNearZeroCheck: if the raw speed is near zero, do not move.
        if (speedNearZero)
            selected = currentPitch;
    }

    if (outPitch != nullptr)
        *outPitch = selected;
    return result;
}
