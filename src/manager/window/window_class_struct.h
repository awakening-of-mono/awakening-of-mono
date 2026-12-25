#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../kernel/render/ios_dc_struct.h"

namespace manager {

enum WindowDragMode : std::int32_t {  // guess
    kWindowDragNone = 0,              // guess
    kWindowDragTitle = 1,             // guess
    kWindowDragBody = 2,              // guess
    kWindowResizeTop = 3,             // guess
    kWindowResizeLeft = 4,            // guess
    kWindowResizeRight = 5,           // guess
    kWindowResizeBottom = 6,          // guess
    kWindowResizeTopLeft = 7,         // guess
    kWindowResizeTopRight = 8,        // guess
    kWindowResizeBottomLeft = 9,      // guess
    kWindowResizeBottomRight = 10,    // guess
};

// windowGetCursorHitMask: bit 0 the window is focused; 0x4/0x8/0x10 the cursor lies in the client rect, a title
// box, a resize box; then the mouse's pressed, double-clicked, released and held words for buttons 0..2.
enum WindowHitFlags : std::int32_t {
    kWindowHitFocused = 0x1,
    kWindowHitClient = 0x4,
    kWindowHitTitle = 0x8,
    kWindowHitResize = 0x10,
    kWindowHitMouseDecide = 0x20,  // guess
    kWindowHitMouseCancel = 0x40,  // guess
    kWindowHitMousePress2 = 0x80,
    kWindowHitMouseDouble0 = 0x100,
    kWindowHitMouseDouble1 = 0x200,
    kWindowHitMouseDouble2 = 0x400,
    kWindowHitMouseRelease0 = 0x800,
    kWindowHitMouseRelease1 = 0x1000,
    kWindowHitMouseRelease2 = 0x2000,
    kWindowHitMouseHeld0 = 0x4000,
    kWindowHitMouseHeld1 = 0x8000,
    kWindowHitMouseHeld2 = 0x10000,
    kWindowHitPadDecide = 0x20000,  // guess
    kWindowHitPadCancel = 0x40000,  // guess
    kWindowHitDecide = 0x20020,     // guess
    kWindowHitCancel = 0x40040,     // guess
};

// GetWindowClass: object + 0x20 of a type-12 object; CreateWindowObj allocates 0x420 with the 0x20 header.
struct WindowClass {
    std::uint8_t pad00[0x70];
    std::uint32_t group;
    char name[0x20];       // guess
    std::uint32_t handle;  // guess
    char caption[0x100];   // guess
    float scrollX;         // guess
    float scrollY;         // guess
    float contentWidth;    // guess
    float contentHeight;   // guess
    float rect[4];         // guess
    union {
        std::uint64_t flags;        // guess
        std::int32_t flagWords[2];  // [1]: the drag/resize mode (WindowDragMode)  // guess
    };
    std::int32_t collapsed;     // guess
    std::int32_t hitMask;       // guess
    std::int32_t raiseRequest;  // guess
    std::int32_t closeRequest;
    std::int32_t unused_1D0;  // only zeroed
    std::int32_t unused_1D4;  // only zeroed
    float cursorLocalX;       // guess
    float cursorLocalY;       // guess
    float wheelDelta;         // guess
    std::uint8_t pad1E4[0xC];
    std::uint32_t fontColor[8];
    std::uint64_t bgColorRG;  // guess
    union {
        std::uint64_t bgColorBA;       // guess
        std::uint32_t bgColorBA32[2];  // guess
    };
    std::uint32_t outlineRgba[4];          // guess
    std::uint32_t hasTitleBar;             // guess
    std::uint32_t hasCloseButton;          // guess
    std::uint32_t hasMinimizeButton;       // guess
    std::uint32_t unused_titleButtonFlag;  // never set; only sizes unused_titleButtonRect (computeBoundingStructure)
    std::uint32_t unused_240;              // written, never read
    std::uint32_t unused_244;              // written, never read
    float unused_248;                      // only zeroed
    std::uint32_t unused_24C;              // only zeroed
    std::uint32_t outlineMode;             // guess
    float frameRect[4];                    // guess
    float clientRect[4];                   // guess
    float titleLeftRect[4];                // guess
    float titleRect[4];                    // guess
    float titleRightRect[4];               // guess
    float closeButtonRect[4];              // guess
    float minimizeButtonRect[4];           // guess
    float unused_titleButtonRect[4];       // written, never read; guess
    float resizeTopLeftRect[4];            // guess
    float resizeTopRect[4];                // guess
    float resizeTopRightRect[4];           // guess
    float resizeLeftRect[4];               // guess
    float resizeRightRect[4];              // guess
    float resizeBottomLeftRect[4];         // guess
    float resizeBottomRect[4];             // guess
    float resizeBottomRightRect[4];        // guess
    float hScrollLeftRect[4];              // guess
    float hScrollTrackRect[4];             // guess
    float hScrollRightRect[4];             // guess
    float unused_384[4];                   // written, never read
    float vScrollUpRect[4];                // guess
    float vScrollTrackRect[4];             // guess
    float vScrollDownRect[4];              // guess
    float unused_3C4[4];                   // written, never read
    std::uint8_t pad3D4[0xC];
    std::uint32_t userData;     // guess
    std::uint32_t controls;     // guess
    std::uint32_t initWork;     // guess
    std::uint32_t initFunc;     // guess
    std::uint32_t drawFunc;     // guess
    std::uint32_t subDrawFunc;  // guess
    std::uint32_t deleteFunc;
    std::uint8_t pad3FC[0x4];
};
static_assert(offsetof(WindowClass, pad00) == 0x00);
static_assert(offsetof(WindowClass, group) == 0x70);
static_assert(offsetof(WindowClass, name) == 0x74);
static_assert(offsetof(WindowClass, handle) == 0x94);
static_assert(offsetof(WindowClass, caption) == 0x98);
static_assert(offsetof(WindowClass, scrollX) == 0x198);
static_assert(offsetof(WindowClass, scrollY) == 0x19C);
static_assert(offsetof(WindowClass, contentWidth) == 0x1A0);
static_assert(offsetof(WindowClass, contentHeight) == 0x1A4);
static_assert(offsetof(WindowClass, rect) == 0x1A8);
static_assert(offsetof(WindowClass, flags) == 0x1B8);
static_assert(offsetof(WindowClass, flagWords) == 0x1B8);
static_assert(offsetof(WindowClass, collapsed) == 0x1C0);
static_assert(offsetof(WindowClass, hitMask) == 0x1C4);
static_assert(offsetof(WindowClass, raiseRequest) == 0x1C8);
static_assert(offsetof(WindowClass, closeRequest) == 0x1CC);
static_assert(offsetof(WindowClass, unused_1D0) == 0x1D0);
static_assert(offsetof(WindowClass, unused_1D4) == 0x1D4);
static_assert(offsetof(WindowClass, cursorLocalX) == 0x1D8);
static_assert(offsetof(WindowClass, cursorLocalY) == 0x1DC);
static_assert(offsetof(WindowClass, wheelDelta) == 0x1E0);
static_assert(offsetof(WindowClass, pad1E4) == 0x1E4);
static_assert(offsetof(WindowClass, fontColor) == 0x1F0);
static_assert(offsetof(WindowClass, bgColorRG) == 0x210);
static_assert(offsetof(WindowClass, bgColorBA) == 0x218);
static_assert(offsetof(WindowClass, bgColorBA32) == 0x218);
static_assert(offsetof(WindowClass, outlineRgba) == 0x220);
static_assert(offsetof(WindowClass, hasTitleBar) == 0x230);
static_assert(offsetof(WindowClass, hasCloseButton) == 0x234);
static_assert(offsetof(WindowClass, hasMinimizeButton) == 0x238);
static_assert(offsetof(WindowClass, unused_titleButtonFlag) == 0x23C);
static_assert(offsetof(WindowClass, unused_240) == 0x240);
static_assert(offsetof(WindowClass, unused_244) == 0x244);
static_assert(offsetof(WindowClass, unused_248) == 0x248);
static_assert(offsetof(WindowClass, unused_24C) == 0x24C);
static_assert(offsetof(WindowClass, outlineMode) == 0x250);
static_assert(offsetof(WindowClass, frameRect) == 0x254);
static_assert(offsetof(WindowClass, clientRect) == 0x264);
static_assert(offsetof(WindowClass, titleLeftRect) == 0x274);
static_assert(offsetof(WindowClass, titleRect) == 0x284);
static_assert(offsetof(WindowClass, titleRightRect) == 0x294);
static_assert(offsetof(WindowClass, closeButtonRect) == 0x2A4);
static_assert(offsetof(WindowClass, minimizeButtonRect) == 0x2B4);
static_assert(offsetof(WindowClass, unused_titleButtonRect) == 0x2C4);
static_assert(offsetof(WindowClass, resizeTopLeftRect) == 0x2D4);
static_assert(offsetof(WindowClass, resizeTopRect) == 0x2E4);
static_assert(offsetof(WindowClass, resizeTopRightRect) == 0x2F4);
static_assert(offsetof(WindowClass, resizeLeftRect) == 0x304);
static_assert(offsetof(WindowClass, resizeRightRect) == 0x314);
static_assert(offsetof(WindowClass, resizeBottomLeftRect) == 0x324);
static_assert(offsetof(WindowClass, resizeBottomRect) == 0x334);
static_assert(offsetof(WindowClass, resizeBottomRightRect) == 0x344);
static_assert(offsetof(WindowClass, hScrollLeftRect) == 0x354);
static_assert(offsetof(WindowClass, hScrollTrackRect) == 0x364);
static_assert(offsetof(WindowClass, hScrollRightRect) == 0x374);
static_assert(offsetof(WindowClass, unused_384) == 0x384);
static_assert(offsetof(WindowClass, vScrollUpRect) == 0x394);
static_assert(offsetof(WindowClass, vScrollTrackRect) == 0x3A4);
static_assert(offsetof(WindowClass, vScrollDownRect) == 0x3B4);
static_assert(offsetof(WindowClass, unused_3C4) == 0x3C4);
static_assert(offsetof(WindowClass, pad3D4) == 0x3D4);
static_assert(offsetof(WindowClass, userData) == 0x3E0);
static_assert(offsetof(WindowClass, controls) == 0x3E4);
static_assert(offsetof(WindowClass, initWork) == 0x3E8);
static_assert(offsetof(WindowClass, initFunc) == 0x3EC);
static_assert(offsetof(WindowClass, drawFunc) == 0x3F0);
static_assert(offsetof(WindowClass, subDrawFunc) == 0x3F4);
static_assert(offsetof(WindowClass, deleteFunc) == 0x3F8);
static_assert(offsetof(WindowClass, pad3FC) == 0x3FC);
static_assert(sizeof(WindowClass) == 0x400);

// WindowClass::flags bit 3: the focused window; bit 4: the cursor is inside the client rect (both rewritten each
// windowUpdate pass).
inline constexpr std::uint64_t kWindowFlagFocused = 1ull << 3;
inline constexpr std::uint64_t kWindowFlagCursorInside = 1ull << 4;

// Kind 0xC: CreateWindowObj makes 0x420 bytes; GetWindowClass returns +0x20 (0x402DD844).
struct WindowObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    WindowClass window20;
};
static_assert(offsetof(WindowObj, header) == 0x0);
static_assert(offsetof(WindowObj, pad1C) == 0x1C);
static_assert(offsetof(WindowObj, window20) == 0x20);
static_assert(sizeof(WindowObj) == 0x420);

// The 32-byte handle windowCreate allocates (what windowGetCurrentWindowHandle returns): the node of the window
// list and the window's DC object; linked through next / prev.
struct WindowHandle {
    std::int32_t obj;                                // guess
    ::kernel::ps2mem::Ptr32<WindowClass> window;     // guess
    ::kernel::ps2mem::Ptr32<::kernel::IosDCObj> dc;  // guess
    float createTime;                                // guess
    float fadeIn;                                    // windowDrawFrame's fade-in clock  // guess
    std::int32_t parent;                             // guess
    ::kernel::ps2mem::Ptr32<WindowHandle> next;      // guess
    ::kernel::ps2mem::Ptr32<WindowHandle> prev;      // guess
};
static_assert(offsetof(WindowHandle, obj) == 0x00);
static_assert(offsetof(WindowHandle, window) == 0x04);
static_assert(offsetof(WindowHandle, dc) == 0x08);
static_assert(offsetof(WindowHandle, createTime) == 0x0C);
static_assert(offsetof(WindowHandle, fadeIn) == 0x10);
static_assert(offsetof(WindowHandle, parent) == 0x14);
static_assert(offsetof(WindowHandle, next) == 0x18);
static_assert(offsetof(WindowHandle, prev) == 0x1C);
static_assert(sizeof(WindowHandle) == 0x20);

// The definition windowCreate takes (recentred in place) and windowApplyCreateParams and CreateWindowObj read.
// No sizeof assert: nothing allocates it here; +0x6C is the last member read.
struct WindowCreateParam {  // guess
    std::int32_t name;      // guess
    std::int32_t caption;   // guess
    float rect[4];          // guess
    std::uint8_t pad18[0x8];
    union {
        struct {
            std::uint64_t bgColorRG;  // guess
            std::uint64_t bgColorBA;  // guess
        };
        std::int32_t bgColor[4];  // guess
    };
    std::int32_t hasTitleBar;        // guess
    std::int32_t hasCloseButton;     // guess
    std::int32_t hasMinimizeButton;  // guess
    std::int32_t unused_3C;          // only zeroed, copied to WindowClass::unused_240
    std::int32_t unused_40;          // only zeroed, copied to WindowClass::unused_244
    std::int32_t resizable;          // guess
    std::int32_t snapCursor;         // guess
    std::int32_t visible;            // windowCreate: WindowClass flags bit 5 (drawn, hit-tested)  // guess
    std::int32_t addToWindowList;    // guess
    std::int32_t extraSize;          // guess
    std::int32_t itemCount;          // guess
    std::int32_t userData;           // guess
    std::int32_t initFunc;           // guess
    std::int32_t drawFunc;           // guess
    std::int32_t subDrawFunc;        // guess
    std::int32_t deleteFunc;         // guess
};
static_assert(offsetof(WindowCreateParam, name) == 0x00);
static_assert(offsetof(WindowCreateParam, caption) == 0x04);
static_assert(offsetof(WindowCreateParam, rect) == 0x08);
static_assert(offsetof(WindowCreateParam, pad18) == 0x18);
static_assert(offsetof(WindowCreateParam, bgColorRG) == 0x20);
static_assert(offsetof(WindowCreateParam, bgColorBA) == 0x28);
static_assert(offsetof(WindowCreateParam, bgColor) == 0x20);
static_assert(offsetof(WindowCreateParam, hasTitleBar) == 0x30);
static_assert(offsetof(WindowCreateParam, hasCloseButton) == 0x34);
static_assert(offsetof(WindowCreateParam, hasMinimizeButton) == 0x38);
static_assert(offsetof(WindowCreateParam, unused_3C) == 0x3C);
static_assert(offsetof(WindowCreateParam, unused_40) == 0x40);
static_assert(offsetof(WindowCreateParam, resizable) == 0x44);
static_assert(offsetof(WindowCreateParam, snapCursor) == 0x48);
static_assert(offsetof(WindowCreateParam, visible) == 0x4C);
static_assert(offsetof(WindowCreateParam, addToWindowList) == 0x50);
static_assert(offsetof(WindowCreateParam, extraSize) == 0x54);
static_assert(offsetof(WindowCreateParam, itemCount) == 0x58);
static_assert(offsetof(WindowCreateParam, userData) == 0x5C);
static_assert(offsetof(WindowCreateParam, initFunc) == 0x60);
static_assert(offsetof(WindowCreateParam, drawFunc) == 0x64);
static_assert(offsetof(WindowCreateParam, subDrawFunc) == 0x68);
static_assert(offsetof(WindowCreateParam, deleteFunc) == 0x6C);

// One control of a window's list (WindowClass::controls, linked through next): windowAddControl allocates 208
// bytes, windowDeleteControl unlinks it.
struct WindowControl {
    ::kernel::ps2mem::Ptr32<WindowClass> window;  // guess
    char name[0x20];                              // guess
    std::int32_t index;                           // guess
    std::int32_t type;                            // guess
    float x;                                      // guess
    float y;                                      // guess
    float width;                                  // guess
    float height;                                 // guess
    std::uint8_t pad3C[0x4];
    union {
        std::uint64_t backColorRG;  // guess
        struct {
            std::uint32_t backColorR;  // guess
            std::uint32_t backColorG;  // guess
        };
    };
    union {
        std::uint64_t backColorBA;  // guess
        struct {
            std::uint32_t backColorB;  // guess
            std::uint32_t backColorA;  // guess
        };
    };
    std::uint64_t normalBackColorRG;  // guess
    std::uint64_t normalBackColorBA;  // guess
    std::uint64_t hoverBackColorRG;   // guess
    std::uint64_t hoverBackColorBA;   // guess
    union {
        std::uint64_t foreColorRG;  // guess
        struct {
            std::uint32_t foreColorR;  // guess
            std::uint32_t foreColorG;  // guess
        };
    };
    union {
        std::uint64_t foreColorBA;  // guess
        struct {
            std::uint32_t foreColorB;  // guess
            std::uint32_t foreColorA;  // guess
        };
    };
    std::uint64_t normalForeColorRG;        // guess
    std::uint64_t normalForeColorBA;        // guess
    std::uint64_t hoverForeColorRG;         // guess
    std::uint64_t hoverForeColorBA;         // guess
    std::uint32_t unused_fontColor5;        // copied to WindowClass::fontColor[5], which nothing reads
    std::uint32_t unused_normalFontColor5;  // copied only into unused_fontColor5
    std::uint32_t unused_hoverFontColor5;   // copied only into unused_fontColor5
    std::uint8_t padAC[0x8];
    std::uint32_t hitFlags;        // guess; heap garbage until windowUpdateThread first writes it
    std::uint32_t content;         // type 0: the text, type 3: the texture  // guess
    std::uint32_t itemRecord;      // guess
    std::uint32_t callback;        // guess
    std::uint32_t actionCallback;  // guess
    std::uint32_t next;            // guess
    std::uint8_t padCC[0x4];
};
static_assert(offsetof(WindowControl, window) == 0x00);
static_assert(offsetof(WindowControl, name) == 0x04);
static_assert(offsetof(WindowControl, index) == 0x24);
static_assert(offsetof(WindowControl, type) == 0x28);
static_assert(offsetof(WindowControl, x) == 0x2C);
static_assert(offsetof(WindowControl, y) == 0x30);
static_assert(offsetof(WindowControl, width) == 0x34);
static_assert(offsetof(WindowControl, height) == 0x38);
static_assert(offsetof(WindowControl, pad3C) == 0x3C);
static_assert(offsetof(WindowControl, backColorR) == 0x40);
static_assert(offsetof(WindowControl, backColorG) == 0x44);
static_assert(offsetof(WindowControl, backColorB) == 0x48);
static_assert(offsetof(WindowControl, backColorA) == 0x4C);
static_assert(offsetof(WindowControl, backColorRG) == 0x40);
static_assert(offsetof(WindowControl, backColorBA) == 0x48);
static_assert(offsetof(WindowControl, normalBackColorRG) == 0x50);
static_assert(offsetof(WindowControl, normalBackColorBA) == 0x58);
static_assert(offsetof(WindowControl, hoverBackColorRG) == 0x60);
static_assert(offsetof(WindowControl, hoverBackColorBA) == 0x68);
static_assert(offsetof(WindowControl, foreColorRG) == 0x70);
static_assert(offsetof(WindowControl, foreColorR) == 0x70);
static_assert(offsetof(WindowControl, foreColorG) == 0x74);
static_assert(offsetof(WindowControl, foreColorBA) == 0x78);
static_assert(offsetof(WindowControl, foreColorB) == 0x78);
static_assert(offsetof(WindowControl, foreColorA) == 0x7C);
static_assert(offsetof(WindowControl, normalForeColorRG) == 0x80);
static_assert(offsetof(WindowControl, normalForeColorBA) == 0x88);
static_assert(offsetof(WindowControl, hoverForeColorRG) == 0x90);
static_assert(offsetof(WindowControl, hoverForeColorBA) == 0x98);
static_assert(offsetof(WindowControl, unused_fontColor5) == 0xA0);
static_assert(offsetof(WindowControl, unused_normalFontColor5) == 0xA4);
static_assert(offsetof(WindowControl, unused_hoverFontColor5) == 0xA8);
static_assert(offsetof(WindowControl, hitFlags) == 0xB4);
static_assert(offsetof(WindowControl, content) == 0xB8);
static_assert(offsetof(WindowControl, itemRecord) == 0xBC);
static_assert(offsetof(WindowControl, callback) == 0xC0);
static_assert(offsetof(WindowControl, actionCallback) == 0xC4);
static_assert(offsetof(WindowControl, next) == 0xC8);
static_assert(offsetof(WindowControl, padCC) == 0xCC);
static_assert(sizeof(WindowControl) == 0xD0);

// windowAddControl's second argument. +0x0C is an unaligned 16-byte source. No sizeof assert: +0x54 is the last member read.
struct WindowAddControlRec {
    std::int32_t name;        // guess
    std::int32_t index;       // guess
    std::int32_t type;        // guess
    std::uint8_t rect[0x10];  // guess
    std::uint8_t pad1C[0x4];
    std::uint64_t backColorRG;  // guess
    std::uint64_t backColorBA;  // guess
    std::uint64_t foreColorRG;  // guess
    std::uint64_t foreColorBA;  // guess
    std::uint8_t pad40[0x4];
    std::int32_t content;     // guess
    std::int32_t itemRecord;  // guess
    std::uint8_t pad4C[0x4];
    std::int32_t callback;        // guess
    std::int32_t actionCallback;  // guess
};
static_assert(offsetof(WindowAddControlRec, name) == 0x00);
static_assert(offsetof(WindowAddControlRec, index) == 0x04);
static_assert(offsetof(WindowAddControlRec, type) == 0x08);
static_assert(offsetof(WindowAddControlRec, rect) == 0x0C);
static_assert(offsetof(WindowAddControlRec, backColorRG) == 0x20);
static_assert(offsetof(WindowAddControlRec, backColorBA) == 0x28);
static_assert(offsetof(WindowAddControlRec, foreColorRG) == 0x30);
static_assert(offsetof(WindowAddControlRec, foreColorBA) == 0x38);
static_assert(offsetof(WindowAddControlRec, content) == 0x44);
static_assert(offsetof(WindowAddControlRec, itemRecord) == 0x48);
static_assert(offsetof(WindowAddControlRec, callback) == 0x50);
static_assert(offsetof(WindowAddControlRec, actionCallback) == 0x54);

struct USBMouseState {
    float cursor_x;                 // +0x00 (0x67f8): cursor X, accumulated from the deltas
    float cursor_y;                 // +0x04 (0x67fc): cursor Y, accumulated from the deltas
    float delta_x;                  // +0x08 (0x6800): raw X delta from USB
    float delta_y;                  // +0x0c (0x6804): raw Y delta from USB
    float delta_wheel;              // +0x10: wheel delta from USB  // guess
    std::int32_t held[3];           // +0x14: left, right, middle down this poll  // guess
    std::int32_t pressed[3];        // +0x20: press edges  // guess
    std::int32_t doubleClicked[3];  // +0x2C: a press within 0.25 s of the last click  // guess
    std::int32_t released[3];       // +0x38: release edges  // guess
    float lastLeftClickTime;        // +0x44  // guess
    float lastRightClickTime;       // +0x48  // guess
    float lastMiddleClickTime;      // +0x4C  // guess
    std::int32_t prevButtons;       // +0x50  // guess
};

// The 84-byte copy in mouseGetStatus reads this object as raw bytes, so its size is load-bearing
// and a silently-repadded layout would resume reading past the end.  Every member is 4-byte
// aligned and 4 bytes wide, so there are no holes and this must hold exactly.
static_assert(sizeof(USBMouseState) == 0x54,
              "USBMouseState must be 0x54 bytes -- mouseGetStatus (0x402C3FC8) copies 0x54 "
              "out of it, and 0x6854 + 0x54 is exactly callback-list head 1 at 0x68A8");
static_assert(offsetof(USBMouseState, delta_x) == 0x08);
static_assert(offsetof(USBMouseState, delta_wheel) == 0x10);
static_assert(offsetof(USBMouseState, held) == 0x14);
static_assert(offsetof(USBMouseState, pressed) == 0x20);
static_assert(offsetof(USBMouseState, doubleClicked) == 0x2C);
static_assert(offsetof(USBMouseState, released) == 0x38);
static_assert(offsetof(USBMouseState, lastLeftClickTime) == 0x44);
static_assert(offsetof(USBMouseState, prevButtons) == 0x50);

}  // namespace manager
