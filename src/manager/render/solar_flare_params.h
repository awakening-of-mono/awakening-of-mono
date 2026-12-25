inline void solarFlareBloomLadder();
inline void solarFlareSunFlare();

// Exact port of solarFlare (PREVIEW MANAGER 0x402247A8)
// UPGRADED: mods -- solarFlare is hookable
inline void solarFlare() {
    AOM_MOD_HOOK(solarFlare);
    const int32_t state = solarFlareSw();  // 400747b0
    if (state == 1) {
        solarFlareBloomLadder();
        return;
    }  // 400747bc, e4 tail call
    if (state < 2)
        return;  // 400747c4 slti, signed
    if (state == 2) {
        solarFlareSunFlare();
    }  // 400747d0, f0
}

// Exact port of getSolarFlareSw (PREVIEW MANAGER 0x40224808)
// (retail twin 0x402266D0).
// UPGRADED: mods -- getSolarFlareSw is hookable
inline int* getSolarFlareSw() {
    AOM_MOD_HOOK(getSolarFlareSw);
    return &solarFlareSw();
}

// Exact port of getSolarFlareBlur (PREVIEW MANAGER 0x40224818)
// UPGRADED: mods -- getSolarFlareBlur is hookable
inline int* getSolarFlareBlur() {
    AOM_MOD_HOOK(getSolarFlareBlur);
    return &solarFlareBlur();
}

// Exact port of getSolarFlareColorR (PREVIEW MANAGER 0x40224828)
// UPGRADED: mods -- getSolarFlareColorR is hookable
inline int* getSolarFlareColorR() {
    AOM_MOD_HOOK(getSolarFlareColorR);
    return &solarFlareColorR();
}

// Exact port of getSolarFlareColorG (PREVIEW MANAGER 0x40224838)
// UPGRADED: mods -- getSolarFlareColorG is hookable
inline int* getSolarFlareColorG() {
    AOM_MOD_HOOK(getSolarFlareColorG);
    return &solarFlareColorG();
}

// Exact port of getSolarFlareColorB (PREVIEW MANAGER 0x40224848)
// UPGRADED: mods -- getSolarFlareColorB is hookable
inline int* getSolarFlareColorB() {
    AOM_MOD_HOOK(getSolarFlareColorB);
    return &solarFlareColorB();
}

// Exact port of getSolarFlareSolarLevel (PREVIEW MANAGER 0x40224858)
// UPGRADED: mods -- getSolarFlareSolarLevel is hookable
inline int* getSolarFlareSolarLevel() {
    AOM_MOD_HOOK(getSolarFlareSolarLevel);
    return &solarFlareSolarLevel();
}

// Exact port of getSolarGlowLevel (PREVIEW MANAGER 0x40224868)
// UPGRADED: mods -- getSolarGlowLevel is hookable
inline int* getSolarGlowLevel() {
    AOM_MOD_HOOK(getSolarGlowLevel);
    return &solarGlowLevel();
}

// Exact port of getSolarFlareSamplePix (PREVIEW MANAGER 0x40224878)
// UPGRADED: mods -- getSolarFlareSamplePix is hookable
inline int* getSolarFlareSamplePix() {
    AOM_MOD_HOOK(getSolarFlareSamplePix);
    return &solarFlareSamplePix();
}

// Exact port of getSolarFlarePanelZ (PREVIEW MANAGER 0x40224888)
// UPGRADED: mods -- getSolarFlarePanelZ is hookable
inline int* getSolarFlarePanelZ() {
    AOM_MOD_HOOK(getSolarFlarePanelZ);
    return &solarFlarePanelZ();
}

// Exact port of getSolarFlareReduceOfsU (PREVIEW MANAGER 0x40224898)
// UPGRADED: mods -- getSolarFlareReduceOfsU is hookable
inline int* getSolarFlareReduceOfsU() {
    AOM_MOD_HOOK(getSolarFlareReduceOfsU);
    return FBOfs();
}

// Exact port of getSolarFlareReduceOfsV (PREVIEW MANAGER 0x402248A8)
// UPGRADED: mods -- getSolarFlareReduceOfsV is hookable
inline int* getSolarFlareReduceOfsV() {
    AOM_MOD_HOOK(getSolarFlareReduceOfsV);
    return &FBOfs()[1];
}

// Exact port of getSolarFlareZoomOfsU (PREVIEW MANAGER 0x402248B8)
// UPGRADED: mods -- getSolarFlareZoomOfsU is hookable
inline int* getSolarFlareZoomOfsU() {
    AOM_MOD_HOOK(getSolarFlareZoomOfsU);
    return &FBOfs()[2];
}

// Exact port of getSolarFlareZoomOfsV (PREVIEW MANAGER 0x402248C8)
// UPGRADED: mods -- getSolarFlareZoomOfsV is hookable
inline int* getSolarFlareZoomOfsV() {
    AOM_MOD_HOOK(getSolarFlareZoomOfsV);
    return &FBOfs()[3];
}

// Exact port of solarFlareReset (RETAIL MANAGER 0x402264C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402245F8 -- display layer 19 and the retail template cell 0x40325AF0
// UPGRADED: mods -- solarFlareReset is hookable
inline void solarFlareReset() {
    AOM_MOD_HOOK(solarFlareReset);
    ::kernel::iosDlPushLayer(19);
    ::kernel::gsRegBegin();  // 4007460c

    // Three unaligned ldl/ldr quad-halves plus a trailing lw copy the 28-byte template into sp[0..27].
    int32_t tmpl[7];
    std::memcpy(
        tmpl, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::solarFlareResetTemplate)),
        28);

    const int32_t frameWord = tmpl[1];  // sp+4
    const int32_t width = tmpl[5];      // sp+20
    const int32_t height = tmpl[6];     // sp+24

    int32_t coords[4];
    coords[0] = -(width << 3);   // 4007466c/7c/84 -> sp+32
    coords[1] = -(height << 3);  // 40074674/80/90 -> sp+36
    coords[2] = width << 4;      // 40074670/88    -> sp+40
    coords[3] = height << 4;     // 40074678/8c    -> sp+44

    int32_t rgba[4];
    std::memset(rgba, 0, 16);
    rgba[3] = 128;  // 400746ac/bc sw 128,60(sp)

    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(frameWord)  // 400746b0/cc FRAME_1
                        | (static_cast<int64_t>((width >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                           << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 400746a8/b8/c0/c4

    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - width / 2) << 4) |
                        (static_cast<int64_t>((2048 - height / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
    // 400746d0..710

    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(width - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(height - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // 40074714..734

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);  // 40074738..44 TEST_1
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 40074748..50 ALPHA_1

    // 40074754..74 -- SEVEN integer registers: the EE EABI passes them in $4..$11, so t0/t1/t2
    // are the 5th/6th/7th arguments (z, rgba, prim), matching the host signature.
    ::kernel::spriteNoTexFast(coords[0], coords[1], coords[2], coords[3], 0x00FFFFFF, rgba, 1);  // 40074770

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);  // 40074778..84 TEST_1
    ::kernel::gsRegEnd();                                   // 40074788
    ::kernel::iosDlPopLayer();                              // 40074790
}
