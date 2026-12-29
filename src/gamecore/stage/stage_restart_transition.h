#pragma once
#include "seamless_stage_decls.h"
#include "../boss/boss_status_struct.h"
#include "../boot/game_object_status_struct.h"
#include "../omake/omake_item_rec_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../kernel/isys/strhash_resolve.h"     // kernel::xff2sym::resolveExternal / MakeStrHashValue
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2ptr
#include "../../kernel/isys/xff_import_backend.h"  // xff_import::resolveImport
#include "../../manager/geometry/layout_class_struct.h"

// is_playing_lws_movie_now_game_camera -- PREVIEW GAMECORE 0x401CDCB0.
int32_t is_playing_lws_movie_now_game_camera(void* cameraman);
// initPauseMenuMap -- PREVIEW GAMECORE 0x4016C068, defined `extern "C" inline` at GLOBAL scope
extern "C" void initPauseMenuMap();
inline void reset_game_camera(char* gameCam);  // camera/game_camera.h, 0x401CDA48
namespace manager {
inline void SetAndLockBgColor(int32_t r, int32_t g, int32_t b);
inline void LockFullScreenEffect();
inline void UnlockFullScreenEffect();
inline void UnlockBgColor();
inline void mpegStart(int32_t movieId, int32_t audioStream);
}
// ---------------------------------------------------------------------------------------------

namespace gamecore {

inline void bootMemoryCardSaveScript(void* savePoint);  // boot/boot_scripts.h, 0x40160980

// bgmPlay -- PREVIEW GAMECORE 0x4012CF98.  Declared here at NAMESPACE scope, `inline`, because
// UNRECOVERABLE: the float's position relative to a0 -- PS2 draws GPR and FP argument registers
//   from independent pools, so (vol, work) and (work, vol) compile byte-identically.  CHOICE:
//   vol first, tie-broken exactly as bgm_play.h:24-29 records -- five of the six declarations in
//   the tree spell it that way, and both call sites in this file do.
inline void bgmPlay(float vol, char* bgmWork);
// ---------------------------------------------------------------------------------------------

inline void* get_main_cameraman_camera_obj();

// Exact port of GAMEUTIL_get_add_cur_stage_ofst_position (PREVIEW GAMECORE 0x40108B78):
// UPGRADED: mods -- GAMEUTIL_get_add_cur_stage_ofst_position is hookable
inline void GAMEUTIL_get_add_cur_stage_ofst_position(float* outPos, const float* inPos) {
    AOM_MOD_HOOK(GAMEUTIL_get_add_cur_stage_ofst_position, outPos, inPos);
    using namespace vu0;
    // GetStageCenter: defined inline in stage.h

    uint64_t camObj = reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
    uint64_t camPosCtx =
        reinterpret_cast<uintptr_t>(::manager::get_camera_position(reinterpret_cast<uint8_t*>(camObj)));

    float stageCenter[4];
    ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(stageCenter), static_cast<uint32_t>(camPosCtx));

    vec4f vfIn = load(inPos);
    vec4f vfCenter = load(stageCenter);
    vec4f result = vadd_xyz(vfIn, vfCenter);  // xyz += center.xyz, w stays from inPos
    store(outPos, result);
}

// SetDefaultStageLoad -- PREVIEW 0x401119D8 (retail 0x40112998).  No body here; the surviving

inline int32_t bossStatGetDeadBoss();
inline void gStatRestartPlayerChara();  // 0x40116620
inline int _omakeGetFlagChk(uint32_t flag);
inline void gStatLoadPlayerAccessories();

inline int32_t time_attack_get_clear_num();
std::int32_t getGameHardMode();
std::int32_t _omakeSelectFlagChk(int32_t flagId);
inline void omakeGetAndSelectSet(int flag_index);
inline void omakeGetAndSelectCls(int flag_index);
inline void gStatOmakeSave();
inline void setScrDemoMangerFinishCallback(uint32_t funcPtr, uint32_t param);
inline int bgmChkStandbyComplete(int* bgmSlot);
inline int bgmStandby(uint32_t, uint32_t, uint32_t, uint32_t);
int bossStatGetActiveBoss();
extern int DldSysUndefSymbol;
void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);

// Exact port of stopFinishedDemoBgm (RETAIL GAMECORE 0x40118D60)
// Name invented: not in the binary
// UPGRADED: mods -- stopFinishedDemoBgm is hookable
// The scr demo manager's finish callback: a0 is the BGM work stored beside its handle.
inline void stopFinishedDemoBgm(void* bgmWork) {
    AOM_MOD_HOOK(stopFinishedDemoBgm, bgmWork);
    bgmStop(bgmWork, nullptr, 1.5f);
}

inline int32_t gStatCheckPointLoad();
inline void aom_netCharacterReload();  // link/bridges/net_look.h

// Exact port of checkpointRestartSequence (RETAIL GAMECORE 0x40116248)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113CC8 -- fade on a1, omake marks, camera reset, boss BGM
// UPGRADED: online -- the player is loaded as the character chosen online, when that changed
// UPGRADED: mods -- checkpointRestartSequence is hookable
inline void checkpointRestartSequence(int64_t timeAttackCleared, int64_t fade) {
    AOM_MOD_HOOK(checkpointRestartSequence, timeAttackCleared, fade);
    using ::kernel::ps2mem::ps2ptr;
    // sp+0: bgmStandby keeps its address as a 32-bit word (slot+0x34).
    static const std::uintptr_t s_standbyBgm = ::kernel::ps2mem::createPartition(sizeof(std::int32_t), 0x10);
    std::int32_t& standbyBgm = *reinterpret_cast<std::int32_t*>(s_standbyBgm);
    std::int32_t* const omakeMark = &::checkPointChangeHorse();
    // The sheet-request status is kept by the sheet servicer as a 32-bit word (ps2mem arena).
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const int32_t* const status = reinterpret_cast<const int32_t*>(s_status);
    int32_t bgm = 0;  // s3

    PauseGame(1);
    PauseSeamlessStageManager(1);
    SetupStageManager(-1);
    if (fade != 0) {
        fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
    }

    const int32_t loadResult = gStatCheckPointLoad();

    if (timeAttackCleared != 0 && 0.0f <= GetTimeAttackTimeLimit()) {
        const int32_t dead = bossStatGetDeadBoss();
        _gameFlagSet(static_cast<int>(ps2ptr<const BossStatus>(static_cast<uint32_t>(dead))->timeAttackClearFlag));
        uint32_t list = ::kernel::xff_import::resolveImport("SH_TimeAttackItemListDEFAULT");
        if (list == 0)
            list = static_cast<uint32_t>(DldSysUndefSymbol);
        const uint32_t item =
            ps2ptr<::kernel::SheetHeader>(list)->dataAdrs + static_cast<uint32_t>(time_attack_get_clear_num()) * 20u;
        if (*ps2ptr<uint32_t>(item + (getGameHardMode() != 0 ? 8u : 0u)) != 0) {
            const uint32_t flag = *ps2ptr<uint32_t>(item + (getGameHardMode() != 0 ? 8u : 0u));
            if (_omakeGetFlagChk(flag) == 0) {
                _gameFlagSet(static_cast<int>(
                    ps2ptr<const GameObjectStatus>(ps2ptr<const TimeAttackItemListEntry>(item)->gameObjectStatus)
                        ->dispFlagId));
            }
        }
    }

    if (*omakeMark == 1) {
        if (_omakeSelectFlagChk(8) == 0) {
            omakeGetAndSelectSet(8);
        } else {
            omakeGetAndSelectCls(8);
        }
        gStatOmakeSave();
    } else if (*omakeMark == 2) {
        if (_omakeSelectFlagChk(9) == 0) {
            omakeGetAndSelectSet(9);
        } else {
            omakeGetAndSelectCls(9);
        }
        gStatOmakeSave();
    }
    *omakeMark = 0;  // 0x401163CC, the delay slot of the next jal
    aom_netCharacterReload();
    gStatRestartPlayerChara();
    if (_gameFlagChk(0x1c) == 0) {
        gStatReloadHorseChara();
    }
    gStatLoadPlayerAccessories();
    {
        uint64_t cameraman = reinterpret_cast<uintptr_t>(get_main_cameraman());
        uint64_t camera =
            reinterpret_cast<uintptr_t>(get_game_camera(reinterpret_cast<char*>(static_cast<uintptr_t>(cameraman))));
        ::reset_game_camera(reinterpret_cast<char*>(static_cast<uintptr_t>(camera)));
    }
    ::gamecore::scrRun();
    PauseSeamlessStageManager(0);
    ::gamecore::scrRun();
    SetupStageManagerWithVariationId(1, loadResult);
    forceLoadSeamlessStage();

    if (_gameFlagChk(29) != 0) {
        const uint32_t boss = static_cast<uint32_t>(bossStatGetActiveBoss());
        _gameFlagCls(29);
        if (boss != 0) {
            standbyBgm = 0;
            const uint32_t flag = ps2ptr<::gamecore::BossStatus>(boss)->restartBgmFlag;
            if (flag != 0) {
                _gameFlagSet(static_cast<int>(flag));
                const uint32_t ref = boss + static_cast<uint32_t>(offsetof(::gamecore::BossStatus, restartBgm));
                while (standbyBgm == 0) {
                    const uint32_t w = *ps2ptr<uint32_t>(ref);
                    const uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
                    uint32_t seq = off != 0 ? *ps2ptr<uint32_t>(ref - off) : 0u;
                    if (seq != 0 && seq != static_cast<uint32_t>(DldSysUndefSymbol)) {
                        seq = ps2ptr<::kernel::SheetHeader>(seq)->dataAdrs +
                              ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                  ps2ptr<::kernel::SheetHeader>(seq)->type->recordSize;
                    } else {
                        seq = 0;
                    }
                    if (seq != 0) {
                        standbyBgm = bgmStandby(seq, 0, 0, static_cast<uint32_t>(s_standbyBgm));
                    }
                    ::gamecore::scrRun();
                }
                while (bgmChkStandbyComplete(ps2ptr<int>(static_cast<uint32_t>(standbyBgm))) == 0) {
                    ::gamecore::scrRun();
                }
                setScrDemoMangerFinishCallback(
                    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stopFinishedDemoBgm),
                    static_cast<uint32_t>(standbyBgm));
                bgm = standbyBgm;
            }
            gameflowBootBossWait() = 1;
        }
    }

    ::gamecore::scrRun();
    ::manager::sheetMgrAllReqWait(static_cast<int32_t>(s_status));
    while (1 < static_cast<uint32_t>(status[0]) - 0xdeafU) {
        ::gamecore::scrRun();
    }
    if (bgm != 0) {
        bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgm))));
    }
}

int bossStatGetActiveBoss();
inline void timeAttackTimeScriptBegin(float);

inline void setNowLoadingMessageDisplayFlag(int32_t flag);
inline void gStatUnloadHorseChara();
struct BossStatus;
inline void bossStatSekibanJumpSetHorsePos(::gamecore::BossStatus* boss);
inline void aom_bossRushArenaLoaded();  // ui/boss_rush_backend.h

// Exact port of seamlessStageRetryRestart (RETAIL GAMECORE 0x401165D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113E18 -- player only, horse by EVIS, boss BGM, time-attack clock
// UPGRADED: boss_rush -- during a Boss Rush the colossus's game-over image shows once its arena (which holds it) has
// loaded
// UPGRADED: mods -- seamlessStageRetryRestart is hookable
inline void seamlessStageRetryRestart() {
    AOM_MOD_HOOK(seamlessStageRetryRestart);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t boss = static_cast<uint32_t>(::gamecore::bossStatGetActiveBoss());
    ::gamecore::BossStatus* const bossObj = ps2ptr<::gamecore::BossStatus>(boss);
    void* playerObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    const float fOne = 1.0f;
    // sp+80: bgmStandby keeps its address as a 32-bit word (slot+0x34).
    static const std::uintptr_t s_standbyBgm = ::kernel::ps2mem::createPartition(sizeof(std::int32_t), 0x10);
    std::int32_t& standbyBgm = *reinterpret_cast<std::int32_t*>(s_standbyBgm);
    // The sheet-request status is kept by the sheet servicer as a 32-bit word (ps2mem arena).
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const int32_t* const status = reinterpret_cast<const int32_t*>(s_status);
    int32_t bgm = 0;  // s2

    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    PauseGame(1);
    fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
    setNowLoadingMessageDisplayFlag(1);
    SetupStageManager(-1);
    backStageInit();

    int colCont = getPlayerColCont2(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj)));
    ColCont2_Release(::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(colCont)));

    float offset[4];
    offset[0] = -bossObj->restartPoint[0];
    offset[1] = bossObj->restartPoint[1];
    offset[2] = -bossObj->restartPoint[2];
    offset[3] = fOne;

    float center[4];
    YattsukeGetSeamlessAreaCenter(center, bossObj->area);

    const vu0::vec4f sum = vu0::vadd_xyz(vu0::load(center), vu0::load(offset));
    vu0::store(offset, sum);

    float playerPos[4];
    playerPos[0] = offset[0];
    playerPos[1] = offset[1];
    playerPos[2] = offset[2];
    playerPos[3] = fOne;

    float playerQuat[16];
    const uint32_t yawNeg = *reinterpret_cast<const uint32_t*>(&bossObj->restartPoint[3]) ^ 0x80000000u;  // neg.s
    ::kernel::GetQuaternionByDegEulerYXZ(playerQuat, 0.0f, *reinterpret_cast<const float*>(&yawNeg), 0.0f);
    DebugSetObjectGeometry(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(playerObj)), playerQuat, playerPos);

    ::manager::LayoutClass* gobjData = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(playerObj)))));
    backStageGobjSave(static_cast<const int32_t>(gobjData->ownerObj.addr));

    gStatRestartPlayerChara();
    if (boss != ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("BossStatus_EVIS"))) {
        gStatReloadHorseChara();
    } else {
        if (::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))) != 0) {
            gStatUnloadHorseChara();
        }
        _gameFlagSet(570);
    }
    gStatLoadPlayerAccessories();
    bossStatSekibanJumpSetHorsePos(bossObj);
    {
        uint64_t cameraman = reinterpret_cast<uintptr_t>(get_main_cameraman());
        uint64_t camera =
            reinterpret_cast<uintptr_t>(get_game_camera(reinterpret_cast<char*>(static_cast<uintptr_t>(cameraman))));
        ::reset_game_camera(reinterpret_cast<char*>(static_cast<uintptr_t>(camera)));
    }
    ::gamecore::scrRun();
    SetupStageManagerWithVariationId(1, bossObj->secondArea);
    forceLoadSeamlessStage();

    standbyBgm = 0;
    const uint32_t flag = bossObj->restartBgmFlag;
    if (flag != 0) {
        _gameFlagSet(static_cast<int>(flag));
        const uint32_t ref = boss + static_cast<uint32_t>(offsetof(::gamecore::BossStatus, restartBgm));
        while (standbyBgm == 0) {
            const uint32_t w = *ps2ptr<uint32_t>(ref);
            const uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
            uint32_t seq = off != 0 ? *ps2ptr<uint32_t>(ref - off) : 0u;
            if (seq != 0 && seq != static_cast<uint32_t>(DldSysUndefSymbol)) {
                seq = ps2ptr<::kernel::SheetHeader>(seq)->dataAdrs +
                      ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          ps2ptr<::kernel::SheetHeader>(seq)->type->recordSize;
            } else {
                seq = 0;
            }
            if (seq != 0) {
                standbyBgm = bgmStandby(seq, 0, 0, static_cast<uint32_t>(s_standbyBgm));
            }
            ::gamecore::scrRun();
        }
        while (bgmChkStandbyComplete(ps2ptr<int>(static_cast<uint32_t>(standbyBgm))) == 0) {
            ::gamecore::scrRun();
        }
        setScrDemoMangerFinishCallback(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stopFinishedDemoBgm),
            static_cast<uint32_t>(standbyBgm));
        bgm = standbyBgm;
    }

    ::gamecore::scrRun();
    ::manager::sheetMgrAllReqWait(static_cast<int32_t>(s_status));
    while (1 < static_cast<uint32_t>(status[0]) - 0xdeafU) {
        ::gamecore::scrRun();
    }
    aom_bossRushArenaLoaded();
    bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgm))));

    if (gstatTimeAttackMode != 0 && gstatKaisouMode() == 0) {  // gstatKaisouMode
        timeAttackTimeScriptBegin(bossObj->timeAttackLimit[getGameHardMode() != 0 ? 1 : 0]);
    }
    gameflowBootBossWait() = 1;
}

// UNRECOVERABLE: bgmStandby's params 2-4 are only ever stored, never compared or extended, so
//   their signedness is undecidable; CHOICE uint32_t, tie-broken by the definition. Same for
//   setPlayerStatusSwitch's one parameter.
inline int bgmStandby(uint32_t, uint32_t, uint32_t, uint32_t);
inline void setPlayerStatusSwitch(uint32_t);
inline void gameModeSet(int);
void CancelCaptionSubThreadAll();
void bgmStop(void*, int32_t*, float);
inline void gameModeCls(int);
void setNowLoadingMessageDisplayFlag(int);

// Exact port of waitForStageLoadThenUnload (RETAIL GAMECORE 0x40119050)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116098 -- boot stage 143, no controller_alert_script_pause store
// UPGRADED: mods -- waitForStageLoadThenUnload is hookable
inline void waitForStageLoadThenUnload() {
    AOM_MOD_HOOK(waitForStageLoadThenUnload);
    while (gcCheckStageLoadFinish() == 0) {
        ::gamecore::scrRun();
    }

    std::int32_t* const ldFlags = &gameflowStageFlags();

    ldFlags[0x0c / 4] = 0;  // 0x40119084, the delay slot of the first test
    while (ldFlags[0x10 / 4] == 0) {
        ::gamecore::scrRun();
    }

    stagemanager_unloadstagecore(143);
}

// UNRECOVERABLE: bgmEnvTickProckMask's one parameter is only ever stored, never compared, so its
//   signedness is undecidable; CHOICE uint32_t, tie-broken by the definition.
inline void gameflowSheetMgrAllReqWait();
inline void FlushStageManager(int);
inline void bgmChangeVol(float, float, char*);
inline std::int32_t bgmStopChk(uint32_t);
inline void bgmEnvTickProckMask(uint32_t);

inline bool aom_netShrineWaits();  // link/bridges/net_scenes.h

// Exact port of gameFlowLoadStageBgmAndFade (RETAIL GAMECORE 0x4011A7D0), unnamed FUN_4011a7d0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40117538 -- no FlushStageManager(1) / second sheet wait before the load, no initPauseMenuMap after the BGM standby
// UPGRADED: online -- after the save question the scene waits for the other players who return to the shrine
// UPGRADED: mods -- gameFlowLoadStageBgmAndFade is hookable
inline void gameFlowLoadStageBgmAndFade(uint64_t stage, std::int32_t bgmWork, std::int32_t standbyBgm,
                                        uint64_t loadFlags, std::int32_t preloadArea, std::int32_t saveAfterLoad) {
    AOM_MOD_HOOK(gameFlowLoadStageBgmAndFade, stage, bgmWork, standbyBgm, loadFlags, preloadArea, saveAfterLoad);
    // sp+0, in the low-4GB arena: bgmStop keeps it as a 4-byte word and writes it while the loop
    // below yields.  The only caller is the st_jumphokoraflow task, so one block serves.
    static thread_local const std::uintptr_t s_bgmStopWork = ::kernel::ps2mem::createPartition(16, 0x10);
    uint32_t* const bgmStopWork = reinterpret_cast<uint32_t*>(s_bgmStopWork);

    std::int32_t standbyBgmHandle = 0;
    *reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame) = 1;
    gameflowSheetMgrAllReqWait();  // 4011a830

    std::memset(reinterpret_cast<void*>(&::jumphokoraFlag()), 0, 8);

    std::uint32_t* const stageLoadReq = &jumpHokoraDemoInfo();
    stageLoadReq[0] = static_cast<std::uint32_t>(stage);        // 4011a864 sw s4,19104(v1)
    stageLoadReq[1] = static_cast<std::uint32_t>(preloadArea);  // 4011a86c sw s8,19108(v0)

    // Load stage
    stagemanager_loadstagecore(::kernel::rootPtn, stage, loadFlags, 0);

    if (bgmWork != 0) {
        // bgmWork is the BGM work HANDLE -- a 32-bit PS2 address the caller passes as `long`.
        // Respelled to the real `char*` third parameter; the VALUE is unchanged.
        bgmChangeVol(50.0f, 2.0f,  // f12 = 0x42480000, f13 = 0x40000000
                     ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(bgmWork)));
    }

    gameflowSheetMgrAllReqWait();

    // Wait for BGM standby
    if (standbyBgm != 0) {
        while (true) {
            standbyBgmHandle = bgmStandby(standbyBgm, 0, 0, 0);
            if (standbyBgmHandle != 0)
                break;
            ::gamecore::scrRun();
        }
    }

    // Stop old BGM if present
    if (bgmWork != 0) {
        bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgmWork))),
                reinterpret_cast<int32_t*>(bgmStopWork), 0.5f);
        while (true) {
            std::int32_t stopped = bgmStopChk(bgmStopWork[0]);
            if (stopped != 0)
                break;
            ::gamecore::scrRun();
        }
    }

    // Memory card save flow
    if (saveAfterLoad != 0) {
        std::uint32_t savePoint = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SavePoint_SAVE_F4"), savePoint);
        bootMemoryCardSaveScript(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(savePoint))));

        // gcGlobalVar+0x168 (s6 = gcGlobalVar at 4011a7dc/e0), read as a FLOAT by the `lwc1` at
        // 4011a924 and 4011a950.
        const float* const gcClock = &gcGlobal()->systemTime;
        float startTime = *gcClock;
        float waitSeconds = 2.0f;

        // 4011a930 really is `sub.s f0,f20,f20` -- the binary subtracts the freshly loaded
        // clock from itself, so this test is 0 < 2.0f.  Faithful, not a transcription slip.
        if (*gcClock - *gcClock < 2.0f) {
            do {
                ::gamecore::scrRun();
            } while (*gcClock - startTime < waitSeconds);
        }
    }
    while (aom_netShrineWaits())
        ::gamecore::scrRun();

    gameflowSheetMgrAllReqWait();

    // Play new BGM
    if (standbyBgmHandle != 0) {
        // 0x4011a974 `lui at,0x42c8 / mtc1 at,f12` -- same raw-word-as-int defect as above.
        // Same launder as the bgmStop calls in this body, which already take standbyBgmHandle as a pointer.
        bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(
                            static_cast<uint32_t>(standbyBgmHandle))));  // 0x4011a97c (f12 = 100.0f)
    }

    // jumphokoraFlag (0x4022CC98), the word the memset above clears; 32-bit `lw` / `sw` at
    // 0x4011A98C / 0x4011A9AC / 0x4011A9C0.
    std::uint32_t* const gameFlowFlags = &::jumphokoraFlag();

    *reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame) = 0;  // 4011a994 sw zero,428(v1)
    // 0x4011A9AC is fadeIn's DELAY SLOT, so the store lands before the call.
    *gameFlowFlags |= 1;  // 4011a99c ori v0,v0,1

    ::gamecore::fadeIn(3.0f, 0, 0);  // 0x4011a9a8: f12 = 3.0f (0x4011a9a0 lui at,0x4040), a0 = a1 = 0

    // Wait for bit 1 to be set
    while ((*gameFlowFlags >> 1 & 1) == 0) {  // 4011a9c4 srl v0,v0,1 / 4011a9c8 andi v0,v0,1
        ::gamecore::scrRun();
    }

    // Stop new BGM
    if (standbyBgmHandle != 0) {
        // 0x4011a9e4: a0=s3, a1=0 (delay slot), f12=0x41200000 = 10.0f (was passed as a float value).
        bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(standbyBgmHandle))), nullptr,
                10.0f);
    }

    // Disable BGM env tick if preloadArea is 0
    if (preloadArea == 0) {
        bgmEnvTickProckMask(0);
    }

    stagemanager_unloadstagecore(stage);
}

// Exact port of reloadStage (PREVIEW GAMECORE 0x401198D8)
// UPGRADED: mods -- reloadStage is hookable
inline void reloadStage(int64_t condition, uint32_t stageParam) {
    AOM_MOD_HOOK(reloadStage, condition, stageParam);
    const float* zeroPoint = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint));

    if (condition != 0) {
        // 0x40119920 / 0x40119924 — the condition itself is stored, then the stage param.
        stageReloadRequest() = static_cast<int32_t>(condition);
        reinterpret_cast<uint32_t&>(stageReloadParam()) = stageParam;

        float* slot49d0 = ::commonDataOrigin();
        slot49d0[0] = zeroPoint[0];
        slot49d0[1] = zeroPoint[1];
        slot49d0[2] = zeroPoint[2];
        slot49d0[3] = zeroPoint[3];

        float* slot49e0 = ::commonDataOriginW();
        slot49e0[0] = 0.0f;
        slot49e0[1] = 0.0f;
        slot49e0[2] = 0.0f;
        slot49e0[3] = 1.0f;
    }
}

// Exact port of reloadStageWithPlayerPos (PREVIEW GAMECORE 0x40119938):
// UPGRADED: mods -- reloadStageWithPlayerPos is hookable
inline void reloadStageWithPlayerPos(int64_t condition, uint32_t stageParam, const float* posVec,
                                     const float* quatVec) {
    AOM_MOD_HOOK(reloadStageWithPlayerPos, condition, stageParam, posVec, quatVec);
    if (condition != 0) {
        stageReloadRequest() = static_cast<int32_t>(condition);
        reinterpret_cast<uint32_t&>(stageReloadParam()) = stageParam;

        float* slot49d0 = ::commonDataOrigin();
        slot49d0[0] = posVec[0];
        slot49d0[1] = posVec[1];
        slot49d0[2] = posVec[2];
        slot49d0[3] = posVec[3];

        float* slot49e0 = ::commonDataOriginW();
        slot49e0[0] = quatVec[0];
        slot49e0[1] = quatVec[1];
        slot49e0[2] = quatVec[2];
        slot49e0[3] = quatVec[3];
    }
}

// Exact port of checkBoot (PREVIEW GAMECORE 0x401198C8)
// leaf, no frame.
// UPGRADED: mods -- checkBoot is hookable
inline int32_t checkBoot() {
    AOM_MOD_HOOK(checkBoot);
    return reloadTaskBootFlag();
}
}  // namespace gamecore
