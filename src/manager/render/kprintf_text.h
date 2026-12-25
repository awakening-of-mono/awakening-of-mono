// kctx (0x4031EEA0) +0x90..+0xA0: kColor stores them, kInit seeds them, every kPrintf reads them.
inline float& kColorR = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::printfColorR));
inline float& kColorG = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::printfColorG));
inline float& kColorB = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::printfColorB));
inline float& kColorA = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::printfColorA));
inline int32_t& kColorAlpha =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::printfColorAlpha));

// Exact port of kPrintf (RETAIL MANAGER 0x40215900)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40214A58 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UNRECOVERABLE: the .bss text buffer's CAPACITY.  The binary calls unbounded `vsprintf`, so
//   no size is encoded anywhere in the code.  CHOICE (a choice, not a derived fact): bound the
//   host write by the bytes left in section 13 after the buffer, 0x40342EC0 - 0x4032BA78 =
//   0x17448.  Tie-breaker: it is the only bound that is derived rather than picked, and no
//   string the PS2 itself would have kept inside its own section can reach it.
inline void kPrintf(int32_t x, int32_t y, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 40064a68/aa8

    float ctx[16];
    ctx[0] = ctx[2] = static_cast<float>(x);  // 40064ab0-ac0, e7a50000/0008
    ctx[1] = ctx[3] = static_cast<float>(y);  // 40064abc-ac0, e7a40004/000c
    ctx[8] = kColorR;
    ctx[9] = kColorG;
    ctx[10] = kColorB;
    ctx[11] = kColorA;
    std::memcpy(&ctx[12], &kColorAlpha, 4);  // an INT word
    const int32_t zeroWord = 0;
    std::memcpy(&ctx[13], &zeroWord, 4);  // 40064ae4 sw zero,52(sp)

    int32_t layer = ::kernel::iosDlGetLayer();           // 40064b00
    std::memcpy(&ctx[14], &layer, 4);                    // 40064b0c sw v0,56(sp) — INT word
    const int32_t w1 = ::kernel::getDrawScreenWidth();   // 402159b0
    ctx[4] = static_cast<float>(-16 - w1);               // 40064b10-b24
    const int32_t h1 = ::kernel::getDrawScreenHeight();  // 402159c8
    ctx[5] = static_cast<float>(-16 - h1);               // 40064b28-b3c
    const int32_t w2 = ::kernel::getDrawScreenWidth();   // 402159e0
    ctx[6] = static_cast<float>(w2);                     // 40064b40-b4c
    const int32_t h2 = ::kernel::getDrawScreenHeight();  // 402159f0
    ctx[15] = 1.0f;                                      // 40064b58-b60
    ctx[7] = static_cast<float>(h2);                     // 40064b50-b68
    layer = ::kernel::iosDlGetLayer();                   // 40064b64
    std::memcpy(&ctx[14], &layer, 4);                    // 40064b7c — the second write

    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 40064b78 jal vsprintf
    va_end(args);

    ::manager::kPrintfDrawText(ctx, textBuffer,
                               &::kernel::iosGetFontIDWithEUC);  // 40064b8c
}

// Exact port of kPrintfScale (RETAIL MANAGER 0x40215A50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40214BA8 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
inline void kPrintfScale(int32_t x, int32_t y, const char* fmt, float scale, ...) {
    uint8_t* const kctx = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::printfContext));
    KPrintfState* const kc = reinterpret_cast<KPrintfState*>(kctx);
    if (kc->ready == 0)
        return;  // kInit gate
    float ctx[16];
    ctx[8] = kc->color[0];  // lwc1 ctx+0x90..0x9c
    ctx[9] = kc->color[1];
    ctx[10] = kc->color[2];
    ctx[11] = kc->color[3];
    std::memcpy(&ctx[12], &kc->colorAlpha, 4);  // lw (integer word)
    ctx[13] = 0.0f;                             // sw zero,52(sp)
    ctx[0] = static_cast<float>(x);
    ctx[1] = static_cast<float>(y);  // cvt.s.w a0/a1
    ctx[2] = ctx[0];
    ctx[3] = ctx[1];
    int32_t layer = ::kernel::iosDlGetLayer();                          // called TWICE in the
    std::memcpy(&ctx[14], &layer, 4);                                   // binary — first store
    ctx[4] = static_cast<float>(-::kernel::getDrawScreenWidth() - 16);  // is dead, kept literal
    ctx[5] = static_cast<float>(-::kernel::getDrawScreenHeight() - 16);
    ctx[6] = static_cast<float>(::kernel::getDrawScreenWidth());   // each screen getter
    ctx[7] = static_cast<float>(::kernel::getDrawScreenHeight());  // also called twice
    layer = ::kernel::iosDlGetLayer();
    std::memcpy(&ctx[14], &layer, 4);                                        // second store wins
    std::memcpy(&ctx[15], &scale, 4);                                        // f20 raw bits
    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());  // sect13 + 0x968
    std::va_list args;
    va_start(args, scale);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // jal vsprintf
    va_end(args);
    ::manager::kPrintfDrawText(ctx, textBuffer,
                               &::kernel::iosGetFontIDWithEUC);  // jal 0x40214570
}

// Exact port of kPrintfAsSprite (RETAIL MANAGER 0x40215BA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40214CF8 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// preview symbol table :346
inline void kPrintfAsSprite(int32_t x, int32_t y, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 40064d2c/d58
    if (*getSpriteDispFlag() == 0)
        return;  // 40064d60-d6c

    float ctx[16];
    ctx[0] = ctx[2] = static_cast<float>(x);  // 40064d74-d78, e7a50000/0008
    ctx[1] = ctx[3] = static_cast<float>(y);  // 40064d80-d84, e7a40004/000c
    ctx[8] = kColorR;
    ctx[9] = kColorG;
    ctx[10] = kColorB;
    ctx[11] = kColorA;
    std::memcpy(&ctx[12], &kColorAlpha, 4);  // an INT word
    const int32_t zeroWord = 0;
    std::memcpy(&ctx[13], &zeroWord, 4);  // 40064dc8 sw zero,52(sp)

    int32_t layer = ::kernel::iosDlGetLayer();           // 40064dc4
    std::memcpy(&ctx[14], &layer, 4);                    // 40064dd0 sw v0,56(sp)
    const int32_t w1 = ::kernel::getDrawScreenWidth();   // 40215c74
    ctx[4] = static_cast<float>(-16 - w1);               // 40064dd4-de8
    const int32_t h1 = ::kernel::getDrawScreenHeight();  // 40215c8c
    ctx[5] = static_cast<float>(-16 - h1);               // 40064dec-e00
    const int32_t w2 = ::kernel::getDrawScreenWidth();   // 40215ca4
    ctx[6] = static_cast<float>(w2);                     // 40064e04-e10
    const int32_t h2 = ::kernel::getDrawScreenHeight();  // 40215cb4
    ctx[15] = 1.0f;                                      // 40064e1c-e24
    ctx[7] = static_cast<float>(h2);                     // 40064e14-e2c
    layer = ::kernel::iosDlGetLayer();                   // 40064e28
    std::memcpy(&ctx[14], &layer, 4);                    // 40064e40 — the second write

    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());  // 40064d98/da0, +0x968
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 40064e3c jal vsprintf
    va_end(args);

    ::manager::kPrintfDrawText(ctx, textBuffer,
                               &::kernel::iosGetFontIDWithEUC);  // 40064e50
}

// Exact port of kprintfContext (PREVIEW MANAGER 0x40214FC8)
inline void kprintfContext(void* ctx, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 40064fd0/65020 kInit gate
    uint8_t* c = static_cast<uint8_t*>(ctx);
    ::kernel::iosDlPushLayer(static_cast<int32_t>(reinterpret_cast<const KPrintfContext*>(c)->dlLayer));  // 40065030
    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());  // 4006502c/34, sect13+0x968
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 40065040 jal vsprintf
    va_end(args);
    ::manager::kPrintfDrawText(reinterpret_cast<float*>(c), textBuffer,
                               &::kernel::iosGetFontIDWithEUC);  // 40065054 jal 0x40214570
    ::kernel::iosDlPopLayer();                                   // 4006505c (reloc-named)
}

// Exact port of kprintfContextSJIS (PREVIEW MANAGER 0x402151E0)
inline void kprintfContextSJIS(void* ctx, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 400651f0 kInit gate
    uint8_t* c = static_cast<uint8_t*>(ctx);
    ::kernel::iosDlPushLayer(static_cast<int32_t>(reinterpret_cast<const KPrintfContext*>(c)->dlLayer));  // 40065248
    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());  // 40065244/4c, sect13+0x968
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 40065258 jal vsprintf
    va_end(args);
    ::manager::kPrintfDrawText(reinterpret_cast<float*>(c), textBuffer,
                               &::kernel::iosGetFontIDWithSJIS);  // 4006526c jal 0x40214570
    ::kernel::iosDlPopLayer();                                    // 40065274 (reloc-named)
}

// kInit's sect10 .data sources (nonzero seeds measured from the image → named storage; the
// symbols are NAMELESS in the XFF, sym_idx=4 sect=10 symBase=0x40314740 — storage names only).
// Floats kept as BIT PATTERNS: 0x3F4CCCCC is 1 ULP off the 0.8f literal (float-literal trap).
inline const int32_t kFontBoardDesc[4] = {8, 16, 2, 2};  // 0x40315AD0 (+0x1390): w,h,?,?
inline const uint32_t kColorTable1Src[16] = {            // 0x40315BE8 (+0x14A8): grey ramp down
                                             0x3F800000, 0x3F4CCCCC, 0x3F199999, 0x3F199999, 0x3ECCCCCC, 0x3ECCCCCC,
                                             0x3ECCCCCC, 0x3E4CCCCC, 0x3E4CCCCC, 0x3E4CCCCC, 0x3E4CCCCC, 0,
                                             0,          0,          0,          0};
inline const uint32_t kColorTable2Src[16] = {// 0x40315C28 (+0x14E8): grey ramp up
                                             0,          0,          0,          0,          0,          0x3E4CCCCC,
                                             0x3E4CCCCC, 0x3E4CCCCC, 0x3E4CCCCC, 0x3ECCCCCC, 0x3ECCCCCC, 0x3ECCCCCC,
                                             0x3F199999, 0x3F199999, 0x3F4CCCCC, 0x3F800000};
inline const uint32_t kColorTableAlpha[16] = {// 0x40315C68 (+0x1528): alpha ramp
                                              0x00000000, 0x3DCCCCCC, 0x3E4CCCCC, 0x3E999999, 0x3ECCCCCC, 0x3E4CCCCC,
                                              0x3E999999, 0x3ECCCCCC, 0x3F000000, 0x3E999999, 0x3ECCCCCC, 0x3F000000,
                                              0x3ECCCCCC, 0x3F000000, 0x3F000000, 0x3F000000};

extern "C" void FlushCache(int32_t mode);

// Exact port of kInitFontVramUpload (RETAIL MANAGER 0x40216140)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40215298 -- the font pages go at getDispBufferAddressTBP, not one screen in
// UPGRADED: mods -- kInitFontVramUpload is hookable
inline void kInitFontVramUpload() {
    AOM_MOD_HOOK(kInitFontVramUpload);
    ::kernel::FontInfo info;                                          // sp+0
    int32_t fontSlot = printfFontSlot();                              // 40216148 lw
    ::kernel::iosGetFontInfo(&info, fontSlot);                        // 40216170
    for (int32_t i = 0; i < 14; i++) {                                // s0 = 0..13
        FlushCache(0);                                                // 40216178
        ::kernel::iosSyncGP();                                        // 40216180
        const int32_t tbp = ::kernel::getDispBufferAddressTBP();      // 40216188
        int32_t psm = (i / 7 == 0) ? 36 : 44;                         // 402161c4 movz t0,s3
        ::kernel::iosTransTex(info.dataBase + (i << 15),              // 402161ac addu a0
                              tbp + ((i % 7) << 10), 256, 256, psm);  // 402161cc addu a1,v0,a1
    }
    FlushCache(0);          // 402161e4
    ::kernel::iosSyncGP();  // 402161ec
    ::kernel::iosTransTex(static_cast<std::int32_t>(cell::manager::printfClut0), 0x3FB8, 8, 2,
                          0);  // 40216204 (table 1 CLUT)
    FlushCache(0);             // 4021620c
    ::kernel::iosSyncGP();     // 40216214
    ::kernel::iosTransTex(static_cast<std::int32_t>(cell::manager::printfClut1), 0x3FB9, 8, 2,
                          0);                           // 4021622c (s0+64)
    FlushCache(0);                                      // 40216234
    ::kernel::iosSyncGP();                              // 4021623c
    ::kernel::iosGetFontInfo(&info, printfFontSlot());  // 40216248 (lw -12(s0))
    if (info.dataBase != 0) {                           // 40216254 beql
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(info.dataBase)));  // 4021625c
        info.dataBase = 0;  // 40216264 (local store)
    }
}

// Exact port of kInit (PREVIEW MANAGER 0x402153F8)
// UPGRADED: mods -- kInit is hookable
inline void kInit() {
    AOM_MOD_HOOK(kInit);
    uint8_t* const kctx = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::printfContext));
    KPrintfState* const kc = reinterpret_cast<KPrintfState*>(kctx);
    // font descriptor staging (32 bytes at sp; +0..+15 stay uninitialized — binary).
    uint8_t desc[32];
    *reinterpret_cast<int32_t*>(desc + 16) = kFontBoardDesc[0];          // 40065434 sw a3,16(sp)
    *reinterpret_cast<int32_t*>(desc + 20) = kFontBoardDesc[1];          // 40065438
    *reinterpret_cast<int32_t*>(desc + 24) = kFontBoardDesc[2];          // 4006543c
    *reinterpret_cast<int32_t*>(desc + 28) = kFontBoardDesc[3];          // 40065440
    kc->fontSlot = 0;                                                    // 40065444 font slot = 0
    int32_t ret = ::kernel::iosEntryLocaleFontNoLoad(printfTexHandle(),  // 40065418
                                                     desc);              // 40065448 (reloc-named)
    *reinterpret_cast<int32_t*>(desc + 8) = ret;                         // 40065454 (dead local, kept)

    // MIPS float->u32 truncation (c.ole.s 2^31 / cvt.w.s / |0x80000000 wrap); folds the eight
    // identical copies in the two loops.
    auto f2u32 = [](float f) -> uint32_t {
        if (2147483648.0f <= f) {  // 0x4f000000
            return static_cast<uint32_t>(static_cast<int32_t>(::vu0::ps2_fsub(f, 2147483648.0f))) | 0x80000000u;
        }
        return static_cast<uint32_t>(static_cast<int32_t>(f));
    };
    uint32_t* dst1 = kc->colorTable1;   // 0x4030F4F0
    uint32_t* dst2 = kc->colorTable2;   // 0x4030F530 (v0+80)
    for (int32_t i = 0; i < 16; i++) {  // 40065480..4006556c
        float fa, fc;
        std::memcpy(&fa, &kColorTableAlpha[i], 4);
        std::memcpy(&fc, &kColorTable1Src[i], 4);
        uint32_t a = f2u32(::vu0::ps2_fmul(fa, 255.0f));  // 0x437f0000 = 255.0f
        uint32_t c = f2u32(::vu0::ps2_fmul(fc, 255.0f));  // x3 in the binary, equal
        dst1[i] = (a << 24) | c | (c << 8) | (c << 16);   // 40065568 sw
    }
    for (int32_t i = 0; i < 16; i++) {  // 400655a8..40065694
        float fa, fc;
        std::memcpy(&fa, &kColorTableAlpha[i], 4);
        std::memcpy(&fc, &kColorTable2Src[i], 4);
        uint32_t a = f2u32(::vu0::ps2_fmul(fa, 255.0f));
        uint32_t c = f2u32(::vu0::ps2_fmul(fc, 255.0f));
        dst2[i] = (a << 24) | c | (c << 8) | (c << 16);  // 40065690 sw
    }
    kc->fontBoard = 0;      // 400656a8 sw zero,8(s0)
    kColorR = 1.0f;         // 400656ac swc1 +0x90
    kColorA = 1.0f;         // 400656b0 swc1 +0x9c
    kColorB = 1.0f;         // 400656b4 swc1 +0x98
    kColorG = 1.0f;         // 400656bc swc1 +0x94 (delay)
    kInitFontVramUpload();  // 400656b8 jal 0x40215298
    kc->ready = 1;          // 400656c4 — gate OPENS
}

inline void iosgluGetViewCoordPosition(float* output, const float* input);

// Exact port of iosInitKPrintfContext3D (RETAIL MANAGER 0x40216650)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402157C0 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UPGRADED: mods -- iosInitKPrintfContext3D is hookable
// UNRECOVERABLE: the ORDER of the two GPR data args (a2, a3) relative to the four FPR args
//   (f12..f15) in the C parameter list — PS2 EABI pools are independent, so any interleaving
//   compiles byte-identically. CHOICE: GPR args first (ctx, pos, alpha, dynamics), floats
//   last (r, g, b, a). Tie-breaker: gamecore/debug/debug_mesh.h:279's block-scope extern of
//   this symbol already spells (out, pos, int, int, floats...) — the only in-tree spelling of
//   the full shape — and no live call site exists to disagree; any future caller must agree
//   with this spelling (the pools are NOT independent on x64).
inline int32_t iosInitKPrintfContext3D(float* ctx, const float* pos, int32_t alpha, int32_t dynamics, float r, float g,
                                       float b, float a) {
    AOM_MOD_HOOK(iosInitKPrintfContext3D, ctx, pos, alpha, dynamics, r, g, b, a);
    glLoadMatrixf(::UnitMatrix);                   // 4006580c (reloc-named a0)
    float view[4];                                 // sp+0
    iosgluGetViewCoordPosition(view, pos);         // 40065818 (reloc-named)
    ctx[8] = r;                                    // 40065820 swc1 f20,+0x20
    ctx[0] = view[0];                              // 4006582c
    ctx[1] = view[1];                              // 40065830
    ctx[3] = view[1];                              // 40065834
    ctx[2] = view[0];                              // 40065838
    ctx[9] = g;
    ctx[10] = b;
    ctx[11] = a;
    std::memcpy(&ctx[12], &alpha, 4);              // INT
    std::memcpy(&ctx[13], &dynamics, 4);           // INT
    int32_t layer = ::kernel::iosDlGetLayer();     // 4006584c
    std::memcpy(&ctx[14], &layer, 4);              // 40065858 (delay) INT word
    int32_t w = ::kernel::getDrawScreenWidth();    // 402166e4
    ctx[4] = static_cast<float>(-w - 16);          // 4006585c-70 swc1 +0x10
    int32_t h = ::kernel::getDrawScreenHeight();   // 402166fc
    ctx[5] = static_cast<float>(-h - 16);          // 40065874-88 swc1 +0x14
    int32_t w2 = ::kernel::getDrawScreenWidth();   // 40216714
    ctx[6] = static_cast<float>(w2);               // 4006588c-98 swc1 +0x18
    int32_t h2 = ::kernel::getDrawScreenHeight();  // 40216724
    ctx[15] = 1.0f;                                // 400658b8 swc1 +0x3c
    ctx[7] = static_cast<float>(h2);               // 400658c4 (delay) swc1 +0x1c
    return (0.0f < view[2]) ? 1 : 0;               // 400658bc c.olt.s / bc1t
}

// Exact port of getFontBoard (PREVIEW MANAGER 0x40215978):
// UPGRADED: mods -- getFontBoard is hookable
inline int32_t* getFontBoard() {
    AOM_MOD_HOOK(getFontBoard);
    return &fontBoard();
}

// Exact port of iosSetKPrintfColorContext (PREVIEW MANAGER 0x402158f8):
// UPGRADED: mods -- iosSetKPrintfColorContext is hookable
inline void iosSetKPrintfColorContext(float r, float g, float b, float a, KPrintfContext& ctx, uint32_t alpha) {
    AOM_MOD_HOOK(iosSetKPrintfColorContext, r, g, b, a, ctx, alpha);
    ctx.colorR = r;
    ctx.colorG = g;
    ctx.colorB = b;
    ctx.colorA = a;
    ctx.alpha = alpha;
}

// Exact port of iosSetKPrintfLocateContext (PREVIEW MANAGER 0x40215910):
// UPGRADED: mods -- iosSetKPrintfLocateContext is hookable
inline void iosSetKPrintfLocateContext(float x, float y, KPrintfContext& ctx) {
    AOM_MOD_HOOK(iosSetKPrintfLocateContext, x, y, ctx);
    ctx.x = x;
    ctx.y = y;
    ctx.startX = x;
    ctx.startY = y;
}

// Exact port of iosSetKPrintfLocateContextRelativePosition (PREVIEW MANAGER 0x40215928):
// UPGRADED: mods -- iosSetKPrintfLocateContextRelativePosition is hookable
inline void iosSetKPrintfLocateContextRelativePosition(float dx, float dy, KPrintfContext& ctx) {
    AOM_MOD_HOOK(iosSetKPrintfLocateContextRelativePosition, dx, dy, ctx);
    ctx.x -= dx;
    ctx.startX -= dx;
    ctx.y -= dy;
    ctx.startY -= dy;
}

// Exact port of iosSetKPrintfDynamicsContext (PREVIEW MANAGER 0x40215960):
// UPGRADED: mods -- iosSetKPrintfDynamicsContext is hookable
inline void iosSetKPrintfDynamicsContext(KPrintfContext& ctx, uint32_t dynamics) {
    AOM_MOD_HOOK(iosSetKPrintfDynamicsContext, ctx, dynamics);
    ctx.dynamics = dynamics;
}

// Exact port of iosSetKPrintfDlContext (PREVIEW MANAGER 0x40215968):
// UPGRADED: mods -- iosSetKPrintfDlContext is hookable
inline void iosSetKPrintfDlContext(KPrintfContext& ctx, uint32_t dlLayer) {
    AOM_MOD_HOOK(iosSetKPrintfDlContext, ctx, dlLayer);
    ctx.dlLayer = dlLayer;
}

// Exact port of iosSetKPrintfScaleContext (PREVIEW MANAGER 0x40215970):
// UPGRADED: mods -- iosSetKPrintfScaleContext is hookable
inline void iosSetKPrintfScaleContext(float scale, KPrintfContext& ctx) {
    AOM_MOD_HOOK(iosSetKPrintfScaleContext, scale, ctx);
    ctx.scale = scale;
}

// Exact port of kprintfContextCentering (PREVIEW MANAGER 0x40215080)
inline void kprintfContextCentering(void* ctx, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 40065090/650EC kInit gate

    uint8_t* const c = static_cast<uint8_t*>(ctx);
    ::kernel::iosDlPushLayer(
        static_cast<int32_t>(reinterpret_cast<const KPrintfContext*>(c)->dlLayer));  // 400650F4/FC lw a0,56(s1)

    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());  // sect13 base + 0x968
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 4006510C jal vsprintf
    va_end(args);

    ::kernel::FontInfo info;  // sp+0..sp+31
    ::kernel::iosGetFontInfo(&info,
                             printfFontSlot());  // 40065114/18

    // 40065120..40065164 — characters before the first '\n' (10) or NUL.
    const char* p = textBuffer;                      // s0
    int32_t lineLen = 0;                             // a3
    const int8_t first = static_cast<int8_t>(*p++);  // 40065120 lb / 4006512C s0++
    if (first != 0 && first != 10) {                 // 40065128 / 40065134
        int8_t ch = static_cast<int8_t>(*p++);       // 4006513C lb / 40065140 s0++
        for (;;) {
            ++lineLen;  // 40065148 — beq's DELAY SLOT
            if (ch == 0)
                break;  // 40065144 beq v0,zero
            if (ch == 10)
                break;                       // 4006515C bnel v0,v1 (v1=10)
            ch = static_cast<int8_t>(*p++);  // 40065160 (likely) / 40065140
        }
    }

    const int32_t advance = ((info.glyphWidth << 1) - info.advanceTrim) >> 1;  // sll/subu/sra
    const int32_t width = lineLen * advance;                                   // 40065190 mult v0,a3,v0
    float* const cf = reinterpret_cast<float*>(c);
    cf[0] = cf[2] - static_cast<float>(width) * 0.5f;  // 40065184..400651AC

    ::manager::kPrintfDrawText(reinterpret_cast<float*>(c), textBuffer,
                               &::kernel::iosGetFontIDWithEUC);  // 400651A8 jal 0x40214570
    ::kernel::iosDlPopLayer();                                   // 400651B0
}

// Exact port of iosInitKPrintfContext (RETAIL MANAGER 0x402165A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40215710 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UPGRADED: mods -- iosInitKPrintfContext is hookable
inline void iosInitKPrintfContext(float x, float y, float colorR, float colorG, float colorB, float colorA, void* ctx,
                                  uint32_t alpha, uint32_t dynamics) {
    AOM_MOD_HOOK(iosInitKPrintfContext, x, y, colorR, colorG, colorB, colorA, ctx, alpha, dynamics);
    float* const f = static_cast<float*>(ctx);
    uint32_t* const w = static_cast<uint32_t*>(ctx);
    f[0] = x;
    f[1] = y;
    f[2] = x;
    f[3] = y;
    f[8] = colorR;
    f[9] = colorG;                                                     // 40065728
    f[10] = colorB;                                                    // 4006572c
    f[11] = colorA;                                                    // 40065730
    w[12] = alpha;                                                     // 40065734 sw a1,48
    w[13] = dynamics;                                                  // 40065738 sw a2,52
    w[14] = static_cast<uint32_t>(::kernel::iosDlGetLayer());          // 40065744 jal / 50 sw v0,56
    f[4] = static_cast<float>(-::kernel::getDrawScreenWidth() - 16);   // 4006574c jal, 40065768 swc1
    f[5] = static_cast<float>(-::kernel::getDrawScreenHeight() - 16);  // 40065764 jal, 40065780 swc1
    f[6] = static_cast<float>(::kernel::getDrawScreenWidth());         // 4006577c jal, 40065790 swc1
    f[7] = static_cast<float>(::kernel::getDrawScreenHeight());        // 4006578c jal, 400657ac swc1
    f[15] = 1.0f;                                                      // 400657a8 swc1 f0,60
}

// Exact port of kprintfSJIS (RETAIL MANAGER 0x40215D20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40214E78 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UNRECOVERABLE: the .bss text buffer's CAPACITY — the binary calls unbounded `vsprintf`, so
//   no size is encoded in the code. CHOICE (a choice, not a derived fact): the same bound
//   kPrintf above chose, the bytes left in section 13 after the buffer,
//   0x40342EC0 - 0x4032BA78 = 0x17448. Tie-breaker: the two functions share the buffer, so
//   they must share the bound.
inline void kprintfSJIS(int32_t x, int32_t y, const char* fmt, ...) {
    if (printfContext() == 0)
        return;  // 40064e88/ec8

    float ctx[16];
    ctx[0] = ctx[2] = static_cast<float>(x);  // 40064ed0-ed4, e7a50000/0008
    ctx[1] = ctx[3] = static_cast<float>(y);  // 40064edc-ee0, e7a40004/000c
    ctx[8] = kColorR;
    ctx[9] = kColorG;
    ctx[10] = kColorB;
    ctx[11] = kColorA;
    std::memcpy(&ctx[12], &kColorAlpha, 4);  // an INT word
    const int32_t zeroWord = 0;
    std::memcpy(&ctx[13], &zeroWord, 4);  // 40064f04 sw zero,52(sp)

    int32_t layer = ::kernel::iosDlGetLayer();           // 40064f20
    std::memcpy(&ctx[14], &layer, 4);                    // 40064f2c sw v0,56(sp) — INT word
    const int32_t w1 = ::kernel::getDrawScreenWidth();   // 40215dd0
    ctx[4] = static_cast<float>(-w1 - 16);               // 40064f30-f44
    const int32_t h1 = ::kernel::getDrawScreenHeight();  // 40215de8
    ctx[5] = static_cast<float>(-h1 - 16);               // 40064f48-f5c
    const int32_t w2 = ::kernel::getDrawScreenWidth();   // 40215e00
    ctx[6] = static_cast<float>(w2);                     // 40064f60-f6c
    const int32_t h2 = ::kernel::getDrawScreenHeight();  // 40215e10
    ctx[15] = 1.0f;                                      // 40064f78-f80
    ctx[7] = static_cast<float>(h2);                     // 40064f70-f88
    layer = ::kernel::iosDlGetLayer();                   // 40064f84
    std::memcpy(&ctx[14], &layer, 4);                    // 40064f9c — the second write

    char* const textBuffer = reinterpret_cast<char*>(&kprintfTextBuffer());
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuffer, 0x17448, fmt, args);  // 40064f98 jal vsprintf
    va_end(args);

    ::manager::kPrintfDrawText(ctx, textBuffer,
                               &::kernel::iosGetFontIDWithSJIS);  // 40064fac
}

// Exact port of kSetTex (PREVIEW MANAGER 0x402156E0)
// UPGRADED: mods -- kSetTex is hookable
inline void kSetTex(int32_t texHandle) {
    AOM_MOD_HOOK(kSetTex, texHandle);
    printfTexHandle() = texHandle;
}

struct TextColor {
    int32_t r, g, b, a, extra;
};

// Exact port of kColor (PREVIEW MANAGER 0x402156F0)
// UPGRADED: mods -- kColor is hookable
// UNRECOVERABLE: the ORDER of the integer parameter relative to the four float parameters.
//   PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the integer
//   arrives in a0 and the floats in f12..f15 no matter where the int sits in the C parameter
//   list — kColor(float,float,float,float,int) and kColor(int,float,float,float,float)
//   compile to byte-identical PS2 code, and no disassembly of this function can separate
//   them.  CHOICE (labelled as a choice, not as a derived fact): the integer goes LAST.
//   Tie-breaker, taken from kColor's OWN call sites so that every one of them agrees (the
//   pools are NOT independent on the x64 host, so the choice does change generated code):
//     * GAMECORE 0x40107F38 in GAMEUTIL_disp_col_plane_info_debug
//       [R_MIPS_26 name='kColor' sym.addr=0x000156f0, sym.sect=0 runtime-linked -> the NAME
//        is authoritative] sets a0 = 0 at 0x40107F18 (`daddu a0,zero,zero`) and f12=0.6f,
//       f13=1.0f, f15=1.0f, f14=0.6f (the last in the 0x40107F3C delay slot) — the tree's
//       existing spelling of that site is kColor(0.6f, 1.0f, 0.6f, 1.0f, 0).
//     * src/manager/model/model_init_dispatch.h:41,46 already reaches kColor through a
//       five-parameter `kColorFn(..., 0)` whose integer is likewise last.
//   Both existing kColor call sites therefore already place the integer fifth; putting it
//   first would require editing them and would gain nothing.
inline void kColor(float r, float g, float b, float a, int32_t alpha) {
    AOM_MOD_HOOK(kColor, r, g, b, a, alpha);
    kColorAlpha = alpha;
    kColorR = r;
    kColorG = g;
    kColorB = b;
    kColorA = a;
}
