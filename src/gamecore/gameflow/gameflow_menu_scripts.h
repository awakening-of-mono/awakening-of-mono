#pragma once
#include "../../kernel/platform/display_adapt_backend.h"
void graphFrameBufferReInitializeRequest(int param);  // MANAGER retail 0x40214A48
#include "gameflow_decls.h"
#include "gameflow_state.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {

// Exact port of gameflowGameOver (RETAIL GAMECORE 0x40118A30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40115DA8 -- the state selector is .bss +0xD50 (preview +0xC70)
// UPGRADED: mods -- gameflowGameOver is hookable
inline void gameflowGameOver() {
    AOM_MOD_HOOK(gameflowGameOver);
    ::gameflowState() = kGameflowGameOver;
}

// The load-wait, boot-select and player-sprite cells below are RETAIL GAMECORE .data (sect 5,
// base 0x4022C290). In the preview image those addresses are .bss (0x4020FA00..0x40230F58), so
// these retail-only bodies must not run against a preview image.

// Exact port of LoadWaitCancel (RETAIL GAMECORE 0x401D1B48)
// UPGRADED: mods -- LoadWaitCancel is hookable
//   Sets cancel flag to parameter value and clears idle flag
inline void LoadWaitCancel(int32_t cancelValue) {
    AOM_MOD_HOOK(LoadWaitCancel, cancelValue);
    loadWaitCancel() = cancelValue;  // 401d1b50
    loadWaitIdle() = 0;              // 401d1b58
}

// Exact port of LoadWaitScript (RETAIL GAMECORE 0x401D1B60)
// UPGRADED: mods -- LoadWaitScript is hookable
//   Waits for load to complete with script VM integration.
//   Sets idle flag, runs script VM, then loops waiting for flag clear.
inline void LoadWaitScript() {
    AOM_MOD_HOOK(LoadWaitScript);
    int32_t loadState = static_cast<int32_t>(::kernel::xff_import::rd32(
        ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_MAP_SMOKE_REND_LAYOUT")));

    int32_t* const idleFlag = &loadWaitIdle();
    uint32_t* const doneFlag = &loadWaitDone();
    int32_t* const cancelFlag = &loadWaitCancel();

    *idleFlag = 1;  // 401d1b90

    *doneFlag = 0;  // 0x401D1BAC (delay slot) sw zero,0(s0)

    _SCRStartSpriteMenuAnim(loadState, 0, nullptr, doneFlag, idleFlag, cancelFlag);

    while (*doneFlag == 0) {   // 0x401D1BB0 lw v0,0(s0); 0x401D1BB4 bne v0,zero
        ::gamecore::scrRun();  // Frame update
    }
}

// Exact port of bootSelectDisplayMode (RETAIL GAMECORE 0x40141750)
// UPGRADED: no_50hz -- no 50/60 Hz screen: the callback's confirm with displaymode 0
// UPGRADED: mods -- bootSelectDisplayMode is hookable
inline void bootSelectDisplayMode() {
    AOM_MOD_HOOK(bootSelectDisplayMode);
    if (!::kernel::platform::DisplayAdaptBackend::showRefreshScreens()) {
        // A confirm of its callback 0x40140F70 (0x401410F0..0x40141154): displaymode, then the frame
        // buffer re-initialised through setAspect.
        ::kernel::platform::getKernelPlatform().vintr.displayMode =
            ::kernel::platform::DisplayAdaptBackend::kDisplayMode;
        ::graphFrameBufferReInitializeRequest(
            static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect)));
        return;
    }
    int32_t bootParam = static_cast<int32_t>(::kernel::xff_import::rd32(
        ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_CHOOSE_NTSC_PAL_LAYOUT")));

    int32_t* const displayModeFlag = &bootDisplayModeFlag();
    *displayModeFlag = 1;  // sw v0,0(s0) with v0=1

    // `nullptr` for the four 32-bit slot args (a2/a3/t0/t1, all `daddu rX,zero,zero`): a literal
    // `0` is viable for the three bodyless all-integer declarations of this name that are also in
    // scope, and one of them wins overload resolution against the real definition.
    _SCRStartSpriteMenuAnim(bootParam, 0, nullptr, nullptr, nullptr, nullptr);  // j 0x401bb368, t1=0

    while (*displayModeFlag != 0) {  // lw v0,0(s0); bne v0,zero,loop
        ::gamecore::scrRun();        // Frame update / yield
    }
}

// Exact port of StartEndTelop (RETAIL GAMECORE 0x40151010)
// UPGRADED: mods -- StartEndTelop is hookable
inline void StartEndTelop(float duration) {
    AOM_MOD_HOOK(StartEndTelop, duration);
    int32_t bootParam = static_cast<int32_t>(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_END_TELOP")));

    // sp+0 / sp+4 travel through _SCRStartSpriteMenuAnim's work block as 4-byte words and sp+0 is
    // polled across the yields, so they are a low-4GB arena block, one per call (the arena has no free).
    int32_t* const stackBuf = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));
    stackBuf[0] = 0;                                       // sw zero,0(sp)
    reinterpret_cast<float*>(&stackBuf[1])[0] = duration;  // swc1 f12,4(sp)

    _SCRStartSpriteMenuAnim(bootParam, 0, nullptr, &stackBuf[0], nullptr, &stackBuf[1]);

    while (stackBuf[0] == 0) {  // lw v0,0(sp); beq v0,zero,loop
        ::gamecore::scrRun();   // Frame update / yield
    }
}

// Exact port of isInLoadWait (RETAIL GAMECORE 0x401D1B38)
// UPGRADED: mods -- isInLoadWait is hookable
// Returns 1 if load-wait flag at 0x4022E098 is zero (not waiting).
inline int32_t isInLoadWait() {
    AOM_MOD_HOOK(isInLoadWait);
    return (loadWaitDone() == 0) ? 1 : 0;
}

// Exact port of PauseMapStart (RETAIL GAMECORE 0x401D1AD0)
// UPGRADED: mods -- PauseMapStart is hookable
//   Starts pause map display via script VM.
inline void PauseMapStart(void* param) {
    AOM_MOD_HOOK(PauseMapStart, param);
    int32_t loadState = static_cast<int32_t>(::kernel::xff_import::rd32(
        ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_MAP_SMOKE_REND_LAYOUT")));
    _SCRStartSpriteMenuAnim(loadState, 0, nullptr, param, nullptr, nullptr);
}

// Exact port of PlayerSprStatusBegin (RETAIL GAMECORE 0x401BF790)
// UPGRADED: mods -- PlayerSprStatusBegin is hookable
//   Initializes player sprite status display via script VM.
inline void PlayerSprStatusBegin() {
    AOM_MOD_HOOK(PlayerSprStatusBegin);
    int32_t* const statusFlag = &playerSprStatusActive();
    if (*statusFlag != 0) {
        return;  // Already active
    }

    // Set flag
    *statusFlag = 1;

    _SCRStartSpriteAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteObjDef_SPRITE_WEAPON_SIGHT")), 0,
        nullptr, nullptr, statusFlag, nullptr);
    _SCRStartSpriteAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteObjDef_SPRITE_WEAPON")), 0, nullptr,
        nullptr, statusFlag, nullptr);
    _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                "ScriptSpriteMenuObjDef_SPRITE_PLAYER_LIFE_LAYOUT")),
                            0, nullptr, nullptr, statusFlag, nullptr);
}

// Exact port of PlayerSprStatusEnd (RETAIL GAMECORE 0x401BF830)
// UPGRADED: mods -- PlayerSprStatusEnd is hookable
//   Clears player sprite status display flag
inline void PlayerSprStatusEnd() {
    AOM_MOD_HOOK(PlayerSprStatusEnd);
    playerSprStatusActive() = 0;  // 401bf838
}

// Exact port of getOptionDataAdrsAndSize (RETAIL GAMECORE 0x401160F0)
// UPGRADED: mods -- getOptionDataAdrsAndSize is hookable
inline void* getOptionDataAdrsAndSize(int32_t* outSize) {
    AOM_MOD_HOOK(getOptionDataAdrsAndSize, outSize);
    *outSize = 136;                                        // Option data structure is 136 bytes
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::optionFlags));
}
}  // namespace gamecore
