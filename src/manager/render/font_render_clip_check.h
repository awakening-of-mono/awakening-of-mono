#pragma once

#include "in_water_wave_cell_struct.h"

namespace kernel {
extern float iosGetCosf(float rad);
extern float iosGetSinf(float rad);
inline int32_t gsRegBegin();
extern void gsRegEnd();
extern void gsReg(int32_t regAddr, int64_t regData);
inline int32_t getDrawScreenWidth();
inline int32_t getDrawScreenHeight();
}  // namespace kernel

namespace manager {

// Exact port of fontRenderClipCheck (RETAIL MANAGER 0x40221558)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021FCA8 -- the grid comes from inWaterEffectInit's block sized by the draw screen, with two phases per cell, not the fixed 9x8 table at 0x4031C2C0
// UPGRADED: AOM_AUTOFIT -- on a display wider than its 4:3 frame the mesh gets 64-pixel columns past x 0 / W
// UPGRADED: mods -- fontRenderClipCheck is hookable
inline void fontRenderClipCheck() {
    AOM_MOD_HOOK(fontRenderClipCheck);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fsub;
    using ::vu0::ps2_fmul;
    // The binary re-reads the draw size before every use; it does not change inside this body.
    auto cols = [] { return ::kernel::getDrawScreenWidth() / 64; };   // sra 6 with the sign bias
    auto rows = [] { return ::kernel::getDrawScreenHeight() / 32; };  // sra 5 with the sign bias
    auto cell = [&](int col, int row) {
        const std::uint32_t base = inWaterEffectBuffer();
        return reinterpret_cast<InWaterWaveCell*>(
            static_cast<std::uintptr_t>(base + static_cast<std::uint32_t>((cols() * row + row + col) * 28)));
    };
    const float* const speedScale = &::refractStrength();
    const float* const lengthRatio = &::refractLengthRatio();

    for (int col = 0; col < cols() + 1; ++col) {      // 40221950..70
        for (int row = 0; row < rows() + 1; ++row) {  // 40221924..44
            InWaterWaveCell* c = cell(col, row);
            c->phaseX = ps2_fadd(c->phaseX, ps2_fmul(ps2_fmul(c->speedX, *speedScale), 30.0f));  // 402215b8..40221640
            c->phaseY = ps2_fadd(c->phaseY, ps2_fmul(ps2_fmul(c->speedY, *speedScale), 30.0f));  // 4022163c..402216c4
            c->s = ::vu0::ps2_div(static_cast<float>(col), static_cast<float>(cols()));          // 402216c0..40221730
            c->t = ::vu0::ps2_div(static_cast<float>(row), static_cast<float>(rows()));          // 40221734..4022179c
            const float cs = ::kernel::iosGetCosf(c->phaseX);                                    // 402217e0
            c->s = ps2_fadd(c->s, ps2_fmul(ps2_fmul(c->amplitude, cs), *lengthRatio));           // 40221844..40221864
            const float sn = ::kernel::iosGetSinf(c->phaseY);                                    // 402218a8
            c->t = ps2_fadd(c->t, ps2_fmul(c->amplitude, sn));                                   // 4022190c..40221920
        }
    }

    ::kernel::gsRegBegin();                                       // 40221978
    const std::int32_t width = ::kernel::getDrawScreenWidth();    // 40221980, kept at sp+0
    const std::int32_t height = ::kernel::getDrawScreenHeight();  // 40221988, s8
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x51001);           // 4022199c
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 402219a8
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);                                     // 402219b4

    // 402219c0/c8: `lw` sign-extends both words before the 64-bit shifts.
    const std::int64_t brightness = ::refractBrightness();
    const std::int64_t blend = ::refractBlendRatio();
    const std::uint64_t rgbaq =
        static_cast<std::uint64_t>(brightness) | (static_cast<std::uint64_t>(0xFE00u) << 46) |
        ((static_cast<std::uint64_t>(brightness) << 16) | (static_cast<std::uint64_t>(brightness) << 8)) |
        (static_cast<std::uint64_t>(blend) << 24);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<std::int64_t>(rgbaq));  // 402219f0

    const float halfW = static_cast<float>(width >> 1);
    const float halfH = static_cast<float>(height >> 1);
    const std::uint64_t z = 0xFFFFFFFF00000000ull;  // 40221a28/2c addiu s5,zero,-1 / dsll32
    // cvt.w.s truncates; the 12.4 coordinate is (whole << 4) + fraction*16, formed with 32-bit
    // sll/addu and so sign-extended in the 64-bit register.
    const auto fixed4 = [](float v) -> std::uint64_t {
        const std::int32_t whole = static_cast<std::int32_t>(v);
        const std::int32_t frac = static_cast<std::int32_t>(ps2_fmul(ps2_fsub(v, static_cast<float>(whole)), 16.0f));
        return static_cast<std::uint64_t>(static_cast<std::int64_t>(
            static_cast<std::int32_t>((static_cast<std::uint32_t>(whole) << 4) + static_cast<std::uint32_t>(frac))));
    };

    // Auto fit: the side columns cover the display's extra width (frame43X host pixels a side).
    // CHOICE: a side vertex column j has no wave cell, so it takes the wave of column j mirrored
    // into 0..cols at the frame edges, about its own s = j / cols; columns 0..cols read their cells as is.
    const int gridCols = cols();
    int colFirst = 0, colEnd = gridCols;
    {
        const ::kernel::GsVramBackend& vr = ::kernel::getGsVramBackend();
        if (::kernel::GsVramBackend::autoFit() && vr.presentOwn && vr.wideFrame()) {
            const int side =
                static_cast<int>(std::ceil(vr.frame43X() * static_cast<float>(width) / vr.frame43W() / 64.0f));
            colFirst = -side;
            colEnd = gridCols + side;
        }
    }
    const auto st = [&](int j, int row) -> std::int64_t {
        const int period = 2 * gridCols;
        int m = ((j % period) + period) % period;
        if (m > gridCols)
            m = period - m;
        const InWaterWaveCell* const c = cell(m, row);
        std::uint32_t s = *reinterpret_cast<const std::uint32_t*>(&c->s);
        if (j != m) {
            float f;
            std::memcpy(&f, &s, 4);
            f = ps2_fadd(f, ::vu0::ps2_div(static_cast<float>(j - m), static_cast<float>(gridCols)));
            std::memcpy(&s, &f, 4);
        }
        return static_cast<std::int64_t>(
            s | (static_cast<std::uint64_t>(*reinterpret_cast<const std::uint32_t*>(&c->t)) << 32));
    };

    for (int col = colFirst; col < colEnd; ++col) {                                              // 40221c5c..78
        ::kernel::gsReg(::kernel::gsp1::R_PRIM, 84);                                             // 40221a00
        const float x0 = ps2_fadd(ps2_fsub(static_cast<float>(col * 64), halfW), 2048.0f);       // 40221abc..afc
        const float x1 = ps2_fadd(ps2_fsub(static_cast<float>(col * 64 + 64), halfW), 2048.0f);  // 40221be8..bf8
        for (int row = 0; row < rows() + 1; ++row) {                                             // 40221c30..50
            ::kernel::gsReg(::kernel::gsp1::R_ST, st(col, row));                                 // 40221ab4
            const float y = ps2_fadd(ps2_fsub(static_cast<float>(row * 32), halfH), 2048.0f);    // 40221ac8..af8
            const std::uint64_t yy = fixed4(y) << 16;
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<std::int64_t>(fixed4(x0) | yy | z));  // 40221b58
            ::kernel::gsReg(::kernel::gsp1::R_ST, st(col + 1, row));                                   // 40221be0
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<std::int64_t>(fixed4(x1) | yy | z));  // 40221c28
        }
    }
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5100D);  // 40221c88
    ::kernel::gsRegEnd();                                // 40221cc4 j
}

}  // namespace manager
