#pragma once
#include "../nico/nico_common_decls.h"
#include "time_float_speed.h"

namespace gamecore {

// Exact port of Update_TimeFVECTORInter (RETAIL GAMECORE 0x4015E4B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40157A88 -- a0 is the 0x38-byte struct itself, not a pointer table
// UPGRADED: mods -- Update_TimeFVECTORInter is hookable
inline void Update_TimeFVECTORInter(TimeFVECTORInter& w) {
    AOM_MOD_HOOK(Update_TimeFVECTORInter, w);
    if (!(0.0f < w.remainingTime))
        return;
    const float dt = gcGlobal()->gameDelta;
    const float total = w.totalTime;
    const float remaining = w.remainingTime - dt;
    w.remainingTime = remaining;
    const float ratio = ::vu0::ps2_div(total - remaining, total);
    const ::vu0::vec4f r = {ratio, 0.0f, 0.0f, 0.0f};
    const ::vu0::vec4f end = ::vu0::load(w.endVec);
    const ::vu0::vec4f inv = ::vu0::vsubbc_x(::vu0::VF00, r);
    const ::vu0::vec4f acc = ::vu0::vmulabc_x(end, r);
    ::vu0::vec4f cur = ::vu0::vmaddbc_xyz_w(acc, ::vu0::load(w.startVec), inv);
    cur.w = end.w;  // vmaddbc.xyz.w vf5,vf6,vf8 leaves vf5.w = endVec.w
    ::vu0::store(w.currentVec, cur);
    if (w.remainingTime <= 0.0f) {
        for (int i = 0; i < 4; ++i)
            w.currentVec[i] = w.endVec[i];
    }
}

// Exact port of Init_TimeFloatInter (PREVIEW GAMECORE 0x401579D8).
// UPGRADED: mods -- Init_TimeFloatInter is hookable
// UNRECOVERABLE: the source-level POSITION of the work pointer among the arguments.  a0 is a GPR
// and f12..f15 are FP registers, and PS2 EABI fills those two files from INDEPENDENT pools, so
// f(void*, float, float, float, float) and f(float, float, float, float, void*) compile to these
// same six instructions.  It has no call sites (it is
// reached through the NICO VM), so no call site constrains it either.
// CHOICE: the work pointer FIRST.  Tie-breakers -- Update_TimeFloatInter below takes a0 alone, so
// the pointer is unambiguously parameter 1 there; the host struct's own init(endVal, startVal,
// duration, remaining) also has the work first, as `this`; and every other work-taking function in
// this port takes it first.  The (p1, p2, p3, p4, struct) ordering in time_float_speed.h:100 is raw
// decompiler parameter numbering with no reasoning attached, not evidence.
inline void Init_TimeFloatInter(void* work, float endVal, float startVal, float duration, float remaining) {
    AOM_MOD_HOOK(Init_TimeFloatInter, work, endVal, startVal, duration, remaining);
    float* const w = reinterpret_cast<float*>(work);
    w[4] = remaining;
    w[0] = duration;
    w[2] = endVal;
    w[3] = startVal;
    w[1] = startVal;  // startVal is stored twice
}

// Exact port of Update_TimeFloatInter (PREVIEW GAMECORE 0x401579F0).
// UPGRADED: mods -- Update_TimeFloatInter is hookable
inline void Update_TimeFloatInter(void* work) {
    AOM_MOD_HOOK(Update_TimeFloatInter, work);
    float* const w = reinterpret_cast<float*>(work);
    if (!(0.0f < w[4]))
        return;  // 401579f8 c.olt.s / 401579fc bc1f
    // gcGlobalVar (0x40209000) + 0x180 -- the frame delta time.
    const float dt = gcGlobal()->gameDelta;
    const float total = w[0];
    const float newRemaining = w[4] - dt;  // 40157a14 sub.s
    const float endValue = w[2];
    const float startValue = w[1];
    const float elapsed = total - newRemaining;             // 40157a20 sub.s
    w[4] = newRemaining;                                    // 40157a24 swc1 -- unclamped
    const bool expired = (newRemaining <= 0.0f);            // 40157a28 c.ole.s -- flag taken HERE
    const float ratio = ::vu0::ps2_div(elapsed, total);     // 40157a34 div.s
    w[3] = endValue * ratio + startValue * (1.0f - ratio);  // 40157a3c/40/44, stored at 40157a4c
    if (expired) {
        w[3] = endValue;  // 40157a50 swc1 f5,12(a0)
    }
}

}  // namespace gamecore
