#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../name_registry_backend.h"              // functionOf / missingFunction
#include <cstdint>
// sheetFsLanguageCode (RETAIL MANAGER sect6 0x40323138, reloc-NAMED): ONE storage,
// defined in link_globals.cpp with the .data seed 1.
extern "C" int32_t sheetFsLanguageCode;
// link_bridges.h -- link-phase resolution of unresolved function symbols. Included LAST from main.cpp,
// by exactly one TU, so its non-inline forwarding definitions are ODR-safe. Use ::kernel:: / ::manager::
// (global-rooted) to bypass the manager::kernel / gamecore::kernel namespace shadow.

#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>  // std::fprintf (AOM_SCRIPT_VM AI-entry enumeration)
#include <vector>
#include <utility>
#include <unordered_map>                             // [menu-part-tex] per-object one-shot diag map
#include "../../kernel/platform/platform_backend.h"  // kernel::platform::getKernelPlatform().threading
#include "../../kernel/kernel.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/isys/isys_backend.h"
#include "../../manager/animation/get_turn_limit_interp.h"  // manager::getRatioFromInterp
#include "../../manager/geometry/geometry_pointer.h"        // manager::GetGeometryPointerObject
#include "../../manager/geometry/layout_user_clip_func.h"   // manager::GetLayoutClass
#include "../../manager/game_util.h"                        // manager::checkMenuRegionHit
#include "../../manager/effects/wind_includes.h"            // manager::DeleteTwoWayLink
#include "../../manager/lighting/global_light_man.h"        // manager::AddGlLightMan, ForceGlobalLightFlagEnvelope
#include "../../manager/lighting/match_light.h"             // manager::matchLight (managerToKernelBridge)
#include "../../kernel/math/vu0_intrinsics.h"               // vu0::vec4f, VU0 ops
#include "../../manager/geometry/layout_obj_model_draw.h"  // layoutObjModelDrawType36/402712f0 draw leaves (inline, dormant)
#include "../../manager/debug/loaded_models.h"             // manager::loadedModels() — ImGui inspector registry
#include "../../gamecore/stage/resolve_packed_object_reference.h"  // resolvePackedObjectReference (0x40118a08, faithful)
#include "../../gamecore/ai/ai_pickup_collision_check.h"           // checkAIPickupCollision (0x401B2ED8)
#include "../../kernel/math/ios_math_constants.h"                  // IdentityQuaternion / ZeroPoint {0,0,0,1} consts
#include "../../manager/geometry/layout_obj_parent_link.h"         // manager::ParentLayoutObj (0x4026F5F0)
#include "../../manager/character/character_class.h"               // CharacterClassMalloc (force-emit)
#include "../../manager/character/chara_ctrl_messages.h"  // InitScriptControlButtonCallBack, CharaCtrlResetCtrlStatus
#include "../../manager/motion/motion_includes.h"         // InitMotionBoolInfo, OptimizeMotionOrient
#include "../../manager/root_dynamics/root_fitting_ik_switch_accessors.h"
#include "../../manager/root_dynamics/root_dynamics_mode_handlers.h"
#include "../../manager/root_dynamics/reset_expression_local_height_diff.h"  // resetExpressionLocalHeightDiff
#include "../../manager/nico/exec_script.h"                                  // GetScriptObjWorkSize (force-emit)
#include "../../manager/collision/collision_db.h"       // InitCollisionFinder (force-emit) — clean, no raycast.h
#include "../../manager/collision/judge_volume_info.h"  // CheckPositionInsideOfJudgeVolumeInfo
#include "../../manager/render/render_state.h"          // damageLetterRegionBCtor (0x402DF8E0)
#include "../../gamecore/player/player_start.h"
#include "../../gamecore/player/player_collision_update.h"
#include "../../gamecore/player/player_input.h"
#include "../../gamecore/player/sight_on_doit.h"
#include "../../gamecore/player/torch_extinguished.h"
#include "../../gamecore/player/player_loop.h"
#include "../../gamecore/player/sight_on_state.h"
#include "../../gamecore/player/attack_power.h"
#include "../../gamecore/player/player_sight_on_direction.h"
#include "../../gamecore/player/player_sight_on_yaw_pitch.h"
#include "../../gamecore/player/player_hp_grip_power.h"
#include "../../gamecore/collision/col_cont_ops.h"
#include "../../gamecore/camera/game_camera_look_at.h"
#include "../../gamecore/player/double_spring_interp.h"
#include "../../gamecore/nico/yaw_pitch_cntrl_update.h"
#include "../../gamecore/player/weapon/weapon_sprite_status.h"
#include "../../gamecore/player/player_sight_on_getters.h"
#include "../../gamecore/player/camera_target_look_at_position.h"
#include "../../gamecore/player/player_swim_state.h"
#include "../../gamecore/player/sight_on_angle_vel_ratio.h"
#include "../../gamecore/player/camera_space_axis.h"
#include "../../manager/math/vu0_using_decls.h"
#include "../../gamecore/player/player_camspace_offset_decls.h"
#include "../../gamecore/gamestat/gstat_gobj_adrs.h"
#include "../../gamecore/player/search_nearest_obj_by_group.h"
#include "../../manager/character/set_character_obj_parent_point_xz_fit_gp_change_judge_func.h"
#include "../../gamecore/nico/yaw_pitch_cntrl_merge_yaw.h"
#include <cstdint>
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/kernel.h"
#include "../../gamecore/demo/st_activedemo.h"
#include "../../gamecore/demo/camera_orient_task.h"
#include "../../manager/sprite/sprite_texture_backend.h"  // spritePartTexHash (HUD part tex)
#include "../../kernel/kernel.h"  // create_letter_post/CheckLetter now in kernel/ui/ios_letter.h (via aggregator)
#include "../../gamecore/gamestat/game_flags.h"
#include "../../gamecore/save/save_data.h"
