#pragma once
#include "../motion/anim_obj_def_struct.h"  // ../motion/motion_matrix_walk.h, included in namespace manager
#include "../motion/motion_ik_struct.h"     // ../motion/motion_matrix_walk.h, included in namespace manager
#include "layout_collision_work_struct.h"   // ../motion/motion_matrix_walk.h, included in namespace manager
#include "collision_point_struct.h"         // make_collision_point_info.h, included in namespace manager
#include "col_obj_def_struct.h"             // entry_object_manager_collision_group.h, included in namespace manager
#include "../animation/object_animation_frame_struct.h"  // ../animation/inter_p_or_object_animation.h, included in namespace manager
#include "../../gamecore/camera/lws_anime_mode_base_struct.h"  // ../animation/predict_motion_orient.h, included in namespace manager
#include "../../gamecore/script/scr_mode_status_struct.h"  // ../animation/predict_motion_orient.h, included in namespace manager
#include "../render/gl_state_struct.h"                     // ../math/plane_vector_math.h, included in namespace manager
#include "../camera/camera_context_struct.h"               // ../math/plane_vector_math.h, included in namespace manager
#include "../geometry/layout_class_struct.h"
#include "../camera/camera_obj_struct.h"
#include "../character/script_class_header_struct.h"  // ../nico/script_obj_init.h, included in namespace manager
#include "../lighting/light_col_man_struct.h"
#include "../tex/nto_header_struct.h"            // ../tex/texture_clut_record.h, included in namespace manager
#include "../particle/particle_effect_struct.h"  // ../geometry/create_geo_disp_obj.h, included in namespace manager
#include "../lighting/fog_col_man_struct.h"      // ../geometry/create_geo_disp_obj.h, included in namespace manager
#include "../lighting/ambient_light_struct.h"  // ../animation/gaze_add_channel_def_init.h, included in namespace manager
#include "../geometry/geometry_pointer/cloth_work_struct.h"  // copy_collision_db_data.h, included in namespace manager
#include "../sprite/sprite_menu_layer_struct.h"              // copy_collision_db_data.h, included in namespace manager
#include "../geometry/script_obj_def_struct.h"  // ../geometry/create_geo_disp_obj.h, included in namespace manager
#include "../model/sub_link_class_struct.h"     // collision_and_character/character.h, included in namespace manager
#include "../geometry/object_manager_resource_info_struct.h"  // view_interval_clip.h, included in namespace manager
#include "../character/script_class_struct.h"  // ../motion/motion_matrix_walk.h, included in namespace manager
#include "../model/mesh_work_struct.h"  // ../motion/motion_root_dir_info_float_frame.h, included in namespace manager
#include "../asset/cloth_owner_backend.h"        // the same
#include "../motion/blend_motion_def_struct.h"   // ../motion/motion_blend_select.h, included in namespace manager
#include "../animation/skel_focus_def_struct.h"  // ../animation/animation_class.h, included in namespace manager
#include "collision_finder_hit_struct.h"  // ../root_dynamics/charrootdyn_keep_col_hit_status.h, included in namespace manager
#include "../geometry/camera_target_params_struct.h"  // ../geometry/layout_obj_collision_init.h, included in namespace manager
#include "../demo/lws_demo_orient_manager_obj_struct.h"  // ../geometry/create_layout_obj_variants.h, included in a namespace
#include "../demo/demo_orient_info_struct.h"  // ../geometry/create_layout_obj_variants.h, included in a namespace
#include "damage_def_struct.h"                // clip_finder_variable_keep.h, included in a namespace
#include "damage_letter_rec_struct.h"         // clip_finder_variable_keep.h, included in a namespace
#include "../animation/script_animation_sequence_rec_struct.h"  // ../animation/script_animation.h, included in a namespace
#include "../geometry/skel_obj_def_struct.h"  // ../animation/script_animation.h, included in a namespace
#include "../nico/script_lws_orient_definfo_struct.h"  // ../nico/delete_script_lws_orient_obj_sub_objects.h, included in a namespace
#include "../animation/script_lwsorient_obj_def_struct.h"  // ../geometry/geometry_update_dispatcher.h, included in a namespace
#include "../util/two_way_link_struct.h"                   // ../util/two_way_link_ops.h, included in a namespace
#include "collision_edge_link_db_struct.h"
#include "../character/motion_jump_speed_limit_struct.h"  // collision_and_character/character.h, included in namespace manager
#include "../render/in_water_wave_cell_struct.h"  // ../root_dynamics/fittingwithrot.h, included in namespace manager
#include "../animation/mot_sync_def_struct.h"  // ../animation/animation_slot_blend.h, included in a namespace                 // collision_edge_intersection.h, included in a namespace

#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/math/quat.h"
#include "../debug/debug_draw_backend.h"
#include "../debug/debug_line_object.h"
#include "../sprite/sprite.h"
#include "../sprite/sprite_backend.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

#ifndef SHEET_LIST_STATE_DEFINED
#define SHEET_LIST_STATE_DEFINED
namespace sheetListState {
inline int32_t& segLoadListHead =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segLoadListHead));
inline int32_t& segInitListHead =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segInitListHead));
inline int32_t& segInitListTail =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segInitListTail));
inline int32_t& waitSemaphore =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::waitSemaphore));
}
#endif  // SHEET_LIST_STATE_DEFINED

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

namespace gamecore {
void* resolveHostThreadEntry(void* entry);
}

#include "../../kernel/isys/isys_module_obj_struct.h"  // geometry/layout_obj_collision_init.h, included in namespace manager
namespace manager {
inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
}  // 0x402AC8C8

namespace manager {

// GetMotionMatrix (0x402333E8) — int32_t overload
// Declared here so calcBaseGeo / CalcCharacterClassBaseGeo can call it.
void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos, uint8_t* rot);

// GetMotionStretchRatio (0x40235020)
// Declared here for InitAnimationClass variant.
float GetMotionStretchRatio(int32_t motionPtr);

// Collision resource attribute
void ChangeLayoutObjCollisionResourceAttribute(int64_t obj, int64_t p2, int64_t p3, int64_t p4, int64_t p5, int64_t p6,
                                               int64_t p7);
void ChangeCollisionResourceAttribute(int32_t collData, uint64_t mask1, uint64_t match1, uint64_t mask2,
                                      uint64_t match2, uint64_t clearMask, uint64_t setMask);
inline void SetLayoutObjCollisionEnableFlag(int32_t obj, int flag);

// Collision finder / edge link
void ReleaseCollisionEdgeLinkDB(int* dbPtr);
int64_t FlushLayoutObj(int32_t obj);
void FlushJudgeVolumeObj(int32_t obj);
void FlushModifiedManagerCB(int32_t* cb, uintptr_t callback_data, void (*callback)(uintptr_t, uint32_t));

int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);

int64_t ClipCollisionDirectCallBackObjAry(int32_t* out, float* pos, float* ray, int32_t* objAry, int32_t objCount,
                                          int32_t (*filterCb)(void*, void*),
                                          int32_t (*preCb)(void*, void*, void*, void*, float),
                                          int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                          void* userArg);

int64_t ClipCollisionDirectCallBackObjAryDoubleSide(int32_t* out, float* pos, float* ray, int32_t* objAry,
                                                    int32_t objCount, int32_t dbConfig,
                                                    int32_t (*filterCb)(void*, void*),
                                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                                    int32_t (*sweepCb)(void*, void*, void*),
                                                    int32_t (*recCb)(void*, void*), void* userArg);

int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params, int32_t dbConfig,
                                              int32_t (*filterCb)(void*, void*),
                                              int32_t (*preCb)(void*, void*, void*, void*, float),
                                              int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                              void* userArg);

// LWS orient / script work size (game_util.h / collision.h)
int GetLwsOrientWorkSize(uintptr_t orientDefAddr);
inline int GetScriptObjWorkSize(void* obj);  // 0x40280158, nico/exec_script.h

void isysAddGroupWithLinkParam(int32_t obj, int32_t groupId, int32_t p3, int32_t p4);

// Lighting
int32_t GetLightColMan();

// Render context / buffer management
inline MeshWork* GetMeshClass(int32_t objPtr);  // effects/wind_emitter_dynamic_cast.h
inline int32_t modelGetDlLayerIndex(int32_t modelPtr, int32_t surfaceIndex,
                                    int32_t isTransparent);           // 0x4021D2A8
inline void modelSetSurface(int32_t modelPtr, int32_t surfaceIndex);  // 0x4021D180
void meshDisp(int renderCtx);
inline void meshFlip(int meshObj);  // 0x4021E568

// Geometry / animation helpers
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);
struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float p1, float p2, ::manager::ObjectAnimationFrame* p3,
                                      const ::manager::AnimObjResource* p4, int p5);
void ExecChildGroupManagerObj(int32_t obj, void (*callback)(int32_t));
void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* wind);
int32_t GetClothDynamics(int32_t objHandle, float dt, float p2, int p3, int p4);

// Misc helpers (defined in sibling TU headers)
extern int32_t g_CollisionManager;
void flushScriptObj(std::uint8_t* scriptObj);                // 0x4027FFE0
int32_t delete_object_animation_camera_region(int32_t obj);  // MANAGER 0x402DC750

// charrootdyn_* PS2-name aliases — defined later in this file at the
// "collision flag setter/getter" section; forward-declared here so callers
// above that section (e.g. FlushCharacterObj) can find them.
void charrootdyn_resetHColFindFlag(uint8_t* charClass);
void charrootdyn_resetVColFindFlag(::manager::CharacterClass* charClass);
void charrootdyn_resetVColEdgeFindFlag(::manager::CharacterClass* charClass);
void charrootdyn_resetChainFindStatus(uint8_t* charClass);
void charrootdyn_resetkeepcolhitstatus(::manager::CharacterClass* charClass);

// collGetVertexPoints3Full — get vertex points from collision mesh
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);

void convert_from_quater_to_rotXYZ_direct_motion_ik_base(float* rotXYZ, const float* quat, int mode);
void convert_from_rotXYZ_to_quater_direct_motion_ik_base(float* quat, const float* rotXYZ, int mode);

uint32_t getBlendLastMotion(const uint32_t* blendRef);

// RelocateCollisionWork — lay out internal arrays in collision work buffer
void RelocateCollisionWork(int32_t workBuf, int32_t params);

// ClipCollisionFinderCallBack (0x402A09F0)
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);

// Layout object work size helpers (geometry/init TU)
inline int32_t GetLayoutObjWorkSize(int32_t params);  // 0x4026F428

void initScriptObj(uint8_t* obj, int* scriptDef, uint32_t partition);
void InitDamageClass(void* damageClassPtr);

// motrootdyn_startparentpointxzfit_internal (defined later or in sibling TU)
void motrootdyn_startparentpointxzfit_internal(int32_t obj_id, const float* target_pos);

// charrootdyn helpers used in motrootdyn functions
// 0x4025d490 — int32_t, not void: v0 is
// getAverageNormal's result (400ad5f4), and MSVC mangles the return type.
int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t* ptr1, ::manager::GeometryPointer* layoutPtr,
                                                                 float f20a, float f20b, uint8_t* stateData,
                                                                 uint8_t* ptr1b, uint8_t* stackBuf);
void charrootdyn_getLocalYGlobalXZOffsetFromParentGP(uint8_t* colBuffer, uint8_t* p2, uint8_t* ptr1, uint8_t* ptr2,
                                                     ::manager::GeometryPointer* layoutPtr);

// CopyCollisionDBData — copies collision DB record

int32_t* charrootdyn_findLocalYGeometryPoint(uint8_t* outBuf, uint8_t* quatData, uint8_t* posData, uint8_t* collisionDB,
                                             float rayDepth);

// GLState / getGLState — defined in render/gl.h (included transitively below)

int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);
std::int32_t ClipCollisionDB(std::uint8_t* outResult, const float* pointA, const float* pointB,
                             std::int32_t* surfaceRef);  // 0x40296C58
uint8_t* GetCollisionDBPlane(uint8_t* collResult);
void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult);

// Intersection / solver helpers
uint64_t testSegmentGeometryIntersection(float margin, int32_t* outHit, int32_t* outPlane, const float* segStart,
                                         const float* segEnd, uint64_t surface);
inline uint32_t collConstraintSolver(float scale, uint32_t* out, uint32_t* outPlane, const float* segStart,
                                     uint32_t* state, uint64_t surface);
inline uint32_t collConstraintSolver4D(float scale, uint32_t* out, uint32_t* outPlane, const float* point,
                                       const float* startPos, const uint32_t* state, const int32_t* entry);

inline int32_t transformCollisionPoint(float* outPoint, const int32_t* entry, const float* refParam,
                                       int32_t useCurrent);

// rayPolygonIntersect — ray-polygon intersection test
int rayPolygonIntersect(uint8_t* outHit, const float* point0, const float* point1, int objId);

inline void UpdateGameLight(::manager::GameLightClass* gl, const uint8_t* animData);

// calculateSkeletonBufferSize (0x4026D440): body in game_util/region.h, which lands later in
// every TU; a namespace-scope declaration is required ahead of the callers.
inline int32_t calculateSkeletonBufferSize(int32_t createParam);

// Camera object helpers (camera_context.h)
inline ::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* objPtr);  // 0x402DB950
::manager::LayoutClass* get_camera_obj_layout_class(::manager::CameraObj* cameraObj);

// ISys sub-thread / group init (KERNEL)
void isysInitGroup(void* groupPtr);

// Edit work size helper
int32_t getEditWorkSize(int32_t editWorkDef);

// GetLayoutDispObjGroup — returns current layout dispatch object group handle
void* GetLayoutDispObjGroup();

// InitLayoutObj, InitAliasLayoutObj, GetClothWorkSize — needed by CreateLayoutObj et al.
int InitLayoutObj(int32_t obj, int32_t params);
// initLayoutCollisionWork (0x4026daa8) — the InitLayoutObj tail-call wrapper (cloth-env alloc/init,
// motrootdyn_common_setup, disp-class build, InitClothWork). Extracted standalone from the
// former inline in InitLayoutObj so the type-96 alias chain (InitAliasLayoutObj) can reach it.
void initLayoutCollisionWork(int32_t obj, int32_t params, int applyGeometryPointer);
int32_t InitAliasLayoutObj(int64_t obj, int64_t params, int64_t alias);
inline int32_t GetClothWorkSize(const void* clothDefRaw);
// InitClothWork (0x402B2818) — cloth CREATE entry the initLayoutCollisionWork tail jals; defined
// inline in geometry/geometry_pointer.h (later in every TU that draws). Needed by the
// InitLayoutObj cloth tail below.
int32_t InitClothWork(int32_t allocator, int32_t obj, int32_t clothCfg);

// ModelDispGetWorkSize — returns model dispatcher work size (0x2c3, ignores param)
inline int32_t ModelDispGetWorkSize(int32_t modelData);

// GetCollisionEdgePointerOtherSideCollisionEdge — finds the other-side collision edge
int32_t GetCollisionEdgePointerOtherSideCollisionEdge(int32_t* out, const int32_t* edgeInfo);

// iosMallocAlign is a KERNEL import, NOT a MANAGER symbol: MANAGER.XFF carries R_MIPS_26 sym
// 'iosMallocAlign' sym.addr=0x00003848 sect=0.  Call ::kernel::iosMallocAlign(Partition,size_t,size_t).

// SetCharacterObjDemoCutFinishFlag — sets demo cut finish flag on character object
void SetCharacterObjDemoCutFinishFlag(int32_t obj, int32_t flag);

int32_t processAnimationIK(uint8_t* base, float f12, float f13);

int32_t GetMotionOptionNodePhysicalId(int32_t motionData, uint8_t nodeIndex);

// GetMotionNodeBaseQuaternion — extracts base quaternion for a motion node
void GetMotionNodeBaseQuaternion(float* outQuat, const uint8_t* motData, const float* quatBuf, int32_t nodeIdx);

// initSubsystemNames (MANAGER 0x40215988).  ZERO arguments: 0x4006598C `daddu a0,zero,zero` and
// 0x400659A0 `addiu a1,s3,-2480` both WRITE their register before any read.
void initSubsystemNames();

#include "../animation/inter_p_or_object_animation.h"

// TU restructure: bodies split into 15 files (included in original order).
#include "collision_and_character/character.h"
#include "init_view_interval_clip.h"
#include "../nico/is_non_isys_obj_type_res.h"
#include "../demo/is_lws_orient_root_node.h"
#include "../camera/camera_matrix_offset.h"
#include "../math/setv3f.h"
#include "check_collision_finder_exist_data.h"
#include "collision_object_not_equal.h"
#include "constructor_collision_object_judge_callback_data.h"
#include "copy_collision_edge_pointer.h"
#include "../geometry/geometry_pointer/get_geometry_pointer_object_parent_node_id.h"
#include "../animation/copy_script_animation_wind_param.h"
#include "../sprite/delete_script_sprite_obj.h"
#include "../nico/delete_script_lws_orient_obj_sub_objects.h"
#include "delete_coll_man.h"
#include "../lighting/delete_global_light_decl.h"
#include "../character/enable_character_obj_add_parent_velocity.h"
#include "entry_object_manager_collision_group.h"
#include "../util/init_sub_link_obj.h"
#include "../character/flush_character_obj.h"
#include "collision_work.h"
#include "../root_dynamics/charrootdyn_col_find_status.h"
#include "../character/character_class_motion_request_flags.h"
#include "../character/character_obj_config.h"
#include "../animation/init_animation_class_with_frame.h"
#include "damage_class_init.h"
#include "../character/character_class_reset.h"
#include "../character/character_obj_collision_proc_flag.h"
#include "../geometry/geometry_pointer/geometry_pointer_global_state.h"
#include "../animation/gaze_add_channel_def_init.h"
#include "make_collision_point_info.h"
#include "../sprite/sprite_menu_getters.h"
#include "../sprite/sprite_menu_setters.h"
#include "../nico/script_obj_callbacks.h"
#include "../animation/predict_motion_orient.h"
#include "../asset/sheet_id_to_name.h"
#include "collision_vertex_point.h"
#include "collision_work_size.h"
#include "../motion/motion_matrix_walk.h"
#include "../geometry/layout_obj_collision_init.h"
#include "../video/sce_mpeg_alalc_alloc.h"
#include "../root_dynamics/charrootdyn_keep_col_hit_status.h"
#include "../root_dynamics/fittingwithrot.h"
#include "../video/stream_file_state.h"
#include "object_group_registration.h"
#include "../character/exec_chara_geometry_passes.h"
#include "collision_and_character/character_collision.h"
#include "../debug/collision_debug_graph_mode.h"
#include "../root_dynamics/charrootdyn_regular_col_finder_position.h"
#include "../geometry/create_geo_disp_obj.h"
#include "copy_collision_db_data.h"
#include "../nico/script_obj_init.h"
#include "collision_db_edge_vertex.h"
#include "../math/exchange_lw_quaternion.h"
#include "../model/mesh_create_instance_copy.h"
#include "../lighting/force_del_global_ligh_obj.h"
#include "../camera/init_camera_region_manager.h"
#include "collision_and_character/collision_plane.h"
#include "collision_and_character/clip_collision.h"
#include "../motion/motion_root_dir_info_float_frame.h"
