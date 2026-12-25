#pragma once
#include "../../kernel/kernel_decls.h"
#include "../render/gl.h"

namespace manager {

struct CameraContext;
float GetScreenRadius(const CameraContext* ctx, const float* point, float boundingRadius);

// Exact port of screenRadiusFromDistance (PREVIEW MANAGER 0x40233728)
// Name invented: not in the binary
// UPGRADED: mods -- screenRadiusFromDistance is hookable
inline void screenRadiusFromDistance(int32_t mode, int32_t flag, float value1, float value2) {
    AOM_MOD_HOOK(screenRadiusFromDistance, mode, flag, value1, value2);
    // Declare all MIPS registers once at function scope
    uint32_t v0, v1;
    uint32_t a0, a1, a2;
    uint32_t at;
    uint32_t s0, s1;
    float f0, f1;
    float f12, f13, f14, f15;
    float f20, f21;

    // Local stack buffer (128 bytes)
    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 128, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);

    // 40083728-40083734: prologue, save s0, copy a0→s0
    s0 = static_cast<uint32_t>(mode);

    // 40083738-4008373c: save s1, copy a1→s1
    s1 = static_cast<uint32_t>(flag);

    // 40083740-40083744: set up memset call
    a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack));
    a1 = 0;

    // 40083748-40083750: save float regs, copy args
    f21 = value1;  // f21 = f12
    f20 = value2;  // f20 = f13

    a2 = 16;

    ::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(a0)), static_cast<int>(a1), a2);

    // 40083760-40083770: load constants
    at = 0x3f80;                           // lui at,0x3f80
    f12 = *reinterpret_cast<float*>(&at);  // mtc1 → f12 = 1.0f

    v0 = 2;  // addiu v0,zero,2

    at = 0x3dcc;                           // lui at,0x3dcc
    at |= 0xcccc;                          // ori → 0x3dcccccc
    f15 = *reinterpret_cast<float*>(&at);  // mtc1 → f15 = 0.1f

    *reinterpret_cast<float*>(&stack[8]) = f20;
    *reinterpret_cast<float*>(&stack[0]) = f21;
    *reinterpret_cast<float*>(&stack[4]) = f21;

    f13 = f12;  // mov.s f13,f12
    f14 = f12;  // mov.s f14,f12

    if (s0 == v0) {
        glColor4f(f12, f13, f14, f15);
    } else {
        if (s1 == 0) {
            // 400837d8-400837ec: white color
            at = 0x3f80;
            f12 = *reinterpret_cast<float*>(&at);  // 1.0f
            f13 = f12;
            f14 = f12;
            f15 = f12;
            glColor4f(f12, f13, f14, f15);
        } else {
            // 400837a8-400837c8: greenish color
            f12 = 0.0f;  // mtc1 zero,f12

            at = 0x3e4c;  // lui at,0x3e4c
            at |= 0xcccc;
            f13 = *reinterpret_cast<float*>(&at);  // 0.2f

            at = 0x3f00;
            f14 = *reinterpret_cast<float*>(&at);  // 0.5f

            at = 0x3f80;
            f15 = *reinterpret_cast<float*>(&at);  // 1.0f

            glColor4f(f12, f13, f14, f15);
        }
    }
    // 400837f0-400837f4: addiu s0,sp,16
    s0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&stack[16]));

    a0 = s0;
    ::kernel::iosGetCurrentMatrix(*::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(a0)));

    // 400837fc-40083808: jal iosScaleMatrixV
    a0 = s0;                                                              // daddu a0,s0,zero
    a1 = s0;                                                              // daddu a1,s0,zero
    a2 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack));  // daddu a2,sp,zero
    ::kernel::iosScaleMatrixV(*::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(a0)),
                              *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(a1),
                              ::kernel::ps2mem::ps2ptr<const float>(a2));

    a0 = s0;
    glLoadMatrixf(::kernel::ps2mem::ps2ptr<const float>(a0));

    v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(iosgluGetCameraContext()));

    // 4008381c-40083828: jal GetScreenRadius
    a0 = v0;                                                                   // daddu a0,v0,zero
    a1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&stack[64]));  // addiu a1,sp,64
    f12 = f21;                                                                 // mov.s f12,f21
    GetScreenRadius(::kernel::ps2mem::ps2ptr<const CameraContext>(a0), ::kernel::ps2mem::ps2ptr<const float>(a1), f12);

    // 4008382c-40083844: epilogue (restore regs, return)
}

}  // namespace manager
