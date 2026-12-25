#pragma once
// Fiber entries of ported GAMECORE bodies, each `void(void*)` for the host scheduler. Most bodies
// arrive later in this TU (gamecore_active.h); these declarations repeat their definitions exactly.

inline void arrowManagerInit();                                              // demo/arrow_manager.h
inline void arrowProjectileUpdateLoop();                                     // player/weapon/arrow_projectile_update.h
inline void waitSheetAndShowCaption(::gamecore::ScrEventDemoManager* slot);  // motion/motion_list_load_request.h

namespace gamecore {
inline void chooseLangScript(uint64_t work);          // boot/boot_scripts.h
inline void st_boss_status();                         // boss/boss_stage_init.h
inline void demo_battle();                            // demo/demo_battle.h
inline void scrEventDemoManagerBody(void* slotAddr);  // demo/demo_manager.h
inline void scrDemoManagerFiber(void* scriptObjArg);  // demo/demo_manager_movie_skip.h
inline void st_dispcaptiontable(uint32_t node);       // ui/caption_display.h
inline void st_dispcaption(uint32_t line);            // ui/caption_display.h
inline void st_boss_dead(void* taskData);             // gameflow/boss_flow.h
inline void rootscripttest();                         // script/script_tasks/rootscripttest.h
inline void endingAdpcmSeqTask();                     // audio/ending_adpcm.h
inline void endingAdpcmStopTask(uint32_t slotAddr);   // audio/ending_adpcm.h
inline void endingNoWeaponChangeTask();               // gameflow/st_endingflow.h

// endingflow_create_adpcm_tick_proc's child reads no argument.
inline void aom_hostEntry_endingAdpcmSeqTask(void*) {
    endingAdpcmSeqTask();
}
// gcCreateScriptObj's a1, the ADPCM slot, arrives as `work`.
inline void aom_hostEntry_endingAdpcmStopTask(void* work) {
    endingAdpcmStopTask(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work)));
}
// st_endingflow's field-segment child reads no argument.
inline void aom_hostEntry_endingNoWeaponChangeTask(void*) {
    endingNoWeaponChangeTask();
}

inline void aom_hostEntry_chooseLangScript(void*) {
    chooseLangScript(hostSubThreadEntryArgU64());
}

inline void aom_hostEntry_st_boss_status(void*) {
    st_boss_status();
}

inline void aom_hostEntry_arrowManagerInit(void*) {
    ::arrowManagerInit();
}

// arrowManagerInit jumps to the projectile loop with no argument.
inline void aom_hostEntry_arrowProjectileUpdateLoop(void*) {
    ::arrowProjectileUpdateLoop();
}

// demo_battle, the shrine demo's script-layout object (type 11), reads no argument (0x40158654
// isysGetThisSubThread is its first use of state).
inline void aom_hostEntry_demo_battle(void*) {
    ::gamecore::demo_battle();
}

// _gcCreateChildScriptObj's p2 (the demo slot) arrives as `work`.
inline void aom_hostEntry_scrEventDemoManager(void* work) {
    scrEventDemoManagerBody(work);
}

// _gcCreateChildScriptObj's p2 (the script object) arrives as `work`.
inline void aom_hostEntry_scrDemoManager(void* work) {
    scrDemoManagerFiber(work);
}

// The caption node (28 bytes) and the caption line (52 bytes) arrive as `work`.
inline void aom_hostEntry_st_dispcaptiontable(void* work) {
    const uint32_t node = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    std::fprintf(stderr, "[caption] table task node=0x%08x ref=0x%08x priority=%d\n", node,
                 ::kernel::ps2mem::ps2ptr<uint32_t>(node)[0], ::kernel::ps2mem::ps2ptr<int32_t>(node)[3]);
    st_dispcaptiontable(node);
}
inline void aom_hostEntry_st_dispcaption(void* work) {
    const uint32_t line = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    std::fprintf(stderr, "[caption] line texture=0x%08x row=%u\n", ::kernel::ps2mem::ps2ptr<uint32_t>(line)[0],
                 ::kernel::ps2mem::ps2ptr<uint32_t>(line)[3]);
    st_dispcaption(line);
}

// a0 is the one argument st_boss_dead reads (40187c88 `daddu s8,a0,zero`).
inline void aom_hostEntry_st_boss_dead(void* work) {
    st_boss_dead(work);
}

// gcCreateScriptObj's parent (the event-demo slot) arrives as `work`.
inline void aom_hostEntry_waitSheetAndShowCaption(void* work) {
    ::waitSheetAndShowCaption(static_cast<::gamecore::ScrEventDemoManager*>(work));
}

inline void aom_hostEntry_rootscripttest(void*) {
    rootscripttest();
}

// The camera-orient task's work block is its script class +0x24 (gamecore/demo/camera_orient_task.h).
inline void aom_hostEntry_cameraOrientTask(void*) {
    const int32_t self = ::kernel::isysGetThisSubThread();
    const int32_t work = reinterpret_cast<const ::manager::ScriptClassHeader*>(
                             ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))))
                             ->argument;
    std::fprintf(stderr,
                 "[cam-orient-spawn] camera-orient task obj=0x%08x fiber=%d work=0x%08x "
                 "(entry 0x401103A8 -> host body)\n",
                 static_cast<unsigned>(self), ::kernel::platform::getKernelPlatform().threading.currentThread,
                 static_cast<unsigned>(work));
    aom_cameraOrientTask(work);
}
}  // namespace gamecore
