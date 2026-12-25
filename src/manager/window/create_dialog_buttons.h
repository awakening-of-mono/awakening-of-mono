#pragma once
#include <cstdint>
#include <cstring>
#include "window_class_struct.h"
#include "../ui/param_menu_struct.h"

// Menu color rows, MANAGER sect6 0x40313130..0x4031319F (storage: src/link/link_globals.cpp).
extern "C" const uint32_t aom_menuColorTable[28];

// Exact port of createDialogButtons (PREVIEW MANAGER 0x402C7D48)
// Name invented: not in the binary
// UPGRADED: mods -- createDialogButtons is hookable
inline void createDialogButtons(uint8_t* arg_entries, int32_t arg_count, uint8_t* arg_window, int32_t arg_cb) {
    AOM_MOD_HOOK(createDialogButtons, arg_entries, arg_count, arg_window, arg_cb);
    uint8_t* const dp = arg_window;  // s2
    ::manager::YesNoDialog* const dlg = reinterpret_cast<::manager::YesNoDialog*>(dp);
    // Window params: 0x70 bytes built at sp+0x70, block-copied to sp+0 (40117e40..40117ea4).
    // +0x18 / +0x1C are never written by the binary.
    uint8_t wps[0x70];
    int32_t* const wpi = reinterpret_cast<int32_t*>(wps);
    float* const wpf = reinterpret_cast<float*>(wps);
    wpi[0x00 / 4] = static_cast<int32_t>(cell::manager::winNameYesNoInput);           // 40117dc4 (sect10)
    wpi[0x04 / 4] = dlg->caption;                                                     // 40117dcc
    wpf[0x08 / 4] = dlg->posX;                                                        // 40117de4
    wpf[0x0C / 4] = dlg->posY;                                                        // 40117dec
    wpf[0x10 / 4] = 252.0f;                                      // 40117df0 (0x437c)
    wpf[0x14 / 4] = 69.0f;                                       // 40117df4 (0x428a)
    wpi[0x20 / 4] = 0xC0;                                        // 40117e08
    wpi[0x24 / 4] = 0xC0;                                        // 40117e0c
    wpi[0x28 / 4] = 0xC0;                                        // 40117df8
    wpi[0x2C / 4] = 0x80;                                        // 40117dd4
    wpi[0x30 / 4] = 1;                                           // 40117e10
    wpi[0x34 / 4] = 0;                                           // 40117e14..24
    wpi[0x38 / 4] = 0;
    wpi[0x3C / 4] = 0;
    wpi[0x40 / 4] = 0;
    wpi[0x44 / 4] = 0;
    wpi[0x48 / 4] = 1;                                                      // 40117e28
    wpi[0x4C / 4] = 1;                                                      // 40117e2c
    wpi[0x50 / 4] = 1;                                                      // 40117dfc
    wpi[0x54 / 4] = 0;                                                      // 40117e30
    wpi[0x58 / 4] = arg_count;                                              // 40117e34
    wpi[0x5C / 4] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(dp));  // 40117e38 (arena, <4GB)
    wpi[0x60 / 4] = 0;                                                      // 40117e3c
    wpi[0x64 / 4] = static_cast<int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::yesNoDialogWindowProc));  // 40117e00 yesNoDialogWindowProc
    wpi[0x68 / 4] = static_cast<int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::yesNoDialogDrawProc));  // 40117ddc yesNoDialogDrawProc
    wpi[0x6C / 4] = static_cast<int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::yesNoDialogDestroy));  // 40117e04 yesNoDialogDestroy
    uint8_t wpd[0x70];
    std::memcpy(wpd, wps, 0x70);

    yesNoDialogLatch() = 1;                                             // 40117e7c
    dlg->isOpen = 1;                                                    // 40117e84
    const int32_t win = manager::windowCreate(wpd, arg_cb, 1);             // 40117ea0
    dlg->window = win;                                                     // 40117eb0
    reinterpret_cast<int32_t&>(yesNoDialogSelection()) = dlg->selection;   // 40117eac / eb8
    if (arg_count <= 0)
        return;  // 40117eb4

    const uint8_t* const col = reinterpret_cast<const uint8_t*>(aom_menuColorTable);
    const uint8_t* e = arg_entries;  // s0
    for (int32_t i = 0; i < arg_count; ++i, e += 16) {
        const ::manager::DialogButtonDef* const def = reinterpret_cast<const ::manager::DialogButtonDef*>(e);
        const uintptr_t node = static_cast<uintptr_t>(static_cast<uint32_t>(dlg->window));  // 40117ed8
        ::manager::WindowClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::WindowHandle>(static_cast<uint32_t>(node))->window.addr));  // 40117ef4
        const float ex = static_cast<float>(def->offsetX);  // 40117edc/e0
        const float ey = static_cast<float>(def->offsetY);  // 40117eec/f0
        const int32_t label = def->label;                   // 40117f08
        // Control params: 0x60 bytes built at sp+0xE0, copied to sp+0x70 (40117fd4..40118004).
        // +0x1C / +0x58 / +0x5C are never written by the binary.
        uint8_t cps[0x60];
        int32_t* const cpi = reinterpret_cast<int32_t*>(cps);
        float* const cpf = reinterpret_cast<float*>(cps);
        cpi[0x00 / 4] = def->key;                                                  // 40117f10 key string
        cpi[0x04 / 4] = i;                                                         // 40117f14
        cpi[0x08 / 4] = 0;                                                         // 40117f18
        cpf[0x0C / 4] = cls->rect[2] * 0.5f + ex;                                  // 40117f04/1c/28
        cpf[0x10 / 4] = cls->rect[3] - ey;                                         // 40117f0c/20
        const uint32_t width =
            static_cast<uint32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(label)))) *
            7u;                                     // 40117f24..30
        cpf[0x14 / 4] = static_cast<float>(width);  // 40117f8c
        cpf[0x18 / 4] = 18.0f;                      // 40117f90 (0x4190)
        for (int k = 0; k < 8; ++k)
            cpi[0x20 / 4 + k] = 0x80;  // 40117f98..fc8 (s1 = 128)
        cpi[0x40 / 4] = 1;             // 40117fac
        cpi[0x44 / 4] = label;         // 40117fb0
        cpi[0x48 / 4] = 0;             // 40117fcc
        cpi[0x4C / 4] = 0;             // 40117fd0
        cpi[0x50 / 4] = static_cast<int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::yesNoButtonDrawCallback));  // 40117fb4 yesNoButtonDrawCallback
        cpi[0x54 / 4] = static_cast<int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                yesNoButtonActionCallback));  // 40117fb8 yesNoButtonActionCallback
        uint8_t cpd[0x60];
        std::memcpy(cpd, cps, 0x60);
        const int32_t ctl =
            manager::windowAddControl(dlg->window,
                                      reinterpret_cast<const ::manager::WindowAddControlRec*>(cpd));  // 40118014
        uint8_t* const c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctl));
        std::memcpy(c + 0x50, col + 0x60, 16);  // 4011801c.. <- 0x40313190
        std::memcpy(c + 0x60, col + 0x40, 16);  // <- 0x40313170
        std::memcpy(c + 0x80, col + 0x20, 16);  // <- 0x40313150
        std::memcpy(c + 0x90, col + 0x30, 16);  // <- 0x40313160
    }
}
