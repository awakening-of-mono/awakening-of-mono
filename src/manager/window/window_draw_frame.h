#pragma once
#include <cstdint>
#include <cstring>
#include "window_class_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of windowSetZLayer (RETAIL MANAGER 0x402D83A0)
// Name invented: not in the binary
// Draws the window decoration (drop shadow, body, title bar, close/minimise boxes, outline) as GS
// register writes through gsRegBegin/gsReg/gsRegEnd; a1 is the Z every vertex carries.
void windowSetZLayer(int32_t windowObjPtr, int32_t zIndex) {
    using ::kernel::gsReg;
    using ::kernel::gsRegBegin;
    using ::kernel::gsRegEnd;
    using ::kernel::ps2mem::ps2ptr;

    // The 1216-byte frame; every slot below is the binary's sp offset.
    alignas(16) uint8_t sp[1216];
    std::memset(sp, 0, sizeof(sp));
    auto F = [&](int off) -> float& { return *reinterpret_cast<float*>(sp + off); };
    auto W = [&](int off) -> uint32_t& { return *reinterpret_cast<uint32_t*>(sp + off); };
    auto D = [&](int off) -> uint64_t& { return *reinterpret_cast<uint64_t*>(sp + off); };

    // cvt.s.w through the unsigned split the compiler emits for a u32 source.
    auto u2f = [](uint32_t v) -> float {
        if (static_cast<int32_t>(v) >= 0)
            return static_cast<float>(static_cast<int32_t>(v));
        const float h = static_cast<float>(static_cast<int32_t>((v >> 1) | (v & 1)));
        return h + h;
    };
    // GS XYZF2: x, y in 12.4 around the 2048 offset, z in the high word, F = 0xFF.
    const uint64_t zHi = static_cast<uint64_t>(static_cast<uint32_t>(zIndex)) << 32;
    auto xyz = [&](float x, float y) -> uint64_t {
        const int64_t ix = static_cast<int32_t>((x + 2048.0f) * 16.0f);
        const int64_t iy = static_cast<int32_t>((y + 2048.0f) * 16.0f);
        return static_cast<uint64_t>(ix) | zHi | (static_cast<uint64_t>(iy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
               (0xFFull << ::kernel::gsp1::XYZF_F_SHIFT);
    };
    constexpr uint64_t kQ1 = (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);  // RGBAQ Q = 1.0f
    auto rgbaq = [&](int off) -> uint64_t {                                     // four words at sp+off: r, g, b, a
        return static_cast<uint64_t>(W(off)) | kQ1 | (static_cast<uint64_t>(W(off + 8)) << 16) |
               (static_cast<uint64_t>(W(off + 4)) << 8) | (static_cast<uint64_t>(W(off + 12)) << 24);
    };

    const uint32_t win = static_cast<uint32_t>(windowObjPtr);
    uint8_t* const w = ps2ptr<uint8_t>(win);
    ::manager::WindowClass* const wObj = reinterpret_cast<::manager::WindowClass*>(w);

    const uint32_t anim = wObj->handle;
    const float scale = windowSemiTransScaleTable()[reinterpret_cast<uint32_t&>(::windowSemiTransRate())];
    const float fadeAlpha = ps2ptr<::manager::WindowHandle>(anim)->fadeIn * scale;
    const float nowSeconds =
        ::kernel::iosGetSecondFromTCount(static_cast<int64_t>(::kernel::platform::iosGetTCountExtension()));

    gsRegBegin();
    gsReg(::kernel::gsp1::R_TEX1_1, 0);
    gsReg(::kernel::gsp1::R_TEST_1, 0x30000);
    gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<uint64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    gsRegEnd();

    // sp+528 = (8, 11, 0, 0) arc radii, sp+544 = (3, 5, 0, 0) corner inset (.rodata).
    const float X = wObj->clientRect[0], Y = wObj->clientRect[1], Wd = wObj->clientRect[2], Ht = wObj->clientRect[3];
    std::memcpy(sp + 528, ps2ptr<uint8_t>(cell::manager::windowFrameArcRadii), 16);
    std::memcpy(sp + 544, ps2ptr<uint8_t>(cell::manager::windowFrameCornerInset), 16);
    const float right = X + Wd, bottom = Y + Ht;
    // Corner centres at sp+560 + 16k: bottom-right, bottom-left, top-left, top-right.
    F(624) = right - F(544);
    F(628) = bottom - F(548);
    F(640) = X + F(544);
    F(644) = bottom - F(548);
    F(656) = X + F(544);
    F(660) = Y + F(548);
    F(672) = right - F(544);
    F(676) = Y + F(548);
    std::memcpy(sp + 560, sp + 624, 16);
    std::memcpy(sp + 576, sp + 640, 48);
    if (wObj->hasTitleBar != 0) {  // a title bar lowers the top corners by 16
        F(596) = F(596) - 16.0f;
        F(612) = F(612) - 16.0f;
    }

    // Four quarter arcs of 8 points each at sp+16 + 128k + 16j: angle k*pi/2 + j*pi/14.
    const float kPi = 0x1.921fb4p+1f;    // 0x40490FDA
    const float kStep = 0x1.cb91f2p-3f;  // 0x3E65C8F9
    F(0) = X + Wd * 0.5f;
    F(4) = Y + Ht * 0.5f;
    for (int k = 0; k < 4; ++k) {
        const float base = static_cast<float>(k) * kPi * 0.5f;
        for (int j = 0; j < 8; ++j) {
            float* const p = &F(16 + k * 128 + j * 16);
            ::kernel::iosGetSinCosf(p, base + static_cast<float>(j) * kStep);
            for (int c = 0; c < 3; ++c)
                p[c] = p[c] * F(528 + c * 4);
            for (int c = 0; c < 3; ++c)
                p[c] = p[c] + F(560 + k * 16 + c * 4);
        }
    }

    if ((static_cast<uint32_t>(wObj->collapsed) & 1) == 0) {
        // Drop shadow: three alpha-graded strips offset by sp+624 = (4.5, 6.0).
        const float shadowAlpha = u2f(wObj->bgColorBA32[1]) * fadeAlpha * 0.0078125f;
        std::memcpy(sp + 624, ps2ptr<uint8_t>(cell::manager::windowShadowOffset), 8);
        const float ox = F(624), oy = F(628);

        // Strip A (16 entries of x, y, alpha at sp+880, copied to sp+688): corner 0.
        for (int j = 0; j < 8; ++j) {
            const int e = 880 + j * 24;
            F(e + 0) = F(16 + j * 16);
            F(e + 4) = F(20 + j * 16);
            F(e + 8) = shadowAlpha;
            F(e + 12) = F(16 + j * 16) + ox;
            F(e + 16) = F(20 + j * 16) + oy;
            W(e + 20) = 0;
        }
        std::memcpy(sp + 688, sp + 880, 192);

        // Strip B (5 entries at sp+944, copied to sp+880): corner 0 start to corner 3 end.
        F(944) = F(16) + ox;
        F(948) = F(20) + oy;
        W(952) = 0;
        F(956) = F(16);
        F(960) = F(20);
        F(964) = shadowAlpha;
        F(968) = F(512) + ox;
        F(972) = F(516) + oy;
        W(976) = 0;
        F(980) = F(512);
        F(984) = F(516) + oy;
        F(988) = shadowAlpha;
        F(992) = F(512);
        F(996) = F(516);
        W(1000) = 0;
        std::memcpy(sp + 880, sp + 944, 60);

        // Strip C (5 entries at sp+1008, copied to sp+944): corner 0 end to corner 1 start.
        F(1008) = F(128) + ox;
        F(1012) = F(132) + oy;
        W(1016) = 0;
        F(1020) = F(128);
        F(1024) = F(132);
        F(1028) = shadowAlpha;
        F(1032) = F(144) + ox;
        F(1036) = F(148) + oy;
        W(1040) = 0;
        F(1044) = F(144) + ox;
        F(1048) = F(148);
        F(1052) = shadowAlpha;
        F(1056) = F(144);
        F(1060) = F(148);
        W(1064) = 0;
        std::memcpy(sp + 944, sp + 1008, 60);

        const struct {
            int at, n;
        } strips[3] = {{688, 16}, {880, 5}, {944, 5}};
        for (const auto& s : strips) {
            gsRegBegin();
            gsReg(::kernel::gsp1::R_PRIM, 76);
            for (int i = 0; i < s.n; ++i) {
                const int e = s.at + i * 12;
                const int64_t a = static_cast<int32_t>(F(e + 8) * 128.0f);
                gsReg(::kernel::gsp1::R_RGBAQ, (static_cast<uint64_t>(a) << ::kernel::gsp1::RGBAQ_A_SHIFT) | kQ1);
                gsReg(::kernel::gsp1::R_XYZF2, xyz(F(e + 0), F(e + 4)));
            }
            gsRegEnd();
        }

        // Body: a fan from the centre over the 32 arc points, closed on the first.
        gsRegBegin();
        D(640) = wObj->bgColorRG;
        gsReg(::kernel::gsp1::R_PRIM, 77);
        D(648) = wObj->bgColorBA;
        const float af = u2f(W(652)) * fadeAlpha;
        uint32_t alphaWord;
        if (2147483648.0f <= af)
            alphaWord = static_cast<uint32_t>(static_cast<int32_t>(af - 2147483648.0f)) | 0x80000000u;
        else
            alphaWord = static_cast<uint32_t>(static_cast<int32_t>(af));
        W(652) = alphaWord;
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(640));
        gsReg(::kernel::gsp1::R_XYZF2, xyz(F(0), F(4)));
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 8; ++j)
                gsReg(::kernel::gsp1::R_XYZF2, xyz(F(16 + k * 128 + j * 16), F(20 + k * 128 + j * 16)));
        gsReg(::kernel::gsp1::R_XYZF2, xyz(F(16), F(20)));
        gsRegEnd();
    }

    if (wObj->hasTitleBar != 0) {
        // Title bar colour sp+624 and the button colour sp+640, both (128, 64, 32, 127) scaled.
        std::memcpy(sp + 624, ps2ptr<uint8_t>(cell::manager::windowTitleRgba), 16);
        std::memcpy(sp + 640, ps2ptr<uint8_t>(cell::manager::windowTitleRgba), 16);
        W(636) = static_cast<uint32_t>(static_cast<int32_t>(u2f(W(636)) * fadeAlpha));
        W(652) = static_cast<uint32_t>(static_cast<int32_t>(u2f(W(652)) * fadeAlpha));
        gsRegBegin();
        gsReg(::kernel::gsp1::R_PRIM, 77);
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(624));
        if ((static_cast<uint32_t>(wObj->collapsed) & 1) != 0) {
            for (int k = 0; k < 4; ++k)
                for (int j = 0; j < 8; ++j)
                    gsReg(::kernel::gsp1::R_XYZF2, xyz(F(16 + k * 128 + j * 16), F(20 + k * 128 + j * 16)));
        } else {
            // 20 points (x, y) at sp+816, copied to sp+656: the top two arcs and a 12-unit band.
            F(816) = (F(272) + F(512)) * 0.5f;
            F(820) = (F(276) + F(516)) * 0.5f;
            F(824) = F(272);
            F(828) = F(276) + 12.0f;
            for (int i = 0; i < 16; ++i) {
                F(832 + i * 8) = F(272 + i * 16);
                F(836 + i * 8) = F(276 + i * 16);
            }
            F(960) = F(512);
            F(964) = F(516) + 12.0f;
            F(968) = F(272);
            F(972) = F(276) + 12.0f;
            std::memcpy(sp + 656, sp + 816, 160);
            for (int i = 0; i < 20; ++i)
                gsReg(::kernel::gsp1::R_XYZF2, xyz(F(656 + i * 8), F(660 + i * 8)));
        }
        gsRegEnd();

        // The button box at win+0x2A4 (x, y, w, h): filled, then a white cross or a white bar.
        const float bx = wObj->closeButtonRect[0], by = wObj->closeButtonRect[1], bw = wObj->closeButtonRect[2],
                    bh = wObj->closeButtonRect[3];
        const uint64_t white = (static_cast<uint64_t>(W(652)) << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                               ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull);
        if (wObj->hasCloseButton != 0) {
            gsRegBegin();
            gsDrawFilledQuad(&wObj->closeButtonRect[0], static_cast<uint32_t>(zIndex + 1), &W(640));
            gsReg(::kernel::gsp1::R_PRIM, 137);
            gsReg(::kernel::gsp1::R_RGBAQ, white);
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx, by));
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx + bw, by + bh));
            gsReg(::kernel::gsp1::R_PRIM, 137);
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx + bw, by));
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx, by + bh));
            gsRegEnd();
        }
        if (wObj->hasMinimizeButton != 0) {
            // Faithful: retail 0x402D94D8 draws the bar in closeButtonRect too, not minimizeButtonRect.
            gsRegBegin();
            gsDrawFilledQuad(&wObj->closeButtonRect[0], static_cast<uint32_t>(zIndex + 1), &W(640));
            gsReg(::kernel::gsp1::R_PRIM, 137);
            gsReg(::kernel::gsp1::R_RGBAQ, white);
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx, by));
            gsReg(::kernel::gsp1::R_XYZF2, xyz(bx + bw, by));
            gsRegEnd();
        }
    }

    // Outline: mode 0 always, mode 2 only while focused (bit 3); grey, or win+0x220 when active (bit 2).
    const uint32_t mode = wObj->outlineMode;
    const uint64_t flags = wObj->flags;
    if (mode == 0 || (mode == 2 && ((flags >> 3) & 1) != 0)) {
        std::memcpy(sp + 624, ps2ptr<uint8_t>(cell::manager::windowBodyRgba), 16);
        if (((flags >> 2) & 1) != 0)
            std::memcpy(sp + 624, wObj->outlineRgba, 16);
        W(636) = static_cast<uint32_t>(static_cast<int32_t>(u2f(W(636)) * fadeAlpha));
        gsRegBegin();
        gsReg(::kernel::gsp1::R_PRIM, 138);
        gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(624));
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 8; ++j)
                gsReg(::kernel::gsp1::R_XYZF2, xyz(F(16 + k * 128 + j * 16), F(20 + k * 128 + j * 16)));
        gsReg(::kernel::gsp1::R_XYZF2, xyz(F(16), F(20)));
        gsRegEnd();
    }

    windowDrawTitle(w);

    // The fade-in clock: anim+0x10 = min((now - anim+0x0C) * 4, 0.99).
    const float t = (nowSeconds - ps2ptr<::manager::WindowHandle>(anim)->createTime) * 4.0f;
    ps2ptr<::manager::WindowHandle>(anim)->fadeIn = t;
    if (0.99f < t)
        ps2ptr<::manager::WindowHandle>(anim)->fadeIn = 0.99f;

    gsRegBegin();
    gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
    gsReg(::kernel::gsp1::R_CLAMP_1, 0);
    gsRegEnd();
}

}  // namespace manager
