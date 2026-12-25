#pragma once

#include <cstddef>
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // ps2low() — sub-64KB main-RAM shadow
#include "window_class_struct.h"
extern "C" void aomcc_wind_execStopCallback(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

namespace manager {

struct WindowSystemState {
    int32_t texture;       // +0x00  windowSetTex
    int32_t base_addr;     // +0x04  mouse record, a PS2 pointer (usbdevMouseGetStatus)
    int32_t mouseButton1;  // +0x08  // guess
    int32_t mouseButton2;  // +0x0C  // guess
    union {
        int32_t cursor[4];  // +0x10  the cursor quad, copied whole
        struct {
            float cursorX;  // +0x10
            float cursorY;  // +0x14
        };
    };
    int32_t menuRegionHit;  // +0x20  // guess
    int32_t listHead;       // +0x24  window list head, a PS2 pointer  // guess
    int32_t listTail;       // +0x28  window list tail, a PS2 pointer  // guess
    uint8_t pad2C[4];       // +0x2C
    int32_t titleColorR;    // +0x30  0..255
    int32_t titleColorG;    // +0x34
    int32_t titleColorB;    // +0x38
    int32_t titleColorA;    // +0x3C  0x80 = opaque: windowDrawTitle scales it by 1/128
    int32_t semiTransRate;  // +0x40  windowSemiTransRate returns its address
    int32_t displayMode;    // +0x44  windowDisplayMode returns its address
    uint8_t pad48[8];       // +0x48  tail padding: the sq at +0x10 makes the block 16-aligned
};
static_assert(offsetof(WindowSystemState, cursorX) == 0x10, "cursorX");
static_assert(offsetof(WindowSystemState, cursorY) == 0x14, "cursorY");
static_assert(offsetof(WindowSystemState, listHead) == 0x24, "listHead");
static_assert(offsetof(WindowSystemState, listTail) == 0x28, "listTail");
static_assert(offsetof(WindowSystemState, titleColorR) == 0x30, "titleColorR");
static_assert(offsetof(WindowSystemState, titleColorG) == 0x34, "titleColorG");
static_assert(offsetof(WindowSystemState, titleColorB) == 0x38, "titleColorB");
static_assert(offsetof(WindowSystemState, titleColorA) == 0x3C, "titleColorA");
static_assert(offsetof(WindowSystemState, semiTransRate) == 0x40, "semiTransRate");
static_assert(offsetof(WindowSystemState, displayMode) == 0x44, "displayMode");
static_assert(sizeof(WindowSystemState) == 0x50, "window-state block +0x00..+0x4F");

inline WindowSystemState& g_windowState =
    *reinterpret_cast<WindowSystemState*>(std::uintptr_t{cell::manager::windowState});

// sect13 + 0x68C8: the record mouseInit seeds, mouseSetCursorPosition and the USB callback write.
inline USBMouseState& g_usbMouseState = *reinterpret_cast<USBMouseState*>(std::uintptr_t{cell::manager::usbMouseState});

// Exact port of usbdevMouseGetStatus (PREVIEW MANAGER 0x402C4C58)
// UPGRADED: mods -- usbdevMouseGetStatus is hookable
inline int32_t usbdevMouseGetStatus() {
    AOM_MOD_HOOK(usbdevMouseGetStatus);
    return static_cast<int32_t>(cell::manager::usbdevMouseStatus);  // .bss+0x6854 (sect=13 LO16 @0x402c4c60)
}

// Exact port of windowInit (PREVIEW MANAGER 0x402CF220):
// UPGRADED: mods -- windowInit is hookable
//   initializes window system global state and linked list structures
inline void windowInit() {
    AOM_MOD_HOOK(windowInit);
    // Initialize window system globals
    g_windowState.titleColorR = 0xff;
    g_windowState.titleColorA = 0x70;
    g_windowState.menuRegionHit = 0;
    g_windowState.listHead = 0;
    g_windowState.listTail = 0;
    g_windowState.titleColorB = 0xff;
    g_windowState.titleColorG = 0xff;

    // Get base address for window data structures
    g_windowState.base_addr = usbdevMouseGetStatus();

    int32_t addr = static_cast<int32_t>(cell::manager::windowGroups);  // .bss+0x74c8 (sect=13 LO16 @0x402cf26c)
    for (int i = 0; i < 2; i++) {
        ::kernel::isysInitGroup(addr);
        addr += 4;
    }
}

// The cursor lanes of the window-state block (0x40313610 / 0x40313614).
inline float& g_cursorX = *reinterpret_cast<float*>(std::uintptr_t{cell::manager::windowCursorX});
inline float& g_cursorY = *reinterpret_cast<float*>(std::uintptr_t{cell::manager::windowCursorY});

// Exact port of windowFindCursorHit (PREVIEW MANAGER 0x402C9E30)
// Name invented: not in the binary
// UPGRADED: mods -- windowFindCursorHit is hookable
inline int32_t windowFindCursorHit() {
    AOM_MOD_HOOK(windowFindCursorHit);
    extern std::uint32_t& windowListTail;  // 0x40313628 (4-byte PS2 pointer)
    if (windowListTail == 0)
        return 0;

    int32_t listNode = static_cast<int32_t>(windowListTail);
    ::manager::WindowClass* windowObj =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(listNode))->window.addr)));

    while (true) {
        uint64_t flags = windowObj->flags;
        if (((flags << 0x1b) >> 0x20) & 1) {
            // Visible, check bounds
            float winX = windowObj->frameRect[0];
            float winY = windowObj->frameRect[1];
            float winW = windowObj->frameRect[2];
            float winH = windowObj->frameRect[3];

            if (winX <= g_cursorX && winY <= g_cursorY && g_cursorX < winX + winW && g_cursorY < winY + winH) {
                return listNode;
            }
        }

        // Move to next node
        listNode = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(listNode))->prev.addr);
        if (listNode == 0)
            break;
        windowObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(listNode))->window.addr)));
    }

    return 0;
}

// Exact port of mouseGetStatus (RETAIL MANAGER 0x402D1C40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3FC8 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UPGRADED: mods -- mouseGetStatus is hookable
//   UNRECOVERABLE: the RETURN TYPE.  v0 is live at `jr ra`, but only because 0x40114244
//   `addiu v0,s1,26616` reloaded the global base for the trailing stores — nothing in the body
//   computes a result.  A `void` function and an `int32_t` one returning that address compile
//   identically here.  CHOICE: `void`.  Tie-breakers: neither of the two call sites reads v0
//   (0x40114DD4 is followed by `addiu a0,s0,96`; 0x40114E0C by `addiu a0,s0,92`), and the
//   signature already standing on this body was `void`.
//
// 0x40113FF8..0x4011401C: the deltas are truncated to int before they are added.
// 0x4011415C..0x40114170: the wrap is subtracted from all four floats, +0x00..+0x0C, so the caller
// receives the adjusted +0x08/+0x0C.
// The copy is 84 bytes, the size of USBMouseState.
// The clear at the end is mouseClearStatus inlined.
inline void mouseGetStatus(uint8_t* outState) {
    AOM_MOD_HOOK(mouseGetStatus, outState);
    // getDrawScreenWidth/Height resolve to the ::kernel ones (declared
    // before this namespace) — do NOT re-declare here at block scope, which would
    // shadow them with an undefined manager:: overload.

    const int32_t deltaXWord = static_cast<int32_t>(g_usbMouseState.delta_x);  // 40113ff8/fc
    const int32_t deltaYWord = static_cast<int32_t>(g_usbMouseState.delta_y);  // 40114004/08
    float accX = g_usbMouseState.cursor_x + static_cast<float>(deltaXWord);    // 40114014/20
    float accY = g_usbMouseState.cursor_y + static_cast<float>(deltaYWord);    // 4011401c/24
    g_usbMouseState.cursor_x = accX;                                           // 40114028
    g_usbMouseState.cursor_y = accY;                                           // 40114030

    // Wrap X to screen bounds (±width/2)
    int screenW = ::kernel::getDrawScreenWidth();
    int halfW = screenW >> 1;
    float wrapX;
    if (accX > static_cast<float>(halfW)) {
        wrapX = accX - static_cast<float>(halfW);
    } else if (accX < static_cast<float>(-halfW)) {
        wrapX = accX + static_cast<float>(halfW);
    } else {
        wrapX = accX - accX;  // zero
    }

    // Wrap Y to screen bounds (±height/2)
    int screenH = ::kernel::getDrawScreenHeight();
    int halfH = screenH >> 1;
    float wrapY;
    if (accY > static_cast<float>(halfH)) {
        wrapY = accY - static_cast<float>(halfH);
    } else if (accY < static_cast<float>(-halfH)) {
        wrapY = accY + static_cast<float>(halfH);
    } else {
        wrapY = accY - accY;  // zero
    }

    g_usbMouseState.cursor_x -= wrapX;  // 4011415c / 40114174   +0x00
    g_usbMouseState.cursor_y -= wrapY;  // 40114164 / 40114178   +0x04
    g_usbMouseState.delta_x -= wrapX;   // 40114168 / 4011417c   +0x08
    g_usbMouseState.delta_y -= wrapY;   // 40114170 / 40114184   +0x0C

    const uint8_t* const copySrc = reinterpret_cast<const uint8_t*>(&g_usbMouseState);
    for (uint32_t i = 0; i < 0x54u; ++i) {  // 4011418c..4011424c
        outState[i] = copySrc[i];
    }

    // Reset input deltas and button state for next frame
    g_usbMouseState.delta_x = 0.0f;
    g_usbMouseState.delta_y = 0.0f;
    g_usbMouseState.delta_wheel = 0.0f;
    for (int i = 0; i < 3; i++) {
        g_usbMouseState.held[i] = 0;
        g_usbMouseState.pressed[i] = 0;
        g_usbMouseState.doubleClicked[i] = 0;
        g_usbMouseState.released[i] = 0;
    }
}

// Forward declarations for sub-window draw functions and render-state callees.
extern void iosDlPushLayer(int32_t layer);
extern void gsReg(int32_t regAddr, int64_t regData);

// Forward declare renderSubWindowElements — defined in window.h (included at bottom)
void renderSubWindowElements(int32_t windowObj, int alpha);

// The window-state block's texture handle, 0x40313600.
inline int32_t& g_windowTexture = g_windowState.texture;

// Global: current active window handle (0x40313628)
inline int32_t g_currentWindowHandle = 0;

void windowSetCursorPosOnWindow(uint8_t* windowHandle, float* inputPos);

// Global window list array (0x74c8 offset from base)
inline int32_t* g_windowListArray = nullptr;  // Initialized by windowInit

}  // namespace manager

#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "window.h"

#include "../window/window.h"
// === end transitional wrapper ===
