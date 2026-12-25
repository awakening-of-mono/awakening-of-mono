#pragma once
#include <cstdint>
#include <cstdlib>
#include <SDL.h>
#include "../debug_hooks_backend.h"

namespace gamecore {
inline void bootMemoryCardSaveScriptNoBlock(void* savePoint);
inline void mc_save_scr_begin(uintptr_t saverObj);
}
namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
}

namespace aom::dbg {

inline void mcSaveHarnessTick(std::uint32_t padTick) {
#if AOM_DEBUG_TOOLS
    auto envTick = [](const char* name) {
        const char* e = std::getenv(name);
        return e ? std::atol(e) : -1L;
    };
    static const long at = envTick("AOM_MC_SAVE_AT");
    static const long checkAt = envTick("AOM_MC_SAVE_CHECK_AT");
    static bool fired = false, checkFired = false;
    if (at >= 0 && !fired && padTick >= static_cast<std::uint32_t>(at)) {
        fired = true;
        SDL_Log("[mc-harness] tick %u: bootMemoryCardSaveScriptNoBlock(0)", padTick);
        // Play time 0 cannot come from play, since a save needs a shrine.
        if (vschedGameTime() == 0)  // vschedGameTime
            SDL_Log("[mc-harness] WARNING: play time is 0 -- this save's /--:--:-- draw reads past the glyph list "
                    "and can crash the save and load screens; open the menu after New Game");
        ::gamecore::bootMemoryCardSaveScriptNoBlock(nullptr);
    }
    // One look at its tick: polling on would open the save wherever the route reaches a check object next,
    // inside New Game's OP2 when the title is held.
    if (checkAt >= 0 && !checkFired && padTick >= static_cast<std::uint32_t>(checkAt)) {
        checkFired = true;
        std::int32_t check = 0, n = 0, last = 0;
        for (std::int32_t o = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)));
             o != 0; o = ::kernel::isysGroupForNext(o)) {
            ++n;
            last = o;
            if (reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(o)))[8] ==
                0x16) {
                check = o;
                break;
            }
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
        if (check == 0)
            SDL_Log("[mc-harness] tick %u: no check object among %d in group 0x40209228", padTick, n);
        else {
            SDL_Log("[mc-harness] tick %u: mc_save_scr_begin(check obj 0x%08x)", padTick, static_cast<unsigned>(check));
            ::gamecore::mc_save_scr_begin(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(check)));
        }
    }
#else
    (void)padTick;
#endif
}

}  // namespace aom::dbg
