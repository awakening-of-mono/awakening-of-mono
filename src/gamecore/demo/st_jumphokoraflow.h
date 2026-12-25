#pragma once
#include "demo_flow_decls.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../player/player_start.h"  // player_start_re::resolveImport / rd32
#include "../boss/boss_status_struct.h"

namespace gamecore {

// Exact port of bossStatGetDeadBoss (PREVIEW GAMECORE 0x4010FAE8)
// UPGRADED: mods -- bossStatGetDeadBoss is hookable
inline int32_t bossStatGetDeadBoss() {
    AOM_MOD_HOOK(bossStatGetDeadBoss);
    return deadBoss();
}

}  // namespace gamecore

// Zero-arg at namespace scope.
namespace gamecore {
void gStatLoadPlayerAccessories();
}

inline void setNowLoadingEffectDisplayFlagHokoraBack(int32_t newObjId, int32_t parent,
                                                     int32_t waitForComplete);  // effects/now_loading_effect.h
inline void reset_game_camera(char* gameCam);                                   // camera/game_camera.h
namespace gamecore {
inline void SetupStageManagerWithVariationId(int32_t stageId, int32_t variationId);
void setNowLoadingMessageDisplayFlag(int flag);  // demo/demo_wire.cpp
}  // namespace gamecore
extern "C" void initPauseMenuMap();

// Exact port of st_jumphokoraflow (RETAIL GAMECORE 0x4011AA40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401177C0 -- 0xEC rows (+0x94.. links), the HokoraBack loading effect on a first return, stage-manager variation setup, player and horse placed from the row, tail-calls initPauseMenuMap
// UPGRADED: mods -- st_jumphokoraflow is hookable
inline void st_jumphokoraflow() {
    AOM_MOD_HOOK(st_jumphokoraflow);
    if (AOM_DBG_ON(DiagBoss))
        AOM_DBG_LOG("[boss-trace] st_jumphokoraflow entered");

    namespace xi = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    auto decode = [undef](std::uint32_t ref) -> std::uint32_t {
        const std::uint32_t w = xi::rd32(ref);
        const std::uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t rec = off != 0 ? xi::rd32(ref - off) : 0u;
        if (rec == 0 || rec == undef)
            return 0;
        return ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->type->recordSize;
    };
    auto poseidon = []() -> std::uint32_t { return xi::rd32(xi::resolveImport("BossStatus_POSEIDON")); };
    std::int32_t* const loadingDone = &hokoraBackLoadingDone();
    const std::uint32_t jumphokoraFlag = cell::gamecore::jumphokoraFlag;

    const std::uint32_t boss = static_cast<std::uint32_t>(gamecore::bossStatGetDeadBoss());  // 4011aa64
    ::gamecore::scrInit(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));  // 4011aa74
    gamecore::bgmEnvTickProckMask(1);                                                              // 4011aa7c

    std::int32_t bgmHandle = 0;
    if (gamecore::_gameFlagChk(0x1b) == 0) {               // 4011aa84
        const std::uint32_t music = decode(boss + offsetof(::gamecore::BossStatus, hokoraMusic));  // 4011aa90..f0
        if (music != 0) {
            while ((bgmHandle = gamecore::bgmStandby(music, 0, 0, 0)) == 0)
                ::gamecore::scrRun();  // 4011ab08..28
            gamecore::bgmPlay(0.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(bgmHandle))));
            gamecore::bgmChangeVol(100.0f, 0.5f, ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(bgmHandle)));
        }
    }

    gamecore::PauseGame(1);                   // 4011ab54
    if (gamecore::_gameFlagChk(0x1b) == 0) {  // 4011ab5c
        *loadingDone = 0;                     // 4011ab78
        ::setNowLoadingEffectDisplayFlagHokoraBack(1, static_cast<int32_t>(cell::gamecore::hokoraBackLoadingDone),
                                                   1);  // 4011ab7c
    } else {
        gamecore::fadeOut(2.0f, 1, 0);  // 4011ab98
    }

    compel_end_lws_movie_mode_game_camera(gamecore::get_main_cameraman());  // 4011abac
    ::gamecore::setDefaultFsEffect();                                       // 4011abb4
    gamecore::PauseStageBoundaryManager(0);                                 // 4011abbc

    if (gamecore::_gameFlagChk(0x1b) == 0 || boss == poseidon()) {  // 4011abc4..d8
        const bool isPoseidon = boss == poseidon();
        gamecore::SetStageManagerAreaPreload(isPoseidon ? 0 : 0x2d);        // 4011abf8 movz
        gamecore::SetupStageManagerWithVariationId(1, isPoseidon ? 0 : 1);  // 4011ac0c
    }

    gamecore::setDemoBar(1.0f, 2.0f);  // 4011ac24
    gamecore::gameModeSet(1);          // 4011ac2c
    gamecore::PauseCamFinalizer(1);    // 4011ac34
    const uint64_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 4011ac3c
    gamecore::ResetObject(playerObj);                                                             // 4011ac48
    manager::CharaCtrlResetPlayableCtrlStatus(static_cast<int32_t>(playerObj));                   // 4011ac50
    mapLogReset();                                                                                // 4011ac58
    gamecore::gameflowSheetMgrAllReqWait();                                                       // 4011ac60
    *loadingDone = 1;                              // 4011ac70 (delay slot)
    ::gamecore::gStatLoadPlayerAccessories();      // 4011ac6c
    gamecore::setNowLoadingMessageDisplayFlag(0);  // 4011ac74

    const bool firstReturn = gamecore::_gameFlagChk(0x1b) == 0;  // 4011ac7c / ac8c sltiu
    gamecore::_gameFlagSet(0x1b);                                // 4011ac88
    bool saveFlag = firstReturn;
    if (boss == poseidon()) {  // 4011ac90
        gamecore::gameFlowLoadStageBgmAndFade(
            0x18, bgmHandle, static_cast<int32_t>(xi::rd32(xi::resolveImport("AdpcmSeq_HOME_BOSS_12_1"))), 0, 1,
            saveFlag);  // 4011acb8
        saveFlag = false;
        gamecore::PauseStageBoundaryManager(0);  // 4011acc0
        bgmHandle = 0;
        gamecore::gameflowSheetMgrAllReqWait();            // 4011acc8
        gamecore::SetStageManagerAreaPreload(0x2d);        // 4011acd0
        gamecore::SetupStageManagerWithVariationId(1, 1);  // 4011acdc
        gamecore::PauseCamFinalizer(1);                    // 4011ace4
        gamecore::gameflowSheetMgrAllReqWait();            // 4011acec
    }
    gamecore::gameFlowLoadStageBgmAndFade(xi::rd32(boss + offsetof(::gamecore::BossStatus, hokoraStage)), bgmHandle,
                                          decode(boss + offsetof(::gamecore::BossStatus, hokoraStageBgm)), 0x2d, 0,
                                          saveFlag);  // 4011ad64
    ::gamecore::_gameFlagCls(0x1b);                   // 4011ad6c

    // 0x4022CC9C = jumphokoraFlag + 4, compared signed (`slt`) against the `lh` at +0xA0.
    if (ps2ptr<::gamecore::BossStatus>(boss)->hokoraSecondStage != 0) {  // 4011ad74
        const std::int32_t progress = *ps2ptr<std::int32_t>(jumphokoraFlag + 4u);
        if (progress != 0 &&
            progress < ps2ptr<::gamecore::BossStatus>(boss)->hokoraProgressLimit) {  // 4011ad8c / 4011ad98
            gamecore::gameFlowLoadStageBgmAndFade(
                static_cast<uint64_t>(static_cast<int64_t>(ps2ptr<::gamecore::BossStatus>(boss)->hokoraSecondStage)), 0,
                decode(boss + offsetof(::gamecore::BossStatus, hokoraSecondStageBgm)), 0x2d, 0, 0);  // 4011ae18
        }
    }
    const std::int32_t nextFlag =
        static_cast<std::int32_t>(ps2ptr<::gamecore::BossStatus>(boss)->clearOnActivateFlag);  // 4011ae2c
    if (nextFlag != 0)
        gamecore::_gameFlagSet(nextFlag);  // 4011ae38

    ::gamecore::setDefaultFsEffect();  // 4011ae40
    end_stream_lws_movie_playing_game_camera(
        static_cast<char*>(get_game_camera(gamecore::get_main_cameraman())));  // 4011ae58

    if (*ps2ptr<std::int32_t>(jumphokoraFlag + 4u) != 0) {  // 4011ae68
        const uint64_t player = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 4011ae74
        const uint64_t horse = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // 4011ae80
        gamecore::gameflowSetPos(reinterpret_cast<void*>(static_cast<uintptr_t>(player)),
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraPlayerPoint[0],
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraPlayerPoint[1],
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraPlayerPoint[2], 0.0f,
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraPlayerPoint[3], 0.0f);  // 4011aea4
        gamecore::gameflowSetPos(reinterpret_cast<void*>(static_cast<uintptr_t>(horse)),
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraHorsePoint[0],
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraHorsePoint[1],
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraHorsePoint[2], 0.0f,
                                 ps2ptr<::gamecore::BossStatus>(boss)->hokoraHorsePoint[3], 0.0f);  // 4011aec4
        ::gamecore::scrRun();                                                                      // 4011aecc
        ::reset_game_camera(static_cast<char*>(get_game_camera(gamecore::get_main_cameraman())));  // 4011aee4
        ::gamecore::scrRun();                                                                      // 4011aeec
    }

    gamecore::PauseCamFinalizer(0);    // 4011aef4
    gamecore::setDemoBar(0.0f, 2.0f);  // 4011af08
    gamecore::gameModeCls(1);          // 4011af10
    ::initPauseMenuMap();              // 4011af38 (tail)
}
