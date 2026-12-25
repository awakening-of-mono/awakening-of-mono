#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../animation/neck_turn_work_struct.h"

namespace manager {

// Exact port of motionBlendClearState (RETAIL MANAGER 0x4023F958)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023B918 -- the five degree fields are scaled by 0x3C8EFA35 (preview *PI then /180)
// UPGRADED: mods -- motionBlendClearState is hookable
inline float motionBlendClearState(uint8_t* a0_obj, float f12, float f13, float deltaTime) {
    AOM_MOD_HOOK(motionBlendClearState, a0_obj, f12, f13, deltaTime);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    constexpr float k = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const NeckTurnLimit* const a = reinterpret_cast<const NeckTurnLimit*>(a0_obj);
    float lo = ps2_fmul(a->lowDeg, k);  // f1 -> f4
    const float loRate = ps2_fmul(a->lowRateDeg, k);
    const float hiStart = ps2_fmul(a->highStartDeg, k);
    const float hiEnd = ps2_fmul(a->highEndDeg, k);
    const float hiSpan = ps2_fmul(a->highSpanDeg, k);
    float hi = hiStart;  // 4023f998 (delay slot, always)
    if (!(f12 < lo))     // 4023f990 c.olt.s f12,f4 ; bc1t
        lo = ps2_fadd(f12, ps2_fmul(loRate, deltaTime));
    if (f13 < hiSpan) {  // 4023f9a4 c.olt.s f13,f2 ; bc1f
        const float t = ::vu0::ps2_div(f13, hiSpan);
        hi = ps2_fadd(ps2_fmul(t, hiStart), ps2_fmul(ps2_fsub(1.0f, t), hiEnd));
    }
    if (hi < lo)  // 4023f9d4 c.olt.s f1,f4 ; bc1tl
        lo = hi;
    return lo;
}

// Exact port of motionBlendWeightUpdate (RETAIL MANAGER 0x4023F4C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023B430 -- degree fields scaled by 0x3C8EFA35 (preview *PI then /180)
// UPGRADED: mods -- motionBlendWeightUpdate is hookable
inline void motionBlendWeightUpdate(uint8_t* outResult, uint8_t* neckWork, uint8_t* targetPos, uint8_t* a3_param4,
                                    float delta) {
    AOM_MOD_HOOK(motionBlendWeightUpdate, outResult, neckWork, targetPos, a3_param4, delta);
    uint32_t sp, s0, s1, s2, s3, s4, s5, s6, s7;
    uint32_t at, v0, v1, a0, a1, a2, a3, a4, a5, a6;
    float f0, f1, f2, f3, f4, f5, f6, f7, f8;
    float f12, f13, f14, f20;
    // Low-4GB arena: stack_mem goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack_mem =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 112, 0x10);
    uint8_t* const stack_mem = reinterpret_cast<uint8_t*>(s_stack_mem);

    sp = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&stack_mem[0]));

    // 4008b434-4008b478: Save registers and setup
    s0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(targetPos));
    s4 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(outResult));
    s6 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(neckWork));
    a0 = sp;
    a2 = 16;
    a1 = 0;
    s1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(a3_param4));
    f20 = delta;
    s2 = 0;

    std::memset(::kernel::ps2mem::ps2ptr<void>(a0), static_cast<int>(a1), static_cast<size_t>(a2));

    // 4008b484-4008b494: Setup for second memset
    s3 = sp + 16;
    a1 = 0;
    a0 = s3;
    a2 = 12;
    std::memset(::kernel::ps2mem::ps2ptr<void>(a0), static_cast<int>(a1), static_cast<size_t>(a2));

    // 4008b498-4008b4c8: Load constants and copy quadword
    // lq v1,32(s6) + sq v1,0(s4)
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(s4), ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat20, 16);

    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    f5 = kDegToRad;                              // 4023f52c..34
    a0 = sp;
    f8 = 0x1.921fb4p+1f;  // 0x40490FDA
    a1 = s6 + 32;
    f7 = -0x1.921fb4p+1f;  // 0xC0490FDA
    f6 = 0.0f;             // 4023f558 mtc1 zero,f6

    // 4023f568..5f4: per axis, pick the limit the current angle s0[i] is clamped against.
    v1 = s1;
    s2 = 0;
    while (s2 < 3) {
        f4 = ::vu0::ps2_fmul(*::kernel::ps2mem::ps2ptr<float>(v1 + 36), f5);
        f3 = *::kernel::ps2mem::ps2ptr<float>(s0 + 0);
        f1 = ::vu0::ps2_fmul(*::kernel::ps2mem::ps2ptr<float>(v1 + 4), f5);
        f2 = ::vu0::ps2_fmul(*::kernel::ps2mem::ps2ptr<float>(v1 + 8), f5);  // 4023f58c (delay slot)
        bool wrap = ::vu0::ps2_fsub(f8, f4) < f3;                            // 4023f580/84
        if (!wrap)
            wrap = f3 < ::vu0::ps2_fadd(f4, f7);  // 4023f590/94
        if (wrap) {
            // 4023f5a0: the side comes from the target angle's sign.
            *::kernel::ps2mem::ps2ptr<float>(a0) = (f6 < *::kernel::ps2mem::ps2ptr<float>(a1)) ? f2 : f1;
        } else if (f2 < f3) {  // 4023f5b8
            *::kernel::ps2mem::ps2ptr<float>(a0) = f2;
        } else {  // 4023f5d0
            *::kernel::ps2mem::ps2ptr<float>(a0) = (f3 < f1) ? f1 : f3;
        }
        s2 = s2 + 1;
        a0 = a0 + 4;
        a1 = a1 + 4;
        v1 = v1 + 40;
        s0 = s0 + 4;
    }

    // 4008b58c-4008b5d4: Second loop - compute absolute differences
    f2 = 0.0f;
    s2 = 0;
    a2 = s3;
    a1 = s6 + 32;

    while (s2 < 3) {
        v1 = s2 << 2;
        s2 = s2 + 1;
        v0 = sp + v1;
        f1 = *::kernel::ps2mem::ps2ptr<float>(a1 + 0);
        f0 = *::kernel::ps2mem::ps2ptr<float>(v0 + 0);
        v0 = a2 + v1;
        a4 = (s2 < 3) ? 1u : 0u;
        f0 = f0 - f1;
        if (f0 < f2) {
            f0 = -f0;
        }
        *::kernel::ps2mem::ps2ptr<float>(v0 + 0) = f0;
        a1 = a1 + 4;
    }

    // 4008b5d8-4008b6b4: Check flag and conditional ZeroVector logic
    a2 = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->returningToRest);
    a6 = a2;

    if (a2 == 0) {
        // 4008b5e4-4008b63c: Load angle, compare, and conditionally set ZeroVector
        f0 = ::vu0::ps2_fmul(::kernel::ps2mem::ps2ptr<NeckTurnLimit>(s1)->limitDeg, kDegToRad);  // 4023f654..68
        f2 = *::kernel::ps2mem::ps2ptr<float>(s3 + 0);

        s2 = 0;

        if (f0 <= f2) {
            // 4008b61c-4008b638: Load and copy ZeroVector
            // 0x4023B61C/24 reloc 'ZeroVector' (decoded +0x10 stale): the preview cell.
            v0 = cell::kernel::ZeroVector;
            v1 = 1;
            a6 = 1;
            std::memcpy(::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat10, ::kernel::ps2mem::ps2ptr<const void>(v0),
                        16);
            ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->returningToRest = static_cast<int32_t>(v1);
        } else {
            // 4008b640-4008b6b0: Loop to check remaining angles
            while (true) {
                s2 = s2 + 1;
                v0 = s2 << 2;
                a4 = (s2 < 3) ? 1u : 0u;
                v1 = v0 + s2;
                a1 = s3 + v0;

                if (a4 == 0) {
                    break;
                }

                v0 = v1 << 3;
                v0 = v0 + s1;

                f0 = ::vu0::ps2_fmul(::kernel::ps2mem::ps2ptr<NeckTurnLimit>(v0)->limitDeg, kDegToRad);  // 4023f6b8..cc
                f3 = *::kernel::ps2mem::ps2ptr<float>(a1 + 0);

                if (f0 <= f3) {
                    // 4008b698-4008b6b0
                    // 0x4023B698/A0 reloc 'ZeroVector': the preview cell.
                    v0 = cell::kernel::ZeroVector;
                    a4 = 1;
                    a6 = 1;
                    std::memcpy(::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat10,
                                ::kernel::ps2mem::ps2ptr<const void>(v0), 16);
                    ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->returningToRest = static_cast<int32_t>(a4);
                    break;
                }
            }
        }
    }

    // 4008b6b4-4008b7ac: Main processing if a6 == 1
    v0 = 1;
    if (a6 == v0) {
        // 4008b6c0-4008b6d8: Reassign registers
        s0 = s4;
        s4 = s3;
        s5 = s1;
        s1 = s6 + 16;
        s7 = 1;
        s2 = 0;
        s3 = sp;

        // 4008b6e0-4008b7a4: Loop 3 times, calling motionBlendClearState
        while (s2 < 3) {
            // 4008b6e0-4008b6f0: Load parameters and call
            f12 = ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat10[s2];
            a0 = s5;
            f13 = *::kernel::ps2mem::ps2ptr<float>(s4 + 0);
            f14 = f20;

            f0 = motionBlendClearState(::kernel::ps2mem::ps2ptr<uint8_t>(a0), f12, f13, f14);

            // 4008b6f4-4008b788: Process result
            f2 = *::kernel::ps2mem::ps2ptr<float>(s3 + 0);
            f1 = ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat20[s2];

            ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->quat10[s2] = f0;  // 4023f744: the bc1f delay slot, both paths
            if (f1 < f2) {                                                // 4023f73c
                f1 = ::vu0::ps2_fmul(f0, f20);
                f0 = ::vu0::ps2_fadd(*::kernel::ps2mem::ps2ptr<float>(s0 + 0), f1);
                *::kernel::ps2mem::ps2ptr<float>(s0 + 0) = (f2 < f0) ? f2 : f0;  // 4023f754..88
            } else if (f2 < f1) {                                                // 4023f760
                f1 = ::vu0::ps2_fmul(f0, f20);
                f0 = ::vu0::ps2_fsub(*::kernel::ps2mem::ps2ptr<float>(s0 + 0), f1);
                *::kernel::ps2mem::ps2ptr<float>(s0 + 0) = (f0 < f2) ? f2 : f0;  // 4023f778..88
            } else {
                *::kernel::ps2mem::ps2ptr<float>(s0 + 0) = f2;  // 4023f768: the bc1fl delay slot
            }

            // 4008b74c-4008b784: Check difference and update s7
            f1 = *::kernel::ps2mem::ps2ptr<float>(s0 + 0);
            f0 = *::kernel::ps2mem::ps2ptr<float>(s3 + 0);
            f2 = 0.0f;
            f1 = f1 - f0;

            if (f1 < f2) {
                s7 = 0;
            } else {
                if (f2 < f1) {
                    s7 = 0;
                }
            }

            s2 = s2 + 1;

            // 4008b78c-4008b7a4: Increment pointers
            s3 = s3 + 4;
            s0 = s0 + 4;
            s5 = s5 + 40;
            s1 = s1 + 4;
            s4 = s4 + 4;
        }

        // 4008b7a8-4008b7ac: Clear flag if s7 == 0
        if (s7 == 0) {
            ::kernel::ps2mem::ps2ptr<NeckTurnWork>(s6)->returningToRest = 0;
        }
    }

    // 4008b7b0-4008b7dc: Epilogue (return, stack cleanup automatic)
}

}  // namespace manager
