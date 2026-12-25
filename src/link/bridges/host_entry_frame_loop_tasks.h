#pragma once
#include "../../gamecore/boot/initgcchartest/initgcchartest_decls.h"

inline void gameMainLoopWithFadeTick(std::int32_t work);
inline void setFlowPhase4();                 // 0x40115E38, same file and scope
inline void setFlowPhase5();                 // 0x40115E48, same file and scope
inline void setFlowPhase6();                 // 0x40115E58, same file and scope
inline void setFlowPhase7();                 // 0x40118D18, same file and scope
inline void setFlowPhase8();                 // 0x40118E00, same file and scope
inline void stageCoreLoadUnloadLoop();       // stage/stage_core_load_unload_loop.h
inline void timeAttackMenuStartThread();     // 0x40115C00, same file and scope
inline void initScriptAndClearStateMode9();  // 0x40115C58, same file and scope
inline void initScriptAndClearStateMode3();  // 0x40115E78, same file and scope

// scriptFiberMainLoopEmpty2 (0x40119B00) is at GLOBAL scope too, in the same stretch of
// stage/stage_layout_geometry_pointer.h as bgmControlWithTimeTriggers above.
inline void scriptFiberMainLoopEmpty2();

namespace gamecore {
// The initgcmain / initgcmaingp task entries (0x4010BCD0 / BD20 / BD80 / BDD0 and the
// initgcmain loop): void(void*) fiber entries over the faithful bodies.
inline void gameLoopCollisionUpdate();
inline void gameLoopRenderAndPath();
void gameLoopFadeControl();
inline void gameLoopFrameTiming();
inline void gameLoopObjectUpdate();
inline void initializeGameSubsystems();
inline void hostEntry_gameLoopCollisionUpdate(void*) {
    gameLoopCollisionUpdate();
}
inline void hostEntry_gameLoopRenderAndPath(void*) {
    gameLoopRenderAndPath();
}
inline void hostEntry_gameLoopFadeControl(void*) {
    gameLoopFadeControl();
}
inline void hostEntry_gameLoopFrameTiming(void*) {
    gameLoopFrameTiming();
}
inline void hostEntry_gameLoopObjectUpdate(void*) {
    gameLoopObjectUpdate();
}

// initgcchartest (0x4010AB38) task entry.
inline void hostEntry_initializeGameSubsystems(void*) {
    initializeGameSubsystems();
}

inline void hostEntry_gameLoopCameraAndFade(void*) {
    gameLoopCameraAndFade();
}

inline void hostEntry_gameMainLoopWithFadeTick(void* work) {
    ::gameMainLoopWithFadeTick(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work)));
}

// 0x40115E58 setFlowPhase6, the JUMP_SEKIBAN interrupt's thread: one store, then the entry
// returns and the fiber ends.
inline void hostEntry_setFlowPhase6(void*) {
    ::setFlowPhase6();
}
// 0x40115E38 / 0x40115E48, the GAME_ENDING and JUMP_HOKORA threads (st_boss_dead 0x40188210/20).
inline void hostEntry_setFlowPhase4(void*) {
    ::setFlowPhase4();
}
inline void hostEntry_setFlowPhase5(void*) {
    ::setFlowPhase5();
}
// 0x40118D18, the START_ACTIVE_DEMO thread (activeDemoStart's signal).
inline void hostEntry_setFlowPhase7(void*) {
    ::setFlowPhase7();
}
// 0x40118E00, the DEBUG_CHECKPOINT_LOAD thread.
inline void hostEntry_setFlowPhase8(void*) {
    ::setFlowPhase8();
}
// 0x4010E8C0, the active demo's stage-core task that activeDemoStandby / activeDemoStart create.
inline void hostEntry_stageCoreLoadUnloadLoop(void*) {
    ::stageCoreLoadUnloadLoop();
}
// The horse character unload that LAST_BATTLE1's teardown (resetHorseRiderAndSpawnUnload) creates.
inline void st_unload_horse_char();  // horse/horse_chara_load.h
inline void hostEntry_st_unload_horse_char(void*) {
    st_unload_horse_char();
}
// 0x40115C00, the TIMEATTACK_MENU_START interrupt's thread (time_attack_begin's signal).
inline void hostEntry_timeAttackMenuStartThread(void*) {
    ::timeAttackMenuStartThread();
}
// 0x40115C58, the TIMEATTACK_RETRY interrupt's thread (timeAttackRetryScript's "yes").
inline void hostEntry_initScriptAndClearStateMode9(void*) {
    ::initScriptAndClearStateMode9();
}
// 0x40115E78, the GAME_CANCEL interrupt's thread (timeAttackEndScript's "yes").
inline void hostEntry_initScriptAndClearStateMode3(void*) {
    ::initScriptAndClearStateMode3();
}

// 0x4010A960 nico_defaultAI -- the type-98 script chars' default AI. Body:
// script/event_script.h, which arrives later in this TU.
inline void nico_defaultAI();
inline void hostEntry_nico_defaultAI(void*) {
    nico_defaultAI();
}

// 0x401197D8 st_collisionalias -- the alias-layout objects' default entry. Body:
// collision/force_move_obj_to_pos.h, which arrives later in this TU.
inline void st_collisionalias();
inline void hostEntry_st_collisionalias(void*) {
    st_collisionalias();
}

// 0x4011A9A0 / 0x4011A9D0 -- the GAME_NEWSTART / GAME_LOADSTART interrupt entries, the fnptrs at
// 0x40209794 / 0x4020979C that 0x4027FD50 installs on st_opflow_child. Bodies: gameflow/st_opflow_script_thread_entries.h.
inline void initScriptAndSetFlag();
inline void initScriptAndSetState2();
inline void hostEntry_initScriptAndSetFlag(void*) {
    initScriptAndSetFlag();
}
inline void hostEntry_initScriptAndSetState2(void*) {
    initScriptAndSetState2();
}

// 0x40119B00 -- the LWS demo-orient manager's (type 0x1D) entry, set by CreateLwsDemoOrientManagerObj.
inline void hostEntry_scriptFiberMainLoopEmpty2(void*) {
    ::scriptFiberMainLoopEmpty2();
}

// 0x40144BA0 -- CreateDeathTentacle's entry. Its a0 is the start argument isysStartSubThread
// takes from script class +0x24 (MANAGER 0x400CFDE8 `lw a1,36(s1)`), which CreateDeathTentacle
// sets through setScriptObjArgument before the object first runs.
inline void jumpToRunDeathTentacleChain(uint8_t* nodeWork);
inline void hostEntry_jumpToRunDeathTentacleChain(void*) {
    std::uint8_t* const obj =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uint32_t arg = static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                             ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                             ->argument);
    jumpToRunDeathTentacleChain(::kernel::ps2mem::ps2ptr<std::uint8_t>(arg));
}

// 0x4014A6C8 -- the death-tentacle child entry runDeathTentacleChain creates (0x4014a2d4);
// its a0 is the child work it sets through setScriptObjArgument (0x4014a35c).
inline void jumpToWaitOwnerThenLoopUpdate(std::uint8_t* nodeWork);
inline void hostEntry_jumpToWaitOwnerThenLoopUpdate(void*) {
    std::uint8_t* const obj =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uint32_t arg = static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                             ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                             ->argument);
    jumpToWaitOwnerThenLoopUpdate(::kernel::ps2mem::ps2ptr<std::uint8_t>(arg));
}

// 0x401481A0 -- the "boot_weakpoint_effect" task boot_weakpoint_effect creates (0x40147C08);
// its a0 is the weakpoint slot gcCreateScriptObj stores at script class +0x24.
inline void runScriptStateMachine(std::uintptr_t glowSlotAddr);
inline void hostEntry_runScriptStateMachine(void*) {
    std::uint8_t* const obj =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uint32_t arg = static_cast<std::uint32_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                             ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                             ->argument);
    runScriptStateMachine(reinterpret_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<std::uint8_t>(arg)));
}

[[noreturn]] inline void gameMainLoop();
inline void hostEntry_gameMainLoop(void*) {
    gameMainLoop();
}

inline void hostEntry_gameLoopSimpleUpdate(void*) {
    gameLoopSimpleUpdate();
}

inline void hostEntry_gameLoopPathUpdate(void*) {
    gameLoopPathUpdate();
}

inline void hostEntry_gameLoopPlayerAndEffects(void*) {
    gameLoopPlayerAndEffects();
}

inline void commonTaskLoop();  // boot/game_loop.h, the "common_task"
inline void hostEntry_commonTaskLoop(void*) {
    commonTaskLoop();
}

inline void hostEntry_gameLoopCameraManager(void*) {
    gameLoopCameraManager();
}

[[noreturn]] inline void st_stageboundary();
inline void hostEntry_st_stageboundary(void*) {
    st_stageboundary();
}

// 0x401100a8 st_camfinalizer (p7) — the camera finalizer task. Its body lives in
// camera/st_camfinalizer.h, which is included
// via camera.h after this file — forward decl needed.
[[noreturn]] inline void st_camfinalizer();
inline void hostEntry_st_camfinalizer(void*) {
    st_camfinalizer();
}

inline void nico_soundScriptStart();
inline void hostEntry_nico_soundScriptStart(void*) {
    nico_soundScriptStart();
}

inline void hostEntry_gameLoopCameraObjectUpdate(void*) {
    gameLoopCameraObjectUpdate();
}

// st_gameflow (0x401145A0) takes no argument: its first use of a0 is the write at 0x401145F8.
inline void hostEntry_st_gameflow(void*) {
    ::gamecore::st_gameflow();
}

inline void st_reloadtask();
inline void hostEntry_st_reloadtask(void*) {
    st_reloadtask();
}

inline void bgmScriptThreadEntry();
inline void hostEntry_bgmScriptThreadEntry(void*) {
    bgmScriptThreadEntry();
}

inline void scriptLoopProcessPlayer();
inline void hostEntry_scriptLoopProcessPlayer(void*) {
    scriptLoopProcessPlayer();
}
}  // namespace gamecore
