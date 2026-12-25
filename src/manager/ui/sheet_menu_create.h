inline void createMenu(int32_t* mw, int32_t cb);
// link/link_bridges.h; extern "C" inside the namespace names the same C function.
extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1, int32_t a2);
// Forward decls: defined in window/window.h and particle/particle_system.h (same TU
// via the umbrella includes; same non-inline-decl-before-inline-def pattern as
// window.h's windowSetCursorPosInternal).
void windowCursorBlink(uint32_t* out, const uint32_t* rgba);
int32_t windowSpriteNoTex(int32_t window, const float* rect, const uint32_t* blink, float z);
void windowFontColor(uint8_t* windowHandle, uint8_t* colorData);
void windowPrintf(uint8_t* win, const char* fmt, float x, float y, ...);
inline void windowSpriteMenuArrow(int32_t window, int32_t x, int32_t y16);
// Menu color rows (MANAGER sect6 .data 0x40313130..0x4031319F, SEEDED — storage with the
// measured seed in src/link/link_globals.cpp; see create_menu.h).  C linkage: same entity.
extern "C" const uint32_t aom_menuColorTable[28];

// Exact port of createSheetMenu (PREVIEW MANAGER 0x402C86D0)
// UPGRADED: mods -- createSheetMenu is hookable
inline void createSheetMenu(int32_t* mw, int32_t cb) {
    AOM_MOD_HOOK(createSheetMenu, mw, cb);
    mw[12] = mw[0];  // 40118714
    mw[13] = mw[1];  // 40118718
    void* alloc =
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(mw[3]) * 0x48, 4);  // jal 0x40003848 (40118720)
    mw[21] = mw[6];  // 40118740 (mw[6] reload 40118730)
    mw[16] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            menuDestroyCallback);  // 40118744 — menuDestroyCallback, destroy cb (ported below); THE dropped store
    mw[22] = 1;                       // 4011874c
    mw[17] = mw[10];                  // 40118750
    mw[14] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(alloc));  // 40118754 (arena, <4GB exact)
    mw[15] = mw[3];                                                     // 40118758
    mw[18] = cb;                                                        // 4011875c
    mw[20] = 1;                                                         // 40118764 (blez delay slot — unconditional)
    if (mw[3] > 0) {                                                    // 40118760
        int32_t* item = static_cast<int32_t*>(alloc);                   // s0
        for (int32_t i = 0; i < mw[15]; ++i, item += 0x48 / 4) {        // bound RELOADS mw[15] (401187d4)
            ::kernel::iosSPrintf(
                reinterpret_cast<char*>(item),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::fmtSheetName)),
                i);                   // jal 0x40006138 (40118778), "sheet_%02d"
            item[0x20 / 4] = i;       // 40118780
            item[0x24 / 4] = i;       // 40118784
            item[0x28 / 4] = *::kernel::ps2mem::ps2ptr<const int32_t>(
                static_cast<uint32_t>(mw[2] + mw[4] + mw[5] * i));                          // 40118788..401187ac
            item[0x2C / 4] = 0;                                                             // 401187a8
            item[0x30 / 4] = 0;                                                             // 401187b0
            item[0x34 / 4] = 0;                                                             // 401187b4
            item[0x38 / 4] = mw[8];                                                         // 401187b8/c0
            item[0x3C / 4] = mw[9];                                                         // 401187c0/c8
            item[0x40 / 4] = 0;                                                             // 401187c4
            item[0x44 / 4] = mw[7];                                                         // 401187cc/d0
        }
    }
    createMenu(mw + 11, cb);  // tail j 0x402C5730 (40118804), a0 = &mw[11]
}

// Exact port of menuScrollBlockAlloc (PREVIEW MANAGER 0x402C8AA8)
// Name invented: not in the binary
// UPGRADED: mods -- menuScrollBlockAlloc is hookable
inline void* menuScrollBlockAlloc(::kernel::Partition ptn) {
    AOM_MOD_HOOK(menuScrollBlockAlloc, ptn);
    void* p = ::kernel::iosMallocAlign(ptn, 12, 4);  // jal 0x40003848 (40118ab8), a0 forwarded
    uint8_t tmp[12];
    std::memset(tmp, 0, 12);  // jal memset (40118acc); s0=v0 delay-copies the PREVIOUS v0 (the alloc)
    std::memcpy(p, tmp, 8);   // ldl/ldr 40118ad8/dc -> sdl/sdr 40118ae4/e8
    *(reinterpret_cast<int32_t*>(p) + 2) = *reinterpret_cast<const int32_t*>(tmp + 8);  // lw 40118ae0 / sw 40118af0
    return p;                                                                           // v0 = s0 (40118ad4)
}

// Exact port of menuScrollArrowDraw (PREVIEW MANAGER 0x402C8B00)
// Name invented: not in the binary
// UPGRADED: mods -- menuScrollArrowDraw is hookable
inline void menuScrollArrowDraw(int32_t a0_dead, int32_t win) {
    AOM_MOD_HOOK(menuScrollArrowDraw, a0_dead, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    int32_t* sc =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(w->initWork));  // 40118b2c lw (scroll block)
    const float xBase = w->clientRect[2];                                            // f20 40118b30
    int32_t* md = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(w->userData));  // 40118b34 lw
    const float yBase = w->clientRect[3];                                           // f21 40118b3c (jal delay slot)
    uint32_t blink[4];
    windowCursorBlink(blink, aom_menuColorTable + 0x50 / 4);  // jal 0x402CC2C0 (40118b38); a1 = 0x40313180
    if (sc[2] > 0) {                                          // 40118b40/64
        float rect[4];
        rect[0] = xBase - 6.0f;                                 // 40118b80/90 (0x40c00000)
        rect[1] = 2.0f - w->scrollY;                            // 40118b6c/88/94 (0x40000000)
        rect[2] = 4.0f;                                         // 40118b8c (0x40800000)
        rect[3] = 4.0f;                                         // 40118b84
        // built at sp+0x20, ldl/ldr-copied to sp+0x10 (40118b98..40118bb4)
        windowSpriteNoTex(win, rect, blink, 16777215.0f);  // jal 0x402CEB00 (40118bb8)
    }
    if (sc[2] + sc[0] < md[4]) {  // 40118bc0..d4 (sc[2] reloaded after the call)
        float rect[4];
        rect[0] = xBase - 6.0f;                                           // 40118bfc/c1c
        rect[1] = (yBase - w->scrollY) - 6.0f;                            // 40118bdc/f0/c18/c20
        rect[2] = 4.0f;                                                   // 40118c14
        rect[3] = 4.0f;                                                   // 40118c0c
        // built at sp+0x30, ldl/ldr-copied to sp+0x20 (40118c24..40118c40)
        windowSpriteNoTex(win, rect, blink, 16777215.0f);  // jal 0x402CEB00 (40118c44)
    }
}

inline void menuDestroyCallback(int32_t a0, int32_t* md);  // defined below (address order kept)

// Exact port of menuControlDrawCallback (PREVIEW MANAGER 0x402C8CB0)
// Name invented: not in the binary
// UPGRADED: mods -- menuControlDrawCallback is hookable
inline void menuControlDrawCallback(int32_t ctl) {
    AOM_MOD_HOOK(menuControlDrawCallback, ctl);
    const ::manager::WindowControl* const c =
        ::kernel::ps2mem::ps2ptr<::manager::WindowControl>(static_cast<uint32_t>(ctl));
    int32_t* rec =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(c->itemRecord)));  // 40118cc4 (s1)
    const int32_t win = static_cast<int32_t>(c->window.addr);                                           // 40118cc8 (s0)
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    const int32_t cb = rec[5];  // 40118ccc (+0x14)
    if (cb != 0) {              // jalr 40118cdc (win, ctl, rec)
        aomcc_ui_execCodeWord("menu rec+0x14", static_cast<uint32_t>(cb), win, ctl,
                              static_cast<int32_t>(static_cast<std::uintptr_t>(
                                  static_cast<uint32_t>(static_cast<int32_t>(c->itemRecord)))));
    }
    const uint64_t fl = w->flags;                                 // 40118ce4
    if (((fl >> 2) & 1) != 0) {                                   // 40118ce8..f4 (dsll 30/dsra32/andi)
        if (rec[8] != 0) {                                        // 40118cfc/d00 (+0x20)
            windowSpriteMenuArrow(win,
                                  static_cast<int32_t>(w->clientRect[2]),  // cvt.w.s 40118d10
                                  rec[1] << 4);                            // 40118d20; tail j 0x402C9BF0 (40118d28)
        }
    }
}

// Exact port of menuWindowDestroyCallback (PREVIEW MANAGER 0x402C8C70)
// Name invented: not in the binary
// UPGRADED: mods -- menuWindowDestroyCallback is hookable
inline void menuWindowDestroyCallback(int32_t a0_dead, int32_t win) {
    AOM_MOD_HOOK(menuWindowDestroyCallback, a0_dead, win);
    ::manager::WindowClass* const winObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(win));
    int32_t* md = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(winObj->userData));  // 40118c80 lw s0,992(a0)
    const int32_t fn = md[5];                                           // 40118c84 lw v0,20(s0)
    md[8] = 0;                                                          // 40118c90 (branch delay, always)
    if (fn != 0) {                                                      // 40118c8c
        aomcc_ui_execCodeWord("menu md[5]", static_cast<uint32_t>(fn), win,
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(md)), 0);  // jalr 40118c94
    }
    md[10] = 0;  // 40118c9c
}

// Exact port of menuDestroyCallback (PREVIEW MANAGER 0x402C8D48)
// Name invented: not in the binary
// UPGRADED: mods -- menuDestroyCallback is hookable
inline void menuDestroyCallback(int32_t a0, int32_t* md) {
    AOM_MOD_HOOK(menuDestroyCallback, a0, md);
    const int32_t fn = md[6];  // 40118d58 lw v0,24(s0)
    if (fn != 0) {             // beql 40118d5c (delay slot taken-only)
        aomcc_ui_execCodeWord("menu md[6]", static_cast<uint32_t>(fn), a0,
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(md)), 0);  // jalr 40118d64
    }
    ::kernel::iosFree(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(md[3])));  // lw 40118d6c; tail j 0x40003B38 (40118d78)
}

// Exact port of paramMenuScrollBlockAlloc (PREVIEW MANAGER 0x402C8D80)
// Name invented: not in the binary
// UPGRADED: mods -- paramMenuScrollBlockAlloc is hookable
inline void* paramMenuScrollBlockAlloc(::kernel::Partition ptn) {
    AOM_MOD_HOOK(paramMenuScrollBlockAlloc, ptn);
    void* p = ::kernel::iosMallocAlign(ptn, 12, 4);  // jal 0x40003848 (40118d90), a0 forwarded
    uint8_t tmp[12];
    std::memset(tmp, 0, 12);  // jal memset (40118da4); s0 delay-copies the alloc v0
    std::memcpy(p, tmp, 8);   // ldl/ldr 40118db0/b4 -> sdl/sdr 40118dbc/c0
    *(reinterpret_cast<int32_t*>(p) + 2) = *reinterpret_cast<const int32_t*>(tmp + 8);  // lw 40118db8 / sw 40118dc8
    return p;                                                                           // v0 = s0 (40118dac)
}

// Exact port of paramMenuDestroyCallback (PREVIEW MANAGER 0x402C8DD8)
// Name invented: not in the binary
// UPGRADED: mods -- paramMenuDestroyCallback is hookable
// Symtab-absent window destroy callback — the value createParamMenu stores into wp+0x6C.
// a0 is DEAD (overwritten by a1 at entry, 0x40118DDC); a1 = window.  Calls md[3] (param
// mw[3]) with (win, md), then clears md[12].
inline void paramMenuDestroyCallback(int32_t a0_dead, int32_t win) {
    AOM_MOD_HOOK(paramMenuDestroyCallback, a0_dead, win);
    ::manager::WindowClass* const winObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(win));
    int32_t* md = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(winObj->userData));  // 40118de8 lw s0,992(a0)
    const int32_t fn = md[3];                                           // 40118dec lw v0,12(s0)
    if (fn != 0) {                                                      // 40118df0
        aomcc_ui_execCodeWord("param mw[3]", static_cast<uint32_t>(fn), win,
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(md)), 0);  // jalr 40118df8
    }
    md[12] = 0;  // 40118e00
}

// Exact port of numDialogTextBufferAlloc (PREVIEW MANAGER 0x402C8E18)
// Name invented: not in the binary
// UPGRADED: mods -- numDialogTextBufferAlloc is hookable
// Symtab-absent instance-data alloc callback — the value createNumDialog stores into
// wp+0x60.  iosMallocAlign(forwarded partition, 0x100, 4), zero-terminate byte 0
// (the num-input text buffer).
inline void* numDialogTextBufferAlloc(::kernel::Partition ptn) {
    AOM_MOD_HOOK(numDialogTextBufferAlloc, ptn);
    void* p = ::kernel::iosMallocAlign(ptn, 0x100, 4);  // jal 0x40003848 (40118e24), a0 forwarded
    *static_cast<char*>(p) = 0;                         // sb 40118e30
    return p;
}

// Exact port of numDialogDrawCallback (PREVIEW MANAGER 0x402C8E40)
// Name invented: not in the binary
// UPGRADED: mods -- numDialogDrawCallback is hookable
inline void numDialogDrawCallback(int32_t a0_dead, int32_t win) {
    AOM_MOD_HOOK(numDialogDrawCallback, a0_dead, win);
    // Font-color block @0x40319890 (sect10 file_off 0x118F40+0x5150): {FF,FF,FF,80,1,0,0,0}.
    static const uint32_t dialogFontColor[8] = {0xFF, 0xFF, 0xFF, 0x80, 1, 0, 0, 0};
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(win));
    ::manager::WindowClass* const wObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(w);
    float rect[4];
    std::memset(rect, 0, 16);  // jal memset (40118e58) sp+0..0xF
    rect[3] = 16.0f;           // 40118e9c (0x41800000)
    windowSpriteNoTex(win, rect, aom_menuColorTable + 0x10 / 4,
                      16777215.0f);  // jal 0x402CEB00 (40118eac); a2 = 0x40313140, f12 = 0x4b7fffff
    // The binary ld/sd-copies the 32-byte block to sp+0x10 (40118e7c..40118eb0) and passes
    // that stack copy; windowFontColor memcpy's 32 bytes out of it.
    uint8_t colBuf[32];
    std::memcpy(colBuf, dialogFontColor, 32);
    windowFontColor(reinterpret_cast<uint8_t*>(w), colBuf);                 // jal 0x402CEAD8 (40118eb8)
    const float x = (wObj->clientRect[2] - 77.0f) - 2.0f;                   // 40118ec0/dc/f0 (0x429a0000, 0x40000000)
    windowPrintf(reinterpret_cast<uint8_t*>(w),
                 ::kernel::ps2mem::ps2ptr<const char>(
                     static_cast<std::uint32_t>(cell::manager::strInputFmt11)),  // "%11s" (1:1-mapped)
                 x, 2.0f,                                                        // f12; f13 = 2.0f (40118ee4)
                 reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(
                     wObj->initWork)))));  // a2 = instance text buffer (40118ee0); jal 0x402C9670 (40118eec)
}
