#pragma once
#include "gamecore_boot_decls.h"
#include <cstdint>

namespace manager {
inline void doit_wind_manager(float deltaTime);
inline int GetScriptPriorityGroup(int index);
inline void doit_particle_manager(int32_t p1, int32_t p2, int32_t playerObj, int32_t waterProbeMode, float dt,
                                  float dt2);
inline void disp_particle_manager();
inline void ptclmanFrameInit();
inline void InitFogColMan();
inline void CreateFogColMan(int64_t partition);
inline void ExecFogColMan(int64_t cameraPtr);
inline int32_t get_clip_screen(uint8_t* base);
inline void set_scissor_screen_size(int base, int index, int width, int height);
inline void update_clip_screen(void* clipObj);
}  // namespace manager

inline uint32_t get_camera_obj(void* obj);

namespace gamecore {

// ===================================================================
// Forward declarations (functions defined in TU-split files or unresolved externs)
// ===================================================================
extern void initgcchartest();

// gcGetStageData's runtime-linked stage-data base operand (defined in link_globals.cpp).
// Loaded from the faithfully-ported SH_StageDataDEFAULT export at gamecore startup.
extern uint32_t* g_stageDataBase;

// PHASE D: per-frame position-driven terrain LOD visibility cull (link_bridges.h). Shows/hides
// each placed terrain object by chip-distance to the focus (Wander's area). No-op until placed.
extern void updateTerrainLodByPos();

inline void* resolveHostThreadEntry(void* entry);  // canonical: initgcchartest.h:566

extern void CreateStageBoundaryManager(int32_t param);
// initCameraSystemAndManager is defined inline in camera/cameraman_manager.h (included above).
extern int32_t CreateBgmThread(int32_t partition);
extern void scrDemoInit();
extern void setBossPathColiGroup(uint32_t addr);
extern void setHorsePathColiGroup(uint32_t addr);
extern void InitLightColMan();
extern void TaskExecLightColMan();
extern void updatePathInfo();
extern void updateSpecialEffectManager();
// FLOAT dt — the binary loads f12 from the float cell 0x40209180 (gameLoopSimpleUpdate
extern void* get_main_cameraman();  // 0x401C5898 (the loop calls it, then get_camera_obj)
extern void doit_cameraman_manager(float deltaTime);
extern float getFadeValue();
extern int32_t GAMEUTIL_get_player_obj();
extern void graphFrameInit(float frameDelta);
extern void windowDraw();
extern void graphFrameFinish();
extern int32_t CreateStageManager(int32_t param);
extern void isysInitGroup(int32_t param);
extern void _gameFlagCls(uint32_t val);
extern void _gameFlagSet(int bit_index);
extern std::int32_t _gameFlagChk(uint32_t val);
extern void initWeapon();
extern void init_player_expression(uint32_t ctx);
extern void DirectTurn_Reset(char* ptr);
extern void ColCont_Reset(char* ptr);
extern void ColCont2_Init(ColCont2* ptr);
extern void constructor_nico_sight_on(::gamecore::SightOnWork* ptr);
extern void initPowerWork();
extern "C" uint32_t SH_WeaponListDEFAULT[8];
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
extern void torchObjRelease(void* p);
extern int bossStatGetFromIconGObj(uint32_t icon, int32_t* outIdx, int32_t* outAreaMatch);
extern void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration);
extern int SCRGetGetGeometryPointerLegalParentObj(::manager::GeometryPointer* geometry);

extern void scrRun();
extern void scrInit(void* self);

// Global RAM variables used outside of function-scope externs
extern uint32_t gcGameTimePrev;
extern uint32_t gcAnimeTimePrev;
extern float gcAnimeInvDelta;
extern float gcRealInvDelta;
extern float gcGameTimeScaleRatio;
extern float gcAnimeTimeScaleRatio;
extern float gcAnimeTimeScaleRate;
extern float gcAnimeTimeScaleTarget;
extern uint32_t gcTimeScaleShift;
extern float& gcUsedPacketBufferSize;
extern std::uint32_t& gcParticleCount;
extern std::int32_t& stageChipCountX;
extern std::int32_t& stageChipCountZ;
extern std::int32_t& stageChipTable;

// Additional global RAM variables used in inline function bodies
extern uint32_t gcGameDelta;  // game-loop delta-time / graphFrameInit param
extern int32_t DldSysUndefSymbol;
}  // namespace gamecore
