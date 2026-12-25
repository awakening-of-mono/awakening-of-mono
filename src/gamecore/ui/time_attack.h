#pragma once

#include "time_attack_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../gamestat/game_flags.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::mallocAlign (coroutine work block)
#include <cstdint>
#include <cstring>
#include <cmath>
#include <array>
#include "../boss/boss_status_struct.h"
#include "../stage/seamless_stage_env_struct.h"

inline void gStatInit();

namespace gamecore {

// Exact port of PauseAI (PREVIEW GAMECORE 0x4010B748): sets the AI-pause flag at 0x4020930C to
// 1 and returns 1. The companion ReleaseAI (0x4010b758) clears the same word back to 0.
// UPGRADED: mods -- PauseAI is hookable
inline int PauseAI() {
    AOM_MOD_HOOK(PauseAI);
    gcGlobal()->pauseAI = 1;
    return 1;
}

// Exact port of ReleaseAI (PREVIEW GAMECORE 0x4010B758)
// `lui v0,0x4021 / jr ra / sw zero,-27892(v0)` clears gcGlobalVar+0x30C (0x4020930C), the same cell PauseAI sets. Void
// return: v0 holds only an address fragment at `jr ra`, not a value.
// UPGRADED: mods -- ReleaseAI is hookable
inline void ReleaseAI() {
    AOM_MOD_HOOK(ReleaseAI);
    gcGlobal()->pauseAI = 0;
}

// Exact port of SwitchPadAct (PREVIEW GAMECORE 0x4010B768)
// UPGRADED: mods -- SwitchPadAct is hookable
// The whole function is `jr ra` / `nop`: the pad-actuator switch is compiled out of preview.
inline void SwitchPadAct() {
    AOM_MOD_HOOK(SwitchPadAct);
}

// Exact port of bossDemoPlayerBreakDownAccept (PREVIEW GAMECORE 0x401883A0)
// writing cell 0x4020A358 = 1 (sect-5 base 0x40208DF0 + addend 0x1568).  Retail 0x40195858 is
// the same four instructions over 0x4022D95C.
// UPGRADED: mods -- bossDemoPlayerBreakDownAccept is hookable
// UNRECOVERABLE: whether the source returns a value.  v0 holds 1 at `jr ra`, but only because
// `addiu v0,zero,1` is the store's source operand -- a `void` function and an `int` function
// returning 1 compile to the identical four words.  CHOICE: `void`, tie-broken by the sibling
// bossDemoPlayerBreakDownEnd (0x401883B0, the same shape with 2) already being `inline void` in
// boss/boss_ai_script.h, and by there being 0 R_MIPS_26 call sites in
// GAMECORE to constrain it.
inline void bossDemoPlayerBreakDownAccept() {
    AOM_MOD_HOOK(bossDemoPlayerBreakDownAccept);
    // sect 5 base 0x40208DF0 + addend 0x1568.
    bossDemoPlayerBreakDownState() = 1;
}

// Exact port of timeAttackTimeScriptEnd (RETAIL GAMECORE 0x401C42C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AF518 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- timeAttackTimeScriptEnd is hookable
inline float timeAttackTimeScriptEnd() {
    AOM_MOD_HOOK(timeAttackTimeScriptEnd);
    g_TimeAttack()->closeFlags |= ::gamecore::kTaCloseTime;
    return g_TimeAttack()->timeAttackTimer;
}

// Exact port of GetTimeAttackTimer (PREVIEW GAMECORE 0x401B0B18)
// UPGRADED: mods -- GetTimeAttackTimer is hookable
inline float GetTimeAttackTimer() {
    AOM_MOD_HOOK(GetTimeAttackTimer);
    return g_TimeAttack()->timeAttackTimer;
}

// Exact port of GetTimeAttackTimeLimit (RETAIL GAMECORE 0x401C6E70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0B38 -- g_TimeAttack limit/elapsed at +0x14/+0x18 (preview +0x10/+0x14)
// UPGRADED: mods -- GetTimeAttackTimeLimit is hookable
inline float GetTimeAttackTimeLimit() {
    AOM_MOD_HOOK(GetTimeAttackTimeLimit);
    const float limit = g_TimeAttack()->timeLimit;
    const float elapsed = g_TimeAttack()->timeAttackTimer;
    return limit - elapsed;
}

// Exact port of GetTimeAttackNextPhase (PREVIEW GAMECORE 0x401B0AC8)
// UPGRADED: mods -- GetTimeAttackNextPhase is hookable
inline uint32_t GetTimeAttackNextPhase() {
    AOM_MOD_HOOK(GetTimeAttackNextPhase);
    int32_t phase = g_TimeAttack()->menuState;
    if (phase == 9)
        return 2;      // 401b0ad8 beq / 401b0ad4 v0=2
    if (phase < 10) {  // 401b0adc slti (signed)
        if (phase == 8)
            return 1;  // 401b0b08 bnel against v1=8 / 401b0af0 v0=1
        return 0;      // 401b0b0c daddu v0,zero,zero
    }
    if (phase == 11)
        return 3;  // 401b0af8 beq against v1=11 / 401b0afc v0=3
    if (phase == 13)
        return 4;  // 401b0b08 bnel against v1=13 / 401b0b04 v0=4
    return 0;
}

extern std::int32_t _gameWorkChk(int param);
extern void _gameFWorkSet(int32_t index, float value);  // 0x40112FF0 (index first — see
                                                        // gamestat/game_f_work.h)
extern void setPlayerMaxHp(float hp);
extern void setPlayerMaxGrip(float val);
extern std::int32_t _gameFlagChk(uint32_t flag);  // 0x40112F60
extern void gStatCheckPointSave();
extern void setSmallManagerSystemLock(uint32_t lockValue);
// Defined in boot/boss_stat_time_attack_jump_sekiban.h (PREVIEW GAMECORE 0x4010F8F8).
extern void bossStatTimeAttackJumpSekiban(uint32_t param);
extern float& timeAttackBestTime;

extern int32_t& gTimeAttackSekibanBossIdx;   // GAMECORE .bss+0x4C98
extern int32_t& timeAttackKaisouSelect;      // GAMECORE .bss+0x4C9C
extern int32_t& gTimeAttackBestTimeBossIdx;  // GAMECORE .bss+0x4CA0

// Exact port of getBossIndexTimeAttackBestTime (PREVIEW GAMECORE 0x40113178):
// UPGRADED: mods -- getBossIndexTimeAttackBestTime is hookable
inline float getBossIndexTimeAttackBestTime(int32_t bossIndex) {
    AOM_MOD_HOOK(getBossIndexTimeAttackBestTime, bossIndex);
    return timeAttackBestTimes()[bossIndex];
}

// Exact port of setBossIndexTimeAttackBestTime (PREVIEW GAMECORE 0x40113190):
// UPGRADED: mods -- setBossIndexTimeAttackBestTime is hookable
// UNRECOVERABLE: ARGUMENT ORDER.  PS2 EABI draws GPR (a0 = bossIndex) and FP (f12 = time)
// argument registers from INDEPENDENT pools, so a source `(int32_t, float)` and a source
// `(float, int32_t)` compile to byte-identical PS2 code -- the disassembly provably cannot
// decide which one was written.  The pools are NOT independent on the x64 host, so the order
// does change generated code and every call site must agree with it.  CHOICE (labelled as a
// choice, not a derived fact): (bossIndex, time).  Tie-breaker: it matches the getter's single
// (bossIndex) argument leading.
inline void setBossIndexTimeAttackBestTime(int32_t bossIndex, float time) {
    AOM_MOD_HOOK(setBossIndexTimeAttackBestTime, bossIndex, time);
    timeAttackBestTimes()[bossIndex] = time;
}

inline float getPlayerMaxHp();
inline float getPlayerMaxGrip();
inline void gStatInitNotOmakeInit();
inline void omakeGetAndSelectCls(int flag_index);
inline uint32_t gstatBootMcChkExistIcoData();
std::int32_t getGameHardMode();
inline void omakeStatInit(std::int32_t param1, const void* initData, std::uint32_t stateValue);

// Exact port of time_attack_retry (RETAIL GAMECORE 0x4012E4B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A5C0 -- gStatInitNotOmakeInit, clears omake item 16, and in kaisou mode keeps the player's max HP / grip
// UPGRADED: mods -- time_attack_retry is hookable
inline void time_attack_retry() {
    AOM_MOD_HOOK(time_attack_retry);
    const float maxHp = getPlayerMaxHp();      // 4012e4c0
    const float maxGrip = getPlayerMaxGrip();  // 4012e4c8
    gStatInitNotOmakeInit();                   // 4012e4d0
    omakeGetAndSelectCls(16);                  // 4012e4d8
    if (gstatKaisouMode() != 0) {              // gstatKaisouMode, 4012e4e4
        setPlayerMaxHp(maxHp);                 // 4012e4f0
        setPlayerMaxGrip(maxGrip);             // 4012e4f8
    }
    bossStatTimeAttackJumpSekiban(static_cast<uint32_t>(gTimeAttackSekibanBossIdx));  // 4012e514 (tail)
}

// Exact port of time_attack_get_clear_num (RETAIL GAMECORE 0x4012E520)
// UPGRADED: mods -- time_attack_get_clear_num is hookable
// Counts the SH_BossStatusDEFAULT records (0xec bytes) whose game flag at +0xcc is set.  The base
// is the address-taken import behind the DldSysUndefSymbol guard (4012e520..44); there is no null
// test, so an unresolved import reads count/rows through page 0.
inline int32_t time_attack_get_clear_num() {
    AOM_MOD_HOOK(time_attack_get_clear_num);
    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    extern int32_t DldSysUndefSymbol;
    const std::uint32_t importBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    const std::uint32_t base =
        (static_cast<std::uint32_t>(DldSysUndefSymbol) ^ importBase) != 0 ? importBase : 0u;  // movz

    const std::int32_t count =
        static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 4012e550
    std::uint32_t rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;          // 4012e558
    std::int32_t clearCount = 0;
    for (std::int32_t i = count; i > 0; --i, rec += sizeof(BossStatus)) {
        if (_gameFlagChk(::kernel::ps2mem::ps2ptr<BossStatus>(rec)->timeAttackClearFlag) != 0) {  // 4012e568
            ++clearCount;
        }
    }
    return clearCount;
}

extern "C" {
void gameFlagInit();  // retail 0x40115188 -- scheduled prologue, frame opens at +4
void bossStatInit();  // retail 0x40110128 -- addiu sp,sp,-48
}
void backStageInit();

inline int32_t& g_mcBootNicoDataStatus = *::kernel::ps2mem::ps2ptr<int32_t>(
    static_cast<std::uint32_t>(cell::gamecore::mcLastSaveOmakeStat));  // NICO.DAT save data status
inline int32_t& g_mcBootState =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::mcBootState));  // memory card state

// Exact port of gstatBootMcChkExistNicoData (PREVIEW GAMECORE 0x40117370)
// UPGRADED: mods -- gstatBootMcChkExistNicoData is hookable
inline int32_t gstatBootMcChkExistNicoData(int32_t* param) {
    AOM_MOD_HOOK(gstatBootMcChkExistNicoData, param);
    if (*param != 0) {
        *param = g_mcBootNicoDataStatus;
    }
    return g_mcBootState;
}

// Exact port of time_attack_set_best_time (PREVIEW GAMECORE 0x4012A538) -- EIGHT instructions, a tail-jump leaf:
// UPGRADED: mods -- time_attack_set_best_time is hookable
inline void time_attack_set_best_time(float time) {
    AOM_MOD_HOOK(time_attack_set_best_time, time);
    timeAttackBestTime = time;                                         // 4012a550
    setBossIndexTimeAttackBestTime(gTimeAttackBestTimeBossIdx, time);  // 4012a554 (tail)
}

// gstatTimeAttackMode -- PREVIEW 0x402096B8 (gcGlobalVar+0x6b8, XFF sect=5 sym_idx=2465, size 4);
static constexpr std::uintptr_t kGcGlobalVar_TA = cell::gamecore::gcGlobalVar;  // gcGlobalVar (XFF sect=5 +0x210)

// Exact port of time_attack_start (RETAIL GAMECORE 0x4012E3F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A580 -- sets gstatKaisouMode from the idol pick; gStatInitNotOmakeInit, then omakeStatInit (normal) or the kept max HP / grip (kaisou)
// UPGRADED: mods -- time_attack_start is hookable
inline void time_attack_start() {
    AOM_MOD_HOOK(time_attack_start);
    int32_t& kaisouMode = gstatKaisouMode();                    // gstatKaisouMode
    const float maxHp = getPlayerMaxHp();                       // 4012e410
    const float maxGrip = getPlayerMaxGrip();                   // 4012e418
    gStatCheckPointSave();                                      // 4012e420
    ::gstatTimeAttackMode() = 1;                                // gstatTimeAttackMode, 4012e438
    kaisouMode = timeAttackKaisouSelect;                        // 4012e440
    gStatInitNotOmakeInit();                                    // 4012e43c
    if (kaisouMode == 0) {                                      // 4012e448
        const uint32_t icoData = gstatBootMcChkExistIcoData();  // 4012e450
        omakeStatInit(static_cast<std::int32_t>(icoData), nullptr,
                      static_cast<std::uint32_t>(getGameHardMode()));  // 4012e468
    } else {
        setPlayerMaxHp(maxHp);      // 4012e478
        setPlayerMaxGrip(maxGrip);  // 4012e480
    }
    setSmallManagerSystemLock(1);                                                     // 4012e488
    bossStatTimeAttackJumpSekiban(static_cast<uint32_t>(gTimeAttackSekibanBossIdx));  // 4012e4a8 (tail)
}

// Exact port of PauseSeamlessStageManager (PREVIEW GAMECORE 0x401213E8)
// unconditionally stores `pause` to 0x402097EC, and when pause == 0 also sets the flag cell
// 0x402097D4.  Same 8 words in retail, over its own cells 0x4022CD2C / 0x4022CD14.
// UPGRADED: mods -- PauseSeamlessStageManager is hookable
inline void PauseSeamlessStageManager(int32_t pause) {
    AOM_MOD_HOOK(PauseSeamlessStageManager, pause);
    seamlessStageManagerPaused() = pause;  // 401213f0
    if (pause == 0) {                      // 401213ec
        seamlessReloadRequest() = 1;       // 401213fc
    }
}

// Exact port of UpdateSeamlessStageLoad (PREVIEW GAMECORE 0x401212B8)
// UPGRADED: mods -- UpdateSeamlessStageLoad is hookable
inline void UpdateSeamlessStageLoad() {
    AOM_MOD_HOOK(UpdateSeamlessStageLoad);
    extern std::int32_t& stageChipTable;
    if (stageChipTable != 0) {                  // 401212c0/c4
        seamlessStageEnv()->isSeamlessStage = 1;  // 401212c8/cc
    }
}

// The map-log display-mode cell, the sole storage SetMapLogDispMode writes.
// PREVIEW 0x4020A2DC; retail's own cell is 0x40230000 - 0x1FE4 = 0x4022E01C.  Both read 0 in
// their images, as a boot-cleared display flag should.
inline int32_t& g_mapLogDispMode =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::mapLogDispMode));

// Exact port of SetMapLogDispMode (PREVIEW GAMECORE 0x4016BF28)
// UPGRADED: mods -- SetMapLogDispMode is hookable
inline void SetMapLogDispMode(int mode) {
    AOM_MOD_HOOK(SetMapLogDispMode, mode);
    g_mapLogDispMode = mode;
}

// Exact port of time_attack_get_best_time (PREVIEW GAMECORE 0x4012A528):
// UPGRADED: mods -- time_attack_get_best_time is hookable
inline float time_attack_get_best_time() {
    AOM_MOD_HOOK(time_attack_get_best_time);
    return timeAttackBestTime;
}

// Exact port of GetGameTimeScaleRatio (PREVIEW GAMECORE 0x4010B738)
// UPGRADED: mods -- GetGameTimeScaleRatio is hookable
inline float GetGameTimeScaleRatio() {
    AOM_MOD_HOOK(GetGameTimeScaleRatio);
    // gcGlobalVar (0x40209000) + 0x19C.
    return gcGlobal()->gameTimeScaleRatio;
}

// Exact port of GetCurrentGameAnimeTimeScaleRatio (PREVIEW GAMECORE 0x4010B7F8)
// UPGRADED: mods -- GetCurrentGameAnimeTimeScaleRatio is hookable
inline float GetCurrentGameAnimeTimeScaleRatio() {
    AOM_MOD_HOOK(GetCurrentGameAnimeTimeScaleRatio);
    // gcGlobalVar (0x40209000) + 0x1A0.
    return gcGlobal()->currentGameAnimeTimeScaleRatio;
}

// Exact port of gameflowSetPauseEnable (PREVIEW GAMECORE 0x40115B18).
// UPGRADED: mods -- gameflowSetPauseEnable is hookable
inline void gameflowSetPauseEnable(int enable) {
    AOM_MOD_HOOK(gameflowSetPauseEnable, enable);
    // sect 5 base 0x40208DF0 + addend 0x740.
    int32_t* const counter = &pauseDisableCount();
    *counter = (enable == 0) ? (*counter + 1) : (*counter - 1);
}

// Exact port of SCRFuncClsGameFlag (PREVIEW GAMECORE 0x401F6BC8).
inline void SCRFuncClsGameFlag([[maybe_unused]] uint32_t scriptObj, uint32_t flagId) {
    _gameFlagCls(flagId);  // 401f6bd8, argument from 401f6bcc
}

// Exact port of SetTimeAttackTimeFlag (PREVIEW GAMECORE 0x401B0B28).
// UPGRADED: mods -- SetTimeAttackTimeFlag is hookable
inline void SetTimeAttackTimeFlag(int32_t value) {
    AOM_MOD_HOOK(SetTimeAttackTimeFlag, value);
    // sect 5 base 0x40208DF0 + addend 0x17FC.
    g_TimeAttack()->timeAttackTimeFlag = value;
}

// Exact port of gStatStartTimeAttack (PREVIEW GAMECORE 0x40116D28).
// UPGRADED: mods -- gStatStartTimeAttack is hookable
inline void gStatStartTimeAttack() {
    AOM_MOD_HOOK(gStatStartTimeAttack);
    // sect 5 base 0x40208DF0 + addend 0x8C8.
    ::gstatTimeAttackMode() = 2;
    SetTimeAttackTimeFlag(1);
}

// Exact port of gStatStopTimeAttack (PREVIEW GAMECORE 0x40116D50)
// UPGRADED: mods -- gStatStopTimeAttack is hookable
// The same cell as gStatStartTimeAttack (sect-5 +0x8C8 at 0x40116D64), then a tail `j` to
// SetTimeAttackTimeFlag (named R_MIPS_26 at 0x40116D6C) with a0 = 0.
inline void gStatStopTimeAttack() {
    AOM_MOD_HOOK(gStatStopTimeAttack);
    ::gstatTimeAttackMode() = 3;
    SetTimeAttackTimeFlag(0);
}

}  // namespace gamecore
#include "../boot/initgc.h"
#include "../nico/nico_common.h"
#include "../script/scr_condition.h"
#include "../stage/stage_chip_and_area_group.h"

#include "../boss/boss_common.h"
#include "../omake/omake_menu.h"
#include "../stage/seamless_stage.h"
// === end transitional wrapper ===

extern "C" inline void gameFlagInit();

extern "C" void gStatCheckPointSaveCore(void* context, int32_t param2);  // gamestat/gstat_checkpoint_save_core.h

// Exact port of gStatInit (RETAIL GAMECORE 0x4011A2B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40116850 -- adds time_attack_init_gstat_adrs; the checkpoint save is the shared core
// UPGRADED: mods -- gStatInit is hookable
inline void gStatInit() {
    AOM_MOD_HOOK(gStatInit);
    const std::int32_t omakeInitFlag = mcBootState();                                      // sect5 +0x9F0
    const std::int32_t context = reinterpret_cast<const std::int32_t&>(mcExistIcoData());  // sect5 +0x9F8

    const void* initData = nullptr;
    if (omakeInitFlag != 0) {
        initData = reinterpret_cast<const void*>(&gStatInitData());  // .bss + 0x4A30
    }

    ::gamecore::omakeStatInit(context, initData, 0u);
    gameFlagInit();
    ::gamecore::bossStatInit();
    ::gamecore::backStageInit();
    ::gamecore::time_attack_init_gstat_adrs();

    ::gStatCheckPointSaveCore(nullptr, 1);
}
