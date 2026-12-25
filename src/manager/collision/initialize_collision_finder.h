// Exact port of InitializeCollisionFinder (RETAIL MANAGER 0x402B1080)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A47E0 -- collision finder 0x14 bytes; the rely number (t0) is stored at +0x8
// UPGRADED: mods -- InitializeCollisionFinder is hookable
inline uint32_t InitializeCollisionFinder(uint32_t* finder, uint8_t* dataArray, uint8_t* infoArray, int32_t count,
                                          int32_t relyNumber) {
    AOM_MOD_HOOK(InitializeCollisionFinder, finder, dataArray, infoArray, count, relyNumber);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    finderObj->capacity = static_cast<uint32_t>(count);
    finderObj->relyNumber = static_cast<uint32_t>(relyNumber);
    finderObj->entryArray.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dataArray));
    finderObj->twoWayLinkArray.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(infoArray));

    if (dataArray == nullptr || infoArray == nullptr) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errCollisionFinderAlloc)));
        return 0;
    }

    finderObj->entryCount = 0;
    // The unlink pass runs over min(capacity, count) entries with count just zeroed (0x402B10D0..DC),
    // so it executes only for a negative capacity.
    const int32_t cap = static_cast<int32_t>(finderObj->capacity);
    int32_t i = (cap < 0) ? cap : 0;
    const uint8_t* entry = ::kernel::ps2mem::ps2ptr<uint8_t>(finderObj->entryArray.addr);
    uint32_t link = finderObj->twoWayLinkArray.addr;
    for (i = i - 1; i != -1; --i) {
        uint32_t entryData;
        std::memcpy(&entryData, entry, sizeof(uint32_t));
        entry += 8;
        if (entryData != 0) {
            DeleteTwoWayLink(static_cast<int32_t>(link));
        }
        link += 0xc;
    }
    finderObj->entryCount = 0;
    return 1;
}

}  // namespace manager

#include "../asset/sheet_fs.h"
#include "../character/character_obj.h"
#include "clip_finder.h"
#include "../debug/debug.h"
#include "../game_util.h"
#include "../geometry/geometry_pointer.h"
#include "../root_dynamics/root_dynamics_motion.h"
#include "../camera/clip_screen.h"
#include "../render/gl_state.h"
#include "../audio/adpcm_channel_control.h"
#include "../character/chara_ctrl_messages.h"
#include <cstdint>
#include "../character/character_class.h"
#include <cstdint>
#include "collision_db.h"
#include <cstdint>
#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "check_collision_inside_of_surface_xz.h"
#include "../animation/neck_turn.h"
#include "../debug/excel_auto_mod_file.h"
#include "../character/get_opt_node_physical_node_id.h"
#include <cstdint>
#include "../animation/animation.h"
#include "../motion/motion_includes.h"
#include "judge_volume_class.h"
#include "../geometry/layout_obj_parent_link.h"
#include "../effects/fs_effect_manager.h"
#include "../render/screen_overlay_draw.h"
#include "../render/bg_color_lock.h"
#include "../render/fog_target_params.h"
#include "../render/camera_blur_params.h"
#include "../root_dynamics/root_fitting_ik_switch_accessors.h"
#include "../root_dynamics/root_dynamics_mode_handlers.h"
#include "../root_dynamics/reset_expression_local_height_diff.h"
#include "../lighting/fog_col_man.h"
#include "../geometry/get_layout_root_matrix.h"
#include "../render/layout_sort.h"
#include "../model/reparent_child_objects.h"
#include "../geometry/script_layout.h"
#include "../model/sub_link_obj.h"
#include "collision_edge.h"
#include "col_multi_dep_vtx_info_vertex_normal.h"
#include "obj_filter.h"
#include "../effects/wind_includes.h"
#include "../lighting/light_param.h"
#include "../geometry/layout_obj_init_flush.h"
#include "../render/obj_resource_includes.h"
#include "flush_request_view_interval_clip.h"
#include "../asset/load_cd_files.h"
#include "../demo/demo_motion_orient.h"
#include "../demo/child_group_manager_obj.h"
#include "../animation/get_turn_limit_interp.h"
#include "../video/movie_init.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"

#include "../animation/animation.h"
#include "../asset/sheet_fs_init.h"
#include "../character/character_class.h"
#include "collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../motion/motion_includes.h"
#include "../render/particle_sprite_includes.h"
#include "../window/window.h"
// === end transitional wrapper ===
