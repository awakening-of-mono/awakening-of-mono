#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of screenBrightness (RETAIL MANAGER 0x4020EF28)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020E2F0 -- draw-screen size, layer 30, PABE set to 1 after
// UPGRADED: mods -- screenBrightness is hookable
inline void screenBrightness(int32_t level) {
    AOM_MOD_HOOK(screenBrightness, level);
    int32_t w = ::kernel::getDrawScreenWidth();
    int32_t h = ::kernel::getDrawScreenHeight();
    int32_t halfW = w >> 1, halfH = h >> 1;
    int32_t adj = level - 8;
    if (adj == 0)
        return;  // AFTER both getters
    ::kernel::iosDlPushLayer(30);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x8000000080LL);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    if (adj < 0) {
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>((8 - level) * 4)
                                                         << ::kernel::gsp1::RGBAQ_A_SHIFT |
                                                     (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT));
    } else {
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(adj) << ::kernel::gsp1::RGBAQ_A_SHIFT |
                                                     ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00ffffffLL));
    }
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x146);
    int32_t x0 = (0x800 - halfW) * 0x10, y0 = (0x800 - halfH) * 0x10;
    int32_t x1 = (halfW + 0x800) * 0x10, y1 = (halfH + 0x800) * 0x10;
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x0) |
                                                 (static_cast<int64_t>(y0) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x1) |
                                                 (static_cast<int64_t>(y1) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5178d);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();  // tail `j`
}

// Exact port of drawFrontFog (RETAIL MANAGER 0x4020F0D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020E490 -- draw-screen size, PABE set to 1 after
// UPGRADED: mods -- drawFrontFog is hookable
inline void drawFrontFog() {
    AOM_MOD_HOOK(drawFrontFog);
    int32_t w = ::kernel::getDrawScreenWidth();
    int32_t h = ::kernel::getDrawScreenHeight();
    int32_t halfW = w >> 1, halfH = h >> 1;
    const int32_t* const fog = &::manager::genv()->imageBlock;
    if (fog[8] == 0)
        return;  // AFTER both getters
    ::kernel::iosDlPushLayer(20);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 78);                             // SPRITE | IIP | ABE, untextured
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(fog[3]) |  // 4005e524..4005e55c
                                                 (static_cast<int64_t>(fog[4]) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                                                 (static_cast<int64_t>(fog[5]) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                                                 (static_cast<int64_t>(fog[8]) << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                                                 (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT));
    int32_t x0 = (0x800 - halfW) * 0x10, y0 = (0x800 - halfH) * 0x10;
    int32_t x1 = (halfW + 0x800) * 0x10, y1 = (halfH + 0x800) * 0x10;
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x0) |
                                                 (static_cast<int64_t>(y0) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x1) |
                                                 (static_cast<int64_t>(y1) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5178d);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();  // tail `j`
}

// Exact port of fadeScreen (RETAIL MANAGER 0x4020F250)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020E600 -- layer from the setFadeLayer cell, draw-screen size, ALPHA/TEST/PABE restored after
// UPGRADED: mods -- fadeScreen is hookable
inline void fadeScreen(float alpha) {
    AOM_MOD_HOOK(fadeScreen, alpha);
    int32_t alphaInt = static_cast<int32_t>(alpha * 128.0f);
    int32_t w = ::kernel::getDrawScreenWidth();
    int32_t h = ::kernel::getDrawScreenHeight();
    int32_t halfW = w >> 1, halfH = h >> 1;
    ::kernel::iosDlPushLayer(fadeLayer());
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, static_cast<int64_t>(alphaInt) << ::kernel::gsp1::ALPHA_FIX_SHIFT |
                                                   ((::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x146);
    const int32_t* const fadeColor = &::fadeColor();
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | static_cast<int64_t>(fadeColor[0]) |
                        (static_cast<int64_t>(fadeColor[1]) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                        (static_cast<int64_t>(fadeColor[2]) << ::kernel::gsp1::RGBAQ_B_SHIFT) | 0x80000000LL);
    int32_t x0 = (0x800 - halfW) * 0x10, y0 = (0x800 - halfH) * 0x10;
    int32_t x1 = (halfW + 0x800) * 0x10, y1 = (halfH + 0x800) * 0x10;
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x0) |
                                                 (static_cast<int64_t>(y0) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x1) |
                                                 (static_cast<int64_t>(y1) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5178d);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of drawDemoBar (RETAIL MANAGER 0x4020F3D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020E758 -- layer argument (a0), draw-screen size, ALPHA/TEST/PABE/RGBAQ restored after
// UPGRADED: mods -- drawDemoBar is hookable
// UNRECOVERABLE: where f12 sits among the two ints in the C++ signature (EABI draws GPR and FP
// arguments from independent pools). CHOICE: alpha first; tie-breaker: the preview spelling.
inline void drawDemoBar(float alpha, int32_t layer, int32_t barHeight) {
    AOM_MOD_HOOK(drawDemoBar, alpha, layer, barHeight);
    int32_t w = ::kernel::getDrawScreenWidth();
    int32_t h = ::kernel::getDrawScreenHeight();
    int32_t halfW = w >> 1, halfH = h >> 1;
    int32_t alphaInt = static_cast<int32_t>(alpha * 128.0f);
    if (alphaInt == 0)
        return;  // 4020f424, after both getters
    ::kernel::iosDlPushLayer(layer);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, static_cast<int64_t>(alphaInt) << ::kernel::gsp1::ALPHA_FIX_SHIFT |
                                                   ((::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                    (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x146);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x80000000LL));
    int32_t x0 = (0x800 - halfW) * 0x10, x1 = (halfW + 0x800) * 0x10;
    // Top bar
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(x0) |
                        (static_cast<int64_t>((0x800 - halfH) * 0x10) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                        0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(x1) |
                        (static_cast<int64_t>(((barHeight - halfH) + 0x800) * 0x10) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                        0xffffffff00000000LL);
    // Bottom bar
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(x0) |
                        (static_cast<int64_t>(((halfH - barHeight) + 0x800) * 0x10) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                        0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(x1) |
                        (static_cast<int64_t>((halfH + 0x800) * 0x10) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                        0xffffffff00000000LL);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5100d);  // not fadeScreen's 0x5178d
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x80ffffffLL));
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

}  // namespace manager
