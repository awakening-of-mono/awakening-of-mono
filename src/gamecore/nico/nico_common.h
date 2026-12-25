#pragma once

#include "../script/event_script.h"
#include "../animation/nico_ik_leg_calc.h"
#include "../animation/character_root_rotation.h"
#include "../animation/pin_attack_ik.h"
#include "../stage/init_seamless_common_layout.h"
#include "../animation/nico_ik_leg_set.h"
#include "../animation/nico_neck_fit_ik.h"
#include "../animation/ik_work_init.h"
#include "guard_start.h"
#include "../ui/option_menu_param_set_load_data.h"
#include "../player/player_parachute.h"
#include "../player/player_get_item_object.h"
#include "../player/player_hang_edge_points.h"
#include "../player/player_cloth_over_surf_detect.h"
#include "../player/nico_hyde_player.h"
#include "../animation/update_aim_ik_work.h"
#include "nico_meet.h"
#include "../player/slide_judge_func_callback.h"
#include "../ai/ai_get_random_sphere_ofs.h"
#include "../motion/motion_speed_ctrl.h"
#include "../ai/kite_ai.h"
#include "../ai/gex_cut_tail.h"
#include "../math/time_inter.h"
#include "../math/point_line_distance.h"
#include "../player/player_mantle_cloth.h"
#include "../player/player_fringe_cloth.h"
#include "../ui/sprite_display.h"

namespace gamecore {}  // namespace gamecore

#include "../boss/boss_common.h"
#include "../demo/demo_common.h"
#include "../horse/horse_common.h"
#include "../player/player_common.h"

#include "../boss/eel.h"
#include "../boss/leo.h"
#include "../boss/mammoth.h"
#include "../boss/minotaur.h"
#include "../boss/poseidon.h"
#include "../boss/smokeman.h"
#include "../boss/snake.h"
#include "../boss/worm.h"
#include "../boss/yamori.h"

#include "../animation/beard_ik.h"
// === end transitional wrapper ===

// Exact port of setLoadingCheckFunc (PREVIEW GAMECORE 0x401A6DE8)
// UPGRADED: mods -- setLoadingCheckFunc is hookable
inline void setLoadingCheckFunc(uint32_t checkFunc, uint32_t checkParam) {
    AOM_MOD_HOOK(setLoadingCheckFunc, checkFunc, checkParam);
    ::loadingCheckFunc() = checkFunc;
    ::loadingCheckParam() = checkParam;
}
