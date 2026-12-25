#pragma once

// from src/gamecore/gamecore.h (was lines 44-114)

namespace gamecore {
inline void gameModeInit();                     // gameflow/game_mode.h
inline void initGcGlobalVarGroups();         // 0x4010B260
inline void accumulateTimingAndUpdate();     // 0x4010B178
inline void reinitNicoEntityWithTimer();     // 0x4010C168 -- boot/game_loop.h
inline void updateFrameTimersAndCounters();  // 0x4010B9A8
inline void storeCurrentClock();             // 0x4010BA48 — game_main_loop_script_...h:176
inline void updateGlobalTimestamp();         // 0x4010B9F8 — game_main_loop_script_...h:159
extern uint32_t* g_stageDataBase;               // &SH_StageDataDEFAULT (link_globals.cpp)
}  // namespace gamecore
namespace manager {
inline void sheetMgrCreateStageIndexSkipInfo(int stageCount);  // asset/sheet_mgr_requests.h
}  // namespace manager

// Exact port of initgc (RETAIL GAMECORE 0x4010BD80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B3C0 -- creates the sheet manager's stage skip info; the time-scale rebase is inline
// UPGRADED: mods -- initgc is hookable
// UNRECOVERABLE: the RETURN TYPE.  The function ends in a tail `j` into iosPadEntryTickFunc, so
// whatever that callee leaves in v0 is what this function returns, and a `void` function whose
// last statement is a call compiles to a byte-identical tail jump.  CHOICE: `void` -- its sole
// caller `gamecore()` discards v0, and the callee iosPadEntryTickFunc is itself void.
//
// `::kernel::` / `::manager::` / `::gamecore::` are spelled out because THIS FUNCTION IS AT
// GLOBAL SCOPE (this file's `namespace gamecore` block closes above).
inline void initgc() {
    AOM_MOD_HOOK(initgc);
    auto* const gv = gcGlobal();

    gv->rootPtn = ::kernel::rootPtn;                                    // 4010bdb8 (delay)
    ::kernel::iosInitRandom(9.43559933f);                               // 4010bdb4, f12 = 0x4116F837
    ::gamecore::gameModeInit();                                         // 4010bdbc
    // 4010bdc4 initmanager and 4010be70 graphInit: the host runs both from runtime.h before
    // GAMECORE starts.
    ::manager::sheetMgrCreateStageIndexSkipInfo(
        static_cast<int>(::gamecore::g_stageDataBase[3]));  // 4010bdd0, a0 = *(&SH_StageDataDEFAULT + 0xC)
    ::manager::usbdevInit();                                // 4010bdd8
    ::manager::InitPadHistory();                            // 4010bde0
    ::manager::initMcManager(                               // 4010bdfc
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::gamecore::mcFileTable)),  // a0 4010bdf8
        static_cast<std::int32_t>(cell::gamecore::mcOptionDataList),             // a1 4010be00 (delay)
        static_cast<std::int32_t>(cell::gamecore::mcGameDataList));              // a2 4010bdf4
    ::gamecore::initGcGlobalVarGroups();                                         // 4010be04

    // 4010be0c..74: accumulateTimingAndUpdate's rebase, inline; the first factor is formed
    // from +0x19C before the +0x1A0 store.
    const std::int32_t gameScale = static_cast<std::int32_t>(gv->gameTimeScaleRatio * 256.0f);  // 4010be0c..34 cvt.w.s
    const float animeScale = defaultGameAnimeTimeScaleRatio();                                  // 4010be20
    gv->currentGameAnimeTimeScaleRatio = animeScale;                                            // 4010be2c
    gv->targetGameAnimeTimeScaleRatio = animeScale;                                             // 4010be38
    gv->animeTickOffset = gv->animeTick + gv->animeTickOffset;                                  // 4010be3c
    *reinterpret_cast<std::int32_t*>(&gv->gameAnimeTimeScaleSpeed) = 0;                         // 4010be40
    const std::uint64_t game =
        gv->curTick * static_cast<std::uint64_t>(static_cast<std::int64_t>(gameScale));  // 4010be44 __muldi3
    const std::uint64_t anime =
        (game >> 8) * static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(
                          gv->currentGameAnimeTimeScaleRatio * 256.0f)));  // 4010be4c..60 __muldi3
    gv->animeTick = 0;                                                     // 4010be68
    gv->animeTickBase = anime >> 8;                                        // 4010be74 (delay)

    ::gamecore::optionFlagInit();   // 4010be78
    ::manager::initScriptSystem();  // 4010be80

    ::kernel::iosSetISchedulerSubthreadTask(  // 4010be8c
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::execScript))));

    ::kernel::iosSetIStartFunc(                                                  // 4010be98
        reinterpret_cast<void*>(&::gamecore::reinitNicoEntityWithTimer));     // 0x4010C168
    ::kernel::iosSetIFinishFunc(                                                 // 4010bea4
        reinterpret_cast<void*>(&::gamecore::updateFrameTimersAndCounters));  // 0x4010C1B0
    ::kernel::iosSetDlTransFunc(                                                 // 4010beb0
        reinterpret_cast<void*>(&::gamecore::storeCurrentClock));             // 0x4010C250
    ::kernel::iosSetGpFinishFunc(                                                // 4010bebc
        reinterpret_cast<void*>(&::gamecore::updateGlobalTimestamp));         // 0x4010C200

    ::kernel::iosSetIVSyncMode(0);  // 4010bec4

    ::kernel::iosPadEntryTickFunc(                              // 4010bee0 j (tail)
        reinterpret_cast<void*>(&::manager::EntryPadHistory));  // 4010becc / 4010bed4
}

// Exact port of getGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010B828)
// UPGRADED: mods -- getGameAnimeTimeScaleRatio is hookable
inline void* getGameAnimeTimeScaleRatio() {
    AOM_MOD_HOOK(getGameAnimeTimeScaleRatio);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::gameAnimeTimeScaleRatioPreview));
}

namespace gamecore {
inline void ChangeGameAnimeTimeScaleRatio(float target, float transitionTime);
}
// Exact port of setGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010B860)
// a tail-call to ChangeGameAnimeTimeScaleRatio(*(float*)0x40209394, 0.0f) -- `lwc1 f12,-27756(v0)` at
// 0x4010B870 re-reads the live cell (0x4010B838 and 0x4010B850 write it), and f13 is zeroed.
// UPGRADED: mods -- setGameAnimeTimeScaleRatio is hookable
inline void setGameAnimeTimeScaleRatio() {
    AOM_MOD_HOOK(setGameAnimeTimeScaleRatio);
    ::gamecore::ChangeGameAnimeTimeScaleRatio(defaultGameAnimeTimeScaleRatio(), 0.0f);
}

// Exact port of getFrameRateMode (PREVIEW GAMECORE 0x4010B890)
// UPGRADED: mods -- getFrameRateMode is hookable
inline void* getFrameRateMode() {
    AOM_MOD_HOOK(getFrameRateMode);
    return reinterpret_cast<void*>(&frameRateMode());
}

namespace gamecore {
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);
}
