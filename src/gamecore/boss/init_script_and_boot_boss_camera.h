#pragma once
#include "../gamecore_cells_scalar.h"

#include "../../kernel/math/ios_math_constants.h"
#include "boss_common_decls.h"

namespace gamecore {
inline void fadeIn(float speed, int wait, int releaseGame);  // fade/fade_in_out.h

// Exact port of initScriptAndBootBossCamera (RETAIL GAMECORE 0x40118BB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40115D20 -- omake select flag 25 (preview 26); a replay fades back in
// UPGRADED: mods -- initScriptAndBootBossCamera is hookable
inline void initScriptAndBootBossCamera() {
    AOM_MOD_HOOK(initScriptAndBootBossCamera);
    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ReleaseGame(1);
    reinterpret_cast<std::uint32_t&>(::vschedGameTimeExec()) = 1;  // vschedGameTimeExec
    ::manager::adpcmGamePause(0);
    ::kernel::sndSepPauseAll(0);
    pauseState() = 0;

    if (_omakeSelectFlagChk(25) != 0) {
        bossSubjectiveCameraLwsActive() = 1;
        ::begin_check_and_boot_boss_subjective_camera_lws_animation();
    } else {
        ::end_check_and_boot_boss_subjective_camera_lws_animation();
        bossSubjectiveCameraLwsActive() = 0;
    }
    if (gameflowStartMenuKaisou() != 0)                                                         // replay mode
        fadeIn(0x1.999998p-2f, 0, 0);                                                           // 0x3ECCCCCC
}
}  // namespace gamecore
