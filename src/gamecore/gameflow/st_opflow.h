#pragma once
// st_opflow, the title/OP1/advertise/OP2 flow.

#include <cstdint>
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/input/pad_manager_data.h"
#include <cstring>
#include <cstdlib>
#include "../../debug/debug_hooks_backend.h"    // aom_opflowWatchdog, log probes
#include <SDL.h>                                // SDL_Log (watchdog diagnostics)
#include "../../kernel/math/vu0_intrinsics.h"   // vu0::load / store / vadd_xyz
#include "../../kernel/memory/ps2_memory.h"     // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow
#include "../../kernel/isys/strhash_resolve.h"  // kernel::xff2sym::resolveExternal / MakeStrHashValue (import fix-up)
#include "../player/player_collision_check.h"   // gamecore::checkReadyPlayerCollision (0x401190F0)
#include "../ai/ai_debug.h"                     // gamecore::SetKiteAdvertiseStartFlag

#include "st_opflow_script_thread_entries.h"  // scriptMainThreadEntry, ::_omakeSelectFlagSet
#include "st_opflow_callees.h"                // SetCamFinalizerReady, gameModeSet/Cls, bgmPlay, fadeIn/fadeOut, ...
#include "st_opflow_lws_and_omake.h"
#include "../save/save_point_struct.h"

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}

void* get_game_camera(void* cameraman);                               // 0x401C5388
inline void end_stream_lws_movie_playing_game_camera(char* gameCam);  // 0x401CDF00

namespace gamecore {

void gameflowSheetMgrSplFsStart(uint64_t nameArg);  // 0x40115860
void gameflowSheetMgrSplFsEnd(uint64_t nameArg);    // 0x401158d8
void gameflowSheetMgrAllReqWait();                  // 0x401157f0
inline void SetStageManagerAreaPreload(int32_t);
inline void SetStageManagerAreaPreloadWithAreaOffset(int32_t, const float*);
inline void SetupStageManager(int32_t);
inline void gStatRestartPlayerChara();  // 0x40116620
inline void FlushStageManager(int);
inline void setDemoBar(float, float);
inline void stagemanager_loadstagecore(uint64_t, uint64_t, uint64_t, uint64_t);
inline void stagemanager_unloadstagecore(uint64_t);
inline void bgmEnvTickProckMask(uint32_t);
inline void forceLoadSeamlessStage();
inline int32_t SeamlessStageLoadComplete();
inline void* getSeamlessStageHighModelDispDistDefault();
inline void* getSeamlessStageMiddleModelDispDistDefault();
inline void YattsukeGetSeamlessAreaCenter(float*, int32_t);
inline void* get_main_cameraman();
inline void gStatRestartHorseChara();
inline void gStatReloadHorseChara();
inline void gStatLoadHorseChara(int32_t);
inline void gStatUnloadHorseChara();
inline void gStatUnloadAdvertiseHorseChara();
inline int32_t gStatGetHorseDemoStageIndex();
inline void gStatLoadPlayerAccessories();
inline uint32_t gstatBootMcChkExistIcoData();
inline void gameflowJumpOp2DemoSkip();
inline void gameflowJumpOp2DemoNoSkip();
inline int32_t gStatCheckPointLoad();
std::int32_t getGameHardMode();
inline void gameflowSetPos(void*, float, float, float, float, float, float);
inline void* getOptionDataAdrsAndSize(int32_t* outSize);
void setNowLoadingMessageDisplayFlag(int flag);
inline void pauseEventDemoManger(int enable);
inline void setHorseAIStopFlag(std::int32_t flag);
inline void setSmallManagerSystemLock(uint32_t lockValue);
inline void PauseSeamlessStageManager(int32_t pause);
inline void gameflowChangeHorse();
inline float getPlayerMaxHp();
inline void setPlayerHp(float hp);
inline float getPlayerMaxGrip();
inline void setPlayerGrip(float val);
inline void omakeGetAndSelectSet(int flag_index);
inline void endingflow_create_adpcm_tick_proc(void* self);
inline void endingflowTickAdpcmSeq(uint32_t tickParam);
inline void _gameFlagCls(uint32_t id);
inline void pauseLoadAtTitle();            // ui/pause_save_ui_backend.h
inline void titleCharacterReloadPlayer();  // ui/title_character_backend.h
inline bool aom_bossRushSkipOpening();     // ui/boss_rush_backend.h
inline void aom_skinsNewGameCoat();        // link/bridges/agro_coat.h
inline void newGameCarryApply();           // ui/new_game_carry_backend.h

// Exact port of st_opflow (RETAIL GAMECORE 0x4011CE68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40119CE0 -- backs up the option data, a PRESS_START BGM standby,
// stages 4/2 (title) and 212 (advertise), and the advertise ends on a BGM-end flag instead of a 60 s timer
// UPGRADED: options_ui -- a file chosen through the pause menu's Load is loaded before the title, as its Load Game does
// UPGRADED: player_character -- after the title, the player is loaded again if the title's Character menu changed it
// UPGRADED: boss_rush -- a Boss Rush's New Game loads no OP2 and goes straight to the arm its Start skip takes
// UPGRADED: new_game_plus -- New Game takes over the save picked on its popup's Keep Progress From row
// UPGRADED: skins -- New Game writes the coat chosen at the title after the held-button coat, so OP2 shows it
// UPGRADED: mods -- st_opflow is hookable
//   onReady   -- a0: called once after the title stage cores load, then cleared.
//   outResult -- a1: 0 after the HORSE/INTRO path, 1 after FADEOUT.
inline void st_opflow(void (*onReady)(), int32_t* outResult) {
    AOM_MOD_HOOK(st_opflow, onReady, outResult);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    int32_t* const selector = &opflowSelector();
    float* const settle = &opflowDemoTime();
    uint32_t* const opEventBits = &opFlag();
    int32_t* const horseStore = &::opflowAdvertiseDemoStat();
    int32_t* const op2Suppress = &opflowCancelFadeStart();
    int32_t* const pressStartBgm = &buttonBgm();
    int32_t* const lakeBgm = reinterpret_cast<int32_t*>(&::titleBgm());
    int32_t* const opStopReq = &opflowOpCancel();
    int32_t* const opStopped = &opflowOpDeleteReq();
    auto importWord = [](const char* name) -> int32_t {  // the word AT a sect-0 data import
        uint32_t addr = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), addr);
        return *ps2ptr<int32_t>(addr);
    };
    // sp+132 (the advertise BGM-end flag) and sp+136 (the OP2 LWS end flag) outlive scrRun yields and
    // their addresses are stored as PS2 words, so they live in the low-4GB arena.
    static thread_local const std::uintptr_t s_flags = ::kernel::ps2mem::createPartition(8, 0x10);
    int32_t* const bgmEnd = reinterpret_cast<int32_t*>(s_flags);
    int32_t* const lwsEnd = reinterpret_cast<int32_t*>(s_flags + 4);

    void (*ready)() = onReady;  // sp+144
    void* self = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // sp+152
    scrInit(self);
    int32_t optSize = 0;  // sp+128
    void* const opt = getOptionDataAdrsAndSize(&optSize);
    void* const optBackup =
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(static_cast<uint32_t>(optSize)), 4);
    sceneOptBackup() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(optBackup));
    std::memcpy(optBackup, opt, static_cast<size_t>(static_cast<uint32_t>(optSize)));
    *selector = 0;

    AOM_DBG_LOG("[st_opflow] ENTER (RETAIL 0x4011ce68): self=%p onReady=%p outResult=%p", self,
                reinterpret_cast<void*>(onReady), reinterpret_cast<void*>(outResult));

    _gcCreateChildScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scriptMainThreadEntry), nullptr,
        ::kernel::rootPtn, 0x4000u, 0, 4, cell::gamecore::strStOpflow, self);
    gameflowSheetMgrSplFsStart(cell::gamecore::strOp1Stage);
    PauseStageBoundaryManager(1);
    SetStageManagerAreaPreload(0);
    SetCamFinalizerReady(1);
    bool promoted = false;  // sp+148
    setDemoBar(1.0f, 2.0f);
    gameModeSet(1);
    if (*pressStartBgm == 0) {
        for (;;) {
            *pressStartBgm = bgmStandby(
                static_cast<uint32_t>(importWord("AdpcmSeq_PRESS_START")), 0u,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::opflowStopPressStartBgm), 0u);
            if (*pressStartBgm != 0)
                break;
            ::gamecore::scrRun();
        }
    }
    PauseCamFinalizer(1);
    gameflowSheetMgrSplFsEnd(cell::gamecore::strOp1Stage);
    pauseLoadAtTitle();

    if (*selector == 0) {
        do {
            [&]() {
                *opEventBits = 0;
                *settle = 0.0f;
                PauseGame(1);
                *opStopped = 0;
                *opStopReq = 0;
                int32_t opening;  // s1
                for (;;) {
                    opening = bgmStandby(static_cast<uint32_t>(importWord("AdpcmSeq_opening")), 0u, 0u, 0u);
                    if (opening != 0)
                        break;
                    ::gamecore::scrRun();
                }
                gameflowSheetMgrSplFsStart(cell::gamecore::strOp1);
                stagemanager_loadstagecore(::kernel::rootPtn, 4, 0, 0);
                stagemanager_loadstagecore(::kernel::rootPtn, 2, 0, 0);
                if (ready != nullptr) {
                    ready();
                    ready = nullptr;
                }
                gStatRestartPlayerChara();
                gStatRestartHorseChara();
                gameflowSheetMgrSplFsEnd(cell::gamecore::strOp1);
                for (;;) {
                    *lakeBgm = bgmStandby(static_cast<uint32_t>(importWord("AdpcmSeq_Mount_lake_amb13")), 0u, 0u, 0u);
                    if (*lakeBgm != 0)
                        break;
                    ::gamecore::scrRun();
                }
                ReleaseGame(1);

                if (*settle == 0.0f && (*opEventBits & 1u) == 0u) {
                    const float f20 = 0.0f;
                    unsigned long wd = 0;
                    do {
                        ::gamecore::scrRun();
                        if ((wd % 120u) == 0u)
                            AOM_DBG_LOG("[st_opflow] settle(0x40238A58) wait: *settle=%f opEventBits=0x%08x (iter %lu)",
                                        *settle, *opEventBits, wd);
                        if (::aom_opflowWatchdog("settle", wd))
                            break;
                    } while (*settle == f20 && (*opEventBits & 1u) == 0u);
                }

                bgmPlay(100.0f, ps2ptr<char>(static_cast<uint32_t>(opening)));
                if ((*opEventBits & 1u) == 0u) {
                    unsigned long wd = 0;
                    do {
                        if (*opStopReq != 0 && opening != 0) {
                            bgmStop(ps2ptr<void>(static_cast<uint32_t>(opening)), nullptr, 5.0f);
                            opening = 0;
                        }
                        ::gamecore::scrRun();
                        if ((wd % 120u) == 0u)
                            AOM_DBG_LOG("[st_opflow] OP1-end wait: opEventBits@0x4022CCE8 = 0x%08x (iter %lu)",
                                        *opEventBits, wd);
                        if (::aom_opflowWatchdog("OP1-end(bit0)", wd))
                            break;
                    } while ((*opEventBits & 1u) == 0u);
                    AOM_DBG_LOG("[st_opflow] OP1-end(bit0) RAISED: opEventBits=0x%08x after %lu iters", *opEventBits,
                                wd);
                }
                if (opening != 0)
                    bgmStop(ps2ptr<void>(static_cast<uint32_t>(opening)), nullptr, 5.0f);
                bgmPlay(100.0f, ps2ptr<char>(static_cast<uint32_t>(*lakeBgm)));
                *opStopped = 1;
                stagemanager_unloadstagecore(2);
                {
                    unsigned long wd = 0;
                    while (((*opEventBits >> 5) & 1u) == 0u) {
                        ::gamecore::scrRun();
                        if (::aom_opflowWatchdog("title-demo-end(bit5)", wd))
                            break;
                    }
                }
                bgmStop(ps2ptr<void>(static_cast<uint32_t>(*lakeBgm)), nullptr, 1.3f);
                stagemanager_unloadstagecore(4);
                if (*selector != 0)
                    return;

                int s3_horse = 0;
                const int s0_placeId = getSavedPlaceId();
                const int clearCnt = ::getGameClearCnt();
                const int s2_rec = gStatPlaceIdToSavePoint(s0_placeId);
                const bool s5_neverCleared = clearCnt == 0;
                _gameFlagSet(571);
                if (s2_rec != 0) {
                    [&]() {
                        const SavePoint* const rec = ps2ptr<const SavePoint>(static_cast<uint32_t>(s2_rec));
                        if (rec->playerPos[0] == 0.0f && rec->playerPos[1] == 0.0f && rec->playerPos[2] == 0.0f)
                            return;

                        *bgmEnd = 0;
                        setNowLoadingMessageDisplayFlag(1);
                        pauseEventDemoManger(1);
                        setDefaultFsEffect();
                        PauseGame(1);
                        SetupStageManager(-1);
                        PauseCamFinalizer(1);
                        gStatRestartPlayerChara();
                        if (s5_neverCleared) {
                            *horseStore = 1;
                            gStatLoadAdvertiseHorseChara();
                        } else {
                            *horseStore = 2;
                            stagemanager_loadstagecore(::kernel::rootPtn, 212u,
                                                       static_cast<uint64_t>(static_cast<int64_t>(-1)), 0u);
                            s3_horse =
                                static_cast<int32_t>(ps2ptr<::gamecore::GameObject>(
                                                         static_cast<uint32_t>(importWord("GameObject_KITE_ADVERTISE")))
                                                         ->loadedObj);
                        }
                        gStatReloadHorseChara();

                        const uint32_t playerGroupAddr = static_cast<std::uint32_t>(
                            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup));  // gcGlobalVar + 0x2B0
                        void* s0_player = reinterpret_cast<void*>(::gamecore::SCRGetFirstObj(playerGroupAddr));
                        void* s4_second = reinterpret_cast<void*>(::gamecore::SCRGetFirstObj(playerGroupAddr + 4));

                        alignas(16) float sp0[4];
                        alignas(16) float sp10[4];
                        alignas(16) float sp20[4];
                        alignas(16) float sp30[4];
                        alignas(16) float sp40[4];
                        alignas(16) float sp50[4];
                        alignas(16) float sp60[4];
                        alignas(16) float sp70[4];
                        std::memset(sp20, 0, 16);
                        sp20[0] = -rec->playerPos[0];
                        sp20[1] = rec->playerPos[1];
                        std::memcpy(sp10, sp20, 8);
                        *reinterpret_cast<int32_t*>(&sp30[0]) = 0;
                        sp20[2] = -rec->playerPos[2];
                        std::memcpy(&sp10[2], &sp20[2], 8);
                        *reinterpret_cast<int32_t*>(&sp30[2]) = 0;
                        sp30[1] = rec->playerRotY;
                        std::memcpy(sp20, sp30, 8);
                        *reinterpret_cast<int32_t*>(&sp20[2]) = *reinterpret_cast<int32_t*>(&sp30[2]);
                        std::memset(sp50, 0, 16);
                        sp50[0] = -rec->secondPos[0];
                        sp50[1] = rec->secondPos[1];
                        std::memcpy(sp40, sp50, 8);
                        *reinterpret_cast<int32_t*>(&sp50[0]) = 0;
                        sp50[2] = -rec->secondPos[2];
                        std::memcpy(&sp40[2], &sp50[2], 8);
                        *reinterpret_cast<int32_t*>(&sp50[2]) = 0;
                        sp50[1] = rec->secondRotY;
                        std::memcpy(sp30, sp50, 8);
                        *reinterpret_cast<int32_t*>(&sp30[2]) = *reinterpret_cast<int32_t*>(&sp50[2]);

                        YattsukeGetSeamlessAreaCenter(sp0, static_cast<int32_t>(rec->areaId));
                        store(sp10, vadd_xyz(load(sp0), load(sp10)));
                        store(sp40, vadd_xyz(load(sp0), load(sp40)));
                        gameflowSetPos(s0_player, -sp10[0], sp10[1], -sp10[2], sp20[0], sp20[1], sp20[2]);
                        gameflowSetPos(s4_second, -sp40[0], sp40[1], -sp40[2], sp30[0], sp30[1], sp30[2]);
                        if (s3_horse != 0) {
                            std::memset(sp60, 0, 16);
                            sp60[0] = -rec->horsePos[0];
                            sp60[1] = rec->horsePos[1];
                            std::memcpy(sp50, sp60, 8);
                            *reinterpret_cast<int32_t*>(&sp70[0]) = 0;
                            sp60[2] = -rec->horsePos[2];
                            std::memcpy(&sp50[2], &sp60[2], 8);
                            *reinterpret_cast<int32_t*>(&sp70[2]) = 0;
                            sp70[1] = rec->horseRotY;
                            std::memcpy(sp60, sp70, 8);
                            *reinterpret_cast<int32_t*>(&sp60[2]) = *reinterpret_cast<int32_t*>(&sp70[2]);
                            store(sp50, vadd_xyz(load(sp0), load(sp50)));
                            gameflowSetPos(
                                reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(s3_horse))),
                                -sp50[0], sp50[1], -sp50[2], sp60[0], sp60[1], sp60[2]);
                        }

                        checkReadyPlayerCollision();
                        change_camera_target(
                            static_cast<char*>(get_main_cameraman()),
                            (s3_horse != 0) ? s3_horse : static_cast<int>(reinterpret_cast<uintptr_t>(s4_second)));
                        reset_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
                        PauseCamFinalizer(0);
                        ::gamecore::scrRun();
                        SetupStageManager(1);
                        forceLoadSeamlessStage();
                        gameflowSheetMgrAllReqWait();
                        int32_t advertiseBgm;  // s0
                        for (;;) {
                            const char* const seq = s5_neverCleared ? "AdpcmSeq_sub_thema" : "AdpcmSeq_M31_dawn_bird";
                            advertiseBgm = static_cast<int32_t>(
                                bgmAutoStart(static_cast<uint32_t>(importWord(seq)), 0u,
                                             ::kernel::name_registry::handleOf(
                                                 ::kernel::name_registry::fn::gamecore::opflowBgmEndHook),
                                             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bgmEnd))));
                            if (advertiseBgm != 0)
                                break;
                            ::gamecore::scrRun();
                        }
                        ReleaseGame(1);
                        reset_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
                        {
                            void* player = reinterpret_cast<void*>(::gamecore::SCRGetFirstObj(playerGroupAddr));
                            const int32_t def = importWord("ScriptCtrlDef_SCRPlayerSleepStart");
                            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                                reinterpret_cast<uint8_t*>(player),
                                static_cast<int32_t>(
                                    ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<uint32_t>(def))->statusBit));
                        }
                        setHorseAIStopFlag(0);
                        setNowLoadingMessageDisplayFlag(0);
                        SetKiteAdvertiseStartFlag(1);
                        ::gamecore::fadeIn(0x1.999998p-2f, 0, 0);
                        setSmallManagerSystemLock(0);
                        while ((::manager::padManagerData()->state.held & ::kernel::kIosPadStart) == 0u && *bgmEnd == 0)
                            ::gamecore::scrRun();
                        bgmStop(ps2ptr<void>(static_cast<uint32_t>(advertiseBgm)), nullptr, 1.5f);
                        fadeOut(1.0f, 1, 0);
                        setNowLoadingMessageDisplayFlag(1);
                        PauseGame(1);
                        setSmallManagerSystemLock(1);
                        setHorseAIStopFlag(1);
                        PauseCamFinalizer(1);
                        gStatRestartPlayerChara();
                        if (s5_neverCleared)
                            gStatUnloadAdvertiseHorseChara();
                        else
                            stagemanager_unloadstagecore(212);
                        gStatReloadHorseChara();
                        PauseCamFinalizer(0);
                        SetStageManagerAreaPreload(0);
                        do {
                            ::gamecore::scrRun();
                        } while (SeamlessStageLoadComplete() == 0);
                        gameflowSheetMgrAllReqWait();
                        pauseEventDemoManger(0);
                    }();
                }
                _gameFlagCls(571);
            }();
            *horseStore = 0;
        } while (*selector == 0);
    }
    titleCharacterReloadPlayer();
    if (*selector == 2) {
        const uintptr_t omake = gStatGetOmakeStatAdrs();
        const int64_t bit8 = static_cast<int64_t>(*reinterpret_cast<uint64_t*>(omake) << 24) >> 32;
        if ((static_cast<uint64_t>(bit8) & 1u) != 0u) {
            uint64_t* const omake2 = reinterpret_cast<uint64_t*>(gStatGetOmakeStatAdrs());
            promoted = true;
            *omake2 &= static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(0xfffffeffu)));
            gStatCheckPointLoad();
            gameflowChangeHorse();
            setPlayerHp(getPlayerMaxHp());
            setPlayerGrip(getPlayerMaxGrip());
            *selector = 1;
        }
    }
    if (*selector == 1) {
        int32_t* const hiPtr = reinterpret_cast<int32_t*>(getSeamlessStageHighModelDispDistDefault());
        int32_t* const midPtr = reinterpret_cast<int32_t*>(getSeamlessStageMiddleModelDispDistDefault());
        const int32_t s4_hi = *hiPtr;
        const int32_t s5_mid = *midPtr;
        *hiPtr = 1;
        *midPtr = 1;
        *op2Suppress = 0;
        gameflowSheetMgrSplFsStart(cell::gamecore::strNewgame);
        vschedGameTime() = 0;  // vschedGameTime
        if (!promoted) {
            const int32_t ico = static_cast<int32_t>(gstatBootMcChkExistIcoData());
            const std::int32_t hard = getGameHardMode();
            omakeStatInit(ico, nullptr, static_cast<uint32_t>(hard));
            newGameCarryApply();
        }
        gStatLoadPlayerAccessories();
        const int32_t horseSel = opflowHorseSelect();
        if (horseSel == 1)
            omakeGetAndSelectSet(8);
        else if (horseSel == 2)
            omakeGetAndSelectSet(9);
        aom_skinsNewGameCoat();
        bgmEnvTickProckMask(1);
        FlushStageManager(1);
        setDefaultFsEffect();
        PauseStageBoundaryManager(0);
        {
            uint8_t ofsBuf[16];
            std::memcpy(ofsBuf, ps2ptr<uint8_t>(cell::gamecore::newgameAreaPreloadOfs), 16);
            SetStageManagerAreaPreloadWithAreaOffset(45, reinterpret_cast<const float*>(ofsBuf));
        }
        gStatUnloadHorseChara();
        endingflow_create_adpcm_tick_proc(self);
        const int32_t s2_demoIdx = gStatGetHorseDemoStageIndex();
        const bool noOpening = aom_bossRushSkipOpening();
        if (noOpening) {
            *opEventBits |= 0xCu;  // what opflowOp2End(1) leaves
            gameflowSheetMgrSplFsEnd(cell::gamecore::strNewgame);
            PauseCamFinalizer(0);
        } else {
            stagemanager_loadstagecore(::kernel::rootPtn, static_cast<uint64_t>(static_cast<uint32_t>(s2_demoIdx)), 45u,
                                       0u);
            stagemanager_loadstagecore(::kernel::rootPtn, 3u, 45u, 0u);
            while (((*opEventBits >> 1) & 1u) == 0u)
                ::gamecore::scrRun();
            *opEventBits &= ~2u;  // the jal's delay slot
            ReleaseGame(1);
            setNowLoadingMessageDisplayFlag(0);
            while (((*opEventBits >> 1) & 1u) == 0u)
                ::gamecore::scrRun();
            gameflowSheetMgrSplFsEnd(cell::gamecore::strNewgame);
            PauseCamFinalizer(0);
            if (((*opEventBits >> 2) & 1u) == 0u) {
                do {
                    ::gamecore::scrRun();
                    if (*op2Suppress != 0)
                        *op2Suppress = 0;
                } while (((*opEventBits >> 2) & 1u) == 0u);
            }
        }
        *lwsEnd = 0;  // sp+136 is the LWS's end cell or set below
        if (((*opEventBits >> 3) & 1u) == 0u) {
            const uint64_t lws = ::gamecore::_SCRSetupLWS(
                static_cast<uint32_t>(importWord("ScriptAnimationObjDef_E3_HOME_START_CAM_TRIGER")), 0u,
                cell::kernel::ZeroPoint /* ZeroPoint */, cell::kernel::IdentityQuaternion /* IdentityQuaternion */,
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)));
            ::_SCRStartLWS(lws, -1, 3, static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsEnd)));
            FlushStageManager(2);
        } else {
            PauseGame(1);
            *lwsEnd = 1;
            PauseSeamlessStageManager(1);
            gameflowJumpOp2DemoSkip();
            reset_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
        }
        gStatLoadHorseChara(45);
        if (!noOpening) {
            stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<uint32_t>(s2_demoIdx)));
            stagemanager_unloadstagecore(3);
        }
        *reinterpret_cast<int32_t*>(getSeamlessStageHighModelDispDistDefault()) = s4_hi;
        *reinterpret_cast<int32_t*>(getSeamlessStageMiddleModelDispDistDefault()) = s5_mid;
        if (((*opEventBits >> 3) & 1u) != 0u) {
            gameflowJumpOp2DemoSkip();
            reset_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
            ::gamecore::scrRun();
            PauseSeamlessStageManager(0);
            gameflowSheetMgrAllReqWait();
            ReleaseGame(1);
        } else {
            gameflowJumpOp2DemoNoSkip();
        }
        *outResult = 0;  // the bne's delay slot
        while (*lwsEnd == 0)
            ::gamecore::scrRun();
        bgmEnvTickProckMask(0);
        endingflowTickAdpcmSeq(static_cast<uint32_t>(-2));
    } else if (*selector == 2) {
        *outResult = 1;
    }

    _gameFlagSet(147);
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    setDefaultFsEffect();
    PauseCamFinalizer(0);
    forceLoadSeamlessStage();
    gameflowSheetMgrAllReqWait();
    setDemoBar(0.0f, 2.0f);
    if (*pressStartBgm != 0) {
        bgmStop(ps2ptr<void>(static_cast<uint32_t>(*pressStartBgm)), nullptr, 100.0f);
        *pressStartBgm = 0;
    }
    gameModeCls(1);
    ::kernel::iosFree(ps2ptr<void>(sceneOptBackup()));
    opflowMcBootLoadedOptionData() = 1;
}

}  // namespace gamecore
