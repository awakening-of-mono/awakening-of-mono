#pragma once
#include "gameflow_decls.h"

namespace gamecore {

// Exact port of gameflowBossEyeCameraDisable (RETAIL GAMECORE 0x401185B8)
// UPGRADED: mods -- gameflowBossEyeCameraDisable is hookable
inline void gameflowBossEyeCameraDisable(int32_t enable) {
    AOM_MOD_HOOK(gameflowBossEyeCameraDisable, enable);
    int32_t* const disableCount = &bossEyeCameraDisableCount();
    if (enable == 1) {
        ++*disableCount;
    } else {
        --*disableCount;
    }

    if (*disableCount < 0) {
        *disableCount = 0;
    }
}

// Forward declarations for horse change functions
void omakeGetAndSelectCls(int32_t stageId);  // 0x40114928 — omake selection
void gStatOmakeSave();                       // 0x40119998 — save omake state

// Exact port of gameflowSetCaptionPause (RETAIL GAMECORE 0x401189C8)
// UPGRADED: mods -- gameflowSetCaptionPause is hookable
inline void gameflowSetCaptionPause(int32_t enable) {
    AOM_MOD_HOOK(gameflowSetCaptionPause, enable);
    int32_t* const captionPauseCount = &::captionPauseCount();
    int32_t oldCount = *captionPauseCount;

    // XOR with 1 inverts enable flag
    int32_t invertedEnable = enable ^ 1;

    // Compute new count: +1 if invertedEnable==0, -1 otherwise
    int32_t newCount = oldCount + 1;
    if (invertedEnable != 0) {
        newCount = oldCount - 1;
    }

    *captionPauseCount = newCount;

    // If old count was positive and new count is zero, disable caption pause
    if (oldCount > 0 && newCount == 0) {
        SetCaptionPauseFlag(0);
        return;
    }

    // If old count was zero and new count is positive, enable caption pause
    if (oldCount == 0 && newCount > 0) {
        SetCaptionPauseFlag(1);
        return;
    }
}

// Exact port of controllerAlertDisable (RETAIL GAMECORE 0x40144068)
// UPGRADED: mods -- controllerAlertDisable is hookable
inline void controllerAlertDisable(int32_t enable) {
    AOM_MOD_HOOK(controllerAlertDisable, enable);
    int32_t* const disableCount = &controllerAlertDisableCount();
    if (enable == 1) {
        ++*disableCount;
    } else {
        --*disableCount;
    }

    if (*disableCount < 0) {
        *disableCount = 0;
    }
}
}  // namespace gamecore
