#pragma once

#include <cstdint>
#include "../input/pad_manager_data.h"
#include <cstring>
#include "../window/window.h"              // windowGetCursorPos / windowCreate / windowSetCursorPosOnWindow
#include "../window/window_add_control.h"  // windowAddControl
#include "../window/window_class_struct.h"

// Menu color rows (MANAGER sect6 .data 0x40313130..0x4031319F, SEEDED nonzero — the 1:1
// arena is zero-filled on the host, so the seed lives as a named global; storage in
// src/link/link_globals.cpp, bits read from MANAGER.XFF sect6 file_off 0x10E280+0x96B0).
extern "C" const uint32_t aom_menuColorTable[28];
extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1,
                                         int32_t a2);  // link_bridges.h

namespace manager {

inline void createMenu(int32_t* mw, int32_t cb);  // defined below (binary address order kept)

// Exact port of menuWindowProc (PREVIEW MANAGER 0x402C4EE0)
// Name invented: not in the binary
// UPGRADED: mods -- menuWindowProc is hookable
inline void menuWindowProc(int32_t a0 /*node — a0 saved nowhere, never read*/, int32_t win) {
    AOM_MOD_HOOK(menuWindowProc, a0, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    int32_t* sc = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(w->initWork)));  // 40114ef4 (sp+16)
    int32_t* mw =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(w->userData)));  // 40114ef8 (s0)
    uint64_t* flagsP = &w->flags;
    const uint64_t flags = *flagsP;                  // 40114f00/f18
    mw[9] = static_cast<int32_t>((flags >> 2) & 1);  // 40114f10 (bit 2)
    if (((flags >> 2) & 1) == 0)
        return;    // 40114f28 (beql)
    float pos[4];  // sp+0 (see ⚠ above)
    uint8_t* h =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(w->handle)));  // reloaded per jal
    if (((flags >> 9) & 1) != 0) {                                                              // 40114f30..3c (bit 9)
        *flagsP = flags & ~static_cast<uint64_t>(0x200);                                        // 40114f4c/54
        pos[0] = w->scrollX + w->rect[2] * 0.5f;                                                // 40114f5c..6c
        pos[1] = w->scrollY + static_cast<float>(mw[10] << 4);                                  // 40114f70..88
        windowSetCursorPosOnWindow(h, pos);                                                           // jal 40114f8c
        return;  // 40114f94 -> epilogue
    }
    if (((flags >> 3) & 1) != 0) {                                                         // 40114fa0..ac (bit 3)
        const int32_t wheel = static_cast<int32_t>(w->wheelDelta);                         // 40114fb4..bc (cvt.w.s, s1)
        windowGetCursorPosOnWindow(h, pos);                                                // jal 40114fc0
        int32_t row = static_cast<int32_t>(pos[1]);                                        // 40114fc8/d0
        if (row < 0)
            row += 15;        // 40114fdc..e4 (movn)
        row >>= 4;            // 40114fe8
        sc[1] = row + sc[2];  // 40114fec/f0
        if (sc[1] < sc[2])
            sc[1] = sc[2];  // 40115000..0c
        if (sc[2] + sc[0] - 1 < sc[1])
            sc[1] = sc[2] + sc[0] - 1;  // 40115018..30
        if (wheel != 0) {               // 40115034
            sc[2] -= wheel;             // 4011503c..44
            if (sc[2] < 0)
                sc[2] = 0;  // 40115050/58
            if (mw[4] - sc[0] < sc[2])
                sc[2] = mw[4] - sc[0];  // 40115064..78
        }
    }
    // Pad section (4011507c..): padManagerData, sect6 sym_idx 1754.
    const ::kernel::IosPadData* P = &::manager::padManagerData()->state;
    // Folds the four identical loop pairs (401150e8, 401151ec, 40115314, 40115490); the first
    // three share the snap at 401153a0, the fourth carries its own copy at 40115510.
    auto normalizeAndSnap = [&]() {
        while (sc[1] < sc[2])
            sc[2] -= 1;  // 40115108 loop
        while (sc[2] + sc[0] - 1 < sc[1])
            sc[2] += 1;                                           // 40115138 loop
        pos[1] = static_cast<float>(((sc[1] - sc[2]) << 4) + 8);  // 401153a8..c4
        windowSetCursorPosOnWindow(h, pos);                       // jal 401153c8
    };
    // The pad arms; each returns to the scroll store at 40115550 (tail).
    [&]() {
        if ((P->held & ::kernel::kIosPadR1) == 0) {        // 40115084..8c
            if ((P->repeat & ::kernel::kIosPadUp) != 0) {  // 40115094..9c (UP)
                if (16.0f < pos[1]) {                      // 401150a4..b0 (c.olt)
                    pos[1] -= 16.0f;                       // 401150b8/401151b4
                    windowSetCursorPosOnWindow(h, pos);    // jal 401151b8
                    return;                                // 401151c0
                }
                sc[1] -= 1;  // 401150c8..d4 (delay slot always)
                if (sc[1] < 0)
                    sc[1] = mw[4] - 1;  // 401150d0/d8..e4
                normalizeAndSnap();
                return;  // 401153d0
            }
            if ((P->repeat & ::kernel::kIosPadDown) != 0) {            // 40115170..74 (DOWN)
                if (pos[1] < static_cast<float>((sc[0] << 4) - 16)) {  // 4011517c..98
                    pos[1] += 16.0f;                                   // 401151a0..b4
                    windowSetCursorPosOnWindow(h, pos);                // jal 401151b8
                    return;
                }
                sc[1] += 1;  // 401151c8/cc
                if (!(sc[1] < mw[4]))
                    sc[1] = 0;  // 401151d0..e4
                normalizeAndSnap();
                return;
            }
        }
        if ((P->repeat & ::kernel::kIosPadLeft) != 0 ||
            ((P->held & ::kernel::kIosPadR1) != 0 &&
             (P->repeat & ::kernel::kIosPadUp) != 0)) {  // 40115274..98 (page up)
            if (sc[1] == 0) {                            // 401152a0
                sc[1] = mw[4] - 1;                       // 401152a8..b0
                sc[2] = mw[4] - sc[0];                   // 401152b4..c8
            } else {
                sc[1] -= sc[0];  // 401152d0/d4
                sc[2] -= sc[0];  // 401152d8..e8
                if (sc[1] < 0)
                    sc[1] = 0;  // 401152f0..fc
                if (sc[2] < 0)
                    sc[2] = 0;  // 40115304..10
            }
            normalizeAndSnap();  // 40115314..401153cc
            return;              // 401153d0
        }
        if ((P->repeat & ::kernel::kIosPadRight) != 0 ||
            ((P->held & ::kernel::kIosPadR1) != 0 &&
             (P->repeat & ::kernel::kIosPadDown) != 0)) {  // 401153d8..fc (page down)
            if (sc[1] == mw[4] - 1) {                      // 40115404..10
                sc[1] = 0;                                 // 40115418
                sc[2] = 0;                                 // 40115424 (delay slot)
            } else {
                sc[1] += sc[0];  // 40115428/2c
                sc[2] += sc[0];  // 40115430..40
                if (!(sc[1] < mw[4]))
                    sc[1] = mw[4] - 1;  // 40115444..60
                if (!(sc[2] < mw[4] - sc[0]))
                    sc[2] = mw[4] - sc[0];  // 40115464..84
            }
            normalizeAndSnap();  // 40115490..40115544
        }
    }();
    w->scrollY = static_cast<float>((-sc[2]) << 4);  // 40115550..64
}

// Exact port of menuItemActionCallback (PREVIEW MANAGER 0x402C5580)
// Name invented: not in the binary
// UPGRADED: mods -- menuItemActionCallback is hookable
inline void menuItemActionCallback(int32_t ctl) {
    AOM_MOD_HOOK(menuItemActionCallback, ctl);
    const uintptr_t c = static_cast<uintptr_t>(static_cast<uint32_t>(ctl));
    ::manager::WindowControl* const wc = reinterpret_cast<::manager::WindowControl*>(c);
    const int32_t win = static_cast<int32_t>(wc->window.addr);  // 40115598 (saved sp+0)
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    int32_t* rec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(wc->itemRecord));  // 4011559c (s1)
    int32_t* md = reinterpret_cast<int32_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(w->userData))));  // 401155ac (s2, delay slot)
    const int32_t cb0 = rec[6];                                           // 401155a4 (+0x18)
    if (cb0 != 0) {                                                       // jalr 401155b4 (win, ctl, rec)
        aomcc_ui_execCodeWord("menu rec+0x18", static_cast<uint32_t>(cb0), win, ctl,
                              static_cast<int32_t>(static_cast<std::uintptr_t>(static_cast<uint32_t>(wc->itemRecord))));
    }
    int32_t ev = wc->hitFlags;                           // 401155bc
    if ((ev & 1) != 0 && md[11] != 0) {                  // 401155c4 (beql) / 401155d0
        md[10] = rec[1];                                 // 401155d8/e4 (jal delay slot)
        windowCursorBlink(&wc->backColorR,
                          reinterpret_cast<uint32_t*>(&wc->hoverBackColorRG));  // jal 0x402CC2C0 (401155e0)
        wc->foreColorRG = wc->hoverForeColorRG;                                 // 401155e8/f4
        wc->foreColorBA = wc->hoverForeColorBA;                                 // 401155ec/f8
        wc->unused_fontColor5 = wc->unused_hoverFontColor5;                     // 401155f0/fc
        ev = wc->hitFlags;                                                      // 40115604 (reload, delay slot)
    } else {                                         // 40115608/4011560c
        wc->backColorRG = wc->normalBackColorRG;
        wc->backColorBA = wc->normalBackColorBA;
        wc->foreColorRG = wc->normalForeColorRG;
        wc->foreColorBA = wc->normalForeColorBA;
        wc->unused_fontColor5 = wc->unused_normalFontColor5;  // 4011562c
    }
    if ((ev & kWindowHitDecide) != 0) {  // 40115630..3c
        const int32_t cb1 = rec[7];  // 40115644 (+0x1C)
        if (cb1 != 0) {              // jalr 40115654 (win, ctl, rec)
            aomcc_ui_execCodeWord(
                "menu rec+0x1C", static_cast<uint32_t>(cb1), win, ctl,
                static_cast<int32_t>(static_cast<std::uintptr_t>(static_cast<uint32_t>(wc->itemRecord))));
        }
        if (rec[8] != 0) {  // 4011565c/60 (+0x20 submenu work)
            uint8_t* h = ::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<int32_t>(w->handle)));  // 40115670/401156a8
            float pos[4];
            windowGetCursorPosOnWindow(h, pos);  // jal 0x402CEF80 (4011566c)
            pos[0] += 56.0f;                     // 40115690 (0x42600000)
            pos[1] += 32.0f;                     // 40115698 (0x42000000)
            windowSetCursorPosOnWindow(h, pos);  // jal 0x402CEFB8 (401156a4)
            createMenu(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(rec[8]))),
                       static_cast<int32_t>(reinterpret_cast<uintptr_t>(md)));  // jal 0x402C5730 (401156b0)
        } else if (rec[9] == 0) {                                               // 401156c0/c4 (+0x24)
            int32_t* m = md;                                                    // 401156cc
            while (m != nullptr) {                                              // 401156d0 (beql) / 401156ec (bnel)
                windowCloseRequest(static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(m[0]))
                        ->window.addr));  // jal 0x402CF118 (401156e0/e4)
                m = reinterpret_cast<int32_t*>(
                    static_cast<uintptr_t>(static_cast<uint32_t>(m[7])));  // 401156e8 (md[7] = cb = parent md)
            }
        }
    } else if ((ev & kWindowHitCancel) != 0) {  // 40115700/04/08
        windowCloseRequest(win);          // jal 0x402CF118 (40115710/14)
    }
}

// Exact port of createMenu (RETAIL MANAGER 0x402D33C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C5730 -- the draw-screen size
// UPGRADED: mods -- createMenu is hookable
inline void createMenu(int32_t* mw, int32_t cb) {
    AOM_MOD_HOOK(createMenu, mw, cb);
    if (mw[8] != 0)
        return;           // 40115764/68
    int32_t cnt = mw[4];  // 40115770 (s4, saved once)
    if (cnt == 0)
        return;                       // 40115774
    int32_t maxLen = 0, hasMark = 0;  // s2 / s5
    if (cnt > 0) {                    // 4011577c blez
        int32_t off = 0;
        for (int32_t n = cnt; n > 0; --n, off += 0x48) {
            const int32_t* it = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mw[3])) +
                                                                 off);  // mw[3] reloaded per iter (401157a8)
            const int32_t l = static_cast<int32_t>(std::strlen(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(it[0x28 / 4]))));  // jal strlen 401157a0
            if (maxLen < l)
                maxLen = l;  // movn 401157b4
            if (it[0x40 / 4] != 0)
                hasMark = 1;  // movn 401157c8 (delay slot, every iter)
        }
    }
    const int32_t cw = maxLen + hasMark;                        // s0 401157d0
    const int32_t sw48 = ::kernel::getDrawScreenWidth() - 48;   // s1 401157cc/d8
    const int32_t sh48 = ::kernel::getDrawScreenHeight() - 48;  // s2 401157d4/e4
    float cur[4];
    windowGetCursorPos(cur);              // 401157e0
    const int32_t cw7 = cw * 7;           // 401157e8/ec (sll 3 - subu)
    const int32_t halfW = sw48 >> 1;      // 401157f0
    const int32_t halfH = sh48 >> 1;      // 4011580c
    const int32_t ch16 = cnt << 4;        // 40115800 (uses saved s4)
    float wF = static_cast<float>(cw7);   // sp+8   40115824
    float hF = static_cast<float>(ch16);  // sp+0xC 4011582c
    float px = cur[0], py = cur[1];
    if (static_cast<float>(halfW - cw7 - 24) < px)  // c.olt 40115820 / bc1f
        px = static_cast<float>(halfW - cw7 - 24);
    if (px < static_cast<float>(24 - halfW))  // bc1tl 4011584c
        px = static_cast<float>(24 - halfW);
    if (static_cast<float>(halfH - ch16 - 24) < py)  // 40115868
        py = static_cast<float>(halfH - ch16 - 24);
    if (py < static_cast<float>(24 - halfH))  // bc1tl 40115888
        py = static_cast<float>(24 - halfH);
    if (static_cast<float>(sw48) < wF)
        wF = static_cast<float>(sw48);  // bc1tl 401158a0
    if (static_cast<float>(sh48) < hF)
        hF = static_cast<float>(sh48);  // bc1tl 401158b8

    // Window params, 0x70 bytes built at sp+0x80 then block-copied to sp+0x10 (401159a0..e0).
    // +0x18 / +0x1C are never written by the binary — left unwritten here too.
    uint8_t wps[0x70];
    int32_t* wpi = reinterpret_cast<int32_t*>(wps);
    float* wpf = reinterpret_cast<float*>(wps);
    wpi[0x00 / 4] = mw[1];                           // 401158f8
    wpi[0x04 / 4] = mw[2];                           // 40115900
    wpf[0x08 / 4] = px + static_cast<float>(halfW);  // 40115908/40
    wpf[0x0C / 4] = py + static_cast<float>(halfH);  // 40115910/44
    wpf[0x10 / 4] = wF;                              // 40115938
    wpf[0x14 / 4] = hF;                              // 40115948
    wpi[0x20 / 4] = 0xC0;                            // 4011595c
    wpi[0x24 / 4] = 0xC0;                            // 40115960
    wpi[0x28 / 4] = 0xC0;                            // 4011594c
    wpi[0x2C / 4] = 0x80;                            // 40115994
    wpi[0x30 / 4] = 0;                               // 40115964..40115978
    wpi[0x34 / 4] = 0;
    wpi[0x38 / 4] = 0;
    wpi[0x3C / 4] = 0;
    wpi[0x40 / 4] = 0;
    wpi[0x44 / 4] = 0;
    wpi[0x48 / 4] = 1;      // 4011597c
    wpi[0x4C / 4] = 1;      // 40115980
    wpi[0x50 / 4] = 1;      // 40115950
    wpi[0x54 / 4] = 12;     // 40115930
    wpi[0x58 / 4] = mw[4];  // 40115954 (t2 reload 40115914)
    // 32-bit PS2 pointer cell (the binary stores s3 = mw).  Menu works live in the 1:1
    // arena (<4GB) where this truncation is exact.
    wpi[0x5C / 4] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mw));  // 40115984
    wpi[0x60 / 4] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            menuScrollBlockAlloc);  // 40115958 — menuScrollBlockAlloc, instance-data alloc cb (ported: sheet_menu_create.h)
    wpi[0x64 / 4] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            menuWindowProc);  // 40115988 — menuWindowProc, menu window proc (ported above)
    wpi[0x68 / 4] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            menuScrollArrowDraw);  // 4011598c — menuScrollArrowDraw, scroll-arrow draw cb (ported: sheet_menu_create.h)
    wpi[0x6C / 4] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            menuWindowDestroyCallback);  // 40115990 — menuWindowDestroyCallback, destroy cb (ported: sheet_menu_create.h)
    uint8_t wpd[0x70];
    std::memcpy(wpd, wps, 0x70);  // ld/sd copy loop 401159a0..e0
    int32_t parentVal = 0;        // 401159ec
    if (cb != 0)
        parentVal = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(cb));  // 401159f0 lw a1,0(v1)
    mw[0] = windowCreate(wpd, parentVal, 1);                     // jal 0x402CE628 (401159f8); sw 40115a0c

    // Per-item controls (40115a30..40115b88).  Loop bound reloads mw[4] each iteration.
    {
        int32_t off = 0;
        for (int32_t i = 0; i < mw[4]; ++i, off += 0x48) {
            int32_t* it = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mw[3])) +
                                                     off);  // mw[3] reload 40115a30
            if (it[0x24 / 4] == -1)
                it[0x24 / 4] = i;  // beql 40115a40
            if (it[0x20 / 4] == -1)
                it[0x20 / 4] = i;  // beql 40115a50
            // Control params, 0x60 bytes at sp+0xF0 copied to sp+0x80 (40115af4..40115b24).
            // +0x1C / +0x58 / +0x5C are never written by the binary.
            uint8_t cps[0x60];
            int32_t* cpi = reinterpret_cast<int32_t*>(cps);
            float* cpf = reinterpret_cast<float*>(cps);
            cpi[0x00 / 4] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(it));  // 40115a5c (arena item, <4GB)
            cpi[0x04 / 4] = it[0x20 / 4];                                           // 40115a84
            cpi[0x08 / 4] = 0;                                                      // 40115a88
            cpi[0x0C / 4] = 0;                                                      // 40115a94
            cpf[0x10 / 4] = static_cast<float>(i << 4);                             // 40115a8c
            cpi[0x14 / 4] = 0;                                                      // 40115a9c (jal delay slot)
            cpf[0x18 / 4] = 16.0f;                                                  // 40115a90 (0x41800000)
            std::memset(cps + 0x20, 0, 16);  // jal memset 40115a98 (sp+0x110, 0, 16)
            cpi[0x30 / 4] = 0x80;            // 40115aa4/b0/b8/c0
            cpi[0x34 / 4] = 0x80;
            cpi[0x38 / 4] = 0x80;
            cpi[0x3C / 4] = 0x80;
            cpi[0x40 / 4] = 1;             // 40115aa8
            cpi[0x44 / 4] = it[0x28 / 4];  // 40115ae4 (name cell copied verbatim)
            cpi[0x48 / 4] =
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(it + 0x20 / 4));  // 40115ae0 (it+0x20, arena)
            cpi[0x4C / 4] = 0;                                                     // 40115af0
            cpi[0x50 / 4] = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::
                    menuControlDrawCallback);  // 40115ae8 — menuControlDrawCallback (symtab-absent, HI16 0xD0000 + LO16 -0x7350)
            cpi[0x54 / 4] = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::
                    menuItemActionCallback);  // 40115aec — menuItemActionCallback (symtab-absent, HI16 0xC0000 + LO16 0x5580)
            uint8_t cpd[0x60];
            std::memcpy(cpd, cps, 0x60);                       // copy loop 40115af4..40115b24
            const int32_t ctl = windowAddControl(mw[0], reinterpret_cast<const ::manager::WindowAddControlRec*>(cpd));  // jal 0x402CBDF0 (40115b34)
            uint8_t* c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctl));
            const uint8_t* col = reinterpret_cast<const uint8_t*>(aom_menuColorTable);
            ::manager::WindowControl* const wc = reinterpret_cast<::manager::WindowControl*>(c);
            std::memcpy(&wc->normalBackColorRG, col + 0x00, 16);  // 40115b3c ld/sd <- 0x40313130 (s4)
            std::memcpy(&wc->hoverBackColorRG, col + 0x40, 16);   // 40115b4c <- 0x40313170 (s8)
            std::memcpy(&wc->normalForeColorRG, col + 0x20, 16);  // 40115b5c <- 0x40313150 (s7)
            std::memcpy(&wc->hoverForeColorRG, col + 0x30, 16);   // 40115b6c <- 0x40313160 (s6)
        }
    }

    mw[7] = cb;                 // 40115ba4
    mw[8] = 1;                  // 40115ba8
    const int32_t win = mw[0];  // 40115ba0
    int32_t* sc = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(
            static_cast<uint32_t>(static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(win))->window.addr)))
            ->initWork));                                // 40115bac/b8 lw a2,1000(a0)
    const int32_t visF = static_cast<int32_t>(hF) >> 4;  // cvt.w.s 40115b98 (EE truncates) + sra 40115bb0
    const int32_t rows = (visF < mw[4]) ? visF : mw[4];  // slt/movz 40115bb4/c0 (a1 = mw[4] reload)
    sc[0] = rows;                                        // 40115bc4
    sc[1] = mw[10];                                      // 40115bc8/cc
    sc[2] = mw[10];                                      // 40115bd4/dc
    while (mw[4] - rows < sc[2])
        sc[2] = sc[2] - 1;  // 40115be0..40115bf0 (bnel reload of sc[2])
    if (mw[10] != 0) {      // 40115bf4/f8
        float cpos[2];
        cpos[0] = 20.0f;                                           // 40115c00/0c (0x41a00000)
        cpos[1] = static_cast<float>(((sc[1] - sc[2]) << 4) + 8);  // 40115c10..28
        windowSetCursorPosOnWindow(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(mw[0])),
                                   cpos);  // jal 0x402CEFB8 (40115c2c)
        // The store the hook DROPPED: clear bit 1 of the window-widget flags.
        uint64_t* fl = &::kernel::ps2mem::ps2ptr<::manager::WindowClass>(
                            static_cast<uint32_t>(static_cast<int32_t>(
                                ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(mw[0]))
                                    ->window.addr)))
                            ->flags;
        *fl &= ~static_cast<uint64_t>(2);  // 40115c34..48 (ld/and/sd)
    }
}

}  // namespace manager
