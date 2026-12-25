#if 1  // leg-13 THE FLIP: 13 keyframe decoders merged; close the residue + flip.
#include "../../manager/motion/motion_sampler.h"  // the sampler leaves (REAL)
#include "../../manager/character/calc_node_interp.h"
#include "../../manager/root_dynamics/get_chara_root_dynamics_subtree.h"  // leg-14: 2 fresh-RE leaves
#include "../../manager/animation/process_animation_ik.h"
#include "../../manager/animation/anim_interp_vec3.h"
#include "../../manager/animation/anim_quat_decoders.h"  // interpAnimQuat* + decodeAnimPosQuatEvent (out-first ABI)

#include "../../manager/root_dynamics/char_root_dyn_slide_exit_check.h"  // (4b) sub-anim root-shift 0x40254208 + MotRootDyn_* globals
#include "../../manager/root_dynamics/build_node_local_matrix.h"  // buildNodeLocalMatrix (sibling 2) body + worker map/prose
#include "../../manager/root_dynamics/terrain_fit_work_dispatcher.h"  // terrainFitWorkDispatcher worker dispatcher (real body)
#include "../../manager/animation/anime_table_walker.h"  // charaGeometryStepBridge recursive geom subtree + _EffKind
#include "../../manager/root_dynamics/charnodeparent_norootdynamics.h"  // charnodeparent 0x40259518 + norootdynamics 0x402599f8
#include "../../manager/character/update_character_physics_landing.h"  // updateCharacterPhysics landing-status step
#include "../../manager/motion/motion_option_node_float_frame_direct.h"  // GetMotionOptionNodeFloatFrameDirectResource (0x402374e8)
#include "../../manager/collision/coll_vertex_points3.h"                 // collGetVertexPoints3Comp (0x40290300)
#include "../../manager/collision/collision_db_surf_boundary.h"  // GetCollisionDBSurfBoundary declaration
#include "../../manager/collision/collision_triangle_bounding_sphere.h"  // getCollisionTriangleBoundingSphere per-surf bounding-sphere cache (0x402A3BF8, faithful)
#include "../../manager/math/arbitrary_direction_inverse_matrix.h"  // fra_GetArbitraryDirectionInverseMatrix float-return (0x402AD450, faithful)
#include "../../manager/collision/coll_constraint_solver.h"  // collConstraintSolver (0x40297A78)
#include "../../manager/root_dynamics/reset_character_class_dynamics_element_alias.h"  // 8 charrootdyn/landing FUN_<addr> adapters
#include "../../manager/collision/collision_db_forward_decls.h"                      // 5 collision-DB body declarations
#include "../../manager/geometry/geometry_pointer/geometry_pointer_forward_decls.h"  // geometry-pointer / plane body declarations
#include "../../manager/collision/collision_edge_forward_decls.h"  // manager coll/edge-link forward declarations
#if 1  // edgepoint closure — GROUP A landed (hvplane/dbplane/globalverticalplane disasm-true bodies); flip to #if 0 to disable.
#include "../../manager/root_dynamics/charrootdyn_slidecollision_arena.h"
#include "../../manager/root_dynamics/charrootdyn_keep_col_hit_status_decl.h"
#include "../../manager/root_dynamics/charrootdyn_regular_col_finder_position_stage.h"
#include "../../manager/geometry/force_unparent_layout_obj.h"
#include "../../manager/collision/clip_collision_finder_callback_decls.h"
#include "../../manager/root_dynamics/charrootdyn_slidecollision_cb.h"
#include "../../manager/collision/get_collision_db.h"
#include "../../manager/collision/clip_collision_variable_xz_surface.h"
#include "../../manager/root_dynamics/charrootdyn_cyclic_collision_detect_zy_one_way.h"
#include "../../manager/root_dynamics/charrootdyn_complete_fitting_yq_x.h"
#include "../../manager/geometry/geometry_pointer/geometry_pointer_plane_fitting_decls.h"
#include "../../manager/collision/collision_edge_hv_plane.h"  // GetCollisionEdgePointerHVPlane (real 5-arg int)
#include "../../manager/collision/get_collision_db_plane.h"   // GetCollisionDBPlane (real 1-arg, returns slot)
#include "../../manager/collision/collision_edge_global_vertical_plane.h"  // GetCollisionEdgePointerGlobalVerticalPlane (real 4-arg int)
#include "../../manager/collision/accept_edge_collision_candidate.h"  // fresh-RE leaf of testCollisionIntersection
#include "../../manager/collision/test_collision_intersection.h"      // testCollisionIntersection (case-(b))
#include "../../manager/collision/test_triangle_collision.h"          // testTriangleCollisionWithBottom (case-(b))
#include "../../manager/camera/compute_camera_transform.h"            // computeCameraTransform (case-(b))
#include "../../manager/root_dynamics/edgepoint.h"                    // LAST — odr-uses the above
#if 1  // parentpointxzfit closure WIRED — flip to #if 0 to disable
// --- Bucket C: the 0x4025cxxx edge/landing/water family (aliases to already-RE'd bodies) ---
#include "../../manager/root_dynamics/charrootdyn_landing_water.h"         // getLandingSurface/getWaterStatus aliases
#include "../../manager/root_dynamics/charrootdyn_set_hcol_find_status.h"  // detectCharClimbableWall/setHColFindStatus aliases
#include "../../manager/root_dynamics/charrootdyn_slidecollision.h"   // slidecollision dispatcher
#include "../../manager/root_dynamics/charrootdyn_restoreposition.h"  // restoreposition int32 overload adapter
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/root_dynamics/charrootdyn_check_iy_plane_4d.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/root_dynamics/charrootdyn_complete_fitting_yq.h"  // charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit (VU0 transform)
#include "../../manager/root_dynamics/charrootdyn_cyclic_collision_detect_zy.h"  // charrootdyn_getCyclicCollisionDetectZY (6-arg ray-plane loop)
#include "../../manager/root_dynamics/charrootdyn_parentpointxzfitstab.h"  // charrootdyn_parentpointxzfitstab
#include "../../manager/root_dynamics/parentpointxzfit.h"                  // manager::parentpointxzfit
// edgexz: 0x40263380 stages all nine registers before jal 0x402630b0, whose t2==0 path forwards them to 0x40262258.
#if 1  // edgexz closure WIRED — flip to #if 0 to disable
#include "../../manager/root_dynamics/charrootdyn_detect_char_climbable_wall_continue.h"  // edgexz_leaf_4025c300/210 — BEFORE fun40263380
#include "../../manager/root_dynamics/edgexz_climbable_wall.h"  // edgexz_inner_handler — BEFORE repro_edgexz
#include "../../manager/root_dynamics/edgexz.h"                 // LAST — odr-uses edgexz_inner_handler
#endif                                                          // edgexz closure
#if 1                                                           // swim closure WIRED — flip to #if 0 to disable
#include "../../manager/root_dynamics/charrootdyn_get_collision_db.h"  // charrootdyn_getCollisionDB 0x40254c70 + collisionTestDispatcher forwarder
#include "../../manager/root_dynamics/swim.h"  // manager::swim 0x40266608
#if 1                                          // xz closure + capsule WIRED — flip to #if 0 to disable
#include "../../manager/collision/coll_test_sphere_capsule.h"  // collTestSphereCapsule 0x40291FE8 + collTestSphereCapsuleTree + BVH leaves
#include "../../manager/root_dynamics/check_char_edge_worker.h"  // checkCharEdgeWorker — BEFORE the adapters
#include "../../manager/collision/clip_collision_finder_with_keep_cb.h"  // ClipCollisionFinderWithKeep float overload + detectCharEdge — BEFORE the body
#include "../../manager/root_dynamics/xz.h"                                      // manager::xz 0x40267040 — LAST
#include "../../manager/root_dynamics/charrootdyn_get_plane_y_fitting_vector.h"  // charrootdyn_getPlaneYFittingVector 0x4025cc38
#if 1  // xzfit closure WIRED — flip to #if 0 to disable
#include "../../manager/root_dynamics/charrootdyn_clip_no_stop_collision_finder.h"  // charrootdyn_clipNoStopCollisionFinder 0x4025bdd8
#include "../../manager/root_dynamics/xzfit.h"                                      // manager::xzfit 0x402687c8 — LAST
#if 1  // cluster B WIRED — flip to #if 0 to disable
#include "../../manager/root_dynamics/root_fit_sibling_edge.h"
#include "../../manager/collision/check_under_variable_xz_surface.h"
#include "../../manager/collision/collision_bounds_proximity.h"
#include "../../manager/debug/debug_disp_center_collision_attribute_info.h"
#include "../../manager/effects/wind_emitter_rates.h"  // wave-6 wind evaluators 402c0730/0830/08e8 — AFTER b31 (its decls), never with workerleaves
#include "../../manager/geometry/add_layout_obj_sub_link.h"
#include "../../manager/audio/se_3d_tick.h"  // sndSepReq true 8-arg ring + sndSep* + SE voice callbacks 402d1c48/1d50/1e50
#include "../../manager/character/character_class_node_quaternion_pos.h"  // 12/13 descriptive sig-mismatch adapters
#include "../../manager/particle/boot_particle_emitter.h"                 // kickLWS fresh RE
#include "../../manager/root_dynamics/pendulum.h"  // pendulum — the LAST type-9 rootdyn worker (1383 insns)
#include "../../manager/audio/sound_3d_calc.h"     // sound3DCalc true 4-arg + judge-volume chain
#include "../../manager/animation/create_script_animation_sequence.h"
#include "../../manager/character/check_control_def.h"  // CheckControlDef 4-arg + evalCharaCtrlConditionRow row evaluator
// evalCharaCtrlConditionRow exported to the charactrl / collision-subtask TUs.
extern "C" std::int32_t ccp_evalCharaCtrlConditionRow(std::int32_t obj, std::uint8_t* cc, std::int32_t def,
                                                      std::uint32_t row) {
    return evalCharaCtrlConditionRow(obj, reinterpret_cast<::manager::CharacterClass*>(cc), def, row);
}
#include "../../manager/particle/create_and_boot_particle_geodisp.h"  // wave-8 (952fed21): the FINAL 10 — closure reaches ZERO unresolved
// Data globals the cluster-B fresh REs reference (named-global modeling):
namespace manager {
// MANAGER 0x403138dc — beyond the static image (.bss) -> zero-init.
void* seDebugTrigFunc = nullptr;
}  // namespace manager
#endif                                                            // cluster B
#endif                                                            // xzfit closure
#endif                                                            // xz closure + capsule
#endif                                                            // swim closure
#endif                                                            // parentpointxzfit closure
#endif                                                            // edgepoint closure
#include "../../manager/collision/check_legal_collision_gp.h"     // 7 collision/geo-pointer adapters
#include "../../manager/motion/motion_version_forward_decls.h"    // motion-resource accessor declarations
#include "../../manager/root_dynamics/get_chara_root_dynamics.h"  // root-dynamics + landing-status (3 resolved)
#include "../../manager/collision/clip_collision_direct_callback_one_obj.h"  // ClipCollisionDirectCallBackOneObj + charrootdyn_HslidecollisionCB
#include "../../manager/character/add_character_class_option_node_sub_geometries.h"  // AddCharacterClassOptionNodeSubGeometry + AddCharacterClassOptionNodeSubGeometries (fresh RE)
#include "../../manager/animation/calc_node_quaternion_with_ik.h"  // CalcNodeQuaternionWithIK + keyframe leaves (deep RE)
#include "../../manager/collision/collision_multi_dep_surf_boundary.h"  // 957-insn swept-volume collision finder
#include "../../manager/collision/clip_collision_db.h"                  // ClipCollisionDB + transformCollisionPoint
#include "../../manager/collision/segment_geometry_intersection_decl.h"  // collConstraintSolver + testSegmentGeometryIntersection
#include "../../manager/animation/skel_bone_hierarchy_transform.h"  // skelBoneHierarchyTransform
#include "../../manager/root_dynamics/root_dynamics_force_emit.h"  // GetWindVector/GetPlaneFittingPoint/interpCharacterMotionQuat force-emit
#include "chara_geometry_step_decls.h"
#include "../../manager/motion/get_motion_nb_option_nodes.h"
#include "../../manager/character/call_object_callback.h"

// --- linkage/signature bridges: subtree-demanded symbol -> lane body ---------

// extern "C" updateCharacterPhysics: uniform trampoline; the callee reads only f13/f14 (prologue mov.s f20,f13 / f21,f14), so f12/f15 drop.
extern "C" void updateCharacterPhysics(std::int32_t obj, std::int32_t rootOffset, std::int32_t rootDynMove,
                                       std::int32_t useCollFinder, std::int32_t windFlag, std::int32_t withMotion,
                                       float /*f12*/, float deltaTime, float invDeltaTime,
                                       float /*f15*/) {  // 0x40258158
    (void)::manager::updateCharacterPhysics(obj, rootOffset, rootDynMove, useCollFinder, windFlag, withMotion,
                                            /*f13_dt*/ deltaTime, /*f14_invdt*/ invDeltaTime);
}

// charnodeparent: uniform trampoline to the collision_handlers body; f15 unused.
extern "C" void charnodeparent(std::int32_t obj, std::int32_t rootOffset, std::int32_t rootDynMove,
                               std::int32_t useCollFinder, std::int32_t windFlag, std::int32_t withMotion,
                               float interpRatio, float deltaTime, float invDeltaTime, float /*f15*/) {  // 0x40259518
    ::manager::collision_handlers::charnodeparent(obj, rootOffset, rootDynMove, useCollFinder, windFlag, withMotion,
                                                  interpRatio, deltaTime, invDeltaTime);
}

// ---------------------------------------------------------------------------
// LS_/RH_/CH_ callee adapters: cast the lanes' int32 ABI to the canonical pointer-typed FUN_<addr> bodies.
extern "C" {
// canonical decls used below (the int32 handles are PS2 addresses; cast to the host
// 1:1 pointer).  Forward-declared with the exact project ABI.
std::int64_t CheckUnderVariableXZSurface(std::uint8_t*, const std::uint8_t*, const std::uint8_t*, const std::uint8_t*);
}

// --- last-mile forwarders: each targets an emitted body; no new logic ---

// --- AW_ adapters (anime_table_walker.h): only callees whose project body maps cleanly ---
namespace manager {
void GetGeometryPointerPosition(float*, ::manager::GeometryPointer*);  // geometry_pointer.h:52 (inline)
void GetControlCheckStatusFromGP(int32_t*, int32_t);                   // (inline)
}
extern "C" {}  // extern "C"

// ============================================================================
// The GetObjectAnimationFloatFrame decoders (jump table 0x403171e0) are defined under their un_
// names in anim_quat_decoders.h; interpAnimQuatSmallFrames in anim_interp_vec3.h.

#endif  // leg-11 FLIP probe (23-symbol closure measured) -> reverted to #if 0
