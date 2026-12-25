// Exact port of shadowDraw (RETAIL MANAGER 0x402222C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40220448 -- draw-buffer geometry from getFrameBufferSize /
// getDrawBufferAddressFBP/TBP, a frame copy into and back out of the work buffer, camera matrix at +0x4A0
// UPGRADED: mods -- shadowDraw is hookable
inline void shadowDraw() {
    AOM_MOD_HOOK(shadowDraw);
    const int32_t screenW = ::kernel::getDrawScreenWidth();   // s6
    const int32_t screenH = ::kernel::getDrawScreenHeight();  // s7

    int32_t* const shadowGate = &::shadowGate();
    if (*shadowGate == 0) {
        return;
    }
    *shadowGate = 0;

    const int32_t heightQ = screenH << 4;  // s8
    ::kernel::iosDlPushLayer(7);
    ::kernel::gsRegBegin();

    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>((::kernel::getFrameBufferSize() >> 11) |
                                                                    (4 << ::kernel::gsp1::FRAME_FBW_SHIFT)));
    const int32_t halfW = screenW >> 1;   // sp+352
    const int32_t halfH = screenH >> 1;   // sp+356
    const int32_t widthQ = screenW << 4;  // sp+360
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

    int32_t blackRGBA[4];
    std::memset(blackRGBA, 0, 16);  // sp+0
    {
        int32_t q[4];
        std::memcpy(q, reinterpret_cast<const void*>(&shadowDrawRectA()), 16);
        ::kernel::spriteNoTexFast(q[0], q[1], q[2], q[3], 0x00FFFFFF, blackRGBA, 0);
    }

    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA,
                    (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | ::kernel::gsp1::TEXA_AEM | 0x80);
    ::kernel::gsReg(::kernel::gsp1::R_COLCLAMP, 1);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);

    // The frame copy: the work buffer is blitted over the draw buffer at the shadow intensity.
    {
        const int32_t q[4] = {(-halfW) << 4, (-halfH) << 4, widthQ, heightQ};  // sp+16
        int32_t uv[4];
        std::memset(uv, 0, 16);  // sp+48
        const int32_t intensity = ::shadowIntensity();
        const int32_t rgba[4] = {0, 0, 0, intensity};  // sp+32
        uv[0] = 0;
        uv[1] = 0;
        uv[2] = widthQ;
        uv[3] = heightQ;

        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) |
                            (static_cast<int64_t>((screenW >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - screenW / 2) << 4) |
                            (static_cast<int64_t>((2048 - screenH / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(screenW - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(screenH - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
        const int32_t fbs = ::kernel::getFrameBufferSize();
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>((fbs + 0x14000) >> 6) |
                            (static_cast<int64_t>(screenW / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                            (static_cast<int64_t>(0xCC82) << 19));
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::spriteTexFast(q[0], q[1], q[2], q[3], 0x00FFFFFF, uv, rgba, 1);
    }

    // ...and the draw buffer copied back into the work buffer.
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>((::kernel::getFrameBufferSize() >> 11) |
                                                                    (4 << ::kernel::gsp1::FRAME_FBW_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    (static_cast<int64_t>(0x7800) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) | 0x7800);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF000000FF0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressTBP()) |
                        (static_cast<int64_t>(screenW / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                        (static_cast<int64_t>(0xCC80) << 19));
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    {
        int32_t q[4];
        std::memcpy(q, reinterpret_cast<const void*>(&shadowDrawRectB()), 16);
        int32_t rgba[4];
        std::memset(rgba, 0, 16);                       // sp+64
        const int32_t uv[4] = {0, 0, widthQ, heightQ};  // sp+80
        rgba[3] = 128;
        ::kernel::spriteTexFast(q[0], q[1], q[2], q[3], 0x00FFFFFF, uv, rgba, 1);
    }

    int32_t texRGBA[4];  // sp+16
    std::memcpy(texRGBA, reinterpret_cast<const void*>(&shadowTexRgba()), 16);
    int32_t whiteRGBA[4];
    std::memset(whiteRGBA, 0, 16);  // sp+96

    int32_t src[21];  // sp+208
    src[0] = 0;
    src[1] = (::kernel::getFrameBufferSize() + 0x14000) >> 11;
    src[2] = (::kernel::getFrameBufferSize() + 0x14000) >> 6;
    src[3] = 9;
    src[4] = 9;
    src[5] = screenW;
    src[6] = screenH;
    src[7] = 0;
    src[8] = ::kernel::getFrameBufferSize() >> 11;
    src[9] = ::kernel::getFrameBufferSize() >> 6;
    src[10] = 8;
    src[11] = 8;
    src[12] = 256;
    src[13] = 256;
    src[14] = 0;
    src[15] = (::kernel::getFrameBufferSize() + 0x10000) >> 11;
    src[16] = (::kernel::getFrameBufferSize() + 0x10000) >> 6;
    src[17] = 7;
    src[18] = 7;
    src[19] = 128;
    src[20] = 128;

    int32_t desc[21];  // sp+112
    for (int32_t i = 0; i < 21; ++i) {
        desc[i] = src[i];
    }

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));

    const int64_t kTexTCC = static_cast<int64_t>(0x8000) << 19;
    const int32_t* const fbOfs = FBOfs();
    const int32_t fbOfs0 = fbOfs[0];
    const int32_t fbOfs1 = fbOfs[1];

    {
        const int32_t uvA[4] = {fbOfs0, fbOfs1, desc[12] << 4, desc[13] << 4};
        const int32_t dstX = fbOfs0 - (desc[19] << 3);
        const int32_t dstY = fbOfs1 - (desc[20] << 3);
        const int32_t dstW = desc[19] << 4;
        const int32_t dstH = desc[20] << 4;

        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[15]) |
                            (static_cast<int64_t>((desc[19] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[14] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[19] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[20] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[19] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[20] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::spriteNoTexFast(-desc[19] << 3, -desc[20] << 3, desc[19] << 4, desc[20] << 4, 0x00FFFFFF, whiteRGBA,
                                  0);
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[9]) | kTexTCC |
                            (static_cast<int64_t>(desc[7]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[10]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[11]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[12] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dstX, dstY, dstW, dstH, 0x00FFFFFF, uvA, texRGBA, 1);
    }

    {
        const int32_t fbOfs2 = fbOfs[2];
        const int32_t fbOfs3 = fbOfs[3];
        const int32_t uvB[4] = {fbOfs2, fbOfs3, desc[19] << 4, desc[20] << 4};
        const int32_t dstX = fbOfs2 - (desc[12] << 3);
        const int32_t dstY = fbOfs3 - (desc[13] << 3);
        const int32_t dstW = desc[12] << 4;
        const int32_t dstH = desc[13] << 4;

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
        ::kernel::spriteNoTexFast(-desc[12] << 3, -desc[13] << 3, desc[12] << 4, desc[13] << 4, 0x00FFFFFF, whiteRGBA,
                                  0);
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[16]) | kTexTCC |
                            (static_cast<int64_t>(desc[14]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[17]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[18]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[19] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dstX, dstY, dstW, dstH, 0x00FFFFFF, uvB, texRGBA, 1);
    }

    ::kernel::gsRegEnd();
    ::kernel::iosSetRootDC();
    ::kernel::gsRegBegin();

    const int32_t compX = (-halfW) << 4;
    const int32_t compY = (-halfH) << 4;
    const int32_t compW = widthQ;
    const int32_t compH = heightQ;
    int32_t compUV[4];  // sp+224
    std::memcpy(compUV, reinterpret_cast<const void*>(&shadowCompUvRect()), 16);

    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>((::kernel::getFrameBufferSize() >> 6) |
                                                                   ((4 << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                                    (8 << ::kernel::gsp1::TEX0_TW_SHIFT))) |
                                                  (static_cast<int64_t>(0xC000) << 19));

    int32_t fadeRGBA[4];
    std::memset(fadeRGBA, 0, 16);  // sp+240
    fadeRGBA[3] = 128;

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::spriteNoTexFast(compX, compY, compW, compH, 0x00FFFFFF, fadeRGBA, 1);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005D001);

    const float* const shadowZ =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::shadowZTable));
    const int32_t* const shadowA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::shadowAlphaTable));

    for (int32_t pass = 0; pass < 3; ++pass) {
        const float* const m = iosgluGetCameraContext()->matrix4A0;

        const int32_t rgba[4] = {128, 128, 128, shadowA[pass]};  // sp+256
        float v[4] = {0.0f, 0.0f, shadowZ[pass], 1.0f};          // sp+272

        float r[4];
        for (int32_t k = 0; k < 4; ++k) {
            r[k] = m[k] * v[0] + m[4 + k] * v[1] + m[8 + k] * v[2] + m[12 + k] * v[3];
        }
        v[0] = r[0];
        v[1] = r[1];
        v[2] = r[2];
        v[3] = r[3];

        // vmulbc.xyz.x: only x/y/z are scaled, w keeps the divisor.
        const float invW = ::vu0::ps2_div(1.0f, v[3]);
        v[0] *= invW;
        v[1] *= invW;
        v[2] *= invW;

        int32_t fixed[4];  // sp+288
        ::kernel::iosFTOI0Vector(fixed, v);

        ::kernel::spriteTexFast(compX, compY, compW, compH, fixed[2], compUV, rgba, 1);
    }

    {
        int32_t finalRGBA[4];  // sp+304
        std::memcpy(finalRGBA, reinterpret_cast<const void*>(&shadowFinalRgba()), 16);
        ::kernel::spriteTexFast(compX, compY, compW, compH, 0x00FFFFFF, compUV, finalRGBA, 1);
    }

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x0080);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00050000);
    ::kernel::gsRegEnd();
    texResetVRAMRequest(0);
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();
}

// Exact port of shadowInit (RETAIL MANAGER 0x40222FA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40220EC0 -- draw size, the shared Z buffer (getZBufferAddressFBP), frame from getFrameBufferSize
// UPGRADED: mods -- shadowInit is hookable
inline void shadowInit() {
    AOM_MOD_HOOK(shadowInit);
    const int32_t w = ::kernel::getDrawScreenWidth();   // s5
    const int32_t h = ::kernel::getDrawScreenHeight();  // s4
    reinterpret_cast<int32_t&>(shadowDC()) = ::kernel::iosCreateDC(static_cast<int32_t>(::kernel::rootPtn), 2);
    int32_t off = 0;
    for (int32_t i = 1; i >= 0; --i) {
        const int32_t frame = (0x14000 + ::kernel::getFrameBufferSize()) >> 11;
        const int32_t zbuf = ::kernel::getZBufferAddressFBP();
        const int32_t dc0 = reinterpret_cast<int32_t&>(shadowDC());
        ::kernel::iosSetDCParam(
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<std::uint32_t>(dc0))->dcArray) +
                off,
            frame, zbuf, w, h);
        const int32_t dc1 = reinterpret_cast<int32_t&>(shadowDC());
        ::kernel::iosSetDCClearParam(
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<std::uint32_t>(dc1))->dcArray) +
                off,
            0, 0, 0, 0, 128);
        off += 400;
    }
}

// Exact port of setShadowIntensity (PREVIEW MANAGER 0x40220FF0)
// UPGRADED: mods -- setShadowIntensity is hookable
inline void setShadowIntensity(int32_t val) {
    AOM_MOD_HOOK(setShadowIntensity, val);
    ::shadowIntensity() = val;
}

// Exact port of GetShadowLength (PREVIEW MANAGER 0x40221000):
// UPGRADED: mods -- GetShadowLength is hookable
inline float GetShadowLength(const uint8_t* obj) {
    AOM_MOD_HOOK(GetShadowLength, obj);
    return reinterpret_cast<const ShadowModel*>(obj)->shadowLength;
}

// Exact port of getShadowIntensity (PREVIEW MANAGER 0x40220FD0)
// UPGRADED: mods -- getShadowIntensity is hookable
inline int* getShadowIntensity() {
    AOM_MOD_HOOK(getShadowIntensity);
    return &::shadowIntensity();
}

// Exact port of getShadowDebug (PREVIEW MANAGER 0x40220FE0)
// UPGRADED: mods -- getShadowDebug is hookable
inline int* getShadowDebug() {
    AOM_MOD_HOOK(getShadowDebug);
    return &shadowDebug();
}

// Exact port of getShadowDispFlag (PREVIEW MANAGER 0x40221258)
// UPGRADED: mods -- getShadowDispFlag is hookable
inline int* getShadowDispFlag() {
    AOM_MOD_HOOK(getShadowDispFlag);
    return &shadowDispFlag();
}

// Exact port of shadowReset (RETAIL MANAGER 0x40222100)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40220280 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UPGRADED: mods -- shadowReset is hookable
// The clear writes black RGB over the shadow DC's frame and leaves the casters' state: TEST 0x51001,
// ALPHA 0x68 (Cs + Cd) and COLCLAMP 0, so shadowDisp's prism faces sum mod 256.
inline void shadowReset() {
    AOM_MOD_HOOK(shadowReset);
    const int32_t w = ::kernel::getDrawScreenWidth();   // 40070294, s2 = v0 (400702a0)
    const int32_t h = ::kernel::getDrawScreenHeight();  // 4007029c, s1 = v0 (400702a4)
    if (shadowDispFlag() == 0) {                        // 400702ac/b0
        return;
    }
    ::shadowGate() = 1;                                     // 400702c4 (delay slot)
    ::kernel::iosDlPushLayer(7);                            // 400702c0
    texResetVRAMRequest((0x10000 + w * h) >> 6);            // 400702c8..d8 (reloc: 0x4022CA08)
    const int32_t workBuf = ::kernel::iosDlGetWorkBufId();  // 400702dc
    const int32_t dc = reinterpret_cast<int32_t&>(shadowDC());
    ::kernel::iosSetDC(static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<std::uint32_t>(dc))
                                                ->dcArray)  // 400702e4..40070308
                       + workBuf * 400);
    ::kernel::gsRegBegin();  // 4007030c

    const int32_t quad[4] = {((0 - w) / 2) << 4, ((0 - h) / 2) << 4, w << 4, h << 4};  // sp+0..15
    int32_t rgba[4];
    std::memset(rgba, 0, 16);  // 40070360 memset(sp+16, 0, 16)
    rgba[3] = 128;             // 40070378 sw v0,28(sp)

    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);  // 40070374 FBA_1
    ::kernel::gsReg(::kernel::gsp1::R_TEXA,
                    (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x80);  // 40070388 TEXA
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);                                  // 40070398 TEST_1
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                        (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 400703ac ALPHA_1
    ::kernel::gsReg(::kernel::gsp1::R_COLCLAMP, 1);                                    // 400703b8 COLCLAMP
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);                                        // 400703c4 PABE
    ::kernel::spriteNoTexFast(quad[0], quad[1], quad[2], quad[3],                      // 400703e8
                              0x00FFFFFF, rgba, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);  // 400703f8 TEST_1
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                        (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4007040c ALPHA_1
    ::kernel::gsReg(::kernel::gsp1::R_COLCLAMP, 0);                                    // 40070418 COLCLAMP
    ::kernel::gsRegEnd();                                                              // 40070420
    ::kernel::iosDlPopLayer();                                                         // 40070428
}

// Exact port of shadowGetWorkSize (PREVIEW MANAGER 0x40221008):
// UPGRADED: mods -- shadowGetWorkSize is hookable
inline int shadowGetWorkSize() {
    AOM_MOD_HOOK(shadowGetWorkSize);
    return 83;
}
