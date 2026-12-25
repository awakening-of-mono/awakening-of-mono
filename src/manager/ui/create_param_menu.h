#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../input/pad_manager_data.h"
#include <cstdlib>  // std::atol / std::atof (numDialogCommitOnDestroy's reloc-named C runtime callees)
#include <cstring>
#include "../window/window.h"              // windowCreate / windowSetCursorPosOnWindow
#include "../window/window_add_control.h"  // windowAddControl
#include "../window/window_class_struct.h"
#include "param_menu_struct.h"

// Menu color rows (MANAGER sect6 .data 0x40313130..0x4031319F, SEEDED — storage with the
// measured seed in src/link/link_globals.cpp; see create_menu.h).
extern "C" const uint32_t aom_menuColorTable[28];
extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1,
                                         int32_t a2);  // link_bridges.h

namespace manager {

inline void createNumDialog(NumDialog* dw, int32_t cb);  // defined below (binary address order kept)
// Fwd decl: defined in particle/particle_system.h (same TU via the umbrella includes;
// same non-inline-decl-before-inline-def pattern as sheet_menu_create.h).
int32_t windowSpriteNoTex(int32_t window, const float* rect, const uint32_t* blink, float z);

// Exact port of paramMenuWindowProc (RETAIL MANAGER 0x402D3918)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C5C80 -- the draw-screen size
// UPGRADED: mods -- paramMenuWindowProc is hookable
inline void paramMenuWindowProc(int32_t a0 /*node — never read*/, int32_t win) {
    AOM_MOD_HOOK(paramMenuWindowProc, a0, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    ParamMenuScrollBlock* sc = ::kernel::ps2mem::ps2ptr<ParamMenuScrollBlock>(w->initWork);  // 40115cb4 (sp+16)
    ParamMenu* mw = ::kernel::ps2mem::ps2ptr<ParamMenu>(w->userData);                        // 40115cbc (s1)
    ParamMenuItem* items =
        ::kernel::ps2mem::ps2ptr<ParamMenuItem>(static_cast<uint32_t>(mw->items));  // 40115cc4 (s3, jal delay)
    const float* ms =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(windowGetMouseStatus()));  // jal 40115cc0 (s7)
    const uint64_t flags = w->flags;                                                                // 40115cd4
    const int32_t ev0 = w->hitMask;                                                                 // 40115cd8
    const int32_t s8ev = ev0 & kWindowHitPadDecide;                                                 // 40115ce8
    const int32_t s6ev = ev0 & kWindowHitMouseDecide;  // 40115cf0 (delay slot)
    if (((flags >> 2) & 1) == 0)
        return;    // 40115cec (bit 2)
    float pos[4];  // sp+0
    uint8_t* h =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(w->handle)));  // reloaded per jal
    if (((flags >> 9) & 1) != 0) {                                                    // 40115cf4..d00 (bit 9)
        w->flags = flags & ~static_cast<uint64_t>(0x200);                             // 40115d10/18
        pos[0] = w->scrollX + w->rect[2] * 0.5f;                                      // 40115d24..34
        pos[1] = w->scrollY + static_cast<float>((sc->cursor - sc->scrollTop) << 4);  // 40115d38..58
        windowSetCursorPosOnWindow(h, pos);                                           // jal 40115d5c
        return;                                                                       // 40115d64
    }
    // Getter refresh (40115d70..40115ddc): call for value types 0..3 inclusive.
    for (int32_t i = 0; i < mw->itemCount; ++i) {  // bound reloaded (40115dcc)
        ParamMenuItem* it = &items[i];             // s0 += 56 (40115dd8)
        const int32_t getter = it->getter;         // 40115d88
        if (getter != 0) {                         // 40115d8c (beql)
            const int32_t vt = it->valueType;      // 40115d94
            if (vt >= 0 && vt <= 3) {              // 40115d98..b8 ({0,1}∪{2}∪{3})
                it->valueCell = aomcc_ui_execCodeWord("param item +4", static_cast<uint32_t>(getter), 0, 0,
                                                      0);  // jalr 40115dc0; sw 40115dc8
            }
        }
    }
    if (mw->updateFunc != 0) {  // 40115de0/e4
        aomcc_ui_execCodeWord("param mw->word08", static_cast<uint32_t>(mw->updateFunc), win,
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(mw)), 0);  // jalr 40115dec
    }
    if ((w->hitMask & kWindowHitCancel) != 0) {  // 40115df8..40115e08 (reload)
        windowCloseRequest(win);                 // jal 40115e10
    }
    mw->posX = w->rect[0] + static_cast<float>(::kernel::getDrawScreenWidth() >> 1);   // 40115e18..3c
    mw->posY = w->rect[1] + static_cast<float>(::kernel::getDrawScreenHeight() >> 1);  // 40115e38..58
    // padManagerData, sect6 sym_idx 1754.
    const ::kernel::IosPadData* P = &::manager::padManagerData()->state;
    const uint64_t fl2 = w->flags;                        // 40115e60 (reload)
    if (((fl2 >> 4) & 1) != 0) {                          // 40115e64..70 (bit 4)
        int32_t wheel = 0;                                // 40115e88 (beql delay)
        if (((fl2 >> 3) & 1) != 0) {                      // 40115e78..84 (bit 3)
            wheel = static_cast<int32_t>(w->wheelDelta);  // 40115e8c..94
        }
        windowGetCursorPosOnWindow(h, pos);          // jal 40115ea4 (both paths)
        int32_t row = static_cast<int32_t>(pos[1]);  // 40115eac..b8
        if (row < 0)
            row += 15;                     // 40115ec0..c8 (movn)
        row >>= 4;                         // 40115ecc
        sc->cursor = row + sc->scrollTop;  // 40115ed0/d4
        if (sc->cursor < sc->scrollTop)
            sc->cursor = sc->scrollTop;  // 40115ee4..f0
        if (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
            sc->cursor = sc->scrollTop + sc->visibleRows - 1;  // 40115efc..40115f14
        if (wheel != 0) {                                      // 40115f18
            sc->scrollTop -= wheel;                            // 40115f20..28
            if (sc->scrollTop < 0)
                sc->scrollTop = 0;  // 40115f34/3c
            if (mw->itemCount - sc->visibleRows < sc->scrollTop)
                sc->scrollTop = mw->itemCount - sc->visibleRows;  // 40115f48..5c
        }
        if ((P->held & ::kernel::kIosPadR1) == 0) {        // 40115f68..70
            if ((P->repeat & ::kernel::kIosPadUp) != 0) {  // 40115f78..7c (UP)
                if (16.0f < pos[1]) {                      // 40115f84..90
                    pos[1] -= 16.0f;                       // 40115f98/40116094
                    windowSetCursorPosOnWindow(h, pos);    // jal 40116098
                } else {
                    sc->cursor -= 1;  // 40115fa8..b4 (delay always)
                    if (sc->cursor < 0)
                        sc->cursor = mw->itemCount - 1;  // 40115fb0/b8..c4
                    while (sc->cursor < sc->scrollTop)   // 40115fc8..40116040
                        sc->scrollTop -= 1;
                    while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                        sc->scrollTop += 1;
                    pos[1] = static_cast<float>(((sc->cursor - sc->scrollTop) << 4) + 8);  // 40116044 -> 40116388
                    windowSetCursorPosOnWindow(h, pos);
                }
            } else if ((P->repeat & ::kernel::kIosPadDown) != 0) {               // 40116050..54 (DOWN)
                if (pos[1] < static_cast<float>((sc->visibleRows << 4) - 16)) {  // 4011605c..78
                    pos[1] += 16.0f;                                             // 40116080..94
                    windowSetCursorPosOnWindow(h, pos);                          // jal 40116098
                } else {
                    sc->cursor += 1;  // 401160a8/ac
                    if (!(sc->cursor < mw->itemCount))
                        sc->cursor = 0;                 // 401160b0..c4
                    while (sc->cursor < sc->scrollTop)  // 401160cc..40116140
                        sc->scrollTop -= 1;
                    while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                        sc->scrollTop += 1;
                    pos[1] = static_cast<float>(((sc->cursor - sc->scrollTop) << 4) + 8);  // 40116144 -> 40116388
                    windowSetCursorPosOnWindow(h, pos);
                }
            }
        } else if ((P->repeat & ::kernel::kIosPadUp) != 0) {      // 40116150..54 (page up)
            if (sc->cursor == 0) {                                // 40116160/64
                sc->cursor = mw->itemCount - 1;                   // 4011616c..74
                sc->scrollTop = mw->itemCount - sc->visibleRows;  // 40116178..8c
            } else {
                sc->cursor -= sc->visibleRows;     // 40116190/94
                sc->scrollTop -= sc->visibleRows;  // 40116198..a8
                if (sc->cursor < 0)
                    sc->cursor = 0;  // 401161b0..bc
                if (sc->scrollTop < 0)
                    sc->scrollTop = 0;  // 401161c4..d0
            }
            while (sc->cursor < sc->scrollTop)  // 401161d4..40116258
                sc->scrollTop -= 1;
            while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                sc->scrollTop += 1;
            pos[1] = static_cast<float>(((sc->cursor - sc->scrollTop) << 4) + 8);  // 4011625c -> 40116388
            windowSetCursorPosOnWindow(h, pos);
        } else if ((P->repeat & ::kernel::kIosPadDown) != 0) {  // 40116268 (page down)
            if (sc->cursor == mw->itemCount - 1) {              // 40116270..7c
                sc->cursor = 0;                                 // 40116284
                sc->scrollTop = 0;                              // 40116290 (delay slot)
            } else {
                sc->cursor += sc->visibleRows;     // 40116298/9c
                sc->scrollTop += sc->visibleRows;  // 401162a4..b0
                if (!(sc->cursor < mw->itemCount))
                    sc->cursor = mw->itemCount - 1;  // 401162b8..d0
                if (!(sc->scrollTop < mw->itemCount - sc->visibleRows))
                    sc->scrollTop = mw->itemCount - sc->visibleRows;  // 401162e0..f4
            }
            while (sc->cursor < sc->scrollTop)  // 40116300..40116380
                sc->scrollTop -= 1;
            while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                sc->scrollTop += 1;
            pos[1] = static_cast<float>(((sc->cursor - sc->scrollTop) << 4) + 8);  // 40116384 -> 40116388
            windowSetCursorPosOnWindow(h, pos);
        }
    } else {                                           // bit 4 clear (401163c0..)
        if ((P->repeat & ::kernel::kIosPadUp) != 0) {  // 401163c4..cc (UP)
            sc->cursor -= 1;                           // 401163d4..e4 (delay always)
            if (sc->cursor < 0)
                sc->cursor = mw->itemCount - 1;  // 401163e0/e8..f4
            while (sc->cursor < sc->scrollTop)   // 401163f8..40116490 (no snap)
                sc->scrollTop -= 1;
            while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                sc->scrollTop += 1;
        } else if ((P->repeat & ::kernel::kIosPadDown) != 0) {  // 40116498..a4 (DOWN)
            sc->cursor += 1;                                    // 401164ac..b4
            if (!(sc->cursor < mw->itemCount))
                sc->cursor = 0;                 // 401164b8..cc
            while (sc->cursor < sc->scrollTop)  // 401164d4..40116540 (no snap)
                sc->scrollTop -= 1;
            while (sc->scrollTop + sc->visibleRows - 1 < sc->cursor)
                sc->scrollTop += 1;
        }
    }
    // === Value edit (0x40116544/48) ===
    ParamMenuItem* it = &items[sc->cursor];  // 40116548..58
    int32_t* cell =
        reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(it->valueCell)));  // 4011655c (+0x10)
    if (cell == nullptr)
        return;                // 40116560
    if (it->focusFunc != 0) {  // 40116568/6c (+0xC)
        aomcc_ui_execCodeWord("param item +0xC", static_cast<uint32_t>(it->focusFunc), win, 0, 0);  // jalr 40116574
    }
    it = &items[sc->cursor];  // 40116580..90 (reload)
    if (it->readOnly != 0)
        return;                                       // 40116594/98 (+0x24)
    if (static_cast<uint32_t>(it->valueType) < 2u) {  // 401165a0..a8 (vt 0/1: INT)
        const float fmin = it->minValue;              // 401165b4 (+0x18)
        int32_t v = *cell;                            // 401165b8
        int32_t step = 1;                             // 401165cc (delay always)
        if (static_cast<float>(v) < fmin) {           // 401165bc..c8
            v = static_cast<int32_t>(fmin);           // 401165d0..dc (cvt.w.s)
            *cell = v;
        }
        it = &items[sc->cursor];                         // 401165e4..fc
        if (it->maxValue < static_cast<float>(v)) {      // 40116600..08 (+0x1C)
            *cell = static_cast<int32_t>(it->maxValue);  // 40116610/14
        }
        if ((P->held & ::kernel::kIosPadR1) != 0)
            step = 10;  // 40116618..2c (movn, always)
        if ((P->held & ::kernel::kIosPadR2) != 0)
            step *= 100;                                     // 40116620/28..40 (25*s<<2)
        if ((P->repeat & ::kernel::kIosPadLeft) != 0) {      // 40116644..4c (dec)
            *cell -= step;                                   // 40116654..5c
            const float fnew = static_cast<float>(*cell);    // 40116660/64
            it = &items[sc->cursor];                         // 40116668..7c
            if (fnew < it->minValue) {                       // 40116680..88
                *cell = static_cast<int32_t>(it->maxValue);  // 40116690..98 (wrap to max)
            }
            it = &items[sc->cursor];  // 4011669c..b0
            if (it->setter != 0) {    // 401166b4/b8 (+8 setter)
                aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);  // jalr 401166c0
            }
        } else if ((P->repeat & ::kernel::kIosPadRight) != 0 ||
                   (s6ev != 0 && items[sc->cursor].labelTable != 0)) {  // 401166d0..f8 (inc / toggle)
            *cell += step;                                              // 40116700..08
            const float fnew = static_cast<float>(*cell);               // 4011670c/10
            it = &items[sc->cursor];                                    // 40116714..28
            if (it->maxValue < fnew) {                                  // 4011672c..34
                *cell = static_cast<int32_t>(it->minValue);             // 4011673c/40116694 (wrap to min)
            }
            it = &items[sc->cursor];  // 401166a4..b0
            if (it->setter != 0) {
                aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);
            }
        } else if (s8ev != 0) {                       // 40116748
            if (items[sc->cursor].labelTable != 0) {  // 40116750..68 (+0x2C)
                it = &items[sc->cursor];
                if (it->setter != 0) {  // 40116770/74
                    aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)),
                                          0);  // jalr 4011677c
                }
            } else {
                // Int numdialog (0x40116798..40116878): dw type 0.
                NumDialog* dw = static_cast<NumDialog*>(
                    ::kernel::iosMallocAlign(::kernel::rootPtn, 48, 16));                 // jal 401167a0 (&rootPtn)
                it = &items[sc->cursor];                                                  // 401167b0..c0
                dw->valueCell = static_cast<int32_t>(reinterpret_cast<uintptr_t>(cell));  // 401167c8
                dw->caption = it->name;                                                   // 401167cc (name)
                dw->minPtr =
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].minValue));  // 401167ec (&min)
                dw->maxPtr =
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].maxValue));  // 40116810 (&max)
                dw->valueType = 0;                                                            // 40116838 (type 0 = int)
                dw->posX = ms[0] + static_cast<float>(::kernel::getDrawScreenWidth() >> 1);   // 4011680c..4c
                dw->posY = ms[1] + static_cast<float>(::kernel::getDrawScreenHeight() >> 1);  // 40116828..4c
                dw->items = static_cast<int32_t>(reinterpret_cast<uintptr_t>(items));         // 40116854
                dw->parentWindow = win;                                                       // 40116858
                dw->unused_28 = 0;                                                            // 40116864
                dw->itemIndex = sc->cursor;                                                   // 40116868
                dw->window = 0;                                                               // 4011686c
                createNumDialog(dw, static_cast<int32_t>(w->handle));  // jal 40116874 (0x402C79A8)
            }
        } else if (s6ev != 0) {  // 40116790
            // Same int-numdialog block (binary falls into 0x40116798).
            NumDialog* dw = static_cast<NumDialog*>(::kernel::iosMallocAlign(::kernel::rootPtn, 48, 16));
            it = &items[sc->cursor];
            dw->valueCell = static_cast<int32_t>(reinterpret_cast<uintptr_t>(cell));
            dw->caption = it->name;
            dw->minPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].minValue));
            dw->maxPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].maxValue));
            dw->valueType = 0;
            dw->posX = ms[0] + static_cast<float>(::kernel::getDrawScreenWidth() >> 1);
            dw->posY = ms[1] + static_cast<float>(::kernel::getDrawScreenHeight() >> 1);
            dw->items = static_cast<int32_t>(reinterpret_cast<uintptr_t>(items));
            dw->parentWindow = win;
            dw->unused_28 = 0;
            dw->itemIndex = sc->cursor;
            dw->window = 0;
            createNumDialog(dw, static_cast<int32_t>(w->handle));
        }
        // All int paths fall through to the vt==2 re-check below (binary 0x40116880).
    }
    // === Float edit (0x40116884): item re-derived, requires vt == 2 ===
    it = &items[sc->cursor];  // 40116880..94
    if (it->valueType != ::manager::kParamValueFloat)
        return;  // 40116898/9c
    float* fcell =
        reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(it->valueCell)));  // 401168a4 (s1 reload)
    const float fmin0 = it->minValue;                                                            // 401168a8
    float fval = *fcell;                                                                         // 401168ac
    float fstep = it->step;  // 401168b8 (+0x20, delay always)
    if (fval < fmin0) {      // 401168b0/b4
        *fcell = fmin0;      // 401168bc
        fval = fmin0;        // 401168c0 (mov.s)
    }
    it = &items[sc->cursor];    // 401168c8..d8
    if (it->maxValue < fval) {  // 401168dc..e4
        *fcell = it->maxValue;  // 401168e8 (bc1tl store)
    }
    if ((P->held & ::kernel::kIosPadR1) != 0)
        fstep *= 10.0f;  // 401168f0..40116908 (0x41200000)
    if ((P->held & ::kernel::kIosPadR2) != 0)
        fstep *= 100.0f;                             // 401168fc/4011690c..1c (0x42c80000)
    if ((P->repeat & ::kernel::kIosPadLeft) != 0) {  // 40116920/24 (dec)
        const float fnew = *fcell - fstep;           // 4011692c/30
        *fcell = fnew;                               // 40116934
        it = &items[sc->cursor];                     // 40116938..4c
        if (fnew < it->minValue) {                   // 40116950..58
            *fcell = it->maxValue;                   // 40116960..64/401169d0 (wrap max)
        }
        it = &items[sc->cursor];  // 401169d4..e8
        if (it->setter != 0) {    // 401169ec/f0
            aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);  // jalr 401169f8
        }
    } else if ((P->repeat & ::kernel::kIosPadRight) != 0 ||
               (s6ev != 0 && items[sc->cursor].labelTable != 0)) {  // 40116968..90 (inc / toggle)
        const float fnew = *fcell + fstep;                          // 40116998..9c
        *fcell = fnew;                                              // 401169a0
        it = &items[sc->cursor];                                    // 401169a4..b8
        if (it->maxValue < fnew) {                                  // 401169bc..c4
            *fcell = it->minValue;                                  // 401169cc/d0 (wrap min)
        }
        it = &items[sc->cursor];  // 401169d4..e8
        if (it->setter != 0) {
            aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);
        }
    } else if (s8ev != 0) {                       // 40116a08
        if (items[sc->cursor].labelTable != 0) {  // 40116a10..28
            it = &items[sc->cursor];
            if (it->setter != 0) {  // 40116a30/34
                aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(it->setter), win,
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);  // jalr 40116a3c
            }
        } else {
            // Float numdialog (0x40116a58..40116b38): dw type 2.
            NumDialog* dw = static_cast<NumDialog*>(
                ::kernel::iosMallocAlign(::kernel::rootPtn, 48, 16));                     // jal 40116a60 (&rootPtn)
            dw->caption = items[sc->cursor].name;                                         // 40116a68..8c (name)
            dw->posX = ms[0] + static_cast<float>(::kernel::getDrawScreenWidth() >> 1);   // 40116a88..ac
            dw->valueCell = static_cast<int32_t>(reinterpret_cast<uintptr_t>(fcell));     // 40116ab4
            dw->posY = ms[1] + static_cast<float>(::kernel::getDrawScreenHeight() >> 1);  // 40116aa4..cc
            dw->minPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].minValue));  // 40116aec
            dw->valueType = 2;  // 40116af8 (type 2 = float)
            dw->maxPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].maxValue));  // 40116b10
            dw->items = static_cast<int32_t>(reinterpret_cast<uintptr_t>(items));                         // 40116b18
            dw->parentWindow = win;                                                                       // 40116b1c
            dw->unused_28 = 0;                                                                            // 40116b28
            dw->itemIndex = sc->cursor;                                                                   // 40116b2c
            dw->window = 0;                                                                               // 40116b30
            createNumDialog(dw, static_cast<int32_t>(w->handle));  // jal 40116b38 (0x402C79A8)
        }
    } else if (s6ev != 0) {  // 40116a50
        // Same float-numdialog block (binary falls into 0x40116a58).
        NumDialog* dw = static_cast<NumDialog*>(::kernel::iosMallocAlign(::kernel::rootPtn, 48, 16));
        dw->caption = items[sc->cursor].name;
        dw->posX = ms[0] + static_cast<float>(::kernel::getDrawScreenWidth() >> 1);
        dw->valueCell = static_cast<int32_t>(reinterpret_cast<uintptr_t>(fcell));
        dw->posY = ms[1] + static_cast<float>(::kernel::getDrawScreenHeight() >> 1);
        dw->minPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].minValue));
        dw->valueType = 2;
        dw->maxPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&items[sc->cursor].maxValue));
        dw->items = static_cast<int32_t>(reinterpret_cast<uintptr_t>(items));
        dw->parentWindow = win;
        dw->unused_28 = 0;
        dw->itemIndex = sc->cursor;
        dw->window = 0;
        createNumDialog(dw, static_cast<int32_t>(w->handle));
    }
}

// Exact port of paramMenuDrawProc (PREVIEW MANAGER 0x402C6B70)
// Name invented: not in the binary
// UPGRADED: mods -- paramMenuDrawProc is hookable
inline void paramMenuDrawProc(int32_t a0 /*node — never read*/, int32_t win) {
    AOM_MOD_HOOK(paramMenuDrawProc, a0, win);
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(win));
    ::manager::WindowClass* const wObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(w);
    ParamMenu* mw = ::kernel::ps2mem::ps2ptr<ParamMenu>(wObj->userData);                        // 40116bc4 (s8)
    ParamMenuScrollBlock* sc = ::kernel::ps2mem::ps2ptr<ParamMenuScrollBlock>(wObj->initWork);  // 40116bc8 (s3)
    ParamMenuItem* const items =
        ::kernel::ps2mem::ps2ptr<ParamMenuItem>(static_cast<uint32_t>(mw->items));  // 40116bcc/d4 (sp+0xF0)
    const float width = wObj->clientRect[2];                                        // 40116bec (f20)
    const float height = wObj->clientRect[3];                                       // 40116c08 (f22)
    uint32_t blink[4];                                                              // sp+0
    float rect[4];
    rect[0] = 0.0f;                                                   // 40116bd0
    rect[1] = static_cast<float>((sc->cursor - sc->scrollTop) << 4);  // 40116be4..40116c0c
    rect[2] = width;                                                  // 40116bfc
    rect[3] = 16.0f;                                                  // 40116bf4 (0x41800000)
    windowCursorBlink(blink, aom_menuColorTable + 0x40 / 4);          // jal 40116c30; a1 = 0x40313170
    windowSpriteNoTex(win, rect, blink, 16777215.0f);                 // jal 40116c44 (f12 = 0x4b7fffff)
    windowCursorBlink(blink, aom_menuColorTable + 0x50 / 4);          // jal 40116c50; a1 = 0x40313180
    if (sc->scrollTop > 0) {                                          // 40116c58/5c
        rect[0] = width - 6.0f;                                       // 40116c78/90/ca4 (0x40c00000)
        rect[1] = wObj->scrollY + 2.0f;                               // 40116c64..a0 (0x40000000)
        rect[2] = 4.0f;                                               // 40116c98 (0x40800000)
        rect[3] = 4.0f;                                               // 40116c9c
        windowSpriteNoTex(win, rect, blink, 16777215.0f);             // jal 40116cc8
    }
    if (sc->scrollTop + sc->visibleRows < mw->itemCount) {  // 40116cd0..e4
        rect[0] = width - 6.0f;                             // 40116d08/20
        rect[1] = (wObj->scrollY + height) - 6.0f;          // 40116cec..40116d24
        rect[2] = 4.0f;                                     // 40116d18
        rect[3] = 4.0f;                                     // 40116d10
        windowSpriteNoTex(win, rect, blink, 16777215.0f);   // jal 40116d48
    }
    int32_t y = 0;                                            // s4
    for (int32_t i = 0; i < sc->visibleRows; ++i, y += 16) {  // 40116d54 blez / 4011709c..ac
        if (mw->itemCount == 0)
            __debugbreak();                                          // div guard 40116d80/84 (break)
        const int32_t rowIdx = (sc->scrollTop + i) % mw->itemCount;  // 40116d68..b0 (div/mfhi)
        ParamMenuItem* it = &items[rowIdx];                          // 40116db4..c0
        const bool isSel = i == sc->cursor - sc->scrollTop;          // 40116d8c..9c (xor/sltiu)
        // blockA (sp+0x20): 5 words from the item's color-row ptr it[+0x28]; the binary
        // block-copies 3 further stale stack words — left uninitialized here too.
        uint32_t blockA[8];
        const uint32_t* itCol =
            ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(it->colorRow));  // 40116dc4
        blockA[0] = itCol[0];                                                               // 40116dc8..40116df8
        blockA[1] = itCol[1];
        blockA[2] = itCol[2];  // 40116dd8..40116e0c
        blockA[3] = itCol[3];
        blockA[4] = itCol[4];  // 40116dec..40116e10
        // blockB pair (sp+0x70/0x90): {row 0x40313150, mode 1} / {row 0x40313160, mode 0};
        // words 5..7 of each are stale stack in the binary — left uninitialized.
        uint32_t blockB[16];
        blockB[0] = aom_menuColorTable[0x20 / 4 + 0];  // 40116da0..40116e18 (s6 row)
        blockB[1] = aom_menuColorTable[0x20 / 4 + 1];
        blockB[2] = aom_menuColorTable[0x20 / 4 + 2];
        blockB[3] = aom_menuColorTable[0x20 / 4 + 3];
        blockB[4] = 1;                                 // 40116e1c (t5)
        blockB[8] = aom_menuColorTable[0x30 / 4 + 0];  // 40116da8/40116e20..3c (s7 row)
        blockB[9] = aom_menuColorTable[0x30 / 4 + 1];
        blockB[10] = aom_menuColorTable[0x30 / 4 + 2];
        blockB[11] = aom_menuColorTable[0x30 / 4 + 3];
        blockB[12] = 0;       // 40116e3c
        if (isSel) {          // 40116e7c
            blockA[3] = 255;  // 40116e8c (alpha)
            blockA[4] = 0;    // 40116e88 (mode)
        }
        const float yF = static_cast<float>(y);  // 40116e90/94 (f21)
        windowFontColor(reinterpret_cast<uint8_t*>(w),
                        reinterpret_cast<uint8_t*>(blockA));  // jal 40116ea8
        windowPrintf(
            reinterpret_cast<uint8_t*>(w),
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::menuFmtStr)),  // "%s"
            4.0f, yF,
            reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(it->name))));  // jal 40116ec4
        windowFontColor(reinterpret_cast<uint8_t*>(w),
                        reinterpret_cast<uint8_t*>(blockB + (isSel ? 8 : 0)));  // jal 40116ed8 (isSel<<5)
        const uint32_t cell = static_cast<uint32_t>(it->valueCell);             // 40116ee0 (+0x10)
        if (cell == 0)
            continue;                                                               // 40116ee4
        const int32_t xVal = static_cast<int32_t>((wObj->rect[2] - 4.0f) - 70.0f);  // 40116eec..40116f08 (0x428c0000)
        const int32_t vt = it->valueType;                                           // 40116efc (+0x14)
        if (vt == 2) {                                                              // 40116f0c -> 40117008 (FLOAT)
            windowPrintf(reinterpret_cast<uint8_t*>(w),
                         ::kernel::ps2mem::ps2ptr<const char>(
                             static_cast<std::uint32_t>(cell::manager::menuFmtFloat10)),  // "%10.4f"
                         static_cast<float>(xVal), yF,
                         static_cast<double>(*::kernel::ps2mem::ps2ptr<const float>(
                             static_cast<std::uint32_t>(cell))));  // jal fptodp 40117010 + jal 4011702c
        } else if (vt < 3) {                                       // 40116f10/14
            if (vt < 0)
                continue;                           // 40116f1c (bltzl)
            const int32_t lblTab = it->labelTable;  // 40116f28 (+0x2C)
            if (lblTab == 0) {                      // 40116f40 (beql)
                windowPrintf(
                    reinterpret_cast<uint8_t*>(w),
                    ::kernel::ps2mem::ps2ptr<const char>(
                        static_cast<std::uint32_t>(cell::manager::menuFmtInt10)),  // "%10d"
                    static_cast<float>(xVal), yF,
                    *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell)));  // jal 40116ff8
            } else {
                const int32_t minI = static_cast<int32_t>(it->minValue);  // 40116f48..54 (cvt.w.s of +0x18)
                const char* label = reinterpret_cast<const char*>(
                    static_cast<uintptr_t>(*::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(
                        lblTab + it->labelOffset                                 // +0x30 (40116f58/60)
                        + it->labelStride * (*reinterpret_cast<const int32_t*>(  // +0x34 stride (40116f5c/68)
                                                 static_cast<uintptr_t>(cell)) -
                                             minI)))));                     // 40116f4c/64..70
                int32_t n = static_cast<int32_t>(std::strlen(label)) - 10;  // jal strlen 40116f74/7c
                if (n < 0)
                    n = 0;  // 40116f80/fa0
                else if (!(n < 11))
                    n = 10;  // 40116f88/90
                windowPrintf(reinterpret_cast<uint8_t*>(w),
                             ::kernel::ps2mem::ps2ptr<const char>(
                                 static_cast<std::uint32_t>(cell::manager::menuFmtStr10)),  // "%10s"
                             static_cast<float>(xVal - (n * 8 - n)), yF,                    // 40116fa4..c4 (x - 7n)
                             label);                                                        // jal 40116fcc
            }
        } else if (vt == 3) {  // 40116f30 -> 40117040 (STRING)
            const char* s = reinterpret_cast<const char*>(static_cast<uintptr_t>(cell));
            int32_t n = static_cast<int32_t>(std::strlen(s)) - 10;  // jal strlen 40117040/48
            if (n < 0)
                n = 0;  // 4011704c/68
            else if (!(n < 11))
                n = 10;  // 40117054/5c
            windowPrintf(reinterpret_cast<uint8_t*>(w),
                         ::kernel::ps2mem::ps2ptr<const char>(
                             static_cast<std::uint32_t>(cell::manager::menuFmtStr10)),  // "%10s"
                         static_cast<float>(xVal - (n * 8 - n)), yF,                    // 40117064..8c
                         s);  // jal 40117094 (a2 = it->valueCell reload)
        }
        // vt > 3: label only (40116f38 -> next row)
    }
}

// Exact port of createParamMenu (PREVIEW MANAGER 0x402C70F0)
// UPGRADED: mods -- createParamMenu is hookable
inline void createParamMenu(ParamMenu* mw, int32_t cb) {
    AOM_MOD_HOOK(createParamMenu, mw, cb);
    // Window params, 0x70 bytes built at sp+0x70 then block-copied to sp+0 (0x401171D8..
    // 0x40117220); +0x18/+0x1C are never written by the binary.
    ::manager::WindowCreateParam wps;
    wps.name = mw->name;        // 40117160
    wps.caption = mw->caption;  // 40117168
    wps.rect[0] = mw->posX;     // 40117180 (lwc1/swc1 bit copy)
    wps.rect[1] = mw->posY;     // 40117184
    wps.rect[2] = 0.0f;         // 40117188
    wps.rect[3] = 0.0f;         // 4011718c
    wps.bgColor[0] = 0xC0;      // 401171a4
    wps.bgColor[1] = 0xC0;      // 401171a8
    wps.bgColor[2] = 0xC0;      // 40117190
    wps.bgColor[3] = 0x80;      // 40117170
    wps.hasTitleBar = 0;        // 401171ac..401171c4
    wps.hasCloseButton = 0;
    wps.hasMinimizeButton = 0;
    wps.unused_3C = 0;
    wps.unused_40 = 0;
    wps.resizable = 0;
    wps.snapCursor = 0;
    wps.visible = 1;                // 401171c8
    wps.addToWindowList = 1;        // 40117194
    wps.extraSize = 12;             // 40117178
    wps.itemCount = mw->itemCount;  // 401171cc (t3)
    // 32-bit PS2 pointer cell (the binary stores s2 = mw); exact for arena-resident works.
    wps.userData = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mw));  // 401171d0
    wps.initFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            paramMenuScrollBlockAlloc);  // 40117198 — paramMenuScrollBlockAlloc, instance-data alloc cb (twin of 0x402C8AA8)
    wps.drawFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            paramMenuWindowProc);  // 4011719c — paramMenuWindowProc, param-menu window proc (ported above)
    wps.subDrawFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            paramMenuDrawProc);  // 401171a0 — paramMenuDrawProc, param-menu draw proc (ported above)
    wps.deleteFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            paramMenuDestroyCallback);  // 401171d4 — paramMenuDestroyCallback, destroy cb (symtab-absent)
    ::manager::WindowCreateParam wpd;
    std::memcpy(&wpd, &wps, 0x70);  // ld/sd copy loop 401171d8..40117220

    int32_t maxLen = 0;       // s1
    if (mw->itemCount > 0) {  // t4 blez 40117224
        ParamMenuItem* d =
            ::kernel::ps2mem::ps2ptr<ParamMenuItem>(static_cast<uint32_t>(mw->items));  // 40117228 lw a0,36(s2)
        for (int32_t k = 0; k < mw->itemCount;
             ++k, ++d) {                          // stride 0x38 (40117280); bound reloads mw->itemCount (4011728c)
            const int32_t getter = d->getter;     // 40117238 (*(s0+4))
            if (getter != 0) {                    // beql 4011723c
                const int32_t vt = d->valueType;  // 40117244 (*(s0+0x14))
                if (vt >= 0 && vt <= 3) {         // 40117248..40117268 (call for 0,1,2,3)
                    d->valueCell = aomcc_ui_execCodeWord("param item +4", static_cast<uint32_t>(getter), 0, 0,
                                                         0);  // jalr 40117270; sw 40117278
                }
            }
            const int32_t l = static_cast<int32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<uint32_t>(d->name))));  // jal strlen 40117284 (*(s0+0))
            if (maxLen < l)
                maxLen = l;  // movn 4011729c (delay slot, every iter)
        }
    }
    int32_t cw = maxLen + 12;  // 401172a4
    mw->isOpen = 1;            // 401172b4
    if (mw->widthChars > 0)
        cw = mw->widthChars;       // 401172a0/b0/b8 (movn)
    int32_t vr = mw->visibleRows;  // s0 401172a8
    if (!(vr < mw->itemCount))
        vr = mw->itemCount;                        // slt/movz 401172c0/c8
    const float ww = static_cast<float>(cw * 7);   // 401172c4/cc/d4
    const float wh = static_cast<float>(vr << 4);  // 401172d0/dc
    // Patched into the COPY after the block copy:
    wpd.bgColor[3] = mw->bgAlpha;                   // 401172e4/f0
    wpd.rect[2] = ww;                               // 401172f4
    wpd.rect[3] = wh;                               // 401172fc (jal delay slot)
    const int32_t wnd = windowCreate(&wpd, cb, 1);  // jal 0x402CE628 (401172f8); a1 = cb RAW
    mw->window = wnd;                               // 40117300
    ParamMenuScrollBlock* sc = ::kernel::ps2mem::ps2ptr<ParamMenuScrollBlock>(
        ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<uint32_t>(wnd))
            ->window->initWork);  // 40117308/10 lw v0,1000(v1)
    sc->visibleRows = vr;         // 40117318
}

// Exact port of numDialogWindowProc (PREVIEW MANAGER 0x402C7338)
// Name invented: not in the binary
// UPGRADED: mods -- numDialogWindowProc is hookable
inline void numDialogWindowProc(int32_t a0 /*node — never read*/, int32_t win) {
    AOM_MOD_HOOK(numDialogWindowProc, a0, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    float pos[4];  // sp+0
    uint8_t* h =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(w->handle)));  // reloaded per jal
    windowGetCursorPosOnWindow(h, pos);                                                             // jal 40117358
    ParamMenuState* const st = ::paramMenuState();                                                  // s1+0x74B0
    if (st->drawn == 0) {                                                                           // 40117364/68
        st->drawn = 1;                                                                              // 4011737c/84
        pos[0] = static_cast<float>(st->cursorCol * 43 + 22);                                       // 40117370..b4
        pos[1] = static_cast<float>(st->cursorRow * 18 + 29);  // 40117378..bc (9*r<<1+29)
        windowSetCursorPosOnWindow(h, pos);                    // jal 401173b8
    } else if ((w->hitMask & kWindowHitCancel) != 0) {         // 4011736c/401173c8..d4
        windowCloseRequest(win);                               // jal 401173dc
        *::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(static_cast<int32_t>(w->initWork))) =
            0;  // 401173e4/ec (sb — text buffer)
    } else {
        const ::kernel::IosPadData* P = &::manager::padManagerData()->state;
        if ((P->repeat & ::kernel::kIosPadRight) != 0) {  // 401173f0..fc (RIGHT)
            st->cursorCol += 1;                           // 40117404..14
            if (!(st->cursorCol < 3))
                st->cursorCol = 0;                                 // 4011740c..18
            pos[0] = static_cast<float>(st->cursorCol * 43 + 22);  // 4011741c..40
            windowSetCursorPosOnWindow(h, pos);                    // jal 4011743c
        } else if ((P->repeat & ::kernel::kIosPadLeft) != 0) {     // 40117400/50 (LEFT)
            st->cursorCol -= 1;                                    // 40117458..64 (delay always)
            if (st->cursorCol < 0)
                st->cursorCol = 2;                                 // 40117460/68..6c
            pos[0] = static_cast<float>(st->cursorCol * 43 + 22);  // 40117470..94
            windowSetCursorPosOnWindow(h, pos);                    // jal 40117490
        }
        if ((P->repeat & ::kernel::kIosPadUp) != 0) {  // 4011749c..a4 (UP)
            st->cursorRow -= 1;                        // 401174ac..b8 (delay always)
            if (st->cursorRow < 0)
                st->cursorRow = 4;                                 // 401174b4/bc..c0
            pos[1] = static_cast<float>(st->cursorRow * 18 + 29);  // 401174c4..ec
            windowSetCursorPosOnWindow(h, pos);                    // jal 401174e8
        } else if ((P->repeat & ::kernel::kIosPadDown) != 0) {     // 401174f8/fc (DOWN)
            st->cursorRow += 1;                                    // 40117504..14
            if (!(st->cursorRow < 5))
                st->cursorRow = 0;                                 // 4011750c..18
            pos[1] = static_cast<float>(st->cursorRow * 18 + 29);  // 4011751c..44
            windowSetCursorPosOnWindow(h, pos);                    // jal 40117540
        }
    }
    // Tail (every path, 4011754c..401175cc): grid cell from cursor; st->cursorRow stored first.
    st->cursorRow = static_cast<int32_t>(((pos[1] - 2.0f - 9.0f) / 18.0f) - 1.0f);  // 4011755c..401175c4
    st->cursorCol = static_cast<int32_t>((pos[0] - 1.0f - 21.0f) / 43.0f);          // 40117578..401175cc
}

// Exact port of numDialogCommitOnDestroy (PREVIEW MANAGER 0x402C75D8)
// Name invented: not in the binary
// UPGRADED: mods -- numDialogCommitOnDestroy is hookable
inline void numDialogCommitOnDestroy(int32_t a0 /*node — never read*/, int32_t win) {
    AOM_MOD_HOOK(numDialogCommitOnDestroy, a0, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    const char* buf = reinterpret_cast<const char*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(w->initWork))));  // 401175e8
    NumDialog* dw = ::kernel::ps2mem::ps2ptr<NumDialog>(w->userData);                       // 401175f4 (s1)
    if (*buf != 0) {                                                                        // 401175ec/f0 (lb)
        const int32_t vt = dw->valueType;                                                   // 401175f8 (+0x18)
        if (vt == 0) {                                                                      // 401175fc
            int32_t* cell = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(dw->valueCell));  // 40117620 (+0xC)
            *cell = static_cast<int32_t>(std::atol(buf));  // jal 'atol' 40117618; dsll32/dsra32
            // Min/max cells read as INT `lw` here (40117634..5c) — kept literal.
            const int32_t maxI =
                *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(dw->maxPtr));  // 40117634/3c
            if (maxI < *cell)
                *cell = maxI;  // 40117640..4c
            const int32_t minI =
                *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(dw->minPtr));  // 40117648..5c
            if (*cell < minI)
                *cell = minI;  // 40117660..68 (bnel delay)
        } else if (vt == 2) {  // 40117600/04
            float* cell =
                ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(dw->valueCell));  // 40117688 (jal delay)
            *cell = static_cast<float>(std::atof(buf));  // jal 'atof' 40117678 + 'dptofp' 40117684
            const float maxF =
                *::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(dw->maxPtr));  // 40117694/9c
            if (maxF < *cell)
                *cell = maxF;  // 401176a0..ac (c.olt.s)
            const float minF =
                *::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(dw->minPtr));  // 401176a8..bc
            if (*cell < minF)
                *cell = minF;  // 401176c0..c8 (bc1tl store)
        }
        ParamMenuItem* items =
            ::kernel::ps2mem::ps2ptr<ParamMenuItem>(static_cast<uint32_t>(dw->items));  // 401176cc (+0x20)
        if (dw->items != 0) {                                                           // 401176d0 (beql)
            const int32_t cb = items[dw->itemIndex].setter;                             // 401176d8..ec (+8 setter)
            if (cb != 0) {                                                              // 401176f0 (beql)
                aomcc_ui_execCodeWord("param item +8", static_cast<uint32_t>(cb),
                                      dw->parentWindow,  // jalr 401176f8; a0 = +0x1C win
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(items)), 0);
            }
        }
    }
    ::paramMenuState()->isOpen = 0;  // 4011770c/14
    ::kernel::iosFree(dw);           // tail j 'iosFree' 40117718
}

// Exact port of numpadKeyActionCallback (PREVIEW MANAGER 0x402C7720)
// Name invented: not in the binary
// UPGRADED: mods -- numpadKeyActionCallback is hookable
inline void numpadKeyActionCallback(int32_t ctl) {
    AOM_MOD_HOOK(numpadKeyActionCallback, ctl);
    ::manager::WindowControl* const c = ::kernel::ps2mem::ps2ptr<::manager::WindowControl>(static_cast<uint32_t>(ctl));
    int32_t ev = c->hitFlags;                                  // 40117740 (a3)
    const int32_t win = static_cast<int32_t>(c->window.addr);  // 40117744
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    NumDialog* dw = ::kernel::ps2mem::ps2ptr<NumDialog>(w->userData);  // 40117750 (s4)
    if ((ev & 1) != 0) {                                               // 40117748/4c
        windowCursorBlink(reinterpret_cast<uint32_t*>(&c->backColorRG),
                          reinterpret_cast<uint32_t*>(&c->hoverBackColorRG));  // jal 40117758
        c->foreColorRG = c->hoverForeColorRG;                                  // 40117760/6c
        c->foreColorBA = c->hoverForeColorBA;                                  // 40117764/70
        c->unused_fontColor5 = c->unused_hoverFontColor5;                      // 40117768/74
        ev = c->hitFlags;                                                      // 4011777c (reload, delay)
    } else {                                                                   // 40117780..401177a4
        c->backColorRG = c->normalBackColorRG;
        c->backColorBA = c->normalBackColorBA;
        c->foreColorRG = c->normalForeColorRG;
        c->foreColorBA = c->normalForeColorBA;
        c->unused_fontColor5 = c->unused_normalFontColor5;
    }
    if ((ev & kWindowHitDecide) == 0)
        return;  // 401177a8..b4
    char* buf = reinterpret_cast<char*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(w->initWork))));  // 401177c8 (s2)
    const char* key = c->name;                                                              // ctl+4 (1-char string)
    const int32_t vt = dw->valueType;                                                       // 401177c0 (+0x18)
    if ((vt == 0 || vt == 2)                                                                // 401177c4/d0
        && std::strlen(buf) < 11) {                                                         // jal strlen 401177d8/e0
        const int32_t ch = static_cast<int8_t>(static_cast<uint8_t>(c->name[0]));           // 401177ec (lb)
        if (ch < 58) {                                                                      // 401177f0 ('9'+1)
            if (!(ch < 48)) {                                                               // 401177fc ('0'..'9')
                std::strcat(buf, key);                                                      // jal strcat 40117840
            } else if (ch == 45) {                                                          // 4011780c ('-')
                if (std::strlen(buf) == 0) {                                                // jal 40117828/30
                    std::strcat(buf, key);                                                  // jal 40117840
                }
            } else if (ch == 46) {                                   // 40117814 ('.')
                if (dw->valueType == ::manager::kParamValueFloat) {  // 40117850..58 (reload)
                    const size_t len = std::strlen(buf);             // jal 40117860
                    bool scan = false;
                    if (len >= 2) {  // 40117868/6c (beql)
                        scan = true;
                    } else if (std::strlen(buf) == 1  // jal 40117874/80
                               && buf[0] != 45) {     // 40117888/8c ('-' in s3)
                        scan = true;
                    }
                    if (scan) {                                            // loop 401178a0..f0 (s3 = 0)
                        for (uint32_t k = 0; k < std::strlen(buf); ++k) {  // jal strlen 401178c4 (per iter)
                            if (buf[k] == static_cast<int8_t>(static_cast<uint8_t>(c->name[0]))) {  // 401178dc..e4
                                break;  // existing '.' -> stop
                            }
                            if (k == std::strlen(buf) - 1) {  // jal 401178a0/ac..b0
                                std::strcat(buf, key);        // jal strcat 401178b8
                            }  // appended '.' ends the scan
                        }
                    }
                }
            }
        }
        // ch >= 58 falls through to the key dispatch (4011781c -> 40117904)
    }
    const int32_t key8 = static_cast<int8_t>(static_cast<uint8_t>(c->name[0]));  // 401178fc/40117904 (sll/sra 24)
    if (key8 == 68) {                                                            // 40117908 ('D' 訂正 backspace)
        const size_t len = std::strlen(buf);                                     // jal 40117968/70
        if (len != 0) {
            std::strlen(buf);  // jal 40117978 (recomputed)
            buf[len - 1] = 0;  // 40117980/84 (sb -1(v0))
        }
    } else if (key8 < 69) {                                            // 4011790c
        if (key8 == 67) {                                              // 40117918/1c ('C' 消去)
            windowCloseRequest(static_cast<int32_t>(c->window.addr));  // jal 40117958
            buf[0] = 0;                                                // 40117964 (delay slot)
        }
    } else if (key8 == 79) {                                       // 40117930 ('O' 入力)
        windowCloseRequest(static_cast<int32_t>(c->window.addr));  // tail j 40117950
    }
}

namespace numdlg_detail {
static const uint32_t numDialogPadTemplate[15][4] = {
    {cell::manager::numPadLabel1, cell::manager::numPadKey1, 0x01, 0x14},            // "1"
    {cell::manager::numPadLabel2, cell::manager::numPadKey2, 0x2C, 0x14},            // "2"
    {cell::manager::numPadLabel3, cell::manager::numPadKey3, 0x57, 0x14},            // "3"
    {cell::manager::numPadLabel4, cell::manager::numPadKey4, 0x01, 0x26},            // "4"
    {cell::manager::numPadLabel5, cell::manager::numPadKey5, 0x2C, 0x26},            // "5"
    {cell::manager::numPadLabel6, cell::manager::numPadKey6, 0x57, 0x26},            // "6"
    {cell::manager::numPadLabel7, cell::manager::numPadKey7, 0x01, 0x38},            // "7"
    {cell::manager::numPadLabel8, cell::manager::numPadKey8, 0x2C, 0x38},            // "8"
    {cell::manager::numPadLabel9, cell::manager::numPadKey9, 0x57, 0x38},            // "9"
    {cell::manager::numPadLabel0, cell::manager::numPadKey0, 0x01, 0x4A},            // "0"
    {cell::manager::numPadLabelPoint, cell::manager::numPadKeyPoint, 0x2C, 0x4A},    // "."
    {cell::manager::numPadLabelMinus, cell::manager::numPadKeyMinus, 0x57, 0x4A},    // "-"
    {cell::manager::numPadLabelDelete, cell::manager::numPadKeyDelete, 0x01, 0x5C},  // "D" (訂正)
    {cell::manager::numPadLabelApply, cell::manager::numPadKeyApply, 0x2C, 0x5C},    // "O" (入力)
    {cell::manager::numPadLabelCancel, cell::manager::numPadKeyCancel, 0x57, 0x5C},  // "C" (消去)
};
}  // namespace numdlg_detail

// Exact port of createNumDialog (RETAIL MANAGER 0x402D5640)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C79A8 -- the draw-screen size
// UPGRADED: mods -- createNumDialog is hookable
inline void createNumDialog(NumDialog* dw, int32_t cb) {
    AOM_MOD_HOOK(createNumDialog, dw, cb);
    // Window params, 0x70 bytes at sp+0x70 copied to sp+0 (40117ab0..40117af4);
    // +0x18/+0x1C never written by the binary.
    ::manager::WindowCreateParam wps;
    wps.name = cell::manager::winNameNumInput;  // 40117a38 — "NUMINPUT" (1:1-mapped sect10 string)
    wps.caption = dw->caption;                  // 40117a40
    wps.rect[0] = dw->posX;                     // 40117a58 (lwc1/swc1 bit copy)
    wps.rect[1] = dw->posY;                     // 40117a5c
    wps.rect[2] = 130.0f;                       // 40117a60 (0x43020000)
    wps.rect[3] = 110.0f;                       // 40117a64 (0x42dc0000)
    wps.bgColor[0] = 0xC0;                      // 40117a84
    wps.bgColor[1] = 0xC0;                      // 40117a88
    wps.bgColor[2] = 0xC0;                      // 40117a68
    wps.bgColor[3] = 0x80;                      // 40117a48
    wps.hasTitleBar = 1;                        // 40117a8c
    wps.hasCloseButton = 0;                     // 40117a90..40117aa0
    wps.hasMinimizeButton = 0;
    wps.unused_3C = 0;
    wps.unused_40 = 0;
    wps.resizable = 0;
    wps.snapCursor = 1;       // 40117aa4
    wps.visible = 1;          // 40117aa8
    wps.addToWindowList = 1;  // 40117a6c
    wps.extraSize = 0x100;    // 40117a50
    wps.itemCount = 15;       // 40117a70
    // 32-bit PS2 pointer cell (the binary stores s2 = dw); exact for arena-resident works.
    wps.userData = static_cast<int32_t>(reinterpret_cast<uintptr_t>(dw));  // 40117aac
    wps.initFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            numDialogTextBufferAlloc);  // 40117a74 — numDialogTextBufferAlloc (symtab-absent)
    wps.drawFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            numDialogWindowProc);  // 40117a78 — numDialogWindowProc, numdialog window proc (ported above)
    wps.subDrawFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            numDialogDrawCallback);  // 40117a7c — numDialogDrawCallback (symtab-absent)
    wps.deleteFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::
            numDialogCommitOnDestroy);  // 40117a80 — numDialogCommitOnDestroy, commit-on-destroy proc (atol/atof of the text buffer; ported above)
    ::manager::WindowCreateParam wpd;
    std::memcpy(&wpd, &wps, 0x70);  // ld/sd copy loop 40117ab0..40117af4

    // State block: sect13 bss 0x403226B0 (zero-seeded — the raw 1:1 arena is faithful).
    ParamMenuState* const st = ::paramMenuState();
    if (st->isOpen != 0)
        return;                                                 // 40117afc/b00 (lw v1,8(v0); bnel)
    const int32_t sw32 = ::kernel::getDrawScreenWidth() - 32;   // 40117b08/10
    const float fsw = static_cast<float>(sw32);                 // f20
    const int32_t sh32 = ::kernel::getDrawScreenHeight() - 32;  // 40117b1c/28
    const float fsh = static_cast<float>(sh32);                 // f4
    const float x2 = dw->posX + 130.0f;                         // 40117b24/40
    const float y2 = dw->posY + 110.0f;                         // 40117b3c/58 (delay slot, both paths)
    float dx = 0.0f;                                            // 40117b4c (mtc1 zero,f5)
    if (fsw < x2)
        dx = fsw - x2;  // c.olt 40117b50 / 40117b5c
    float dy = 0.0f;    // 40117b64 (mtc1 zero,f3)
    if (fsh < y2)
        dy = fsh - y2;                       // bc1tl 40117b68/6c
    wpd.rect[0] += dx;                       // 40117b70/80/a0 (patches the COPY)
    st->isOpen = 1;                          // 40117b84
    wpd.rect[1] += dy;                       // 40117b88/a8
    st->drawn = 0;                           // 40117b8c
    st->cursorRow = 0;                       // 40117bac
    st->cursorCol = 0;                       // 40117bb4 (jal delay slot)
    dw->window = windowCreate(&wpd, cb, 1);  // jal 0x402CE628 (40117bb0); a1 = cb RAW; sw 40117bc0

    const uint8_t* col = reinterpret_cast<const uint8_t*>(aom_menuColorTable);
    for (uint32_t i = 0; i < 15; ++i) {                                // sltiu 40117ccc / bne 40117d08
        const uint32_t* tpl = numdlg_detail::numDialogPadTemplate[i];  // 0x403198B8 + i*16 (40117bd8..e8)
        // Control params, 0x60 bytes at sp+0xE0 copied to sp+0x70 (40117c84..40117cb4);
        // +0x1C/+0x58/+0x5C never written by the binary.
        uint8_t cps[0x60];
        int32_t* cpi = reinterpret_cast<int32_t*>(cps);
        float* cpf = reinterpret_cast<float*>(cps);
        cpi[0x00 / 4] = static_cast<int32_t>(tpl[1]);                      // 40117c20 (entry+4, ASCII key ptr)
        cpi[0x04 / 4] = static_cast<int32_t>(i);                           // 40117c30
        cpi[0x08 / 4] = 0;                                                 // 40117c38
        cpf[0x0C / 4] = static_cast<float>(static_cast<int32_t>(tpl[2]));  // cvt.s.w 40117bf8 / sw 40117c3c
        cpf[0x10 / 4] = static_cast<float>(static_cast<int32_t>(tpl[3]));  // 40117c00 / 40117c40
        cpf[0x14 / 4] = 42.0f;                                             // 40117c44 (0x42280000)
        cpf[0x18 / 4] = 16.0f;                                             // 40117c48 (0x41800000)
        cpi[0x20 / 4] = 0x80;                                              // 40117c4c..58
        cpi[0x24 / 4] = 0x80;
        cpi[0x28 / 4] = 0x80;
        cpi[0x2C / 4] = 0x80;
        cpi[0x30 / 4] = 0x80;  // 40117c6c..78
        cpi[0x34 / 4] = 0x80;
        cpi[0x38 / 4] = 0x80;
        cpi[0x3C / 4] = 0x80;
        cpi[0x40 / 4] = 1;                             // 40117c5c
        cpi[0x44 / 4] = static_cast<int32_t>(tpl[0]);  // 40117c60 (entry+0, EUC-JP label ptr)
        cpi[0x48 / 4] = 0;                             // 40117c7c
        cpi[0x4C / 4] = 0;                             // 40117c80
        cpi[0x50 / 4] = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                numpadControlDrawNop);  // 40117c64 — numpadControlDrawNop, no-op draw cb (ported below)
        cpi[0x54 / 4] = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                numpadKeyActionCallback);  // 40117c68 — numpadKeyActionCallback, numpad key action cb (ported above)
        uint8_t cpd[0x60];
        std::memcpy(cpd, cps, 0x60);  // copy loop 40117c84..40117cb4
        const int32_t ctl = windowAddControl(dw->window, reinterpret_cast<const ::manager::WindowAddControlRec*>(
                                                             cpd));  // jal 0x402CBDF0 (40117cc0; a0 reload 40117cb8)
        ::manager::WindowControl* const c =
            ::kernel::ps2mem::ps2ptr<::manager::WindowControl>(static_cast<uint32_t>(ctl));
        std::memcpy(&c->normalBackColorRG, col + 0x60, 16);  // 40117cc8 <- 0x40313190 (s3)
        std::memcpy(&c->hoverBackColorRG, col + 0x40, 16);   // 40117cdc <- 0x40313170 (s6)
        std::memcpy(&c->normalForeColorRG, col + 0x20, 16);  // 40117cec <- 0x40313150 (s5)
        std::memcpy(&c->hoverForeColorRG, col + 0x30, 16);   // 40117cfc <- 0x40313160 (s4)
    }
}

// Exact port of numpadControlDrawNop (PREVIEW MANAGER 0x402C8F08)
// Name invented: not in the binary
// UPGRADED: mods -- numpadControlDrawNop is hookable
inline void numpadControlDrawNop(int32_t a0 /*ctl — never read*/) {
    AOM_MOD_HOOK(numpadControlDrawNop, a0);
}

// Exact port of yesNoDialogWindowProc (PREVIEW MANAGER 0x402C8F10)
// Name invented: not in the binary
// UPGRADED: mods -- yesNoDialogWindowProc is hookable
// The yes/no dialog's window proc (win+0x3F0, stored by 0x402C7D48).  0x403131A0 is the
// dialog's redraw-cursor latch and 0x403131A4 its selection (non-zero = the 'Y' button);
// padManagerData+8 bits 0xA000 toggle the selection.
inline void yesNoDialogWindowProc(int32_t a0 /*node -- never read*/, int32_t win) {
    AOM_MOD_HOOK(yesNoDialogWindowProc, a0, win);
    int32_t* const latch = &yesNoDialogLatch();
    int32_t* const sel = reinterpret_cast<int32_t*>(&yesNoDialogSelection());
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));
    if ((w->hitMask & kWindowHitCancel) != 0) {  // 40118f20..28
        windowCloseRequest(win);                 // 40118f30
        *latch = 1;                              // 40118f44
        *sel = 0;                                // 40118f4c
        return;
    }
    if ((::manager::padManagerData()->state.pressed & (::kernel::kIosPadRight | ::kernel::kIosPadLeft)) !=
        0) {                      // 40118f54..5c
        const int32_t s = *sel;   // 40118f70
        *latch = 1;               // 40118f74
        *sel = (s == 0) ? 1 : 0;  // 40118f78/7c sltiu
    }
}

// Exact port of yesNoDialogDrawProc (PREVIEW MANAGER 0x402C8F90)
// Name invented: not in the binary
// UPGRADED: mods -- yesNoDialogDrawProc is hookable
// The yes/no dialog's draw proc (win+0x3F4): prints the block's message (+4) centred at y 4.
// strlen*7 is converted UNSIGNED (the bltz arm at 0x40119010 halves, converts and doubles).
inline void yesNoDialogDrawProc(int32_t a0 /*node -- dead, a1 is copied over it*/, int32_t win) {
    AOM_MOD_HOOK(yesNoDialogDrawProc, a0, win);
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(win));
    ::manager::WindowClass* const wObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(w);
    uint8_t col[32];
    std::memcpy(col, reinterpret_cast<const void*>(&dialogColors()), 32);           // 40118fb4..d4
    YesNoDialog* const dp = ::kernel::ps2mem::ps2ptr<YesNoDialog>(wObj->userData);  // 40118fc4
    const int32_t msg = dp->message;                                                // 40118fd8
    if (msg == 0)
        return;                               // 40118fdc
    const float half = wObj->rect[2] * 0.5f;  // 40118fe4..f4
    const uint32_t width =
        static_cast<uint32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(msg)))) *
        7u;                                                   // 40118ff0..9000
    windowFontColor(reinterpret_cast<uint8_t*>(w), col);      // 4011903c
    const float x = half - static_cast<float>(width) * 0.5f;  // 40119040/5c
    windowPrintf(
        reinterpret_cast<uint8_t*>(w),
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::menuFmtStr)),  // "%s"
        x, 4.0f,
        reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(dp->message))));  // 40119048 / 60
}

// Exact port of yesNoDialogDestroy (PREVIEW MANAGER 0x402C9088)
// Name invented: not in the binary
// UPGRADED: mods -- yesNoDialogDestroy is hookable
// The yes/no dialog's destroy callback (win+0x3F8): clears the block's open flag (+0x24).
inline void yesNoDialogDestroy(int32_t a0 /*node -- never read*/, int32_t winRaw) {
    AOM_MOD_HOOK(yesNoDialogDestroy, a0, winRaw);
    ::manager::WindowClass* const win =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(winRaw));
    YesNoDialog* const dp = ::kernel::ps2mem::ps2ptr<YesNoDialog>(win->userData);  // 40119088
    dp->isOpen = 0;                                                                // 40119090
}

// Exact port of yesNoButtonDrawCallback (PREVIEW MANAGER 0x402C9098)
// Name invented: not in the binary
// UPGRADED: mods -- yesNoButtonDrawCallback is hookable
// The yes/no buttons' control draw callback (ctl+0xC0, stored by 0x402C7D48 at +0x50).  While
// the redraw latch 0x403131A0 is set, the selected button ('Y' when 0x403131A4 is non-zero,
// else 'N', the control's key byte ctl+4) snaps the cursor to its centre and clears the latch.
inline void yesNoButtonDrawCallback(int32_t ctl) {
    AOM_MOD_HOOK(yesNoButtonDrawCallback, ctl);
    int32_t* const latch = &yesNoDialogLatch();
    const int32_t sel = reinterpret_cast<const int32_t&>(yesNoDialogSelection());
    if (*latch == 0)
        return;  // 401190a4/a8
    ::manager::WindowControl* const c = ::kernel::ps2mem::ps2ptr<::manager::WindowControl>(static_cast<uint32_t>(ctl));
    const int8_t key = static_cast<int8_t>(c->name[0]);  // 401190b0 lb
    if (key == 'Y') {                                    // 401190b8
        if (sel == 0)
            return;  // 401190c8 / d4
    } else {
        if (key != 'N')
            return;  // 401190d4 bnel
        if (sel != 0)
            return;  // 401190e4 bnel
    }
    float pos[2];
    pos[0] = c->x + c->width * 0.5f;                            // 401190ec..114
    pos[1] = c->y + c->height * 0.5f;                           // 401190f4..118
    const ::manager::WindowClass* const win = c->window.get();  // 40119110
    windowSetCursorPosOnWindow(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(win->handle)),
                               pos);  // 40119124
    *latch = 0;                       // 4011912c
}

// Exact port of yesNoButtonActionCallback (PREVIEW MANAGER 0x402C9140)
// Name invented: not in the binary
// UPGRADED: mods -- yesNoButtonActionCallback is hookable
inline void yesNoButtonActionCallback(int32_t ctl) {
    AOM_MOD_HOOK(yesNoButtonActionCallback, ctl);
    ::manager::WindowControl* const c = ::kernel::ps2mem::ps2ptr<::manager::WindowControl>(static_cast<uint32_t>(ctl));
    int32_t ev = c->hitFlags;                                                            // 40119154
    YesNoDialog* const dp = ::kernel::ps2mem::ps2ptr<YesNoDialog>(c->window->userData);  // 40119158 / 64
    if ((ev & 1) != 0) {                                                                 // 4011915c/60
        windowCursorBlink(reinterpret_cast<uint32_t*>(&c->backColorRG),
                          reinterpret_cast<uint32_t*>(&c->hoverBackColorRG));  // 4011916c
        c->foreColorRG = c->hoverForeColorRG;
        c->foreColorBA = c->hoverForeColorBA;
        c->unused_fontColor5 = c->unused_hoverFontColor5;  // 40119188
        ev = c->hitFlags;                                  // 40119190 (delay)
    } else {                                               // 40119198..bc
        c->backColorRG = c->normalBackColorRG;
        c->backColorBA = c->normalBackColorBA;
        c->foreColorRG = c->normalForeColorRG;
        c->foreColorBA = c->normalForeColorBA;
        c->unused_fontColor5 = c->unused_normalFontColor5;
    }
    if ((ev & kWindowHitDecide) == 0)
        return;                                                    // 401191c0..cc
    const int8_t key = static_cast<int8_t>(c->name[0]);            // 401191d4 lb
    if (key == 'N') {                                              // 401191d8
        windowCloseRequest(static_cast<int32_t>(c->window.addr));  // 40119210
        const int32_t fn = dp->noFunc;                             // 40119218
        if (fn != 0)
            aomcc_ui_execCodeWord("yes/no +0x14", static_cast<uint32_t>(fn), 0, 0, 0);  // 40119224
        return;
    }
    if (key != 'Y')
        return;                                                // 401191e0 bnel
    windowCloseRequest(static_cast<int32_t>(c->window.addr));  // 401191e8
    const int32_t fn = dp->yesFunc;                            // 401191f0
    if (fn != 0)
        aomcc_ui_execCodeWord("yes/no +0x10", static_cast<uint32_t>(fn), 0, 0, 0);  // 401191fc
}

}  // namespace manager
