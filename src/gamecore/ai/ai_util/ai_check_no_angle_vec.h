#pragma once
#include "ai_util_vector_decls.h"

// Exact port of AI_CheckNoAngleVec (PREVIEW GAMECORE 0x4018A1E8):
// UPGRADED: mods -- AI_CheckNoAngleVec is hookable
inline int AI_CheckNoAngleVec(const float* vecA, const float* vecB) {
    AOM_MOD_HOOK(AI_CheckNoAngleVec, vecA, vecB);
    constexpr float EPS = 0.0001f;
    constexpr float DOT_THRESHOLD = 0.99899995f;

    // Each vector must have a component at least EPS away from zero.
    for (const float* v : {vecA, vecB}) {
        bool nonZero = false;
        for (int i = 0; i < 3 && !nonZero; i++) {
            const float f = v[i];
            nonZero = (f < 0.0f) ? (f <= -EPS) : (f >= EPS);
        }
        if (!nonZero)
            return 0;
    }

    // Normalize v1
    float len1sq = vecA[0] * vecA[0] + vecA[1] * vecA[1] + vecA[2] * vecA[2];
    float invLen1 = ::vu0::vrsqrt(1.0f, len1sq);
    float n1[3] = {vecA[0] * invLen1, vecA[1] * invLen1, vecA[2] * invLen1};

    // Normalize v2
    float len2sq = vecB[0] * vecB[0] + vecB[1] * vecB[1] + vecB[2] * vecB[2];
    float invLen2 = ::vu0::vrsqrt(1.0f, len2sq);
    float n2[3] = {vecB[0] * invLen2, vecB[1] * invLen2, vecB[2] * invLen2};

    // Dot product
    float dot = n1[0] * n2[0] + n1[1] * n2[1] + n1[2] * n2[2];

    if (dot < 0.0f) {
        // Vectors point in opposite directions â€” check negated dot
        return (dot >= -DOT_THRESHOLD) ? 1 : 0;
    } else {
        // Vectors point in same direction
        return (dot <= DOT_THRESHOLD) ? 1 : 0;
    }
}
