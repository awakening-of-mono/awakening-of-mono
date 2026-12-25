int* getFogUnderWater();     // 0x4020DD98
void fontRenderClipCheck();  // 0x4021FCA8

// Exact port of refractionEnd (RETAIL MANAGER 0x40221FB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40220190 -- same calls; the in-water draw it reaches is the retail grid
// UPGRADED: mods -- refractionEnd is hookable
inline void refractionEnd() {
    AOM_MOD_HOOK(refractionEnd);
    ::kernel::iosDlPushLayer(19);           // 40221fb8
    int* const fogUW = getFogUnderWater();  // 40221fc0
    if (*fogUW != 0) {                      // 40221fc8/cc
        fontRenderClipCheck();              // 40221fd4 jal 0x40221558
    }
    ::kernel::gsRegBegin();  // 40221fdc
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 40221fe8
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5078d);                                // 40221ff8
    ::kernel::gsRegEnd();                                                              // 40222000
    ::kernel::iosSetRootDC();                                                          // 40222008
    ::kernel::iosDlPopLayer();                                                         // 40222014 j
}

// Exact port of getIsInWater (PREVIEW MANAGER 0x40220200)
// UPGRADED: mods -- getIsInWater is hookable
inline int* getIsInWater() {
    AOM_MOD_HOOK(getIsInWater);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::isInWater));
}

// Exact port of getRefractBlurSpeed (PREVIEW MANAGER 0x40220210)
// UPGRADED: mods -- getRefractBlurSpeed is hookable
inline int* getRefractBlurSpeed() {
    AOM_MOD_HOOK(getRefractBlurSpeed);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::refractBlurSpeed));
}

// Exact port of getRefractBlurSpeedRand (PREVIEW MANAGER 0x40220220)
// UPGRADED: mods -- getRefractBlurSpeedRand is hookable
inline int* getRefractBlurSpeedRand() {
    AOM_MOD_HOOK(getRefractBlurSpeedRand);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::refractBlurSpeedRand));
}

// Exact port of getRefractBlurLevel (PREVIEW MANAGER 0x40220230)
// UPGRADED: mods -- getRefractBlurLevel is hookable
inline int* getRefractBlurLevel() {
    AOM_MOD_HOOK(getRefractBlurLevel);
    return reinterpret_cast<int*>(&::refractBlurLevel());
}

// Exact port of getRefractBlurLevelRand (PREVIEW MANAGER 0x40220240)
// UPGRADED: mods -- getRefractBlurLevelRand is hookable
inline int* getRefractBlurLevelRand() {
    AOM_MOD_HOOK(getRefractBlurLevelRand);
    return reinterpret_cast<int*>(&refractBlurLevelRand());
}

// Exact port of getRefractBlendRatio (PREVIEW MANAGER 0x40220260)
// UPGRADED: mods -- getRefractBlendRatio is hookable
inline int* getRefractBlendRatio() {
    AOM_MOD_HOOK(getRefractBlendRatio);
    return &::refractBlendRatio();
}

// Exact port of getRefractBrightness (PREVIEW MANAGER 0x40220270)
// UPGRADED: mods -- getRefractBrightness is hookable
inline int* getRefractBrightness() {
    AOM_MOD_HOOK(getRefractBrightness);
    return &::refractBrightness();
}

// Exact port of getRefractLengthRatio (PREVIEW MANAGER 0x40220250)
// UPGRADED: mods -- getRefractLengthRatio is hookable
inline float* getRefractLengthRatio() {
    AOM_MOD_HOOK(getRefractLengthRatio);
    return &::refractLengthRatio();
}
