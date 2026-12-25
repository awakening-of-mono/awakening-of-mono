#pragma once

#include "gamecore_decls.h"

#include "boot/gamecore_boot.h"
#include "boot/initgcchartest.h"
#include "boss/bird.h"
#include "boss/boss.h"
#include "boss/boss_common.h"
#include "boss/worm.h"
#include "debug/entity_state_machine_dispatch.h"
#include "demo/demo_common.h"
#include "horse/horse_common.h"
#include "ai/ai_util.h"
#include "wildlife/bird_ctrl_work.h"  // ACTIVATED 2026-09-07: 55 diagnostics -> 0, 0 unresolved identities added
#include "wildlife/small_kite_special_path.h"
#include "wildlife/small_bat.h"
#include "nico/nico_common.h"
#include "nico/nico_script_funcs.h"
#include "player/player_common.h"
#include "player/player_loop.h"
#include "script/scr_condition.h"
#include "script/scr_func.h"
#include "stage/stage.h"
#include "stage/seamless_stage.h"
#include "stage/stage_layout_load.h"

#include "path/add_passage_insert_pos.h"
#include "ai/ai_debug.h"
#include "path/ai_path_work_update.h"
#include "ai/small_animal_state_change_init.h"
#include "animation/expression_type_use_prev.h"
#include "path/path_node_weights.h"
#include "path/all_reset_line_attr.h"
#include "path/attack_passage_point.h"
#include "animation/aim_ik_work.h"
#include "path/point_data_from_event.h"
#include "path/reset_passage_work.h"
#include "debug/debug_disp_type_accessors.h"
#include "script/scr_data_system_delete_callback.h"  // ACTIVATED 2026-09-06 -- scrDataSystemDeleteCallBack (0x401FAA18),
                                                     // the SCR-data-system delete callback.  Body is
                                                     // inline and odr-used by nothing, so it adds no
                                                     // undefined external; liveness proved with a
                                                     // static_assert(false) canary, not by inspection.
#include "ai/update_ai_turn_and_velocity.h"
#include "path/point_data_by_area_idx.h"  // MOVED AHEAD of user_path_work.h 2026-08-31; ACTIVATED 2026-08-31 (paired)
#include "path/path_point_queries.h"  // MOVED AHEAD of user_path_work.h 2026-08-31; ACTIVATED 2026-08-31 (all 4 externals bound)
#include "math/project_direction_onto_basis.h"
#include "animation/beard_ik.h"
#include "animation/skeleton_global_geo.h"
#include "math/value_interp.h"
#include "audio/adpcm_package.h"
#include "audio/bgm.h"
#include "audio/bgm_package_tick.h"                 // after audio/bgm.h: redeclares its bgmStandbyWithPriority
#include "script/script_tasks/sound_script_tick.h"  // placed here: the first odr-use of execConditionSlotLoop, defined by the line above
#include "audio/bgm_play.h"
#include "gamestat/game_flags.h"
#include "locomotion/fast_leg_ctrl_work_setters.h"
#include "locomotion/slow_leg_ctrl_work_setters.h"
#include "animation/gaze_ctrl_work_setters.h"
#include "animation/gaze_ik_work.h"
#include "collision/col_offset_judge_func.h"
#include "ai/small_manager.h"
#include "path/user_path_ex_mode.h"
#include <cstdint>
#include "../kernel/platform/platform_backend.h"
#include "../kernel/kernel.h"
#include "gamestat/game_mode.h"
#include "boot/gamecore_data.h"
#include "boot/release_game.h"
#include "boot/set_clear_game_hot_start_flag.h"
#include "boot/set_load_map_offset.h"
#include "boss/boss_state.h"
#include "boss/cerberus.h"
#include "boss/death_tentacle_checks.h"
#include "boss/eel.h"
#include "boss/evis.h"
#include "game_util/gameutil_position_filter.h"
#include "boss/kirin.h"
#include "boss/knight.h"
#include "boss/leo.h"
#include "boss/mammoth.h"
#include "boss/minotaur.h"
#include "boss/minotaur_a.h"
#include "boss/minotaur_c.h"
#include "boss/narga.h"
#include "boss/narga_float.h"
#include "boss/yamori_attack_pos.h"
#include "animation/nico_aim_ik.h"
#include "boss/poseidon.h"
#include "boss/poseidon_tooth_tex_anim.h"
#include "boss/snake.h"
#include "boss/tortoise.h"
#include "boss/yamori.h"
#include "camera/camera_cutout_transition.h"
#include "camera/cam.h"
#include "camera/cameraman_manager.h"
#include "camera/cleanup_display_list.h"
#include "camera/camera_blend_normal_camera_param.h"
#include "camera/camera_blend_orchestrator.h"  // WIRED: pulls camera_blend_regions.h
#include "camera/debug_camera_accessor.h"
#include "camera/debug_controller.h"
#include "camera/cam_target_accessors.h"
#include "camera/get_camera_obj.h"
#include "ui/title_menu_items.h"  // was pulled here via fun_401c5.h's transitional wrapper -- position preserved
#include <cstdint>
#include "gameflow/replay_next_phase.h"
#include "ui/display_caption.h"
#include "locomotion/human_ctrl_work_setters.h"
#include "camera/camera_lws_boot_target.h"
#include "camera/lws_mode_flag.h"
#include "camera/init_camera_warp_fields.h"
#include "../manager/character/charactrl_enqueue.h"
#include "../manager/character/charactrl_proc.h"
#include "../manager/animation/get_animation_class_current_info.h"
#include "character/character_turn_angle.h"
#include "character/recv_charaobj_mail.h"
#include "character/sub_animation_slots.h"
#include "game_util/col_judge_func_accessors.h"
#include "locomotion/fast_leg_ctrl_near_target.h"
#include "horse/horse_ctrl_near_target.h"
#include "collision/force_move_obj_to_pos.h"
#include "debug/bone_collision_debug_mode.h"
#include "boss/bird/bird_ctrl_state_clear.h"
#include "motion/base_move_work.h"
#include "render/z_clip_transform.h"
#include "stage/stage_segments_2slot_load.h"
#include "math/random_grid_offset.h"
#include "demo/camera_lws_animation.h"
#include "demo/demo_cut_camera_lws_start.h"
#include "demo/camera_orient_task.h"
#include "boot/game_pause.h"
#include "script/scr_malloc_align.h"
#include "ui/cancel_caption_sub_thread_all.h"
#include "demo/st_activedemo.h"
#include "boss/smokeman.h"
#include "effects/blood_effect.h"
#include "effects/special_effect_manager.h"
#include "fade/fade.h"
#include "game_util/game_main_loop.h"  // gameMainLoop (0x4010aa10) host thread entry
#include "stage/stage_chip_and_area_group.h"
#include "ui/option_camera_control_accessors.h"
#include <cstdint>
#include "horse/gameutil_get_riding_horse_object.h"
#include "ios/isys_accessors.h"
#include "math/move_angle_quaternion.h"
#include "math/attain_pos_and_motion_property_xz.h"
#include "math/angle_from_dot_product.h"
#include "math/quat_to_z_axis_render.h"
#include <cstdint>
#include "../kernel/math/vu0_intrinsics.h"
#include "math/transform_vector_with_negation.h"
#include "motion/chk_motion_list.h"
#include "motion/land_motion_offset.h"
#include "motion/set_attack_head_data_form_now_mode.h"
#include <cstdint>
#include "boss/boss_common.h"
#include "script/hint_work_start.h"
#include "player/equipment_invisibility_cloak.h"
#include "demo/scr_demo_init.h"
#include "ai/perception_work.h"
#include "script/scr_condition_atk_chack_three_ray_sector.h"
#include "script/search_and_notify.h"
#include "nico/fiber_scheduler.h"
#include "nico/yaw_pitch_cntrl_getters.h"
#include "render/scissoring_screen_size.h"
#include "boss/mammoth_decls.h"
#include "nico/move_angle.h"
#include "game_util/record_info.h"
#include "camera/cam_target_warp_and_safety.h"  // after camera/cam.h + nico/record_info.h: needs both
#include "camera/camera_pitch_interp.h"
#include "camera/get_manage_obj_status_camera_place_status.h"
#include "camera/camera_target_visible_angle_manager.h"
#include "camera/st_camfinalizer.h"
#include "game_util/collision_judge_funcs.h"
#include "game_util/gameutil_queries.h"
#include "path/path_work_accessors.h"
#include "script/scr_data_ctrl.h"
#include "path/user_path_work.h"  // MOVED after its providers 2026-08-31 (was line 54, before set_401d8/predicates/set_scr_data_ctrl)
#include "nico/sight_on.h"
#include "game_util/status_manager.h"
#include "camera/cam_aim_rot_primitives.h"
#include "camera/cam_view_cut_avoid_cntrl.h"
#include "camera/camera_target_approach.h"
#include "camera/camera_default_angle.h"          // ACTIVATED 2026-09-01:
#include "camera/camera_hermite_interpolation.h"  // VU0 Hermite interpolation (0x401B7BB8)
#include "camera/camera_empty_entry.h"
#include "locomotion/clear_base_move_target_ref.h"
#include "nico/task.h"
#include "math/time_float_speed.h"
#include "nico/yaw_pitch_cntrl.h"
#include "omake/omake_menu.h"
#include "nico/yaw_pitch_cntrl_decls.h"
#include "player/player_status_sprites.h"
#include "player/sword_light_params.h"
#include "player/weapon_type_change_check.h"
#include "player/dispatch_state_trampoline.h"
#include "player/grip.h"
#include "player/player_expression_params.h"
#include "player/player_addmotion_request.h"
#include "player/camera_target_look_at_position.h"
#include "player/player_swim_state.h"
#include "player/sight_on_angle_vel_ratio.h"
#include "gamestat/gstat_gobj_adrs.h"
#include "player/search_nearest_obj_by_group.h"
#include "../manager/character/set_character_obj_parent_point_xz_fit_gp_change_judge_func.h"
#include "player/player_camspace_offset_decls.h"
#include "player/camera_space_axis.h"
#include "player/player_clear_lws.h"
#include "player/clip_coll_direct_leaf_tests.h"
#include "player/player_collision_update.h"
#include "player/double_spring_interp.h"
#include "player/player_effect_manager.h"
#include "player/player_sight_on_getters.h"
#include "player/player_gauge.h"
#include "player/player_end_hoist_sword.h"
#include "player/player_hp_grip_power.h"
#include "collision/col_cont_ops.h"
#include "player/player_input.h"
#include "player/weapon/player_lost_weapon.h"
#include <cstdint>
#include "player/player_lws_setup.h"
#include "player/torch_extinguished.h"
#include "player/attack_power.h"
#include "player/sight_on_state.h"
#include "camera/game_camera_look_at.h"
#include "player/scr_player_motion.h"
#include "player/player_sight_on_direction.h"
#include "player/player_sight_on_yaw_pitch.h"
#include "player/player_start.h"
#include "player/scr_start_lws.h"
#include "player/sword_effect.h"
#include "player/weapon/weapon_sprite_status.h"
#include "player/weapon/scr_setup_weapon_player.h"
#include "player/script_layout_obj_init.h"
#include "player/sight_on_doit.h"
#include "nico/yaw_pitch_cntrl_merge_yaw.h"
#include "nico/yaw_pitch_cntrl_update.h"
#include "player/player_hp_drain.h"
#include "player/player_inspire_level.h"
#include "player/set_default_player_control_button.h"
#include "animation/expression_data_point.h"
#include "render/lighting_params.h"
#include "ui/scr_sprite_param.h"
#include "save/save_data.h"
#include "save/gstat_save.h"
#include "math/matrix_from_direction.h"
#include "ai/continuous_distance_tracker.h"
#include "script/play_lws_from_work_records.h"
#include "script/dispatch_state_by_trigger_constant.h"
#include "animation/pendulum_side_friction.h"
#include "animation/buries_ik_work.h"
#include "script/scr_chara.h"
#include "script/scr_get.h"
#include "script/scr_get_collision.h"
#include "script/scr_request_damage_reaction.h"
#include "nico/nico_boxtest.h"
#include "boss/scr_exec_boss_post_process.h"
#include "script/scr_chara_cmds.h"
#include "math/step_value_to_goal.h"
#include "script/main_thread_dispatch_trampoline.h"
#include "nico/nico_delete_myself.h"
#include "script/scr_func/power_reset.h"
#include "script/scr_func/boss_motion_shift_cmds.h"
#include "script/scr_func/player_motion_shift_cmds.h"
#include "script/scr_func/horse_kick.h"
#include "player/volume_clipped_target_pos.h"
#include "gamestat/game_f_work.h"
#include "stage/back_stage.h"
#include "boot/boot_choose_lang_script.h"
#include "boot/boot_mc_check_and_logo.h"
#include "boot/boot_memory_card_load_script.h"
#include "boot/boot_sprite_menu_create.h"
#include "gameflow/checkpoint_alert.h"
#include "stage/segment_stream_task.h"
#include "gameflow/gameover.h"
#include "stage/resolve_packed_object_reference.h"
#include "boot/st_mc_boot_chk.h"
#include "gameflow/st_opflow.h"
#include "gameflow/st_opflow_script_thread_entries.h"
#include "gameflow/st_opflow_lws_and_omake.h"
#include "gameflow/st_opflow_callees.h"
#include "gameflow/st_wait_gp_finish.h"
#include "stage/stage_core_load_unload_loop.h"
#include "stage/stage_manager.h"
#include "ui/titlemenu.h"
#include "ui/title_menu_items.h"
#include "ui/close_time_attack_menu.h"
#include "ui/minimap_markers.h"
#include "ui/option.h"
#include "ui/handle_input_with_clamped_coords.h"  // 0x40168140, global scope; declared in ui/option.h
#include "ui/time_attack.h"
#include "ui/sprite_menu_layer_alpha.h"
#include "ui/memory_card_menu_state_machine.h"
#include "ai/dispatch_action_by_state.h"
#include "stage/fill_area_group_grid_rect.h"
#include "stage/stage_segments_3slot_load.h"
#include "effects/walk_packed_block_headers.h"
#include <cstdint>
#include "ai/entity_judge_state_exit.h"
#include "character/chara_action_side_limit.h"
#include <cstdint>
#include "omake/omake_menu.h"
#include "camera/camera_target_offset_type.h"
#include "camera/camera_mode_work_fov_time_scale.h"
#include "locomotion/fast_leg_ctrl_target.h"
#include "horse/horse_ctrl_target.h"
#include "math/turn_and_pitch_from_dir_using.h"
#include "animation/nth_parent_node_id.h"
#include "animation/nth_parent_node_world_quat_pos.h"
#include "animation/gaze_head_ik_rate_limits.h"
#include "animation/gaze_head_ik4.h"
#include <cstdint>
#include "demo/demo_common.h"
#include "debug/debug_status_mode_accessors.h"
#include <cstdint>
#include "player/player_common.h"
#include "stage/seamless_stage.h"
#include <cstdint>
#include "stage/seamless_stage.h"
#include <cstdint>
#include "nico/nico_script_funcs.h"
#include <cstdint>
#include "horse/horse_common.h"
#include <cstdint>
#include "ui/title_menu_items.h"
#include "wildlife/lizard.h"

#include "ai/attack_target_direction.h"
#include "player/player_expression_build.h"
#include "player/player_expression_type25.h"
#include "ai/gex_init_wall_func.h"
#include "math/directional_step_integration.h"
#include "ios/isys_accessors.h"
#include <cstdint>
#include "../link/extern_c_forward_decls.h"
#include "demo/demo_common.h"
#include "ios/isys_accessors.h"
#include <cstdint>
#include "../link/extern_c_forward_decls.h"
#include "demo/demo_common.h"
#include <cstdint>
#include "nico/nico_script_funcs.h"
#include "boss/leo_torch_decls.h"  // ACTIVATED 2026-08-31 -- 0 errors: removed UNUSED GetMotionNodeQuaternionPosToolCoord whose extern "C" spelling clashed
#include "omake/omake_selection_display.h"  // ACTIVATED 2026-08-31 (was 8 errors: OMAKE_STATE_SIZE type clash + unused artifact decls)
#include "animation/ik_set_target_q.h"  // ACTIVATED 2026-08-31 (DldSysUndefSymbol -> real DldSysUndefSymbol)
#include "../kernel/math/vu0_intrinsics.h"
#include "../kernel/kernel_decls.h"
#include "../manager/ai/point_data.h"
#include <cstdint>
#include <cstring>
#include "stage/stage_proximity_loader.h"  // ACTIVATED 2026-09-07 (searchObjectsInRangeVU0 collapse; 54 -> 0)
#include "nico/nico_sound_script_start.h"  // ACTIVATED 2026-08-31 (LAST: needs every callee visible)

#include "boot/boot_scripts.h"              // ACTIVATED 2026-08-31 (dup body + linkage + 2x goto-over-init fixed)
#include "ui/mc_save_load_state_machine.h"
#include "stage/load_cd_seamless_stage_file.h"  // ACTIVATED 2026-08-31 (100 insns)
#include "ui/memory_card_save_script.h"  // ACTIVATED 2026-09-25 (0x4015E728; entry case in resolve_host_thread_entry.h)
#include "collision/iterative_collision_step.h"               // ACTIVATED 2026-09-06: 11 errors -> 0.
#include "collision/check_collision_with_height_threshold.h"  // ACTIVATED 2026-09-25: testCollisionRaysWithBasis / checkCollisionWithHeightThreshold, callees of player_updateAttrStatusAndFindHangPosWithFallDown
#include "collision/task_object_area_loop.h"
#include "player/nico_player.h"  // ACTIVATED 2026-08-31 (12 errors fixed; provides getCurWeapon, nico_playerActForseStandReset)
#include "ui/map_menu.h"  // MOVED after nico/player.h 2026-08-31 (needs getCurWeapon, nico_playerActForseStandReset)
#include "ios/isys_accessors.h"
#include <cstdint>
#include "../link/extern_c_forward_decls.h"
#include "demo/demo_common.h"
#include "animation/spline_path.h"               // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "path/user_path_reduction_cos.h"        // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "game_util/cleanup_object_resources.h"  // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "effects/now_loading_effect.h"          // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "effects/save_point_markers.h"          // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "effects/walk_packed_blocks_variant.h"  // Ported 2026-09-02: walkPackedBlocksVariant at correct entry 0x40146F20
#include "effects/sprite_object_array.h"         // Ported 2026-09-02: initSpriteObjectArray
#include "math/quat_direction_dispatch.h"        // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "script/update_attack_work.h"           // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "debug/debug_disp_object_status.h"                 // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "collision/test_perpendicular_offset_collision.h"  // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "ui/ui_list_entries.h"                             // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "math/interpolate_spline_position.h"               // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "camera/camera_direction_adjust.h"                 // ACTIVATED 2026-09-01 (build-verified alone, 0 errors)
#include "../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "nico/nico_script_funcs.h"
#include "debug/test_functions.h"          // ACTIVATED 2026-09-01 (unblocked by the boss_misc.h initstage fix)
#include "debug/home_test_anim.h"          // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "stage/check_object_proximity.h"  // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "ui/pause_menu.h"  // ACTIVATED 2026-09-01 (39 errors -> 0; after get_menu_fade.h for provider order)
#include "ai/targeting_angle_status.h"             // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "boot/set_aspect.h"                       // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "ai/analyze_target_relative_direction.h"  // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "audio/ending_adpcm.h"                    // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "stage/grid_object_spawn.h"               // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "stage/stage_segments_4slot_load.h"       // ACTIVATED 2026-09-01 (uncatalogued function 0x40124428)
#include "boss/kame_boss.h"                        // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "player/player_motion_shift_words.h"      // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "player/weapon/weapon_select_decls.h"     // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "ai/ai_pickup_collision_check.h"          // ACTIVATED 2026-09-01 (build-verified, 0 errors)
#include "camera/follow_eye_solver.h"              // ACTIVATION ATTEMPT 2026-09-01: the

#include "stage/stage_grid_neighbor_compute.h"  // ACTIVATION ATTEMPT 2026-09-01: the 2518-

#include "ai/reset_two_fields.h"
#include "boss/bird/bird_ctrl_is_target_obj.h"
#include "ai/ai_util/small_animal_type_accessor.h"
#include "player/weapon/arrow_list_state_machine.h"  // Ported 2026-09-02: state machine (offsets +44, +40, +124, +128)
#include "gameflow/staff_roll_text.h"  // Ported 2026-09-02: text entry parser with switch dispatch (189 insns)

#include "script/scr_player_call_horse_end.h"
#include "script/damage_class_weight.h"
#include "camera/camera_obj_by_id.h"
#include "player/weapon/arrow_pos_info.h"
#include "camera/camera_mode_condition_matcher.h"
#include "animation/cloth_drive.h"
#include "ui/controller_alert.h"

#include "script/scr_play_lws.h"
#include "script/scr_set.h"

#include "character/evaluate_character_action_state.h"
#include "path/path_data_addr.h"

#include "collision/chk_curve_collision.h"
#include "script/scr_condition_send_damage.h"
#include "ai/ai_trajectory_path.h"
#include "gamestat/game_flag_init.h"
#include "stage/segment_variation_swap.h"
#include "ai/dead_pos_and_quaternion.h"

#include "camera/camera_candidate_select.h"
#include "camera/camera_place_status.h"

#include "script/script_conditions.h"

#include "path/connect_ppoint_idx.h"
#include "effects/damage_effect.h"
#include "collision/adjust_curve_angle_for_collision.h"

#include "stage/list_diff_callbacks.h"

#include "camera/camera_aim_control.h"
#include "camera/camera_etc_condition.h"
#include "camera/cameraman_object_list.h"  // ACTIVATED 2026-09-05: 35 errors -> 0
#include "ui/memory_card_load_script.h"  // ACTIVATED 2026-09-25 (0x401607A0; entry case in resolve_host_thread_entry.h)

#include "script/update_damage_recovery_time.h"
#include "player/scr_player_action_events.h"  // ACTIVATED 2026-09-06: 29 blocked ported rows, 0 diagnostics through the real include path.
#include "game_util/interest_key_accessors.h"  // ACTIVATED 2026-09-06: 13 blocked rows, 0 diagnostics through the real include path.
#include "game_util/collision_validity_checks.h"  // ACTIVATED 2026-09-06: 10 blocked rows, 0 diagnostics through the real include path.
#include "camera/cam_aim_controllers.h"
#include "camera/camera_target_visibility.h"
#include "camera/cam_doit_look_at.h"
#include "camera/cameraman.h"
#include "camera/update_camera_yaw_pitch_tracking.h"
#include "ui/time_attack_scripts.h"  // ACTIVATED 2026-09-06: 7 blocked rows, 0 diagnostics through the real include path.
#include "game_util/col_plane_info_filter.h"
#include "math/time_fvector_inter.h"
#include "wildlife/kite_advertise_path_work.h"
#include "motion/motion_speed_constants.h"
#include "locomotion/base_move_work_accessors.h"
#include "audio/bgm_auto_start_decl.h"
#include "ui/caption.h"
#include "player/set_player_status_disable_fade_compare_switch.h"
#include "horse/set_freeze_horse_ctrl_work.h"
#include "debug/debug_get_muteki_mode.h"
#include "game_util/set_auto_get_flag_boss_interest_position.h"
#include "player/sword_line_change_threshold.h"   // ACTIVATED 2026-09-06: 24 rows, 11 diagnostics -> 0
#include "player/player_hang_point_geometry.h"  // ACTIVATED 2026-09-06
#include "player/player_expression_core.h"     // ACTIVATED 2026-09-06
#include "path/path_work_setters.h"    // ACTIVATED 2026-09-06: 14 rows, 4 diagnostics -> 0
#include "gameflow/gameflow_accessors.h"         // ACTIVATED 2026-09-06: 10 rows, 4 diagnostics -> 0
#include "debug/debug_flags.h"  // ACTIVATED 2026-09-06: 8 rows, 6 diagnostics -> 0
#include "script/script_tasks/opt_bone_parent_scale_update.h"  // ACTIVATED 2026-09-06: sole C2732 removed
#include "script/script_tasks/init_script_char_obj_default_value.h"
#include "script/script_tasks/nico_parent_sync.h"
#include "script/script_tasks/nico_ik_recompute.h"
#include "script/script_tasks/attainment_setters.h"  // ACTIVATED 2026-09-06
#include "script/script_tasks/create_perception_work.h"
#include "game_util/boss_interest_update.h"           // ACTIVATED 2026-09-06
#include "game_util/difftime.h"
#include "game_util/arrow_info.h"
#include "game_util/look_at_vs_offset.h"
#include "game_util/col_plane_info_debug.h"
#include "player/weapon/weapon_ray_attack.h"                  // ACTIVATED 2026-09-06
#include "player/weapon/weapon_lws_modes.h"                   // ACTIVATED 2026-10-02: the SCRArrow* motion-shift words
#include "player/danger_cliff_avoid.h"                        // ACTIVATED 2026-09-06
#include "player/weapon/weapon_aim_target.h"  // ACTIVATED 2026-09-25: rayTriangleIntersection(+WithEdgeCheck), callees of player_HellDangerDetect / player_AvoidDangerCliff
#include "player/player_water_surface_check.h"               // ACTIVATED 2026-09-06
#include "player/player_slip_effect.h"
#include "player/nico_delete_player_parachute.h"
#include "player/player_danger_edge.h"
#include "ai/kite_path_state_gate.h"                          // ACTIVATED 2026-09-06
#include "boss/kame_rock_lws_load.h"                    // ACTIVATED 2026-09-06
#include "boss/canossa_wall.h"
#include "boss/fall_rock_end_cmds.h"
#include "ai/ai_judge_predicates.h"                           // ACTIVATED 2026-09-06
#include "game_util/ctrl_work_teardown.h"                     // ACTIVATED 2026-09-06: 9 rows
#include "script/script_tasks/event_script_obj.h"             // ACTIVATED 2026-09-06: 6 rows
#include "motion/motion_list_load_request.h"                  // ACTIVATED 2026-09-06: 6 rows
#include "gameflow/gameflow_menu_scripts.h"                   // ACTIVATED 2026-09-06
#include "gameflow/gameflow_phase_leaves.h"              // ACTIVATED 2026-09-06
#include "script/scr_func/attain_pos_cmds.h"  // ACTIVATED 2026-09-06
#include "script/scr_func/segment_unload_request.h"
#include "script/scr_func/volume_cmds.h"
#include "script/scr_func/path_system.h"
#include "script/scr_func/knight_parent_move_control_script_key.h"
#include "script/scr_func/kame_move_time_reset.h"
#include "script/scr_func/condition_stillness_timer_set.h"
#include "script/scr_func/set_lws_geometry.h"
#include "script/scr_func/set_myself_motion_speed_ratio.h"
#include "script/scr_func/input_rotate_motion_key.h"
#include "script/scr_func/col_damage_cmds.h"
#include "script/scr_func/line_unset_route.h"
#include "animation/expression_work.h"                        // ACTIVATED 2026-09-06
#include "stage/grid_objects_along_direction.h"               // 0x4011BD60, called by 0x4011CF78 below
#include "stage/grid_tile_types.h"                            // ACTIVATED 2026-09-06
#include "stage/terrain_band_backend.h"
#include "stage/bridge_arches_backend.h"
#include "script/script_tasks/set_script_animation_obj_child_status.h"   // ACTIVATED 2026-09-06
#include "script/script_tasks/rootscripttest.h"
#include "script/script_tasks/line_route_cmds.h"
#include "ai/ai_acceleration_direction.h"                     // ACTIVATED 2026-09-06: 6 rows, 14 diagnostics -> 0

#include "camera/debug_manual_camera.h"  // before its sibling: supplies DebugGetCameraWithPursue2
#include "camera/debug_camera.h"
#include "camera/base_default_direction.h"
#include "animation/dispatch_animation_interp_state.h"
#include "camera/update_camera_interpolation.h"
#include "camera/camera_collision/warp_collision_update.h"
#include "ui/time_attack_ui.h"                            // ACTIVATED 2026-09-06: 5 rows, 11 diagnostics -> 0
#include "ui/caption_display.h"                           // ACTIVATED 2026-09-07: 4 rows, 5 diagnostics -> 0
#include "ai/acquire_target_by_proximity.h"               // ACTIVATED 2026-09-07: 4 diagnostics -> 0
#include "camera/combine_weighted_directions.h"           // ACTIVATED 2026-09-07: 0 diagnostics
#include "player/weapon/arrow_thrust.h"                   // ACTIVATED 2026-09-06: 7 rows, 14 -> 0
#include "ai/update_ai_state_machine.h"                   // ACTIVATED 2026-09-06: 6 rows, 16 -> 0
#include "math/direction_scalar_from_quat.h"              // ACTIVATED 2026-09-06: the parked "8 errors" measured 0
#include "script/scr_jump_dead_geometry.h"                // ACTIVATED 2026-09-06: the parked "8 errors" measured 0
#include "ai/check_target_angle_threshold.h"              // ACTIVATED 2026-09-06: the parked "9 errors" measured 0
#include "player/player_aiwork_getters.h"                 // ACTIVATED 2026-09-06: 8 rows, 16 -> 0
#include "stage/seamless_stage_obj_init.h"                // ACTIVATED 2026-09-06: 9 rows, 22 -> 0
#include "demo/fallen_rock_start.h"                       // ACTIVATED 2026-09-06: 4 rows, 1 -> 0
#include "demo/node_data_expression.h"  // ACTIVATED 2026-09-07: 5 rows, 0 diagnostics
#include "demo/arrow_manager.h"
#include "ai/small_animal_turn_state.h"                   // ACTIVATED 2026-09-07: 4 rows, 0 diagnostics
#include "ai/linked_setup_record_match.h"  // ACTIVATED 2026-09-07: 4 rows, 5 diagnostics -> 0, 0 unresolved identities added
#include "render/lws_texture_setup.h"           // ACTIVATED 2026-09-07: 3 rows, 0 diagnostics
#include "gameflow/staff_roll_cancel.h"         // ACTIVATED 2026-09-07: 3 rows, 0 diagnostics
#include "camera/init_camera_warp_work.h"  // ACTIVATED 2026-09-06: 6 rows, needed NO repair
#include "camera/camera_view_angle_cntrl.h"
#include "camera/set_camera_parameter_cameraman.h"
#include "camera/game_camera_state_queries.h"
#include "camera/cam_act_follow_rot.h"
#include "camera/debug_camera_aim_ik.h"         // ACTIVATED 2026-09-06: declarations only (14 -> 0)
#include <cstdint>
#include <cstring>
#include "../kernel/math/vu0_intrinsics.h"
#include "nico/nico_script_funcs.h"
#include "animation/beard_ik.h"
#include "camera/calc_direction_to_camera.h"  // ACTIVATED 2026-09-06: 1 row
#include <cstdint>
#include "boss/boss_common.h"
#include "stage/stage_manager_slot_table.h"  // ACTIVATED 2026-09-06: 11 rows, 0 diagnostics
#include "nico/threaded_dispatch_call.h"     // ACTIVATED 2026-09-06: 4 rows, 5 diagnostics -> 0
#include "ui/option_accessors.h"             // ACTIVATED 2026-09-06: 23 rows, 58 diagnostics -> 0
#include "horse/horse.h"                     // ACTIVATED 2026-09-06: 16 rows, 29 diagnostics -> 0
#include "debug/debug_mesh.h"
#include "motion/check_angular_alignment_and_dispatch.h"
#include "player/get_player_col_cont2.h"
#include "player/torch_obj_release.h"
#include "player/player_attr_status.h"
#include "ai/small_manager_update.h"  // ACTIVATED 2026-09-06: 23 rows, 96 -> 0 once its two included headers were fixed
#include "gameflow/replay_scripts.h"  // ACTIVATED 2026-09-06: 12 rows, 31 -> 0
#include "collision/estimated_collision.h"            // ACTIVATED 2026-09-06: 7 rows, 47 -> 0
#include "script/script_tasks/event_script_enable.h"  // ACTIVATED 2026-09-06: one ambiguous sqrtf
#include "horse/check_arc_angle_threshold.h"
#include "math/trace_rotated_movement_path.h"
#include "locomotion/create_human_ctrl_work.h"
#include "collision/call_collision_estimation.h"
#include "ai/trigger_ai_state_from_position.h"  // ACTIVATED 2026-09-06: 5 rows, 3 -> 0
#include "player/player_lifebar.h"              // ACTIVATED 2026-09-06: 5 rows, 5 -> 0
#include "demo/rock_motion_shift.h"   // ACTIVATED 2026-09-06: 0 diagnostics
#include "gamestat/gstat_gobj.h"         // ACTIVATED 2026-09-07: 5 diagnostics -> 0, 0 unresolved identities added
#include "script/scr_func/sound_cmds.h"  // ACTIVATED 2026-09-07: 7 diagnostics -> 0, 0 unresolved identities added
#include "ai/near_interest_small_animal.h"  // ACTIVATED 2026-09-07: 7 (a C1903 FLOOR; really 8) -> 0, 0 unresolved identities added
#include "ui/sprite_screen_bounds.h"                  // ACTIVATED 2026-09-07: 2 MANAGER rows, 0 diagnostics
#include "character/chara_ctrl_script_ctrl_status.h"  // ACTIVATED 2026-09-07: 2 MANAGER rows, 8 C2732 -> 0
#include "script/scr_func/bone_ray_attack_cmds.h"  // ACTIVATED 2026-09-07: 8 diagnostics -> 0, 0 unresolved identities added
#include "motion/move_ctrl_wall_judge_func.h"
#include "locomotion/human_ctrl_work.h"
#include "ai/select_nearest_target.h"
#include "animation/update_animation_slots.h"
#include "script/geometry_work_block.h"
#include "script/guard_ai_tasks.h"
#include "script/r1_alert.h"
#include "path/user_path_work_ex.h"
#include "horse/calculate_steering_rotation.h"
#include "locomotion/calc_prog_rot_ratio.h"
#include "nico/nico_common.h"
#include "path/path_work_accessors.h"
#include "nico/nico_script_funcs.h"
#include "motion/motion_ratio_and_move_angle.h"
#include "stage/world_layout_segment_dispatch.h"  // ACTIVATED 2026-09-07: 1 diagnostic -> 0, 0 unresolved identities added
#include "player/player_proximity.h"
#include "effects/discharge.h"
#include "debug/debug_collision_display.h"  // ACTIVATED 2026-09-07: 30 diagnostics -> 0, 0 unresolved identities added
#include "ai/ik_positioning_with_quaternion.h"           // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "gameflow/gameflow_controls.h"  // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "game_util/rollup.h"                            // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "game_util/force_memory_alloc.h"                // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "demo/active_demo_abort.h"                      // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "demo/st_jumphokoraflow.h"                      // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "demo/st_activedemoflow.h"                      // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "demo/end_message_script.h"                     // ACTIVATED 2026-09-07: 2 rows, 0 diagnostics
#include "math/transform_data_by_reference.h"            // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "stage/stage_segments_1slot_unload.h"           // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "stage/stage_segments_1slot_load.h"             // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "stage/stage_decls.h"
#include "stage/stage_area_queries.h"
#include "gameflow/st_endingflow.h"                  // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "animation/ring_buffer_tail_tangents.h"     // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "motion/analyze_motion_property.h"          // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "math/transform_position_via_quaternion.h"  // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "math/spiral_path_rotation.h"               // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "math/matrix_interp_distance_threshold.h"  // ACTIVATED 2026-09-07: 1 row, 6 diagnostics -> 0 (body re-ported from 0x40146420), 0 unresolved identities added
#include "character/character_acceleration.h"       // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "player/nico_player_expression.h"          // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "player/player_expression_type2.h"         // the type-2 expression builder 0x401759F0
#include "ai/small_kite_frame_body.h"               // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "math/beam_projection.h"                   // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "camera/is_lws_fixed_point_mode.h"         // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "ai/attain_pos_range.h"                    // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "ai/update_ai_spline_position_velocity.h"  // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "ai/small_kite_script_ctrl.h"              // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "ai/find_closest_target_with_distance.h"   // ACTIVATED 2026-09-07: 1 row, 0 diagnostics
#include "script/script_tasks/hint_work.h"  // ACTIVATED 2026-09-07: 5 rows, 7 diagnostics -> 0, 0 unresolved identities added
#include "ai/quat_rotation_lerp.h"  // ACTIVATED 2026-09-07: 4 rows, 7 diagnostics -> 0, 0 unresolved identities added
#include "script/nico_mail_and_sprite_anim.h"  // ACTIVATED 2026-09-07: 5 rows, 10 diagnostics -> 0 (2 whole-function duplicates collapsed), 0 unresolved identities added
#include "gamestat/gstat_player_chara.h"  // ACTIVATED 2026-09-07: 4 rows, 12 diagnostics -> 0; single-TU unresolved set unchanged (659) but 1 identity swapped for another -- see commit
#include "player/weapon/packed_ref_search.h"  // ACTIVATED 2026-09-07: 5 rows, 13 diagnostics -> 0, 0 unresolved identities added
#include "player/weapon/weapon_lws_setup.h"  // ACTIVATED 2026-09-07: 5 rows, 22 diagnostics -> 0, 0 unresolved identities added
#include "animation/gaze_ctrl_work.h"
#include "player/controller_input.h"
#include "animation/ik_add_sub_position_and_foot_pendulum.h"
#include "script/damage_threshold_angle.h"
#include "horse/scr_func_horse.h"
#include "script/is_bit1_clear.h"
#include "math/direction_weight.h"
#include "ai/spatial_target_transform.h"
#include "stage/stage_layout_geometry_pointer.h"
#include "ai/animal_layout_setup.h"
#include "stage/stage_unload_segment_lists.h"
#include "boss/yamori_ground_attack_pos.h"
#include "boss/yamori_wind_attack.h"
#include "math/update_random_vector_jitter.h"
#include "effects/fallen_effects.h"  // ACTIVATED 2026-09-07: 12 rows (+1 via get_fallen_leaf_size.h), 0 diagnostics; +1 unresolved identity in main.obj (gamecore::gcGlobalVar_mc_save_state) already DEFINED in link_globals.obj
#include "player/player_control.h"   // ACTIVATED 2026-09-07: 13 rows, 0 diagnostics, 0 unresolved identities added
#include "script/scr_func_mino.h"    // ACTIVATED 2026-09-07: 8 rows, 11 diagnostics -> 0, 0 unresolved identities added
#include "wildlife/small_animals.h"  // ACTIVATED 2026-09-07: 4 rows (+ wildlife/lizard.h), 15 diagnostics -> 0, 0 unresolved identities added
#include "camera/camera_angles_from_offset.h"  // ACTIVATED 2026-09-07: 4 rows, 13 diagnostics -> 0, 0 unresolved identities added; forced odr-use adds a LATENT 2 (see the blocked-list entry above)
#include "character/character_motion_direction.h"  // ACTIVATED 2026-09-08: 0 diagnostics, 9 unresolved identities -> 0

#include "physics/physics_interpolation.h"  // ACTIVATED 2026-09-08: 6 diagnostics -> 0, 0 unresolved identities added (forced odr-use too). Needs nico/ai_util.h (:43) and ai/ai_debug_get_first_obj_of_my_group.h (:74) ahead of it for the AI_* bodies.
#include "math/advance_cubic_trajectory.h"  // ACTIVATED 2026-09-11: the only bodies for ai/raw.h's advanceCubicTrajectory (6 call sites) and updateTrajectoryDistanceCheck (1). Must follow ai/raw.h (:1908) and physics/physics_interpolation.h above.
#include "camera/camera_warp_angles.h"
#include "camera/cam_follow.h"
#include "camera/camera_target_offset.h"
#include "camera/game_camera_free_mode_options.h"
#include "script/script_includes.h"
#include "camera/game_camera.h"
#include "camera/camera_control_mode_update.h"
#include "camera/dual_state_machine_dispatcher.h"
#include "player/player_expression_change.h"  // ACTIVATED 2026-09-12 with one declaration repair (:36). Holds the only bodies of horse_hoist_sword (~40 live call sites in animation/player_skeleton_focus_simple_setup.h), buildPlayerExpressionChange, checkTwoBoneCollisionRay and isValidCollisionSurface.
#include "collision/col_cont.h"
#include "camera/camera_collision/collision_avoid_search.h"  // ACTIVATED 2026-09-12. Holds the only bodies of birdCtrlInsertAvoidRoutePoint (0x401e2258, called 4x from the LIVE math/compute_directional_step_integration.h), birdCtrlComputePassageDirs (0x401e1390) and cameraIterativeAdjust (0x401e25a8).
#include "camera/init_mesh_table_planes.h"  // ACTIVATED 2026-09-18. Its namespace-scope `extern void generateAITrajectoryPath(void*, int32_t)` is what makes that body emit; measured def+ 6 / undef+ 0 / at-risk 0, 4 ported bodies gained (generateAITrajectoryPath, AI_GetPosition3XYZ, AI_GetVelocity3XYZ, kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize). undef+ was 3 until ai/generate_ai_trajectory_path.h's three undefined KERNEL-constant aliases were bound.
#include "camera/path_segment_keyframes.h"  // ACTIVATED 2026-10-10: the death-tentacle chain (drawDeathTentacleRibbon, interpolatePathKeyframes)
#include "camera/ribbon_strip_geometry.h"               // ACTIVATED 2026-10-10: its three ribbon callees
#include "stage/process_object_lists_and_wait_empty.h"  // ACTIVATED 2026-09-18. Holds the only body of processObjectListsAndWaitEmpty (0x40117C20), which st_reloadtask calls at 0x401195D4. The recorded blocker ("10 error(s), first C2733 memset_gamecore", :1877) was STALE: re-measured today it was THREE -- two C2732 and one C2371 -- all in a 20-name declaration block this file's single body never calls; retiring it left 0. Placed LAST so its own trailing `#include "stage_extras.h"` is the no-op it is everywhere else.
#include "animation/anim_control_entities.h"  // ACTIVATED 2026-09-19 to wire bgmScriptThreadEntry (0x4012CA30), the LAST unmapped thread entry. Holds the only body of processAnimControlEntities (0x4012BB78), which bgmScriptTickProc calls unconditionally as its FIRST instruction. Reached only through the DEAD gamecore.h before this. Re-ported first (13 of the 17 blocking errors were in this file); its entity array is .bss+0x4BB8 = 0x402145B8 from the relocation, not the RAM base 0 its old banner claimed.
#include "debug/camdebug_monitor_test.h"  // ACTIVATED 2026-09-19, same unit. Holds testGetCamPos (0x4010A500) and camdebug_for_monitortest (0x40107400), reached from the same fiber through envBgmAttributeDispatch. The 4 remaining errors were here; both bodies were re-ported, and the two host statics they carried (a retail camera operand, a bare-base decode) are now bound to the real imports ZeroVector and padManagerData by relocation NAME.
#include "player/weapon/arrow_projectile_update.h"  // ACTIVATED 2026-09-23. Holds the only body of arrowProjectileUpdateLoop (0x4012DAF0), re-ported from the relocations (7dade3740, ba16c82cd): 38 dropped-base literals -> 15 named DATA imports, g_listHead 0x00030FA4 -> kGcBss+0x5D24 = 0x40215724, and the state switch is the 10-entry jump table at sect8+0xC60, not an if/else -- host cases 2 and 3 were the binary's arms 7 and 2. Activates horse/vu0.h and script/geom_vu0/stage_camera_lookat_and_trail_render.h with it; both were diagnostic-cleaned by e7177f401 and neither had ever been linked. The include alone is inert -- the fiber still logs "unmapped PS2 entry 0x4012daf0" until resolve_host_thread_entry.h gets its case, which is a separate change with an inverted gate.
#include "player/weapon/arrow_setup.h"              // SCRSetupArrow1ByPlayer2 (0x4012E9F8)
#include "script/nico_sheath.h"  // ACTIVATED 2026-09-23, LAST: its callees are declared above. Holds the only body of nico_sheathScript (0x40188D40); nothing calls it, so the include emits nothing until a fiber entry is wired.
#include "script/init_script_data_system.h"  // ACTIVATED 2026-09-23 at the tail, after every callee. Re-ported from the relocations. The boss files' namespace-scope extern declaration makes the body EMIT; no emitted body calls it yet.
#include "character/character_turn_angles_and_collision.h"  // ACTIVATED 2026-09-23 with the updateScriptDataSystem group below.
#include "locomotion/fast_leg_ctrl_work.h"                  // ACTIVATED 2026-09-23, same group.
#include "camera/analyze_camera_direction_vu0.h"  // ACTIVATED 2026-09-23, same group.
#include "locomotion/slow_leg_ctrl_work.h"     // ACTIVATED 2026-09-23, same group.
#include "effects/death_tentacle.h"            // ACTIVATED 2026-09-23, same group.
#include "script/update_script_data_system.h"  // ACTIVATED 2026-09-23 at the tail, after every callee. Emits through continuous_distance_tracker_re.h:88's namespace-scope declaration.
#include "character/chara_aiaction_decision.h"  // ACTIVATED 2026-09-23 at the tail, after every callee. Holds charaAIActionDecision (0x40151058), the horse control-bypass callback nico_horseRStart installs; it emits once the charaCtrl bypass bridge maps it.
#include "horse/horse_body_expression.h"  // nico_horseBodyExpression (0x40150A00); the [rootfit-seam] handler word.
#include "boss/leo_body_expression.h"     // nico_leoBodyExpression (0x4013B3F0); a [rootfit-seam] handler word.
#include "boss/kirin_body_expression.h"   // nico_kirinBodyExpression (0x40158D58); a [rootfit-seam] handler word.
#include "script/lws_mode_start.h"  // eight RequestCharacterMotionShiftFunc words (aomcc_motionShift_exec), relocated from dead files.
#include "script/script_tasks/event_script_work_size.h"  // ACTIVATED 2026-09-25: getEventScriptObjWorkSize, nico_kimurateststart (preview 0x4010A5F8).
#include "ui/pause_map_markers.h"  // ACTIVATED 2026-09-25: drawSingleMapMarker / drawMapMarkers, the only bodies.
#include "script/linked_obj_geometry.h"  // ACTIVATED 2026-09-25: resolveLinkedObjGeometry, the only body (caller fun_401379d8_re.h:212).
#include "character/character_action_damage.h"  // ACTIVATED 2026-09-25 at the tail, after every callee: processCharacterActionDamage (0x4016D830) and dispatchEntitySubAction (0x4016D490), re-ported. Nothing calls them yet (the charctrl seam leaves 0x4016D830 unmapped), so nothing emits.
#include "player/sword_start.h"  // ACTIVATED 2026-09-26 at the tail: nico_swordstart (0x401AD470), the type-11 fiber resolveHostThreadEntry maps.
#include "player/direction_dot_products.h"  // ACTIVATED 2026-09-26: computeDirectionDotProducts (0x401ACFC0), nico_swordstart's local callee, re-ported.
#include "collision/collision_lerp.h"  // ACTIVATED 2026-09-26: the boss weak-point search cluster nico_swordstart and computeDirectionDotProducts call (0x401AB9E0..0x401ACFC0).
#include "script/projectile_direction.h"  // ACTIVATED 2026-10-02 at the tail: projectileUpdateCoroutine (0x40161FC8) re-ported, isProjectileCollisionTargetExcluded, extractProjectileDirection, waitFor5Seconds.
#include "ai/steering_params_and_pair_search.h"  // ACTIVATED 2026-10-02 with the files below: the callees of the small-kite frame body 0x401980C0.
#include "ai/approach_state_machine.h"
#include "ai/edge_hang_point_validate.h"
#include "ai/movement_steering_dispatch.h"
#include "ai/update_ai_direction_velocity.h"
#include "ai/kite_steering_direction.h"
#include "ai/ai_movement_state_update.h"
#include "math/direction_projection.h"
#include "ai/ai_velocity_rotation.h"
#include "ai/edge_hang_geometry.h"
#include "ai/kite_state_machine.h"
#include "ai/entity_state_machine.h"
#include "ai/collision_fit_quat_transform.h"
#include "ai/acceleration_vectors_update.h"
#include "ai/ai_state_velocity_handler.h"
#include "math/apply_quaternion_rotation_chain.h"
#include "ai/approach_target_bidirectional.h"
#include "gameflow/boss_flow.h"  // ACTIVATED 2026-10-09 at the tail, after every callee: st_boss_dead (0x40187C78), the DEAD_BOSS jump target; entry case in resolve_host_thread_entry.h.
#include "player/attack_power_decay.h"  // ACTIVATED 2026-10-09 at the tail: updateAttackPowerDecay (0x40137ED8), the only body.
#include "boss/boss_pre_process.h"  // ACTIVATED 2026-10-09 at the tail: SCRExecBossPreProcess (0x40138098), the only body; every boss AI loop calls it.
#include "ai/animal_work_init.h"  // ACTIVATED 2026-10-12 at the tail: initAnimalWorkObject (0x4019F908), the small-animal starts' work init.
#include "ai/small_animal_ai_params_init.h"  // ACTIVATED 2026-10-12 at the tail: initSmallAnimalAIParams (0x4019E1E0), the gecko frame's first call.
#include "character/update_character_action_state.h"  // ACTIVATED 2026-10-12 at the tail: updateCharacterActionState (0x4019E4F8).
#include "ai/entity_collision_probe.h"  // ACTIVATED 2026-10-12 at the tail: updateEntityCollisionProbe (0x4019EE60), the gecko/kame frame loop.
#include "ai/perpendicular_axis_accel.h"  // ACTIVATED 2026-10-12 at the tail: AI_UpdateWanderScatterState (0x4018D368), a bat frame-loop callee.
#include "character/character_aimain_loop.h"  // ACTIVATED 2026-10-12 at the tail: characterAIMainLoop (0x4018EAC8), the bat frame loop.
#include "ai/work_state_dispatch.h"  // ACTIVATED 2026-10-13 at the tail: workStateDispatch7 (0x401993F8), a Mino kite frame-loop callee.
#include "ai/target_direction_scalar.h"  // ACTIVATED 2026-10-13 at the tail: computeTargetDirectionScalar (0x40199900), a Mino kite frame-loop callee.
#include "wildlife/mino_kite_frame_body.h"  // ACTIVATED 2026-10-13 at the tail: minoKiteFrameBody (0x4019A648), the Mino kite frame loop.
#include "demo/demo_update.h"  // ACTIVATED 2026-10-17 at the tail: demoUpdateFrame (0x40104BF0), the only body; its caller camdebug_for_new_camera is unreached.
#include "animation/pendulum_object_transform.h"  // ACTIVATED 2026-10-17 at the tail: pendulum_test (0x40136638), setupObjectRenderTransform (0x40102CF8), the only bodies.
#include "animation/character_ikcolsearch.h"  // ACTIVATED 2026-10-17 before refine_ray_collision.h: character_ikcolsearch (0x40131B00), the only body.
#include "camera/camera_transform_chain.h"  // ACTIVATED 2026-10-17 before refine_ray_collision.h: computeCameraTransformChain (0x40132818), the only body.
#include "animation/composite_transform.h"  // ACTIVATED 2026-10-17 before refine_ray_collision.h: computeCompositeTransform (0x40131740), the only body.
#include "collision/refine_ray_collision.h"  // ACTIVATED 2026-10-17 at the tail: refineRayCollision (0x40132F78), entityPerFrameUpdate (0x401331D0), the only bodies.
#include "collision/geometry_filter_dispatch.h"  // ACTIVATED 2026-10-17 at the tail: filterGeometryAndDispatch (0x4013AB70), the only body.
#include "boss/guard_main_common.cpp"  // ACTIVATED 2026-10-17 at the tail: guardMainCommon (0x4014F110), the only body; NOT a TU, it rides the curated order like effects/fs_effect_apply.cpp.
#include "ai/ai_quaternion.h"  // ACTIVATED 2026-10-17 at the tail: adjustQuaternionZXYForLimit (0x401EE2F8), AI_GetQuaternionNodeDirTarget (0x4018A4E8), AI_SetQuaternionFromGP (0x4019FCA0), the only bodies.
#include "script/script_task_main_loop.h"  // ACTIVATED 2026-10-25 at the tail: the st_defaultAI task (defaultAITaskLoop) and execObjectWithNonTaskSwitch, the only bodies.
#include "boss/shaman.h"  // ACTIVATED 2026-10-30 at the tail: nico_shamanStart (0x40196038), nico_shamanMain (0x401958C8), the only bodies; the ending END_PLAYABLE1 shaman.
#include "debug/st_geodebug.h"  // ACTIVATED 2026-10-31 at the tail: st_geodebug (RETAIL 0x40105AD8), the only body; createDebugSubThreads' GPS-marker thread.
