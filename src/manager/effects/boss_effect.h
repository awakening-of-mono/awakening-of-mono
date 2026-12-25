#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

inline void glVertex2f(float x, float y);  // MANAGER 0x40212A78

// Exact port of bossDeathEffectEnd (RETAIL MANAGER 0x4020AB78)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020A858 -- buffer descriptors built from the GS getters (as bossDeathEffectBegin), retail colour cells, display FRAME_1 at getDrawBufferAddressFBP
// UPGRADED: mods -- bossDeathEffectEnd is hookable
inline void bossDeathEffectEnd() {
    AOM_MOD_HOOK(bossDeathEffectEnd);
    int32_t d[42];  // 4020abb0..ae18, the same six descriptors as bossDeathEffectBegin
    {
        const int32_t wh = ::kernel::getDrawScreenWidth() * ::kernel::getDrawScreenHeight();
        const int32_t fbs = ::kernel::getFrameBufferSize();
        const int32_t sizes[4][3] = {{8, 256, 0}, {7, 128, 32}, {6, 64, 40}, {6, 64, 42}};
        d[0] = 0;
        d[1] = ::kernel::getDrawBufferAddressFBP();
        d[2] = ::kernel::getDrawBufferAddressTBP();
        d[3] = 9;
        d[4] = 9;
        d[5] = ::kernel::getDrawScreenWidth();
        d[6] = ::kernel::getDrawScreenHeight();
        d[7] = 0;
        d[8] = fbs >> 11;
        d[9] = fbs >> 6;
        d[10] = 9;
        d[11] = 9;
        d[12] = ::kernel::getDrawScreenWidth();
        d[13] = ::kernel::getDrawScreenHeight();
        for (int32_t k = 0; k < 4; ++k) {
            int32_t* const e = d + 14 + 7 * k;
            e[0] = 0;
            e[1] = (fbs >> 11) + (wh >> 11) + sizes[k][2];
            e[2] = (fbs >> 6) + (wh >> 6) + (sizes[k][2] << 5);
            e[3] = sizes[k][0];
            e[4] = sizes[k][0];
            e[5] = sizes[k][1];
            e[6] = sizes[k][1];
        }
    }
    int* const shadowEffect = &shadowEffectFlag();
    int* const effectFlags = &bossEffectFlags();
    if (*effectFlags != 0) {
        ::kernel::iosDlPushLayer(8);
        ::kernel::gsRegBegin();
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
        ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

        const int32_t* const fbo = FBOfs();
        const int32_t* const clear =
            ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::bossEffectClearRGBA));
        const int32_t* const white =
            ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::bossEffectWhiteRGBA));
        const int32_t* const level = &bossEffectBlurLevel();
        const int32_t* const d0 = d + 7;
        const int32_t* const d1 = d + 14;
        const int32_t* const d2 = d + 21;
        const int32_t* const d3 = d + 28;
        const int32_t* const d4 = d + 35;

        // Target t from source s, one sprite, the offsets (ox, oy) FBOfs +0/+4 going down and
        // +8/+0xC going up.
        auto pass = [&](const int32_t* t, const int32_t* s, int32_t ox, int32_t oy) {
            const int32_t uv[4] = {ox, oy, s[5] << 4, s[6] << 4};
            const int32_t rect[4] = {ox - t[5] * 8, oy - t[6] * 8, t[5] << 4, t[6] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(t[1] | (((t[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                         << ::kernel::gsp1::FRAME_FBW_SHIFT)) |
                                (static_cast<int64_t>(t[0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));  // FRAME_1
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                            static_cast<int64_t>((2048 - t[5] / 2) << 4) |
                                (static_cast<int64_t>((2048 - t[6] / 2) << 4)
                                 << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(t[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(t[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // SCISSOR_1
            if (clear != nullptr)
                ::kernel::spriteNoTexFast(-t[5] * 8, -t[6] * 8, t[5] << 4, t[6] << 4, 0xFFFFFF, clear, 0);
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(s[2]) | (static_cast<int64_t>(1) << ::kernel::gsp1::TEX0_TCC_SHIFT) |
                                (static_cast<int64_t>(s[3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(s[0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                ((static_cast<int64_t>(s[5]) >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                (static_cast<int64_t>(s[4]) << ::kernel::gsp1::TEX0_TH_SHIFT));  // TEX0_1
            ::kernel::spriteTexFast(rect[0], rect[1], rect[2], rect[3], 0xFFFFFF, uv, white, 0);
        };

        pass(d1, d0, fbo[0], fbo[1]);
        if (0 < *level) {
            pass(d2, d1, fbo[0], fbo[1]);
            if (2 <= *level) {
                pass(d3, d2, fbo[0], fbo[1]);
                if (3 <= *level) {
                    int32_t n = *level + 1;
                    if (0 < n) {
                        do {
                            pass(d4, d3, fbo[0], fbo[1]);
                            pass(d3, d4, fbo[2], fbo[3]);
                        } while (--n != 0);
                    }
                }
                pass(d2, d3, fbo[2], fbo[3]);
            }
            pass(d1, d2, fbo[2], fbo[3]);
        }

        // Back to the display buffer, then d0 and d1 blended over it (prim ABE).
        const int32_t* const dm = d;
        const int32_t* const tint = &bossEffectColorR();
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) |
                            (static_cast<int64_t>((dm[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));  // FRAME_1, 4020bad8
        ::kernel::gsReg(
            ::kernel::gsp1::R_XYOFFSET_1,
            static_cast<int64_t>((2048 - dm[5] / 2) << 4) |
                (static_cast<int64_t>((2048 - dm[6] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(dm[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(dm[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // SCISSOR_1
        auto blend = [&](const int32_t* s, int32_t alpha) {
            const int32_t uv[4] = {fbo[2], fbo[3], s[5] << 4, s[6] << 4};
            const int32_t rect[4] = {fbo[2] - dm[5] * 8, fbo[3] - dm[6] * 8, dm[5] << 4, dm[6] << 4};
            const int32_t rgba[4] = {tint[0], tint[1], tint[2], alpha};
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(s[2]) | (static_cast<int64_t>(1) << ::kernel::gsp1::TEX0_TCC_SHIFT) |
                                (static_cast<int64_t>(s[3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                ((static_cast<int64_t>(s[5]) >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                (static_cast<int64_t>(s[4]) << ::kernel::gsp1::TEX0_TH_SHIFT));  // TEX0_1, no PSM
            ::kernel::spriteTexFast(rect[0], rect[1], rect[2], rect[3], 0xFFFFFF, uv, rgba, 1);
        };
        const int32_t outlineLevel = bossEffectOutLine();
        if (outlineLevel != 0)
            blend(d0, outlineLevel);
        const int32_t blendLevel = bossEffectBlendRatio();
        if (blendLevel != 0)
            blend(d1, blendLevel);
        ::kernel::gsRegEnd();
        texResetVRAMRequest(0);
        ::kernel::iosSetRootDC();
        ::kernel::iosDlPopLayer();
    }
    if (*shadowEffect != 0) {
        *shadowEffect = 0;
        *effectFlags |= 2;
    } else {
        *effectFlags &= 1;
    }
}

// Exact port of setShadowEffect (RETAIL MANAGER 0x4020BF00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B9C0 -- retail cell 0x40319834
// UPGRADED: mods -- setShadowEffect is hookable
inline void setShadowEffect() {
    AOM_MOD_HOOK(setShadowEffect);
    shadowEffectFlag() = 1;
}

// Exact port of endBossDeathEffect (RETAIL MANAGER 0x4020BF10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B9D0 -- clears only bit 0 of the flag word (0x40319830) and zeroes +0x5B8
// UPGRADED: mods -- endBossDeathEffect is hookable
inline void endBossDeathEffect() {
    AOM_MOD_HOOK(endBossDeathEffect);
    reinterpret_cast<int32_t&>(bossDeathEffectRamp()) = 0;  // 4020bf24
    bossEffectFlags() &= -2;                                // 4020bf28 / bf30
}

// Exact port of getBgAntiLevel (RETAIL MANAGER 0x4020A120)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020a0d0 -- retail cell 0x403197F0
// UPGRADED: mods -- getBgAntiLevel is hookable
inline int* getBgAntiLevel() {
    AOM_MOD_HOOK(getBgAntiLevel);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::bgAntiLevel));
}

// Exact port of getNowBossEffect (RETAIL MANAGER 0x4020BE40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B908 -- retail cell 0x40319830
// UPGRADED: mods -- getNowBossEffect is hookable
inline int getNowBossEffect() {
    AOM_MOD_HOOK(getNowBossEffect);
    return bossEffectFlags();
}

// Exact port of getBossEffectBlurLevel (RETAIL MANAGER 0x4020BF38)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B9E0 -- retail cell 0x40319840
// UPGRADED: mods -- getBossEffectBlurLevel is hookable
inline float* getBossEffectBlurLevel() {
    AOM_MOD_HOOK(getBossEffectBlurLevel);
    return reinterpret_cast<float*>(&bossEffectBlurLevel());
}

// Exact port of getBossEffectColorR (RETAIL MANAGER 0x4020BF48)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B9F0 -- retail cell 0x40319850
// UPGRADED: mods -- getBossEffectColorR is hookable
inline float* getBossEffectColorR() {
    AOM_MOD_HOOK(getBossEffectColorR);
    return reinterpret_cast<float*>(&bossEffectColorR());
}

// Exact port of getBossEffectColorG (RETAIL MANAGER 0x4020BF58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BA00 -- retail cell 0x40319854
// UPGRADED: mods -- getBossEffectColorG is hookable
inline float* getBossEffectColorG() {
    AOM_MOD_HOOK(getBossEffectColorG);
    return reinterpret_cast<float*>(&bossEffectColorG());
}

// Exact port of getBossEffectColorB (RETAIL MANAGER 0x4020BF68)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BA10 -- retail cell 0x40319858
// UPGRADED: mods -- getBossEffectColorB is hookable
inline float* getBossEffectColorB() {
    AOM_MOD_HOOK(getBossEffectColorB);
    return reinterpret_cast<float*>(&bossEffectColorB());
}

// Exact port of getBossEffectBlendRatio (RETAIL MANAGER 0x4020BF78)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BA20 -- retail cell 0x40319860
// UPGRADED: mods -- getBossEffectBlendRatio is hookable
inline float* getBossEffectBlendRatio() {
    AOM_MOD_HOOK(getBossEffectBlendRatio);
    return reinterpret_cast<float*>(&bossEffectBlendRatio());
}

// Exact port of getBossEffectOutLine (RETAIL MANAGER 0x4020BF88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BA30 -- retail cell 0x40319864
// UPGRADED: mods -- getBossEffectOutLine is hookable
inline int* getBossEffectOutLine() {
    AOM_MOD_HOOK(getBossEffectOutLine);
    return &bossEffectOutLine();
}

// Exact port of getDepthOfFieldSw (RETAIL MANAGER 0x4020CEC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020C938 -- retail cell 0x40319870
// UPGRADED: mods -- getDepthOfFieldSw is hookable
inline int* getDepthOfFieldSw() {
    AOM_MOD_HOOK(getDepthOfFieldSw);
    return &depthOfFieldSw();
}

// Exact port of getDepthOfFieldLevel (RETAIL MANAGER 0x4020CED8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020C948 -- retail cell 0x40319874
// UPGRADED: mods -- getDepthOfFieldLevel is hookable
inline float* getDepthOfFieldLevel() {
    AOM_MOD_HOOK(getDepthOfFieldLevel);
    return reinterpret_cast<float*>(&depthOfFieldLevel());
}

// Exact port of getDepthOfFieldPlanes (RETAIL MANAGER 0x4020CEE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020C958 -- retail cell 0x40319878
// UPGRADED: mods -- getDepthOfFieldPlanes is hookable
inline int* getDepthOfFieldPlanes() {
    AOM_MOD_HOOK(getDepthOfFieldPlanes);
    return &depthOfFieldPlanes();
}

// Exact port of getDepthOfFieldNearZ (RETAIL MANAGER 0x4020CEF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020C968 -- retail cell 0x4031987C
// UPGRADED: mods -- getDepthOfFieldNearZ is hookable
inline float* getDepthOfFieldNearZ() {
    AOM_MOD_HOOK(getDepthOfFieldNearZ);
    return &depthOfFieldNearZ();
}

// Exact port of bossDeathEffectBegin (RETAIL MANAGER 0x4020A378)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020A310 -- buffer descriptors built from the GS getters, ramp step from setBossDeathEffect's float, no setBossEffectTexture
// UPGRADED: mods -- bossDeathEffectBegin is hookable
// d: six 7-word GS buffer descriptors {psm, fbp, tbp, tw, th, w, h} (draw buffer, frame buffer,
// 256, 128, 64, 64), built at sp+176 (4020a3c0..a5e4) and copied to sp+0.
inline void bossDeathEffectBegin(float rate) {
    AOM_MOD_HOOK(bossDeathEffectBegin, rate);
    int32_t d[42];
    {
        const int32_t wh = ::kernel::getDrawScreenWidth() * ::kernel::getDrawScreenHeight();
        const int32_t fbs = ::kernel::getFrameBufferSize();
        const int32_t sizes[4][3] = {{8, 256, 0}, {7, 128, 32}, {6, 64, 40}, {6, 64, 42}};
        d[0] = 0;
        d[1] = ::kernel::getDrawBufferAddressFBP();
        d[2] = ::kernel::getDrawBufferAddressTBP();
        d[3] = 9;
        d[4] = 9;
        d[5] = ::kernel::getDrawScreenWidth();
        d[6] = ::kernel::getDrawScreenHeight();
        d[7] = 0;
        d[8] = fbs >> 11;
        d[9] = fbs >> 6;
        d[10] = 9;
        d[11] = 9;
        d[12] = ::kernel::getDrawScreenWidth();
        d[13] = ::kernel::getDrawScreenHeight();
        for (int32_t k = 0; k < 4; ++k) {
            int32_t* const e = d + 14 + 7 * k;
            e[0] = 0;
            e[1] = (fbs >> 11) + (wh >> 11) + sizes[k][2];       // +32 / +40 / +42 past the 256 buffer
            e[2] = (fbs >> 6) + (wh >> 6) + (sizes[k][2] << 5);  // +1024 / +1280 / +1344
            e[3] = sizes[k][0];
            e[4] = sizes[k][0];
            e[5] = sizes[k][1];
            e[6] = sizes[k][1];
        }
    }
    const int32_t* const d0 = d + 7;

    int* const effectFlags = &bossEffectFlags();
    if (*effectFlags == 0)  // 4020a638
        return;
    ::kernel::iosDlPushLayer(8);                                                                             // 4020a640
    texResetVRAMRequest((::kernel::getDrawScreenWidth() * ::kernel::getDrawScreenHeight() + 0x15000) >> 6);  // 4020a668
    if ((*effectFlags & 1) != 0) {
        float* const ramp = &bossDeathEffectRamp();
        if (0.0f < rate)                                // 4020a684
            *ramp += bossDeathEffectRampRate() * rate;  // 4020a6a0
        const float one = 1.0f;
        if (one <= *ramp)
            *ramp = one;  // 4020a6c0 bc1tl delay slot

        ::kernel::gsRegBegin();
        const int32_t fbp = ::kernel::getFrameBufferSizeFBP();
        const int32_t area = ::kernel::getDrawScreenWidth() * ::kernel::getDrawScreenHeight();
        const float kR = 256.0f;
        const float kPi = 0x1.921fb4p+1f;  // 0x40490FDA, one ulp below pi
        const float kStep = 0.0625f;
        ::kernel::gsReg(
            ::kernel::gsp1::R_FRAME_1,
            static_cast<int64_t>((fbp + (area >> 11)) | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT)));  // FRAME_1, 4020a720
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
        int32_t rect[4];
        std::memcpy(rect, reinterpret_cast<const void*>(&bossDeathEffectRect()),
                    16);  // sect-10
        int32_t black[4];
        std::memset(black, 0, 16);
        ::kernel::spriteNoTexFast(rect[0], rect[1], rect[2], rect[3], 0xFFFFFF, black, 1);
        ::kernel::gsRegEnd();

        ::glDisable(2);
        glBegin(6);
        float edge[4];
        std::memset(edge, 0, 16);
        edge[3] = one;  // 4020a800, delay slot of the memset below
        float centre[4];
        std::memset(centre, 0, 16);
        const float* const pos = &bossDeathEffectPos();
        const float cy = pos[1] * kR - 128.0f;
        const float cx = pos[0] * kR - 128.0f;
        centre[3] = one;
        ::glColor4fv(centre);
        glVertex2f(cx, cy);
        ::glColor4fv(edge);
        for (int32_t i = 0; i < 16; ++i) {
            float a = static_cast<float>(i);
            a = a * kPi;
            a = a + a;
            a = a * kStep;
            float s = ::kernel::iosGetSinf(a);
            float c = ::kernel::iosGetCosf(a);
            c = c * kR;
            s = s * kR;
            c = c * *ramp;
            s = s * *ramp;
            glVertex2f(cx + c, cy + s);
        }
        float c = ::kernel::iosGetCosf(0.0f) * kR;
        c = c * *ramp;
        float s = ::kernel::iosGetSinf(0.0f) * kR;
        s = s * *ramp;
        glVertex2f(cx + c, cy + s);
        ::glEnd();
        ::glEnable(2);
    }

    ::kernel::gsRegBegin();
    for (int32_t ctx = 0; ctx < 2; ++ctx) {  // FRAME/XYOFFSET/SCISSOR _1 then _2 (4020a904..aa40)
        const int32_t fbs = ::kernel::getFrameBufferSize();
        const int32_t w = ::kernel::getDrawScreenWidth();
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1 + ctx,
                        static_cast<int64_t>((fbs >> 11) | (((w >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                            << ::kernel::gsp1::FRAME_FBW_SHIFT)));  // FRAME_n
        const int32_t sw = ::kernel::getDrawScreenWidth(), sh = ::kernel::getDrawScreenHeight();
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1 + ctx,
                        static_cast<int64_t>((2048 - sw / 2) << 4) |
                            (static_cast<int64_t>((2048 - sh / 2) << 4) << 32));  // XYOFFSET_n
        const int32_t cw = ::kernel::getDrawScreenWidth(), ch = ::kernel::getDrawScreenHeight();
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1 + ctx,
                        (static_cast<int64_t>(cw - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(ch - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // SCISSOR_n
    }
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    const int32_t* const clear =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::bossEffectBeginClearRGBA));
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(
                        d0[1] | (((d0[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK) << ::kernel::gsp1::FRAME_FBW_SHIFT)) |
                        (static_cast<int64_t>(d0[0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));  // FRAME_1
    ::kernel::gsReg(
        ::kernel::gsp1::R_XYOFFSET_1,
        static_cast<int64_t>((2048 - d0[5] / 2) << 4) |
            (static_cast<int64_t>((2048 - d0[6] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(d0[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(d0[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // SCISSOR_1
    if (clear != nullptr)  // 4020aaf0: the cell's address, never 0
        ::kernel::spriteNoTexFast(-d0[5] * 8, -d0[6] * 8, d0[5] << 4, d0[6] << 4, 0xFFFFFF, clear, 0);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of depthOfField (RETAIL MANAGER 0x4020C220)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BCC8 -- descriptors from the GS getters (draw buffer and frame-buffer offsets), blit colour at 0x40319880; camera context offsets
// UPGRADED: mods -- depthOfField is hookable
inline void depthOfField() {
    AOM_MOD_HOOK(depthOfField);
    // 4020c244..c3bc: four 7-word GS buffer descriptors {psm, fbp, tbp, tw, th, w, h} -- the draw
    // buffer, then 256, 128 and 64 squares past the frame buffer -- built at sp+112, copied to sp+0.
    int32_t src[28];
    {
        const int32_t wh = ::kernel::getDrawScreenWidth() * ::kernel::getDrawScreenHeight();
        const int32_t fbp = ::kernel::getFrameBufferSizeFBP();
        const int32_t tbp = ::kernel::getFrameBufferSizeTBP();
        const int32_t sizes[3][3] = {{8, 256, 0}, {7, 128, 32}, {6, 64, 40}};
        src[0] = 0;
        src[1] = ::kernel::getDrawBufferAddressFBP();
        src[2] = ::kernel::getDrawBufferAddressTBP();
        src[3] = 9;
        src[4] = 9;
        src[5] = ::kernel::getDrawScreenWidth();
        src[6] = ::kernel::getDrawScreenHeight();
        for (int32_t k = 0; k < 3; ++k) {
            int32_t* const e = src + 7 + 7 * k;
            e[0] = 0;
            e[1] = fbp + (wh >> 11) + sizes[k][2];
            e[2] = tbp + (wh >> 6) + (sizes[k][2] << 5);
            e[3] = sizes[k][0];
            e[4] = sizes[k][0];
            e[5] = sizes[k][1];
            e[6] = sizes[k][1];
        }
    }

    // copied to sp+0 before sp+112.. is reused as sprite scratch: a 32-byte
    // `ld`/`sd` loop bounded by `bne v0,v1` (v1 = sp+208, so three iterations = 96 bytes), then
    // an unaligned 16-byte `ldl`/`ldr` tail. 112 bytes = all four descriptors.
    int32_t desc[28];
    for (int32_t i = 0; i < 24; ++i) {
        desc[i] = src[i];
    }
    for (int32_t i = 24; i < 28; ++i) {
        desc[i] = src[i];
    }

    if (*::manager::getDepthOfFieldSw() == 0) {
        return;
    }

    // project (0, 0, nearZ, 1) through the camera matrix at
    // cameraContext + 0x4A0 (clip x screen) and perspective-divide to get the fixed-point plane depth.
    // The cell is an INT converted with `cvt.s.w`; see the getter-type note above.
    float v[4];
    v[0] = 0.0f;                // sp+128
    v[1] = 0.0f;                // sp+132
    v[2] = static_cast<float>(  // lwc1 + cvt.s.w
        *reinterpret_cast<const int32_t*>(::manager::getDepthOfFieldNearZ()));
    v[3] = 1.0f;  // (lui 0x3f80)

    {
        const float* const m = iosgluGetCameraContext()->matrix4A0;
        float r[4];
        for (int32_t k = 0; k < 4; ++k) {
            r[k] = m[k] * v[0] + m[4 + k] * v[1] + m[8 + k] * v[2] + m[12 + k] * v[3];
        }
        v[0] = r[0];
        v[1] = r[1];
        v[2] = r[2];
        v[3] = r[3];  // sqc2 vf10,0(s1)
    }
    // div.s then cvt.w.s (round-toward-zero, the R5900 default).
    const int32_t nearZFixed = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(v[2], v[3]));

    ::kernel::iosDlPushLayer(20);
    ::kernel::gsRegBegin();

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x0080);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

    const int64_t kTexTCC = static_cast<int64_t>(0x8000) << 19;
    const int32_t* const blitRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::depthOfFieldBlitRGBA));
    const int32_t* const fbOfs = FBOfs();

    // -- blit 1: the frame buffer -> rec1 -------------------------------------------------
    {
        const int32_t uv[4] = {fbOfs[0], fbOfs[1],  // sp+128
                               desc[5] << 4, desc[6] << 4};
        const int32_t dst[4] = {fbOfs[0] - (desc[12] << 3), fbOfs[1] - (desc[13] << 3), desc[12] << 4, desc[13] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[8]) |
                            (static_cast<int64_t>((desc[12] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[7] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[12] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[13] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[12] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[13] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[2]) | kTexTCC |
                            (static_cast<int64_t>(desc[0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[4]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[5] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
    }

    // s2 = getDepthOfFieldLevel's cell, read as an INT.
    const int32_t* const dofLevel = reinterpret_cast<const int32_t*>(::manager::getDepthOfFieldLevel());

    if (*dofLevel > 0) {
        // -- blit 2: rec1 -> rec2 ---------------------------------------------------------
        {
            const int32_t uv[4] = {fbOfs[0], fbOfs[1],  // sp+176
                                   desc[12] << 4, desc[13] << 4};
            const int32_t dst[4] = {fbOfs[0] - (desc[19] << 3), fbOfs[1] - (desc[20] << 3), desc[19] << 4,
                                    desc[20] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[15]) |
                                (static_cast<int64_t>((desc[19] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                (static_cast<int64_t>(desc[14] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[19] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[20] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[19] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[20] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[9]) | kTexTCC |
                                (static_cast<int64_t>(desc[7]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[10]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[11]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[12] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
        }

        if (*dofLevel >= 2) {
            // -- blit 3: rec2 -> rec3 -----------------------------------------------------
            {
                const int32_t uv[4] = {fbOfs[0], fbOfs[1],  // sp+224
                                       desc[19] << 4, desc[20] << 4};
                const int32_t dst[4] = {fbOfs[0] - (desc[26] << 3), fbOfs[1] - (desc[27] << 3), desc[26] << 4,
                                        desc[27] << 4};
                ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                                static_cast<int64_t>(desc[22]) |
                                    (static_cast<int64_t>((desc[26] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                     << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                    (static_cast<int64_t>(desc[21] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[26] / 2) << 4) |
                                                                  (static_cast<int64_t>((2048 - desc[27] / 2) << 4)
                                                                   << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                                (static_cast<int64_t>(desc[26] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                    (static_cast<int64_t>(desc[27] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                                static_cast<int64_t>(desc[16]) | kTexTCC |
                                    (static_cast<int64_t>(desc[14]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                    (static_cast<int64_t>(desc[17]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                    (static_cast<int64_t>(desc[18]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                    (static_cast<int64_t>(desc[19] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
                ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
            }
            // -- blit 4: rec3 -> rec2, jittered by FBOfs[2]/FBOfs[3] ----------------------
            {
                const int32_t uv[4] = {fbOfs[2], fbOfs[3],  // sp+272
                                       desc[26] << 4, desc[27] << 4};
                const int32_t dst[4] = {fbOfs[2] - (desc[19] << 3), fbOfs[3] - (desc[20] << 3), desc[19] << 4,
                                        desc[20] << 4};
                ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                                static_cast<int64_t>(desc[15]) |
                                    (static_cast<int64_t>((desc[19] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                     << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                    (static_cast<int64_t>(desc[14] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[19] / 2) << 4) |
                                                                  (static_cast<int64_t>((2048 - desc[20] / 2) << 4)
                                                                   << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                                (static_cast<int64_t>(desc[19] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                    (static_cast<int64_t>(desc[20] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
                ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                                static_cast<int64_t>(desc[23]) | kTexTCC |
                                    (static_cast<int64_t>(desc[21]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                    (static_cast<int64_t>(desc[24]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                    (static_cast<int64_t>(desc[25]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                    (static_cast<int64_t>(desc[26] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
                ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
            }
        }

        {
            const int32_t uv[4] = {fbOfs[2], fbOfs[3],  // sp+224
                                   desc[19] << 4, desc[20] << 4};
            const int32_t dst[4] = {fbOfs[2] - (desc[12] << 3), fbOfs[3] - (desc[13] << 3), desc[12] << 4,
                                    desc[13] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[8]) |
                                (static_cast<int64_t>((desc[12] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                (static_cast<int64_t>(desc[7] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[12] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[13] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[12] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[13] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[16]) | kTexTCC |
                                (static_cast<int64_t>(desc[14]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[17]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[18]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[19] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
        }
    }

    // -- blit 6: composite rec1 back over the screen, `planes` times ----------------------
    const int32_t quad[4] = {-(desc[5] << 3), -(desc[6] << 3),  // sp+176
                             desc[5] << 4, desc[6] << 4};
    const int32_t compUV[4] = {0, 0,  // sp+192
                               desc[12] << 4, desc[13] << 4};

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);
    ::kernel::gsReg(
        ::kernel::gsp1::R_FRAME_1,
        static_cast<int64_t>(desc[1]) |
            (static_cast<int64_t>((desc[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK) << ::kernel::gsp1::FRAME_FBW_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - desc[5] / 2) << 4) |
                        (static_cast<int64_t>((2048 - desc[6] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(desc[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(desc[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
    // note this TEX0_1 ORs the CONSTANT 0x00100000 (PSM = 1) rather than a
    // descriptor psm field, unlike all five blits above.
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(desc[9]) | kTexTCC |
                        ((static_cast<int64_t>(desc[10]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                         (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT)) |
                        (static_cast<int64_t>(desc[11]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                        (static_cast<int64_t>(desc[12] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));

    int32_t compRGBA[4];
    int32_t i = 0;
    if (*::manager::getDepthOfFieldPlanes() > 0) {
        for (;;) {
            // The count is re-read at the TOP (and in the back-edge's delay slot) and again at
            // the BOTTOM -- both reloads are reproduced.
            const int32_t planes = *::manager::getDepthOfFieldPlanes();
            const int32_t next = i + 1;
            const int32_t z = nearZFixed >> (i & 31);  // srav (low 5 bits only)
            const int32_t step = 128 / planes;         // div s1,v0
            compRGBA[0] = 128;
            compRGBA[1] = 128;
            compRGBA[2] = 128;
            compRGBA[3] = step * next;
            ::kernel::spriteTexFast(quad[0], quad[1], quad[2], quad[3], z, compUV, compRGBA, 1);
            i = next;
            if (i >= *::manager::getDepthOfFieldPlanes()) {
                break;
            }
        }
    }

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);
    ::kernel::gsRegEnd();
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();
}

// Exact port of setBossDeathEffect (RETAIL MANAGER 0x4020BE50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020B918 -- takes a float (f12) stored at sect-6 +0x5BC; flag cells +0x5B0 / +0x5B8
// UPGRADED: mods -- setBossDeathEffect is hookable
// The two floats land at sect-13 +0 / +4 (0x4032AAC0). A negative int converts as unsigned: `srl`
// by 1 with the low bit or-ed back in, then doubled.
// UNRECOVERABLE: where the float sits among the arguments (GPR and FP pools are independent on
// PS2). CHOICE: last, after the two ints that a0/a1 carry.
inline void setBossDeathEffect(int param1, int param2, float param3) {
    AOM_MOD_HOOK(setBossDeathEffect, param1, param2, param3);
    float* const out = &bossDeathEffectPos();
    bossDeathEffectRampRate() = param3;                     // 4020be7c
    bossEffectFlags() |= 1;                                 // 4020be80
    reinterpret_cast<int32_t&>(bossDeathEffectRamp()) = 0;  // 4020be8c
    const uint32_t u1 = static_cast<uint32_t>(param1);
    const uint32_t u2 = static_cast<uint32_t>(param2);
    const float param1F = param1 < 0 ? static_cast<float>(static_cast<int32_t>((u1 >> 1) | (u1 & 1u))) * 2.0f
                                     : static_cast<float>(param1);
    out[0] = param1F * 0.000244140625f;  // 4020b98c
    const float param2F = param2 < 0 ? static_cast<float>(static_cast<int32_t>((u2 >> 1) | (u2 & 1u))) * 2.0f
                                     : static_cast<float>(param2);
    out[1] = param2F * 0.000244140625f;  // 4020b9bc
}

// Exact port of getZ (PREVIEW MANAGER 0x4020BC78):
// UPGRADED: mods -- getZ is hookable
inline void getZ(float* out, const void* vec, int32_t matrixAddr) {
    AOM_MOD_HOOK(getZ, out, vec, matrixAddr);
    const float* matrix = reinterpret_cast<const float*>(static_cast<intptr_t>(matrixAddr));
    vu0::vec4f v = vu0::load(vec);
    vu0::vec4f m0 = vu0::load(matrix + 0);
    vu0::vec4f m1 = vu0::load(matrix + 4);
    vu0::vec4f m2 = vu0::load(matrix + 8);
    vu0::vec4f m3 = vu0::load(matrix + 12);

    vu0::vec4f r = vu0::mat4_mul_vec4(m0, m1, m2, m3, {v.x, v.y, v.z, 1.0f});

    r.y = r.z;
    r.x = r.z;
    r.w = r.w + v.x - v.z;

    vu0::store(out, r);
}

// Exact port of clipByMinMaxCube (PREVIEW MANAGER 0x4020BAE0):
// UPGRADED: mods -- clipByMinMaxCube is hookable
inline uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner, const float* clipMatrix) {
    AOM_MOD_HOOK(clipByMinMaxCube, minCorner, maxCorner, clipMatrix);
    using namespace vu0;
    // Load min (vf1) and max (vf2) corners
    vec4f vf1 = load(minCorner);  // min
    vec4f vf2 = load(maxCorner);  // max

    // Load clip matrix rows
    vec4f vf4 = load(clipMatrix);
    vec4f vf5 = load(clipMatrix + 4);
    vec4f vf6 = load(clipMatrix + 8);
    vec4f vf7 = load(clipMatrix + 12);

    // Build 8 corners by combining min/max per component via vmove operations
    // The original uses selective vmove to construct corners from min/max
    // Corner ordering uses min/max per axis
    float corners[8][4];
    float mn[3] = {vf1.x, vf1.y, vf1.z};
    float mx[3] = {vf2.x, vf2.y, vf2.z};
    for (int i = 0; i < 8; i++) {
        corners[i][0] = (i & 1) ? mx[0] : mn[0];
        corners[i][1] = (i & 2) ? mx[1] : mn[1];
        corners[i][2] = (i & 4) ? mx[2] : mn[2];
        corners[i][3] = 1.0f;
    }

    // Test each corner: transform by clip matrix, vclipw, AND flags together
    uint32_t combinedFlags = 0x3f;
    for (int i = 0; i < 8; i++) {
        vec4f corner = load(corners[i]);
        // mat4*vec4: matrix * corner (with vf0.w=1 for homogeneous)
        vec4f acc2 = vmulbc_x(vf4, corner);
        acc2 = {acc2.x + vf5.x * corner.y, acc2.y + vf5.y * corner.y, acc2.z + vf5.z * corner.y,
                acc2.w + vf5.w * corner.y};
        acc2 = {acc2.x + vf6.x * corner.z, acc2.y + vf6.y * corner.z, acc2.z + vf6.z * corner.z,
                acc2.w + vf6.w * corner.z};
        vec4f result = {acc2.x + vf7.x * VF00.w, acc2.y + vf7.y * VF00.w, acc2.z + vf7.z * VF00.w,
                        acc2.w + vf7.w * VF00.w};

        // vclipw test
        uint32_t flags = 0;
        float w = std::fabs(result.w);
        if (result.x > w)
            flags |= ::vu0::CLIP_POS_X;
        if (result.x < -w)
            flags |= ::vu0::CLIP_NEG_X;
        if (result.y > w)
            flags |= ::vu0::CLIP_POS_Y;
        if (result.y < -w)
            flags |= ::vu0::CLIP_NEG_Y;
        if (result.z > w)
            flags |= ::vu0::CLIP_POS_Z;
        if (result.z < -w)
            flags |= ::vu0::CLIP_NEG_Z;

        combinedFlags &= flags;
        if (combinedFlags == 0)
            return 0;  // early out — at least one corner inside
    }
    return combinedFlags;
}

}  // namespace manager
