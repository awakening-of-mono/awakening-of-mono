#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../input/pad_manager_data.h"
#include "window_system.h"
#include "../game_util.h"
#include "window_class_struct.h"
#include "../../kernel/render/ios_dc_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1,
                                         int32_t a2);  // link_bridges.h

namespace manager {

void mouseSetCursorPosition(float x, float y);

// Exact port of createBinaryMemoryInfoWindow (PREVIEW MANAGER 0x4027EEF8):
// UPGRADED: mods -- createBinaryMemoryInfoWindow is hookable
inline void createBinaryMemoryInfoWindow() {
    AOM_MOD_HOOK(createBinaryMemoryInfoWindow);
    // Empty: jr ra; nop
}

// Exact port of windowPrintf (RETAIL MANAGER 0x402D7308)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C9670 -- display layer 30 (retail renumbered the layers)
inline void windowPrintf(uint8_t* winRaw, const char* fmt, float x, float y, ...) {
    ::manager::WindowClass* const win = reinterpret_cast<::manager::WindowClass*>(winRaw);
    float modeScale;
    const uint64_t flags = win->flags;
    if (((flags >> 2) & 1) == 0) {  // dsll 30 = bit 2
        const int32_t idx = ::windowSemiTransRate();
        modeScale = windowPrintfModeScaleTable()[static_cast<uint32_t>(idx)];
    } else {
        modeScale = 1.0f;
    }
    const float fx = x + win->scrollX;
    const float fy = y + win->scrollY;
    if (!(fx > -16.0f && fy > -16.0f && fx < win->clientRect[2] && fy < win->clientRect[3])) {
        return;  // cull exits
    }
    int32_t* const fb = getFontBoard();  // reentrancy guard
    const int32_t savedFb = *fb;
    *fb = 0;
    char buf[0x100];
    std::va_list args;
    va_start(args, y);
    std::vsnprintf(buf, sizeof(buf), fmt, args);  // jal vsprintf
    va_end(args);
    ::kernel::iosDlPushLayer(30);
    const uint32_t* colorBlk = &win->fontColor[0];
    const float fr = static_cast<float>(colorBlk[0]) / 255.0f;
    const float fg = static_cast<float>(colorBlk[1]) / 255.0f;
    const float fb2 = static_cast<float>(colorBlk[2]) / 255.0f;
    const float fa = static_cast<float>(colorBlk[3]) * 0.0078125f * modeScale;
    kColor(fr, fg, fb2, fa, static_cast<int32_t>(colorBlk[4]));
    const float halfW = win->clientRect[2] * 0.5f;
    const float halfH = win->clientRect[3] * 0.5f;
    ::manager::kPrintf(static_cast<int32_t>(x + win->scrollX - halfW), static_cast<int32_t>(y + win->scrollY - halfH),
                       buf);  // jal 0x40214a58 — the binary
                              // passes the buffer AS the fmt
                              // (double-format idiom, kept)
    ::kernel::iosDlPopLayer();
    *fb = savedFb;
}

// windowPrintfScale -- PREVIEW 0x402C9928 / retail 0x402D75C0, 178 instructions.  ARITY makes
// Exact port of windowPrintfScale (RETAIL MANAGER 0x402D75C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C9928 -- display layer 30 (retail renumbered the layers)
inline void windowPrintfScale(uint8_t* winRaw, const char* fmt, float x, float y, float scale, ...) {
    ::manager::WindowClass* const win = reinterpret_cast<::manager::WindowClass*>(winRaw);
    // (1) mode scale: win flag bit 2 (dsll 30/dsra32) CLEAR -> table[idx]; SET -> 1.0f
    float modeScale;
    const uint64_t flags = win->flags;
    if (((flags >> 2) & 1) == 0) {
        const int32_t idx = ::windowSemiTransRate();
        modeScale = windowPrintfModeScaleTable()[static_cast<uint32_t>(idx)];
    } else {
        modeScale = 1.0f;
    }
    // (2) cull against the window rect: skip unless inside (-16, rect)
    const float fx = x + win->scrollX;
    const float fy = y + win->scrollY;
    if (!(fx > -16.0f && fy > -16.0f && fx < win->clientRect[2] && fy < win->clientRect[3])) {
        return;  // bc1f/bc1fl exits
    }
    // (3) font-board reentrancy guard: saved = *fb; *fb = 0
    int32_t* const fb = getFontBoard();  // jal 0x40215978
    const int32_t savedFb = *fb;
    *fb = 0;
    // (4) format into the 0x100-byte stack buffer
    char buf[0x100];
    std::va_list args;
    va_start(args, scale);
    std::vsnprintf(buf, sizeof(buf), fmt, args);  // jal vsprintf (sp buf)
    va_end(args);
    ::kernel::iosDlPushLayer(30);
    // (5) color from the win+0x1f0 block: u32->float (R5900 idiom collapses for
    // 0xff-masked colors, kept as plain casts of the loaded words) / 255; alpha
    // word3 * (1/128) * modeScale; alpha MODE = block word 4 (win+0x200).
    const uint32_t* colorBlk = &win->fontColor[0];
    const float fr = static_cast<float>(colorBlk[0]) / 255.0f;  // div by 0x437f0000
    const float fg = static_cast<float>(colorBlk[1]) / 255.0f;
    const float fb2 = static_cast<float>(colorBlk[2]) / 255.0f;
    const float fa = static_cast<float>(colorBlk[3]) * 0.0078125f  // * (1/128) 0x3c000000
                     * modeScale;
    kColor(fr, fg, fb2, fa, static_cast<int32_t>(colorBlk[4]));  // jal 0x402156f0
    // (6) draw: kPrintfScale((int)(x + cursorX - w*0.5), (int)(y + cursorY - h*0.5),
    //           buf, f12=scale)
    const float halfW = win->clientRect[2] * 0.5f;
    const float halfH = win->clientRect[3] * 0.5f;
    const int32_t px = static_cast<int32_t>(x + win->scrollX - halfW);
    const int32_t py = static_cast<int32_t>(y + win->scrollY - halfH);
    kPrintfScale(px, py, buf, scale);  // jal 0x40214ba8
    ::kernel::iosDlPopLayer();         // jal 0x400128d0
    *fb = savedFb;                     // sw s3,0(s2)
}

inline int32_t windowSpriteNoTex(int32_t window, const float* rect, const uint32_t* blink, float z);

// Exact port of windowPrintfBackBoard (RETAIL MANAGER 0x402D7888)
inline void windowPrintfBackBoard(uint8_t* win, const char* fmt, float x, float y, ...) {
    ::manager::WindowClass* const winObj = reinterpret_cast<::manager::WindowClass*>(win);
    // (1) 402d78c0-402d7928: mode scale from win flag bit 2 (dsll 30 / dsra32 0 / andi 1).
    float modeScale;
    const uint64_t flags = winObj->flags;
    if (((flags >> 2) & 1) == 0) {
        const int32_t idx = ::windowSemiTransRate();
        modeScale = windowPrintfModeScaleTable()[static_cast<uint32_t>(idx)];
    } else {
        modeScale = 1.0f;  // 402d7920 lui 0x3f80
    }

    // (2) 402d792c-402d7970: cull against the window rect, -16.0f on the near edges.
    const float fx = x + winObj->scrollX;
    const float fy = y + winObj->scrollY;
    if (!(fx > -16.0f && fy > -16.0f && fx < winObj->clientRect[2] && fy < winObj->clientRect[3])) {
        return;  // bc1f / three bc1fl exits
    }

    // (3) 402d7974-402d79ac: font-board reentrancy guard, then format into the 0x100-byte buffer
    // at sp+0.  a2 = sp+400 is the GPR register-save area, i.e. the va_list.
    int32_t* const fb = getFontBoard();  // 402d7974
    const int32_t savedFb = *fb;         // 402d7990 lw s3,0(s2)
    char buf[0x100];
    std::va_list args;
    va_start(args, y);
    std::vsnprintf(buf, sizeof(buf), fmt, args);  // 402d798c jal vsprintf
    va_end(args);
    *fb = 0;  // 402d79ac sw zero,0(s2)

    // The R5900 unsigned->float idiom at each conversion: bltz+srl, andi/or/cvt/add (402d79c4..f0).

    // (4) 402d79b8-402d7a58: the back board's rect, built at sp+272 and copied to sp+256 by the
    // ldl/ldr + sdl/sdr pair at 402d7a5c..402d7a78 (two unaligned 64-bit moves = 16 bytes).
    // NOTE the origin uses the RAW x/y, not the win+0x198/0x19c-shifted fx/fy.
    const uint32_t textLenU = static_cast<uint32_t>(static_cast<int32_t>(std::strlen(buf)));  // 402d79bc jal strlen
    const float textLen = (static_cast<int32_t>(static_cast<uint32_t>(textLenU)) >= 0
                               ? static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(textLenU)))
                               : static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(textLenU) >> 1) |
                                                                         (static_cast<uint32_t>(textLenU) & 1u))) *
                                     2.0f);
    alignas(16) float board[4];        // sp+256
    board[0] = x - 4.0f;               // 402d79a8 sub.s f1,f20,f1
    board[1] = y - 2.0f;               // 402d79b0 sub.s f0,f21,f0
    board[2] = textLen * 7.0f + 8.0f;  // 402d7a0c / 402d7a30
    board[3] = 20.0f;                  // 402d7a34 swc1 f1,284(sp)

    // 402d7a18-402d7a88: the board colour is the window colour INVERTED (255 - c) on RGB, with
    // a fixed alpha of 64.  Built at sp+288..300 and re-packed to sp+272 by the two ld/sd pairs
    // at 402d7a8c..402d7a9c.
    const uint32_t* const colorBlk = &winObj->fontColor[0];
    alignas(16) uint32_t boardColor[4];                                              // sp+272
    boardColor[0] = static_cast<uint32_t>(255 - static_cast<int32_t>(colorBlk[0]));  // 402d7a38
    boardColor[1] = static_cast<uint32_t>(255 - static_cast<int32_t>(colorBlk[1]));  // 402d7a40
    boardColor[2] = static_cast<uint32_t>(255 - static_cast<int32_t>(colorBlk[2]));  // 402d7a3c
    boardColor[3] = 64u;                                                             // 402d7a24 addiu t2,zero,64

    // 402d7a98: windowSpriteNoTex(win, rect, colour, z = 16777215.0f).
    windowSpriteNoTex(static_cast<int32_t>(reinterpret_cast<uintptr_t>(win)), board, boardColor, 16777215.0f);

    ::kernel::iosDlPushLayer(30);  // 402d7aa0/a4, layer 0x1e

    // (5) 402d7aa8-402d7bc8: the text colour, each lane through the same unsigned->float idiom.
    const float fr = (static_cast<int32_t>(static_cast<uint32_t>(colorBlk[0])) >= 0
                          ? static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(colorBlk[0])))
                          : static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(colorBlk[0]) >> 1) |
                                                                    (static_cast<uint32_t>(colorBlk[0]) & 1u))) *
                                2.0f) /
                     255.0f;  // 402d7af0 div by 0x437f0000
    const float fg = (static_cast<int32_t>(static_cast<uint32_t>(colorBlk[1])) >= 0
                          ? static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(colorBlk[1])))
                          : static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(colorBlk[1]) >> 1) |
                                                                    (static_cast<uint32_t>(colorBlk[1]) & 1u))) *
                                2.0f) /
                     255.0f;  // 402d7b38
    const float fb2 = (static_cast<int32_t>(static_cast<uint32_t>(colorBlk[2])) >= 0
                           ? static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(colorBlk[2])))
                           : static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(colorBlk[2]) >> 1) |
                                                                     (static_cast<uint32_t>(colorBlk[2]) & 1u))) *
                                 2.0f) /
                      255.0f;  // 402d7b80
    const float fa = (static_cast<int32_t>(static_cast<uint32_t>(colorBlk[3])) >= 0
                          ? static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(colorBlk[3])))
                          : static_cast<float>(static_cast<int32_t>((static_cast<uint32_t>(colorBlk[3]) >> 1) |
                                                                    (static_cast<uint32_t>(colorBlk[3]) & 1u))) *
                                2.0f) *
                     0.0078125f                                  // 402d7bc0 mul by 0x3c000000
                     * modeScale;                                // 402d7bc8 mul.s f15,f15,f22
    kColor(fr, fg, fb2, fa, static_cast<int32_t>(colorBlk[4]));  // 402d7bc4 jal kColor

    // (6) 402d7bcc-402d7c10: kPrintf((int)(x + win[0x198] - w*0.5), (int)(y + win[0x19c] - h*0.5),
    // buf) -- the buffer is passed AS the format, the same double-format idiom windowPrintf keeps.
    const float halfW = winObj->clientRect[2] * 0.5f;
    const float halfH = winObj->clientRect[3] * 0.5f;
    ::manager::kPrintf(static_cast<int32_t>(x + winObj->scrollX - halfW),
                       static_cast<int32_t>(y + winObj->scrollY - halfH),
                       buf);  // 402d7c0c jal kPrintf

    ::kernel::iosDlPopLayer();  // 402d7c14
    *fb = savedFb;              // 402d7c18 sw s3,0(s2)
}

// windowCursorBlink -- PREVIEW 0x402CC2C0 / retail 0x402DA318, 114 instructions, reads a0
// Exact port of windowCursorBlink (PREVIEW MANAGER 0x402CC2C0)
// full trace 2026-08-17
// UPGRADED: mods -- windowCursorBlink is hookable
inline void windowCursorBlink(uint32_t* out, const uint32_t* rgba) {
    AOM_MOD_HOOK(windowCursorBlink, out, rgba);
    const float sec = ::kernel::iosGetSecondFromTCount(
        static_cast<int64_t>(::kernel::platform::iosGetTCountExtension()));  // jal 0xb90 / 0xbb8
    float pi;
    {
        const uint32_t b = 0x40490fdau;
        std::memcpy(&pi, &b, 4);
    }
    const float s = ::kernel::iosGetSinf(sec * pi * 2.0f);  // jal 0x40010f28
    const float factor = (s + 1.0f) * 0.25f + 0.5f;         // 0x3e800000 / 0x3f000000
    for (int k = 0; k < 3; k++) {
        const uint32_t c = rgba[k];
        float fc;
        if (static_cast<int32_t>(c) >= 0) {  // bltz
            fc = static_cast<float>(static_cast<int32_t>(c));
        } else {  // unsigned idiom
            fc = static_cast<float>(static_cast<int32_t>((c >> 1) | (c & 1))) * 2.0f;
        }
        const float scaled = fc * factor;
        uint32_t r;
        if (scaled >= 2147483648.0f) {  // c.ole.s 0x4f000000
            r = static_cast<uint32_t>(static_cast<int32_t>(scaled - 2147483648.0f)) | 0x80000000u;
        } else {
            r = static_cast<uint32_t>(static_cast<int32_t>(scaled));
        }
        out[k] = r & 0xffu;
    }
    out[3] = rgba[3];  // sw v0,12(s0)
}

inline float rintf(float x);    // MANAGER 0x402E6398 — body manager/util/rintf.h
inline void mouseDispCursor();  // MANAGER 0x402C4310 — body manager/input/mouse_status.h

// Exact port of windowSetMouseStatus (PREVIEW MANAGER 0x402CC488)
// UPGRADED: mods -- windowSetMouseStatus is hookable
inline void windowSetMouseStatus() {
    AOM_MOD_HOOK(windowSetMouseStatus);
    // Same block-scope binding list windowDraw uses, so both bind to the one host storage.
    extern std::uint32_t& windowMouseStatus;  // 0x40313604 — cursor work-record pointer
    extern float& windowCursorX;              // 0x40313610 — cursor X
    extern float& windowCursorY;              // 0x40313614 — cursor Y

    // 0x40313608 / 0x4031360C and 0x40313650/54/58 have no host storage of their own; they are
    // runtime-WRITTEN cells inside the committed 1:1 globals window, so the raw address IS the
    // cell (a link_globals variable would be a parallel impostor).
    int32_t* const padWordA = &windowMouseButton1();
    int32_t* const padWordB = &windowMouseButton2();
    float* const repeatT = &windowMousePressTime();
    // R_MIPS_HI16/LO16 @0x402cc4c4/c8 name='padManagerData', addend 0.
    ::manager::PadManagerChannel* const padManagerData = ::manager::padManagerData();

    // 4011c4a4/ac: the record pointer.
    windowMouseStatus = static_cast<uint32_t>(usbdevMouseGetStatus());
    *padWordB = 0;  // 4011c4b0 sw zero,12(s0)
    *padWordA = 0;  // 4011c4b8 sw zero,8(s0)

    const float now = ::kernel::iosGetSecondFromTCount(
        static_cast<int64_t>(::kernel::platform::iosGetTCountExtension()));  // f2 (mov.s f2,f0)

    // 4011c4cc..f0: fold the pad's two mouse-button bits into the published words.
    const int32_t padFlags = static_cast<int32_t>(padManagerData->state.pressed);
    *padWordA = *padWordA | (padFlags & 0x20);
    *padWordB = *padWordB | (padFlags & 0x40);

    // 4011c4f4..5b0: three identical per-button repeat tests.  Each ORs 1 into the record's
    // +0x2C/+0x30/+0x34 when that button is down AND its last press was under 0.25s ago.
    for (int i = 0; i < 3; ++i) {
        USBMouseState* const rec = ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus);
        int32_t repeat = 0;                  // daddu a3/a2/a1,zero,zero
        if (rec->pressed[i] != 0) {          // beq v0,zero
            if (now - repeatT[i] < 0.25f) {  // sub.s / c.olt.s vs 0x3E800000
                repeat = 1;                  // bc1tl delay slot
            }
        }
        int32_t* const out = &rec->doubleClicked[i];
        *out = *out | repeat;
    }

    // 4011c5b4..618: refresh each timestamp on the press EDGE (down, but not a repeat).
    for (int i = 0; i < 3; ++i) {
        USBMouseState* const rec = ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus);
        if (rec->doubleClicked[i] == 0 && rec->pressed[i] != 0) {
            repeatT[i] = now;  // swc1 f2
        }
    }

    // 4011c620/24/28: pad bit 3 gates the whole motion pass.
    if ((static_cast<int32_t>(padManagerData->state.held) & static_cast<int32_t>(::kernel::kIosPadR1)) != 0) {
        // 4011c630..684: raw byte axes -> [-1.5, +1.5].
        const int32_t rawX = padManagerData[1].state.leftStickX;  // lbu 4076
        const int32_t rawY = padManagerData[1].state.leftStickY;  // lbu 4077
        float dx = (static_cast<float>(rawX) / 127.5f - 1.0f) * 1.5f;
        float dy = (static_cast<float>(rawY) / 127.5f - 1.0f) * 1.5f;

        float t;
        if (dx < 0.0f) {
            t = dx * (-dx);
        } else {
            t = dx * dx;
        }
        dx = t;  // 4011c688..6a8
        if (dx < 0.0f) {
            t = dx * (-dx);
        } else {
            t = dx * dx;
        }
        dx = t;  // 4011c6ac..c0
        if (dy < 0.0f) {
            t = dy * (-dy);
        } else {
            t = dy * dy;
        }
        dy = t;  // 4011c6c4..dc
        if (dy < 0.0f) {
            t = dy * (-dy);
        } else {
            t = dy * dy;
        }
        dy = t;  // 4011c6e0..f0

        dx = ::manager::rintf(dx);  // 4011c6f8 jal rintf
        dy = ::manager::rintf(dy);  // 4011c704 jal rintf

        // 4011c714..758: four accumulations, each re-loading the record pointer as the binary
        // does (4011c714 / 72c / 73c / 74c all `lw v0,4(a0)`).
        ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->delta_x += dx;
        ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->delta_y += dy;
        ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_x += dx;
        ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_y += dy;

        // 4011c720/758/760/764: c.eq.s against 0.0 on each axis; the cursor is redrawn unless
        // BOTH rounded deltas are zero.
        if (dx != 0.0f || dy != 0.0f) {
            mouseDispCursor();  // 4011c76c
        }
    }

    // 4011c774..7c4: publish the record's first two floats as the cursor position, both
    // through mouseSetCursorPosition and through the cursor quad at 0x40313610.
    const float curX = ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_x;  // 4011c778 lwc1 f12,0(v0)
    const float curY = ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_y;  // 4011c780 lwc1 f13,4(v0)
    mouseSetCursorPosition(curX, curY);                                                       // 4011c78c
    windowCursorX = curX;  // 4011c790 sq v0,16(s0), lane 0
    windowCursorY = curY;  //                        lane 1
    // 4011c794..7bc: the two write-backs read sp+0/sp+4 straight back, so they store exactly
    // what was just loaded.  Reproduced for the aliasing case where the record IS the quad.
    ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_x = curX;
    ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_y = curY;
}

void windowSetZLayer(int32_t windowObjPtr, int32_t zIndex);
void renderSubWindowElements(int32_t windowObjPtr, int32_t zIndex);  // defined below
void checkMenuRegionHit(int32_t param);                              // 0x402cc910
int32_t windowFindCursorHit();                                       // returns a list node

// Exact port of windowDraw (RETAIL MANAGER 0x402DAD50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CCCF8 -- the scissor reads getDrawScreenWidth/Height
// UPGRADED: mods -- windowDraw is hookable
inline void windowDraw() {
    AOM_MOD_HOOK(windowDraw);
    // The window-state block 0x40313600.
    extern std::uint32_t& windowListHead;         // window list head (4-byte PS2 pointer)
    extern std::uint32_t& windowListTail;         // window list tail (4-byte PS2 pointer)
    extern std::int32_t& windowDisplayModeValue;  // window mode
    extern float& windowCursorX;                  // cursor X
    extern float& windowCursorY;                  // cursor Y
    extern std::uint32_t& windowCursorZ;          // cursor quad lane 2
    extern std::uint32_t& windowCursorW;          // cursor quad lane 3
    extern std::uint32_t& windowMouseStatus;      // cursor work-record pointer

    ::kernel::iosDlPushLayer(0x1e);  // Push UI overlay layer

    if (windowListHead == 0) {
        checkMenuRegionHit(windowDisplayModeValue != 2 ? 1 : 0);
        ::kernel::iosDlPopLayer();  // Pop layer
        return;
    }

    // Pass 1: Reorder windows and clear bit 2
    if (windowListTail != 0) {
        ::manager::WindowClass* win =
            ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail)->window.get();  // window object
        WindowHandle* winNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail);

        while (true) {
            uint64_t* flagsPtr = &win->flags;
            *flagsPtr = *flagsPtr & 0xfffffffffffffffbULL;  // Clear bit 2

            if (win->raiseRequest != 0) {  // needs reorder
                win = winNode->window.get();

                // Remove from current position
                if (winNode->prev.addr != 0) {            // prev node
                    winNode->prev->next = winNode->next;  // prev->next = current->next
                }
                if (winNode->next.addr != 0) {            // next node
                    winNode->next->prev = winNode->prev;  // next->prev = current->prev
                }
                if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(winNode)) == windowListHead) {
                    windowListHead = winNode->next.addr;
                }
                if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(winNode)) == windowListTail) {
                    windowListTail = winNode->prev.addr;
                    winNode->prev.addr = 0;
                } else {
                    winNode->prev.addr = 0;
                }

                // Insert at tail
                winNode->next.addr = 0;
                winNode->prev.addr = windowListTail;
                if (windowListTail != 0) {
                    ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail)->next.addr =
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(winNode));
                }
                if (windowListHead == 0) {
                    windowListHead = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(winNode));
                }
                windowListTail = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(winNode));

                win->raiseRequest = 0;
            }

            winNode = winNode->prev.addr != 0 ? winNode->prev.get() : nullptr;  // Move to prev
            if (winNode == nullptr)
                break;
            win = winNode->window.get();
        }
    }

    // Mark tail as active (bit 2)
    ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail)->window.get()->flags |= 4ULL;

    // Get focused window node (returns list node as int32_t PS2 pointer)
    int32_t focusedAddr = windowFindCursorHit();
    WindowHandle* focusedNode =
        reinterpret_cast<WindowHandle*>(static_cast<uintptr_t>(static_cast<uint32_t>(focusedAddr)));

    // Pass 2: Mark focused and test cursor intersection
    if (windowListTail != 0) {
        ::manager::WindowClass* win = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail)->window.get();
        WindowHandle* winNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail);

        do {
            uint64_t* flagsPtr = &win->flags;

            // Mark focused (bit 3)
            *flagsPtr =
                (*flagsPtr & ~::manager::kWindowFlagFocused) | (static_cast<uint64_t>(winNode == focusedNode) << 3);

            // Test cursor intersection
            bool cursorInside = false;
            float winX = win->clientRect[0];
            float winY = win->clientRect[1];
            float winW = win->clientRect[2];
            float winH = win->clientRect[3];

            if (winX <= windowCursorX && winY <= windowCursorY && windowCursorX < winX + winW &&
                windowCursorY < winY + winH) {
                cursorInside = true;
            }

            // Mark cursor hit (bit 4)
            *flagsPtr = (*flagsPtr & ~::manager::kWindowFlagCursorInside) | (static_cast<uint64_t>(cursorInside) << 4);

            winNode = winNode->prev.addr != 0 ? winNode->prev.get() : nullptr;
            if (winNode == nullptr)
                break;
            win = winNode->window.get();
        } while (true);
    }

    // Pass 3: Draw windows
    int32_t zIndex = 0xffe3d0;  // z-index start
    WindowHandle* drawNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListHead);
    WindowHandle* headNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListHead);

    while (drawNode != nullptr) {
        windowListHead = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(headNode));

        int32_t winAddr = static_cast<int32_t>(drawNode->window.addr);  // window object
        ::manager::WindowClass* const winObj =
            ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(winAddr));
        int32_t dcId = ::kernel::iosDlGetWorkBufId();
        dcId = static_cast<int32_t>(drawNode->dc.get()->dcArray) + dcId * 400;

        if (winObj->closeRequest == 0) {  // not skipped
            uint32_t flags = static_cast<uint32_t>(winObj->flags);

            if ((flags & 1) == 0) {  // not hidden
                bool shouldDraw = true;

                if (windowDisplayModeValue == 1) {
                    if (((flags >> 2) & 1) == 0) {
                        shouldDraw = false;
                    }
                } else if (windowDisplayModeValue == 2) {
                    shouldDraw = false;
                }

                if (shouldDraw) {
                    ::kernel::iosDlLockObj(drawNode->obj);

                    if (((flags >> 5) & 1) != 0) {
                        windowSetZLayer(winAddr, zIndex);

                        // Calculate scissor rectangle
                        int32_t screenW = ::kernel::getDrawScreenWidth();
                        int32_t screenH = ::kernel::getDrawScreenHeight();
                        float winX = winObj->clientRect[0];
                        float winY = winObj->clientRect[1];
                        int32_t scissorW = static_cast<int32_t>(winObj->clientRect[2]);  // width
                        int32_t scissorH = static_cast<int32_t>(winObj->clientRect[3]);  // height
                        int32_t screenX = static_cast<int32_t>(winX + static_cast<float>(screenW >> 1));
                        int32_t screenY = static_cast<int32_t>(winY + static_cast<float>(screenH >> 1));
                        int32_t halfW = scissorW / 2;
                        int32_t halfH = scissorH / 2;

                        // Clamp to screen
                        int32_t clipX = screenX;
                        if (screenX < 0) {
                            scissorW = scissorW + screenX;
                            clipX = 0;
                        } else if (screenW - 1 < screenX) {
                            clipX = screenW - 1;
                        }

                        int32_t maxY = screenH - 1;
                        int32_t clipY = screenY;
                        if (screenY < 0) {
                            scissorH = scissorH + screenY;
                            clipY = 0;
                        } else if (maxY < screenY) {
                            clipY = maxY;
                        }

                        if (screenW - 1 < clipX + scissorW) {
                            scissorW = (screenW - clipX) - 1;
                        }
                        if (maxY < clipY + scissorH) {
                            scissorH = (screenH - clipY) - 1;
                        }

                        uint32_t viewFlags = static_cast<uint32_t>(winObj->collapsed);
                        int32_t viewH = 0;
                        if ((viewFlags & 1) == 0) {
                            viewH = scissorH;
                        }

                        ::kernel::iosSetDCViewPortCenter(dcId, clipX, clipY, scissorW, viewH, -halfW - screenX,
                                                         -halfH - screenY);
                    }

                    ::kernel::iosPushDC(dcId);  // Push DC

                    // 4-byte PS2 code words (4011d0b4 / 4011d0f8 `lw`).
                    const uint32_t cb = winObj->drawFunc;
                    if (cb != 0) {
                        aomcc_ui_execCodeWord("window +0x3F0", cb,
                                              *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(drawNode->obj)),
                                              winAddr, 0);
                    }

                    if (((flags >> 5) & 1) != 0) {
                        if (static_cast<int32_t>(winObj->controls) != 0) {  // has sub-list
                            renderSubWindowElements(winAddr, zIndex);
                        }

                        const uint32_t subCb = winObj->subDrawFunc;
                        if (subCb != 0) {
                            aomcc_ui_execCodeWord(
                                "window +0x3F4", subCb,
                                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(drawNode->obj)), winAddr, 0);
                        }
                    }

                    ::kernel::iosPopDC();  // Pop DC
                }
            }
        }

        drawNode = drawNode->next.addr != 0 ? drawNode->next.get() : nullptr;  // next node
        zIndex += 0x10;
        headNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListHead);
    }

    // Pass 4: Clear bit 0 for hidden windows and handle cursor update
    if (windowListHead != 0) {
        int32_t winAddr = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<WindowHandle>(windowListHead)->window.addr);
        ::manager::WindowClass* winObj =
            ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(winAddr));
        WindowHandle* winNode = ::kernel::ps2mem::ps2ptr<WindowHandle>(windowListHead);

        while (true) {
            uint32_t flags = static_cast<uint32_t>(winObj->flags);

            if ((flags & 1) != 0) {  // hidden
                uint64_t winFlags = winObj->flags;

                if (winAddr ==
                        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<WindowHandle>(windowListTail)->window.addr) &&
                    ((winFlags >> 1) & 1) != 0) {
                    alignas(16) float cursorQuad[4];
                    std::memset(cursorQuad, 0, 0x10);

                    windowCursorX = winObj->clientRect[0] + 4.0f;
                    windowCursorY = winObj->clientRect[1] + 4.0f;
                    windowCursorZ = *reinterpret_cast<uint32_t*>(&cursorQuad[2]);
                    windowCursorW = *reinterpret_cast<uint32_t*>(&cursorQuad[3]);
                    cursorQuad[0] = windowCursorX;
                    cursorQuad[1] = windowCursorY;

                    mouseSetCursorPosition(windowCursorX, windowCursorY);  // Update internal cursor

                    ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_x = cursorQuad[0];
                    ::kernel::ps2mem::ps2ptr<USBMouseState>(windowMouseStatus)->cursor_y = cursorQuad[1];
                }

                // Clear bit 0
                winObj->flags &= 0xfffffffffffffffeULL;
            }

            winNode = winNode->next.addr != 0 ? winNode->next.get() : nullptr;
            if (winNode == nullptr)
                break;
            winAddr = static_cast<int32_t>(winNode->window.addr);
            winObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(winAddr));
        }
    }

    checkMenuRegionHit(windowDisplayModeValue != 2 ? 1 : 0);
    ::kernel::iosDlPopLayer();  // Pop layer
}

int32_t CreateWindowObj(int32_t groupId, int32_t* windowDef, int32_t a2cb, int32_t a3);
void mouseClearStatus(uint8_t* mouse);
void computeBoundingStructure(uint8_t* obj);

// Exact port of windowCreate (RETAIL MANAGER 0x402DC680)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CE628 -- draw-size getters, window DCs on the draw and Z buffers
// UPGRADED: mods -- windowCreate is hookable
inline int32_t windowCreate(void* params, int32_t parent, int32_t mode) {
    AOM_MOD_HOOK(windowCreate, params, parent, mode);
    WindowCreateParam* const wp = static_cast<WindowCreateParam*>(params);  // s6

    const int32_t screenW = ::kernel::getDrawScreenWidth();  // sp+0
    const int32_t screenH = ::kernel::getDrawScreenHeight();

    // 4011e674..bc: recentre the definition on the screen middle, in place.
    wp->rect[0] -= static_cast<float>(screenW >> 1);
    wp->rect[1] -= static_cast<float>(screenH >> 1);

    const int32_t obj = CreateWindowObj(static_cast<int32_t>(::kernel::rootPtn),  // rootPtn
                                        reinterpret_cast<int32_t*>(params),
                                        static_cast<int32_t>(::kernel::name_registry::handleOf(
                                            ::kernel::name_registry::fn::manager::windowUpdateThread)),
                                        0);  // 4011e6b8
    if (obj == 0)
        return 0;  // 4011e6c4

    ::kernel::isysAddGroupWithLinkParam(  // 4011e6e0
        obj, static_cast<int32_t>(cell::manager::windowGroups + static_cast<uint32_t>(mode) * 4u), 0, 0);

    uint8_t* const wc =
        GetWindowClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4011e6e8 -> sp+0
    ::manager::WindowClass* const wcObj = reinterpret_cast<::manager::WindowClass*>(wc);

    const int32_t block = static_cast<int32_t>(reinterpret_cast<uintptr_t>(  // 4011e6fc
        ::kernel::iosMallocAlign(*::kernel::ps2mem::ps2ptr<int32_t>(         // 4011e700
                                     static_cast<uint32_t>(obj)),
                                 32, 16)));

    const uint64_t tcount = ::kernel::platform::iosGetTCountExtension();  // 4011e704
    const float secs = ::kernel::iosGetSecondFromTCount(                  // 4011e70c
        static_cast<int64_t>(tcount));
    WindowHandle* const blk = ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(block));
    blk->fadeIn = 0.0f;      // 4011e714
    blk->createTime = secs;  // 4011e718
    if (block == 0)
        return 0;  // 4011e71c

    wcObj->handle = block;                                                      // 4011e728
    blk->obj = obj;                                                             // 4011e72c
    blk->window.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(wc));  // 4011e730
    blk->parent = parent;                                                       // 4011e738 (delay slot)
    if (parent != 0) {                                                          // 4011e734
        WindowHandle* const pp = ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(parent));
        ::kernel::isysAddGroupWithLinkParam(  // 4011e74c/50
            obj, static_cast<int32_t>(reinterpret_cast<uintptr_t>(&pp->window->group)), 0, 0);
        // 4011e754..4011e7a0: four read-modify-writes of the parent's flag doubleword; the
        // binary re-loads *(parent+4) before each one.
        pp->window.get()->flags |= 0x100;                                // 4011e754..70
        pp->window.get()->flags &= ~4ULL;                                // 4011e774..80
        pp->window.get()->flags &= ~::manager::kWindowFlagFocused;       // 4011e784..90
        pp->window.get()->flags &= ~::manager::kWindowFlagCursorInside;  // 4011e794..a0
    }

    int32_t recOfs = 0;                                          // s3
    int32_t i = 1;                                               // s7
    blk->dc.addr = static_cast<uint32_t>(::kernel::iosCreateDC(  // 4011e7b4/c0
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(blk->obj)), 2));

    do {
        // The window DCs draw where the root DC does: the draw buffer, with the shared Z buffer.
        const int32_t drawFBP = ::kernel::getDrawBufferAddressFBP();
        const int32_t zFBP = ::kernel::getZBufferAddressFBP();
        const int32_t dcA = static_cast<int32_t>(blk->dc.addr);
        ::kernel::iosSetDCParam(
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<uint32_t>(dcA))->dcArray) +
                recOfs,
            drawFBP, zFBP, screenW, screenH);

        const int32_t dcB = static_cast<int32_t>(blk->dc.addr);  // 4011e808
        ::kernel::iosSetDCClearParam(                            // 4011e824
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<uint32_t>(dcB))->dcArray) +
                recOfs,        // 4011e814/28
            0, 0, 0, 0, 128);  // 4011e80c..20

        const int32_t dcC = static_cast<int32_t>(blk->dc.addr);  // 4011e82c
        ::manager::WindowClass* const wcl = blk->window.get();   // 4011e830, clobbers s1
        const int32_t rec =
            recOfs +
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<uint32_t>(dcC))->dcArray);
        const ::manager::WindowClass* const wl = wcl;

        const int32_t w = ::kernel::getDrawScreenWidth();
        const int32_t h = ::kernel::getDrawScreenHeight();

        // 4011e864..98: the four cvt.w.s conversions.  R5900 cvt.w.s truncates toward zero.
        int32_t vw = static_cast<int32_t>(wl->clientRect[2]);
        int32_t vh = static_cast<int32_t>(wl->clientRect[3]);
        int32_t vx = static_cast<int32_t>(wl->clientRect[0] + static_cast<float>(w >> 1));
        int32_t vy = static_cast<int32_t>(wl->clientRect[1] + static_cast<float>(h >> 1));

        // 4011e89c..c4: halves rounded toward zero, taken BEFORE the clamps below.
        const int32_t ofsx = -vx - ((vw + static_cast<int32_t>(static_cast<uint32_t>(vw) >> 31)) >> 1);  // t1
        const int32_t ofsy = -vy - ((vh + static_cast<int32_t>(static_cast<uint32_t>(vh) >> 31)) >> 1);  // t2

        const int32_t maxX = w - 1;  // 4011e8d4/d8
        const int32_t maxY = h - 1;  // 4011e8e8
        if (vx < 0) {
            vw += vx;
            vx = 0;
        }  // 4011e8c0..cc
        else if (maxX < vx) {
            vx = maxX;
        }  // 4011e8dc/e0
        if (vy < 0) {
            vh += vy;
            vy = 0;
        }  // 4011e8e4..f4
        else if (maxY < vy) {
            vy = maxY;
        }  // 4011e8f8/fc
        if (maxX < vx + vw) {
            vw = (w - vx) - 1;
        }  // 4011e900..14
        if (maxY < vy + vh) {
            vh = (h - vy) - 1;
        }  // 4011e918..2c

        const int32_t hArg =  // 4011e938/40/48 movz
            ((wl->collapsed & 1) == 0) ? vh : 0;
        --i;                                                                  // 4011e944
        ::kernel::iosSetDCViewPortCenter(rec, vx, vy, vw, hArg, ofsx, ofsy);  // 4011e94c
        recOfs += 400;                                                        // 4011e950 (delay slot)
    } while (i >= 0);  // 4011e954

    computeBoundingStructure(wc);  // 4011e95c/60

    WindowSystemState* const ws = reinterpret_cast<WindowSystemState*>(&windowState());
    if (wp->addToWindowList != 0) {                 // 4011e964/68
        blk->next.addr = 0;                         // 4011e970
        const int32_t t = ws->listTail;             // 4011e978
        blk->prev.addr = static_cast<uint32_t>(t);  // 4011e980
        if (t != 0) {                               // 4011e97c
            ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(t))->next.addr =
                static_cast<uint32_t>(block);  // 4011e984
        }
        const int32_t hd = ws->listHead;  // 4011e988
        ws->listTail = block;             // 4011e990
        if (hd == 0) {
            ws->listHead = block;
        }  // 4011e98c/98
    } else {
        const int32_t old = ws->listTail;           // 4011e9a4, v1
        blk->next.addr = 0;                         // 4011e9a8
        const int32_t t = ws->listTail;             // 4011e9ac
        blk->prev.addr = static_cast<uint32_t>(t);  // 4011e9b4
        if (t != 0) {                               // 4011e9b0
            ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(t))->next.addr =
                static_cast<uint32_t>(block);  // 4011e9b8
        }
        const int32_t hd = ws->listHead;  // 4011e9bc
        ws->listTail = block;             // 4011e9c4
        if (hd == 0) {
            ws->listHead = block;
        }  // 4011e9c0/c8
        if (old != 0) {  // 4011e9cc
            // 4011e9d4..4011ea4c: unlink the previous entry and re-append it behind the new one.
            WindowHandle* const o = ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(old));
            ::manager::WindowClass* const oldWc = o->window.get();   // 4011e9dc
            const int32_t nxt = static_cast<int32_t>(o->prev.addr);  // 4011e9d4
            if (nxt != 0) {                                          // 4011e9d8
                ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(nxt))->next.addr =
                    o->next.addr;  // 4011e9e0/e4
            }
            const int32_t prv = static_cast<int32_t>(o->next.addr);  // 4011e9e8
            if (prv != 0) {                                          // 4011e9ec
                ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(prv))->prev.addr =
                    o->prev.addr;  // 4011e9f4/f8
            }
            if (old == ws->listHead) {                              // 4011ea00
                ws->listHead = static_cast<int32_t>(o->next.addr);  // 4011ea08/0c
            }
            if (old == ws->listTail) {                              // 4011ea14
                ws->listTail = static_cast<int32_t>(o->prev.addr);  // 4011ea1c/20
            }
            o->prev.addr = 0;                                  // 4011ea18/24
            o->next.addr = 0;                                  // 4011ea28
            const int32_t tailHandle = ws->listTail;           // 4011ea2c
            o->prev.addr = static_cast<uint32_t>(tailHandle);  // 4011ea34
            if (tailHandle != 0) {                             // 4011ea30
                ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<uint32_t>(tailHandle))->next.addr =
                    static_cast<uint32_t>(old);  // 4011ea38
            }
            const int32_t hd2 = ws->listHead;  // 4011ea3c
            ws->listTail = old;                // 4011ea44
            if (hd2 == 0) {
                ws->listHead = old;
            }  // 4011ea40/48
            oldWc->raiseRequest = 0;  // 4011ea4c
        }
    }

    int64_t* const flags = reinterpret_cast<int64_t*>(&wcObj->flags);  // 4011ea5c
    *flags = (*flags | 1) | 2;                                         // 4011ea64/6c/70
    mouseClearStatus(::kernel::ps2mem::ps2ptr<uint8_t>(                // 4011ea74/78
        static_cast<uint32_t>(ws->base_addr)));
    ws->mouseButton2 = 0;  // 4011ea7c
    ws->mouseButton1 = 0;  // 4011ea80
    return block;          // 4011ea84
}

// Exact port of windowReInit (RETAIL MANAGER 0x402DCAF0)
// UPGRADED: mods -- windowReInit is hookable
inline void windowReInit() {
    AOM_MOD_HOOK(windowReInit);
    const int32_t screenW0 = ::kernel::getDrawScreenWidth();   // 402dcb1c -> sp+4
    const int32_t screenH0 = ::kernel::getDrawScreenHeight();  // 402dcb24 -> sp+8

    int32_t recOfs = 0;                         // sp+12, 402dcb34
    for (int32_t mode = 0; mode < 2; ++mode) {  // sp+0, 402dcd1c slti v0,v0,2
        // 402dcb44/48/4c/54: a0 = &groupTable[mode]; the ADDRESS is the group key.
        const int32_t groupKey = static_cast<int32_t>(cell::manager::windowGroups + static_cast<uint32_t>(mode) * 4u);
        int32_t cursor = ::kernel::isysGroupForFirst(groupKey);  // s2, 402dcb50
        int32_t obj = 0;                                         // s7, 402dcb40

        if (cursor != 0) {                      // 402dcb5c
            const int32_t viewRecOfs = recOfs;  // s8, 402dcb64
            obj = cursor;                       // 402dcb68 (host: cursor IS obj)
            for (;;) {
                const int32_t win =
                    static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::WindowObj>(static_cast<std::uint32_t>(obj))
                                             ->window20.handle);                  // s3, 402dcb78
                int32_t dcOfs = 0;                                                // s6, 402dcb70
                for (int32_t pass = 1; pass >= 0; --pass) {                       // s5, 402dcb74/ccdc
                    const int32_t drawFBP = ::kernel::getDrawBufferAddressFBP();  // s0, 402dcb80
                    const int32_t zFBP = ::kernel::getZBufferAddressFBP();        // a2, 402dcb88

                    int32_t handle =
                        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(win))
                                                 ->dc.addr);  // v1, 402dcb90
                    ::kernel::iosSetDCParam(                  // 402dcba8
                        static_cast<int32_t>(
                            ::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<uint32_t>(handle))->dcArray) +
                            dcOfs,  // 402dcba0/bac
                        static_cast<int16_t>(drawFBP), static_cast<int16_t>(zFBP), static_cast<int16_t>(screenW0),
                        static_cast<int16_t>(screenH0));

                    handle =
                        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(win))
                                                 ->dc.addr);  // v1, 402dcbb0
                    ::manager::WindowClass* const rec =
                        ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(win))
                            ->window.get();  // s1, 402dcbb4
                    const int32_t dcId =     // s4, 402dcbc0
                        viewRecOfs +
                        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<uint32_t>(handle))
                                                 ->dcArray);  // 402dcbb8

                    const int32_t w = ::kernel::getDrawScreenWidth();   // s0, 402dcbbc
                    const int32_t h = ::kernel::getDrawScreenHeight();  // t4, 402dcbc4

                    // 402dcbd0..cc1c: the window rect, recentred on the screen and truncated.
                    const float winX = rec->clientRect[0];
                    const float winY = rec->clientRect[1];
                    int32_t rw = static_cast<int32_t>(  // a3, 402dcbf0/cc00
                        rec->clientRect[2]);
                    int32_t rh = static_cast<int32_t>(  // t3, 402dcbf8/cc08
                        rec->clientRect[3]);
                    int32_t x = static_cast<int32_t>(  // t0, 402dcbf4/cc10
                        winX + static_cast<float>(w >> 1));
                    int32_t y = static_cast<int32_t>(  // a2, 402dcbfc/cc18
                        winY + static_cast<float>(h >> 1));

                    // 402dcc20..34: srl 31 / addu / sra 1 == C division by 2 (toward zero).
                    const int32_t halfW = rw / 2;  // v0
                    const int32_t halfH = rh / 2;  // v1
                    // 402dcc38..48: computed from the UNCLAMPED x/y/rw/rh, before the clamps.
                    const int32_t ofsx = -x - halfW;  // t1 (6th arg)
                    const int32_t ofsy = -y - halfH;  // t2 (7th arg)

                    const int32_t xmax = w - 1;  // a0
                    if (x < 0) {                 // 402dcc44
                        rw = rw + x;             // 402dcc4c
                        x = 0;                   // 402dcc50
                    } else if (xmax < x) {       // 402dcc64/68
                        x = xmax;
                    }
                    const int32_t ymax = h - 1;  // v1, 402dcc70
                    if (y < 0) {                 // 402dcc6c
                        rh = rh + y;             // 402dcc74
                        y = 0;                   // 402dcc7c
                    } else if (ymax < y) {       // 402dcc80/84
                        y = ymax;
                    }
                    if (xmax < x + rw)
                        rw = (w - x) - 1;  // 402dcc88..9c
                    if (ymax < y + rh)
                        rh = (h - y) - 1;  // 402dcca4..b4

                    // 402dccb8/c8/d0: bit 0 of +0x1C0 suppresses the height.
                    const int32_t flags = rec->collapsed;
                    const int32_t hArg = ((flags & 1) == 0) ? rh : 0;  // movz t0,t3,v0

                    dcOfs += 400;                                                        // s6, 402dccd8
                    ::kernel::iosSetDCViewPortCenter(dcId, x, y, rw, hArg, ofsx, ofsy);  // 402dccd4
                }

                cursor = ::kernel::isysGroupForNext(cursor);  // 402dcce8
                if (cursor == 0)
                    break;     // 402dccf4 (bnel)
                obj = cursor;  // 402dccf8 delay
            }
        }

        if (obj != 0)
            ::kernel::isysGroupForExit(obj);  // 402dccfc/d04
        recOfs += 400;                        // 402dcd20
    }
}

// Exact port of windowSemiTransRate (PREVIEW MANAGER 0x402CEAB8)
inline uint32_t windowSemiTransRate() {
    return cell::manager::windowSemiTransRate;
}

// Exact port of windowDisplayMode (PREVIEW MANAGER 0x402CEAC8)
// UPGRADED: mods -- windowDisplayMode is hookable
inline uint32_t windowDisplayMode() {
    AOM_MOD_HOOK(windowDisplayMode);
    return cell::manager::windowDisplayMode;
}

// Exact port of windowFontColor (PREVIEW MANAGER 0x402CEAD8)
// four ld/sd pairs
// UPGRADED: mods -- windowFontColor is hookable
inline void windowFontColor(uint8_t* windowHandleRaw, uint8_t* colorData) {
    AOM_MOD_HOOK(windowFontColor, windowHandleRaw, colorData);
    ::manager::WindowClass* const windowHandle = reinterpret_cast<::manager::WindowClass*>(windowHandleRaw);
    std::memcpy(windowHandle->fontColor, colorData, 32);
}

// Exact port of windowCheckCursorInRect (PREVIEW MANAGER 0x402CEE40)
// UPGRADED: mods -- windowCheckCursorInRect is hookable
inline int windowCheckCursorInRect(const uint8_t* originObjRaw, const float* rect, const float* point) {
    AOM_MOD_HOOK(windowCheckCursorInRect, originObjRaw, rect, point);
    const ::manager::WindowClass* const originObj = reinterpret_cast<const ::manager::WindowClass*>(originObjRaw);
    const float rectX = rect[0];    // 4011ee44 (delay slot, both paths)
    const float rectY = rect[1];    // 4011ee5c / 4011eebc
    const float pointX = point[0];  // 4011ee48 / 4011eea4
    const float pointY = point[1];  // 4011ee58 / 4011eec0

    // a0 == 0 leaves the origin at the rect itself; otherwise it is shifted by the object's
    // +0x198/+0x19c pair.  4011ee40 `bne a0,zero`.
    float originX = rectX;
    float originY = rectY;
    if (originObj != nullptr) {
        originX = rectX + originObj->scrollX;  // 4011eea0/a8
        originY = rectY + originObj->scrollY;  // 4011eeb8/c4
    }

    if (!(originX <= pointX))
        return 0;  // c.ole.s + bc1f
    if (!(originY <= pointY))
        return 0;  // c.ole.s + bc1f
    if (!(pointX < originX + rect[2]))
        return 0;  // c.olt.s + bc1f
    if (!(pointY < originY + rect[3]))
        return 0;  // c.olt.s + bc1f/bc1tl
    return 1;      // 4011ee98 / 4011eef8
}

// Exact port of windowGetCursorPos (PREVIEW MANAGER 0x402CEF08)
// UPGRADED: mods -- windowGetCursorPos is hookable
inline void windowGetCursorPos(float* out) {
    AOM_MOD_HOOK(windowGetCursorPos, out);
    std::memcpy(out, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::windowCursorX)),
                16);
}

// Exact port of windowSetCursorPos (PREVIEW MANAGER 0x402CEF20)
// UPGRADED: mods -- windowSetCursorPos is hookable
inline void windowSetCursorPos(const int32_t* coordStruct) {
    AOM_MOD_HOOK(windowSetCursorPos, coordStruct);
    // 4011ef34/ef40: `lq` + `sq`, the whole 16 bytes to 0x40313610.
    g_windowState.cursor[0] = coordStruct[0];
    g_windowState.cursor[1] = coordStruct[1];
    g_windowState.cursor[2] = coordStruct[2];
    g_windowState.cursor[3] = coordStruct[3];

    // 4011ef48 / 4011ef50: f12 = src+0, f13 = src+4 -- adjacent floats, not +0/+8.
    const float posX = *reinterpret_cast<const float*>(&coordStruct[0]);
    const float posY = *reinterpret_cast<const float*>(&coordStruct[1]);
    mouseSetCursorPosition(posX, posY);  // 4011ef4c

    // 4011ef54/ef64: *(0x40313604) re-read on each use.
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(g_windowState.base_addr))->cursor_x =
        posX;  // 4011ef60
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(g_windowState.base_addr))->cursor_y =
        posY;  // 4011ef74
}

// Exact port of windowGetCursorPosOnWindow (PREVIEW MANAGER 0x402CEF80)
// UPGRADED: mods -- windowGetCursorPosOnWindow is hookable
inline void windowGetCursorPosOnWindow(uint8_t* windowHandle, float* out) {
    AOM_MOD_HOOK(windowGetCursorPosOnWindow, windowHandle, out);
    WindowHandle* const handle = reinterpret_cast<WindowHandle*>(windowHandle);
    ::manager::WindowClass* windowData = handle->window.get();
    std::memcpy(out, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::windowCursorX)),
                16);
    out[0] -= windowData->clientRect[0];
    out[1] -= windowData->clientRect[1];
}

// Exact port of windowSetCursorPosOnWindow (PREVIEW MANAGER 0x402CEFB8):
// UPGRADED: mods -- windowSetCursorPosOnWindow is hookable
inline void windowSetCursorPosOnWindow(uint8_t* windowHandle, float* inputPos) {
    AOM_MOD_HOOK(windowSetCursorPosOnWindow, windowHandle, inputPos);
    WindowHandle* const handle = reinterpret_cast<WindowHandle*>(windowHandle);
    // Stack locals: 16-byte aligned buffer
    float localPos[4] = {0, 0, 0, 0};

    // Get window object from handle+0x4
    ::manager::WindowClass* windowObj = handle->window.get();

    // Load input position and add window offset
    float inputX = inputPos[0];
    float inputY = inputPos[1];
    float offsetX = windowObj->clientRect[0];
    float offsetY = windowObj->clientRect[1];

    localPos[0] = inputX + offsetX;
    localPos[1] = inputY + offsetY;

    // 402cf00c/10: `lq`/`sq` of the zeroed 16-byte frame slot to 0x40313610, so the quad is
    // (x, y, 0, 0).
    std::memcpy(g_windowState.cursor, localPos, 16);

    // jal mouseSetCursorPosition with f12 = localPos[0], f13 = localPos[1] (swc1 stores).
    mouseSetCursorPosition(localPos[0], localPos[1]);

    // 402cf01c..40: the record pointer *(0x40313604) is re-read for each store.
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(g_windowState.base_addr))->cursor_x = localPos[0];
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(g_windowState.base_addr))->cursor_y = localPos[1];
}

// Exact port of windowGetMouseStatus (PREVIEW MANAGER 0x402CF050)
// UPGRADED: mods -- windowGetMouseStatus is hookable
inline uint32_t windowGetMouseStatus() {
    AOM_MOD_HOOK(windowGetMouseStatus);
    return ::windowMouseStatus();
}

// Exact port of windowGetCurrentWindowHandle (PREVIEW MANAGER 0x402CF060)
// UPGRADED: mods -- windowGetCurrentWindowHandle is hookable
inline uint32_t windowGetCurrentWindowHandle() {
    AOM_MOD_HOOK(windowGetCurrentWindowHandle);
    return ::windowListTail();
}

// Exact port of windowGetTargetWindowHandle (PREVIEW MANAGER 0x402CF070)
// UPGRADED: mods -- windowGetTargetWindowHandle is hookable
inline int windowGetTargetWindowHandle() {
    AOM_MOD_HOOK(windowGetTargetWindowHandle);
    int handle = reinterpret_cast<int&>(::windowListTail());
    if (handle == 0)
        return 0;
    ::manager::WindowClass* data =
        ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(handle))->window.get();
    while (((static_cast<uint32_t>(data->flags) >> 3) & 1) == 0) {
        handle =
            static_cast<int>(::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(handle))->prev.addr);
        if (handle == 0)
            return 0;
        data = ::kernel::ps2mem::ps2ptr<WindowHandle>(static_cast<std::uint32_t>(handle))->window.get();
    }
    return handle;
}

// Exact port of windowDelete (PREVIEW MANAGER 0x402CF0C0):
// UPGRADED: mods -- windowDelete is hookable
inline void windowDelete(void* windowObj) {
    AOM_MOD_HOOK(windowDelete, windowObj);
    if (!windowObj)
        return;
    WindowHandle* obj = reinterpret_cast<WindowHandle*>(windowObj);
    int32_t vtable = static_cast<int32_t>(obj->window.addr);  // *(obj+4)
    ::manager::WindowClass* const vtableObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(vtable));
    if (vtable) {
        int32_t destructorCB = static_cast<int32_t>(vtableObj->deleteFunc);
        if (destructorCB) {
            aomcc_ui_execCodeWord("window +0x3F8", static_cast<uint32_t>(destructorCB),
                                  *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(obj->obj)), vtable, 0);
        }
    }
    ::kernel::iosReleaseDC(static_cast<int32_t>(obj->dc.addr));
}

// Exact port of windowCloseRequest (PREVIEW MANAGER 0x402CF118):
// UPGRADED: mods -- windowCloseRequest is hookable
inline void windowCloseRequest(int32_t windowPtr) {
    AOM_MOD_HOOK(windowCloseRequest, windowPtr);
    ::manager::WindowClass* const windowPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(windowPtr));
    if (windowPtr != 0) {
        windowPtrObj->closeRequest = 1;
    }
}

// Exact port of windowDeleteAllObjByGroup (PREVIEW MANAGER 0x402CF130):
// UPGRADED: mods -- windowDeleteAllObjByGroup is hookable
inline void windowDeleteAllObjByGroup(int groupId) {
    AOM_MOD_HOOK(windowDeleteAllObjByGroup, groupId);
    // Global window list array is at 0x74c8 offset
    // Each group has a 4-byte list head pointer
    int32_t* listPtr = g_windowListArray + groupId;

    // Get first element from the group's list (isysGroupForFirst)
    void* firstElement =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGroupForFirst(
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(static_cast<void*>(listPtr)))))));
    if (firstElement == nullptr) {
        return;
    }

    // Iterate through all windows in this group
    // 4011f164 / 4011f184 `lw s0,0(v0)` is node->obj, folded: the host iterators return the object.
    void* current = firstElement;
    void* windowObj = current;

    while (current != nullptr) {
        windowObj = current;

        // Get window object pointer from list node+0x20 and set close flag at +0x1cc
        ::manager::WindowClass* windowBytes = &reinterpret_cast<::manager::WindowObj*>(windowObj)->window20;
        if (windowBytes != nullptr) {
            windowBytes->closeRequest = 1;
        }

        // Move to next element (isysGroupForNext)
        void* next = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::isysGroupForNext(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(current)))));
        current = next;
    }

    // 4011f188 / 4011f1a0: the tail isysGroupForExit takes s0, the LAST object walked.
    if (windowObj != nullptr) {
        ::kernel::isysGroupForExit(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(windowObj)));
    }
}

// Exact port of windowDeleteControl (PREVIEW MANAGER 0x402CF1C0):
// UPGRADED: mods -- windowDeleteControl is hookable
inline void windowDeleteControl(uint8_t* windowHandle) {
    AOM_MOD_HOOK(windowDeleteControl, windowHandle);
    WindowControl* const control = reinterpret_cast<WindowControl*>(windowHandle);
    ::manager::WindowClass* windowObj = control->window.get();  // 4011f1c4 `lw v0,0(a0)`
    WindowControl* activeListHead = reinterpret_cast<WindowControl*>(static_cast<uintptr_t>(windowObj->controls));

    if (activeListHead == nullptr) {
        // No active list, just cleanup
        ::kernel::iosFree(static_cast<void*>(windowHandle));
        return;
    }

    // Check if first element in list is the target
    WindowControl* firstNext = reinterpret_cast<WindowControl*>(static_cast<uintptr_t>(activeListHead->next));
    if (firstNext == control) {
        // Remove from head of list
        WindowControl* targetNext = reinterpret_cast<WindowControl*>(static_cast<uintptr_t>(control->next));
        activeListHead->next =
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetNext));  // 4011f210 `sw v0,200(v1)`
        ::kernel::iosFree(static_cast<void*>(windowHandle));
        return;
    }

    // Search for target in the list
    WindowControl* prev = activeListHead;
    WindowControl* current = firstNext;

    while (current != nullptr) {
        WindowControl* next = reinterpret_cast<WindowControl*>(static_cast<uintptr_t>(current->next));

        if (next == control) {
            // Found it - remove from list
            WindowControl* targetNext = reinterpret_cast<WindowControl*>(static_cast<uintptr_t>(control->next));
            current->next = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetNext));  // 4011f210 `sw v0,200(v1)`
            break;
        }

        prev = current;
        current = next;
    }

    // Cleanup the window object
    ::kernel::iosFree(static_cast<void*>(windowHandle));
}

// Exact port of windowSetTex (PREVIEW MANAGER 0x402CF2A0):
// UPGRADED: mods -- windowSetTex is hookable
inline void windowSetTex(int32_t texHandle) {
    AOM_MOD_HOOK(windowSetTex, texHandle);
    g_windowTexture = texHandle;
}

// Exact port of windowApplyCreateParams (PREVIEW MANAGER 0x402CF2B0)
// Name invented: not in the binary
// UPGRADED: mods -- windowApplyCreateParams is hookable
// symtab-absent
inline int32_t windowApplyCreateParams(int32_t* obj, int32_t* params, int32_t threadFunc, int32_t a3, int32_t t0arg,
                                       int32_t t1arg) {
    AOM_MOD_HOOK(windowApplyCreateParams, obj, params, threadFunc, a3, t0arg, t1arg);
    const WindowCreateParam* const def = reinterpret_cast<const WindowCreateParam*>(params);
    alignas(16) static const uint32_t kDefaultBlock[8] = {0x80, 0x80, 0x80, 0x80,
                                                          1,    0,    0,    0};  // 0x40319E10, file 0x119e10
    // s1 = (obj type byte +8 == 0xc) ? obj+0x20 : 0   (lbu / xori 0xc / movz)
    ::manager::WindowClass* const winObj = (*(reinterpret_cast<uint8_t*>(obj) + 8) == 0x0c)
                                               ? &reinterpret_cast<::manager::WindowObj*>(obj)->window20
                                               : nullptr;
    // iosSPrintf(win+0x98, "%s", def->caption); iosSPrintf(win+0x74, "%s", def->name)
    ::kernel::iosSPrintf(reinterpret_cast<char*>(&winObj->caption[0]), "%s",
                         reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(def->caption))));
    ::kernel::iosSPrintf(reinterpret_cast<char*>(&winObj->name[0]), "%s",
                         reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(def->name))));
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&winObj->group)));
    std::memcpy(winObj->rect, def->rect, 16);             // ldl/ldr pair
    std::memcpy(&winObj->bgColorRG, &def->bgColorRG, 8);  // ld/sd qwords
    std::memcpy(&winObj->bgColorBA, &def->bgColorBA, 8);
    std::memcpy(winObj->fontColor, kDefaultBlock, 32);  // template -> +0x1f0..0x20f
    {
        const uint32_t sp20[4] = {0, 0, 0, 64};  // memset(sp+0x20,0,16); +0x2c=64
        std::memcpy(winObj->outlineRgba, sp20, 16);
    }
    winObj->hasTitleBar = static_cast<uint32_t>(def->hasTitleBar);
    winObj->hasCloseButton = static_cast<uint32_t>(def->hasCloseButton);  // params +0x30/+0x34
    winObj->hasMinimizeButton = static_cast<uint32_t>(def->hasMinimizeButton);
    winObj->unused_240 = static_cast<uint32_t>(def->unused_3C);  // +0x38/+0x3c
    winObj->unused_244 = static_cast<uint32_t>(def->unused_40);  // +0x40
    winObj->unused_248 = 0.0f;
    winObj->unused_24C = static_cast<uint32_t>(0);
    winObj->outlineMode = static_cast<uint32_t>(0);
    winObj->flagWords[1] = static_cast<uint32_t>(::manager::kWindowDragNone);
    // 64-bit flags at +0x1b8: clear bits 2..10 (masks -5,-9,-17,-33,-65,-129,-257,-513,-1025),
    // then set 5/6/7 from params +0x4c/+0x44/+0x48 bit 0 (dsll 5/6/7).
    uint64_t* flagsP = &winObj->flags;
    uint64_t f = *flagsP & ~0x7fcull;
    f |= static_cast<uint64_t>(static_cast<uint32_t>(def->visible) & 1u) << 5;     // +0x4c
    f |= static_cast<uint64_t>(static_cast<uint32_t>(def->resizable) & 1u) << 6;   // +0x44
    f |= static_cast<uint64_t>(static_cast<uint32_t>(def->snapCursor) & 1u) << 7;  // +0x48
    *flagsP = f;
    // 0.0f fan-out (f0 = (float)*(win+0x248), just zeroed) + zeroed control words
    winObj->contentHeight = 0.0f;
    winObj->cursorLocalY = 0.0f;
    winObj->cursorLocalX = 0.0f;
    winObj->wheelDelta = 0.0f;
    winObj->scrollX = 0.0f;
    winObj->scrollY = 0.0f;
    winObj->contentWidth = 0.0f;
    winObj->collapsed = static_cast<uint32_t>(0);
    winObj->hitMask = static_cast<uint32_t>(0);
    winObj->raiseRequest = static_cast<uint32_t>(0);
    winObj->closeRequest = static_cast<uint32_t>(0);
    winObj->unused_1D0 = static_cast<uint32_t>(0);
    winObj->unused_1D4 = static_cast<uint32_t>(0);
    winObj->controls = static_cast<uint32_t>(0);
    winObj->userData = static_cast<uint32_t>(static_cast<uint32_t>(def->userData));  // +0x5c
    const uint32_t cb = static_cast<uint32_t>(def->initFunc);                        // +0x60
    winObj->initFunc = static_cast<uint32_t>(cb);                                    // stored ALWAYS (delay slot)
    if (cb != 0) {                                                                   // jalr through +0x60
        winObj->initWork = static_cast<uint32_t>(static_cast<uint32_t>(aomcc_ui_execCodeWord(  // (obj[0], win)
            "window +0x3EC", cb, obj[0], static_cast<int32_t>(reinterpret_cast<uintptr_t>(winObj)), 0)));
    } else {
        winObj->initWork = static_cast<uint32_t>(0);
    }
    winObj->drawFunc = static_cast<uint32_t>(static_cast<uint32_t>(def->drawFunc));        // +0x64 drawCallback
    winObj->subDrawFunc = static_cast<uint32_t>(static_cast<uint32_t>(def->subDrawFunc));  // +0x68 subDrawCallback
    winObj->deleteFunc = static_cast<uint32_t>(static_cast<uint32_t>(def->deleteFunc));    // +0x6c
    int32_t setup[9];                                                                      // memset(sp+0x30,0,36)
    std::memset(setup, 0, 36);
    setup[0] = threadFunc;
    setup[2] = a3;
    setup[3] = t0arg;
    setup[5] = t1arg;                                      // sw s7/s6/s4/s5
    initScriptObj(reinterpret_cast<uint8_t*>(obj), setup,  // jal 0x4027fbb8,
                  static_cast<uint32_t>(obj[0]));          // a2=*(obj)
    return 1;                                              // addiu v0,zero,1
}

// Exact port of GetWindowClass (PREVIEW MANAGER 0x402CF590)
// UPGRADED: mods -- GetWindowClass is hookable
inline uint8_t* GetWindowClass(uint8_t* objPtr) {
    AOM_MOD_HOOK(GetWindowClass, objPtr);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(objPtr));
    if (reinterpret_cast<const ::kernel::IsysObj*>(o)->type != ::kernel::kWindowObj)
        return nullptr;
    return reinterpret_cast<uint8_t*>(&reinterpret_cast<::manager::WindowObj*>(o)->window20);
}

// Exact port of CreateWindowObj (PREVIEW MANAGER 0x402CF5B0)
// UPGRADED: mods -- CreateWindowObj is hookable
inline int32_t CreateWindowObj(int32_t groupId, int32_t* windowDef, int32_t a2cb, int32_t a3) {
    AOM_MOD_HOOK(CreateWindowObj, groupId, windowDef, a2cb, a3);
    const WindowCreateParam* const def = reinterpret_cast<const WindowCreateParam*>(windowDef);
    const int32_t n = def->itemCount;  // lw v1,88(s0)
    const int32_t size = def->extraSize + n * 0x103 + 0x4703;
    const int32_t obj = ::kernel::_isysCreateObj(groupId, ::kernel::kWindowObj, 0x420, size,
                                                 static_cast<int32_t>(::kernel::name_registry::handleOf(
                                                     ::kernel::name_registry::fn::manager::windowThunkGetPosition)),
                                                 16);  // @0x4011f604
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::windowCleanupThunk))));  // @0x4011f618
    windowApplyCreateParams(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))), windowDef,
                            (a2cb != 0)
                                ? a2cb
                                : static_cast<int32_t>(::kernel::name_registry::handleOf(
                                      ::kernel::name_registry::fn::manager::windowTickApplyParams)),  // @0x4011f634/3c
                            0x41a0, 3, a3);                                                           // @0x4011f644
    return obj;                                                                                       // @0x4011f64c
}

// Exact port of toggleDebPcWinWindow (PREVIEW MANAGER 0x402d90b8):
// UPGRADED: mods -- toggleDebPcWinWindow is hookable
inline void toggleDebPcWinWindow() {
    AOM_MOD_HOOK(toggleDebPcWinWindow);
    // Original: jr ra; nop (empty return)
    // PC replacement: reserved for future ImGui debug window toggle
}

// Exact port of windowSpriteMenuArrow (RETAIL MANAGER 0x402D7C48)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C9BF0 -- display layer 30 (retail renumbered the layers)
// UPGRADED: mods -- windowSpriteMenuArrow is hookable
// PREVIEW/ghidra 0x402C9BF0
inline void windowSpriteMenuArrow(int32_t windowRaw, int32_t x, int32_t y16) {
    AOM_MOD_HOOK(windowSpriteMenuArrow, windowRaw, x, y16);
    ::manager::WindowClass* const window =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(windowRaw));
    ::manager::WindowClass* const w = window;

    // 40119c24/34: seconds since boot, doubled (`add.s f0,f0,f0` @40119c44).
    const float twiceSeconds =
        ::kernel::iosGetSecondFromTCount(static_cast<int64_t>(::kernel::platform::iosGetTCountExtension())) * 2.0f;
    // 40119c4c..64: frac via cvt.w.s + cvt.s.w (EE truncates), then *8.0f - 18.0f.
    const float blink =
        (twiceSeconds - static_cast<float>(static_cast<int32_t>(twiceSeconds))) * 8.0f  // f25 = 0x41000000
        - 18.0f;                                                                        // f2  = 0x41900000

    ::kernel::iosDlPushLayer(30);

    const int32_t tex = reinterpret_cast<int32_t&>(windowState());  // 40119c74
    if (tex != 0) {                                                 // 40119c7c  beq v1,zero,0x40119c8c
        texTransRequest(tex, 3, 0);                                 // 40119c84, a1 = 3 (@40119c70), a2 = 0
    }

    ::kernel::gsRegBegin();  // 40119ca0

    // 40119c8c..cf8: window-relative pixel origin.  0x198/0x19C are the window's draw origin and
    // 0x26C/0x270 its size -- the identical pairing renderSubWindowElements uses below.
    float px = static_cast<float>(x)       // cvt.s.w f20 @40119c90
               + w->scrollX                // lwc1 f3,408(s0)
               - w->clientRect[2] * 0.5f;  // lwc1 f1,620(s0) * 0x3f000000
    float py = static_cast<float>(y16)     // cvt.s.w f21 @40119cb8
               + w->scrollY                // lwc1 f2,412(s0)
               - w->clientRect[3] * 0.5f;  // lwc1 f0,624(s0) * 0x3f000000

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);  // 40119cf4  TEST_1  (a1 = lui a1,0x0003)
    px += blink;                                         // 40119d08  add.s f20,f20,f24 (delay slot
                                                         //           of the jal below -- runs first)
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x4d);       // 40119d04  PRIM = fan | IIP | ABE
    // 40119d0c..1c: lui 0x3f80 / dsll 16 / ori 0x7000 / dsll 16 / ori 0x80c0.
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) |
                                              0x700080c0LL));  // 40119d20  RGBAQ (Q=1.0f, A70 B00 G80 RC0)

    // Vertex scaling is common to all three: (v + 2048.0f) * 16.0f then cvt.w.s (EE truncates).
    // f23 = 0x45000000 = 2048.0f (GS 12.4 window centre), f22 = 0x41800000 = 16.0f.
    // s1 = lui 0xfffe / ori 0x524f / dsll32 0 (40119c94..9c) = the XYZ2 Z word.
    const int64_t z = static_cast<int64_t>(0xfffe524f00000000ULL);

    // Vertex 1 (40119d28..68): px + 8.0f (f25), py + 3.0f (0x40400000).  mfc1 sign-extends to 64.
    const int64_t vx1 =
        static_cast<int64_t>(static_cast<int32_t>(((px + 8.0f) + 2048.0f) * 16.0f));  // mfc1 s0 @40119d50
    const int64_t vy1 = static_cast<int64_t>(static_cast<int32_t>(((py + 3.0f) + 2048.0f) * 16.0f))
                        << 16;                                // mfc1 a1 / dsll 16 @40119d58/5c
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, vx1 | vy1 | z);  // 40119d64  XYZ2

    // Vertex 2 (40119d6c..b4): px is PERMANENTLY advanced by 11.0f (0x41300000, `add.s f20,f20,f1`
    // @40119d80); py + 7.5f (0x40f00000).  f20 is dead after 40119d90, so the mutation is faithful.
    px += 11.0f;
    const int64_t vx2 = static_cast<int64_t>(static_cast<int32_t>((px + 2048.0f) * 16.0f));  // mfc1 v0 @40119d9c
    const int64_t vy2 = static_cast<int64_t>(static_cast<int32_t>(((py + 7.5f) + 2048.0f) * 16.0f))
                        << 16;                                // mfc1 a1 / dsll 16 @40119da4/a8
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, vx2 | vy2 | z);  // 40119db0  XYZ2

    // Vertex 3 (40119db8..e4): py advanced by 12.0f (0x41400000, `add.s f21,f21,f0` @40119dc4);
    // the X word is REUSED from vertex 1 -- `or s0,s0,v0` @40119ddc ORs the new Y into live s0.
    py += 12.0f;
    const int64_t vy3 = static_cast<int64_t>(static_cast<int32_t>((py + 2048.0f) * 16.0f))
                        << 16;                                // mfc1 v0 / dsll 16 @40119dd4/d8
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, vx1 | vy3 | z);  // 40119de0  XYZ2

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);  // 40119df0  TEST_1 restore (lui/ori)
    ::kernel::gsRegEnd();                                // 40119df8
    ::kernel::iosDlPopLayer();                           // 40119e28  tail j 0x400128d0
}

// Exact port of renderSubWindowElements (RETAIL MANAGER 0x402D9890)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CB838 -- display layer 30 (retail renumbered the layers)
// UPGRADED: mods -- renderSubWindowElements is hookable
inline void renderSubWindowElements(int32_t windowObj, int alpha) {
    AOM_MOD_HOOK(renderSubWindowElements, windowObj, alpha);
    int windowObjInt = windowObj;
    ::manager::WindowClass* const windowObjIntObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(windowObjInt));
    int listHead = static_cast<int>(windowObjIntObj->controls);
    if (listHead == 0) {
        return;
    }

    float constant1 = 1.0f;
    int currentElement = listHead;
    WindowControl* el = ::kernel::ps2mem::ps2ptr<WindowControl>(static_cast<std::uint32_t>(currentElement));
    float extentX = el->x;

    while (true) {
        float screenRight, screenLeft, screenBottom, screenTop, extentY;
        int elemType;
        uint32_t callback;  // 4-byte PS2 code word (4011bd94 `lw`)

        // Compute max X with width
        extentX = extentX + el->width;
        if (windowObjIntObj->contentWidth < extentX) {
            windowObjIntObj->contentWidth = extentX;
        }

        // Compute max Y with height
        extentY = el->y + el->height;
        if (windowObjIntObj->contentHeight < extentY) {
            windowObjIntObj->contentHeight = extentY;
        }

        // Bounds check: element must be inside viewport
        screenRight = el->x + el->width + windowObjIntObj->scrollX;
        if (screenRight < 0.0f) {
            currentElement = static_cast<int>(el->next);  // bc1fl delay slot: lw s1,200(s1)
        } else {
            screenLeft = el->x + windowObjIntObj->scrollX;
            if (screenLeft >= windowObjIntObj->rect[2]) {
                currentElement = static_cast<int>(el->next);  // bc1fl delay slot: lw s1,200(s1)
            } else {
                screenBottom = el->y + el->height + windowObjIntObj->scrollY;
                if (screenBottom < 0.0f) {
                    currentElement = static_cast<int>(el->next);  // bc1fl delay slot: lw s1,200(s1)
                } else {
                    screenTop = el->y + windowObjIntObj->scrollY;
                    if (screenTop >= windowObjIntObj->rect[3]) {
                        currentElement = static_cast<int>(el->next);  // bc1fl delay slot: lw s1,200(s1)
                    } else {
                        // Element is in bounds - dispatch based on type
                        elemType = el->type;
                        callback = 0;

                        if (elemType == 3) {
                            // Type 3: textured sprite
                            float posX = el->x;
                            float posY = el->y;
                            float sizeX = el->width;
                            float sizeY = el->height;
                            float alphaF = static_cast<float>(alpha);
                            int texHandle = static_cast<int>(el->content);
                            int uvCoords[2] = {0, 0};

                            if (texHandle == 0) {
                                callback = el->callback;
                            } else {
                                // Get texture coordinates
                                ::kernel::iosDlPushLayer(30);
                                texTransRequest(texHandle, 3, 0);
                                texGetSize(texHandle, &uvCoords[0], &uvCoords[1]);
                                ::kernel::gsRegBegin();

                                // 4011bb64 `lw v1,32(s0)` then 4011bb74 `lw s0,12(v1)` -- both 4-byte.
                                uint16_t* texInfoPtr = ::kernel::ps2mem::ps2ptr<uint16_t>(
                                    static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(
                                                                   ::kernel::ps2mem::ps2ptr<::manager::TexObject>(
                                                                       static_cast<std::uint32_t>(texHandle))
                                                                       ->ntoHeader)
                                                                   ->clutRecord));
                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);

                                float windowW = windowObjIntObj->clientRect[2];
                                float windowH = windowObjIntObj->clientRect[3];
                                float halfW = windowW * 0.5f;
                                float halfH = windowH * 0.5f;

                                if (sizeX != 0.0f) {
                                    windowW = sizeX;
                                }
                                if (sizeY != 0.0f) {
                                    windowH = sizeY;
                                }

                                uint16_t texU = texInfoPtr[0];
                                uint16_t texV = texInfoPtr[2];
                                int cR = static_cast<int>(el->foreColorR >> 1);
                                int cG = static_cast<int>(el->foreColorG >> 1);
                                int cB = static_cast<int>(el->foreColorB >> 1);
                                int cA = static_cast<int>(el->foreColorA);
                                spriteDrawUVSensitive(
                                    static_cast<int>((posX + windowObjIntObj->scrollX) - halfW),
                                    static_cast<int>((posY + windowObjIntObj->scrollY) - halfH),
                                    static_cast<int>(windowW), static_cast<int>(windowH), static_cast<int>(alphaF),
                                    texU, texV, (uvCoords[0] - 1) * 0x10 + static_cast<uint32_t>(texU),
                                    (uvCoords[1] - 1) * 0x10 + static_cast<uint32_t>(texV), cR, cG, cB, cA);

                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
                                ::kernel::gsRegEnd();
                                ::kernel::iosDlPopLayer();
                                callback = el->callback;
                            }
                        } else if (elemType < 4) {
                            if (elemType == 0) {
                                // Type 0: colored rectangle
                                float posX = el->x;
                                float posY = el->y;
                                float sizeX = el->width;
                                float sizeY = el->height;

                                ::kernel::iosDlPushLayer(30);
                                ::kernel::gsRegBegin();
                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);

                                if (sizeX == 0.0f) {
                                    sizeX = windowObjIntObj->clientRect[2] + constant1;
                                }

                                if (sizeY == 0.0f) {
                                    sizeY = windowObjIntObj->clientRect[3] + constant1;
                                }

                                {
                                    int cR = static_cast<int>(el->backColorR);
                                    int cG = static_cast<int>(el->backColorG);
                                    int cB = static_cast<int>(el->backColorB);
                                    int cA = static_cast<int>(el->backColorA);
                                    spriteDrawNoTex(static_cast<int>((posX + windowObjIntObj->scrollX) -
                                                                     windowObjIntObj->clientRect[2] * 0.5f),
                                                    static_cast<int>((posY + windowObjIntObj->scrollY) -
                                                                     windowObjIntObj->clientRect[3] * 0.5f),
                                                    static_cast<int>(sizeX), static_cast<int>(sizeY), alpha, cR, cG, cB,
                                                    cA);
                                }

                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
                                ::kernel::gsRegEnd();
                                ::kernel::iosDlPopLayer();

                                // Copy some state from element to window object
                                uint64_t stateData1 = el->foreColorBA;
                                uint32_t stateData2 = el->unused_fontColor5;
                                reinterpret_cast<uint64_t&>(windowObjIntObj->fontColor[0]) = el->foreColorRG;
                                reinterpret_cast<uint64_t&>(windowObjIntObj->fontColor[2]) = stateData1;
                                windowObjIntObj->fontColor[5] = stateData2;

                                windowPrintf(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(windowObjInt)),
                                             ::kernel::ps2mem::ps2ptr<const char>(
                                                 static_cast<std::uint32_t>(cell::manager::windowFmtStr)),
                                             el->x, el->y, el->content);

                                callback = el->callback;
                            } else {
                                callback = el->callback;
                            }
                        } else {
                            if (elemType == 4) {
                                // Type 4: colored rectangle (variant)
                                float posX = el->x;
                                float posY = el->y;
                                float sizeX = el->width;
                                float sizeY = el->height;

                                ::kernel::iosDlPushLayer(30);
                                ::kernel::gsRegBegin();
                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);

                                if (sizeX == 0.0f) {
                                    sizeX = windowObjIntObj->clientRect[2] + constant1;
                                }

                                if (sizeY == 0.0f) {
                                    sizeY = windowObjIntObj->clientRect[3] + constant1;
                                }

                                {
                                    int cR = static_cast<int>(el->foreColorR);
                                    int cG = static_cast<int>(el->foreColorG);
                                    int cB = static_cast<int>(el->foreColorB);
                                    int cA = static_cast<int>(el->foreColorA);
                                    spriteDrawNoTex(static_cast<int>((posX + windowObjIntObj->scrollX) -
                                                                     windowObjIntObj->clientRect[2] * 0.5f),
                                                    static_cast<int>((posY + windowObjIntObj->scrollY) -
                                                                     windowObjIntObj->clientRect[3] * 0.5f),
                                                    static_cast<int>(sizeX), static_cast<int>(sizeY), alpha, cR, cG, cB,
                                                    cA);
                                }

                                ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
                                ::kernel::gsRegEnd();
                                ::kernel::iosDlPopLayer();
                            }
                            callback = el->callback;
                        }

                        // Call optional callback
                        if (callback != 0) {
                            aomcc_ui_execCodeWord("control +0xC0", callback, currentElement, 0, 0);
                            currentElement = static_cast<int>(el->next);
                        } else {
                            currentElement = static_cast<int>(el->next);
                        }
                    }
                }
            }
        }
        if (currentElement == 0) {
            return;
        }
        el = ::kernel::ps2mem::ps2ptr<WindowControl>(static_cast<std::uint32_t>(currentElement));
        extentX = el->x;
    }
}

}  // namespace manager
