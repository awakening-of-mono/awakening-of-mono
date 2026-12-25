#pragma once

#include "script_tasks_boss_decls.h"
#include "../../boss/boss_status_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {
// Exact port of rootscripttest (RETAIL GAMECORE 0x401957E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40188320 -- boss row object ref at +0xE8 (preview +0xB0); the per-frame updateBossCloudMarker call is gone
// UPGRADED: mods -- rootscripttest is hookable
inline void rootscripttest() {
    AOM_MOD_HOOK(rootscripttest);
    ::kernel::isysGetThisSubThread();  // 401957f4
    do {
        intptr_t activeBoss = ::gamecore::bossStatGetActiveBoss();  // 40195800
        ::gamecore::BossStatus* const activeBossObj = reinterpret_cast<::gamecore::BossStatus*>(activeBoss);
        if (activeBoss != 0 && g_bossRootScriptGate != 0 && ::gamecore::bossStatBootChk() >= 0) {
            intptr_t gobj = gStatGetGObjAdrs(activeBossObj->gameObjRef);  // 40195834 / 38
            if (reinterpret_cast<::gamecore::GameObject*>(gobj)->loadedObj != 0) {  // 4019583c / 40
                g_bossRootScriptGate = 0;                                 // 40195844
            }
        }
        ::gamecore::scrRun();  // 40195848
    } while (true);
}

}  // namespace gamecore
