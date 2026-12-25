#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {
extern int DldSysUndefSymbol;
}
namespace gamecore {}

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);
namespace gamecore {
void _SCRStartSpriteMenuAnim(std::uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
}
namespace gamecore {
void dischargeTerm(std::uint8_t* discharge_obj);
}
extern void fadeOut(float duration, int mode, int flag);
namespace gamecore {
int32_t begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager(float yawIn, float pitchIn, float* yawOut,
                                                                           float* pitchOut, uint8_t* visAngleMgr,
                                                                           uint8_t* gameCam);
}  // namespace gamecore
extern float CAM_get_interp_slope_pitch_ofst(const char* slopeCntrl);
namespace gamecore {
std::int32_t CAM_is_need_obstacle_avoid_ofst(void* cameraObj);
}
namespace gamecore {
void end_get_yaw_pitch_camera_target_visible_angle_manager(char* mgr);
}
namespace gamecore {}
namespace manager {
int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                               const float* posParam);
}
namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}
//       a0=int* outChanged.  manager/game_util/pitch.h:354 (its UNRECOVERABLE: block records
//       the pointer-LAST parameter order as a CHOICE; kept, as every call site uses it).
//   GAMEUTIL_increase_pitch_limit_clip  MANAGER 0x40205480 -- f12=pitch, f13=delta,
//       f14=maxUp, f15=maxDown, a0=outChanged, a1=clampFlag.
//       gamecore/player/player_sight_on_getters.h:392 (the only body under the PS2 name;
//       it forwards to manager::GAMEUTIL_increase_pitch_limit_clip, game_util/interp.h:14).
namespace manager {
float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);
}
namespace gamecore {}  // namespace gamecore
// GAMEUTIL_get_yaw_pitch_by_direction: bound to manager::(float*, float*, const float*) at game_util/pitch.h:1444.
namespace manager {
extern "C" void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);  // sprite_menu.h, extern "C"
void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);
extern "C" uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash);  // sprite_menu.h, extern "C"
uint32_t SpriteMenuGetMenuIdByHash(uint8_t* obj, int layerHash, int partsHash);
}
namespace gamecore {
struct StatusManager;
void GAMEUTIL_doit_status_manager(float dt, StatusManager& sm, std::int32_t newStatus, int forceReset);
}
namespace gamecore {
float get_upper_limit_clip_default_pitch_camera_target_approach(float pitch, void* statusMgr);
}  // namespace gamecore

namespace gamecore {
struct CameraTargetLostAngle;
struct CameraControlBlock;
int32_t get_yaw_pitch_camera_target_lost_angle(float* yawOut, float* pitchOut,
                                               ::gamecore::CameraTargetLostAngle* lostAngleStruct,
                                               ::gamecore::CameraControlBlock* cameraWork, float defaultYaw,
                                               float defaultPitch);
}
inline void GetVolumeClippedTargetPos(float* outPos, int32_t character, uint32_t volumeParam, const float* fallbackPos);

inline void setMenuStateThreeAndRestart();    // defined below (0x401b0b50)
inline void setMenuStateFourAndRestart();     // defined below (0x401b0bc8)
inline void clearMenuFlagAndRestartSprite();  // defined below (0x401b0c40)
inline void updateCameraLostStatus(float* outYawOfs, float* outPitchOfs, uintptr_t defaultAngleAddr,
                                   uintptr_t controlBlock,
                                   uintptr_t gameCamAddr);  // defined below (0x401b9c70)
namespace gamecore {
inline void timeAttackPauseScriptBegin();
}
inline void computeAimDirectionAndFireMissile(uint64_t charaObj, uint8_t* aimDir, uint64_t nodeRef);
namespace gamecore {
inline void cameraDirectionBlend(uint8_t* out_dir, uint8_t* camera_work, uint8_t* collision_state);
}  // namespace gamecore
inline void updateCameraTargetVisibleAngle(char* camWork, char* target1, char* target2, char* target3, float yaw,
                                           float pitch, float deltaTime, int32_t mode);
inline int32_t is_must_reach_normal_default_angle(::gamecore::CameraControlBlock* camWork);

// Exact port of getSwordLlineChangeThreshold (PREVIEW GAMECORE 0x401AF2B0).
// UPGRADED: mods -- getSwordLlineChangeThreshold is hookable
inline uintptr_t getSwordLlineChangeThreshold() {
    AOM_MOD_HOOK(getSwordLlineChangeThreshold);
    return static_cast<uintptr_t>(cell::gamecore::swordLineChangeThreshold);
}

#include "../audio/release_shared_se_resources.h"
#include "../effects/clear_boss_search_collision_effect_work.h"
#include "../collision/collision_object_judge_except_one_obj.h"
#include "../collision/collision_attribute_checks.h"
#include "../ui/time_attack_menu_state.h"
#include "../save/title_load_status_callback.h"
#include "../boss/setup_lws_target_parent.h"
#include "../effects/eel_weak_point_tex_end.h"
#include "../ai/choose_target_position.h"
#include "../camera/camera_target_angles.h"
#include "../boss/boss_common.h"
#include "../demo/demo_common.h"
#include "../horse/horse_common.h"
#include "player_common.h"
#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
