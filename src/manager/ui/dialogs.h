#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../window/window.h"                // windowCreate 0x402CE628
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign 0x40003848
#include "../window/window_class_struct.h"
#include "param_menu_struct.h"

// 0x402C7D48 -- the R_MIPS_26 target of createYesNoDialog's tail call.  Defined at global
// scope by manager/window/create_dialog_buttons.h, which manager_active.h includes.
inline void createDialogButtons(std::uint8_t* arg_entries, std::int32_t arg_count, std::uint8_t* arg_window,
                                std::int32_t arg_cb);

namespace manager {

// Exact port of cursorLockParamMenu (PREVIEW MANAGER 0x402C8810):
// UPGRADED: mods -- cursorLockParamMenu is hookable
inline void cursorLockParamMenu(int32_t menu, int32_t lock) {
    AOM_MOD_HOOK(cursorLockParamMenu, menu, lock);
    if (menu == 0)
        return;
    int32_t inner = ::kernel::ps2mem::ps2ptr<ParamMenu>(static_cast<std::uint32_t>(menu))->window;
    if (inner == 0)
        return;
    ::manager::WindowClass* widget =
        ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<std::uint32_t>(inner))->window.addr)));
    uint64_t& flags = widget->flags;
    flags = (flags & ~0x80ULL) | ((lock & 1) << 7);
}

// Exact port of createYesNoDialog (PREVIEW MANAGER 0x402C8848):
// UPGRADED: mods -- createYesNoDialog is hookable
inline void createYesNoDialog(int32_t dp, int32_t cb) {
    AOM_MOD_HOOK(createYesNoDialog, dp, cb);
    const YesNoDialog* const dlg = ::kernel::ps2mem::ps2ptr<YesNoDialog>(static_cast<std::uint32_t>(dp));
    const int32_t pr = dlg->yesLabel;                                                           // 40118868
    const int32_t ln = static_cast<int32_t>(std::strlen(                                        // jal strlen 40118874
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(pr))));
    const int32_t ys = dlg->noLabel;  // 40118884
    // lay[1]/lay[5]: sect10 HI16/LO16 pairs at 0x402C884C/0x402C8864 and 0x402C888C/
    // 0x402C8894 over symBase 0x40314740 -- the addends 0x5378/0x5380 are NOT the values.
    int32_t lay[8] = {pr, cell::manager::yesNoKeyYes, -(ln * 7 + 7), 0x18, ys, cell::manager::yesNoKeyNo, 7, 0x18};
    ::createDialogButtons(reinterpret_cast<uint8_t*>(lay), 2,  // jal 40118904
                          reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(dp))), cb);
}

// Exact port of createStringInputDialog (PREVIEW MANAGER 0x402C8920):
// UPGRADED: mods -- createStringInputDialog is hookable
inline void createStringInputDialog(int32_t w, int32_t cb) {
    AOM_MOD_HOOK(createStringInputDialog, w, cb);
    // 0x70 window params built at sp+0x70 then block-copied to sp+0 (0x401189F4..0x40118A40).
    // +0x18/+0x1C are never written by the binary; that is faithful, not a missing store.
    StringInputDialog* const dlg = ::kernel::ps2mem::ps2ptr<StringInputDialog>(static_cast<std::uint32_t>(w));
    uint8_t wps[0x70];
    int32_t* wpi = reinterpret_cast<int32_t*>(wps);
    // sect10 HI16/LO16 0x402C8924/0x402C8960 over symBase 0x40314740; addend 0x5630.
    wpi[0x00 / 4] = cell::manager::winNameStrInput;         // 40118980
    wpi[0x04 / 4] = dlg->caption;                           // 40118970
    wpi[0x08 / 4] = dlg->posXBits;                          // 40118988 (lwc1/swc1 bit copy)
    wpi[0x0C / 4] = dlg->posYBits;                          // 4011898c
    wpi[0x10 / 4] = 0x43560000;                             // 40118998  214.0f, lui 0x4356/mtc1
    wpi[0x14 / 4] = 0x42F80000;                             // 4011899c  124.0f, lui 0x42f8/mtc1
    wpi[0x20 / 4] = 0xC0;                                   // 401189b4
    wpi[0x24 / 4] = 0xC0;                                   // 401189b8
    wpi[0x28 / 4] = 0xC0;                                   // 401189a0
    wpi[0x2C / 4] = 0x80;                                   // 401189ec
    wpi[0x30 / 4] = 1;                                      // 401189bc
    wpi[0x34 / 4] = 0;                                      // 401189c0..401189d0
    wpi[0x38 / 4] = 0;
    wpi[0x3C / 4] = 0;
    wpi[0x40 / 4] = 0;
    wpi[0x44 / 4] = 0;
    wpi[0x48 / 4] = 1;  // 401189d4
    wpi[0x4C / 4] = 1;  // 401189d8
    wpi[0x50 / 4] = 1;  // 401189a4
    wpi[0x54 / 4] = 0;  // 401189dc
    wpi[0x58 / 4] = 0;  // 401189e0
    wpi[0x5C / 4] = w;  // 401189e4
    wpi[0x60 / 4] = 0;  // 401189e8
    wpi[0x64 / 4] =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::textInputBufferProcess);  // 401189a8
    wpi[0x68 / 4] =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::cursorLockParamMenuDraw);  // 401189ac
    wpi[0x6C / 4] =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::windowControlFreeBuffer);  // 401189b0
    uint8_t wpd[0x70];
    std::memcpy(wpd, wps, 0x70);  // ld/sd copy loop 401189f4..40118a34

    uint8_t* const tb = static_cast<uint8_t*>(  // jal iosMallocAlign 40118a44
        ::kernel::iosMallocAlign(::kernel::rootPtn, 0x21, 0x10));
    dlg->textBuffer = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tb)));  // 40118a50
    dlg->unused_18 = 0;                                                                              // 40118a58
    *tb = 0;                                                                           // 40118a64, the jal DELAY SLOT:
                                                                                       // it runs before windowCreate.
    const int32_t wnd = windowCreate(wpd, cb, 1);  // jal 0x402CE628 40118a60; a1 = cb RAW
    dlg->unused_1C = 0;                            // 40118a68
    dlg->window = wnd;                             // 40118a6c
    const uint32_t sp32 = stringInputCharsetTable();
    dlg->unused_24 = 0;  // 40118a7c
    dlg->charsetLength = static_cast<int32_t>(
        std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(sp32))));            // 40118a80
    stringInputCursorRow() = 0;                                                                          // 40118a98
    stringInputCursorColumn() = 0;                                                                       // 40118a9c
}

}  // namespace manager

#include "../asset/sheet_fs_init.h"
#include "../window/window.h"
// === end transitional wrapper ===
