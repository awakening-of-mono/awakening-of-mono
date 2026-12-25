#pragma once
#include "manager_cells_scalar.h"
#include <cstdint>
#include <cstddef>
#include "../kernel/kernel_decls.h"
#include "render/graph_env_struct.h"
#include "animation/script_animation_info_struct.h"
#include "model/sub_link_class_struct.h"
#include "sprite/sprite_class_struct.h"

// ---- types used below, declared at the scope they really live at ----
struct SortEntry;  // ::SortEntry - global scope

void changeFogParam();             // manager/sprite/sprite_object.h:1075
void glVertex4fv(const float* v);  // manager/render/gl.h:1103
// ============================================================================
// namespace manager (187)
// ============================================================================
namespace manager {

using vu0::vec4f;

// ---- These 13 are `manager::`, not global scope: each body sits in a header
// included from inside `namespace manager`. ----
int32_t CheckCollisionFinderExistData(const int32_t* finder, int32_t startIdx,
                                      uint32_t target);  // manager/collision/check_collision_finder_exist_data.h
struct MotionIkBase;
int32_t get_type_parameter_segment_motion_ik_base(
    ::manager::MotionIkBase* ikBasePtr);  // manager/root_dynamics/fittingwithrot.h:619
int32_t GetGeometryPointerObjectParentNodeId(
    ::manager::GeometryPointer*
        geoPtr);  // manager/geometry/geometry_pointer/get_geometry_pointer_object_parent_node_id.h
int32_t GetSizeOfModifiedManagerWork(int32_t count);  // manager/collision/modified_manager_flush.h:77
int32_t
CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo,
                                     const float* position);  // 0x4026B8A8, manager/collision/judge_volume_info.h:164
void constructor_camera_region(int32_t* region);              // manager/camera/camera_reset_sw.h:79
void FlushCharacterObj(uint8_t* obj);                         // manager/character/flush_character_obj.h
void InitSubLinkObj(int32_t obj, uint32_t deleteFuncPtr, uint32_t setupFunc,
                    int64_t param4);  // manager/util/init_sub_link_obj.h

void motrootdyn_startparentpointxzfit(int32_t obj_id, uint8_t* charClass,
                                      const float* target_pos);  // manager/root_dynamics/fittingwithrot.h:829
void motrootdyn_startxzfit_from_pendulum(int32_t obj,
                                         uint8_t* charClass);  // manager/root_dynamics/fittingwithrot.h:933
void scriptIntrDeleteJump(uint8_t* obj, uint8_t* param2);      // manager/nico/script_intr_delete_jump.h

int32_t _sceMpegAlalcAlloc(int32_t mpegCtx, int32_t allocCtx, int32_t size,
                           int32_t align);        // manager/video/sce_mpeg_alalc_alloc.h:5
int32_t _sceMpegAlalcReset(int32_t allocCtx);     // manager/video/sce_mpeg_decoder_api.h:124
void _sceMpegAlalcSetDynamic(int32_t allocCtx);   // manager/video/sce_mpeg_decoder_api.h:110
int _sceMpegDefaultRestartDMA(uint8_t* obj);      // manager/video/mpeg_backend.h:541
int32_t _sceMpegDefaultStopDMA(int32_t mpegObj);  // manager/video/mpeg_backend.h -- returns
                                                  // 1 (40137830 addiu v0,zero,1), not void
int64_t _sceMpegDispatchMpegCallback(int32_t mpegCtx,
                                     int32_t* callbackTable);  // manager/video/sce_mpeg_decoder_api.h:69
int32_t _sceMpegDispatchMpegCbNodata(int32_t mpegCtx);         // manager/video/sce_mpeg_alalc_alloc.h:32
int64_t _sceMpegNextHeader(int32_t* decoderState);             // manager/video/mpeg_backend.h:557
void audioDecReset(int32_t* decoderState);                     // manager/ai/point_data.h:69
int32_t* charrootdyn_checkIYplane3D(float* out, int32_t charObj, float offsetZ,
                                    float offsetX);  // manager/root_dynamics/charrootdyn_parent_hcol_gp.h:708
int32_t* charrootdyn_checkZplane(uint8_t* arg0, ::manager::CharacterClass* charClass,
                                 float liftHeight);  // manager/root_dynamics/charrootdyn_parent_hcol_gp.h:361
void charrootdyn_getCompleteFittingYQFromYDir(
    float* out, const void* unused,
    const float* ydir);  // manager/root_dynamics/charrootdyn_find_geometry_point.h:609
void charrootdyn_getForceNoLimitMode(uint32_t* result,
                                     uint8_t* charClass);  // manager/root_dynamics/charrootdyn_parent_hcol_gp.h:1096
void ClipLayoutObjModel(int32_t layoutObj);                // manager/model/layout_obj_model.h:11
void computeDirectionAngles(float* outAngleXZ, float* outAngleYZ,
                            const float* dirVector);          // manager/math/move_vector_on_wv.h:629
void CopyMultiMatrix(char* dst, const char* src, int count);  // manager/geometry/geometry_pointer/direction_matrix.h:5
void* CreateAliasLayoutObj(void* partition, int32_t extra, int64_t params,
                           int64_t alias);  // manager/geometry/create_layout_obj_variants.h:44
void* CreateAmbientLightObj(int allocator, int dataSize,
                            const uint32_t* params);  // manager/game_util/interp_cntrl.h:1061
uint64_t CreateAnimationDefObj(uint64_t partition, int32_t extraDataSize,
                               int32_t* animObjDef);  // manager/animation/script_animation.h:790
void CreateFogColMan(int64_t partition);              // manager/geometry/create_layout_obj_variants.h:402
void* CreateLayoutObj(void* partition, int extraDataSize,
                      void* createParam);  // manager/geometry/create_geo_disp_obj.h:98
int32_t CreateLayoutObjVU0Secure(int32_t partition, int32_t extraSize,
                                 int32_t params);  // manager/geometry/create_layout_obj_variants.h:243
void* CreateScriptLayoutObj(int32_t groupId, int32_t extraSize,
                            int32_t defPtr);                            // manager/geometry/script_layout.h:257
void* CreateSortList(int32_t size, int32_t param, float divisor);       // manager/geometry/sort_list.h:84
int32_t DeleteAllTwoWayLink(uint8_t* head, void (*callback)(int32_t));  // manager/util/two_way_link.h:79
void DeleteSortList(uint8_t** obj);                                     // manager/geometry/sort_list.h:122
void delLoadObjEditWork(int32_t, int32_t, void* editWork);              // manager/model/init_load_obj_edit_work.h:29
bool EE_MixBufClear();                                                  // manager/video/movie_init.h:127
void EntryCollisionFinder(int32_t* finder, int32_t objHandle,
                          int32_t param3);  // manager/collision/object_group_registration.h:92
void ExchangeLWQuaternion(uint8_t* output,
                          const uint8_t* quatInput);            // manager/math/exchange_lw_quaternion.h
void ExecLwsDemoOrientManagerObj(float deltaTime, int objPtr);  // manager/demo/lws_demo_orient_manager_obj.h
void FlushJudgeVolumeObjImmediate(int32_t obj);                 // manager/collision/judge_volume_class.h:315
void flushScriptObj(uint8_t* scriptObj);                        // manager/nico/script_obj_init.h:279
int32_t ForceAcceptMotion(float dt, uint8_t* cc, int32_t res);  // manager/root_dynamics/motrootdyn_startmotionfall.h
void free_particle_segment(void* segmentPtr);                   // manager/particle/particle.h:375
void free_wind_segment(int32_t* windData);                      // manager/effects/wind_emitter.h:188
uint8_t* get_camera_direction(uint8_t* cameraObj);              // manager/camera/camera_context.h:190
int32_t get_camera_lws_animation_param(uint8_t* param);         // manager/camera/camera_lws_animation.h:126
uint64_t get_particle_effect_id_from_sheet(uint64_t sheetId);   // manager/particle/particle.h:64
int32_t get_region_type_camera_region(int32_t* ptr);            // manager/game_util/region.h:858
int32_t get_screen_height(const int32_t* screenParams);         // manager/camera/clip_screen.h:324
int32_t get_screen_width(const int32_t* screenParams);          // manager/camera/clip_screen.h:317
struct SParticleSheetData;
int32_t get_sub_particle_effect_lod_from_sheet(SParticleSheetData* particleEffect);  // particle/particle_effect.h
void* get_top_particle_effect_from_lod(uint8_t* particleLod);           // manager/particle/particle_effect.h:120
uint32_t* get_wind_effect_data(int32_t sheetRef, uint32_t effectName);  // manager/effects/anim_binding_table.h:39
int32_t get_wind_effect_data_direct(int32_t index);                     // manager/effects/wind_emitter.h:252
int32_t GetAliasLayoutObjWorkSize(void* objPtr);                        // manager/geometry/get_layout_root_matrix.h:51
void* getAnimObjResource(uint32_t* chainPtr);           // manager/motion/motion_direct_resource_frame.h:19
uint32_t getBlendBaseMotion(const uint32_t* blendRef);  // manager/motion/motion_blend_select.h:13
int32_t GetCalcNumObjWorkSize(int32_t numBones, int32_t motionCount, int32_t ikCount, int32_t collParam,
                              int32_t wideMotion);  // manager/asset/sheet_id_to_name.h
void GetCenterPositionOfJudgeVolumeInfo(float* outPos,
                                        const float* volInfo);  // manager/collision/judge_volume_class.h:218
void* getChildGoalPointIdxArray(void* param1, int32_t index);   // manager/ai/point_data.h:354
int32_t GetClothWorkSize(const void* clothDefRaw);  // manager/geometry/geometry_pointer/cloth_dynamics.h:578
void GetCollisionDBAttribute(int32_t* outAttr,
                             const int32_t* collResult);  // manager/collision/clip_finder/slide_collision_finder.h:1032
void GetCollisionDBEdgeVertexPoint(uint32_t* outPair, uint32_t* edgePtr,
                                   int vertexIdx);  // manager/collision/collision_db_edge_vertex.h:172
void GetCollisionDBEdgeVertexPoint3(uint32_t* output, uint32_t* param2,
                                    int param3);  // manager/collision/collision_finder_edge_link.h:1005
int32_t GetCollisionDBNext3(int32_t* out, const int32_t* collResult);  // manager/collision/collision_edge.h:651
// (omitted from shared surface — uses a local typedef; declared in its home file)
void GetCollisionDBOriginQuatPos(
    float* out,
    const int32_t* collResult);  // manager/collision/clip_finder/slide_collision_finder.h:911
void GetCollisionDBPositionWithST(float* out, const int32_t* collResult, float s,
                                  float t);  // manager/collision/clip_finder/slide_collision_finder.h:716
void GetCollisionDBQuaternion(float* out,
                              const int32_t* collResult);  // manager/collision/clip_finder/slide_collision_finder.h:868
int32_t
GetCollisionDBVectorPlane(float* outEdge1, float* outEdge2,
                          const int32_t* collResult);  // manager/collision/clip_finder/slide_collision_finder.h:944
void GetCollisionEdgeHangQuaternion(float* out, const int32_t* edgeInfo,
                                    int32_t flipSide);  // manager/collision/collision_edge.h:321
int64_t GetCollisionEdgeLinkDBVWallFinder(int32_t finder,
                                          int32_t* edgeInfo);  // manager/collision/collision_finder_edge_link.h:241
void GetCollisionEdgePointerVertexPoint3(uint32_t* outTri,
                                         uint32_t* edgePtr);  // manager/collision/collision_db_edge_vertex.h:124
void GetCollisionEdgePositionWithS(float* outPos, const int32_t* edgeInfo,
                                   float s);  // manager/collision/clip_finder/clip_collision_finder_with_keep.h:327
int GetCollisionResource(int collClassPtr);   // manager/collision/clip_finder/clip_collision_finder_with_keep.h:867
int32_t GetDamagerClassDamageSheetType(uint8_t* damagerClass);  // manager/collision/init_secure_parent.h:40
struct PathData;
void* getDeadDataHeader(PathData* param);  // manager/ai/point_data.h:409
void GetGeometryPointerScale(
    float* outScale,
    const ::manager::GeometryPointer* geomPtr);  // manager/geometry/geometry_pointer/yrot_limit_quaternion.h:8
void GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion(
    uint8_t* output,
    const ::manager::GeometryPointer*
        input);  // manager/root_dynamics/charrootdyn_regular_col_finder_position.h:152  (was :109 -- mid-body of charrootdyn_getRegularColFinderPosition, :34-114)
void GetGeometryPointerSurfaceZTopYPlaneCoordQuaternion(
    float* out, ::manager::GeometryPointer* geo);  // manager/geometry/geometry_pointer/geometry_pointer_position.h:564
void* getGoalDataHeader(PathData* param);          // manager/ai/point_data.h:326
inline void GetInitialInverseMatrix(int32_t outMatrices,
                                    int32_t skeleton);    // manager/animation/pqs_anim_frame.h:63
void* getInterestPointData(void* param1, int32_t index);  // manager/ai/point_data.h:387
int32_t GetJudgeVolumeClass(int32_t obj);                 // manager/collision/get_judge_volume_class.h:30
void* getLayoutDataHeader(PathData* param);               // manager/ai/point_data.h:423
// 0x4027e110 (preview): returns *(0x403106b0) + 0x10; void* matches the definition (an `int` spelling is C2371).
void* GetLayoutDispObjGroup();  // manager/collision/view_interval_clip.h:368
// 0x4027e100 (preview): returns *(0x403106b0) + 0x0c.
void* GetLayoutObjGroup();                                    // manager/collision/view_interval_clip.h:337
int GetLayoutObjNum();                                        // manager/geometry/layout_obj_count.h:4
void GetLayoutRootMatrix(float* out, int32_t lc);             // manager/geometry/get_layout_root_matrix.h:30
uint8_t* GetLetterKindVariableData(uint8_t* ptr);             // manager/camera/camera_vibration_sequence.h:111
inline void getLightVector(vu0::vec4f* out);                  // manager/lighting/light_param.h
uint8_t* getLineData(uint8_t* array, int32_t index);          // manager/ai/point_data.h:148
int GetLwsDemoOrientManagerObjWorkSize(uint32_t scriptData);  // manager/demo/lws_demo_orient_manager_obj.h:214
int32_t GetLwsOrientInitMotionPtr(int32_t orient);            // manager/root_dynamics/motrootdyn_startxzfit_from.h:713
int32_t GetMotionResourceFrames(int32_t motionPtr);           // manager/motion/motion_frame_info.h:322
int32_t GetMotionRootDirInfoIntFrame(float* out, const int16_t* motionHeader,
                                     int32_t frame);             // manager/motion/motion_matrix_walk.h:649
int32_t GetNextSortObj(int32_t listAddr, int32_t currentEntry);  // manager/geometry/sort_list.h:51
void GetPlaneFittingDiffVector(float* output, const float* a, const float* b);  // manager/game_util/region.h:957
void GetPlaneReflectionVector(vu0::vec4f* out, const vu0::vec4f& plane,
                              const vu0::vec4f& dir);  // manager/geometry/geometry_pointer/plane_fitting.h:106
void GetPlaneZTopYPlaneCoordQuaternion(
    float* out,
    const float* plane);  // manager/geometry/geometry_pointer/plane_intersection.h:51
float GetPointDistanceSquareFromUnnormalizedPlane(const float* a, const float* b);  // manager/game_util/region.h:926
SpriteClass* GetSpriteClass(void* obj);                                             // manager/sprite/sprite.h
int32_t GetSpriteObjWorkSize(int32_t p);    // manager/sprite/script_sprite_obj.h:736
SubLinkClass* GetSubLinkClass(int objPtr);  // manager/model/sub_link_obj.h
int GetTwoWayLinkNext(int linkNode);        // manager/util/two_way_link.h:46
float* GetWindVector(float* outLength,
                     std::int32_t windGeoPtr);  // manager/root_dynamics/root_dynamics_force_emit.h:132
void GetXZVectorOnWV(float* outVec, const float* matrix,
                     const float* inVec);  // manager/geometry/geometry_pointer/space_transform.h:232
void InitAnimationClass(int32_t* animSlotPtr, int32_t nextRes);  // manager/animation/animation_slot_blend.h:49
void InitChildGroupManagerObj(char* obj);                        // manager/demo/child_group_manager_obj.h:18
void initFsEffect(uint8_t* effectDescriptor);                    // manager/effects/fs_effect_manager.h:213
// True 3-arg ABI (a2 = alloc partition); namespace-scope decl ahead of the block-scope
// extern caller in init_character_obj.h (see msvc block-scope-extern/inline emission note).
void InitJudgeVolumeClass(int32_t* classOut, const uint32_t* resource,
                          int32_t partition);  // manager/collision/judge_volume_class.h (0x4026C578)
void InitLayoutObjMatrix(void*);               // manager/render/layout_sort.h:69
// 1-arg, not 2: the old `globalState` param was the R_MIPS_LO16 addend 0x6c30 misread as a
// struct offset -- 0x4027e12c/130 build the ABSOLUTE global 0x403106b0 (manager::objectManagerResourceInfo).
void InitObjectManagerResourceInfo(std::int32_t resourceInfo);  // manager/geometry/init_object_manager_resource_info.h
void InitSortObj(SortEntry* entry, int32_t userData);           // manager/geometry/sort_list.h:19
void* loadPathData(void* source, int32_t unusedSubBuf, int32_t size);  // manager/ai/point_data.h:100
void* malloc_from_root_partition(size_t size);                         // manager/util/malloc_from_root_partition.h
int32_t mcReqSync(const int32_t* requestPtr);                          // manager/input/mouse_status.h:56
uint8_t* meshCreateInstanceCopy(uint8_t* partition,
                                uint32_t mesh);  // manager/model/mesh_create_instance_copy.h
void modelInit(int maxModelCount);               // manager/model/model_init_dispatch.h:101
void motrootdyn_startchainhang(int32_t obj, uint8_t* charClass,
                               const float* params);  // manager/root_dynamics/charrootdyn_chainhang_freefall.h
void motrootdyn_startedgepoint(int32_t obj_id,
                               uint8_t* charClass);  // manager/root_dynamics/motrootdyn_startparentpointxzfit.h:366
void motrootdyn_startparentpointxzfit_from_xz(
    int32_t obj_id, uint8_t* charClass,
    const float* params);  // manager/root_dynamics/motrootdyn_startparentpointxzfit.h:744
void motrootdyn_startpendulum(int32_t obj, uint8_t* state,
                              uint8_t* thresholdObj);         // manager/root_dynamics/motrootdyn_startpendulum.h:154
void motrootdyn_startxz(int32_t obj_id, uint8_t* charClass);  // manager/root_dynamics/motrootdyn_startxz.h:383
void motrootdyn_startxz_from_edgepoint(int32_t obj, uint8_t* charClass,
                                       uint8_t* edgeData);  // manager/root_dynamics/motrootdyn_startxz.h:140
void motrootdyn_startxz_from_parentpoint(int32_t obj_id, uint8_t* charClass,
                                         const float* params);  // manager/root_dynamics/motrootdyn_startxz.h:241
void motrootdyn_startxz_from_pendulum(int32_t obj_id, uint8_t* charClass,
                                      const float* params);  // manager/root_dynamics/motrootdyn_startxz.h:64
void motrootdyn_startxz_from_xzfit(int32_t obj_id, uint8_t* charClass,
                                   const float* params);  // manager/root_dynamics/motrootdyn_startxz.h:311
void motrootdyn_startxzfit_from_xz(int32_t obj,
                                   uint8_t* charClass);  // manager/root_dynamics/motrootdyn_startxzfit_from.h:273
void MultiMatrixByPlane(float* out, const float* mat,
                        const float* plane);  // manager/geometry/geometry_pointer/plane_intersection.h:15
void nicosysdSendDataWrite(int32_t* buffer, const void* src,
                           int32_t byteCount);  // manager/nico/nicosysd_device_comm.h:71
void ptclDisplayListPut(int32_t layerIndex);    // manager/particle/ptclman_build_mat_packet.h:85
void qsort(void* base, size_t num, size_t size,
           int (*compare)(const void*, const void*));  // manager/video/play_pss.h:336
int ReleaseCollisionFinder(int* finder);               // manager/collision/damage_class_init.h:75
void ReleaseCollisionWork(int32_t* work_ptr);  // manager/collision/clip_finder/clip_collision_finder_with_keep.h:843
void ResetCollisionDebug();                    // manager/game_util/region.h:804
float rintf(float x);                          // manager/util/rintf.h:16
int SaveLayoutObjGeo(uint8_t* obj);            // manager/nico/script_obj_init.h:5
uint32_t sceMpegAddCallback(uint8_t* mpegObj, int32_t index, uint32_t callback,
                            uint32_t param);  // manager/video/mpeg_backend.h:464
uint32_t sceMpegAddStrCallback(
    uint8_t* mpegObj, uint32_t type, uint32_t subId, uint32_t callback,
    uint32_t
        userParam);  // manager/video/sce_mpeg_demux_pss.h -- ported 0x402EB800, arity 5 confirmed at call sites 0x402E4E94/0x402E4EB0
// length is a BYTE COUNT (0x4013B424 `sll s6,a2,3` inside the callee), not a pointer.
int32_t sceMpegDemuxPss(void* mpegCtx, int32_t readAddr, int32_t length);  // manager/video/sce_mpeg_demux_pss.h
int32_t sceMpegGetPictureRAW8(uint8_t* mpegObj, uint32_t destBufferAddr,
                              int32_t bufferSize);  // manager/video/sce_mpeg_decoder_api.h -- ported 0x402E7250
void scriptIntrDeleteChildThread(uint64_t* obj, int32_t target);  // manager/nico/script_intr.h:108
void scriptIntrSegDelete(uint8_t* scriptIntrSeg);                 // manager/nico/script_intr.h:36
int SearchJudgeVolumeByName(uint32_t* sheetRef, uint64_t name);   // manager/effects/anim_binding_table.h:421
int32_t sePlayStageEnv(int32_t seId, int32_t envParam);  // manager/audio/se_request.h (2-arg — real 0x402D14C8 ABI)
void seSetDebugTrigFunc(void* callback);                 // manager/audio/se_request.h
void set_camera_up_direction(uint8_t* camCtx, const float* up);     // manager/camera/camera_region.h:36
void set_screen_size(uint8_t* obj, int32_t width, int32_t height);  // manager/camera/clip_screen.h:19
void SetCharacterClassWindDynamics(
    ::manager::CharacterClass* cc,
    const float* windVector);  // manager/character/character_class_core.h (a1 forwarded to GetLayoutClassWindGeometry)
void SetColDebug(int32_t value);  // manager/debug/collision_debug_graph_mode.h:255
void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec,
                             int flag);                              // manager/geometry/layout_class_scale_elem.h:44
void SetLayoutObjSubDispFunc(int32_t obj, void* func, void* param);  // manager/geometry/layout_obj_parent_link.h:27
void SetLayoutUserClipFunc(int32_t obj, void* func);                 // manager/geometry/layout_user_clip_func.h:37
void setLight(uint8_t* stateBase, uint8_t* param2);                  // manager/lighting/light_param.h:187
void SetScriptCharDefaultScriptFunc(int32_t funcPtr);                // manager/game_util/region.h:790
void SetScriptLwsOrientObjDefaultScriptFunc(int32_t funcPtr);        // manager/game_util/plane.h:195
void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                 int64_t infoSize);        // manager/model/sub_link_obj.h:76
void sheetFsDataRead(int, void* buffer, int sectorCount);  // manager/asset/sheet_fs_init.h:91
void sheetMgrAddSegLoadList(int32_t entry);                // manager/tex/texture_clut_record.h:7
int32_t sheetMgrCheckSegInitList(int32_t module);          // manager/asset/sheet_fs/sheet_mgr.h:58
int32_t SpriteMenuSetCheckBoxByHash(uint8_t* obj, uint32_t outerHash, uint32_t innerHash,
                                    int32_t value);          // manager/sprite/sprite.h:908
void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);  // manager/sprite/script_sprite_obj.h:564
void SpriteMenuSetSelectSubMenuId(uint8_t* spriteObj,
                                  uint32_t subMenuId);  // manager/collision/copy_collision_db_data.h:32
inline void spriteSetTextureCoordinateST(void* spriteObj, float s0, float t0, float width, float height);
bool stop_particle_emitter_callback(uint8_t* param1, uint8_t* param2);  // manager/particle/particle.h:402
bool stop_particle_emitter_geometry_pointer_reference(uint64_t param1,
                                                      uint64_t emitterId);  // manager/particle/particle.h:175
uint8_t texGetCSM1Idx(int index);                                           // manager/tex/tex_object.h:82
void texInit(int32_t layerCount);                                           // manager/tex/tex_init.h:60
struct TexObject;
struct NtoSheetData;
void texInitialize(TexObject* tex_obj, NtoSheetData* mgr_obj);  // manager/tex/texture_clut_record.h:44
// a0 is the gate; f12 is a float handed on to 0x4022b950 (`mov.s f20,f12` @0x4022cc7c).
void texReset(int32_t animatePalettes, float deltaTime);  // manager/tex/tex_init.h:142
void texSetModelName(int modelName);                      // manager/tex/tex_set_model_name.h:8
int32_t UpdateLayoutClassParentSimpleGeometry(
    ::manager::LayoutClass* obj);  // manager/geometry/update_layout_class_parent_simple_geometry.h:8
void UpdateOutRangeLightGeo(::manager::LayoutClass* layoutClass, uint8_t* lightData,
                            void* globalLight);  // manager/model/reparent_child_objects.h:193

}  // namespace manager

// Names deliberately NOT declared here (dual scope, overload sets, mutually exclusive copies, mixed linkage, no reachable definition): the 'NOT DECLARED HERE' inventory is in this file's git history; check it before adding one.
