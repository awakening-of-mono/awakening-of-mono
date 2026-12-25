#pragma once

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "../../kernel/kernel.h"
#include "../ios/isys_accessors.h"
#include "../../link/canonical_decls.h"
#include "demo_stationed_data_struct.h"
#include "active_demo_info_struct.h"

// MANAGER imports used by the demo death-effect wrappers below.  Declared at GLOBAL scope --
// inside `namespace gamecore` they would become gamecore::manager::*, which nothing defines.
namespace manager {
void setBossDeathEffect(int param1, int param2, float param3);  // 0x4020BE50 (retail) / 0x4020B918 (preview)
void endBossDeathEffect();                                      // 0x4020BF10 (retail) / 0x4020B9D0 (preview)
inline int32_t CreateLwsDemoOrientManagerObj(int32_t partition, int32_t extra,
                                             int32_t params);  // geometry/create_layout_obj_variants.h
}

void opflowOp2End(uint32_t param);
void opflowOp2Start();  // same file, :84

void* get_game_camera(void* cameraman);                                 // 0x401C5388
inline void begin_stream_lws_movie_playing_game_camera(char* gameCam);  // 0x401CDEF0
inline void end_stream_lws_movie_playing_game_camera(char* gameCam);    // 0x401CDF00

inline uint32_t CAM_get_target_obj(const void* obj);  // 0x401C26A0

namespace gamecore {

// Bring in kernel symbols needed by demo functions (avoids ambiguity with duplicate extern decls).
using kernel::iosMallocAlign;

// FadeParam and related functions (from fade/fade.h)
struct FadeParam;
bool checkFadeParam(const FadeParam& fp);
void setFadeParam(FadeParam& fp, float target, float duration, int32_t layer);

#ifndef GAMECORE_ACTIVEDEMOINFO_DEFINED
#define GAMECORE_ACTIVEDEMOINFO_DEFINED
inline uint32_t& g_activeDemoFlags =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->flags;
inline uint32_t& g_activeDemoId =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline uint32_t& g_activeDemoStage =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline int32_t& g_activeDemoHandle =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->handle;
#endif  // GAMECORE_ACTIVEDEMOINFO_DEFINED
extern float g_timeScale;
extern int32_t g_nullSentinel;

// === Jump hokora demo globals ===

extern std::int64_t createScriptObj(uint32_t base, uint32_t p1, uint32_t type, uint32_t flags, int priority, int p5,
                                    std::uint64_t parent, int p7);
extern int StartLwsDemoManager(uint32_t orientTable, uint32_t posAddr, uint32_t ctxObj);

// === PS2 memory-mapped globals ===

extern uint32_t g_demoStarterOp2;     // = *(&GameObject_DEMO_OP2_STARTER)
extern uint32_t& g_demoStarterOp1;    // = *(&GameObject_DEMO_OP1_STARTER)
extern uint32_t& g_demoStarterTitle;  // = *(&GameObject_DEMO_TITLE_STARTER)

extern uint32_t GameObject_GIRL;
extern uint32_t GameObject_SMOKE_MAN;
extern uint32_t GameObject_SMOKE_MAN_B;
extern uint32_t GameObject_SMOKE_MAN_C;
extern uint32_t GameObject_SMOKE_MAN_D;
extern uint32_t GameObject_SMOKE_MAN_E;

extern uint32_t GameObject_BIRD_B_DEMO;

extern uint32_t GameObject_GIRL_B;
extern uint32_t GameObject_GIRL_CLOTH;
extern uint32_t GameObject_OP1_LEAF;
extern uint32_t StageLayout_HOME_STOP_LWS;
extern uint32_t StageLayout_HOME_EFF_LWS;

// === OP2 demo SDemoStationedMotOriData motion data imports (definitions link_globals.cpp).
// Each holds the WORD AT its GAMECORE sect=0 import cell. Consumed by demo_op2 (0x40166010),
// which does the SECOND `+ 4` load itself (passing motionData+4 to SetCharacterObjDemoMotionMode). ===
extern uint32_t SDemoStationedMotOriData_OPDEMO2_CAMERA;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_PLAYER;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_HORSE;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_LWS;

extern uint32_t SDemoStationedMotOriData_OPDEMO1_CAMERA;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_PLAYER;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_HORSE;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_BIRD_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_GIRL_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_LEAF;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_LWS;

extern uint32_t SDemoStationedMotOriData_TITLEDEMO_CAMERA;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_PLAYER;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_HORSE;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_LWS;

extern int32_t& gDemoOp2Skipped;  // bound to 0x40216BE0 (kGcBss+0x71E0), NOT a fresh object

// The resolved &SH_StageDataDEFAULT descriptor (defined link_globals.cpp; canonical decl
// stage_manager.h gcGetStageData).  demo_battle reads *(&SH_StageDataDEFAULT + 0x10) as
// g_stageDataBase[4] -- the same spelling gcGetStageData uses for that cell.
extern uint32_t* g_stageDataBase;
extern uint32_t gcPauseFlags;

// === Audio globals ===
extern int bgm_script_slots[3][14];

extern void RestoreDefaultGameAnimeTimeScaleRatio();
extern void SetDefaultGameAnimeTimeScaleRatio(float);
extern float GetGameAnimeTimeScaleRatio();
extern void ChangeGameAnimeTimeScaleRatio(float, float);

extern "C" void DebugSetObjectGeometry(uint64_t obj, void* matrix, float* position);

// === Script / layout engine ===
// [op1-lws-parent] slice-1 host-equiv module-load passes (body link_bridges.h; extern "C"
// so the cross-TU bind is name-stable regardless of include order).
extern "C" void aom_op1BindLwsPlayerParent(int32_t playerObj);
extern void SetScriptLayoutObjLetterProcMode(uint64_t, int);
extern void* _SCRMallocAlign(void*, int, int);
extern void isysAddGroupWithLinkParam(uint64_t, uint32_t, int, int);

// === Demo camera / orient ===
extern void* get_main_cameraman();

extern void updateHintWork(uint64_t);
extern void setAttackHeadDataFormNowMode(uint64_t);

// === Character / motion ===
extern void SetCharacterObjDemoMotionMode(uint32_t, uint64_t, uint32_t, uint32_t);
extern void ResetCharacterClassMotionShiftInfo(uint32_t, uint8_t*, uint32_t);
extern void ForceAcceptMotionControlChange(uint8_t*, uint32_t);

// === Demo management (inline defs below, but called before defined) ===
extern void demoManBootRequest(int);
extern int demoManBootChk(int);
extern void demoManStart(uint64_t, uint32_t);
extern void demoManEnd(uint32_t);
extern uint32_t demoManChkLoadFinish(uint64_t);  // 0x401B7680; a0 read by GetScriptLayoutClass
extern bool demoManChkStart(uint64_t);           // 0x401B75B8; a0 read by GetScriptLayoutClass (nop
                                                 // delay slot at 0x401b75c4 -> a0 forwarded)

// === Game flow ===
extern void fadeOut(float, int, int);
extern void PauseGame(int);
extern void ReleaseGame(int);
extern void opflowOp1End();
extern int opflowChkTitleDemoStart();
extern int opflowChkAbort();
extern int opflowChkLoadStart();
extern void opflowTitleDmoeEnd();
extern void setNowLoadingMessageDisplayFlag(int flag);
inline void endingflowEndAdpcmSeq(uint32_t mode);
inline void endingflowStartAdpcmSeq(uint32_t seqTable);  // audio/ending_adpcm.h
inline void endingflowTickAdpcmSeq(uint32_t tickParam);  // audio/ending_adpcm.h
inline void fadeWhiteOut(float duration, int wait, int releaseGame);
inline void demoManSkip(void* starterObj, void* demoTask);

// === Asset loading ===
extern void sheetMgrLoadSegmentIndex(int, int, int*);
extern void sheetMgrUnloadSegmentIndex(int, int, int*);

extern int _SCRStartLwsDemoOrient(uint32_t, uint32_t, uint32_t, uint32_t);
extern void _SCRStartSpriteMenuAnim(uint32_t, int, void*, void*, void*, void*);

// === UI / sprite ===
extern void SCRSetDispFlag(int32_t, int32_t);

// === Camera target helpers ===
extern void nico_playerSetAttentionHeadActFlag(void*, uint32_t);
extern void gameModeSet(int32_t);
extern void gameModeCls(int32_t);

// === NICO condition / flag ===
extern std::int32_t _gameFlagChk(uint32_t);
extern std::int32_t execCondition(uint64_t, uint64_t);
extern void _gameFlagSet(int bit_index);
extern uint32_t getNowExecEventScriptObj();

// === Script chara ===
extern int _gcCreateChildScriptObj(uint32_t, void*, uint32_t, uint32_t, int, int, uint32_t, void*);

extern void initLayoutCharObj(int*, std::int32_t);

// === Demo manager creation ===
extern void createScrEventDemoManager(int, int, int, int, int, int, int64_t, int, int, int, int);

}  // namespace gamecore
