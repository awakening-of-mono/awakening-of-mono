#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"
#include <cstring>  // std::memset / std::memcpy -- 0x401BF878
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "lws_anime_mode_base_struct.h"
// `jal memset` and the 0x401BF958 `lq`/`sq` pair
#include "../game_util/status_manager.h"           // ::gamecore::StatusManager + GAMEUTIL_doit_status_manager
                                                   // (0x40109C88), the 0x401BF9DC callee
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint / ::XUnitVector / ::YUnitVector /
                                                   // ::ZUnitVector (KERNEL .rodata) — the four constants
                                                   // CAM_get_base_space_posi_and_axisXYZ's relocs name

void* get_game_camera(void* cameraman);                                                    // 0x401C5388
std::int32_t is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera(char*);        // 0x401CDAE0
std::int32_t is_must_reach_normal_default_angle(::gamecore::CameraControlBlock* camWork);  // 0x401B9A30
void updateCameraPositionWithCollision(float f12_dt, std::uint64_t a0, std::int32_t a1, std::uint64_t a2,
                                       std::int64_t a3, std::int64_t t0, std::uint64_t t1,
                                       std::uint64_t t2);  // 0x401C38D0
inline void advancePositionFilter(std::uintptr_t a0_visWork, std::uintptr_t a1_charWorkField,
                                  std::uintptr_t a2_controlBlock, std::uintptr_t a3_param4);

namespace manager {
inline void ConvertFromCollisionPointToDynamics(void* outDynamics, const void* collisionPoint);
}

namespace gamecore {

inline std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                                  bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                                  bool addTarget);

inline int cameraCollisionCheckWrapper(void* resultOut, void* basePos, void* endPos, void* cameraman,
                                       void* exceptionObj);

// Forward declarations of the two gamecore-namespace callees, taken verbatim from their
// definitions (both `inline`; a preceding plain declaration is legal and binds to them).
std::int32_t computeSteeredPositionOffset(void* dynamicsOut, std::int32_t unread, std::uint8_t* cameraWork,
                                          const float* fromPos, const float* toPos,
                                          void* cameraman);  // 0x401BFA28
void GAMEUTIL_set_data_by_dynamics_collision_info(std::int32_t* collisionInfo, const std::uint8_t* dynamicsResult,
                                                  std::int32_t mode);  // 0x401099A8

// Exact port of CAM_doit_subjective_target_visibility_and_update_cam_data (RETAIL GAMECORE 0x401DD9D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BF7F0 -- the game camera mode is at +0x1360
// UPGRADED: mods -- CAM_doit_subjective_target_visibility_and_update_cam_data is hookable
// UNRECOVERABLE: the interleaving of the two float parameters with the six integer ones.  The
//   R5900 EABI draws GPR and FP argument registers from INDEPENDENT pools, so
//   f(float,float,ptr...) and f(ptr...,float,float) compile to byte-identical PS2 code and no
//   disassembly can order them.  CHOICE (a choice, not a derivation): both floats FIRST, then
//   a0..t1 in register order.  Tie-breaker: that is the order the derivation block at
//   gamecore/camera/camera_warp_angles.h:388-416 already fixed for THIS symbol and its
//   neighbours, and the order the already-ported updateCameraPositionWithCollision (0x401C38D0)
//   uses for the same f12-plus-GPRs shape.  What is NOT a choice, and IS derived, is how many
//   come from each pool -- six and two, from the prologue.
inline std::int32_t CAM_doit_subjective_target_visibility_and_update_cam_data(
    float dist, float dt, ::gamecore::CameraTargetVisibility* visWork, std::uint8_t* camData,
    ::gamecore::CameraControlBlock* cameraWork, std::uint8_t* toPos, std::uint8_t* origin, std::uint8_t* cameraman) {
    AOM_MOD_HOOK(CAM_doit_subjective_target_visibility_and_update_cam_data, dist, dt, visWork, camData, cameraWork,
                 toPos, origin, cameraman);
    using namespace vu0;

    // 0x401BF82C `addiu s3,s5,96` -- the target position quad inside the camera work.
    const float* const targetPos = &cameraWork->camData[0].position[0];

    alignas(16) float returnPos[4];
    alignas(16) std::uint8_t sp10[0x30];  // the dynamics out-record

    // 0x401BF854, a0 = s7 (0x401BF804 `daddu a0,s7,zero`).
    char* const gameCam = static_cast<char*>(::get_game_camera(cameraman));
    const ::gamecore::GameCamera* const gc = reinterpret_cast<const ::gamecore::GameCamera*>(gameCam);

    // 0x401BF864 `lw v0,5044(s2)`; 0x401BF87C `sw v0,80(sp)` is the memset jal's DELAY SLOT, so
    // it spills THIS load, not memset's return value.
    const std::int32_t modeWord = gc->curMode;

    std::memset(returnPos, 0, 16);  // 0x401BF860..78 memset(sp, 0, 16)
    // 0x401BF870/74 build 1.0f in f21; 0x401BF8A4 `swc1 f21,12(sp)` stores it.
    returnPos[3] = 1.0f;

    visWork->returnCamPosi = 0;  // 0x401BF880 `sw zero,304(s1)`

    std::uint8_t* const dynamics = sp10;  // 0x401BF884 `addiu s6,sp,16`

    const std::int32_t stepped = ::gamecore::computeSteeredPositionOffset(
        dynamics, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(camData)),
        reinterpret_cast<std::uint8_t*>(cameraWork), visWork->visibilityPos, reinterpret_cast<const float*>(toPos),
        cameraman);

    std::int32_t updated;  // t0 at the 0x401BF9C8 call

    if (stepped == 1) {
        // 0x401BF8A8 `bnel v0,s4` NOT taken -> its delay slot is nullified and 0x401BF8B4
        // (the jal's own delay slot) supplies a0 = s1+176.
        ::manager::GAMEUTIL_reset_collision_info(
            reinterpret_cast<std::int32_t*>(&visWork->collisionInfoB0));  // 0x401BF8B0
        visWork->visibleWord = 0;                                         // 0x401BF8B8
        // 0x401BF8BC `beq zero,zero,0x401BF9B0` -- an UNCONDITIONAL jump past the whole
        // 0x401BF994 chain, so visibleWord is NOT re-tested on this arm; its delay slot
        // 0x401BF8C0 loads t0.
        updated = visWork->returnCamPosi;
    } else {
        // 0x401BF8C8/CC: a0 = s1+176 (the taken delay slot at 0x401BF8AC), a1 = s6, a2 = 0.
        ::gamecore::GAMEUTIL_set_data_by_dynamics_collision_info(
            reinterpret_cast<std::int32_t*>(&visWork->collisionInfoB0), dynamics, 0);

        bool solve = false;
        // 0x401BF8D4/DC: a0 = s2.
        if (::is_reset_or_lws_fixed_point_or_lws_movie_or_cutout_game_camera(gameCam) == 0) {
            // 0x401BF8E4/E8: re-reads the same mode word the prologue spilled.
            if (gc->curMode != kGameCameraModeNormal) {
                // 0x401BF8E8 TAKEN: its delay slot 0x401BF8EC loads the state word.
                solve = (visWork->visibleWord == 0);
            } else {
                // 0x401BF8F0 writes a1 = s2 before the jal, but 0x401B9A30 never reads a1 --
                // a dead-but-real EABI slot at the CALL SITE; the ported callee takes one arg.
                if (::is_must_reach_normal_default_angle(cameraWork) == 0) {  // 0x401BF8F4/FC
                    // 0x401BF8FC NOT taken -> 0x401BF904 reloads the state word.
                    solve = (visWork->visibleWord == 0);  // 0x401BF908
                }
            }
        }

        if (solve) {
            float rootFar;   // sp+0x40
            float rootNear;  // sp+0x44
            // 0x401BF910..0x401BF928: a0=sp+0x40, a1=sp+0x44, a2=the t0 spill, a3=s1,
            // t0=s3 (the jal's delay slot), f12=f20.
            if (::manager::GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor(
                    dist, &rootFar, &rootNear, reinterpret_cast<const float*>(origin), visWork->visibilityPos,
                    targetPos)) {  // 0x401BF92C/30 `bnel s0,s4`
                const float t = rootFar;

                if (::manager::GAMEUTIL_is_nearly_equal_zero(t - 1.0f, 0x1.0624dcp-10f) == 1) {
                    // 0x401BF958 `lq v0,0(s3)` / 0x401BF960 `sq v0,0(sp)` (delay slot of the
                    // unconditional 0x401BF95C) -- a 128-bit INTEGER copy of the whole quad.
                    std::memcpy(returnPos, targetPos, 16);
                } else {
                    // 0x401BF968 `mfc1 t0,f0` + 0x401BF96C `qmtc2 t0,vf7`: t reaches vf7.x.
                    const vec4f bcast = qmtc2(t);
                    const vec4f vTo = load(targetPos);                 // 0x401BF970 lqc2 vf5,0(s3)
                    const vec4f vFrom = load(visWork->visibilityPos);  // 0x401BF974 lqc2 vf6,0(s8=s1)
                    // 0x401BF978 `vsubbc.w.x vf8,vf0,vf7` -- dest field w, broadcast x, and vf0
                    // is the VU0 constant (0,0,0,1), so vf8.w = 1.0f - t.  The other lanes are
                    // never read.
                    const vec4f oneMinus = vsubbc_x(vec4f{0.0f, 0.0f, 0.0f, 1.0f}, bcast);
                    // 0x401BF97C `vmulabc.xyz.x ACC,vf5,vf7` then 0x401BF980
                    // `vmaddbc.xyz.w vf5,vf6,vf8`: xyz = to*t + from*(1-t).
                    const vec4f acc = vmulabc_x(vTo, bcast);
                    vec4f res = vmaddbc_w(acc, vFrom, oneMinus);
                    // The .xyz destination mask leaves vf5's W lane as it was LOADED from s3.
                    res.w = vTo.w;
                    store(returnPos, res);  // 0x401BF984 sqc2 vf5,0(sp)
                }
                visWork->returnCamPosi = 1;  // 0x401BF988/8C
            }
        }
        updated = visWork->returnCamPosi;  // 0x401BF990

        // 0x401BF994 `bne t0,zero` / 0x401BF9A0 `bne v0,zero`: only when BOTH are zero does
        // 0x401BF9A8/AC store 2.  Both delay slots are PLAIN and feed the tail call below.
        if (updated == 0 && visWork->visibleWord == 0) {
            visWork->visibleWord = 2;
        }
    }

    // 0x401BF9B8..0x401BF9CC: a0 = the a1 spill, a1 = s1, a2 = s5, a3 = the mode-word spill,
    // t0 = updated, t1 = sp, t2 = s7, and the delay slot `mov.s f12,f22` supplies f12.
    ::updateCameraPositionWithCollision(dt, reinterpret_cast<std::uint64_t>(camData),
                                        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(visWork)),
                                        reinterpret_cast<std::uint64_t>(cameraWork), modeWord, updated,
                                        reinterpret_cast<std::uint64_t>(returnPos),
                                        reinterpret_cast<std::uint64_t>(cameraman));

    // 0x401BF9D0..0x401BF9DC: a0 = s1+0x34, a1 = *(s1+0x44), a2 = 0, f12 = f22 (0x401BF9D8).
    ::gamecore::GAMEUTIL_doit_status_manager(dt, visWork->status, visWork->visibleWord, 0);

    // 0x401BF9E4 `lw v0,304(s1)` -- the return value.
    return visWork->returnCamPosi;
}

inline int32_t check_camera_position_float_by_collision(float posX, float posY, uint8_t* outResult,
                                                        uint8_t* optionalDynamicsPtr, uint8_t* collisionFinderState,
                                                        const uint8_t* basisInputVec, const char* cameraman,
                                                        void* optionalObjPtr, int32_t useCurrentTarget);

inline bool get_camera_position_float_by_hit_collision(float p1, float p2, float* posOut, const float* startPos,
                                                       const float* endPos, void* finder, void* cameraman,
                                                       void* exceptionObj, int32_t addTarget);

void CAM_doit_camera_warp_cntrl(void*, void*, float, float, float, float);

inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt);

inline void CAM_doit_camera_warp_cntrl(void*, void*, float, float, float, float);
// Exact port of cameraMode7TargetVisibilityUpdate (RETAIL GAMECORE 0x401EB228)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CD258 -- retail offsets, and the target offset post-update runs after the visibility
// UPGRADED: mods -- cameraMode7TargetVisibilityUpdate is hookable
inline void cameraMode7TargetVisibilityUpdate(::gamecore::CameraControlBlock* camera_objObj,
                                              ::gamecore::LwsAnimeModeBase* modeBase, uint8_t* context_obj) {
    AOM_MOD_HOOK(cameraMode7TargetVisibilityUpdate, camera_objObj, modeBase, context_obj);
    using namespace vu0;

    // 401cd298 `jal get_game_camera` with a0 = a2 (401cd26c `daddu a0,s7,zero`).
    void* state = get_game_camera(context_obj);

    const ::gamecore::GameCamera* const gc = static_cast<const ::gamecore::GameCamera*>(state);
    uint32_t flag1 = static_cast<uint32_t>(gc->prevMode);
    uint32_t flag2 = static_cast<uint32_t>(gc->curMode);

    // a1 = (cur ^ prev) != 0; the callee gates *(param+0x88) on that flag.
    bgmDemoPackageTick(reinterpret_cast<int32_t*>(modeBase), (flag1 ^ flag2) != 0 ? 1 : 0);

    // 401cd2b8 `lq v0,0(s0)` / 401cd2bc `sq v0,160(s1)`  (s0 = a1+0x230)
    vec4f basePos = load(modeBase->curBaseData.camPosi);
    store(camera_objObj->camData[1].position, basePos);

    // 401cd2c0-401cd2cc: `vsub.xyz vf5,vf5,vf6` (raw 0x4bc6296c -- dest mask x,y,z only), so .w
    // is PRESERVED from the first operand *(cam+0xB0) and the following sqc2 stores that w.
    vec4f pos1 = load(camera_objObj->camData[1].lookAt);
    vec4f pos2 = load(camera_objObj->camData[1].position);
    vec4f dir1 = vsub(pos1, pos2);
    dir1.w = pos1.w;

    uint8_t tempBuf[16];
    store(tempBuf, dir1);

    bool doLookAt;
    if (::manager::GAMEUTIL_check_and_get_normalize_vector(reinterpret_cast<float*>(tempBuf), nullptr,
                                                           reinterpret_cast<const float*>(tempBuf)) == 0) {
        doLookAt = true;
    } else {
        doLookAt = (::manager::GAMEUTIL_is_yaw_pitch_get_direction(reinterpret_cast<const float*>(tempBuf)) == 0);
    }
    if (doLookAt) {
        // 401cd2fc-401cd308: a0 = cam+0xA0, a1 = cam+0x80, a2 = cam+0xB0, f12 = *(cam+0x98).
        ::gamecore::CAM_get_camera_position_by_look_at(
            camera_objObj->camData[0].distance, &camera_objObj->camData[1].position[0],
            &camera_objObj->camData[0].direction[0], &camera_objObj->camData[1].lookAt[0]);
    }

    // 401cd310-401cd31c: same XYZ-only vsub -> .w preserved from *(cam+0xB0); a2 = cam+0xC0.
    pos1 = load(camera_objObj->camData[1].lookAt);
    pos2 = load(camera_objObj->camData[1].position);
    vec4f dirVec = vsub(pos1, pos2);
    dirVec.w = pos1.w;
    store(camera_objObj->camData[1].direction, dirVec);

    vec4f v = load(camera_objObj->camData[1].direction);
    float len = ::vu0::vsqrt(::vu0::dot3(v, v));
    camera_objObj->camData[1].distance = len;
    store(camera_objObj->camData[1].direction, vmulbc_xyz_x(v, qmtc2(::vu0::ps2_div(1.0f, len))));

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&camera_objObj->camData[1].yaw, &camera_objObj->camData[1].pitch,
                                                   &camera_objObj->camData[1].direction[0]);

    // 401cd37c `lw s6,184(s5)` + 401cd384 `56c20028 bnel s6,v0,0x401cd428` (v0 = 1): when
    // *(param+0xB8) != 1 the branch is taken and its delay slot 401cd388 `lq v0,0(s2)` runs, so
    // the else arm below copies *(cam+0xA0) -> *(cam+0xE0) at 401cd428/401cd42c.
    if (reinterpret_cast<uint32_t&>(modeBase->collisionCheck) == 1) {
        uint32_t collisionCtx = modeBase->parentObj.addr;
        // sp+16..sp+95, in the low-4GB arena: 0x402AC758 takes it as a word.
        static thread_local const std::uintptr_t s_collisionResult = ::kernel::ps2mem::createPartition(80, 0x10);
        std::uint8_t* const collisionResult = reinterpret_cast<std::uint8_t*>(s_collisionResult);

        int collisionStatus =
            cameraCollisionCheckWrapper(collisionResult, reinterpret_cast<std::uint8_t*>(&camera_objObj->camData[1]),
                                        reinterpret_cast<uint8_t*>(&camera_objObj->camData[1].lookAt[0]), context_obj,
                                        reinterpret_cast<void*>(static_cast<uintptr_t>(collisionCtx)));

        // 401cd3ac `54560010 bnel v0,s6,0x401cd3f0` (s6 = 1): BNEL, so its delay slot 401cd3b0
        // `lwc1 f12,188(s5)` runs only on the taken (status != 1) path -- but the hit path
        // reloads the same value at 401cd3c4, so both arms pass f12 = *(param+0xBC).
        if (collisionStatus == 1) {
            uint8_t rotBuffer[48];  // sp+96..sp+143
            ::manager::ConvertFromCollisionPointToDynamics(rotBuffer, collisionResult);

            ::gamecore::get_camera_position_float_by_hit_collision(
                modeBase->collisionMinRadius, modeBase->collisionBaseRadius, &camera_objObj->camData[2].position[0],
                &camera_objObj->camData[1].lookAt[0], reinterpret_cast<const float*>(rotBuffer),
                camera_objObj->collisionFinder1814, context_obj,
                reinterpret_cast<void*>(static_cast<uintptr_t>(collisionCtx)), 0);

            // 401cd3ec `sw s6,608(s5)` -- delay slot of the unconditional 401cd3e8
            // `beq zero,zero,0x401cd430`, and s6 = *(param+0xB8) = 1 on this arm.
            modeBase->collisionStatus = 1;
        } else {
            int floatStatus = ::gamecore::check_camera_position_float_by_collision(
                modeBase->collisionMinRadius, modeBase->collisionBaseRadius,
                reinterpret_cast<std::uint8_t*>(&camera_objObj->camData[2]), nullptr,
                camera_objObj->collisionFinder1814, reinterpret_cast<std::uint8_t*>(&camera_objObj->camData[1]),
                reinterpret_cast<const char*>(context_obj),
                reinterpret_cast<void*>(static_cast<uintptr_t>(collisionCtx)), 0);

            if (floatStatus == 1) {
                reinterpret_cast<uint32_t&>(modeBase->collisionStatus) = static_cast<uint32_t>(floatStatus);
            }
        }
    } else {
        // 401cd428 `addiu s4,s1,224` + 401cd42c `sq v0,224(s1)` with v0 = *(cam+0xA0).
        store(camera_objObj->camData[2].position, load(camera_objObj->camData[1].position));
    }

    // 401cd430 `lq v0,176(s1)` / 401cd43c `sq v0,240(s1)`: *(cam+0xF0) = *(cam+0xB0) on every
    // path (the arm that jumps to 0x401cd434 loaded the same quad at 401cd420).
    store(camera_objObj->camData[2].lookAt, load(camera_objObj->camData[1].lookAt));

    // 401cd440-401cd44c: `lqc2 vf5,0(s0)` with s0 = cam+0xF0, `lqc2 vf6,0(s4)` with s4 =
    // cam+0xE0, then the XYZ-only vsub -> .w preserved from *(cam+0xF0).
    vec4f srcF0 = load(camera_objObj->camData[2].lookAt);
    vec4f pos4 = load(camera_objObj->camData[2].position);
    vec4f dir2 = vsub(srcF0, pos4);
    dir2.w = srcF0.w;
    store(camera_objObj->camData[2].direction, dir2);

    // 401cd450-401cd49c: identical normalize; 401cd47c `swc1 f1,56(s4)` stores the length at
    // cam+0xE0+0x38 = cam+0x118, and 401cd498 is again the XYZ-masked `vmulbc.xyz.x`.
    v = load(camera_objObj->camData[2].direction);
    len = ::vu0::vsqrt(::vu0::dot3(v, v));
    camera_objObj->camData[2].distance = len;
    store(camera_objObj->camData[2].direction, vmulbc_xyz_x(v, qmtc2(::vu0::ps2_div(1.0f, len))));

    // 401cd4a0-401cd4a8: a0 = cam+0x110, a1 = cam+0x114, and a2 still holds cam+0x100 from
    // 401cd434 -- the direction argument again.
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&camera_objObj->camData[2].yaw, &camera_objObj->camData[2].pitch,
                                                   &camera_objObj->camData[2].direction[0]);

    std::uint8_t* const gameCam = static_cast<std::uint8_t*>(get_game_camera(context_obj));
    const float frameDt = cameraFrameDelta();
    CAM_doit_subjective_target_visibility_and_update_cam_data(
        camera_objObj->camData[2].distance, frameDt, &camera_objObj->targetVisibility,
        reinterpret_cast<std::uint8_t*>(&camera_objObj->camData[2]), camera_objObj,
        reinterpret_cast<std::uint8_t*>(&camera_objObj->camData[2]),
        reinterpret_cast<uint8_t*>(&camera_objObj->camData[2].lookAt[0]), context_obj);
    CAM_doit_post_update_new_camera_data_target_offset(&camera_objObj->targetOffset, camera_objObj, gameCam,
                                                       context_obj, frameDt);

    uint32_t state1 = camera_objObj->collisionData.hitResult;
    camera_objObj->collisionHit = state1;

    uint32_t state2 = camera_objObj->collisionData.warped;
    if (state1 == 1) {
        if (state2 == 1) {
            camera_objObj->collisionClear = 1;
        } else {
            uint32_t state3 = camera_objObj->collisionData.pathCrossed;
            camera_objObj->collisionClear = (state3 == 0) ? 0 : 1;
        }
    } else {
        camera_objObj->collisionClear = 1;
    }

    camera_objObj->collisionWarped = state2;

    // f12 = f13 = f14 = -1.0f and f15 is the same frame-delta global as f13 above.
    CAM_doit_camera_warp_cntrl(reinterpret_cast<std::uint8_t*>(&camera_objObj->warpCntrl), camera_objObj,
                               -1.0f,  // 0xbf800000
                               -1.0f, -1.0f, cameraFrameDelta());
}

// Exact port of CAM_doit_objective_target_visibility (RETAIL GAMECORE 0x401E1598)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2878 -- CAM target +0x23C, riding object at +0x23C+0x2C8
// UPGRADED: mods -- CAM_doit_objective_target_visibility is hookable
inline void CAM_doit_objective_target_visibility(::gamecore::CameraTargetVisibility* visWork, uint8_t* param2,
                                                 ::gamecore::CameraControlBlock* controlBlock, uint8_t* param4,
                                                 uint8_t* param5) {
    AOM_MOD_HOOK(CAM_doit_objective_target_visibility, visWork, param2, controlBlock, param4, param5);
    uint32_t targetObj = controlBlock->camTarget.targetObj;
    ::manager::LayoutClass* charWork =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));

    ::advancePositionFilter(reinterpret_cast<uintptr_t>(visWork), static_cast<uintptr_t>(charWork->posPtr.addr),
                            reinterpret_cast<uintptr_t>(controlBlock), reinterpret_cast<uintptr_t>(param4));

    int32_t status = gamecore::getCurStatus(visWork->status);
    visWork->visibleWord = status;

    static thread_local const std::uintptr_t s_collisionBuf = ::kernel::ps2mem::createPartition(80, 0x10);
    std::uint8_t* const collisionBuf = reinterpret_cast<std::uint8_t*>(s_collisionBuf);
    int64_t collisionHit = camera_collision_check_direct(collisionBuf, visWork, param2, param5, false, false,
                                                         controlBlock->camTarget.ridingObj, true);

    if (collisionHit == 0) {
        ::manager::GAMEUTIL_reset_collision_info(reinterpret_cast<int32_t*>(&visWork->collisionInfo));
        visWork->visibleWord = 0;
    } else {
        uint8_t processedBuf[48];  // auStack_c0 = 0x30 bytes
        ::manager::ConvertFromCollisionPointToDynamics(processedBuf, collisionBuf);
        ::gamecore::GAMEUTIL_set_data_by_dynamics_collision_info(
            reinterpret_cast<std::int32_t*>(&visWork->collisionInfo), processedBuf, 0);
        if (visWork->visibleWord == 0) {
            visWork->visibleWord = 1;
        }
    }
}

inline void GAMEUTIL_constructor_look_at_vs_offset(void* lookAtVsOffset);

// Exact port of resetTargetOffsetSpringAndStatus (RETAIL GAMECORE 0x401E23B0), unnamed FUN_401e23b0
// Name invented: not in the binary
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- CAM_reset_target_offset's tail
inline void resetTargetOffsetSpringAndStatus(::gamecore::CameraTargetOffset* work) {
    ::manager::reset_double_spring_interp_cntrl(&work->spring160, 1.0f);
    work->visibleRatio = 1.0f;
    ::gamecore::GAMEUTIL_reset_status_manager(work->status184, 0);
    std::memcpy(work->blockedTargetPos, ::ZeroPoint, 16);
    std::memcpy(work->blockedCamDir, ::ZUnitVector, 16);
}

// Exact port of CAM_reset_target_offset (RETAIL GAMECORE 0x401DE000)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2988 -- the 0x1C0 target offset: two retail springs, tail resetTargetOffsetSpringAndStatus
// UPGRADED: mods -- CAM_reset_target_offset is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
// ORDER of the float epsilon relative to the controller pointer is not derivable from any
// disassembly.  CHOICE: float first.  Tie-breaker: that is the order of the sole compiled
// body of constructor_double_spring_interp_cntrl (local.h).
inline void CAM_reset_target_offset(::gamecore::CameraTargetOffset* work) {
    AOM_MOD_HOOK(CAM_reset_target_offset, work);
    const float kSpring = 0x1.0624dcp-10f;  // 0x3A83126E
    const float kSmall = 0x1.a36e2ep-14f;   // 0x38D1B717

    ::manager::constructor_double_spring_interp_cntrl3D(
        kSpring, 0.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(work->spring00));
    ::manager::constructor_double_spring_interp_cntrl(kSpring, reinterpret_cast<float*>(work->spring40));
    std::memcpy(work->offset, ::ZeroVector, 16);
    std::memcpy(work->blendedOffset, ::ZeroVector, 16);
    std::memcpy(work->totalOffset, ::ZeroVector, 16);

    ::manager::constructor_double_spring_interp_cntrl(kSmall, reinterpret_cast<float*>(work->spring90));
    ::manager::set_param_double_spring_interp_common(10.0f, -1.0f, 5.0f, -1.0f,
                                                     reinterpret_cast<float*>(work->spring90));
    ::manager::reset_double_spring_interp_cntrl(reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(work->spring90),
                                                1.0f);
    work->prevOffsetType = 0;
    std::memcpy(work->vsOfstCntrlPos, ::ZeroPoint, 16);

    ::gamecore::GAMEUTIL_constructor_look_at_vs_offset(&work->lookAtVsOffset);
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&work->aimYawCntrl), 0);
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&work->aimPitchCntrl), 2);
    work->nearObstacle = 0;
    std::memcpy(work->nearObstacleTargetPos, ::ZeroPoint, 16);

    ::manager::constructor_double_spring_interp_cntrl(kSmall, reinterpret_cast<float*>(&work->spring160));
    ::manager::set_param_double_spring_interp_common(10.0f, -1.0f, 5.0f, -1.0f,
                                                     reinterpret_cast<float*>(&work->spring160));
    resetTargetOffsetSpringAndStatus(work);
}

// Exact port of reset_camera_collision_data_except_slide_move_ratio (PREVIEW GAMECORE 0x401B8A18).
// UPGRADED: mods -- reset_camera_collision_data_except_slide_move_ratio is hookable
inline void reset_camera_collision_data_except_slide_move_ratio(::gamecore::CameraCollisionData* colData) {
    AOM_MOD_HOOK(reset_camera_collision_data_except_slide_move_ratio, colData);
    colData->hitResult = 0;
    colData->unused_04 = 0;
    colData->pathCrossed = 0;
    colData->warped = 0;
    ::manager::ConstructorCollisionDynamics(reinterpret_cast<uint64_t*>(colData->clipPos));
}

// Exact port of set_camera_parameter_and_update_cameraman (PREVIEW GAMECORE 0x401C54A8):
// UPGRADED: mods -- set_camera_parameter_and_update_cameraman is hookable
inline void set_camera_parameter_and_update_cameraman(uint32_t* cameraman, const void* eye, const void* dir,
                                                      const void* up, float viewAngle) {
    AOM_MOD_HOOK(set_camera_parameter_and_update_cameraman, cameraman, eye, dir, up, viewAngle);
    uint32_t camHandle = *cameraman;
    uint8_t* camObj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(camHandle));

    ::manager::set_camera_position(camObj, static_cast<const float*>(eye));
    ::manager::set_camera_direction(camObj, static_cast<const float*>(dir));
    ::manager::set_camera_up_direction(camObj, static_cast<const float*>(up));
    uint8_t* clipScreen = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::get_clip_screen(camObj)));
    ::manager::set_view_angle(clipScreen, viewAngle);

    ::manager::update_camera_obj(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(camHandle)));
    // (The trailing `(void)cameraman;` is gone: cameraman is read at the top of this body, so the
    //  cast was dead noise that made a finished port score as a stub in triage_blocked.py.)
}

// Exact port of CAM_get_base_space_posi_and_axisXYZ (RETAIL GAMECORE 0x401DC8D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BE3D8 -- an unknown base space selects 0 (movz) instead of trapping
// UPGRADED: mods -- CAM_get_base_space_posi_and_axisXYZ is hookable
inline void CAM_get_base_space_posi_and_axisXYZ(::gamecore::CamBaseSpace* posiOut, uint8_t* axisXOut, uint8_t* axisYOut,
                                                uint8_t* axisZOut, int32_t baseSpace, uint64_t layoutSheetId,
                                                uint32_t* explicitPtr, uint64_t param8, uint32_t param9,
                                                uint32_t param10, uint32_t param11, int32_t param12) {
    AOM_MOD_HOOK(CAM_get_base_space_posi_and_axisXYZ, posiOut, axisXOut, axisYOut, axisZOut, baseSpace, layoutSheetId,
                 explicitPtr, param8, param9, param10, param11, param12);
    float localPos[4];  // auStack_a0
    std::memset(localPos, 0, 16);
    localPos[3] = 1.0f;  // w = 1.0

    uint32_t parentObj = 0;
    if (baseSpace == 1) {
        parentObj = 0;
    } else if (baseSpace == 2 || baseSpace == 8) {
        parentObj = static_cast<uint32_t>(
            ::get_cur_camera_target(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param11))));
    } else if (baseSpace == 3) {
        parentObj = static_cast<uint32_t>(::gamecore::GAMEUTIL_get_boss_obj());
    } else if (baseSpace == 4) {
        parentObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getBossCloudObj()));
    } else if (baseSpace == 7) {
        parentObj = static_cast<uint32_t>(::gamecore::GAMEUTIL_get_boss_obj());
        if (parentObj == 0) {
            parentObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getBossCloudObj()));
        }
    } else if (baseSpace == 5) {
        // The callee's parameter is a 32-bit slot address, so the handle narrows here -- the same
        // narrowing this function applies to the base_space==4/6 handles.
        parentObj = ::gamecore::GAMEUTIL_get_obj_from_stagelayout_sheet(static_cast<uint32_t>(layoutSheetId));
    } else if (baseSpace == 6) {
        parentObj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(explicitPtr));
    } else {
        parentObj = 0;
    }

    bool found = false;

    if (parentObj != 0) {
        if (baseSpace == 7) {
            if (GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(posiOut), 1) == 1) {
                ::manager::GAMEUTIL_get_local_quaternion(localPos, static_cast<int32_t>(parentObj));
                found = true;
            }
        } else if (baseSpace == 8) {
            float interestPos[4];  // auStack_90
            if (GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(interestPos), 1) == 1) {
                ::manager::LayoutClass* charWork =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
                // The entity position goes to posiOut itself, and diff is read back from it.
                // 401be558 `lw v1,308(v0)` is a 4-byte POINTER load; the vector comes from
                // what it points at (401be560 `lq v0,0(v1)` / 401be564 `sq v0,0(s4)`).
                uint64_t* src = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(charWork->posPtr.addr));
                uint64_t posLo = src[0];
                uint64_t posHi = src[1];
                reinterpret_cast<uint64_t&>(posiOut->posi[0]) = posLo;
                reinterpret_cast<uint64_t&>(posiOut->posi[2]) = posHi;

                // VU0: diff = entityPos - interestPos
                float ex = posiOut->posi[0];
                float ey = posiOut->posi[1];
                float ez = posiOut->posi[2];
                float ix = interestPos[0];
                float iy = interestPos[1];
                float iz = interestPos[2];
                float diffX = ex - ix;
                float diffY = ey - iy;
                float diffZ = ez - iz;
                float diff[4];
                diff[0] = diffX;
                diff[1] = diffY;
                diff[2] = diffZ;
                diff[3] = posiOut->posi[3];  // 401be570 vsub.xyz keeps vf5.w

                if (::manager::GAMEUTIL_check_and_get_normalize_vector(diff, nullptr, diff) == 1) {
                    uint8_t temp1[16];  // auStack_80 (sp+32)
                    // UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from
                    // independent pools, so the ORDER of the float `angle` relative to the three
                    // pointers is not derivable from any disassembly.  CHOICE: angle last.
                    // Tie-breaker: that is the order of the one compiled body for 0x401C1CB0,
                    // gamecore::CAM_get_camera_space_axisXY(void*, void*, const void*,
                    // float) in player/camera_space_axis.h (an ACTIVE file,
                    // gamecore_active.h:99), and every existing call site already agrees with it.
                    if (CAM_get_camera_space_axisXY(nullptr, temp1, diff, 0.0f) == 1) {
                        ::kernel::GetQuaternionByAxisDirZY(localPos, diff, reinterpret_cast<const float*>(temp1));
                        found = true;
                    }
                }
            }
        } else {
            if (::manager::GAMEUTIL_get_node_quaternion_posi_by_id_extend(
                    localPos, posiOut->posi, static_cast<int32_t>(parentObj), static_cast<int64_t>(param8),
                    static_cast<int64_t>(param9), static_cast<int64_t>(param10)) == 1) {
                found = true;
            }
        }
    }

    if (found) {
        if (param12 == 1) {
            // 401be60c jal -> KERNEL 0x4000E200, TWO arguments (out, q).  In-place is faithful:
            // that body's own banner records that both reads of a1 precede the first store to
            // its saved a0, which is exactly the aliasing StabilizeToYRotQuaternion relies on.
            ::kernel::GetStabYRotQuaternion(localPos, localPos);
        }
        ::manager::GAMEUTIL_get_xyz_axis_from_quaternion(reinterpret_cast<float*>(axisXOut),
                                                         reinterpret_cast<float*>(axisYOut),
                                                         reinterpret_cast<float*>(axisZOut), localPos);

        // base_space == 8 inverts the axis when the flag is 1.
        if (baseSpace == 8 && bossInterestAxisXFlip() == 1) {
            // VU0: axisX = axisX * (-1.0) via vmulbc with 0xbf800000
            float* ax = reinterpret_cast<float*>(axisXOut);
            ax[0] = -ax[0];
            ax[1] = -ax[1];
            ax[2] = -ax[2];
        }
    } else {
        std::memcpy(posiOut->posi, ::ZeroPoint, 16);
        std::memcpy(axisXOut, ::XUnitVector, 16);
        std::memcpy(axisYOut, ::YUnitVector, 16);
        std::memcpy(axisZOut, ::ZUnitVector, 16);
    }
}

// Exact port of CAM_doit_post_update_new_camera_data_target_offset (RETAIL GAMECORE 0x401DEF60)
// (RETAIL GAMECORE 0x401DEF60), [0x401DEF60,0x401DF348), 249 instructions + 1 nop pad.
// UPGRADED: mods -- CAM_doit_post_update_new_camera_data_target_offset is hookable
// UNRECOVERABLE: where the float sits among the four pointers.  The R5900 EABI draws GPR and FP
//   argument registers from INDEPENDENT pools, so f(p,p,p,p,float) and f(float,p,p,p,p) compile
//   to byte-identical PS2 code and no disassembly can order them.  CHOICE (a choice, not a
//   derivation): a0..a3 in register order, then f12.  Tie-breaker: CAM_doit_target_offset --
//   the function this one was split out of, adjacent in the image, with the identical
//   4-pointer-plus-f12 shape and the same roles for a2 (the operand of
//   is_reset_or_lws_movie_or_cutout_game_camera) and a3 (forwarded untouched) -- is spelled that
//   way at its definition in camera/camera_target_offset.h.  What is NOT a choice, and IS
//   derived, is how many come from each pool: four and one, from the reads at 0x401DEF68
//   (a0), 0x401DEF6C (a2), 0x401DEF78 (a3), 0x401DEF80 (f12) and 0x401DEF88 (a1).  No stack
//   argument exists -- the frame is 400 bytes and the highest sp reference is 392(sp).
inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt) {
    AOM_MOD_HOOK(CAM_doit_post_update_new_camera_data_target_offset, work, camWork, gameCam, extraData, dt);
    using namespace vu0;

    if (::is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(gameCam)) == 1) {
        ::manager::reset_double_spring_interp_cntrl(&work->spring160, 1.0f);
        work->visibleRatio = 1.0f;
        GAMEUTIL_reset_status_manager(work->status184, 0);
        std::memcpy(work->blockedTargetPos, ::ZeroPoint, 16);
        std::memcpy(work->blockedCamDir, ::ZUnitVector, 16);
        return;
    }

    ::gamecore::CameraData* const camNode = &camWork->camData[2];
    const std::int32_t exceptObj = static_cast<std::int32_t>(camWork->camTarget.ridingObj);
    const std::int32_t camRoot = static_cast<std::int32_t>(camWork->camTarget.targetObj);

    bool blocked = false;
    float ratio = 1.0f;

    alignas(16) std::uint8_t dyn[48];
    alignas(16) std::uint8_t diff[16];
    alignas(16) std::uint8_t rayEnd[16];
    alignas(16) std::uint8_t rayStart[16];
    alignas(16) std::uint8_t scratch[16];
    // In the low-4GB arena: 0x402AC758 takes each record as a word.
    static thread_local const std::uintptr_t s_hit0 = ::kernel::ps2mem::createPartition(80, 0x10);
    std::uint8_t* const hit0 = reinterpret_cast<std::uint8_t*>(s_hit0);
    static thread_local const std::uintptr_t s_hit1 = ::kernel::ps2mem::createPartition(80, 0x10);
    std::uint8_t* const hit1 = reinterpret_cast<std::uint8_t*>(s_hit1);

    {
        const vec4f a = load(work->offset);
        const vec4f b = load(work->springOffset);
        store(diff, vec4f{a.x - b.x, a.y - b.y, a.z - b.z, a.w});
    }
    store(rayEnd, vadd_xyz(load(camWork->camData[2].lookAt), load(diff)));
    store(rayStart, vadd_xyz(load(camNode->position), load(diff)));

    std::memcpy(scratch, camNode->direction, 16);
    float span = camNode->distance;

    if (camera_collision_check_direct(hit0, camNode, rayStart, extraData, true, false,
                                      static_cast<std::uint32_t>(exceptObj), true) != 0) {
        ::manager::ConvertFromCollisionPointToDynamics(dyn, hit0);
        // 0x401DF0B8 re-tests the same condition and can never branch here; not reproduced.
        std::memcpy(rayStart, dyn, 16);
        {
            const vec4f a = load(rayEnd);
            const vec4f b = load(rayStart);
            store(scratch, vec4f{a.x - b.x, a.y - b.y, a.z - b.z, a.w});
        }
        bool facing = false;
        if (::manager::GAMEUTIL_check_and_get_normalize_vector(reinterpret_cast<float*>(scratch), &span,
                                                               reinterpret_cast<const float*>(scratch)) == 1) {
            const vec4f a = load(dyn + 16);
            const vec4f b = load(scratch);
            if (::vu0::dot3(a, b) > 0.0f)
                facing = true;
        }
        if (!facing) {
            ratio = 0.0f;
            blocked = true;
        }
    }

    if (!blocked) {
        if (camera_collision_check_direct(hit1, rayStart, rayEnd, extraData, false, false,
                                          static_cast<std::uint32_t>(exceptObj), true) != 0) {
            ::manager::ConvertFromCollisionPointToDynamics(dyn, hit1);
            const vec4f d = vsub(load(rayStart), load(dyn));
            const float len = vsqrt(::vu0::dot3(d, d));
            ratio = ::manager::GAMEUTIL_get_dist_ratio(len, span * 0x1.999998p-2f, span);
        }
    }

    StatusManager& sm = work->status184;
    std::int32_t statusValue = 1;
    bool forceReset;

    if (ratio < 1.0f) {
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camRoot)));
        const float cur = work->visibleRatio;
        const std::int32_t src = static_cast<const std::int32_t>(layout->posPtr.addr);
        std::memcpy(work->blockedTargetPos, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src)), 16);
        std::memcpy(work->blockedCamDir, camNode->direction, 16);
        if (ratio < cur)
            work->visibleRatio = ratio;
        forceReset = true;
    } else {
        forceReset = false;
        bool clear = true;
        if (getCurStatus(sm) != 0) {
            ratio = GAMEUTIL_get_object_move_noise_square(static_cast<std::uint32_t>(camRoot));
            const float cosLimit = ::kernel::iosGetCosf(0x1.657184p-2f);
            clear = false;
            if (1.0f < GAMEUTIL_get_status_continue_time_status_manager(sm)) {
                ::manager::LayoutClass* const layout =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camRoot)));
                const std::int32_t src = static_cast<const std::int32_t>(layout->posPtr.addr);
                const vec4f d = vsub(load(work->blockedTargetPos),
                                     load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src))));
                if (ratio < ::vu0::dot3(d, d)) {
                    clear = true;
                } else {
                    const vec4f a = load(work->blockedCamDir);
                    const vec4f b = load(camNode->direction);
                    if (::vu0::dot3(a, b) < cosLimit)
                        clear = true;
                }
            }
        }
        if (clear) {
            work->visibleRatio = 1.0f;
            statusValue = 0;
        }
    }

    GAMEUTIL_doit_status_manager(dt, sm, statusValue, forceReset);
    ::doit_double_spring_interp_cntrl(reinterpret_cast<std::uint8_t*>(&work->spring160), work->visibleRatio, dt, 0);
}

}  // namespace gamecore
