#pragma once
#include "../../gamecore/boot/initgcchartest/initgcchartest_decls.h"

inline void startSpriteMenuAnimAndWait(int* doneFlag);  // 0x40115DB8, global scope
// Seamless-stage chip tasks, defined at global scope (stage/grid_object_spawn.h,
// stage/seamless_stage_obj_init.h).
inline void modifyGridTileStatesLine(uint64_t paramsAddr);  // 0x4011C568
inline void spawnObjectWithCallback(uint64_t paramsAddr);   // 0x40120600
inline void stageTexLoadTask(uint64_t paramsAddr);          // 0x40121698
inline void stageTexUnloadTask(uint64_t paramsAddr);        // 0x40121720
inline void unregisterDisplayObject(int nodeAddr);          // 0x40121AE8

inline void unagiBossMainThread(uint32_t* work);  // gamecore/boss/eel.h
inline void nico_kirinBossStart();                // gamecore/boss/kirin.h
inline void nico_yamori2Start();                  // gamecore/boss/yamori.h
inline void nico_tortoiseBossStart();             // gamecore/boss/tortoise.h
namespace gamecore {

// Host stand-in for `lq a0,192(sp)` (KERNEL 0x4001C1AC): the a0 the running fiber's
// script object was started with.  isysWakeupSubThread sets currentThread before each resume,
// so inside a fiber this names that fiber's record.
inline std::int32_t hostSubThreadEntryArg() {
    auto& t = ::kernel::platform::getKernelPlatform().threading;
    const int id = t.currentThread;
    if (id <= 0 || id >= ::kernel::platform::MAX_THREADS)
        return 0;
    return t.threads[id].entryArg;
}

inline void addStageSlotRefByIndex(std::uint64_t stage_index);      // 0x40129820
inline void releaseStageSlotRefByIndex(std::uint64_t stage_index);  // 0x40129938
inline void addStageSlotRefPacked(std::int32_t packed);             // 0x40129A00
inline void releaseStageSlotRefPacked(std::int32_t packed);         // 0x40129B38
inline void addStageSlotRefSplit(std::int32_t packed);              // 0x40129D20
inline void releaseStageSlotRefFinal(std::uint64_t stage_index);    // 0x40129E40
inline void initiateStageLoad(std::int32_t packed);                 // 0x40123360
inline void handleStageUnload(std::int32_t packed);                 // 0x40123560

inline std::uint64_t hostSubThreadEntryArgU64() {
    return static_cast<std::uint64_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()));
}

inline void hostEntry_addStageSlotRefByIndex(void*) {
    addStageSlotRefByIndex(hostSubThreadEntryArgU64());
}
inline void hostEntry_releaseStageSlotRefByIndex(void*) {
    releaseStageSlotRefByIndex(hostSubThreadEntryArgU64());
}
inline void hostEntry_addStageSlotRefPacked(void*) {
    addStageSlotRefPacked(hostSubThreadEntryArg());
}
inline void hostEntry_releaseStageSlotRefPacked(void*) {
    releaseStageSlotRefPacked(hostSubThreadEntryArg());
}
inline void hostEntry_addStageSlotRefSplit(void*) {
    addStageSlotRefSplit(hostSubThreadEntryArg());
}
inline void hostEntry_releaseStageSlotRefFinal(void*) {
    releaseStageSlotRefFinal(hostSubThreadEntryArgU64());
}
inline void hostEntry_initiateStageLoad(void*) {
    initiateStageLoad(hostSubThreadEntryArg());
}
inline void hostEntry_handleStageUnload(void*) {
    handleStageUnload(hostSubThreadEntryArg());
}

// The seamless-stage display chain: the
// stream task takes no argument; the six chip tasks take createScriptObj's a1 block in a0.
inline void cameraGridTrackingLoop();                 // 0x4011F090
inline void removeGridTileObject(uint64_t tileWork);  // 0x4011C8F0
inline void hostEntry_seamlessStreamTask(void*) {
    cameraGridTrackingLoop();
}
inline void hostEntry_chipUnloadTask(void*) {
    removeGridTileObject(hostSubThreadEntryArgU64());
}
inline void hostEntry_chipLoadTask(void*) {
    ::modifyGridTileStatesLine(hostSubThreadEntryArgU64());
}
inline void hostEntry_chipCreateTask(void*) {
    ::spawnObjectWithCallback(hostSubThreadEntryArgU64());
}
inline void hostEntry_stageTexLoadTask(void*) {
    ::stageTexLoadTask(hostSubThreadEntryArgU64());
}
inline void hostEntry_stageTexUnloadTask(void*) {
    ::stageTexUnloadTask(hostSubThreadEntryArgU64());
}
inline void hostEntry_chipDeleteTask(void*) {
    ::unregisterDisplayObject(hostSubThreadEntryArg());
}

inline void unlinkAllSeamlessStageObjectsTask(std::int32_t* work);  // 0x40124E00, stage/seamless_stage_unload.h
inline void hostEntry_unlinkAllSeamlessStageObjectsTask(void*) {
    unlinkAllSeamlessStageObjectsTask(reinterpret_cast<std::int32_t*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}

inline void demoCleanupStageDataRef(std::uint32_t segmentIndex);  // 0x401B7760
inline void hostEntry_demoCleanupStageDataRef(void*) {
    demoCleanupStageDataRef(static_cast<std::uint32_t>(hostSubThreadEntryArg()));
}

// st_gameflow's game-over arm (0x40115328 gcCreateScriptObj) hands a1 = its completion cell, which
// the entry receives as a0; the host gcCreateScriptObj keeps that pointer as the fiber's work.
inline void hostEntry_startSpriteMenuAnimAndWait(void* work) {
    ::startSpriteMenuAnimAndWait(static_cast<int*>(work));
}

inline void stageSegmentStreamTask();  // 0x40127AF0
inline void hostEntry_stageSegmentStreamTask(void*) {
    stageSegmentStreamTask();
}

inline void nico_SmallNamazuStart();  // 0x401A6088
inline void hostEntry_nico_SmallNamazuStart(void*) {
    nico_SmallNamazuStart();
}

// nico_SmallKiteStart (PREVIEW GAMECORE 0x401989D8) -- the small kite's AI entry; no argument
// (its first act is `jal isysGetThisSubThread`). Its tail jumps to the frame body 0x401980C0.
// Body: gamecore/ai/nico_small_kite_start.h.
inline void nico_SmallKiteStart();  // 0x401989D8
inline void hostEntry_nico_SmallKiteStart(void*) {
    nico_SmallKiteStart();
}
// The small-animal starts read no a0 (each fetches its object with isysGetThisSubThread) and tail-jump
// to their frame loop. The lizard bodies are at global scope (wildlife/lizard.h), the kame's in gamecore.
inline void nico_SmallKiteSpecialStart();  // 0x40198B28, ai/kite_ai.h
inline void hostEntry_nico_SmallKiteSpecialStart(void*) {
    nico_SmallKiteSpecialStart();
}
// Its tail spells the frame body by address (j isysJumpSubThread, a0 = 0x401980C0, a1 = work).
inline void smallKiteFrameBody(std::uint8_t* work);  // 0x401980C0
inline void hostEntry_smallKiteFrameBody(void* work) {
    smallKiteFrameBody(static_cast<std::uint8_t*>(work));
}
inline void nico_SmallBatStart();  // 0x4018F1A8
inline void hostEntry_nico_SmallBatStart(void*) {
    nico_SmallBatStart();
}
// The bat start's tail spells its frame loop by address (j isysJumpSubThread, a0 = 0x4018EAC8, a1 = work).
inline void characterAIMainLoop(std::uint8_t* work);  // 0x4018EAC8, character/character_aimain_loop.h
inline void hostEntry_characterAIMainLoop(void* work) {
    characterAIMainLoop(static_cast<std::uint8_t*>(work));
}
inline void nico_SmallKiteMinoStart();  // 0x4019AE30, wildlife/small_animals.h
inline void hostEntry_nico_SmallKiteMinoStart(void*) {
    nico_SmallKiteMinoStart();
}
// The Mino kite start's tail spells its frame loop by address (j isysJumpSubThread, a0 = 0x4019A648).
inline void minoKiteFrameBody(std::uint8_t* work);  // 0x4019A648, wildlife/mino_kite_frame_body.h
inline void hostEntry_minoKiteFrameBody(void* work) {
    minoKiteFrameBody(static_cast<std::uint8_t*>(work));
}
inline void nico_SmallKameStart();  // 0x4019FA98, wildlife/small_animals.h
inline void hostEntry_nico_SmallKameStart(void*) {
    nico_SmallKameStart();
}
}  // namespace gamecore
inline void nico_SmallLizardStart();      // 0x4019FB80
inline void nico_SmallLizardTailStart();  // 0x401A0198
namespace gamecore {
inline void hostEntry_nico_SmallLizardStart(void*) {
    ::nico_SmallLizardStart();
}
inline void hostEntry_nico_SmallLizardTailStart(void*) {
    ::nico_SmallLizardTailStart();
}
// nico_SmallKiteAdvertiseStart (PREVIEW GAMECORE 0x40198CB0) -- the title-attract kite; no argument.
// Body: gamecore/wildlife/small_kite_special_path.h.
inline void nico_SmallKiteAdvertiseStart();  // 0x40198CB0
inline void hostEntry_nico_SmallKiteAdvertiseStart(void*) {
    nico_SmallKiteAdvertiseStart();
}

// nico_swordstart (PREVIEW GAMECORE 0x401AD470) -- the sword object's (type 11) AI entry. It takes
// no argument: its first act is `jal isysGetThisSubThread`. Body: gamecore/player/sword_start.h.
inline void nico_swordstart();  // 0x401AD470
inline void hostEntry_nico_swordstart(void*) {
    nico_swordstart();
}

// nico_weaponstart (PREVIEW GAMECORE 0x401B4708) -- the bow weapon object's (type 11) AI entry; no
// argument. Body: gamecore/player/weapon/weapon_object.h.
inline void nico_weaponstart();  // 0x401B4708
inline void hostEntry_nico_weaponstart(void*) {
    nico_weaponstart();
}

// weaponFrameUpdateLoop (PREVIEW GAMECORE 0x401ACB48) -- the "boss_search_collision_effect" fiber
// computeScalarLerpNormalizeChain creates at 0x401ACF74; a0 is its .bss work block.
// Body: gamecore/player/weapon/weapon_frame_update.h.
inline void weaponFrameUpdateLoop(std::uint32_t workAddr);  // 0x401ACB48
inline void hostEntry_weaponFrameUpdateLoop(void*) {
    weaponFrameUpdateLoop(static_cast<std::uint32_t>(hostSubThreadEntryArg()));
}

}  // namespace gamecore

inline void segmentVariationSwapTask(std::int32_t variation);  // 0x40124770

namespace gamecore {
inline void hostEntry_segmentVariationSwapTask(void*) {
    ::segmentVariationSwapTask(hostSubThreadEntryArg());
}
}  // namespace gamecore

// fsEffectScriptFiber and fsEffectPlayModeFiber -- the fs-effect
// fibers fsEffectCreateSetScript / ...SheetSeg and ...WithPlayMode create. a0 is createScriptObj's second
// lane: the effect record, or the {record, play-mode byte address} block.
// Bodies: manager/effects/fs_effect_default.h, at GLOBAL scope.
inline void fsEffectScriptFiber(int32_t record);
inline void fsEffectPlayModeFiber(int32_t block);

namespace gamecore {
inline void hostEntry_fsEffectFiber(void*) {
    ::fsEffectScriptFiber(hostSubThreadEntryArg());
}
inline void hostEntry_fsEffectPlayModeFiber(void*) {
    ::fsEffectPlayModeFiber(hostSubThreadEntryArg());
}
}  // namespace gamecore

// stepValueToGoal (PREVIEW GAMECORE 0x4013C1E8) -- the CLUT-alpha fade child bootTexAlphaAnim
// (0x4013E060) creates; a0 is its context block. Body: gamecore/math/step_value_to_goal.h (GLOBAL scope).
inline void stepValueToGoal(uint32_t* animWork);  // 0x4013C1E8

namespace gamecore {
inline void hostEntry_stepValueToGoal(void*) {
    ::stepValueToGoal(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(hostSubThreadEntryArg())));
}
}  // namespace gamecore

// windowUpdateThread (PREVIEW MANAGER 0x402CD9A8) -- the window sub-thread windowCreate hands
// CreateWindowObj. It takes no argument. Body: manager/window/window_update_thread.h.
namespace manager {
inline void windowUpdateThread();
}

namespace gamecore {
inline void hostEntry_windowUpdateThread(void*) {
    ::manager::windowUpdateThread();
}
}  // namespace gamecore

// moviePlayScriptEntry (RETAIL MANAGER 0x402F1D98) -- mpegStart's script object; no argument.
// Body: manager/video/play_pss.h.
namespace manager {
inline void moviePlayScriptEntry();
}

namespace gamecore {
inline void hostEntry_moviePlayScriptEntry(void*) {
    auto& vintr = ::kernel::platform::getKernelPlatform().vintr;
    vintr.movieClock50 = true;
    ::manager::moviePlayScriptEntry();
    vintr.movieClock50 = false;
}
}  // namespace gamecore

namespace gamecore {
inline void hostEntry_bootMcCheckAndSceLogoSequence(void*) {
    ::bootMcCheckAndSceLogoSequence(
        reinterpret_cast<int*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hostSubThreadEntryArg()))));
}
}  // namespace gamecore

inline void runPlayerHpDrainLoop(void* arg);  // a0 = the start argument
inline void execCallbackLoop();               // 0x401A6BF8, arity 0
inline void nico_mammosBossStart();           // 0x4015BB28, arity 0 (boss/mammoth.h, global scope)

namespace gamecore {
// Valus: 0x401690F0 is spawned (arity 0) and tail-jumps 0x401691c8 to 0x40169460 with a1 = the
// 0x41A0 character work.
inline void nico_BossMinotaurAStart();
inline void taskMinotaurABossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_BossMinotaurAStart(void*) {
    nico_BossMinotaurAStart();
}
inline void hostEntry_taskMinotaurABossScriptLoop(void* work) {
    taskMinotaurABossScriptLoop(static_cast<uint32_t*>(work));
}
inline void nico_BossMinotaurStart();
inline void taskMinotaurBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_BossMinotaurStart(void*) {
    nico_BossMinotaurStart();
}
inline void hostEntry_taskMinotaurBossScriptLoop(void* work) {
    taskMinotaurBossScriptLoop(static_cast<uint32_t*>(work));
}
inline void nico_BossMinotaurCStart();
inline void taskMinotaurCBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_BossMinotaurCStart(void*) {
    nico_BossMinotaurCStart();
}
inline void hostEntry_taskMinotaurCBossScriptLoop(void* work) {
    taskMinotaurCBossScriptLoop(static_cast<uint32_t*>(work));
}
// Bird: arity 0; jumps to continuousDistanceTracker with a1 = the character work.
inline void nico_birdBossStart();
[[noreturn]] inline void continuousDistanceTracker(std::int32_t work);
inline void hostEntry_nico_birdBossStart(void*) {
    nico_birdBossStart();
}
inline void hostEntry_continuousDistanceTracker(void* work) {
    continuousDistanceTracker(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work)));
}
// Dormin: arity 0; jumps to runPlayerHpDrainLoop with a1 = the character work.
inline void nico_dorminStart();
inline void hostEntry_nico_dorminStart(void*) {
    nico_dorminStart();
}
// Tortoise: arity 0; jumps to nico_bossTortoiseAIMain with a1 = the character work.
inline void hostEntry_nico_tortoiseBossStart(void*) {
    ::nico_tortoiseBossStart();
}
inline void nico_bossTortoiseAIMain(void* work);  // gamecore/boss/tortoise.h
inline void hostEntry_bossTortoiseAIMain(void* work) {
    nico_bossTortoiseAIMain(work);
}
// Yamori2: arity 0; jumps to runBossAttackCounterLoop with a1 = the character work.
inline void runBossAttackCounterLoop(uint32_t* bossWork);
inline void hostEntry_nico_yamori2Start(void*) {
    ::nico_yamori2Start();
}
inline void hostEntry_runBossAttackCounterLoop(void* work) {
    runBossAttackCounterLoop(static_cast<uint32_t*>(work));
}
// Kirin: arity 0; jumps to taskKirinBossScriptLoop with a1 = the character work.
inline void taskKirinBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_kirinBossStart(void*) {
    ::nico_kirinBossStart();
}
inline void hostEntry_taskKirinBossScriptLoop(void* work) {
    taskKirinBossScriptLoop(static_cast<uint32_t*>(work));
}
// Unagi: arity 0; jumps to unagiBossMainThread with a1 = the character work.
inline void nico_unagiBossStart();
inline void hostEntry_nico_unagiBossStart(void*) {
    nico_unagiBossStart();
}
inline void hostEntry_unagiBossMainThread(void* work) {
    ::unagiBossMainThread(static_cast<uint32_t*>(work));
}
// Malus (Buddha): arity 0; jumps to runBossScriptLoop (0x4013EF78) with a1 = the character work.
inline void nico_buddhaStart();
inline void runBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_buddhaStart(void*) {
    nico_buddhaStart();
}
inline void hostEntry_runBossScriptLoop(void* work) {
    runBossScriptLoop(static_cast<uint32_t*>(work));
}
// The ending's guards (GUARD_A_P..GUARD_E_P) and shaman (SHAMAN_P): arity 0; A jumps to taskPathControlGaze,
// B and D to taskGuardMainLoop, the shaman to nico_shamanMain, each with a1 = the character work.
inline void nico_guardAStart();
inline void nico_guardBStart();
inline void nico_guardCStart();
inline void nico_guardDStart();
inline void nico_guardEStart();
inline void nico_shamanStart();
inline void taskPathControlGaze(std::uintptr_t guardWorkAddr);
inline void taskGuardMainLoop(std::uintptr_t guardWorkAddr);
inline void nico_shamanMain(std::uintptr_t shamanWorkAddr);
inline void hostEntry_nico_guardAStart(void*) {
    nico_guardAStart();
}
inline void hostEntry_nico_guardBStart(void*) {
    nico_guardBStart();
}
inline void hostEntry_nico_guardCStart(void*) {
    nico_guardCStart();
}
inline void hostEntry_nico_guardDStart(void*) {
    nico_guardDStart();
}
inline void hostEntry_nico_guardEStart(void*) {
    nico_guardEStart();
}
inline void hostEntry_nico_shamanStart(void*) {
    nico_shamanStart();
}
inline void hostEntry_taskPathControlGaze(void* work) {
    taskPathControlGaze(reinterpret_cast<std::uintptr_t>(work));
}
inline void hostEntry_taskGuardMainLoop(void* work) {
    taskGuardMainLoop(reinterpret_cast<std::uintptr_t>(work));
}
inline void hostEntry_nico_shamanMain(void* work) {
    nico_shamanMain(reinterpret_cast<std::uintptr_t>(work));
}
// Cerberus: arity 0; jumps to runBossScriptLoopSimple (0x40140A28) with a1 = the character work.
inline void runBossScriptLoopSimple(uint32_t* bossWork);
inline void hostEntry_runBossScriptLoopSimple(void* work) {
    runBossScriptLoopSimple(static_cast<uint32_t*>(work));
}
// Leo: arity 0; jumps to the host bossControlThread directly.
inline void nico_leoBossStart();
inline void hostEntry_nico_leoBossStart(void*) {
    nico_leoBossStart();
}
inline void leoTorch();
inline void hostEntry_leoTorch(void*) {
    leoTorch();
}
// Snake C: arity 0; jumps to runBossScriptLoopWithAttacks through its handle.
inline void runBossScriptLoopWithAttacks(uint32_t* bossWork);
inline void hostEntry_nico_snakeCBossStart(void*) {
    ::nico_snakeCBossStart();
}
inline void hostEntry_runBossScriptLoopWithAttacks(void* work) {
    runBossScriptLoopWithAttacks(static_cast<uint32_t*>(work));
}
// Pelagia: nico_poseidonBossStart jumps to bossScriptTaskLoop (0x40192E20) through its handle.
inline void bossScriptTaskLoop(uint32_t* bossWork);
inline void hostEntry_bossScriptTaskLoop(void* work) {
    bossScriptTaskLoop(static_cast<uint32_t*>(work));
}
inline void nico_volatileDefaultAI();
inline void hostEntry_nico_volatileDefaultAI(void*) {
    nico_volatileDefaultAI();
}
inline void nico_optBoneParentScaleUpdateScript();
inline void hostEntry_nico_optBoneParentScaleUpdateScript(void*) {
    nico_optBoneParentScaleUpdateScript();
}
// Narga: arity 0; jumps to nargaHeadTaskLoop with a1 = the character work.
inline void nico_nargaBossStart();                            // gamecore/boss/narga.h
[[noreturn]] inline void nargaHeadTaskLoop(uint32_t* param);  // gamecore/script/scr_data_ctrl.h
inline void hostEntry_nico_nargaBossStart(void*) {
    nico_nargaBossStart();
}
inline void hostEntry_nargaHeadTaskLoop(void* work) {
    nargaHeadTaskLoop(static_cast<uint32_t*>(work));
}

// The EEL blood OUT task: bootEelBloodOut spawns it with a1 = the OUT animation definition.
inline void taskEelBloodOutAboveWater(uint32_t outDef);
inline void hostEntry_taskEelBloodOutAboveWater(void* outDef) {
    taskEelBloodOutAboveWater(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outDef)));
}

// Gaius: 0x4015A428, arity 0; tail-jumps 0x4015A59C to 0x4015AC28 with a1 = the character work.
inline void nico_KnightBossStart();
inline void taskKnightBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_KnightBossStart(void*) {
    nico_KnightBossStart();
}
inline void hostEntry_taskKnightBossScriptLoop(void* work) {
    taskKnightBossScriptLoop(static_cast<uint32_t*>(work));
}

// Quadratus: 0x4015BB28, arity 0; tail-jumps 0x4015BC08 to 0x4015BC10 with a1 = the character work.
inline void taskMammosBossScriptLoop(uint32_t* bossWork);
inline void hostEntry_nico_mammosBossStart(void*) {
    ::nico_mammosBossStart();
}
inline void hostEntry_taskMammosBossScriptLoop(void* work) {
    taskMammosBossScriptLoop(static_cast<uint32_t*>(work));
}

// 0x4013E320, arity 0: the per-frame geometry task of layout objects such as MINOTAUR_WEAPON.
inline void nico_updatescript();
inline void hostEntry_nico_updatescript(void*) {
    nico_updatescript();
}

inline void nico_missile1start(uint32_t missileType);
inline void hostEntry_nico_missile1start(void*) {
    nico_missile1start(static_cast<uint32_t>(hostSubThreadEntryArg()));
}

[[noreturn]] inline void nico_clothdrive();
inline void hostEntry_nico_clothdrive(void*) {
    nico_clothdrive();
}

inline void nico_demoCharaScaleSync();
inline void hostEntry_nico_demoCharaScaleSync(void*) {
    nico_demoCharaScaleSync();
}

inline void nico_poseidonStart();
inline void hostEntry_nico_poseidonStart(void*) {
    nico_poseidonStart();
}

inline void nico_cerberusRStart();
inline void hostEntry_nico_cerberusRStart(void*) {
    nico_cerberusRStart();
}

// 0x401567F8 st_nico_horseBridle -- spawned, a0 = the object's start argument (0x4015680C daddu s1,a0).
// Body: horse/player_horse_riding_control.h.
inline void st_nico_horseBridle(void* param);
inline void hostEntry_st_nico_horseBridle(void*) {
    st_nico_horseBridle(reinterpret_cast<void*>(hostSubThreadEntryArgU64()));
}
inline void hostEntry_runPlayerHpDrainLoop(void*) {
    ::runPlayerHpDrainLoop(reinterpret_cast<void*>(hostSubThreadEntryArgU64()));
}
inline void hostEntry_execCallbackLoop(void*) {
    ::execCallbackLoop();
}
}  // namespace gamecore
