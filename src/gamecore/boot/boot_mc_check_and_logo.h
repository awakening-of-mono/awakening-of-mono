#pragma once

#include <cstdint>
#include <cstdlib>  // std::getenv (AOM_FRONTEND probe gate), std::calloc/std::free
#include <SDL.h>    // SDL_Log

#include "../../kernel/platform/platform_backend.h"  // getKernelPlatform().threading (fiber spawn + psObj)
#include "../../kernel/kernel.h"                     // kernel::isysRequestDeleteObj (menu teardown)
#include "../../kernel/isys/xff_import_backend.h"    // resolveImport / rd32
#include "../../kernel/pad/pad.h"                    // kernel::getPadSystem() — real pad/keyboard input
#include "../../manager/asset/sheet_backend.h"
#include "../../manager/sprite/sprite_menu.h"  // SpriteMenuGetSelectMenuIdBySpriteMenuClass
#include "boot_sprite_menu_create.h"           // the menu nav/draw

namespace gamecore {

// g_bootMcState (0x40209DE4, link_globals.cpp) — the bootmccheck SM state cell the orchestrator
// drives to the MEMOCA-prompt state (2) on the real no-card result.  Namespace-scope decl so the
// ::-scoped orchestrator can write it.
extern std::int32_t g_bootMcState;
extern void* g_bootMcMgr;

// canonical leaves used by the orchestrator below (declared so this header is self-sufficient):
void bootscelogoscript(std::uint64_t doneCell, std::uint64_t waitCell);  // st_mc_boot_chk.h:202
void scrRun();                                                           // scr_condition.h:2550 (0x40187200)

void _SCRStartSpriteMenuAnim(std::uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
inline void _SCRStartSpriteMenuAnim(std::uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
// Exact port of bootmccheckscript (PREVIEW GAMECORE 0x40131448): a thin _SCRStartSpriteMenuAnim wrapper.
// UPGRADED: mods -- bootmccheckscript is hookable
inline void bootmccheckscript(int* result_ptr, int* status_ptr) {
    AOM_MOD_HOOK(bootmccheckscript, result_ptr, status_ptr);
    // 40131458 lw a0,0(v0): a0 = the word at the ScriptSpriteMenuObjDef_SPRITE_BOOT_ALERT_LAYOUT
    // import, the def record itself.
    // j _SCRStartSpriteMenuAnim(a0=BOOT_ALERT def, a1=0, a2=0, a3=result, t0=0, t1=status)
    _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_BOOT_ALERT_LAYOUT")),
                            0, nullptr, result_ptr, 0, status_ptr);
}

}  // namespace gamecore

namespace gamecore {
inline std::int32_t _optionWorkChk(std::int32_t index);
inline void bootprogressivecheck(void* doneFlag);
inline bool bootSkipIntroLogo();  // ui/boot_screens_backend.h
}  // namespace gamecore

// Exact port of bootMcCheckAndSceLogoSequence (RETAIL GAMECORE 0x40118F78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116008 -- progressive alert on option 6, 30-frame wait
// UPGRADED: options_ui -- skip_intro_logo leaves the publisher screen out
// UPGRADED: mods -- bootMcCheckAndSceLogoSequence is hookable
inline void bootMcCheckAndSceLogoSequence(int* bootStatus) {
    AOM_MOD_HOOK(bootMcCheckAndSceLogoSequence, bootStatus);
    ::kernel::platform::set_nowloadingflag(0);
    ::gamecore::bootmccheckscript(bootStatus, bootStatus + 1);
    while (bootStatus[0] == 0)
        ::gamecore::scrRun();

    if (::gamecore::_optionWorkChk(6) != 0) {
        ::gamecore::bootprogressivecheck(bootStatus + 2);
        while (bootStatus[2] == 0)
            ::gamecore::scrRun();
    }
    ::gamecore::scrRunM(30);

    if (::gamecore::bootSkipIntroLogo()) {
        bootStatus[4] = 1;  // the done word the logo's ScrSpriteParamEnd writes; st_gameflow waits on it
        return;
    }
    ::gamecore::bootscelogoscript(reinterpret_cast<std::uint64_t>(bootStatus + 4),
                                  reinterpret_cast<std::uint64_t>(bootStatus + 3));
    while (bootStatus[3] == 0)
        ::gamecore::scrRun();
}
