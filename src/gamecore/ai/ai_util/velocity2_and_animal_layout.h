#pragma once
#include "ai_util_vector_decls.h"
#include "animal_work_struct.h"

namespace gamecore {

// Exact port of AI_UpdateVelocity2 (RETAIL GAMECORE 0x40198A98)
// UPGRADED: mods -- AI_UpdateVelocity2 is hookable
inline float AI_UpdateVelocity2(float pos, float goal, float vel, float time) {
    AOM_MOD_HOOK(AI_UpdateVelocity2, pos, goal, vel, time);
    const float delta = gcGlobal()->animeDelta;
    constexpr float kMinTime = 0x1.11570ap-5f;  // 0x3D08AB85
    if (time < delta)
        time = delta;
    const float t = time < kMinTime ? kMinTime : time;
    const float accel = ::vu0::ps2_div(((pos - goal) - (pos - ::vu0::ps2_div(vel, t)) * 3.0f) * 2.0f, t);
    const float jerk = ::vu0::ps2_div(((goal - pos) - accel * t) * 2.0f, t * t);
    return (pos + jerk * 0.5f * delta * delta) + accel * delta;
}

// Exact port of AI_InitAnimalLayout (RETAIL GAMECORE 0x40198618)
// UPGRADED: mods -- AI_InitAnimalLayout is hookable
inline void AI_InitAnimalLayout(float* work) {
    AOM_MOD_HOOK(AI_InitAnimalLayout, work);
    *reinterpret_cast<int32_t*>(&work[5]) = 0;
    std::memcpy(reinterpret_cast<::gamecore::AnimalLayout*>(work)->pos, ::ZeroVector, 16);
    *reinterpret_cast<int32_t*>(&work[4]) = 0;
}

// Exact port of AI_GetLengthSquarePerpendicular (RETAIL GAMECORE 0x401998E0)
// UPGRADED: mods -- AI_GetLengthSquarePerpendicular is hookable
inline float AI_GetLengthSquarePerpendicular(const float* lineStart, const float* lineEnd, const float* point) {
    AOM_MOD_HOOK(AI_GetLengthSquarePerpendicular, lineStart, lineEnd, point);
    // Compute vec1 = point - lineStart
    float vec1[4];
    vec1[0] = point[0] - lineStart[0];
    vec1[1] = point[1] - lineStart[1];
    vec1[2] = point[2] - lineStart[2];
    vec1[3] = 0.0f;

    // Compute vec2 = lineEnd - lineStart
    float vec2[4];
    vec2[0] = lineEnd[0] - lineStart[0];
    vec2[1] = lineEnd[1] - lineStart[1];
    vec2[2] = lineEnd[2] - lineStart[2];
    vec2[3] = 0.0f;

    // Dot product of vec1 and vec2
    float dotProduct = vec1[0] * vec2[0] + vec1[1] * vec2[1] + vec1[2] * vec2[2];

    // Length squared of vec1
    float vec1LengthSq = vec1[0] * vec1[0] + vec1[1] * vec1[1] + vec1[2] * vec1[2];

    // Length squared of vec2
    float vec2LengthSq = vec2[0] * vec2[0] + vec2[1] * vec2[1] + vec2[2] * vec2[2];

    // Perpendicular component: |vec1|^2 - (dot^2 / |vec2|^2)
    float projection = ::vu0::ps2_div((dotProduct * dotProduct), vec2LengthSq);
    return vec1LengthSq - projection;
}
}  // namespace gamecore
