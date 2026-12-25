void texResetVRAMRequest(std::int32_t request);

// Exact port of reflectionEnd (RETAIL MANAGER 0x40220E00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021F9D8 -- display layer 15 (retail renumbered the layers)
// UPGRADED: mods -- reflectionEnd is hookable
inline void reflectionEnd() {
    AOM_MOD_HOOK(reflectionEnd);
    ::kernel::iosDlPushLayer(15);
    texResetVRAMRequest(0);     // 4006f9e8  jal 0x4022ca08, delay `daddu a0,zero,zero`
    ::kernel::iosSetRootDC();   // 4006f9f0  jal 0x400122f8, delay NOP -- no argument
    ::kernel::iosDlPopLayer();  // 4006f9fc  j   0x400128d0  TAIL CALL
}

// Exact port of getRefBlurLevel (PREVIEW MANAGER 0x4021FA08)
// UPGRADED: mods -- getRefBlurLevel is hookable
inline int* getRefBlurLevel() {
    AOM_MOD_HOOK(getRefBlurLevel);
    return &::refBlurLevel();
}

// Exact port of reflectionBegin (RETAIL MANAGER 0x4021FD00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021E6F8 -- layers 12/14/15, VRAM from the GS getters, wave-band cells at 0x403259B0/C0
// UPGRADED: mods -- reflectionBegin is hookable
inline void reflectionBegin(float fsEffectParam) {
    AOM_MOD_HOOK(reflectionBegin, fsEffectParam);
    const int32_t screenW = ::kernel::getDrawScreenWidth();   // sp+336
    const int32_t screenH = ::kernel::getDrawScreenHeight();  // sp+340
    const int32_t fbwField = screenW >> 6;                    // sp+352
    const int32_t maxX = screenW - 1;                         // sp+376
    const int32_t maxY = screenH - 1;                         // sp+384
    const int64_t kQOne = static_cast<int64_t>(0xfe00) << 46;

    ::kernel::iosDlPushLayer(12);
    texResetVRAMRequest(3072);
    ::kernel::gsRegBegin();

    // Both contexts on the 256x256 reflection target (ZBP = frame-buffer end + 32), cleared by one
    // sprite in the root DC's background colour.
    for (int32_t ctx = 0; ctx < 2; ++ctx) {
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1 + ctx, static_cast<int64_t>(::kernel::getFrameBufferSizeFBP()) |
                                                             (4 << ::kernel::gsp1::FRAME_FBW_SHIFT));  // FRAME_n
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1 + ctx,
                        (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);  // XYOFFSET_n
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1 + ctx, 0x00FF000000FF0000LL);                        // SCISSOR_n
        ::kernel::gsReg(::kernel::gsp1::R_ZBUF_1 + ctx, static_cast<int64_t>(::kernel::getFrameBufferSizeFBP() + 32) |
                                                            (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1 + ctx, 0x00030000);  // TEST_n
        ::kernel::gsReg(::kernel::gsp1::R_PRIM, 6);                   // PRIM = SPRITE
        const int32_t dcR = ::kernel::iosGetRootDC();
        const int32_t dcB = ::kernel::iosGetRootDC();
        const int32_t dcG = ::kernel::iosGetRootDC();
        const int64_t r = ::kernel::ps2mem::ps2ptr<const ::kernel::IosDC>(static_cast<uint32_t>(dcR))->clearR;
        const int64_t g = ::kernel::ps2mem::ps2ptr<const ::kernel::IosDC>(static_cast<uint32_t>(dcG))->clearG;
        const int64_t b = ::kernel::ps2mem::ps2ptr<const ::kernel::IosDC>(static_cast<uint32_t>(dcB))->clearB;
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, r | (g << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                                                     (b << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                                                     (0x80LL << ::kernel::gsp1::RGBAQ_A_SHIFT) | kQOne);
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, -2048);
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, 0x08000800);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1 + ctx, 0x0005000D);  // TEST_n
    }
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_2, 0x0005100D);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_2, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();

    // Layer 14: both contexts back on the draw buffer, the reflection target as TEX0.
    ::kernel::iosDlPushLayer(14);
    ::kernel::gsRegBegin();
    const int64_t fbw = static_cast<int64_t>(fbwField & ::kernel::gsp1::FRAME_FBW_MASK)
                        << ::kernel::gsp1::FRAME_FBW_SHIFT;
    const int64_t offsetReal =
        static_cast<int64_t>((2048 - screenW / 2) << 4) | (static_cast<int64_t>((2048 - screenH / 2) << 4) << 32);
    const int64_t scissorReal = (static_cast<int64_t>(maxX) << 16) | (static_cast<int64_t>(maxY) << 48);
    for (int32_t ctx = 0; ctx < 2; ++ctx) {
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1 + ctx,
                        static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) | fbw);  // FRAME_n
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1 + ctx, offsetReal);                   // XYOFFSET_n
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1 + ctx, scissorReal);                   // SCISSOR_n
        ::kernel::gsReg(::kernel::gsp1::R_ZBUF_1 + ctx, static_cast<int64_t>(::kernel::getZBufferAddressFBP()) |
                                                            (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT));
    }
    const int64_t kTex0Hi = static_cast<int64_t>(0x8800) << 18;
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP()) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) | kTex0Hi);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_2, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP()) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) | kTex0Hi);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1,
                    (static_cast<int64_t>(-50) << ::kernel::gsp1::TEX1_K_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR << ::kernel::gsp1::TEX1_MMAG_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR_MIPMAP_LINEAR << ::kernel::gsp1::TEX1_MMIN_SHIFT) |
                        (1 << ::kernel::gsp1::TEX1_MTBA_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_2,
                    (static_cast<int64_t>(-50) << ::kernel::gsp1::TEX1_K_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR << ::kernel::gsp1::TEX1_MMAG_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR_MIPMAP_LINEAR << ::kernel::gsp1::TEX1_MMIN_SHIFT) |
                        (1 << ::kernel::gsp1::TEX1_MTBA_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_2, 0x00051001);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();

    // Layer 15: the blur pyramid. Five {psm, fbp, tbp, tw, th, w, h} records past the frame buffer.
    ::kernel::iosDlPushLayer(15);
    ::kernel::gsRegBegin();
    int32_t src[35];
    {
        const int32_t recs[5][4] = {
            {0, 8, 256, 0}, {32, 9, 512, 1024}, {0, 8, 256, 0}, {32, 7, 128, 1024}, {0, 6, 64, 0}};
        for (int32_t k = 0; k < 5; ++k) {
            int32_t* const e = src + 7 * k;
            e[0] = 0;
            e[1] = ::kernel::getFrameBufferSizeFBP() + recs[k][0];
            e[2] = ::kernel::getFrameBufferSizeTBP() + recs[k][3];
            e[3] = recs[k][1];
            e[4] = recs[k][1];
            e[5] = recs[k][2];
            e[6] = recs[k][2];
        }
    }
    int32_t desc[35];
    for (int32_t i = 0; i < 35; ++i) {
        desc[i] = src[i];
    }

    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

    const int32_t* const fbOfs = FBOfs();
    const int32_t* const clearRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::reflectionClearRGBA));
    const int32_t* const blitRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::reflectionBlitRGBA));
    const int64_t kTexTCC = static_cast<int64_t>(0x8000) << 19;

    // One pass: clear record `to`, then sample record `from` into it, offset by fbOfs[j], fbOfs[j+1].
    auto blit = [&](int32_t from, int32_t to, int32_t j) {
        const int32_t* const f = desc + 7 * from;
        const int32_t* const t = desc + 7 * to;
        const int32_t uv[4] = {fbOfs[j], fbOfs[j + 1], f[5] << 4, f[6] << 4};
        const int32_t dst[4] = {fbOfs[j] - (t[5] << 3), fbOfs[j + 1] - (t[6] << 3), t[5] << 4, t[6] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(t[1]) |
                            (static_cast<int64_t>((t[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(t[0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));  // FRAME_1
        ::kernel::gsReg(
            ::kernel::gsp1::R_XYOFFSET_1,
            static_cast<int64_t>((2048 - t[5] / 2) << 4) |
                (static_cast<int64_t>((2048 - t[6] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(t[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(t[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // SCISSOR_1
        if (clearRGBA != nullptr)
            ::kernel::spriteNoTexFast((-t[5]) << 3, (-t[6]) << 3, t[5] << 4, t[6] << 4, 0x00FFFFFF, clearRGBA, 0);
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(f[2]) | kTexTCC |
                            (static_cast<int64_t>(f[0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(f[3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(f[4]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(f[5] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));  // TEX0_1
        ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
    };

    if (*getRefBlurLevel() > 0) {  // 0x4031F5A0
        blit(2, 3, 0);
        if (*getRefBlurLevel() >= 2) {
            blit(3, 4, 0);
            blit(4, 3, 2);
        }
        blit(3, 2, 2);
    }

    // Context 1 on the 256x256 target (frame-buffer end + 32), sampling the frame-buffer copy.
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getFrameBufferSizeFBP() + 32) |
                                                   (4 << ::kernel::gsp1::FRAME_FBW_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_ZBUF_1, static_cast<int64_t>(::kernel::getZBufferAddressFBP()) |
                                                  (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP()) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                  (static_cast<int64_t>(0x8804) << 18));  // TEX0_1
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

    // 0x3DCCCCCC is one ULP below 0.1f.
    float* const phase = &reflectionPhase();
    *phase += fsEffectParam * 0x1.999998p-4f;

    const int32_t* const bandRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::reflectionBandRgba));
    for (int32_t band = 0; band < 32; ++band) {
        // An INT (256 in the image) read with cvt.s.w, re-read every band.
        const float bandScale = static_cast<float>(reinterpret_cast<const int32_t&>(reflectionBandScale()));
        float angle = static_cast<float>(band) * 12.0f;
        angle = angle + *phase;
        angle = angle * 0x1.2D97C6p+6f;
        angle = angle + angle;
        angle = ::vu0::ps2_div(angle, bandScale);
        float amp = ::kernel::iosGetSinf(angle);
        amp = amp + 1.0f;
        float taper = static_cast<float>(band << 3);
        taper = ::vu0::ps2_div(taper, bandScale);
        amp = amp * 16.0f;
        taper = taper * 0x1.999998p-1f;
        taper = taper + 0x1.999998p-3f;
        amp = amp * taper;
        const int32_t shift = static_cast<int32_t>(amp);  // cvt.w.s

        int32_t uvY = 0;  // movz: kept at 0 unless band*128 >= 0
        if ((band << 7) >= 0)
            uvY = band << 7;
        const int32_t y = (band << 7) - 2048;

        for (int32_t col = 0; col < 4; ++col) {
            int32_t uvX = (col << 10) + shift;
            if (uvX < 0)  // movn
                uvX = 0;
            const int32_t uv[4] = {uvX, uvY, 1024, 128};
            const int32_t rgba[4] = {bandRGBA[0], bandRGBA[1], bandRGBA[2], bandRGBA[3]};
            ::kernel::spriteTexFast((col << 10) - 2048, y, 1024, 128, 0, uv, rgba, 1);
        }
    }

    // Both contexts back on the draw buffer; TEX0 = the waved reflection (frame-buffer end + 1024).
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) | fbw);
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, offsetReal);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, scissorReal);
    ::kernel::gsReg(::kernel::gsp1::R_ZBUF_1, static_cast<int64_t>(::kernel::getZBufferAddressFBP()) |
                                                  (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_2, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) | fbw);
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_2, offsetReal);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_2, scissorReal);
    ::kernel::gsReg(::kernel::gsp1::R_ZBUF_2, static_cast<int64_t>(::kernel::getZBufferAddressFBP()) |
                                                  (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT));
    const int64_t kTex0Back = static_cast<int64_t>(0x8804) << 18;
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP() + 1024) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) | kTex0Back);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_2, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP() + 1024) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) | kTex0Back);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1,
                    (static_cast<int64_t>(-50) << ::kernel::gsp1::TEX1_K_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR << ::kernel::gsp1::TEX1_MMAG_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR_MIPMAP_LINEAR << ::kernel::gsp1::TEX1_MMIN_SHIFT) |
                        (1 << ::kernel::gsp1::TEX1_MTBA_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_2,
                    (static_cast<int64_t>(-50) << ::kernel::gsp1::TEX1_K_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR << ::kernel::gsp1::TEX1_MMAG_SHIFT) |
                        (::kernel::gsp1::TEX1_LINEAR_MIPMAP_LINEAR << ::kernel::gsp1::TEX1_MMIN_SHIFT) |
                        (1 << ::kernel::gsp1::TEX1_MTBA_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_2, 0x00051001);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of refractionBegin (RETAIL MANAGER 0x40220E48)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021FA20 -- VRAM from the GS getters, PSMCT24 scratch TEX0, sprite colour at 0x403259D0
// UPGRADED: mods -- refractionBegin is hookable
inline void refractionBegin(float refractStrength) {
    AOM_MOD_HOOK(refractionBegin, refractStrength);
    const int32_t screenW = ::kernel::getDrawScreenWidth();
    const int32_t screenH = ::kernel::getDrawScreenHeight();

    // Stored in iosDlPushLayer's delay slot, so before the push.
    ::refractStrength() = refractStrength;
    ::kernel::iosDlPushLayer(19);
    ::kernel::gsRegBegin();

    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getFrameBufferSizeFBP()) | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000008000000080LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);

    int32_t spriteRGBA[4];
    std::memcpy(spriteRGBA, reinterpret_cast<const void*>(&refractionSpriteRgba()), 16);
    const int32_t uv[4] = {4, 4, screenW << 4, screenH << 4};

    // The draw buffer as TEX0, TBW = width / 64 (signed divide, the movn idiom).
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressTBP()) |
                        (static_cast<int64_t>(screenW / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                        (static_cast<int64_t>(0xCC82) << 19));
    ::kernel::spriteTexFast(-2048, -2048, 4096, 4096, 0x00FFFFFF, uv, spriteRGBA, 0);

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005000D);

    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(::kernel::getFrameBufferSizeTBP()) |
                                                  (4 << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                  (static_cast<int64_t>(0xC402) << 19));  // TEX0_1
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) |
                        (static_cast<int64_t>((screenW >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                         << ::kernel::gsp1::FRAME_FBW_SHIFT));  // FRAME_1
    ::kernel::gsReg(
        ::kernel::gsp1::R_XYOFFSET_1,
        static_cast<int64_t>((2048 - screenW / 2) << 4) |
            (static_cast<int64_t>((2048 - screenH / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(screenW - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(screenH - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

float getZFogNear();
int* getZFogScissorMargin();

inline void calculate_clip_matrix(float screenWidth, float screenHeight, float projDist, float nearZ, float farZ,
                                  float* outMatrix);

// Exact port of sendCameraFogPacket (RETAIL MANAGER 0x4021DE18), unnamed FUN_4021de18
// Name invented: not in the binary
// UPGRADED: terrain_far -- the background layer's near clip comes back in front of any cell inside it that has no chip drawn
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021CAA8 -- 19 qw packets with a screen-offset qw, retail layers, per-layer table, calculate_clip_matrix
// UPGRADED: mods -- sendCameraFogPacket is hookable
// Three VIF packets that unpack 19 qw to VU1 960..978 and MSCAL 2; each is chained to its layers and
// stored in the per-layer table modelResetLayer re-chains. The argument is *getSpecularity().
inline void sendCameraFogPacket(float specularity) {
    AOM_MOD_HOOK(sendCameraFogPacket, specularity);
    using ::kernel::Mat4;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t vifMscal = 0x14000002u;   // MSCAL 2
    const uint32_t vifStcycl = 0x01000101u;  // STCYCL 1,1
    const uint32_t vifUnpack = 0x6C1303C0u;  // UNPACK V4-32, 19 qw to 960
    const uint64_t dmaRet = 0x60000014u;     // DMA ret, QWC 20
    const uint32_t layerTableCell = cell::manager::modelLayerArray;

    CameraContext* const ctx = iosgluGetCameraContext();
    const CameraContext* const ctx2 = iosgluGetCameraContext();
    Mat4* const screen = reinterpret_cast<Mat4*>(ctx->matrix4A0);
    Mat4* const clip0 = reinterpret_cast<Mat4*>(ctx->scissorClipMatrix[0]);
    Mat4* const clip1 = reinterpret_cast<Mat4*>(ctx->scissorClipMatrix[1]);
    Mat4* const view = reinterpret_cast<Mat4*>(ctx->viewMatrix);
    Mat4* const screen256 = reinterpret_cast<Mat4*>(ctx->matrix520);

    auto copyMatrix = [](uint32_t dst, Mat4* src) {
        ::kernel::iosCopyMatrix(*reinterpret_cast<Mat4*>(ps2ptr<uint8_t>(dst)), *src);
    };
    auto buildPacket = [&](Mat4* a, Mat4* b, Mat4* c) {
        const float w = static_cast<float>(::kernel::getDrawScreenWidth());
        const float h = static_cast<float>(::kernel::getDrawScreenHeight());
        const uint32_t p = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(336));
        std::memcpy(ps2ptr<uint8_t>(p), &dmaRet, 8);
        *ps2ptr<uint32_t>(p + 0x08) = vifStcycl;
        *ps2ptr<uint32_t>(p + 0x0C) = vifUnpack;
        copyMatrix(p + 0x10, a);
        copyMatrix(p + 0x50, b);
        copyMatrix(p + 0x90, c);
        copyMatrix(p + 0xD0, view);
        *ps2ptr<float>(p + 0x110) = getFogFactor0();
        *ps2ptr<float>(p + 0x11C) = getFogFactor1();
        *ps2ptr<float>(p + 0x114) = specularity;
        *ps2ptr<float>(p + 0x118) = specularity;
        std::memcpy(ps2ptr<uint8_t>(p + 0x120), ps2ptr<uint8_t>(p + 0x110), 16);
        *ps2ptr<float>(p + 0x130) = 2048.0f - w * 0.5f;
        *ps2ptr<float>(p + 0x134) = 2048.0f - h * 0.5f;
        *ps2ptr<float>(p + 0x138) = ::vu0::ps2_div(1.0f, w);
        *ps2ptr<float>(p + 0x13C) = ::vu0::ps2_div(1.0f, h);
        *ps2ptr<uint32_t>(p + 0x140) = vifMscal;
        *ps2ptr<uint32_t>(p + 0x144) = 0;
        *ps2ptr<uint32_t>(p + 0x148) = 0;
        *ps2ptr<uint32_t>(p + 0x14C) = 0;
        return p;
    };
    auto chain = [&](int32_t layer, uint32_t p) {
        ::kernel::iosDlChainTail(layer, static_cast<int32_t>(p));
        ps2ptr<uint32_t>(*ps2ptr<uint32_t>(layerTableCell))[layer] = p;
    };

    uint32_t p = buildPacket(screen, clip0, clip1);
    const int32_t layers[] = {2, 3, 5, 6, 10, 8, 18, 22, 9, 17, 15, 14};
    for (int32_t layer : layers)
        chain(layer, p);

    p = buildPacket(screen256, clip0, clip1);
    chain(12, p);
    chain(13, p);

    const float nearZ = getZFogNear();
    const float margin = *reinterpret_cast<float*>(getZFogScissorMargin());
    alignas(16) float clip[16];
    calculate_clip_matrix(
        static_cast<float>(ctx2->screenWidth), static_cast<float>(ctx2->screenHeight), ctx2->distFromEyeToScreen,
        ::kernel::platform::terrainFarBackgroundNear(reinterpret_cast<const float*>(view), nearZ - margin,
                                                     ::vu0::ps2_div(1.0f, reinterpret_cast<const float*>(clip0)[0])),
        ctx2->farClipZ, clip);
    p = buildPacket(screen, reinterpret_cast<Mat4*>(clip), reinterpret_cast<Mat4*>(clip));
    chain(1, p);
}
