#pragma once
#include "../../gamecore/boot/initgcchartest/initgcchartest_decls.h"
#include "../name_registry_backend.h"
#include <cstdio>

inline void nico_sheathScript();  // script/nico_sheath.h (global scope, last in the TU)

namespace gamecore {
inline void demo_common();
inline void nico_horseRStart();
inline void nico_blankHorseStart();

// nico_sheathScript, demo_common, nico_horseRStart and nico_blankHorseStart read no a0: each fetches its object with
// isysGetThisSubThread.
inline void hostEntry_nico_sheathScript(void*) {
    ::nico_sheathScript();
}
inline void hostEntry_demo_common(void*) {
    demo_common();
}
inline void hostEntry_nico_horseRStart(void*) {
    nico_horseRStart();
}
inline void hostEntry_nico_blankHorseStart(void*) {
    nico_blankHorseStart();
}
inline void nico_boxtest();  // nico/nico_boxtest.h (0x40139598), the save points' check characters
inline void hostEntry_nico_boxtest(void*) {
    nico_boxtest();
}

}  // namespace gamecore
inline void defaultAITaskLoop();  // gamecore/script/script_task_main_loop.h (global scope)
namespace gamecore {
inline void hostEntry_defaultAITaskLoop(void*) {
    std::fprintf(stderr, "[script-vm] st_defaultAI task entered\n");  // the frontier's milestone 5
    ::defaultAITaskLoop();
}

}  // namespace gamecore
// The now-loading effect (effects/now_loading_effect.h, global scope): setNowLoadingEffectDisplayFlagHokoraBack's
// task, whose a0 is its request word, and the script of each of its three LWS, which reads no a0.
inline void nowLoadingEffectTask(const int32_t* request);
inline void nowLoadingEffectLwsScript();
namespace gamecore {
inline void hostEntry_nowLoadingEffectTask(void* request) {
    ::nowLoadingEffectTask(static_cast<const int32_t*>(request));
}
inline void hostEntry_nowLoadingEffectLwsScript(void*) {
    ::nowLoadingEffectLwsScript();
}

// createDebugSubThreads' two threads (RETAIL 0x40105AD8 / 0x40107FC0); neither reads a0.
[[noreturn]] inline void st_geodebug();  // debug/st_geodebug.h
inline void hostEntry_st_geodebug(void*) {
    st_geodebug();
}
}  // namespace gamecore
inline void debugCollisionDisplayMainLoop();  // gamecore/debug/debug_collision_display.h (global scope)
namespace gamecore {
inline void hostEntry_debugCollisionDisplayMainLoop(void*) {
    ::debugCollisionDisplayMainLoop();
}

inline void* resolveHostThreadEntry(void* entry) {
    namespace fn = ::kernel::name_registry::fn;
    const std::uintptr_t word = reinterpret_cast<std::uintptr_t>(entry);
    if (word > 0xFFFFFFFFu)
        return entry;  // a host function pointer
    switch (::kernel::name_registry::functionOf(static_cast<std::uint32_t>(word))) {
    case fn::gamecore::aom_cameraOrientTask:  // camera-orient task — the demo cut-timeline driver (GAP-1 deform /
        return reinterpret_cast<void*>(&aom_hostEntry_cameraOrientTask);
    case fn::gamecore::demo_end2:  // demo_end2 -- the DEMO_END2 def's entry (group 8, the ending)
        return reinterpret_cast<void*>(&hostEntry_demo_end2);
    case fn::gamecore::demo_end:  // the DEMO_END def's entry
        return reinterpret_cast<void*>(&hostEntry_demo_end);
    case fn::gamecore::demo_end3:  // the DEMO_END3 def's entry
        return reinterpret_cast<void*>(&hostEntry_demo_end3);
    case fn::gamecore::demo_last_battle1:  // the last battle's demo entry
        return reinterpret_cast<void*>(&hostEntry_demo_last_battle1);
    case fn::gamecore::st_motionsyncanimation:  // st_motionsyncanimation — the class-0x0d sync-obj fiber (head/facial
                                                // motion-sync driver; AI entry = *(cc+0x568) via the t98 def +0x114
                                                // import).  Runtime gate mirrors the initScriptObj spawn gate.
        // unconditional (was AOM_SCRIPT_VM || AOM_OP1_HEADSYNC — real-lane fiber mapping)
        return reinterpret_cast<void*>(&aom_hostEntry_st_motionsyncanimation);
    case fn::gamecore::nico_parentSync:  // the geo-parented char's sync-start AI fiber
        return reinterpret_cast<void*>(&aom_hostEntry_nico_parentSync);
    case fn::gamecore::st_controltarget:  // st_controltarget — the per-frame char control driver (gated)
        return reinterpret_cast<void*>(&aom_hostEntry_st_controltarget);
    case fn::gamecore::scrDemoManagerFiber:  // demo-manager fiber: createScrDemoManager (0x401FEF80) from
                                             // updateScriptDataSystem 0x401F9568; skips in-game LWS-movie demos.
        return reinterpret_cast<void*>(&aom_hostEntry_scrDemoManager);
    case fn::gamecore::scrEventDemoManagerBody:  // event-demo manager: createScrEventDemoManager (0x40221F08)
        return reinterpret_cast<void*>(&aom_hostEntry_scrEventDemoManager);
    case fn::gamecore::waitSheetAndShowCaption:  // its caption child, gcCreateScriptObj at 0x40221704
        return reinterpret_cast<void*>(&aom_hostEntry_waitSheetAndShowCaption);
    case fn::gamecore::st_dispcaptiontable:  // the caption-table task
        return reinterpret_cast<void*>(&aom_hostEntry_st_dispcaptiontable);
    case fn::gamecore::st_dispcaption:  // one caption line
        return reinterpret_cast<void*>(&aom_hostEntry_st_dispcaption);
    case fn::gamecore::endingAdpcmSeqTask:  // the ending ADPCM sequencer
        return reinterpret_cast<void*>(&aom_hostEntry_endingAdpcmSeqTask);
    case fn::gamecore::endingAdpcmStopTask:  // one ending ADPCM slot's stop
        return reinterpret_cast<void*>(&aom_hostEntry_endingAdpcmStopTask);
    case fn::gamecore::endingNoWeaponChangeTask:  // st_endingflow's no-weapon-change child
        return reinterpret_cast<void*>(&aom_hostEntry_endingNoWeaponChangeTask);
    case fn::gamecore::st_activedemo:  // demo_last_battle1's isysJumpSubThread target
        return reinterpret_cast<void*>(&aom_hostEntry_st_activedemo);
    case fn::gamecore::st_gameflow:
        return reinterpret_cast<void*>(&hostEntry_st_gameflow);
    case fn::gamecore::nico_SmallNamazuStart:  // nico_SmallNamazuStart — the Namazu small-animal AI entry, and the
                                               // only producer of the 0x401a5f40 sub-thread entry (its tail
                                               // `j isysJumpSubThread` at 0x401a6460).  See the trampoline's note in
                                               // host_entry_stage_script_objs.h for why nothing else reaches it.
        return reinterpret_cast<void*>(&hostEntry_nico_SmallNamazuStart);
    case fn::gamecore::nico_SmallKiteStart:  // nico_SmallKiteStart -- the small kite's AI (type 9)
        return reinterpret_cast<void*>(&hostEntry_nico_SmallKiteStart);
    case fn::gamecore::nico_SmallKiteSpecialStart:  // the hawk variant with event gates (type 9)
        return reinterpret_cast<void*>(&hostEntry_nico_SmallKiteSpecialStart);
    case fn::gamecore::smallKiteFrameBody:
        return reinterpret_cast<void*>(&hostEntry_smallKiteFrameBody);
    case fn::gamecore::nico_SmallLizardStart:  // the gecko body (GEX_BODY_*), type 9
        return reinterpret_cast<void*>(&hostEntry_nico_SmallLizardStart);
    case fn::gamecore::nico_SmallLizardTailStart:  // the gecko's detachable tail (GEX_TAIL_*)
        return reinterpret_cast<void*>(&hostEntry_nico_SmallLizardTailStart);
    case fn::gamecore::nico_SmallBatStart:  // bats (BAT_*), types 9, 10 and 15
        return reinterpret_cast<void*>(&hostEntry_nico_SmallBatStart);
    case fn::gamecore::characterAIMainLoop:
        return reinterpret_cast<void*>(&hostEntry_characterAIMainLoop);
    case fn::gamecore::nico_SmallKiteMinoStart:  // the birds riding the minotaur colossi
        return reinterpret_cast<void*>(&hostEntry_nico_SmallKiteMinoStart);
    case fn::gamecore::minoKiteFrameBody:
        return reinterpret_cast<void*>(&hostEntry_minoKiteFrameBody);
    case fn::gamecore::nico_SmallKameStart:  // the small tortoise (SMALL_KAME)
        return reinterpret_cast<void*>(&hostEntry_nico_SmallKameStart);
    case fn::gamecore::nico_SmallKiteAdvertiseStart:  // nico_SmallKiteAdvertiseStart -- the title-attract kite (type 9)
        return reinterpret_cast<void*>(&hostEntry_nico_SmallKiteAdvertiseStart);
    case fn::gamecore::nico_swordstart:  // nico_swordstart -- the sword object's per-frame AI (type 11)
        return reinterpret_cast<void*>(&hostEntry_nico_swordstart);
    case fn::gamecore::nico_weaponstart:  // nico_weaponstart -- the bow weapon object's AI (type 11)
        return reinterpret_cast<void*>(&hostEntry_nico_weaponstart);
    case fn::gamecore::weaponFrameUpdateLoop:  // weaponFrameUpdateLoop -- computeScalarLerpNormalizeChain's fade fiber
        return reinterpret_cast<void*>(&hostEntry_weaponFrameUpdateLoop);
    case fn::gamecore::st_reloadtask:  // st_reloadtask (p1) -- the stage-RELOAD service fiber.
        return reinterpret_cast<void*>(&hostEntry_st_reloadtask);
    case fn::gamecore::bgmScriptThreadEntry:  // bgmScriptThreadEntry (p0) -- the LAST unmapped entry in this map.
        return reinterpret_cast<void*>(&hostEntry_bgmScriptThreadEntry);
    case fn::gamecore::gameLoopCameraAndFade:
        return reinterpret_cast<void*>(&hostEntry_gameLoopCameraAndFade);
    case fn::gamecore::gameMainLoopWithFadeTick:  // gameMainLoopWithFadeTick (prio 4) -- st_gameflow's FIRST child
                                                  // (0x40114624), and the only per-frame driver of fadeTickProc.
        // Unnamed in all thirteen module tables; identified from its relocations.
        return reinterpret_cast<void*>(&hostEntry_gameMainLoopWithFadeTick);
    case fn::gamecore::setFlowPhase6:  // ScrIntrDef_JUMP_SEKIBAN's handler (0x40115E58)
        return reinterpret_cast<void*>(&hostEntry_setFlowPhase6);
    case fn::gamecore::setFlowPhase4:  // ScrIntrDef_GAME_ENDING's handler (0x40115E38)
        return reinterpret_cast<void*>(&hostEntry_setFlowPhase4);
    case fn::gamecore::setFlowPhase5:  // ScrIntrDef_JUMP_HOKORA's handler (0x40115E48)
        return reinterpret_cast<void*>(&hostEntry_setFlowPhase5);
    case fn::gamecore::setFlowPhase7:  // ScrIntrDef_START_ACTIVE_DEMO's handler (0x40118D18)
        return reinterpret_cast<void*>(&hostEntry_setFlowPhase7);
    case fn::gamecore::setFlowPhase8:  // ScrIntrDef_DEBUG_CHECKPOINT_LOAD's handler (0x40118E00)
        return reinterpret_cast<void*>(&hostEntry_setFlowPhase8);
    case fn::gamecore::stageCoreLoadUnloadLoop:  // the active demo's stage-core task (activeDemoStandby/Start)
        return reinterpret_cast<void*>(&hostEntry_stageCoreLoadUnloadLoop);
    case fn::gamecore::st_unload_horse_char:  // LAST_BATTLE1's teardown (resetHorseRiderAndSpawnUnload)
        return reinterpret_cast<void*>(&hostEntry_st_unload_horse_char);
    case fn::gamecore::timeAttackMenuStartThread:  // ScrIntrDef_TIMEATTACK_MENU_START's handler (0x40115C00)
        return reinterpret_cast<void*>(&hostEntry_timeAttackMenuStartThread);
    case fn::gamecore::initScriptAndClearStateMode9:  // ScrIntrDef_TIMEATTACK_RETRY's handler (0x40115C58)
        return reinterpret_cast<void*>(&hostEntry_initScriptAndClearStateMode9);
    case fn::gamecore::initScriptAndClearStateMode3:  // ScrIntrDef_GAME_CANCEL's handler (0x40115E78)
        return reinterpret_cast<void*>(&hostEntry_initScriptAndClearStateMode3);
    case fn::gamecore::gameMainLoop:  // gameMainLoop (p5) — timer stamp + scrRun yield, nothing else.
        return reinterpret_cast<void*>(&hostEntry_gameMainLoop);
    case fn::gamecore::st_stageboundary:  // st_stageboundary (p0) — the stage-context boundary watcher.
        return reinterpret_cast<void*>(&hostEntry_st_stageboundary);
    case fn::gamecore::st_camfinalizer:  // st_camfinalizer (p7) — the camera finalizer task.
        return reinterpret_cast<void*>(&hostEntry_st_camfinalizer);
    case fn::gamecore::gameLoopSimpleUpdate:  // gameLoopSimpleUpdate (p2) -- REGISTERED 2026-08-28.
        return reinterpret_cast<void*>(&hostEntry_gameLoopSimpleUpdate);
    case fn::gamecore::gameLoopPathUpdate:  // gameLoopPathUpdate (p3) -- REGISTERED 2026-08-28.
        return reinterpret_cast<void*>(&hostEntry_gameLoopPathUpdate);
    case fn::gamecore::gameLoopCameraManager:  // gameLoopCameraManager (p7) -- REGISTERED 2026-09-18.  BOTH recorded
        return reinterpret_cast<void*>(&hostEntry_gameLoopCameraManager);
    case fn::gamecore::gameLoopPlayerAndEffects:  // gameLoopPlayerAndEffects (p8) -- REGISTERED 2026-08-28, second
        return reinterpret_cast<void*>(&hostEntry_gameLoopPlayerAndEffects);
    case fn::gamecore::nico_soundScriptStart:  // nico_soundScriptStart (p4) — the sound/script subsystem start body.
        return reinterpret_cast<void*>(&hostEntry_nico_soundScriptStart);
    case fn::gamecore::gameLoopCameraObjectUpdate:  // gameLoopCameraObjectUpdate (p8) - the fog-collision-manager task.
        return reinterpret_cast<void*>(&hostEntry_gameLoopCameraObjectUpdate);
    case fn::gamecore::defaultAITaskLoop:  // initdefaultaitask's "st_defaultAI" task
        return reinterpret_cast<void*>(&hostEntry_defaultAITaskLoop);
    case fn::gamecore::commonTaskLoop:  // initializeGameSubsystems' "common_task"
        return reinterpret_cast<void*>(&hostEntry_commonTaskLoop);
    case fn::gamecore::st_playObjAnim:  // st_playObjAnim — the 37 script_animation AI bodies (gated)
        // AOM_FRONTEND: demo_op1/demo_title animate their player/partner objects via the
        // script_animation AI fibers, so the front-end title path needs this tick too.
        {  // unconditional (was std::getenv("AOM_SCRIPT_VM") || env AOM_FRONTEND)
            return reinterpret_cast<void*>(&hostEntry_st_playObjAnim);
        }
        return entry;  // gate OFF: no behavior change
    case fn::gamecore::nico_defaultAI:
        return reinterpret_cast<void*>(&hostEntry_nico_defaultAI);
    case fn::gamecore::st_collisionalias:
        return reinterpret_cast<void*>(&hostEntry_st_collisionalias);
    case fn::gamecore::scriptFiberMainLoopEmpty2:
        return reinterpret_cast<void*>(&hostEntry_scriptFiberMainLoopEmpty2);
    case fn::gamecore::initScriptAndSetFlag:
        return reinterpret_cast<void*>(&hostEntry_initScriptAndSetFlag);
    case fn::gamecore::initScriptAndSetState2:
        return reinterpret_cast<void*>(&hostEntry_initScriptAndSetState2);
    case fn::gamecore::jumpToRunDeathTentacleChain:
        return reinterpret_cast<void*>(&hostEntry_jumpToRunDeathTentacleChain);
    case fn::gamecore::jumpToWaitOwnerThenLoopUpdate:
        return reinterpret_cast<void*>(&hostEntry_jumpToWaitOwnerThenLoopUpdate);
    case fn::gamecore::runScriptStateMachine:
        return reinterpret_cast<void*>(&hostEntry_runScriptStateMachine);
    case fn::gamecore::nico_sheathScript:
        return reinterpret_cast<void*>(&hostEntry_nico_sheathScript);  // CASE1's def[7]
    case fn::gamecore::demo_common:
        return reinterpret_cast<void*>(&hostEntry_demo_common);  // OPDEMO1_STARTER's def[7]
    case fn::gamecore::nico_horseRStart:
        return reinterpret_cast<void*>(&hostEntry_nico_horseRStart);  // the horse's AI start
    case fn::gamecore::nico_blankHorseStart:
        return reinterpret_cast<void*>(&hostEntry_nico_blankHorseStart);  // the demo horses' AI start
    case fn::gamecore::nico_boxtest:
        return reinterpret_cast<void*>(&hostEntry_nico_boxtest);  // CHECK_NML's AI
    case fn::gamecore::nico_playerstart:  // nico_playerstart -- PLAYER_A's AI start; tail-jumps to nico_player1
        return reinterpret_cast<void*>(&hostEntry_nico_playerstart);
    // ---- LEG-2 front-end scene fibers (AOM_FRONTEND; RUNTIME-gated, no #define) ----
    case fn::gamecore::st_mcBootChk:  // st_mcBootChk — MC data-scan companion (prio4)
    {                                 // unconditional (was env AOM_FRONTEND)
        return reinterpret_cast<void*>(&aom_hostEntry_st_mcBootChk);
    }
        return entry;              // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::st_opflow:  // st_opflow — opening/title/attract sequencer (prio1)
    {                              // unconditional (was env AOM_FRONTEND)
        return reinterpret_cast<void*>(&aom_hostEntry_st_opflow);
    }
        return entry;                          // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::scriptMainThreadEntry:  // st_opflow_child = scriptMainThreadEntry — runs the NICO scriptDef,
                                               // raises opflow event bits 0x402097A8 (initScriptAndSetFlag)
        {                                      // unconditional (was env AOM_FRONTEND)
            return reinterpret_cast<void*>(&aom_hostEntry_st_opflow_child);
        }
        return entry;             // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::demo_op1:  // demo_op1 — the OP1 attract-demo fiber (OPDEMO1_STARTER's coroutine).
                                  // Calls demoManBoot/Start + opflowSetDemoFrame (0x49F4 settle) and, on
                                  // teardown, cleanupDemoAndPauseGame -> opflowOp1End (bit0 @0x402097A8).
        {                         // unconditional (was env AOM_FRONTEND)
            return reinterpret_cast<void*>(&aom_hostEntry_demo_op1);
        }
        return entry;             // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::demo_op2:  // demo_op2 -- the OP2 demo fiber (DEMO_OP2_STARTER's coroutine);
                                  // raises opflowOp2Start (bit1) and, on teardown, opflowOp2End (bit2).
        return reinterpret_cast<void*>(&aom_hostEntry_demo_op2);
    case fn::gamecore::demo_title:  // demo_title — the TITLE-demo fiber (TITLEDEMO_STARTER's coroutine).
                                    // Idles at the bit4 title-demo-start gate (raised by demo_op1's OP1-end),
                                    // then plays the title cuts to exhaustion -> endDemoSequence ->
                                    // opflowTitleDmoeEnd (bit5 @0x402097A8 -> st_opflow's title-demo-end wait).
        {                           // unconditional (was env AOM_FRONTEND)
            return reinterpret_cast<void*>(&aom_hostEntry_demo_title);
        }
        return entry;                // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::bootmccheck:  // bootmccheck — the MEMOCA-prompt sprite-menu update coroutine (prio9).
                                     // *(SPRITE_BOOT_ALERT_LAYOUT def + 8); see aom_hostEntry_bootmccheck above.
        {                            // unconditional (was env AOM_FRONTEND)
            return reinterpret_cast<void*>(&aom_hostEntry_bootmccheck);
        }
        return entry;                // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::bootscelogo:  // bootscelogo — the SCE-logo sprite-menu update coroutine (prio9).
                                     // *(SPRITE_SCE_LOGO_LAYOUT def + 8); see aom_hostEntry_bootscelogo above.
        {                            // unconditional (was env AOM_FRONTEND)
            return reinterpret_cast<void*>(&aom_hostEntry_bootscelogo);
        }
        return entry;                             // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::progressive_check_script:  // SPRITE_BOOT_PROGRESSIVE_ALERT's coroutine
        return reinterpret_cast<void*>(&aom_hostEntry_progressive_check_script);
    case fn::gamecore::titlemenu:  // titlemenu — the TITLE sprite-menu update coroutine (prio9).
    {                              // unconditional (was env AOM_FRONTEND)
        return reinterpret_cast<void*>(&aom_hostEntry_titlemenu);
    }
        return entry;                         // gate OFF: scheduler-skips the PS2 addr (no behavior change)
    case fn::gamecore::memoryCardLoadScript:  // memoryCardLoadScript -- title Load's SPRITE_LOAD coroutine
        return reinterpret_cast<void*>(&hostEntry_memoryCardLoadScript);
    case fn::gamecore::optionMenuScript:  // optionMenuScript -- the SPRITE_OPTION coroutine (title Options)
        return reinterpret_cast<void*>(&hostEntry_optionMenuScript);
    case fn::gamecore::pauseMenuScript:  // pauseMenuScript -- the SPRITE_PAUSE coroutine (over the pause map)
        return reinterpret_cast<void*>(&hostEntry_pauseMenuScript);
    case fn::gamecore::st_menupause:
        return reinterpret_cast<void*>(&hostEntry_st_menupause);  // MENU_PAUSE
    case fn::gamecore::lwsIgnorePauseScript:                      // _SCRSetupLWSIgnorePause*'s sequence script
        return reinterpret_cast<void*>(&hostEntry_lwsIgnorePauseScript);
    case fn::gamecore::initScriptAndBootBossCamera:
        return reinterpret_cast<void*>(&hostEntry_initScriptAndBootBossCamera);  // MENU_CONTINUE
    case fn::gamecore::runFadeTransitionLoop:
        return reinterpret_cast<void*>(&hostEntry_runFadeTransitionLoop);  // StaffRollStart's script object
    case fn::gamecore::gameflowGameOver:
        return reinterpret_cast<void*>(&hostEntry_gameflowGameOver);  // GAME_OVER
    case fn::gamecore::gameover:
        return reinterpret_cast<void*>(&hostEntry_gameover);  // SPRITE_GAME_OVER_LAYOUT
    case fn::gamecore::st_pausemenu_load_omake_chara:         // the pause map's omake reload task
        return reinterpret_cast<void*>(&hostEntry_st_pausemenu_load_omake_chara);
    case fn::gamecore::mapScript:  // mapScript -- the pause map's SPRITE_MAP_SMOKE_REND_LAYOUT coroutine
        return reinterpret_cast<void*>(&hostEntry_mapScript);
    case fn::gamecore::memoryCardSaveScript:  // memoryCardSaveScript -- the SPRITE_SAVE coroutine
        return reinterpret_cast<void*>(&hostEntry_memoryCardSaveScript);
    case fn::gamecore::timeAttackInScript:  // timeAttackInScript -- the SPRITE_TIME_ATTACK_IN coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackInScript);
    case fn::gamecore::timeAttackTimeScript:  // timeAttackTimeScript -- the SPRITE_TIME_ATTACK_TIME coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackTimeScript);
    case fn::gamecore::timeAttackPauseScript:  // timeAttackPauseScript -- the SPRITE_TIME_ATTACK_PAUSE coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackPauseScript);
    case fn::gamecore::timeAttackRetryScript:  // timeAttackRetryScript -- the SPRITE_TIME_ATTACK_RETRY coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackRetryScript);
    case fn::gamecore::timeAttackEndScript:  // timeAttackEndScript -- the SPRITE_TIME_ATTACK_END coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackEndScript);
    case fn::gamecore::timeAttackOverBGScript:  // timeAttackOverBGScript -- the SPRITE_TIME_ATTACK_OVER_BG coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackOverBGScript);
    case fn::gamecore::
        timeAttackOverAlertScript:  // timeAttackOverAlertScript -- the SPRITE_TIME_ATTACK_OVER_ALERT coroutine
        return reinterpret_cast<void*>(&hostEntry_timeAttackOverAlertScript);
    case fn::gamecore::mcCardIoScript:  // createMcCheckScript -- the RETAIL card-I/O child of both mc menus
        return reinterpret_cast<void*>(&hostEntry_mcCardIoScript);
    case fn::gamecore::LoadWaitScript:  // the loading map's SPRITE_MAP_SMOKE_REND_LAYOUT waiter
        return reinterpret_cast<void*>(&hostEntry_LoadWaitScript);
    case fn::gamecore::controllerAlertScript:
        return reinterpret_cast<void*>(&hostEntry_controllerAlertScript);
    case fn::gamecore::nowLoadingScript:
        return reinterpret_cast<void*>(&hostEntry_nowLoadingScript);
    case fn::gamecore::bosslifebar_script:
        return reinterpret_cast<void*>(&hostEntry_bosslifebar_script);
    case fn::gamecore::playerlifebar_script:
        return reinterpret_cast<void*>(&hostEntry_playerlifebar_script);
    case fn::gamecore::spriteselweapon:
        return reinterpret_cast<void*>(&hostEntry_spriteselweapon);
    case fn::gamecore::spriteweaponsight:
        return reinterpret_cast<void*>(&hostEntry_spriteweaponsight);
    case fn::gamecore::st_nico_horseBridle:
        return reinterpret_cast<void*>(&hostEntry_st_nico_horseBridle);
    case fn::gamecore::chooseLangScript:  // chooseLangScript — the CHOOSE_LANGUAGE sprite-menu update coroutine
        return reinterpret_cast<void*>(&aom_hostEntry_chooseLangScript);
    case fn::gamecore::arrowProjectileUpdateLoop:  // arrowManagerInit's isysJumpSubThread target
        return reinterpret_cast<void*>(&aom_hostEntry_arrowProjectileUpdateLoop);
    case fn::gamecore::arrowManagerInit:  // arrowManagerInit -- st_gameflow's arrow-pool init coroutine, spawned
        return reinterpret_cast<void*>(&aom_hostEntry_arrowManagerInit);
    case fn::gamecore::
        bootMcCheckAndSceLogoSequence:  // bootMcCheckAndSceLogoSequence -- st_gameflow's boot-scene orchestrator,
        return reinterpret_cast<void*>(&hostEntry_bootMcCheckAndSceLogoSequence);
    case fn::gamecore::rootscripttest:  // rootscripttest -- st_gameflow's root script task, spawned at 0x40114B24
        return reinterpret_cast<void*>(&aom_hostEntry_rootscripttest);
    case fn::gamecore::st_boss_status:  // st_boss_status — st_gameflow's SECOND child, spawned at 0x40114650 at
        return reinterpret_cast<void*>(&aom_hostEntry_st_boss_status);
    case fn::gamecore::st_boss_dead:  // st_boss_dead -- the DEAD_BOSS jump target, word 0x4020A364 of st_boss_status's
                                      // link block; execScript re-inits st_boss_status's object to it.
        return reinterpret_cast<void*>(&aom_hostEntry_st_boss_dead);
    case fn::gamecore::demo_battle:  // the shrine demo driver, a type-11 script-layout entry from stage row +0x78
        return reinterpret_cast<void*>(&aom_hostEntry_demo_battle);
    case fn::gamecore::scriptLoopProcessPlayer:  // scriptLoopProcessPlayer (p8) -- the pause-menu map's script object.
        return reinterpret_cast<void*>(&hostEntry_scriptLoopProcessPlayer);
    case fn::gamecore::segmentVariationSwapTask:  // segmentVariationSwapTask (p0) -- unnamed in all three GAMECORE
        return reinterpret_cast<void*>(&hostEntry_segmentVariationSwapTask);
    case fn::gamecore::stageSegmentStreamTask:  // stageSegmentStreamTask (prio 0) -- REGISTERED 2026-09-18, one of
        return reinterpret_cast<void*>(&hostEntry_stageSegmentStreamTask);
    case fn::gamecore::addStageSlotRefByIndex:
        return reinterpret_cast<void*>(&hostEntry_addStageSlotRefByIndex);
    case fn::gamecore::releaseStageSlotRefByIndex:
        return reinterpret_cast<void*>(&hostEntry_releaseStageSlotRefByIndex);
    case fn::gamecore::addStageSlotRefPacked:
        return reinterpret_cast<void*>(&hostEntry_addStageSlotRefPacked);
    case fn::gamecore::demoCleanupStageDataRef:
        return reinterpret_cast<void*>(&hostEntry_demoCleanupStageDataRef);
    case fn::gamecore::startSpriteMenuAnimAndWait:
        return reinterpret_cast<void*>(&hostEntry_startSpriteMenuAnimAndWait);
    case fn::gamecore::releaseStageSlotRefPacked:
        return reinterpret_cast<void*>(&hostEntry_releaseStageSlotRefPacked);
    case fn::gamecore::addStageSlotRefSplit:
        return reinterpret_cast<void*>(&hostEntry_addStageSlotRefSplit);
    case fn::gamecore::releaseStageSlotRefFinal:
        return reinterpret_cast<void*>(&hostEntry_releaseStageSlotRefFinal);
    case fn::gamecore::initiateStageLoad:
        return reinterpret_cast<void*>(&hostEntry_initiateStageLoad);
    case fn::gamecore::handleStageUnload:
        return reinterpret_cast<void*>(&hostEntry_handleStageUnload);
    // Seamless-stage display chain (host_entry_stage_script_objs.h).
    case fn::gamecore::cameraGridTrackingLoop:
        return reinterpret_cast<void*>(&hostEntry_seamlessStreamTask);
    case fn::gamecore::removeGridTileObject:
        return reinterpret_cast<void*>(&hostEntry_chipUnloadTask);
    case fn::gamecore::modifyGridTileStatesLine:
        return reinterpret_cast<void*>(&hostEntry_chipLoadTask);
    case fn::gamecore::spawnObjectWithCallback:
        return reinterpret_cast<void*>(&hostEntry_chipCreateTask);
    case fn::gamecore::stageTexLoadTask:
        return reinterpret_cast<void*>(&hostEntry_stageTexLoadTask);
    case fn::gamecore::stageTexUnloadTask:
        return reinterpret_cast<void*>(&hostEntry_stageTexUnloadTask);
    case fn::gamecore::unregisterDisplayObject:
        return reinterpret_cast<void*>(&hostEntry_chipDeleteTask);
    case fn::gamecore::unlinkAllSeamlessStageObjectsTask:  // UnloadAllSeamlessStageObject's task
        return reinterpret_cast<void*>(&hostEntry_unlinkAllSeamlessStageObjectsTask);
    case fn::manager::fsEffectScriptFiber:
        return reinterpret_cast<void*>(&hostEntry_fsEffectFiber);  // MANAGER
    case fn::manager::fsEffectPlayModeFiber:
        return reinterpret_cast<void*>(&hostEntry_fsEffectPlayModeFiber);  // MANAGER
    case fn::gamecore::stepValueToGoal:
        return reinterpret_cast<void*>(&hostEntry_stepValueToGoal);  // bootTexAlphaAnim
    case fn::manager::windowUpdateThread:
        return reinterpret_cast<void*>(&hostEntry_windowUpdateThread);  // MANAGER
    case fn::manager::moviePlayScriptEntry:
        return reinterpret_cast<void*>(&hostEntry_moviePlayScriptEntry);  // MANAGER, mpegStart
    // isysJumpSubThread targets (host_entry_stage_script_objs.h).
    case fn::gamecore::runPlayerHpDrainLoop:
        return reinterpret_cast<void*>(&hostEntry_runPlayerHpDrainLoop);  // nico_dorminStart
    case fn::gamecore::execCallbackLoop:
        return reinterpret_cast<void*>(&hostEntry_execCallbackLoop);  // nico_soundScriptStart
    case fn::gamecore::taskMinotaurABossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskMinotaurABossScriptLoop);  // nico_BossMinotaurAStart
    case fn::gamecore::taskMinotaurBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskMinotaurBossScriptLoop);  // nico_BossMinotaurStart
    case fn::gamecore::taskMinotaurCBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskMinotaurCBossScriptLoop);  // nico_BossMinotaurCStart
    case fn::gamecore::taskEelBloodOutAboveWater:
        return reinterpret_cast<void*>(&hostEntry_taskEelBloodOutAboveWater);  // bootEelBloodOut
    case fn::gamecore::taskMammosBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskMammosBossScriptLoop);  // nico_mammosBossStart
    case fn::gamecore::taskKnightBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskKnightBossScriptLoop);  // nico_KnightBossStart
    // Colossus AI sub-thread entries (host_entry_stage_script_objs.h).
    case fn::gamecore::nico_BossMinotaurAStart:
        return reinterpret_cast<void*>(&hostEntry_nico_BossMinotaurAStart);
    case fn::gamecore::nico_BossMinotaurStart:
        return reinterpret_cast<void*>(&hostEntry_nico_BossMinotaurStart);
    case fn::gamecore::nico_BossMinotaurCStart:
        return reinterpret_cast<void*>(&hostEntry_nico_BossMinotaurCStart);
    case fn::gamecore::nico_birdBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_birdBossStart);
    case fn::gamecore::continuousDistanceTracker:
        return reinterpret_cast<void*>(&hostEntry_continuousDistanceTracker);  // nico_birdBossStart
    case fn::gamecore::nico_dorminStart:
        return reinterpret_cast<void*>(&hostEntry_nico_dorminStart);
    case fn::gamecore::nico_tortoiseBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_tortoiseBossStart);
    case fn::gamecore::nico_bossTortoiseAIMain:
        return reinterpret_cast<void*>(&hostEntry_bossTortoiseAIMain);  // nico_tortoiseBossStart
    case fn::gamecore::nico_yamori2Start:
        return reinterpret_cast<void*>(&hostEntry_nico_yamori2Start);
    case fn::gamecore::runBossAttackCounterLoop:
        return reinterpret_cast<void*>(&hostEntry_runBossAttackCounterLoop);  // nico_yamori2Start
    case fn::gamecore::nico_kirinBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_kirinBossStart);
    case fn::gamecore::taskKirinBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_taskKirinBossScriptLoop);  // nico_kirinBossStart
    case fn::gamecore::nico_unagiBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_unagiBossStart);
    case fn::gamecore::unagiBossMainThread:
        return reinterpret_cast<void*>(&hostEntry_unagiBossMainThread);  // nico_unagiBossStart
    case fn::gamecore::nico_buddhaStart:
        return reinterpret_cast<void*>(&hostEntry_nico_buddhaStart);
    case fn::gamecore::runBossScriptLoop:
        return reinterpret_cast<void*>(&hostEntry_runBossScriptLoop);  // nico_buddhaStart
    case fn::gamecore::nico_guardAStart:
        return reinterpret_cast<void*>(&hostEntry_nico_guardAStart);
    case fn::gamecore::taskPathControlGaze:
        return reinterpret_cast<void*>(&hostEntry_taskPathControlGaze);  // nico_guardAStart
    case fn::gamecore::nico_guardBStart:
        return reinterpret_cast<void*>(&hostEntry_nico_guardBStart);
    case fn::gamecore::nico_guardDStart:
        return reinterpret_cast<void*>(&hostEntry_nico_guardDStart);
    case fn::gamecore::taskGuardMainLoop:
        return reinterpret_cast<void*>(&hostEntry_taskGuardMainLoop);  // nico_guardBStart, nico_guardDStart
    case fn::gamecore::nico_guardCStart:
        return reinterpret_cast<void*>(&hostEntry_nico_guardCStart);
    case fn::gamecore::nico_guardEStart:
        return reinterpret_cast<void*>(&hostEntry_nico_guardEStart);
    case fn::gamecore::nico_shamanStart:
        return reinterpret_cast<void*>(&hostEntry_nico_shamanStart);
    case fn::gamecore::nico_shamanMain:
        return reinterpret_cast<void*>(&hostEntry_nico_shamanMain);  // nico_shamanStart
    case fn::gamecore::nico_leoBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_leoBossStart);
    case fn::gamecore::leoTorch:
        return reinterpret_cast<void*>(&hostEntry_leoTorch);
    case fn::gamecore::nico_snakeCBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_snakeCBossStart);
    case fn::gamecore::runBossScriptLoopWithAttacks:
        return reinterpret_cast<void*>(&hostEntry_runBossScriptLoopWithAttacks);  // nico_snakeCBossStart
    case fn::gamecore::bossScriptTaskLoop:
        return reinterpret_cast<void*>(&hostEntry_bossScriptTaskLoop);  // nico_poseidonBossStart
    case fn::gamecore::nico_volatileDefaultAI:
        return reinterpret_cast<void*>(&hostEntry_nico_volatileDefaultAI);
    case fn::gamecore::nico_optBoneParentScaleUpdateScript:
        return reinterpret_cast<void*>(&hostEntry_nico_optBoneParentScaleUpdateScript);
    case fn::gamecore::EndMessageScript:
        return reinterpret_cast<void*>(&hostEntry_EndMessageScript);
    case fn::gamecore::ReplayEndScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayEndScript);
    case fn::gamecore::ReplayPauseScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayPauseScript);
    case fn::gamecore::nico_nargaBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_nargaBossStart);
    case fn::gamecore::nargaHeadTaskLoop:
        return reinterpret_cast<void*>(&hostEntry_nargaHeadTaskLoop);  // nico_nargaBossStart
    case fn::gamecore::nico_KnightBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_KnightBossStart);
    case fn::gamecore::nico_mammosBossStart:
        return reinterpret_cast<void*>(&hostEntry_nico_mammosBossStart);
    case fn::gamecore::nico_updatescript:
        return reinterpret_cast<void*>(&hostEntry_nico_updatescript);
    case fn::gamecore::ReplayInScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayInScript);
    case fn::gamecore::ReplayRetryScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayRetryScript);
    case fn::gamecore::ReplayOverAlertScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayOverAlertScript);
    case fn::gamecore::ReplayOverBGScript:
        return reinterpret_cast<void*>(&hostEntry_ReplayOverBGScript);
    case fn::gamecore::nico_cerberusRStart:
        return reinterpret_cast<void*>(&hostEntry_nico_cerberusRStart);
    case fn::gamecore::runBossScriptLoopSimple:
        return reinterpret_cast<void*>(&hostEntry_runBossScriptLoopSimple);  // nico_cerberusRStart
    case fn::gamecore::nico_poseidonStart:
        return reinterpret_cast<void*>(&hostEntry_nico_poseidonStart);
    case fn::gamecore::nico_demoCharaScaleSync:
        return reinterpret_cast<void*>(&hostEntry_nico_demoCharaScaleSync);
    case fn::gamecore::nico_clothdrive:
        return reinterpret_cast<void*>(&hostEntry_nico_clothdrive);
    case fn::gamecore::nico_missile1start:
        return reinterpret_cast<void*>(&hostEntry_nico_missile1start);
    // The now-loading effect of the shrine return (RETAIL 0x401627B8 / 0x401626A0).
    case fn::gamecore::nowLoadingEffectTask:
        return reinterpret_cast<void*>(&hostEntry_nowLoadingEffectTask);
    case fn::gamecore::nowLoadingEffectLwsScript:
        return reinterpret_cast<void*>(&hostEntry_nowLoadingEffectLwsScript);
    case fn::gamecore::st_geodebug:
        return reinterpret_cast<void*>(&hostEntry_st_geodebug);
    case fn::gamecore::debugCollisionDisplayMainLoop:
        return reinterpret_cast<void*>(&hostEntry_debugCollisionDisplayMainLoop);
    default:
        return entry;  // host fn-ptr runs as-is; PS2 addr gets scheduler-skipped
    }
}

}  // namespace gamecore
