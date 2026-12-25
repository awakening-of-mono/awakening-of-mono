#pragma once

#include <cstdint>
#include "../../debug/debug_hooks_backend.h"          // aom_opflowWatchdog
#include "../../kernel/isys/xff_import_backend.h"     // resolveImport / rd32
#include "../../kernel/memory/ps2_memory.h"           // kernel::ps2mem — reserve() commits the
                                                      // globals window [0x40000000,0x40400000) that
                                                      // bgmAutoStart's slot array (0x402146B8) is in
#include "../../manager/effects/fs_effect_manager.h"  // manager::fsEffectManagerInit (MANAGER 0x4020D318)

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t frame, std::int32_t mode,
                             std::int32_t flags);  // 0x4013cd98

extern int getGameClearCnt();

namespace manager {
void setFadeColor(std::int32_t mode);
}
namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}
namespace manager {
inline void sheetMgrSetNoWaitMode(std::uint32_t mode);
}

namespace gamecore {

// _SCRSetupLWS — canonical gamecore:: port.
std::uint64_t _SCRSetupLWS(std::uint32_t p1, std::uint32_t p2, std::uint32_t p3, std::uint32_t p4, std::uint32_t p5);

// callees already ported elsewhere, declared here as gamecore:: for the ports below.
// (ReleaseGame/PauseGame are ported in release_game.h / game_pause.h at :: or gamecore::
//  scope; scrRun in scr_condition.h. They are in scope via st_opflow.h's include chain.)
extern void scrRun();  // 0x40187200

void bgmStop(void* bgmWork, std::int32_t* callback, float fadeTime);  // audio/bgm_play.h, 0x40130FA8

// Exact port of opflowStopPressStartBgm (RETAIL GAMECORE 0x4011DD20), unnamed FUN_4011dd20
// Name invented: not in the binary
// UPGRADED: mods -- opflowStopPressStartBgm is hookable
// The next-voice hook st_opflow gives the PRESS_START standby: it stops the BGM saved at 0x4022CCCC.
inline void opflowStopPressStartBgm() {
    AOM_MOD_HOOK(opflowStopPressStartBgm);
    bgmStop(::kernel::ps2mem::ps2ptr<void>(reinterpret_cast<std::uint32_t&>(buttonBgmPlay())), nullptr, 100.0f);
}

// Exact port of opflowBgmEndHook (RETAIL GAMECORE 0x4011DE50), unnamed FUN_4011de50
// Name invented: not in the binary
// UPGRADED: mods -- opflowBgmEndHook is hookable
// The next-voice hook st_opflow gives its bgmAutoStart: the hook argument is a flag the loop waits on.
inline std::int32_t opflowBgmEndHook(std::int32_t hookArg) {
    AOM_MOD_HOOK(opflowBgmEndHook, hookArg);
    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(hookArg)) = 1;
    return 1;
}

}  // namespace gamecore

#include "../camera/set_cam_finalizer_ready.h"
#include "../save/save_point_place_id.h"
#include "game_mode.h"
#include "../stage/pause_stage_boundary_manager.h"
#include "../audio/bgm_auto_start.h"
#include "../fade/fade_in_out.h"

#include "../boot/game_time_scale.h"
