#pragma once

#include "ai_util_vector_decls.h"
#include "animal_work_struct.h"

// Exact port of AI_SetAnimalLayout (PREVIEW GAMECORE 0x4018AB18)
// UPGRADED: mods -- AI_SetAnimalLayout is hookable
inline void AI_SetAnimalLayout(float radius, float halfHeight, float* layout, const float* pos) {
    AOM_MOD_HOOK(AI_SetAnimalLayout, radius, halfHeight, layout, pos);
    layout[0] = pos[0];
    layout[1] = pos[1];
    layout[2] = pos[2];
    layout[3] = pos[3];
    layout[4] = radius;
    layout[5] = halfHeight;
}

// Exact port of AI_CheckInAnimalLayout (PREVIEW GAMECORE 0x4018AB30):
// UPGRADED: mods -- AI_CheckInAnimalLayout is hookable
inline int AI_CheckInAnimalLayout(const float* layout, const float* pos) {
    AOM_MOD_HOOK(AI_CheckInAnimalLayout, layout, pos);
    // a0 is the layout (lwc1 16(a0) radius, 20(a0) half height), a1 the position.
    using namespace vu0;
    const vec4f p = load(pos);
    vec4f d = vmove_xyz(p, vsub(p, load(layout)));
    const float halfHeight = layout[5];
    if (d.y < 0.0f ? halfHeight < -d.y : halfHeight < d.y)
        return 0;
    d.y = 0.0f;
    return (layout[4] < vsqrt(dot3(d, d))) ? 0 : 1;
}

// Exact port of AI_SetAnimalWorkParam (PREVIEW GAMECORE 0x4018ABE0) -- the whole function
// UPGRADED: mods -- AI_SetAnimalWorkParam is hookable
inline void AI_SetAnimalWorkParam(std::uintptr_t work, std::uintptr_t gexCommonWork) {
    AOM_MOD_HOOK(AI_SetAnimalWorkParam, work, gexCommonWork);
    reinterpret_cast<::gamecore::AnimalWork*>(work)->param = static_cast<std::int32_t>(gexCommonWork);
}

// Exact port of AI_InitGexCommonWork (RETAIL GAMECORE 0x40198708)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018ABE8 -- the work grows to four words (+0xC cleared too)
// UPGRADED: mods -- AI_InitGexCommonWork is hookable
inline void AI_InitGexCommonWork(int32_t* work) {
    AOM_MOD_HOOK(AI_InitGexCommonWork, work);
    work[3] = 0;
    work[2] = 0;
    work[0] = 0;
    work[1] = 0;
}

// Exact port of AI_InitSurpriseArrow (PREVIEW GAMECORE 0x4018ABF8).
// UPGRADED: mods -- AI_InitSurpriseArrow is hookable
inline void AI_InitSurpriseArrow(int32_t* work) {
    AOM_MOD_HOOK(AI_InitSurpriseArrow, work);
    work[0] = 0;
    work[1] = 0;
}

// Exact port of AI_SetSurprisedArea (PREVIEW GAMECORE 0x4018AC08)
// UPGRADED: mods -- AI_SetSurprisedArea is hookable
// UNRECOVERABLE: the C parameter ORDER. PS2 EABI draws GPR and FP argument registers from
// independent pools, so `f(float, int*)` and `f(int*, float)` both compile to this exact word
// pair and the binary cannot distinguish them. CHOICE (a choice, not a derivation): keep
// (value, work). Tie-breaker -- it is what the sole in-tree spelling already uses, and on the
// x64 host the pools are NOT independent, so every call site must agree with whichever order
// stands.
inline void AI_SetSurprisedArea(float value, int32_t* work) {
    AOM_MOD_HOOK(AI_SetSurprisedArea, value, work);
    reinterpret_cast<float*>(work)[1] = value;
}
