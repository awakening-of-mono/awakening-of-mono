#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../demo/scr_event_demo_manager_struct.h"

namespace gamecore {

void bgmStop(void* bgmWork, int32_t* callback, float fadeTime);

inline void gameflowBossEyeCameraDisable(int32_t enable);  // gameflow/gameflow_controls.h

inline void _gameFlagCls(uint32_t id);
inline void bgmStop(void* bgmWork, int32_t* callback, float fadeTime);
inline void gameflowSetPauseEnable(int enable);
// Exact port of searchAndNotify (RETAIL GAMECORE 0x40221F60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF178 -- 0x58-byte slots; undoes the eye-camera and pause gates; no LWS restart
// UPGRADED: mods -- searchAndNotify is hookable
inline void searchAndNotify(uint32_t handle) {
    AOM_MOD_HOOK(searchAndNotify, handle);
    ScrEventDemoManager* entry = eventDemoSlots();
    for (int32_t i = 0; i < 2; ++i, ++entry) {
        if (handle != static_cast<uint32_t>(entry->scriptObj))
            continue;

        const int32_t eyeCamera = entry->eyeCameraDisabled;
        entry->managerDeleted = 1;  // the beq's delay slot
        if (eyeCamera != 0)
            gameflowBossEyeCameraDisable(0);
        if ((entry->gateFlags & 1) != 0)
            gameflowSetPauseEnable(1);
        const int32_t flagId = entry->activeFlagId;
        if (flagId != 0)
            _gameFlagCls(static_cast<uint32_t>(flagId));
        const int32_t bgmWork = entry->bgmWork;
        if (bgmWork != 0)
            bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgmWork))), nullptr, 100.0f);
        entry->scriptObj = 0;  // the jal's delay slot
        ::manager::flushScriptObjImmediate(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(handle)));
        return;
    }
}

}  // namespace gamecore
