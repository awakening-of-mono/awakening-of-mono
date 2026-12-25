#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Host glue for the e3demo DBGCORE MCMENU "MemoCardRead" (0x4658). Retail only has the load menu at the
// title, so the read takes the title's own Load route, title_loadfile (RETAIL GAMECORE 0x401CA128): its end
// callback 0x401CA3D8 raises ScrIntrDef_GAME_LOADSTART on a good load, which st_opflow hands to st_gameflow.
// DBGCORE's own callback (0x4948, Checkpoint load) has no consumer on the title.

#include <cstdint>
#include <SDL.h>
#include "../kernel/isys/strhash_resolve.h"  // xff2sym::resolveExternal / MakeStrHashValue
#include "../kernel/memory/ps2_memory.h"     // ps2mem::ps2ptr

namespace gamecore {
inline void title_loadfile();  // RETAIL 0x401CA128, ui/title_menu_items.h
}

namespace aom::dbg {

// The load menu's sprite definition is only resolvable at the title, where its module is loaded.
inline bool mcReadOnTitle() {
    std::uint32_t addr = 0;
    return ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("ScriptSpriteMenuObjDef_SPRITE_LOAD"), addr);
}

// 0x4022DC5C: the title's load-busy cell, set while a load menu from title_loadfile is open.
inline bool mcReadTitleLoadOpen() {
    return titleLoadBusy() != 0;
}

inline bool mcReadAvailable() {
    return mcReadOnTitle() && !mcReadTitleLoadOpen();
}

inline void mcReadStart() {
    const bool ok = mcReadAvailable();
    SDL_Log("[mc-read] title_loadfile (available=%d)", ok ? 1 : 0);
    if (ok)
        ::gamecore::title_loadfile();
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
