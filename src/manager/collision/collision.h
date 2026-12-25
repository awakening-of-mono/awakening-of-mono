#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "../render/gl.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "../character/script_class_struct.h"  // ../debug/debug_parent_char_col_attr.h, included in namespace manager
#include "../model/mesh_work_struct.h"         // ../effects/wind_emitter_dynamic_cast.h, included in namespace manager
#include "../model/sub_link_class_struct.h"    // envelope_type_checks.h, included in namespace manager
#include "../lighting/fog_col_man_struct.h"    // envelope_type_checks.h, included in namespace manager
#include "../lighting/light_col_man_struct.h"  // envelope_type_checks.h, included in namespace manager
#include "../motion/motion_kind_struct.h"      // ../demo/init_lws_orient_obj.h, included in namespace manager
#include "judge_volume_class_struct.h"         // judge_volume_object_by_label.h, included in namespace manager
#include "../animation/skel_focus_def_struct.h"  // judge_volume_object_by_label.h, included in namespace manager

namespace manager {

// Object type constants (from GetCharacterClass/GetLayoutClass)
namespace ObjectType {
constexpr uint8_t CHARACTER_1 = 0x09;         // character type 1
constexpr uint8_t CHARACTER_2 = 0x16;         // character type 2 (0x16 = 22)
constexpr int CHARACTER_CLASS_OFFSET = 0x90;  // character class at object+0x90
constexpr int LAYOUT_TYPE_MIN = 9;            // minimum valid layout type
constexpr int LAYOUT_TYPE_MAX = 22;           // maximum valid layout type
}

// Collision work memory accumulators
namespace CollisionWork {
constexpr int BOSS_WORK_ACCUM = 0x2538;   // AddObjectManagerCollisionWorkSizeBoss
constexpr int STAGE_WORK_ACCUM = 0x2540;  // AddObjectManagerCollisionWorkSizeStage
}

constexpr int GEOMETRY_POINTER_SIZE = 64;

// --- Two-way linked list (doubly linked list) ---
// Layout: node[0] = prev pointer, node[1] = next pointer
// Used extensively for parent/child tracking between objects.

// TU restructure: bodies split into 5 files (included in original order).
#include "collision_link_includes.h"
#include "../debug/debug_parent_char_col_attr.h"
#include "collision_object_includes.h"
#include "collision_edge_intersection.h"
#include "../nico/create_script_lws_ori.h"
#include "../demo/init_lws_orient_obj.h"
#include "../tex/garbage_nto_callback.h"
#include "entry_collision_group.h"
#include "../geometry/geometry_update_dispatcher.h"
#include "initialize_collision_finder.h"
