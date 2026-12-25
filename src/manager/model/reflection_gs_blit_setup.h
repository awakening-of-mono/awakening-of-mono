#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/render/gs_backend.h"  // ::kernel::gsRegBegin / gsReg / gsRegEnd, the ios_gs.h buffer getters
#include "../../kernel/render/sprite_tex_fast.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of reflectionGsBlitSetup (RETAIL MANAGER 0x40278CF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270ED0 -- draw-screen size and the FBP/TBP buffer getters replace the fixed 512-wide screen and the inline area arithmetic
// UPGRADED: mods -- reflectionGsBlitSetup is hookable
extern "C" inline void reflectionGsBlitSetup() {
    AOM_MOD_HOOK(reflectionGsBlitSetup);
    ::kernel::gsRegBegin();
    const int32_t screenW = ::kernel::getDrawScreenWidth();
    const int32_t screenH = ::kernel::getDrawScreenHeight();
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getFrameBufferSizeFBP() | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, 0x0000780000007800LL);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000008000000080LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001LL);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);

    // The sprite's colour quad is the .data cell 0x40327EB0 (four 128s), copied to sp+16.
    int32_t rgba[4];
    std::memcpy(rgba, reinterpret_cast<const void*>(&clothReflectionRgba()), sizeof rgba);
    const int32_t uv[4] = {4, 4, screenW << 4, screenH << 4};

    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressTBP()) |
                        (static_cast<int64_t>(screenW / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                        (static_cast<int64_t>(0xcc82) << 19));
    ::kernel::spriteTexFast(-2048, -2048, 4096, 4096, 0x00FFFFFF, uv, rgba, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005000DLL);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(::kernel::getFrameBufferSizeTBP() | (4 << ::kernel::gsp1::TEX0_TBW_SHIFT)) |
                        (static_cast<int64_t>(0xc400) << 19));
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP() |
                                                                    (((screenW >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                                     << ::kernel::gsp1::FRAME_FBW_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - screenW / 2) << 4) |
                        (static_cast<int64_t>((2048 - screenH / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(screenW - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(screenH - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsRegEnd();
}

}  // namespace manager
