#pragma once
#include "geometry/layout_class_struct.h"
#include "camera/camera_obj_struct.h"
#include "../kernel/math/vu0_intrinsics.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>  // std::abort() -- the two MIPS `break` traps in
                    // GAMEUTIL_is_inside_of_region_ratio (game_util/local.h)
#include "../kernel/math/ios_matrix.h"
#include "../kernel/math/quat.h"  // math::Quat — needed by GAMEUTIL_add_local_offset_root_position
#include "../kernel/kernel.h"
#include "../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} / ::ZeroVector {0,0,0,0} — the KERNEL
                                                // rodata quads GAMEUTIL_reset_collision_info stores (game_util/local.h)
#include "debug/debug_draw_backend.h"
#include "debug/debug_line_object.h"
#include "../debug/debug_hooks_backend.h"
#include "debug/edit_work_pool.h"
#include "../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../kernel/isys/xff_import_backend.h"  // setDefaultMenuControlButton's data import
#include "game_util/double_spring_interp_cntrl_struct.h"
#include "game_util/aim_angle_interp_cntrl_struct.h"
#include "game_util/interp_ratio_cntrl_struct.h"
#include "motion/anim_obj_def_struct.h"
#include "render/vram_node_struct.h"
#include "collision/judge_volume_info_struct.h"
#include "camera/clip_screen_struct.h"
#include "../gamecore/game_util/look_at_vs_offset_struct.h"  // game_util/position.h, included in namespace manager
#include "../gamecore/camera/camera_slope_cntrl_struct.h"    // game_util/position.h, included in namespace manager
#include "../gamecore/stage/stage_layout_struct.h"           // game_util/position.h, included in namespace manager
#include "window/window_class_struct.h"                      // game_util/region.h, included in namespace manager
#include "game_util/partition_conf_struct.h"
#include "game_util/game_util_collision_info_struct.h"     // game_util/local.h, included in namespace manager
#include "../gamecore/game_util/position_filter_struct.h"  // game_util/local.h, included in namespace manager
#include "input/menu_control_button_context_struct.h"  // sprite/sprite_menu_obj_pad_change_horse.h, included in namespace manager
#include "lighting/world_layout_struct.h"

namespace manager {

// ---- Forward declarations (resolve forward-reference C3861 errors) ----
// normalizeAngle is defined later in this file; forward-declare for
// callers above the definition (e.g. GAMEUTIL_is_between_yaw_and_yaw_extend_rel).
inline float normalizeAngle(float angle);

// GAMEUTIL_increase_yaw_limit_extend is defined later, in game_util/extend.h.
inline float GAMEUTIL_increase_yaw_limit_extend(float currentYaw, float increment, float boundA, float boundB,
                                                uint32_t* outMoved, int32_t clipToA, int32_t clipToB,
                                                int32_t allowCross);

extern void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int32_t obj, int32_t nodeId,
                                                int32_t flags);

// ---- Forward declarations for functions defined later (in included TU-split files) ----
// These are inline functions defined in geometry_pointer.h / motion headers included at EOF.
// Forward-declared here because they are called by inline functions above those includes.

inline void GetOffsetPositionAxis(float* out, const float* pos, const float* offset, const float* axisX,
                                  const float* axisY, const float* axisZ);

inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

inline float GetPointDistanceFromPlane(const float* plane, const float* point);

inline void CompletePlaneD(float* plane, const float* point);

inline void GetPlaneFittingDiffVector(float* output, const float* a, const float* b);

inline int32_t getAverageNormal(float* outNormal, uint8_t* outAvgQuads, uint8_t* srcQuat, float radiusX, float radiusY,
                                float radiusZ, uint8_t* centerPos, uint8_t* collisionDB, uint8_t* dirParams,
                                uint8_t* plane);

inline int32_t CalcCharacterClassBaseGeo(uint8_t* cc);

// 0x4026F968: int32_t layoutClass, const float* quat
extern void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

inline int32_t GAMEUTIL_get_node_quaternion_posi_by_id_extend(float* outQuat, float* outPos, int32_t obj,
                                                              int64_t nodeId, int64_t toolCoord, int64_t param6);

::manager::LayoutClass*
get_camera_obj_layout_class(::manager::CameraObj* cameraObj);  // body: camera/camera_context.h:178

// GAMEUTIL_get_difference_value (0x40204EC0) — defined in game_util/interp_cntrl.h, included at EOF.
inline float GAMEUTIL_get_difference_value(float a, float b, int mode);
inline float GAMEUTIL_get_increase_value(float value, float increment, int mode);

// GAMEUTIL_get_offset_position_by_option_space (0x40204080) — defined later at line ~3222
inline int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                            int32_t space, const float* axisX, const float* axisY,
                                                            const float* axisZ);

// PS2 float precision constants (from decompilation)
constexpr float GAMEUTIL_PI = 3.1415925f;
constexpr float GAMEUTIL_TWO_PI = 6.283185f;
constexpr float GAMEUTIL_EPSILON = 0.0001f;
constexpr float GAMEUTIL_VEL_EPSILON = 0.01f;
constexpr float GAMEUTIL_MAX_INPUT_SQ = 0.98999995f;

// --- Comparison functions ---

// TU restructure: bodies split into 9 files (included in original order).
#include "game_util/pitch.h"
#include "game_util/interp.h"
#include "game_util/interp_cntrl.h"
#include "game_util/near_to_aim_pitch.h"
#include "input/get_pad_control_flag.h"
#include "sprite/sprite_menu_obj_pad_change_horse.h"
#include "nico/create_script_lws_orient_def_obj.h"
#include "video/movie_skip_check_offset.h"
#include "debug/collision_debug_offsets.h"
#include "collision/damage_table_type_cell.h"
#include "collision/check_cylinder_volume_with_inverse_matrix.h"
#include "game_util/get_yaw_matrix.h"
#include "debug/debug_disp_collision_info.h"
#include "particle/cleanup_particle_segment_decl.h"
#include "util/malloc_from_root_partition.h"
#include "asset/alloc_and_read_sheet_file.h"
#include "debug/debug_dump_motion.h"
#include "lighting/get_fog_params.h"
#include "game_util/interp_ratio_cntrl.h"
#include "game_util/limit_clip_yaw_pitch.h"
#include "game_util/get_node_quaternion_posi_by_id.h"
#include "game_util/extend.h"
#include "game_util/region.h"
#include "game_util/plane.h"
#include "game_util/position.h"
#include "game_util/local.h"
