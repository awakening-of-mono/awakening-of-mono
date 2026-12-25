#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>
#include "gs_hw_fields.h"

namespace kernel {

// Exact port of getSpriteDrawFirst (PREVIEW KERNEL 0x40018128):
// UPGRADED: mods -- getSpriteDrawFirst is hookable
inline int32_t& getSpriteDrawFirst() {
    AOM_MOD_HOOK(getSpriteDrawFirst);
    return spriteDrawFirst();
}

// Exact port of getTWH (RETAIL KERNEL 0x400196F8)
// UPGRADED: mods -- getTWH is hookable
// ONE ARGUMENT (the dimension), where the host form
inline int32_t getTWH(int32_t dim) {
    AOM_MOD_HOOK(getTWH, dim);
    int32_t result = 1;
    int32_t found = -1;
    if (dim > 1) {
        int32_t i = 1;
        for (;;) {
            if (i >= 11)
                break;                // slti v0,v1,11 ; beq -> keep found = -1
            if (!((1 << i) < dim)) {  // sllv ; slt ; bnel (LIKELY)
                found = i;            // daddu a1,v1,zero
                break;
            }
            ++i;  // the bnel delay slot
        }
    } else {
        found = 0;  // daddu a1,zero,zero
    }
    if (found > 0)
        result = found;  // slt v1,zero,a1 ; movn v0,a1,v1
    return result;
}

// spriteNoTexFast (0x400176F0, below) and spriteTexFast (0x40017B28, below) take seven
// and eight integer arguments (a0..a3, t0..t2[, t3]; read-before-write over both extents, zero
// COP1). Both only append A+D qwords to the open gsRegBegin packet; the host GS consumes them.

// Program handles graphInit hands to kernel_setSpritePrograms.
namespace spriteProgramState {
inline bgfx::ProgramHandle colorProgram = BGFX_INVALID_HANDLE;
inline bgfx::ProgramHandle texturedProgram = BGFX_INVALID_HANDLE;
}

// Exact port of spriteNoTexFast (PREVIEW KERNEL 0x400176F0)
// UPGRADED: mods -- spriteNoTexFast is hookable
inline void spriteNoTexFast(int32_t x, int32_t y, int32_t w, int32_t h, int32_t z, const int32_t* rgba, int32_t prim) {
    AOM_MOD_HOOK(spriteNoTexFast, x, y, w, h, z, rgba, prim);
    const int64_t rgbaq = static_cast<int64_t>(rgba[0])            // 40017784 lw
                          | (static_cast<int64_t>(rgba[1]) << 8)   // 40017790 dsll 8
                          | (static_cast<int64_t>(rgba[2]) << 16)  // 40017788 dsll 16
                          | (static_cast<int64_t>(rgba[3]) << 24)  // 400177a0 dsll 24
                          | (static_cast<int64_t>(0xFE00) << 46);  // Q = 1.0f
    const int64_t primReg = static_cast<int64_t>(static_cast<int32_t>((prim << 6) | 0x006));
    const int64_t zField = static_cast<int64_t>(z) << 32;  // 400177f8 dsll32
    const int64_t xyz0 = static_cast<int64_t>(static_cast<int32_t>(x + 0x8000)) |
                         (static_cast<int64_t>(static_cast<int32_t>(y + 0x8000)) << 16) | zField;
    const int64_t xyz1 = static_cast<int64_t>(static_cast<int32_t>(x + w + 0x8000)) |
                         (static_cast<int64_t>(static_cast<int32_t>(y + h + 0x8000)) << 16) | zField;

    if (spriteDrawFirst() == 0) {                // 4001771c
        gsReg(::kernel::gsp1::R_PRIM, primReg);  // 40017744
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);   // 400177b0
        gsReg(::kernel::gsp1::R_XYZF2, xyz0);    // 4001780c
        gsReg(::kernel::gsp1::R_XYZF2, xyz1);    // 40017868
        return;
    }

    const int32_t cols = w >> 4;                                  // 4001789c sra 4
    const int32_t rows = h >> 4;                                  // 400178d4 sra 4
    gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);                        // 40017900
    gsReg(::kernel::gsp1::R_PRIM, primReg);                       // 40017948
    const int32_t n = (w >> 10) + ((cols % 64) != 0 ? 1 : 0);     // 40017974/78, mfhi
    const int64_t yRange = static_cast<int64_t>(rows - 1) << 48;  // 400179a4 dsll32 16
    for (int32_t i = 0; i < n; ++i) {                             // 4001797c blez
        gsReg(::kernel::gsp1::R_SCISSOR_1,
              static_cast<int64_t>(i * 64)  // 40017a00 SCISSOR_1
                  | (static_cast<int64_t>((i + 1) * 64 - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) | yRange);
        gsReg(::kernel::gsp1::R_XYZF2, xyz0);  // 40017a44
        gsReg(::kernel::gsp1::R_XYZF2, xyz1);  // 40017a80
    }
    gsReg(::kernel::gsp1::R_SCISSOR_1,
          (static_cast<int64_t>(cols - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)  // 40017adc
              | (static_cast<int64_t>(rows - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
}

// Exact port of spriteTexFast (PREVIEW KERNEL 0x40017B28)
// UPGRADED: mods -- spriteTexFast is hookable
// UNRECOVERABLE: whether (x, y, w, h) were four scalars or one 16-byte struct by value; PS2 EABI
// puts either in a0..a3. CHOICE: four scalars, as the call sites load four separate stack words.
inline void spriteTexFast(int32_t x, int32_t y, int32_t w, int32_t h, int32_t z, const int32_t* uv, const int32_t* rgba,
                          int32_t prim) {
    AOM_MOD_HOOK(spriteTexFast, x, y, w, h, z, uv, rgba, prim);
    const int64_t primReg = static_cast<int64_t>(static_cast<int32_t>((prim << 6) | 0x116));
    const int64_t rgbaq = static_cast<int64_t>(rgba[0])            // 40017be8 lw
                          | (static_cast<int64_t>(rgba[1]) << 8)   // 40017bf4 dsll 8
                          | (static_cast<int64_t>(rgba[2]) << 16)  // 40017bec dsll 16
                          | (static_cast<int64_t>(rgba[3]) << 24)  // 40017c04 dsll 24
                          | (static_cast<int64_t>(0xFE00) << 46);  // Q = 1.0f
    const int64_t uv0 = static_cast<int64_t>(static_cast<int32_t>(uv[0] + 8)) |
                        (static_cast<int64_t>(static_cast<int32_t>(uv[1] + 8)) << 16);
    const int64_t uv1 = static_cast<int64_t>(static_cast<int32_t>(uv[0] + uv[2] + 8)) |
                        (static_cast<int64_t>(static_cast<int32_t>(uv[1] + uv[3] + 8)) << 16);
    const int64_t zField = static_cast<int64_t>(z) << 32;  // 40017cb0 dsll32
    const int64_t xyz0 = static_cast<int64_t>(static_cast<int32_t>(x + 0x8000)) |
                         (static_cast<int64_t>(static_cast<int32_t>(y + 0x8000)) << 16) | zField;
    const int64_t xyz1 = static_cast<int64_t>(static_cast<int32_t>(x + w + 0x8000)) |
                         (static_cast<int64_t>(static_cast<int32_t>(y + h + 0x8000)) << 16) | zField;

    const int32_t cols = w >> 4;                             // 40017b64 sra 4
    const bool tiled = spriteDrawFirst() != 0 && 64 < cols;  // 40017b58, b6c
    if (!tiled) {
        gsReg(::kernel::gsp1::R_PRIM, primReg);  // 40017ba8
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);   // 40017c14
        gsReg(::kernel::gsp1::R_UV, uv0);        // 40017c6c
        gsReg(::kernel::gsp1::R_XYZF2, xyz0);    // 40017cc4
        gsReg(::kernel::gsp1::R_UV, uv1);        // 40017d24
        gsReg(::kernel::gsp1::R_XYZF2, xyz1);    // 40017d80
        return;
    }

    const int32_t rows = h >> 4;                                  // 40017b78 sra 4
    gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);                        // 40017df8
    gsReg(::kernel::gsp1::R_PRIM, primReg);                       // 40017e40
    const int32_t n = (w >> 10) + ((cols % 64) != 0 ? 1 : 0);     // 40017e6c/70
    const int64_t yRange = static_cast<int64_t>(rows - 1) << 48;  // 40017ec4 dsll32 16
    for (int32_t i = 0; i < n; ++i) {                             // 40017e74 blez
        gsReg(::kernel::gsp1::R_SCISSOR_1,
              static_cast<int64_t>(i * 64)  // 40017ef4 SCISSOR_1
                  | (static_cast<int64_t>((i + 1) * 64 - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) | yRange);
        gsReg(::kernel::gsp1::R_UV, uv0);      // 40017f48
        gsReg(::kernel::gsp1::R_XYZF2, xyz0);  // 40017f8c
        gsReg(::kernel::gsp1::R_UV, uv1);      // 40017fec
        gsReg(::kernel::gsp1::R_XYZF2, xyz1);  // 40018028
    }
    gsReg(::kernel::gsp1::R_SCISSOR_1,
          (static_cast<int64_t>(cols - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)  // 40018094
              | (static_cast<int64_t>(rows - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
}

// Called by MANAGER graphInit to provide shader programs for spriteTexFast.
// PC-only helper — not from binary.
inline void kernel_setSpritePrograms(bgfx::ProgramHandle colorProg, bgfx::ProgramHandle texProg) {
    spriteProgramState::colorProgram = colorProg;
    spriteProgramState::texturedProgram = texProg;
}

// Alias for bgDraw (MANAGER 0x40209F28) which calls this as spriteTexFastDraw.
// Same function, different name used by caller. Redirect to the canonical implementation.
inline void spriteTexFastDraw(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t z, const void* uv, const void* rgba,
                              int32_t prim) {
    spriteTexFast(x, y, w, h, static_cast<int32_t>(z), reinterpret_cast<const int32_t*>(uv),
                  reinterpret_cast<const int32_t*>(rgba), prim);
}

}  // namespace kernel
