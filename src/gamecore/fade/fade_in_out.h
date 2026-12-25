#pragma once

#include <cstdint>
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "fade_cells.h"
#include "../../manager/effects/fs_effect_manager.h"

inline int32_t is_playing_lws_movie_now_game_camera(void* cameraman);  // camera/game_camera.h
namespace kernel::platform {
inline bool terrainRadiusOn();
inline bool terrainLoadHolds(bool fadingIn);
}

namespace gamecore {

// Exact port of setDefaultFsEffect (PREVIEW GAMECORE 0x40111B58)
// UPGRADED: mods -- setDefaultFsEffect is hookable
inline void setDefaultFsEffect() {
    AOM_MOD_HOOK(setDefaultFsEffect);
    ::manager::fsEffectManagerInit();  // j-target reloc name='fsEffectManagerInit' (0x4020D318)
}

inline void setFadeValue(float value);  // fade/fade.h
extern void ReleaseGame(int bits);      // 0x4010b598 (release_game.h / game_pause.h)
extern void PauseGame(int bits);        // 0x4010b4d0 (game_pause.h)

// aom_opflowWatchdog (the wait-loop counter / verification break) is a global-namespace hook of
// src/debug/debug_hooks_backend.h.

// Exact port of fadeIn (RETAIL GAMECORE 0x40113F38):  a0=wait, a1=releaseGame, f12=speed
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112160 -- a zero speed sets the fade value to 0 at once
// UPGRADED: mods -- fadeIn is hookable
// UNRECOVERABLE: the ORDER of the float and the two ints in the C++ signature.  PS2 EABI draws
// GPR and FP argument registers from independent pools, so `(float, int, int)`, `(int, float,
// int)` and `(int, int, float)` all compile to these byte-identical 36 words -- the binary cannot
// decide it.  THE CHOICE: `(float speed, int wait, int releaseGame)`, unchanged by this fix.
// Tie-breaker: link/canonical_decls.h:79 pins the tree's canonical fadeIn to THIS preview address
// with this order, and the sibling fadeOut below and fade/fade.h:838's fadeWhiteOut make the same
// choice for the same reason.  What IS recovered from the binary, and is NOT a choice: there are
// exactly THREE arguments -- a0 (-> s0, tested at 0x401121B4), a1 (tested at 0x40112198) and f12
// (stored at 0x40112194).
// =====================================================================================
inline void fadeIn(float speed, int wait, int releaseGame) {
    AOM_MOD_HOOK(fadeIn, speed, wait, releaseGame);
    if (speed == 0.0f) {
        setFadeValue(0.0f);  // 0x40113F74 tail
        return;
    }
    fadeStatBits() = kFadeStatInStart;  // 40112190 statBits
    fadeDuration() = speed;             // 40112194 speed
    fadeState() = 200u;                 // 4011219c state
    if (releaseGame != 0)
        ReleaseGame(1);  // 40112198 / 401121a0
    // 401121a8/401121b0: the WORD AT ScrIntrDef_SCREEN_FADEIN (sect=0 DATA import) = the record pointer.
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEIN");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);  // 401121ac
    }
    if (wait != 0) {  // 401121b4
        // The fade-state word is driven to 0 by the per-frame fade TICK (fadeTickProc below).
        // The verification watchdog is inert unless AOM_OPFLOW_WATCHDOG is set, so the default
        // path is the faithful unbounded spin.
        unsigned long wd = 0;
        while (fadeState() != 0) {
            ::gamecore::scrRun();  // 401121c8
            if (::aom_opflowWatchdog("fadeIn(g_fadeState)", wd))
                break;
        }
    }
}

// Exact port of fadeOut (RETAIL GAMECORE 0x40114000):
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401121F0 -- a zero duration sets the fade value to the max (0x4022C9FC)
// UPGRADED: mods -- fadeOut is hookable
// UNRECOVERABLE: the ORDER of the float and the two ints in the C++ signature.  PS2 EABI draws
// GPR and FP argument registers from independent pools, so `(float, int, int)`, `(int, float,
// int)` and `(int, int, float)` all compile to these byte-identical 54 words -- the binary
// cannot decide it.  THE CHOICE: `(float duration, int wait, int releaseGame)`, IDENTICAL to the
// choice fade/fade.h:824 records for the byte-identical fadeWhiteOut.  Tie-breaker: that is what
// every declaration of this name in the tree already spells -- and link/canonical_decls.h pins the sibling fadeIn to the
// PREVIEW address with the same order.  What IS recovered from the binary, and is NOT a choice:
// there are exactly THREE arguments -- a0 (-> s0, tested at 0x40112250), a1 (-> s3, tested at
// 0x4011227C) and f12 (-> f20, stored at 0x40112244).
// =====================================================================================
inline void fadeOut(float duration, int wait, int releaseGame) {
    AOM_MOD_HOOK(fadeOut, duration, wait, releaseGame);
    // 0x40112220 `mov.s f20,f12` in the setFadeColor jal's DELAY SLOT: f20 = the incoming
    // duration, kept across the call because f20 is callee-saved.  Faithful, not flat.
    const float f20 = duration;
    ::manager::setFadeColor(0);  // a0=0 -> black
    if (f20 == 0.0f) {
        setFadeValue(fadeMaxValue());  // 0x40114060 tail
        return;
    }
    fadeStatBits() = 1u;   // 40112240 statBits
    fadeDuration() = f20;  // 40112244 duration
    fadeState() = 100u;    // 4011224c state
    // 40112224/4011222c: the WORD AT ScrIntrDef_SCREEN_FADEOUT (sect=0 DATA import) = the record pointer.
    {
        const std::uint32_t imp = ::kernel::xff_import::resolveImport("ScrIntrDef_SCREEN_FADEOUT");
        ::manager::scriptIntrSignal(imp != 0 ? ::kernel::xff_import::rd32(imp) : 0u);  // 40112248
    }
    if (wait != 0) {  // 40112250 beql
        // The fade-state word is driven to 0 by the per-frame fade TICK (fadeTickProc below).
        // The verification watchdog is inert unless AOM_OPFLOW_WATCHDOG is set, so the default
        // path is the faithful unbounded spin.
        unsigned long wd = 0;
        while (fadeState() != 0) {
            ::gamecore::scrRun();  // 40112268
            if (::aom_opflowWatchdog("fadeOut(g_fadeState)", wd))
                break;
        }
        if (releaseGame != 0)
            PauseGame(1);  // 4011227c / 4011229c tail
    }
}

inline void* get_main_cameraman();                  // camera/cameraman_manager.h
inline void setFade(float target, float duration);  // fade/fade.h
inline std::int32_t getFade();                      // fade/fade.h

// Exact port of fadeTickProc (RETAIL GAMECORE 0x40113CF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111F28 -- a fade-out targets the fade max 0x4022C9FC, not 1.0
// UPGRADED: terrain_far -- while terrain_far or terrain_detail is above 0 a fade-in outside a camera movie starts once the stream around Wander has settled (terrainLoadHolds)
// UPGRADED: mods -- fadeTickProc is hookable
inline void fadeTickProc() {
    AOM_MOD_HOOK(fadeTickProc);
    auto state = &fadeState();
    auto statBits = &fadeStatBits();
    auto duration = &fadeDuration();

    const std::uint32_t s = *state;
    if (::kernel::platform::terrainLoadHolds(s == 200u && ::kernel::platform::terrainRadiusOn() &&
                                             ::is_playing_lws_movie_now_game_camera(get_main_cameraman()) == 0))
        return;
    if (s != 101u) {
        if (s >= 102u) {
            if (s == 200u) {
                setFade(0.0f, *duration);
                *state = *state + 1u;
            } else if (s != 201u) {
                return;
            }
            if (getFade() != 0)
                return;
            *state = 0u;
            *statBits = *statBits | kFadeStatInDone;
            ::manager::sheetMgrSetNoWaitMode(0u);
            return;
        }
        if (s == 0u)
            return;
        if (s != 100u)
            return;
        setFade(fadeMaxValue(), *duration);  // 40113d58
        *state = *state + 1u;
        ::manager::sheetMgrSetNoWaitMode(1u);
    }
    if (getFade() != 0)
        return;
    *state = 0u;
    *statBits = *statBits | kFadeStatOutDone;
}

}  // namespace gamecore
