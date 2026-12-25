#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {

extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

inline bool crashReportBorrowsLanguageMenu(bool languageSaved);           // ui/boot_screens_backend.h
inline int32_t mcBootGetDisplayMode(int32_t* outFlag, int32_t* outMode);  // boot/st_mc_boot_chk.h

// Exact port of bootChooseLangScript (RETAIL GAMECORE 0x401416E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013BAF8 -- a saved language on the card skips the menu
// UPGRADED: crash_reports -- with the last run's report due, a saved language still starts the menu's object, which
// shows the report screen alone (ui/crash_report_backend.h)
// UPGRADED: mods -- bootChooseLangScript is hookable
inline int32_t bootChooseLangScript() {
    AOM_MOD_HOOK(bootChooseLangScript);
    int32_t disp = 0;
    int32_t lang = 0;
    const bool saved = mcBootGetDisplayMode(&disp, &lang) != 0;
    if (saved)
        selectLanguage() = lang;
    if (!crashReportBorrowsLanguageMenu(saved) && saved) {
        bootLanguageChosen() = 1;
        return 1;
    }
    _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                "ScriptSpriteMenuObjDef_SPRITE_CHOOSE_LANGUAGE_LAYOUT")),
                            0, 0, 0, 0, 0);
    return 0;
}

extern "C" int32_t sheetFsLanguageCode;

// Exact port of setSelectLanguageCode (RETAIL GAMECORE 0x40141648)
// UPGRADED: mods -- setSelectLanguageCode is hookable
// The store at 0x40141658 relocates against the sect=0 import sheetFsLanguageCode; the source is the
// menu's chosen code (0x4022D380).
inline void setSelectLanguageCode() {
    AOM_MOD_HOOK(setSelectLanguageCode);
    sheetFsLanguageCode = selectLanguage();
}

}  // namespace gamecore

#include "../boss/boss_common.h"
// === end transitional wrapper ===
