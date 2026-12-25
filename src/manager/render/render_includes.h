#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "../../kernel/memory/ios_malloc.h"
#include "../debug/debug_draw_backend.h"
#include "../debug/debug_line_object.h"
#include "../../debug/debug_hooks_backend.h"
#include "../debug/edit_work_pool.h"
#include <cmath>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

#include "../asset/sheet_fs.h"
#include "../character/character_obj.h"
#include "../debug/debug_camera_and_ray.h"
#include "../geometry/geometry_pointer.h"
#include "../root_dynamics/root_dynamics_motion.h"
#include "../effects/boss_effect.h"
#include "camera_blur_params.h"
#include "zfog.h"
#include "../animation/pqs_anim_frame.h"
#include "../lighting/light_col_man.h"
#include "../lighting/ambient_distant_light.h"
#include "../particle/particle_effect.h"
#include "../camera/camera_region.h"
#include "../geometry/update_layout_geo.h"
#include "../video/play_pss.h"
#include "../camera/update_geo_cam_vib_light_trigger.h"

#include "../collision/collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
#include "../particle/particle_shape_draw_struct.h"  // ../debug/debug_disp_volume_shape.h, included in namespace manager

namespace manager {

// TU restructure: bodies split into 6 files (included in original order).
#include "../camera/glu_look_at_position.h"
#include "../lighting/get_out_side_vector_xyz_square_decl.h"
#include "../motion/copy_multi_quaternion_from_motion_rot_elem.h"
#include "../geometry/get_layout_class_object_name_decl.h"
#include "../root_dynamics/fittingwithrot_forward_decls.h"
#include "../geometry/update_lws_trigger_geo_forward_decls.h"
#include "../lighting/update_clip_game_light_geo_decl.h"
#include "../root_dynamics/charrootdyn_chara_front_plane_top_angle.h"
#include "../math/get_bank_angle.h"
#include "../camera/set_camera_direction_decl.h"
#include "../collision/check_elliptical_sphere_volume.h"
#include "../motion/motion_loop_body.h"
#include "../geometry/turn_y_angle_from_global_dir.h"
#include "../debug/debug_disp_volume_shape.h"
