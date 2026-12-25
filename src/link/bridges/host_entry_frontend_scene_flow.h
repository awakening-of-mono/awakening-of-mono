#pragma once
#include "../../gamecore/boot/initgcchartest/initgcchartest_decls.h"

namespace gamecore {

extern void st_opflow(void (*onReady)(), std::int32_t* outResult);
extern void st_mcBootChk(std::uint32_t* outComplete);
extern void demo_op1();
extern void scrRun();
extern void demo_title();
extern void demo_end2();  // 0x4014A280 full port
extern void bootmccheck(int* work);
extern void bootscelogo(int* work);
inline void progressive_check_script(void* work);  // gamecore/boot/boot_scripts.h

[[noreturn]] inline void scriptMainThreadEntry();

// st_activedemo, resolveHostThreadEntry's case; body in gamecore/demo/st_activedemo.h.
void aom_hostEntry_st_activedemo(void* work);  // gamecore/demo/st_activedemo.h

void aom_hostEntry_cameraOrientTask(void* work);  // gamecore/demo/camera_orient_task.h

void aom_hostEntry_chooseLangScript(void* work);  // gamecore/boot/boot_scripts.h

void aom_hostEntry_arrowManagerInit(void* work);  // gamecore/demo/arrow_manager.h
void aom_hostEntry_st_boss_status(void* work);    // gamecore/boss/boss_stage_init.h
void aom_hostEntry_st_boss_dead(void* work);      // gamecore/gameflow/boss_flow.h (gamecore_active.h tail)
void aom_hostEntry_demo_battle(void* work);       // gamecore/demo/demo_battle.h
void aom_hostEntry_rootscripttest(void* work);    // gamecore/script/script_tasks/rootscripttest.h
// aom_hostEntry_scrDemoManager -- the demo-manager fiber 0x401FE8D8 createScrDemoManager spawns.
// Defined beside scrDemoManagerFiber in gamecore/demo/demo_manager_movie_skip.h.
void aom_hostEntry_scrDemoManager(void* work);
// The event-demo manager fiber createScrEventDemoManager spawns, and its caption child. Defined beside
// scrEventDemoManagerBody (demo/demo_manager.h) and waitSheetAndShowCaption (motion/motion_list_load_request.h).
void aom_hostEntry_scrEventDemoManager(void* work);
void aom_hostEntry_waitSheetAndShowCaption(void* work);

inline void hostEntry_demo_end2(void*) {
    demo_end2();
}
inline void demo_end();  // demo/demo_end.h
inline void hostEntry_demo_end(void*) {
    demo_end();
}
inline void demo_last_battle1();  // demo/demo_end.h
inline void hostEntry_demo_last_battle1(void*) {
    demo_last_battle1();
}
inline void demo_end3();  // demo/demo_end.h
inline void hostEntry_demo_end3(void*) {
    demo_end3();
}

inline void aom_hostEntry_st_opflow(void* work) {
    (void)work;
    std::int32_t outResult = 0;
    st_opflow(nullptr, &outResult);  // a0 = no boot-path callback; a1 = out int*
}

inline void aom_hostEntry_st_mcBootChk(void* work) {
    if (true /*AOM_FRONTEND: always*/) {
        static bool once = false;
        if (!once) {
            once = true;
            SDL_Log("[AOM_FRONTEND] st_mcBootChk fiber DISPATCHED (the REAL MC-poll companion; polls "
                    "mcGetInfo on both slots -> writes the outcome to g_bootMcState = 0x40209DE4); "
                    "outComplete cell = %p",
                    work);
        }
    }
    st_mcBootChk(static_cast<std::uint32_t*>(work));
}

inline void aom_hostEntry_st_opflow_child(void* work) {
    (void)work;
    scriptMainThreadEntry();
}

// aom_hostEntry_demo_op1 -- host trampoline for demo_op1 (0x40165530), the coroutine DEMO_OP1's
// type-94 def names.  createThread runs `void(*)(void*)`; demo_op1 takes no args (its ctx is the
// fiber psObj, fetched via isysGetThisSubThread).
inline void aom_hostEntry_demo_op1(void* /*work*/) {
    demo_op1();
    // Returns to the sub-thread trampoline (0x4001C24C, fiberEntryProc); the thread is finished.
}

// aom_hostEntry_demo_op2 -- host trampoline for demo_op2 (0x40166010), the coroutine
// DEMO_OP2_STARTER's type-94 def names.
inline void aom_hostEntry_demo_op2(void* /*work*/) {
    ::aom::dbg::cutsceneTurboEndAtOp2();
    demo_op2();
}

// aom_hostEntry_demo_title -- host trampoline for demo_title (0x401b1490), the coroutine
// DEMO_TITLE's type-94 def names.
inline void aom_hostEntry_demo_title(void* /*work*/) {
    demo_title();
    // Returns to the sub-thread trampoline (0x4001C24C, fiberEntryProc); the thread is finished.
}

inline std::int32_t hostSubThreadEntryArg();  // host_entry_stage_script_objs.h

inline void aom_hostEntry_bootmccheck(void*) {
    if (true /*AOM_FRONTEND: always*/) {
        static bool once = false;
        if (!once) {
            once = true;
            SDL_Log("[AOM_FRONTEND] bootmccheck fiber DISPATCHED (host scheduler resumes it per-frame, "
                    "same path as nico_playerstart)");
        }
    }
    bootmccheck(
        reinterpret_cast<int*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// _SCRStartSpriteMenuAnim's host bookkeeping: the coroutine fiber gets the 16-byte work block
// as its a0.
void aom_spriteMenuAnimHostBind(std::uint8_t* menuObj, std::uint32_t* work) {
    auto& th = ::kernel::platform::getKernelPlatform().threading;
    const int fid = th.findSubThread(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(menuObj))));
    if (fid > 0)
        th.threads[fid].work = work;
}

inline void aom_hostEntry_bootscelogo(void*) {
    if (true /*AOM_FRONTEND: always*/) {
        static bool once = false;
        if (!once) {
            once = true;
            SDL_Log("[AOM_FRONTEND] bootscelogo fiber DISPATCHED (host scheduler resumes it per-frame)");
        }
    }
    // a0 = the coroutine's WORK BLOCK (same as bootmccheck); object via isysGetThisSubThread().
    bootscelogo(
        reinterpret_cast<int*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void aom_hostEntry_progressive_check_script(void*) {
    progressive_check_script(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void aom_hostEntry_titlemenu(void*) {
    if (true /*AOM_FRONTEND: always*/) {
        static bool once = false;
        if (!once) {
            once = true;
            SDL_Log("[AOM_FRONTEND] titlemenu fiber DISPATCHED (host scheduler resumes it per-frame, "
                    "same path as bootmccheck/nico_playerstart)");
        }
    }
    titlemenu(static_cast<std::uint64_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg())));
    // Returns to the sub-thread trampoline (0x4001C24C, fiberEntryProc); the thread is finished.
}

// 0x401607A0 memoryCardLoadScript -- the SPRITE_LOAD def's coroutine, started by
// bootMemoryCardLoadScriptNoBlock through _SCRStartSpriteMenuAnim; a0 is that call's work block,
// the same lane titlemenu takes.  Body: ui/memory_card_load_script.h, later in this TU.
inline void memoryCardLoadScript(void* work);
inline void hostEntry_memoryCardLoadScript(void*) {
    memoryCardLoadScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x40168760 optionMenuScript -- the SPRITE_OPTION def's coroutine, started by OptionMenuStart
// through _SCRStartSpriteMenuAnim; a0 is that call's work block. Body: ui/option.h.
inline void optionMenuScript(void* menuWork);
inline void hostEntry_optionMenuScript(void*) {
    optionMenuScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// RETAIL 0x40173970 pauseMenuScript -- the SPRITE_PAUSE def's coroutine, started by PauseMenuStart through
// _SCRStartSpriteMenuAnim; a0 is that call's work block. Body: ui/pause_menu.h.
inline void pauseMenuScript(void* param);
inline void hostEntry_pauseMenuScript(void*) {
    pauseMenuScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// RETAIL 0x40143A88 lwsIgnorePauseScript -- the script of every _SCRSetupLWSIgnorePause* sequence; reads no a0.
// Body: script/scr_chara.h.
inline void lwsIgnorePauseScript();
inline void hostEntry_lwsIgnorePauseScript(void*) {
    lwsIgnorePauseScript();
}

// RETAIL 0x40116108 st_menupause / 0x40118BB0 initScriptAndBootBossCamera -- the ScrIntrDef MENU_PAUSE and
// MENU_CONTINUE handlers; scriptIntrSignal spawns them, no a0 read.
inline void st_menupause();  // ui/pause_menu.h
inline void initScriptAndBootBossCamera();
inline void hostEntry_st_menupause(void*) {
    st_menupause();
}
inline void hostEntry_initScriptAndBootBossCamera(void*) {
    initScriptAndBootBossCamera();
}
// RETAIL 0x40126198 runFadeTransitionLoop -- StaffRollStart's script object; a0 is the font mop it
// passes to createScriptObj. Body: gameflow/staff_roll_start.h (global scope).
}  // namespace gamecore
inline void runFadeTransitionLoop(std::uint32_t mop);
namespace gamecore {
inline void hostEntry_runFadeTransitionLoop(void*) {
    ::runFadeTransitionLoop(static_cast<std::uint32_t>(hostSubThreadEntryArg()));
}
// 0x40115DA8 gameflowGameOver -- the ScrIntrDef GAME_OVER handler (.data 0x402095DC); no a0 read.
// Body: gameflow/gameflow_menu_scripts.h.
inline void gameflowGameOver();
inline void hostEntry_gameflowGameOver(void*) {
    gameflowGameOver();
}
// 0x4014E728 gameover -- the SPRITE_GAME_OVER_LAYOUT def's coroutine, started by
// startSpriteMenuAnimAndWait through _SCRStartSpriteMenuAnim; a0 is that call's work block.
// Body: gameflow/gameover.h.
inline void gameover(std::uint64_t taskData);
inline void hostEntry_gameover(void*) {
    gameover(static_cast<std::uint64_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg())));
}
// RETAIL 0x401D19F8 st_pausemenu_load_omake_chara -- the pause map's reload task (pauseMapInputStateMachine
// state 3 spawns it through gcCreateScriptObj); a0 is the done cell. Body: omake/omake_menu.h.
inline void st_pausemenu_load_omake_chara(int* reloadDone);
inline void hostEntry_st_pausemenu_load_omake_chara(void*) {
    st_pausemenu_load_omake_chara(
        reinterpret_cast<int*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// RETAIL 0x401D1A50 mapScript -- the SPRITE_MAP_SMOKE_REND_LAYOUT def's coroutine (the pause map, or the
// load-wait map), started by execPause / PauseMapStart / LoadWaitScript through _SCRStartSpriteMenuAnim; a0 is
// that call's work block. Body: ui/map_menu.h.
inline void mapScript(void* scriptWork);
inline void hostEntry_mapScript(void*) {
    mapScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x4015E728 memoryCardSaveScript -- the SPRITE_SAVE def's coroutine, started by
// bootMemoryCardSaveScript[NoBlock] through _SCRStartSpriteMenuAnim; a0 is that call's work block.
// Body: ui/memory_card_save_script.h, later in this TU.
inline void memoryCardSaveScript(void* work);
inline void hostEntry_memoryCardSaveScript(void*) {
    memoryCardSaveScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401AF7C0 timeAttackInScript -- the SPRITE_TIME_ATTACK_IN def's coroutine, started by
// timeAttackInScriptBegin through _SCRStartSpriteMenuAnim; a0 is that call's work block.
// Body: ui/time_attack_scripts.h.
inline void timeAttackInScript(void* work);
inline void hostEntry_timeAttackInScript(void*) {
    timeAttackInScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401B0370 timeAttackTimeScript -- the SPRITE_TIME_ATTACK_TIME def's coroutine (the fight timer),
// started by timeAttackTimeScriptBegin through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackTimeScript(void* work);
inline void hostEntry_timeAttackTimeScript(void*) {
    timeAttackTimeScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401AFAC0 timeAttackPauseScript -- the SPRITE_TIME_ATTACK_PAUSE def's coroutine, started by
// timeAttackPauseScriptBegin through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackPauseScript(void* work);
inline void hostEntry_timeAttackPauseScript(void*) {
    timeAttackPauseScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401AFC40 timeAttackRetryScript -- the SPRITE_TIME_ATTACK_RETRY def's coroutine, started by
// setMenuStateThreeAndRestart through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackRetryScript(void* work);
inline void hostEntry_timeAttackRetryScript(void*) {
    timeAttackRetryScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401AFE68 timeAttackEndScript -- the SPRITE_TIME_ATTACK_END def's coroutine, started by
// setMenuStateFourAndRestart through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackEndScript(void* work);
inline void hostEntry_timeAttackEndScript(void*) {
    timeAttackEndScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401AFFD0 timeAttackOverBGScript -- the SPRITE_TIME_ATTACK_OVER_BG def's coroutine, started by
// timeAttackGameOverScriptBegin through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackOverBGScript(void* work);
inline void hostEntry_timeAttackOverBGScript(void*) {
    timeAttackOverBGScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// 0x401B0168 timeAttackOverAlertScript -- the SPRITE_TIME_ATTACK_OVER_ALERT def's coroutine, started
// by timeAttackGameOverScriptBegin through _SCRStartSpriteMenuAnim; a0 is that call's work block.
inline void timeAttackOverAlertScript(void* work);
inline void hostEntry_timeAttackOverAlertScript(void*) {
    timeAttackOverAlertScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void ReplayOverBGScript(void* work);
inline void hostEntry_ReplayOverBGScript(void*) {
    ReplayOverBGScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void ReplayOverAlertScript(void* work);
inline void hostEntry_ReplayOverAlertScript(void*) {
    ReplayOverAlertScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void ReplayRetryScript(int32_t param);
inline void hostEntry_ReplayRetryScript(void*) {
    ReplayRetryScript(hostSubThreadEntryArg());
}

inline void ReplayEndScript(void* work);
inline void hostEntry_ReplayEndScript(void*) {
    ReplayEndScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}
inline void ReplayPauseScript(int32_t param);
inline void hostEntry_ReplayPauseScript(void*) {
    ReplayPauseScript(hostSubThreadEntryArg());
}
inline void EndMessageScript(void* work);
inline void hostEntry_EndMessageScript(void*) {
    EndMessageScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void ReplayInScript(void* work);
inline void hostEntry_ReplayInScript(void*) {
    ReplayInScript(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// RETAIL 0x40163110 mcCardIoScript -- the same child on retail; a1 (the work block) reaches the fiber as
// threads[].work. Body: ui/memory_card_menu_state_machine.h.
inline void mcCardIoScript(void* workPtr);
inline void hostEntry_mcCardIoScript(void* work) {
    mcCardIoScript(work);
}

// RETAIL 0x401D1B60 LoadWaitScript -- started by bootMemoryCardLoadScriptNoBlock through gcCreateScriptObj;
// reads no a0. Body: gameflow/gameflow_menu_scripts.h.
inline void LoadWaitScript();
inline void hostEntry_LoadWaitScript(void*) {
    LoadWaitScript();
}

// 0x4013E4A8 controllerAlertScript -- the controller_alert.nto menu's script; reads no a0.
// Body: ui/controller_alert.h.
inline void controllerAlertScript();
inline void hostEntry_controllerAlertScript(void*) {
    controllerAlertScript();
}

// 0x4015BA30 nowLoadingScript -- the loading.nto menu's script; reads no a0. Body: boot/boot_scripts.h.
inline void nowLoadingScript();
inline void hostEntry_nowLoadingScript(void*) {
    nowLoadingScript();
}

// bosslifebar_script -- SPRITE_BOSS_LIFE_LAYOUT's script; a0 is its _SCRStartSpriteMenuAnim work
// block. Body: boss/bosslifebar_script.h.
inline void bosslifebar_script(void* work);
inline void hostEntry_bosslifebar_script(void*) {
    bosslifebar_script(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

// The player HUD scripts.  playerlifebar_script (SPRITE_PLAYER_LIFE_LAYOUT, type 33) reads a0, its
// _SCRStartSpriteMenuAnim work block: player/player_lifebar.h; so do spriteselweapon and
// spriteweaponsight.
inline void playerlifebar_script(void* work);
inline void hostEntry_playerlifebar_script(void*) {
    playerlifebar_script(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}
inline void spriteselweapon(void* work);
inline void hostEntry_spriteselweapon(void*) {
    spriteselweapon(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}
inline void spriteweaponsight(void* work);
inline void hostEntry_spriteweaponsight(void*) {
    spriteweaponsight(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}
}  // namespace gamecore
