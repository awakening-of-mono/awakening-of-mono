#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {

extern void scrRun();  // NICO script VM yield
extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);  // boot/gamecore_boot.h
inline bool pauseLoadChosenAtTitle();  // ui/pause_save_ui_backend.h

// Exact port of bootMemoryCardLoadScriptNoBlock (RETAIL GAMECORE 0x40168540)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160928 -- starts LoadWaitScript and keeps a1, the load check, at 0x4023BB00
// UPGRADED: pause_load -- a load the pause chose starts no load-wait map; its done word reads ended
// UPGRADED: mods -- bootMemoryCardLoadScriptNoBlock is hookable
inline void bootMemoryCardLoadScriptNoBlock(std::uint32_t callback, std::uint32_t loadCheck) {
    AOM_MOD_HOOK(bootMemoryCardLoadScriptNoBlock, callback, loadCheck);
    int32_t* const mcScriptBusy = &mcLoadScriptBusy();
    if (*mcScriptBusy != 0)
        return;
    if (pauseLoadChosenAtTitle())
        loadWaitDone() = 1;
    else
        gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::gamecore::LoadWaitScript)),
                          nullptr, ::kernel::rootPtn, 0x1000, 0, 1,
                          ::kernel::ps2mem::ps2ptr<void>(cell::gamecore::strLoadWaitScript));
    mcLoadCheck() = loadCheck;
    *mcScriptBusy = 2;
    _SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_LOAD")), 0,
        reinterpret_cast<void*>(static_cast<uintptr_t>(callback)), nullptr, nullptr, nullptr);
    *mcScriptBusy = 0;
}

}  // namespace gamecore

#include "../save/gstat_save.h"
// === end transitional wrapper ===
