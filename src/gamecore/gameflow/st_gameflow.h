#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../boot/gcmaingp_task_decl.h"
#include <cstdlib>  // std::abort() -- the MIPS `break` trap at 0x401157C0
#include <cstdio>   // AOM-TRACE heartbeat below; remove with it
#include <cstring>  // std::memcpy (the ending segment list)
#include "../boss/boss_status_struct.h"
#include "gameflow_state.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_mode_status_struct.h"

// Trace marks for this file: src/debug/trace_marks.h (via debug_hooks_backend.h).

inline void gStatInit();

// Five callees whose one definition is at GLOBAL scope; declaring them inside `namespace gamecore`
// would name a second entity that nothing defines.
extern "C" inline void initPauseMenuMap(void);                            // 0x4016C068
inline void begin_check_and_boot_boss_subjective_camera_lws_animation();  // 0x401CDEB0
inline void check_and_boot_boss_subjective_camera_lws_animation(float innerRadius, float outerRadius);
inline void allArrowRelease();    // 0x4012FA08, demo/arrow_manager.h
inline void st_jumphokoraflow();  // 0x401177C0

inline int32_t GetReplayNextPhase();  // gameflow/replay_next_phase.h, global scope
namespace manager {
inline int32_t mcGetGameClearFlag();  // save/mc_game_clear_flag.h
inline void mcSetGameClearFlag();
}  // namespace manager

namespace gamecore {

// Callee declarations for st_gameflow, at namespace scope and `inline` so they match the one
// definition on all five axes; this file is reached before each of them in main.cpp's TU.
inline std::uint32_t menuSelected();                   // 0x4013BAE8
inline void bootmccheckscriptNoBoot();                 // 0x40131478 bootmccheckscriptNoBoot
inline void languageMenuLoad();                        // 0x401199E0, boot/boot_scripts.h:225
inline void bootSelectDisplayMode();                   // RETAIL 0x40141750, gameflow/gameflow_menu_scripts.h
inline void setSelectLanguageCode();                   // RETAIL 0x40141648, boot/boot_choose_lang_script.h
inline void createPauseMenuMap();                      // 0x4016BFF8, ui/pause_menu.h:332
inline void gStatLoadPlayerChara(std::int32_t param);  // 0x40116DE8
inline void gStatUnloadPlayerChara();                  // 0x40116E58, same file :121
inline float _getPlayerHpRatio();                      // 0x4011B430
inline float getPlayerMaxGrip();                       // 0x4011B748
inline void activeDemoAbort();                         // 0x4010E240
inline void timeAttackGameOverScriptBegin();           // 0x401B09E0, ui/time_attack_ui.h:207
inline void time_attack_end();                         // 0x4012A570
inline void st_endingflow();                           // 0x40111B70
inline void st_activedemoflow();                       // 0x4010E168

inline void bootMemoryCardSaveScript(void* savePoint);  // 0x40160980, boot/boot_scripts.h:122

// 0x4010B790.  Not `inline`: the one definition is link/link_bridges.h's non-inline bridge.  The
// `(uint32_t, uint32_t, ...)` spellings in boss/snake.h and boss/yamori.h cannot take a1 = nullptr;
// declaring the bridge's signature here keeps every include position on the same entity.
int _gcCreateChildScriptObj(std::uint32_t entry, void* parent, std::uint32_t pool, std::uint32_t stackSize,
                            int extraSize, int priority, std::uint32_t name, void* parentThread);

inline void controllerAlertDisable(int32_t enable);
inline void aom_coopSpawnSecondPair();                                       // link/bridges/coop_second_pair.h
inline void aom_coopCheckBossLookCam(float innerRadius, float outerRadius);  // link/bridges/coop_lookcam.h
inline int SCRDeleteAllActiveScriptAnimationObj();
inline void setHorseAIStopFlag(std::int32_t flag);
inline void setEventScriptEnable(uint32_t enable);
inline void gameModeSet(int bits);
inline void PlayerSprStatusBegin();
inline void PlayerSprStatusEnd();
inline void LoadWaitCancel(int32_t cancelValue);
inline int32_t isInLoadWait();
inline float getFadeValue();
inline void gStatStartTimeAttack();
inline void ReplayGameOverScriptBegin();
inline int nico_CheckPlayerThroughObject(void* playerObj);
inline void bossStatInitCloudLayout();
inline void eventBgmAllClose();
inline void StartEndTelop(float duration);
inline void QuitCaptionSubThreadAll();
inline float getPlayerMaxHp();
inline void setPlayerMaxHp(float maxHp);
inline void setPlayerMaxGrip(float val);
inline void gStatInitNotOmakeInit();
inline void gStatLoadPlayerAccessories();
inline int32_t DisplayCaptionTableBlockWithDlLayer(uint32_t captionTable, uint32_t parentScriptObj, uint32_t priority,
                                                   uint32_t dlLayer, uint32_t statusCell);
inline int bgmStandby(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
inline void checkpointRestartSequence(int64_t timeAttackCleared, int64_t fade);
inline void seamlessStageRetryRestart();
inline void waitForStageLoadThenUnload();
inline bool aom_bossRushSkipShrineFade();                       // ui/boss_rush_backend.h
inline void aom_recordsTimeAttackBest(float time);              // ui/colossus_records_backend.h
inline void aom_endingCaptionLegend(std::uint32_t statusCell);  // ui/pause_save_ui_backend.h
extern uint32_t* g_stageDataBase;                               // &SH_StageDataDEFAULT

// Exact port of st_gameflow (RETAIL GAMECORE 0x40116C50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401145A0 -- rewritten state machine (boot stage 143, replay, ending captions)
// UPGRADED: coop -- the loop head builds or regroups P2 and horse 2; the colossus look-at check runs per player
// UPGRADED: boss_rush -- at a Boss Rush's start the loop head does not fade in the shrine; the first jump follows
// UPGRADED: colossus_records -- a new Time Attack best is told to the Records page
// UPGRADED: options_ui -- the first-clear captions after the ending show an OK popup's legend line
// UPGRADED: mods -- st_gameflow is hookable
inline void st_gameflow() {
    AOM_MOD_HOOK(st_gameflow);
    namespace pm = ::kernel::ps2mem;
    namespace nr = ::kernel::name_registry;
    using pm::ps2ptr;

    // section-8 script-object NAME strings
    constexpr std::uint32_t kNmStBootseq = cell::gamecore::strStBootseq;            // "st_bootseq"
    constexpr std::uint32_t kNmStGameflow = cell::gamecore::strStGameflowScript;    // "st_gameflow"
    constexpr std::uint32_t kNmCommon = cell::gamecore::strCommon;                  // "common"
    constexpr std::uint32_t kNmArrowManager = cell::gamecore::strArrowManager;      // "arrowManager"
    constexpr std::uint32_t kNmBoot = cell::gamecore::strBoot;                      // "boot"
    constexpr std::uint32_t kNmStartChara = cell::gamecore::strStartChara;          // "startChara"
    constexpr std::uint32_t kNmRootscript = cell::gamecore::strRootscript;          // "rootscript"
    constexpr std::uint32_t kNmStDispGameover = cell::gamecore::strStDispgameover;  // "st_dispgameover"
    constexpr std::uint32_t kEndingSegments = cell::gamecore::endingSegmentIds;     // {161, 162, 0}

    constexpr std::uint32_t kRootPtn = ::kernel::rootPtn;

    constexpr std::uint32_t kRootScriptGroup =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, rootScriptGroup));  // gcGlobalVar+0x280
    constexpr std::uint32_t kPlayerGroup =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerGroup));  // gcGlobalVar+0x2B0
    constexpr std::uint32_t kHorseGroup =
        (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, horseGroup));  // gcGlobalVar+0x2B4
    constexpr std::uint32_t kGameState = cell::gamecore::gameflowState;
    constexpr std::uint32_t kGameOverSel = cell::gamecore::gameOverSelection;
    constexpr std::uint32_t kStageFlags = cell::gamecore::gameflowStageFlags;
    constexpr std::uint32_t kGeoBlock = cell::gamecore::gameflowGeoBlock;

    std::int32_t& state = *ps2ptr<std::int32_t>(kGameState);
    std::int32_t& gameOver = *ps2ptr<std::int32_t>(kGameOverSel);
    std::int32_t* const stageFlag = ps2ptr<std::int32_t>(kStageFlags);
    std::int32_t& bootCnt = gameflowBootCount();
    std::int32_t& filmNoise = gameflowFilmNoise();
    std::int32_t& lowHp = lowHpFlag();
    std::int32_t& lowGrip = lowGripFlag();
    std::int32_t& bgmWait = gameflowBootBossWait();
    std::int32_t& lwsSubj = reinterpret_cast<std::int32_t&>(bossSubjectiveCameraLwsActive());
    std::int32_t& alertNest = ::alertNest();
    std::int32_t& pauseSt = reinterpret_cast<std::int32_t&>(pauseState());
    std::int32_t& replayMode = gameflowStartMenuKaisou();
    std::int32_t& gripReleased = ::gripReleased();
    const std::int32_t& taMode = ::gstatTimeAttackMode();  // gstatTimeAttackMode
    const std::int32_t& kaisou = gstatKaisouMode();        // gstatKaisouMode
    const std::int32_t& gvFlag428 = gcGlobal()->pauseGame;
    const float& gameClock = gcGlobal()->gameTime;

    // s8 = *(double*)0x4022F110 = 0x3FC9999999999999, one ULP below 0.2
    constexpr double kTwoTenths = 0x1.9999999999999p-3;

    // Slots whose address a callee keeps as a 32-bit word live in the ps2mem arena; sp52/sp56/sp64/sp68 are
    // sheet-request waits.
    static const std::uintptr_t s_cells = pm::createPartition(0x40, 0x10);
    std::int32_t& gameOverMenuDone = *reinterpret_cast<std::int32_t*>(s_cells + 0x00);
    std::int32_t& segment10Wait = *reinterpret_cast<std::int32_t*>(s_cells + 0x04);
    std::int32_t& bgmHandle = *reinterpret_cast<std::int32_t*>(s_cells + 0x08);
    std::int32_t& segmentWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x0C);
    std::int32_t& captionDone = *reinterpret_cast<std::int32_t*>(s_cells + 0x10);
    std::int32_t& sp52 = *reinterpret_cast<std::int32_t*>(s_cells + 0x14);
    std::int32_t& sp56 = *reinterpret_cast<std::int32_t*>(s_cells + 0x18);
    std::int32_t& sp64 = *reinterpret_cast<std::int32_t*>(s_cells + 0x1C);
    std::int32_t& sp68 = *reinterpret_cast<std::int32_t*>(s_cells + 0x20);
    std::int32_t& commonFsStartWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x24);
    std::int32_t& commonFsEndWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x28);
    std::int32_t& bootFsStartWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x2C);
    std::int32_t& bootFsEndWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x30);
    std::int32_t& charaFsStartWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x34);
    std::int32_t& charaFsEndWait = *reinterpret_cast<std::int32_t*>(s_cells + 0x38);
    const std::uint32_t a72 = static_cast<std::uint32_t>(s_cells + 0x04);
    const std::uint32_t a76 = static_cast<std::uint32_t>(s_cells + 0x08);
    const std::uint32_t a80 = static_cast<std::uint32_t>(s_cells + 0x0C);
    const std::uint32_t a84 = static_cast<std::uint32_t>(s_cells + 0x10);

    std::uint8_t sp0[16] = {};  // the ending's game-flag bytes, then its segment list
    std::int32_t bootChkDone = 0, sp24 = 0;
    std::int32_t sp48 = 0;
    std::int32_t sp88 = 0, mcBootChkObj = 0;
    bool startCharaPending = false, rootscriptCreated = false, skipCameraReset = false;

    std::int32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0;
    float f20 = 0.0f, f21 = 0.0f, f22 = 0.0f;
    std::int32_t v0 = 0, v1 = 0;

    auto resolveDef = [](const char* name) -> std::uint32_t {
        std::uint32_t addr = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), addr);
        return *ps2ptr<std::uint32_t>(addr);
    };
    auto resetCamera = []() { reset_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman()))); };
    auto waitDeaf = [](const std::int32_t& cell) {
        while (static_cast<std::uint32_t>(cell - 0xDEAF) >= 2u)
            ::gamecore::scrRun();
    };
    // A self-relative packed ref (18-bit back offset) to an indexed sheet entry.
    auto packedRef = [](std::uint32_t ref) -> std::uint32_t {
        const std::uint32_t w = *ps2ptr<std::uint32_t>(ref);
        const std::uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t ent = off != 0 ? *ps2ptr<std::uint32_t>(ref - off) : 0u;
        if (ent == 0 || ent == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(ent)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ps2ptr<::kernel::SheetHeader>(ent)->type->recordSize;
    };

    // =====================================================================================
    // Prologue
    // =====================================================================================
    aom_gfMark(0, "40116C50 enter st_gameflow");
    bootChkDone = 0;
    void* const self = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    scrInit(self);
    controllerAlertDisable(1);
    _gcCreateChildScriptObj(nr::handleOf(nr::fn::gamecore::gameMainLoopWithFadeTick), nullptr, kRootPtn, 0x2000u, 0, 4,
                            kNmStGameflow, self);
    _gcCreateChildScriptObj(nr::handleOf(nr::fn::gamecore::st_boss_status), nullptr, kRootPtn, 0x2000u, 0, 4,
                            kNmStGameflow, self);
    ::gamecore::scrRun();

    aom_gfMark(5, "40116D18 FsStart common");
    ::manager::sheetMgrSpecialFsStart(kNmCommon, 1, static_cast<std::int32_t>(s_cells + 0x24));
    rootscriptCreated = false;
    startCharaPending = true;
    f22 = 0.0f;
    skipCameraReset = false;
    waitDeaf(commonFsStartWait);
    ::gStatInit();

    aom_gfMark(8, "40116D74 languageMenuLoad");
    languageMenuLoad();
    ::kernel::platform::set_nowloadingflag(0);
    bootChooseLangScript();
    aom_gfMark(10, "40116DA0 wait menuSelected");
    while (menuSelected() == 0) {
        aom_gfSpin(10, "40116DA0 wait menuSelected");
        ::gamecore::scrRun();
    }
    bootSelectDisplayMode();
    languageMenuUnload();
    setSelectLanguageCode();
    ::kernel::platform::soundSetTickMode(::kernel::platform::displaymode() == 1 ? 50 : 60);
    ::kernel::platform::set_nowloadingflag(1);

    aom_gfMark(12, "40116E10 create st_mcBootChk");
    mcBootChkObj = gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(nr::handleOf(nr::fn::gamecore::st_mcBootChk)),
                                     static_cast<void*>(&bootChkDone), static_cast<int>(kRootPtn), 0x1000, 0, 4,
                                     ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmStBootseq)));
    aom_gfMark(13, "40116E1C commonDataLoad");
    sp88 = commonDataLoad(&sp24);
    // HOST (--skip-boot / AOM_SKIP_BOOT): take the binary's own no-boot arm (sp88 == 0), first pass only.
    const std::int32_t hostDiscSp88 = sp88;
    bool hostFirstPass = true;
    if (std::getenv("AOM_SKIP_BOOT"))
        sp88 = 0;
    aom_gfMark(14, "40116E38 wait gcCheckStageLoadFinish");
    while (gcCheckStageLoadFinish() == 0) {
        aom_gfSpin(14, "40116E38 wait gcCheckStageLoadFinish");
        ::gamecore::scrRun();
    }
    ::gamecore::scrRun();
    ::manager::sheetMgrSpecialFsEnd(kNmCommon, static_cast<std::int32_t>(s_cells + 0x28));
    waitDeaf(commonFsEndWait);

    gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(nr::handleOf(nr::fn::gamecore::arrowManagerInit)), nullptr,
                      static_cast<int>(kRootPtn), 0x3000, 0, 5,
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmArrowManager)));
    createPauseMenuMap();
    controllerAlertDisable(0);

    // The binary's jump targets below; every arm picks the next one in `at`.
    enum class At {
        restartHead,        // L_40116ED8
        gameStateLoop,      // L_401173E4
        stateDispatch,      // L_40117BE8
        gameOver,           // L_40117C18, states 1 and 2
        timeAttackEnd,      // L_40117E90
        markRetry,          // L_40117EC0, state 9
        timeAttackTime,     // the join of the two arms above
        gameOverResult,     // L_40117ED8
        timeAttackRetry,    // L_40118040
        stageReload,        // L_40118080, state 3
        reloadTail,         // L_40118110
        ending,             // L_40118148, state 4
        shrineJump,         // L_40118478, state 5
        seamlessRetry,      // L_401184F0, state 6
        activeDemo,         // L_40118560, state 7
        checkpointRestart,  // L_40118588, state 8
        trap,               // L_401185A0
    };
    At at = At::restartHead;
    for (;;) {
        switch (at) {
        case At::restartHead:
            aom_gfMark(20, "40116ED8 restart head");
            if (!hostFirstPass)
                sp88 = hostDiscSp88;
            hostFirstPass = false;
            controllerAlertDisable(1);
            SCRDeleteAllActiveScriptAnimationObj();
            s3 = 0;
            ::manager::free_all_emitter_and_particle_particle_manager();
            setHorseAIStopFlag(1);
            FlushStageManager(0);
            setSmallManagerSystemLock(1);
            bootCnt += 1;
            if (mcBootChkObj == 0)
                bootChkDone = 1;
            {
                std::int32_t n = alertNest + 1;
                if (n < 0)
                    n = 0;
                mcBootChkObj = 0;
                alertNest = n;
            }
            PauseGame(1);

            if (sp88 != 0) {
                s2 = 0;
                {
                    const std::int32_t demoFlag = static_cast<std::int32_t>(*getDemoEnableFlag());
                    const std::int32_t count = bootCnt;  // 0x40116F6C, a plain-bne delay slot: read on both paths
                    if (demoFlag == 0)
                        s2 = (count < 2) ? 1 : 0;
                    if (count == 1) {
                        aom_gfMark(26, "40116F80 boot FS + stage 143");
                        ::gamecore::scrRun();
                        ::manager::sheetMgrSpecialFsStart(kNmBoot, 1, static_cast<std::int32_t>(s_cells + 0x2C));
                        waitDeaf(bootFsStartWait);
                        stagemanager_loadstagecore(kRootPtn, 143u, static_cast<std::uint64_t>(-1), 0u);
                        stageFlag[0] = 0;
                        stageFlag[3] = 1;
                        stageFlag[1] = -1;
                        stageFlag[2] = 0;
                        stageFlag[4] = 0;
                        aom_gfMark(30, "40117038 create un_bootMcCheckAndSceLogoSequence");
                        gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(
                                              nr::handleOf(nr::fn::gamecore::bootMcCheckAndSceLogoSequence)),
                                          ::kernel::ps2mem::ps2ptr<void>(kStageFlags), static_cast<int>(kRootPtn),
                                          0x1000, 0, 4,
                                          ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmStBootseq)));
                        ::gamecore::scrRun();
                        ::manager::sheetMgrSpecialFsEnd(kNmBoot, static_cast<std::int32_t>(s_cells + 0x30));
                        waitDeaf(bootFsEndWait);
                        aom_gfMark(34, "40117094 wait stageFlag[0]");
                        while (stageFlag[0] == 0) {
                            aom_gfSpin(34, "40117094 wait stageFlag[0]");
                            ::gamecore::scrRun();
                        }
                    } else {
                        ::gamecore::scrRun();
                        bootmccheckscriptNoBoot();
                    }
                }
                aom_gfMark(38, "401170E4 wait sp20");
                while (bootChkDone == 0) {
                    aom_gfSpin(38, "401170E4 wait sp20");
                    ::gamecore::scrRun();
                }
                if (s2 == 0)
                    ::gStatInit();
                if (startCharaPending) {
                    s1 = (sp24 < 0) ? 45 : sp24;
                    ::gamecore::scrRun();
                    ::manager::sheetMgrSpecialFsStart(kNmStartChara, 1, static_cast<std::int32_t>(s_cells + 0x34));
                    waitDeaf(charaFsStartWait);
                    gStatLoadPlayerChara(s1);
                    gStatLoadHorseChara(s1);
                    ::gamecore::scrRun();
                    ::manager::sheetMgrSpecialFsEnd(kNmStartChara, static_cast<std::int32_t>(s_cells + 0x38));
                    waitDeaf(charaFsEndWait);
                    startCharaPending = false;
                }
                if (!rootscriptCreated) {
                    rootscriptCreated = true;
                    v0 = gcCreateScriptObj(
                        ::kernel::ps2mem::ps2ptr<void>(nr::handleOf(nr::fn::gamecore::rootscripttest)), nullptr,
                        static_cast<int>(kRootPtn), 0x2000, 0, 2,
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmRootscript)));
                    ::kernel::isysAddGroupWithLinkParam(v0, static_cast<std::int32_t>(kRootScriptGroup), 0, 0);
                }
                ::manager::adpcmGamePause(0);
                ::kernel::sndSepPauseAll(0);
                if (s2 != 0) {
                    SetCamFinalizerReady(1);
                    while (gcCheckStageLoadFinish() == 0)
                        ::gamecore::scrRun();
                    v0 = stageFlag[4];
                    stageFlag[3] = 0;  // 0x4011727C, the delay slot of the test
                    if (v0 == 0) {
                        while (stageFlag[4] == 0)
                            ::gamecore::scrRun();
                    }
                    stagemanager_unloadstagecore(143);
                } else {
                    aom_gfMark(59, "401172C0 st_opflow");
                    bossStatInitCloudLayout();
                    st_opflow(&waitForStageLoadThenUnload, &sp48);
                    if (sp48 != 0) {
                        checkpointRestartSequence(0, 0);
                        s3 = 1;
                    } else {
                        skipCameraReset = true;
                    }
                }
                if (::gamecore::bossStatGetActiveBoss() == 0)
                    bossStatSetActiveBoss(bossStatSrhSheetAliveBoss());
            } else {
                s2 = 1;
                ::gamecore::scrRun();
                bootmccheckscriptNoBoot();
                if (std::getenv("AOM_SKIP_BOOT") && startCharaPending) {
                    // HOST (--skip-boot): the startChara and rootscript steps of the boot arm, then New Game's first
                    // two stage loads (horse tack, world-common layout + sky), which the seamless streamer needs.
                    const char* startStage = std::getenv("AOM_START_STAGE");
                    const bool world = !(startStage && std::atoi(startStage) != 1);
                    if (world) {
                        const char* area = std::getenv("AOM_START_AREA");
                        s1 = area ? std::atoi(area) : sp24;
                        s1 = (s1 < 0) ? 45 : s1;
                        ::gamecore::scrRun();
                        ::manager::sheetMgrSpecialFsStart(kNmStartChara, 1, static_cast<std::int32_t>(s_cells + 0x34));
                        waitDeaf(charaFsStartWait);
                        gStatLoadPlayerChara(s1);
                        gStatLoadHorseChara(s1);
                        ::gamecore::scrRun();
                        ::manager::sheetMgrSpecialFsEnd(kNmStartChara, static_cast<std::int32_t>(s_cells + 0x38));
                        waitDeaf(charaFsEndWait);
                    }
                    startCharaPending = false;
                    if (!rootscriptCreated) {
                        rootscriptCreated = true;
                        v0 = gcCreateScriptObj(
                            ::kernel::ps2mem::ps2ptr<void>(nr::handleOf(nr::fn::gamecore::rootscripttest)), nullptr,
                            static_cast<int>(kRootPtn), 0x2000, 0, 2,
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmRootscript)));
                        ::kernel::isysAddGroupWithLinkParam(v0, static_cast<std::int32_t>(kRootScriptGroup), 0, 0);
                    }
                    if (world) {
                        stagemanager_loadstagecore(kRootPtn, 7u, static_cast<std::uint64_t>(-1), 0u);
                        stagemanager_loadstagecore(kRootPtn, 199u, static_cast<std::uint64_t>(-1), 0u);
                        SetCamFinalizerReady(1);
                    }
                }
            }

            if (s2 != 0) {
                ::gamecore::scrRun();
                ::manager::sheetMgrAllReqWait(static_cast<std::int32_t>(s_cells + 0x14));
                waitDeaf(sp52);
                checkReadyPlayerCollision();
                resetCamera();
            }
            initPauseMenuMap();
            if (sp88 != 0 && s3 == 0)
                gStatCheckPointSave();
            {
                std::int32_t n = alertNest - 1;
                if (n < 0)
                    n = 0;
                alertNest = n;
            }
            controllerAlertDisable(0);
            [[fallthrough]];

        case At::gameStateLoop:
            aom_gfMark(75, "401173E4 game-state loop head");
            ::manager::free_all_emitter_and_particle_particle_manager();
            setEventScriptEnable(1);
            setHorseAIStopFlag(0);
            setSmallManagerSystemLock(0);
            gameModeSet(1);
            ReleaseGame(1);
            if (_omakeSelectFlagChk(25) != 0) {
                lwsSubj = 1;
                begin_check_and_boot_boss_subjective_camera_lws_animation();
            } else {
                end_check_and_boot_boss_subjective_camera_lws_animation();
                lwsSubj = 0;
            }
            allArrowRelease();
            forceLoadSeamlessStage();
            aom_coopSpawnSecondPair();
            setNowLoadingMessageDisplayFlag(0);

            if (_gameFlagChk(27) == 0) {
                if (_gameFlagChk(26) != 0) {
                    _gameFlagCls(26);
                    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                            static_cast<std::uint32_t>(SCRGetFirstObj(kPlayerGroup))),
                        static_cast<int>(
                            ps2ptr<ScriptCtrlDef>(resolveDef("ScriptCtrlDef_SCRPlayerSleepStart"))->statusBit));
                    ::gamecore::scrRun();
                    resetCamera();
                    ::gamecore::scrRun();
                    ::manager::sheetMgrAllReqWait(static_cast<std::int32_t>(s_cells + 0x18));
                    waitDeaf(sp56);
                    ::gamecore::fadeIn(3.0f, 0, 0);
                    f20 = gameClock;
                    for (float d = f20 - f20; d < 0.5f; d = gameClock - f20)
                        ::gamecore::scrRun();
                    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                            static_cast<std::uint32_t>(SCRGetFirstObj(kPlayerGroup))),
                        static_cast<int>(
                            ps2ptr<ScriptCtrlDef>(resolveDef("ScriptCtrlDef_SCRPlayerSleepEnd"))->statusBit));
                } else {
                    if (!skipCameraReset) {
                        f20 = gameClock;
                        for (float d = f20 - f20; d < 0.1f; d = gameClock - f20)  // 0x3DCCCCCC
                            ::gamecore::scrRun();
                        resetCamera();
                        f20 = gameClock;
                        for (float d = f20 - f20; d < 0.1f; d = gameClock - f20)
                            ::gamecore::scrRun();
                    }
                    while (bgmWait != 0)
                        ::gamecore::scrRun();
                    if (!aom_bossRushSkipShrineFade())
                        ::gamecore::fadeIn(1.0f, 1, 0);
                }
            }
            aom_gfMark(86, "40117694 PlayerSprStatusBegin");
            PlayerSprStatusBegin();
            s3 = 0;
            reinterpret_cast<std::uint32_t&>(::vschedGameTimeExec()) = 1u;  // vschedGameTimeExec
            skipCameraReset = false;
            if (_gameFlagChk(27) == 0) {
                state = kGameflowPlay;
            } else {
                bossStatSetDeadBoss(::gamecore::bossStatGetActiveBoss() - static_cast<int>(sizeof(BossStatus)));
                state = kGameflowShrineJump;
            }
            bossStatInitCloudLayout();
            LoadWaitCancel(2);
            while (isInLoadWait() != 0)
                ::gamecore::scrRun();
            if (taMode != 0) {
                f21 = 1.0f;
                f20 = 0.0f;
                while (getDemoBarFade() != f21 || getFadeValue() != f20)
                    ::gamecore::scrRun();
                gStatStartTimeAttack();
            }
            gameModeCls(1);
            if (state == kGameflowPlay) {
                s5 = 1;
                s4 = 2;
                do {  // 401177A4 per-frame loop
                    aom_gfSpin(89, "401177A4 per-frame loop head");
                    if (lwsSubj != 0) {
                        const std::int32_t boss = static_cast<std::int32_t>(::gamecore::bossStatGetActiveBoss());
                        if (boss != 0 && bossEyeCameraDisableCount() == 0 &&
                            _gameFlagChk(static_cast<std::int32_t>(
                                ps2ptr<BossStatus>(static_cast<std::uint32_t>(boss))->bootFlag)) != 0) {
                            aom_coopCheckBossLookCam(50.0f, 60.0f);
                        } else {
                            end_check_and_boot_boss_subjective_camera_lws_animation();
                        }
                    }
                    if (pauseSt != 1) {
                        {
                            const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
                            s1 = 0;
                            if ((pad->held & ::kernel::kIosPadStart) == 0 || getDemoBarFade() != 1.0f ||
                                pauseDisableCount() != 0 || (::__gameMode() & 1) != 0 ||
                                *ps2ptr<std::int32_t>(cell::gamecore::playerEnableDeath) ==
                                    0) {  // pause inhibit, __gameMode, playerEnableDeath
                                s3 = 0;
                            } else if (s3 != 0) {
                                s1 = 1;
                            } else if ((pad->pressed & ::kernel::kIosPadStart) != 0) {
                                s3 = 1;
                            }
                        }
                        if (s1 != 0) {
                            const bool blocked = gvFlag428 != 0;
                            s3 = 0;  // 0x401178BC, the delay slot of the test
                            if (!blocked) {
                                PauseGame(1);
                                ::manager::scriptIntrSignal(resolveDef("ScrIntrDef_MENU_PAUSE"));
                            }
                        }
                    } else {
                        s0 = (replayMode == 0) ? GetTimeAttackNextPhase() : ::GetReplayNextPhase();
                        if (s0 == s5) {
                            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                                ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                    static_cast<std::uint32_t>(SCRGetFirstObj(kPlayerGroup))),
                                static_cast<int>(
                                    ps2ptr<ScriptCtrlDef>(resolveDef("ScriptCtrlDef_SCRPlayerPrayEnd"))->statusBit));
                            time_attack_start();
                        } else if (s0 == 4) {
                            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                                ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                    static_cast<std::uint32_t>(SCRGetFirstObj(kPlayerGroup))),
                                static_cast<int>(
                                    ps2ptr<ScriptCtrlDef>(resolveDef("ScriptCtrlDef_SCRPlayerPrayEnd"))->statusBit));
                        }
                        if (s0 != 0) {
                            gameModeCls(1);
                            pauseSt = 0;
                            ::manager::adpcmGamePause(0);
                            ::kernel::sndSepPauseAll(0);
                        }
                    }
                    // false skips the clear at 0x40117B70 (L_40117B7C).
                    const bool clearLow = [&]() {
                        if (taMode == s4) {
                            if (gvFlag428 != 0)
                                return true;
                            v1 = state;
                            if (bossStatBootChk() < 0)
                                v1 = s4;
                            state = v1;
                            const std::uint32_t obj =
                                packedRef(static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss()) + 208);
                            if (obj != 0) {
                                v1 = state;
                                if (nico_CheckPlayerThroughObject(
                                        reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj))) != 0)
                                    v1 = s4;
                                state = v1;
                            }
                        }
                        if (gvFlag428 == 0) {
                            s0 = gameflowAlertDisable();
                            if (s0 == 0) {
                                s1 = 1;
                                f20 = getPlayerGrip();
                                {
                                    const float hpRatio = _getPlayerHpRatio();
                                    lowHp = (static_cast<double>(hpRatio) < kTwoTenths) ? s1 : s0;
                                    const float gripRatio = ::vu0::ps2_div(f20, getPlayerMaxGrip());
                                    lowGrip = (static_cast<double>(gripRatio) < kTwoTenths) ? s1 : s0;
                                }
                                if (0.0f < f20) {
                                    gripReleased = 0;
                                } else if (gripReleased == 0) {
                                    gripReleased = s1;
                                    const std::int64_t obj = SCRGetFirstObj(kPlayerGroup);
                                    ::manager::SetGeometryPointerNodePosState(
                                        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                            static_cast<std::uint32_t>(kGeoBlock)),
                                        static_cast<std::int32_t>(obj), 0, const_cast<float*>(&::IdentityQuaternion[0]),
                                        const_cast<float*>(&::ZeroPoint[0]));
                                    ::manager::sePlay3D(static_cast<std::int32_t>(resolveDef("SeList_grip_release")),
                                                        kGeoBlock, 0u, 0u);
                                }
                                return false;
                            }
                        }
                        return true;
                    }();
                    if (clearLow) {
                        lowGrip = 0;
                        lowHp = 0;
                    }
                    ::gamecore::scrRun();
                } while (state == kGameflowPlay);
            }

            aom_gfMark(90, "40117B94 state-arm entry");
            PlayerSprStatusEnd();
            if (state != kGameflowActiveDemo)
                activeDemoAbort();
            setEventScriptEnable(0);
            s4 = 0;
            setSmallManagerSystemLock(1);
            lowGrip = 0;
            lowHp = 0;
            s2 = 0;
            s3 = 0;
            [[fallthrough]];

        case At::stateDispatch:
            switch (static_cast<std::uint32_t>(state - 1)) {  // the 9-word table at 0x4022F120
            case kGameflowGameOver - 1:
            case 1:
                at = At::gameOver;
                break;
            case kGameflowStageReload - 1:
                at = At::stageReload;
                break;
            case kGameflowEnding - 1:
                at = At::ending;
                break;
            case kGameflowShrineJump - 1:
                at = At::shrineJump;
                break;
            case kGameflowSeamlessRetry - 1:
                at = At::seamlessRetry;
                break;
            case kGameflowActiveDemo - 1:
                at = At::activeDemo;
                break;
            case kGameflowCheckpointRestart - 1:
                at = At::checkpointRestart;
                break;
            case 8:
                at = At::markRetry;
                break;
            default:
                at = At::trap;
                break;
            }
            continue;

        // ---- states 1 and 2: game over ---------------------------------------------------------
        case At::gameOver: {
            gameOverMenuDone = 0;
            const std::int32_t boss = static_cast<std::int32_t>(::gamecore::bossStatGetActiveBoss());
            if (boss != 0 && _gameFlagChk(static_cast<std::int32_t>(
                                 ps2ptr<BossStatus>(static_cast<std::uint32_t>(boss))->bootFlag)) != 0)
                _gameWorkSet(13, static_cast<std::int32_t>(_gameWorkChk(13)) + 1);
        }
            f21 = 5.0f;
            bgmScriptSetStatus(1);
            f20 = gameClock;
            for (;;) {
                s1 = bgmStandby(resolveDef("AdpcmSeq_game_over"), 0u, 0u, 0u);
                if (s1 != 0)
                    break;
                ::gamecore::scrRun();
            }
            while (gameClock - f20 < f21)
                ::gamecore::scrRun();
            f20 = 1.0f;
            while (getDemoBarFade() != f20)
                ::gamecore::scrRun();
            bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(s1))));
            PauseGame(1);
            CancelCaptionSubThreadAll();
            eventBgmAllClose();
            ::manager::adpcmGamePause(1);
            ::kernel::sndSepPauseAll(1);
            if (taMode == 0) {
                gcCreateScriptObj(
                    ::kernel::ps2mem::ps2ptr<void>(nr::handleOf(nr::fn::gamecore::startSpriteMenuAnimAndWait)),
                    static_cast<void*>(&gameOverMenuDone), static_cast<int>(kRootPtn), 0x1000, 0, 4,
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kNmStDispGameover)));
                while (gameOverMenuDone == 0)
                    ::gamecore::scrRun();
                s2 = (_gameFlagChk(370) != 0) ? 1 : -1;
                s4 = static_cast<std::int32_t>(_gameWorkChk(13));
            } else {
                if (replayMode == 0)
                    timeAttackGameOverScriptBegin();
                else
                    ReplayGameOverScriptBegin();
                ::gamecore::scrRun();
                if (replayMode == 0) {
                    while ((v1 = GetTimeAttackNextPhase()) == 0)
                        ::gamecore::scrRun();
                } else {
                    while ((v1 = ::GetReplayNextPhase()) == 0)
                        ::gamecore::scrRun();
                }
                gameOver = (v1 == 1) ? 0 : 1;
            }
            bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(s1))), nullptr,
                    5.0f);
            if (taMode == 0) {
                at = At::gameOverResult;
                continue;
            }
            if (gameOver == 1) {
                at = At::timeAttackEnd;
                continue;
            }
            if (gameOver != 0) {
                at = At::timeAttackTime;
                continue;
            }
            [[fallthrough]];

        case At::markRetry:
            gameOver = 10;
            at = At::timeAttackTime;
            continue;

        case At::timeAttackEnd:
            time_attack_end();
            gameOver = 0;
            if (filmNoise != 0) {
                ::kernel::isysRequestDeleteObj(filmNoise);
                filmNoise = 0;
            }
            [[fallthrough]];

        case At::timeAttackTime:
            f22 = timeAttackTimeScriptEnd();
            [[fallthrough]];

        case At::gameOverResult:
            v1 = gameOver;
            if (v1 != 1) {
                if (v1 < 2) {
                    if (v1 != 0) {
                        at = At::trap;
                        continue;
                    }
                } else {
                    at = (v1 == 10) ? At::timeAttackRetry : At::trap;
                    continue;
                }
                ::gamecore::fadeOut(1.0f, 1, 0);
                setNowLoadingMessageDisplayFlag(1);
                checkpointRestartSequence(s3, 1);
                if (s3 != 0) {
                    const float best = time_attack_get_best_time();
                    if (0.0f < f22 && (best == 0.0f || f22 < best)) {
                        time_attack_set_best_time(f22);
                        aom_recordsTimeAttackBest(f22);
                    }
                }
                if (s2 != 0) {
                    _gameWorkSet(13, s4);
                    if (s2 > 0)
                        _gameFlagSet(370);
                }
                bgmScriptSetStatus(0);
                CancelCaptionSubThreadAll();
                ::manager::adpcmGamePause(0);
                ::kernel::sndSepPauseAll(0);
                at = At::gameStateLoop;
                continue;
            }
            setNowLoadingMessageDisplayFlag(1);
            SetStageManagerAreaPreload(0);
            ::gamecore::scrRun();
            ::manager::sheetMgrAllReqWait(static_cast<std::int32_t>(s_cells + 0x1C));
            waitDeaf(sp64);
            CancelCaptionSubThreadAll();
            bgmScriptSetStatus(0);
            at = At::reloadTail;
            continue;

        case At::timeAttackRetry:
            ::gamecore::fadeOut(1.0f, 1, 0);
            setNowLoadingMessageDisplayFlag(1);
            bgmScriptSetStatus(0);
            ::manager::adpcmGamePause(0);
            ::kernel::sndSepPauseAll(0);
            time_attack_retry();
            at = At::seamlessRetry;
            continue;

        // ---- state 3: stage reload ---------------------------------------------------------------
        case At::stageReload:
            if (taMode != 0) {
                at = At::timeAttackEnd;
                continue;
            }
            ::gamecore::fadeOut(1.0f, 1, 0);
            setNowLoadingMessageDisplayFlag(1);
            SetStageManagerAreaPreload(0);
            ::gamecore::scrRun();
            ::manager::sheetMgrAllReqWait(static_cast<std::int32_t>(s_cells + 0x20));
            waitDeaf(sp68);
            CancelCaptionSubThreadAll();
            [[fallthrough]];

        case At::reloadTail:
            if (SCRGetFirstObj(kHorseGroup) == 0)
                gStatLoadHorseChara(-1);
            ::gStatInit();
            gStatLoadPlayerAccessories();
            at = At::restartHead;
            continue;

        // ---- state 4: ending -------------------------------------------------------------------
        case At::ending:
            s3 = ::manager::mcGetGameClearFlag();
            PauseGame(1);
            ::gamecore::fadeOut(2.0f, 1, 0);
            setNowLoadingMessageDisplayFlag(1);
            gStatUnloadPlayerChara();
            gStatUnloadHorseChara();
            setEventScriptEnable(1);
            st_endingflow();
            setEventScriptEnable(0);
            {
                const int stageData = static_cast<int>(reinterpret_cast<std::uintptr_t>(g_stageDataBase));
                sheetMgrLoadSegmentIndex(stageData, 10, &segment10Wait);
                waitDeaf(segment10Wait);
                s1 = 0;
                startCharaPending = false;
                StartEndTelop(0.0f);
                s0 = 217;
                sheetMgrUnloadSegmentIndex(stageData, 10, nullptr);
                gStatLoadPlayerChara(45);
                gStatLoadHorseChara(45);
                s2 = getGameClearCnt();
                f20 = getPlayerMaxHp();
                f21 = getPlayerMaxGrip();
                for (; s0 < 233; ++s0, ++s1)
                    sp0[s1] = static_cast<std::uint8_t>(_gameFlagChk(s0));
                gStatInitNotOmakeInit();
                s1 = 0;
                setPlayerMaxHp(f20);
                setPlayerMaxGrip(f21);
                for (s0 = 217; s0 < 233; ++s0, ++s1) {
                    if (sp0[s1] != 0)
                        _gameFlagSet(s0);
                }
                setGmaeClearCnt(s2 + 1);
                setClearGameHotStartFlag(1);
                bootMemoryCardSaveScript(
                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(resolveDef("SavePoint_SAVE_F4"))));
                ::manager::mcSetGameClearFlag();
                if (s3 == 0) {
                    bgmHandle = 0;
                    s5 = 0;
                    std::memcpy(sp0, ps2ptr<std::uint8_t>(kEndingSegments), 12);
                    const std::uint32_t horseLoop = resolveDef("AdpcmSeq_M29_horse_Loop");
                    for (;;) {
                        const std::int32_t w = bgmStandby(horseLoop, 0u, 0u, a76);
                        bgmHandle = w;
                        if (w != 0)
                            break;
                        ::gamecore::scrRun();
                    }
                    for (std::uint32_t* seg = reinterpret_cast<std::uint32_t*>(sp0); *seg != 0; ++seg) {
                        s1 = static_cast<std::int32_t>(*seg);
                        ::gamecore::fadeOut(3.0f, 1, 0);
                        sheetMgrLoadSegmentIndex(stageData, s1, &segmentWait);
                        waitDeaf(segmentWait);
                        const std::uint32_t table =
                            ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(stageData))->dataAdrs +
                            static_cast<std::uint32_t>(s1) * 20u;
                        if (s5 == 0) {
                            bgmPlay(100.0f, reinterpret_cast<char*>(
                                                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(bgmHandle))));
                            s5 = 1;
                        }
                        DisplayCaptionTableBlockWithDlLayer(table + 4, 0, 0, 28, a84);
                        while (captionDone == 0) {
                            aom_endingCaptionLegend(a84);
                            if (::manager::spriteMenuCheckSelectPushPad() == 1)
                                QuitCaptionSubThreadAll();
                            ::gamecore::scrRun();
                        }
                        sheetMgrUnloadSegmentIndex(stageData, s1, nullptr);
                    }
                    bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(bgmHandle))),
                            nullptr, 1.0f);
                }
            }
            ::gStatInit();
            at = At::restartHead;
            continue;

        // ---- state 5: shrine jump --------------------------------------------------------------
        case At::shrineJump:
            _gameWorkSet(13, 0);
            if (taMode == 0) {
                st_jumphokoraflow();
                skipCameraReset = true;
                jumpSekiban() = 0;
                at = At::gameStateLoop;
                continue;
            }
            {
                void* const cameraman = get_main_cameraman();
                s3 = (kaisou == 0) ? 1 : 0;
                PauseGame(1);
                ::gamecore::fadeOut(1.0f, 1, 0);
                compel_end_lws_movie_mode_game_camera(cameraman);
            }
            at = At::timeAttackEnd;
            continue;

        // ---- state 6: seamless retry -----------------------------------------------------------
        case At::seamlessRetry:
            seamlessStageRetryRestart();
            CancelCaptionSubThreadAll();
            if (kaisou != 0 && filmNoise == 0) {
                filmNoise = static_cast<std::int32_t>(
                    _SCRSetupLWS(resolveDef("ScriptAnimationObjDef_FILM_NOISE_TIMEATTACK"), 0u,
                                 cell::kernel::ZeroPoint,  // ZeroPoint (retail KERNEL .data; the reloc names it)
                                 cell::kernel::IdentityQuaternion,  // IdentityQuaternion (retail KERNEL .data)
                                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(self))));
                _SCRStartLWS(static_cast<std::uint64_t>(static_cast<std::uint32_t>(filmNoise)), -1, 5, 0);
            }
            at = At::gameStateLoop;
            continue;

        // ---- state 7: active demo --------------------------------------------------------------
        case At::activeDemo:
            st_activedemoflow();
            if (state == kGameflowGameOver) {
                at = At::stateDispatch;
                continue;
            }
            skipCameraReset = true;
            at = At::gameStateLoop;
            continue;

        // ---- state 8: checkpoint restart -------------------------------------------------------
        case At::checkpointRestart:
            checkpointRestartSequence(0, 1);
            at = At::gameStateLoop;
            continue;

        case At::trap:
            std::abort();  // 0x401185A0 `break` trap

            for (;;) {
                ::gamecore::scrRun();  // 0x401185A8, reachable only by falling through the trap
            }
        }
    }
}

}  // namespace gamecore
