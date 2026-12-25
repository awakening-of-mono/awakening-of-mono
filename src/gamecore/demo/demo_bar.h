#pragma once
#include "../gamecore_cells_scalar.h"
#include "demo_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}

namespace gamecore {

// Exact port of getDemoBarSw (RETAIL GAMECORE 0x4010C498)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BBE8 -- the switch sits 8 past demoBarFadeValue (preview 4)
// UPGRADED: mods -- getDemoBarSw is hookable
inline void* getDemoBarSw() {
    AOM_MOD_HOOK(getDemoBarSw);
    return ::kernel::ps2mem::ps2ptr<void>(cell::gamecore::demoBarSw);
}

// Exact port of setDemoBar (RETAIL GAMECORE 0x4010C4A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BBF8 -- tail-calls setFadeParam with layer 24 instead of inlining it
// UPGRADED: mods -- setDemoBar is hookable
inline void setDemoBar(float target, float duration) {
    AOM_MOD_HOOK(setDemoBar, target, duration);
    if (target != 0.0f) {
        SetDefaultGameAnimeTimeScaleRatio(1.0f);
    } else {
        RestoreDefaultGameAnimeTimeScaleRatio();
    }
    float ratio = GetGameAnimeTimeScaleRatio();
    ChangeGameAnimeTimeScaleRatio(ratio, 0);
    setFadeParam(*demoBarFadeParam(), target, duration,
                 24);  // 4010c538 addiu a1,zero,24; j setFadeParam
}

// Exact port of getDemoBar (PREVIEW GAMECORE 0x4010BC98)
// UPGRADED: mods -- getDemoBar is hookable
inline bool getDemoBar() {
    AOM_MOD_HOOK(getDemoBar);
    return checkFadeParam(*demoBarFadeParam());
}

// Exact port of getDemoBarFade (PREVIEW GAMECORE 0x4010BCB8)
// UPGRADED: mods -- getDemoBarFade is hookable
inline float getDemoBarFade() {
    AOM_MOD_HOOK(getDemoBarFade);
    return 1.0f - demoBarFadeValue();  // 4010bcc4/cc
}

}  // namespace gamecore
