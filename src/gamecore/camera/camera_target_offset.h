#pragma once
#include "game_camera_struct.h"
#include "../math/geom_vu0_decls.h"
#include <cstring>
#include "cameraman_struct.h"
#include "../../manager/geometry/camera_target_params_struct.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector, ::ZeroPoint, ::YUnitVector
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_targeting_state_struct.h"
#include "camera_options_backend.h"

inline int32_t act_camera_cutout_game_camera_param_manager(int32_t paramMgr, int32_t gameCam);
inline void drop_camera_cutout_flag_game_camera_param_manager(char* paramMgr);
inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);
inline void updateCameraTimeoutState(::gamecore::CameraControlBlock* obj, char* state);
void* get_game_camera(void* cameraman);

namespace gamecore {

inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt);

// Exact port of applyOffsetAndCheckProximity (PREVIEW GAMECORE 0x401C6950)
// Name invented: not in the binary
// UPGRADED: mods -- applyOffsetAndCheckProximity is hookable
// jr ra at 0x401C6B4C plus its delay slot; one pad word; next symbol update_debug_camera_yaw_pitch at 0x401C6B58;
// a0=outPos, a1=outTarget, a2=objId, a3=inputVec.
inline int32_t applyOffsetAndCheckProximity(float* outPos, float* outTarget, int32_t objId, const float* inputVec) {
    AOM_MOD_HOOK(applyOffsetAndCheckProximity, outPos, outTarget, objId, inputVec);
    using namespace vu0;

    const std::uint32_t padFlags = ::manager::padManagerData()->state.held;

    alignas(16) float savedInput[4];  // sp+0
    alignas(16) float moveVec[4];     // sp+16
    alignas(16) float padXZ[4];       // sp+32
    alignas(16) float wvIn[4];        // sp+48  (s6)
    alignas(16) float wvSrc[4];       // sp+64  (s4)
    alignas(16) float nodePos[4];     // sp+80

    store(savedInput, load(inputVec));  // 0x401C6994 sq v1,0(sp)

    if ((padFlags & ::kernel::kIosPadL2) != 0) {             // 0x401C6990
        DebugGlobalMoveWith1stController(outPos, inputVec);  // 0x401C6998, a1 = a3
    } else {
        store(outPos, load(inputVec));  // 0x401C69A8 sq v1,0(s1)
    }
    // 0x401C69B0: a0 = a1 = s1 = outPos (401c69ac/b4 both `daddu ...,s1,zero`).
    DebugGlobalMoveWith2ndController(outPos, outPos);

    // get_main_cameraman_camera_obj returns void*; GetLayoutClass takes the 32-bit arena
    // handle, so narrow once here.
    const int32_t cameraObj = static_cast<int32_t>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(get_main_cameraman_camera_obj())));  // 0x401C69B8
    ::manager::LayoutClass* const camLayoutClass = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cameraObj)));  // 0x401C69C0, -> s2

    std::memset(wvIn, 0, 16);   // 0x401C69D8
    std::memset(wvSrc, 0, 16);  // 0x401C69EC

    // 0x401C69FC iosPadGetXZInputR(a0 = sp+32, a1 = iosDefaultPadData+0x78: LO16 addend 0x78 at 0x401C69F8)
    ::kernel::iosPadGetXZInputR(
        padXZ, ::kernel::ps2mem::ps2ptr<const ::kernel::IosPadData>(cell::kernel::iosDefaultPadData) + 1);

    // 0x401C6A04..0x401C6A40: each axis becomes v*|v| -- a SIGNED square, not v*v.  Both are
    // branch-likely pairs whose delay slot is nullified when not taken.
    const float sqX = padXZ[0] * (padXZ[0] < 0.0f ? -padXZ[0] : padXZ[0]);
    const float sqZ = padXZ[2] * (padXZ[2] < 0.0f ? -padXZ[2] : padXZ[2]);
    padXZ[0] = sqX;  // 0x401C6A30
    padXZ[2] = sqZ;  // 0x401C6A50

    wvIn[0] = -sqX;                                                              // 0x401C6A5C, delay: ALWAYS runs
    if ((::manager::padManagerData()->state.held & ::kernel::kIosPadL2) != 0) {  // 0x401C6A48 re-reads it
        wvIn[2] = sqZ;                                                           // 0x401C6A60
    }

    const float scale = gcGlobal()->systemDelta * 30.0f;

    // 0x401C6A88 GetMoveVectorOnWV(f12 = scale, a0 = sp+16, a1 = s6, a2 = s4,
    //                              a3 = *(camLayoutClass + 356))
    ::manager::GetMoveVectorOnWV(scale, reinterpret_cast<uint8_t*>(moveVec), reinterpret_cast<const uint8_t*>(wvIn),
                                 reinterpret_cast<const uint8_t*>(wvSrc),
                                 ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(
                                     static_cast<const int32_t>(camLayoutClass->nodeMatrices10.addr))));

    // 0x401C6A90..0x401C6A9C: outPos.xyz += moveVec.xyz  (vadd.xyz, w untouched)
    {
        vec4f p = load(outPos);
        vec4f m = load(moveVec);
        p.x += m.x;
        p.y += m.y;
        p.z += m.z;
        store(outPos, p);
    }

    // 0x401C6AA0 GetLayoutClass(objId) -> s0
    ::manager::LayoutClass* const objLayoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    bool haveNodePos = false;
    const int32_t skel =
        static_cast<const int32_t>(objLayoutClass->cameraTargetParams.addr);  // 0x401C6AAC lw v0,424(s0)
    if (skel != 0) {                                                          // 0x401C6AB0 beql
        // 0x401C6AB8 GetSkeletonFocusNodeDirect(a0 = *(skel + 8))
        const int focusNode = ::manager::GetSkeletonFocusNodeDirect(
            ::kernel::ps2mem::ps2ptr<const ::manager::CameraTargetParams>(static_cast<std::uint32_t>(skel))
                ->focusSkeleton);
        // 0x401C6AC8 GAMEUTIL_get_node_posi_by_id(a0 = sp+80, a1 = objId, a2 = focusNode)
        haveNodePos = (::manager::GAMEUTIL_get_node_posi_by_id(nodePos, objId, focusNode) == 1);
    }
    if (haveNodePos) {
        store(outTarget, load(nodePos));  // 0x401C6AE0 lq / 0x401C6AEC sq
    } else {
        store(outTarget,
              load(::kernel::ps2mem::ps2ptr<const float>(
                  static_cast<std::uint32_t>(static_cast<const int32_t>(objLayoutClass->posPtr.addr)))));  // 0x401C6AE8
    }

    // 0x401C6AF0..0x401C6B08: distSq = dot3(outPos - savedInput).  vsub is .xyzw but only the
    // xyz lanes are summed by the two vaddbc steps.
    vec4f diff = vsub(load(outPos), load(savedInput));
    const float distSq = dot3(diff, diff);

    // 0x401C6B10/14 build 0x3C23D708 -- TWO ULP BELOW 0.01f (0x3C23D70A), so the bit pattern is
    // the constant, not the decimal.  0x401C6B1C c.olt.s f0,f1 is a STRICT threshold < distSq.
    float thresh;
    const std::uint32_t threshBits = 0x3C23D708u;
    std::memcpy(&thresh, &threshBits, sizeof thresh);
    return (thresh < distSq) ? 1 : 0;  // 0x401C6B24 / 0x401C6B28
}

// Exact port of updateStateWithXZDistance (RETAIL GAMECORE 0x401E7740)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C9610 -- retail game camera / control block; also copies the record word +0xC to +0x8
// UPGRADED: mouse_look -- the yaw and pitch speeds a mode change carries on leave out the mouse's turn this frame
// UPGRADED: mods -- updateStateWithXZDistance is hookable
inline void updateStateWithXZDistance(::gamecore::CameraControlBlock* obj, ::gamecore::GameCamera* state, void* param) {
    AOM_MOD_HOOK(updateStateWithXZDistance, obj, state, param);
    using namespace vu0;

    ::gamecore::CameraControlBlock* b = obj;
    uint8_t* s = reinterpret_cast<uint8_t*>(state);
    int32_t* s32 = reinterpret_cast<int32_t*>(s);

    int32_t ctrl = state->curMode;
    bool flag = false;
    if (ctrl == kGameCameraModeReset || ctrl == kGameCameraModeLwsMovie) {
        flag = true;
    }

    bool cutout;
    if (flag) {
        cutout = true;
    } else {
        if (::act_camera_cutout_game_camera_param_manager(
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(&state->paramManager)),
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(s))) == 1) {
            cutout = true;
        } else {
            cutout = false;
        }
    }

    if (!cutout) {
        if (b->collisionWarped == 1) {
            // Skip computation (condition met)
        } else {
            const float ratioDivisor = cameraFrameDelta();
            if (ratioDivisor != 0.0f) {
                float* s0_pos = &b->camData[0].yaw;  // b+0x60 = s0, +0x30
                float* s2_pos = &b->camData[2].yaw;  // b+0xE0 = s2, +0x30

                float angleSpeed = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(s0_pos[0], s2_pos[0]);
                if (CameraOptionsBackend::mouseLook().yawMoved != 0.0f)
                    angleSpeed -= CameraOptionsBackend::mouseLook().yawMoved;
                angleSpeed = ::vu0::ps2_div(angleSpeed, ratioDivisor);
                b->yawSpeed = angleSpeed;  // 564

                angleSpeed = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(s0_pos[1], s2_pos[1]);
                if (CameraOptionsBackend::mouseLook().pitchMoved != 0.0f)
                    angleSpeed -= CameraOptionsBackend::mouseLook().pitchMoved;
                angleSpeed = ::vu0::ps2_div(angleSpeed, ratioDivisor);
                b->pitchSpeed = angleSpeed;  // 568
            } else {
                b->yawSpeed = 0.0f;
                b->pitchSpeed = 0.0f;
            }
        }
    } else {
        b->yawSpeed = 0.0f;
        b->pitchSpeed = 0.0f;
    }

    ::updateCameraTimeoutState(obj, reinterpret_cast<char*>(state));

    // Three 60-byte copies, each three lq/sq quads plus three
    // lwc1/swc1 words, emitted INLINE -- there is no call here.
    uint8_t* curData = reinterpret_cast<std::uint8_t*>(&b->camData[0]);
    uint8_t* savedData = reinterpret_cast<std::uint8_t*>(&b->camData[4]);
    std::memcpy(savedData, curData, 60);

    uint8_t* newData = reinterpret_cast<std::uint8_t*>(&b->camData[2]);
    std::memcpy(curData, newData, 60);

    uint8_t* prevData = reinterpret_cast<std::uint8_t*>(&b->camData[1]);
    std::memcpy(prevData, curData, 60);

    // VU0: Compute XZ-plane distance between previous (s0+0x10) and new (s0) position
    // Pattern: vsub + vmul.xz + vaddbc.x.z (2D xz length²) + vsqrt (2D distance)
    float* prevPos = b->camData[0].lookAt;
    float* newPos = reinterpret_cast<float*>(curData);

    const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(prevPos), ::vu0::load(newPos));
    const ::vu0::vec4f dsq = ::vu0::vmul(d, d);  // vmul.xz, then vaddbc.x.z
    float xzDist = ::vu0::vsqrt(::vu0::vaddbc_z(dsq, dsq).x);
    // `cfc2 v0,vc22`: vi22 is the Q register, so this is the vsqrt result.
    b->lookAtXZDist = xzDist;  // store at offset 416

    // Final state update
    ::drop_camera_cutout_flag_game_camera_param_manager(reinterpret_cast<char*>(&state->paramManager));

    const ::gamecore::SCameraModeCommonParam* const head = b->commonParam.get();
    b->interestAllowed = head->interestAllowed;
    b->manualAllowed = head->manualAllowed;
}

inline void constructor_camera_collision_data(::gamecore::CameraCollisionData* colData);
inline void CAM_init_camera_warp_cntrl(int32_t* work, int32_t a, int32_t b, int32_t c);
inline void CAM_get_safety_cam_and_look_at_posi(void* a, void* b, void* c, void* d, void* e, void* f, int32_t g);
inline int32_t CAM_doit_subjective_target_visibility_and_update_cam_data(
    float dist, float dt, ::gamecore::CameraTargetVisibility* visWork, uint8_t* camData,
    ::gamecore::CameraControlBlock* cameraWork, uint8_t* toPos, uint8_t* origin, uint8_t* cameraman);
inline void CAM_doit_camera_warp_cntrl(void* warpWork, void* gameCam, float targetYaw, float targetPitch,
                                       float nearLookAtDist, float deltaTime);
// Exact port of updateObjectStateWith3DDistance (RETAIL GAMECORE 0x401E7960)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C9828 -- retail control block; target-offset post update after the visibility update
// UPGRADED: mods -- updateObjectStateWith3DDistance is hookable
inline void updateObjectStateWith3DDistance(void* obj, int32_t* param1, void* param2) {
    AOM_MOD_HOOK(updateObjectStateWith3DDistance, obj, param1, param2);
    ::gamecore::CameraControlBlock* const objObj = reinterpret_cast<::gamecore::CameraControlBlock*>(obj);
    using namespace vu0;

    ::gamecore::CameraControlBlock* b = objObj;
    const float* const frameDelta = &cameraFrameDelta();

    uint8_t* collisionData = reinterpret_cast<std::uint8_t*>(&b->collisionData);
    constructor_camera_collision_data(&b->collisionData);

    b->collisionHit = 0;
    b->collisionClear = 0;
    b->collisionWarped = 0;

    uint8_t* warp = reinterpret_cast<std::uint8_t*>(&b->warpCntrl);
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(warp), 0, 0, 0);

    uint8_t* newCamData = reinterpret_cast<std::uint8_t*>(&b->camData[2]);
    uint8_t* newLookAt = reinterpret_cast<uint8_t*>(&b->camData[2].lookAt[0]);
    // Arg 6 is t1, widened to void* with param2: this declaration is the only statement of the
    // callee's shape and must not re-narrow the pointer.
    CAM_get_safety_cam_and_look_at_posi(newCamData, newLookAt, reinterpret_cast<std::uint8_t*>(&b->camData[1]),
                                        reinterpret_cast<uint8_t*>(&b->camData[1].lookAt[0]), obj, param2, 0);

    uint8_t* dir = reinterpret_cast<uint8_t*>(&b->camData[2].direction[0]);
    store(dir, vmove_xyz(load(newLookAt), vsub(load(newLookAt), load(newCamData))));
    const vec4f d = load(dir);
    const float dist = vsqrt(dot3(d, d));
    b->camData[2].distance = dist;
    store(dir, vmulbc_xyz_x(load(dir), qmtc2(::vu0::ps2_div(1.0f, dist))));

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&b->camData[2].yaw, &b->camData[2].pitch,
                                                   reinterpret_cast<const float*>(dir));

    uint8_t* gameCam = static_cast<uint8_t*>(::get_game_camera(param2));
    CAM_doit_subjective_target_visibility_and_update_cam_data(b->camData[2].distance, *frameDelta, &b->targetVisibility,
                                                              newCamData, b, newCamData, newLookAt,
                                                              reinterpret_cast<uint8_t*>(param2));
    ::gamecore::CAM_doit_post_update_new_camera_data_target_offset(&b->targetOffset, b, gameCam,
                                                                   reinterpret_cast<uint8_t*>(param2), *frameDelta);

    const int32_t hit = *reinterpret_cast<int32_t*>(collisionData);
    const int32_t hitWordC = b->collisionData.warped;
    b->collisionHit = hit;
    if (hit == 1 && hitWordC != 1 && b->collisionData.pathCrossed == 0) {
        b->collisionClear = 0;
    } else {
        b->collisionClear = 1;
    }
    b->collisionWarped = hitWordC;

    CAM_doit_camera_warp_cntrl(warp, obj, -1.0f, -1.0f, -1.0f, *frameDelta);

    *param1 = *param1 - 1;
}

inline void GAMEUTIL_get_add_cur_stage_ofst_position(float* dst, const float* src);

inline int32_t GAMEUTIL_get_boss_interest_position(uint8_t* outPos, int32_t which);
inline void GAMEUTIL_get_add_cur_stage_ofst_position(float* dst, const float* src);
// Exact port of computePositionOffsetDispatch (RETAIL GAMECORE 0x401EAFA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CCFB0 -- retail control block fields; deg->rad by 0x3C8EFA35
// UPGRADED: mods -- computePositionOffsetDispatch is hookable
inline int32_t computePositionOffsetDispatch(float* out, const float* srcA, void* state,
                                             ::gamecore::CameraControlBlock* work) {
    AOM_MOD_HOOK(computePositionOffsetDispatch, out, srcA, state, work);
    using namespace vu0;
    ::gamecore::LwsAnimeModeBase* s2 = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(state);
    ::gamecore::CameraControlBlock* s6 = work;

    int32_t dirValid = 0;
    const int32_t kOk = 1;
    // v0 IS the return register.  Every route below writes it, so it is tracked explicitly
    // rather than folded into a `return` -- the constant-1 writes sit in branch delay slots.
    int32_t result;

    const int32_t dirMode = s2->directionMode;

    // sp+0x20 / sp+0x24 -- the yaw/pitch pair: stack locals, NEVER `out`.
    float spYaw = 0.0f, spPitch = 0.0f;
    // sp+0x00..0x0F -- the interest-position / lw-coord scratch quad.
    alignas(16) float spQuad[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    if (dirMode == 1) {
        // out.xyz = srcA.xyz - *(work+0x60).xyz, out.w = srcA.w
        // (vsub.xyz leaves the destination w, and vf5 was loaded from s3).
        const vec4f vf5 = load(srcA);
        const vec4f vf6 = load(s6->camData[0].position);
        store(out, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});

        if (::manager::GAMEUTIL_check_and_get_normalize_vector(out, nullptr, out) == dirMode) {
            dirValid = 1;
            result = 1;
        } else {
            result = 1;
        }
    } else if (static_cast<uint32_t>(dirMode - 2) < 2u) {
        // ---- modes 2 and 3: aim at the boss interest position -------------------------
        if (GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(spQuad), 1) != kOk) {
            result = 1;
        } else {
            // out.xyz = sp.xyz - srcA.xyz, out.w = sp.w
            const vec4f vf5 = load(spQuad);
            const vec4f vf6 = load(srcA);
            store(out, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});

            if (::manager::GAMEUTIL_check_and_get_normalize_vector(out, nullptr, out) != kOk) {
                result = 1;
            } else {
                const int32_t gotAngles = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&spYaw, &spPitch, out);
                // `bne v0,s5` is a PLAIN branch: its delay slot
                // `addiu v0,zero,1` runs on BOTH arms, so v0 = 1 either way here.
                result = 1;
                if (gotAngles == kOk) {
                    // Mode 3 replaces the pitch with the control block's +0xF34 before the increase pair.
                    if (s2->directionMode == 3) {
                        spPitch = s6->defaultPitch;
                    }
                    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35
                    dirValid = 1;
                    spYaw = ::manager::GAMEUTIL_increase_yaw(spYaw, s2->dirValueX * kDegToRad, nullptr);
                    const float maxPitch = 0x1.7bc89cp+0f;   // 0x3FBDE44E
                    const float minPitch = -0x1.7bc89cp+0f;  // 0xBFBDE44E
                    spPitch = ::manager::GAMEUTIL_increase_pitch(spPitch, s2->dirValueY * kDegToRad, maxPitch, minPitch,
                                                                 nullptr, 0);
                    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(out), spYaw,
                                                                   spPitch);
                    result = 1;
                }
            }
        }
    } else if (dirMode == 4) {
        // out = (state+0xE0, +0xE4, +0xE8, 0) -- the w is an INT zero
        // (`sw zero,12(s0)`), and out[2] is written in the jal delay slot, i.e. before the call.
        out[0] = s2->dirValueX;
        out[1] = s2->dirValueY;
        *reinterpret_cast<int32_t*>(out + 3) = 0;
        out[2] = s2->dirValueZ;
        ::manager::GAMEUTIL_convert_from_lw_to_game_coord(out);

        if (::manager::GAMEUTIL_check_and_get_normalize_vector(out, nullptr, out) == kOk) {
            dirValid = 1;
            result = 1;
        } else {
            result = 1;
        }
    } else {
        // `bne s1,v0(=5)` is PLAIN: the delay slot `addiu v0,zero,1` runs on both
        // arms, so a mode outside 1..5 leaves v0 = 1 and s4 = 0.
        result = 1;
        if (dirMode == 5) {
            // build (E0, E4, E8, 1.0f) at sp+0x10 and copy it down to
            // sp+0x00 as two doublewords, then convert in place.
            spQuad[0] = s2->dirValueX;
            spQuad[1] = s2->dirValueY;
            spQuad[2] = s2->dirValueZ;
            spQuad[3] = 1.0f;
            ::manager::GAMEUTIL_convert_from_lw_to_game_coord(spQuad);

            GAMEUTIL_get_add_cur_stage_ofst_position(spQuad, spQuad);

            // out.xyz = sp.xyz - srcA.xyz, out.w = sp.w
            const vec4f vf5 = load(spQuad);
            const vec4f vf6 = load(srcA);
            store(out, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});

            const int32_t n = ::manager::GAMEUTIL_check_and_get_normalize_vector(out, nullptr, out);
            dirValid = ((n ^ 1) == 0) ? 1 : 0;
            result = 1;
        }
    }

    // `bne s4,v0` -- v0 is 1 on EVERY path that reaches here, so this is `s4 == 1`.
    if (dirValid == result) {
        result = ::manager::GAMEUTIL_is_yaw_pitch_get_direction(out);
        dirValid = result;
    }

    if (dirValid == 0) {
        store(out, load(s6->defaultDir));
        result = reinterpret_cast<const int32_t&>(s6->defaultDir[0]);
    }

    return result;
}

inline std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                                  bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                                  bool addTarget);

// Exact port of computeSteeredPositionOffset (RETAIL GAMECORE 0x401DDC08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BFA28 -- retail control block and CAM target offsets
// UPGRADED: mods -- computeSteeredPositionOffset is hookable
// UNRECOVERABLE: nothing here.  The function takes no float arguments, so the cross-pool
// ordering ambiguity that applies to mixed int/float signatures does not arise.
// ---------------------------------------------------------------------------
inline int32_t computeSteeredPositionOffset(void* dynamicsOut, int32_t unread, uint8_t* cameraWork,
                                            const float* fromPos, const float* toPos, void* cameraman) {
    AOM_MOD_HOOK(computeSteeredPositionOffset, dynamicsOut, unread, cameraWork, fromPos, toPos, cameraman);
    using namespace vu0;

    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(288, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_sp);
    std::uint8_t* const rayEnd = sp;
    float* const toDir = reinterpret_cast<float*>(sp + 0x10);
    float* const stepVec = reinterpret_cast<float*>(sp + 0x20);
    std::uint8_t* const dynamics = sp + 0x30;
    std::uint8_t* const hitRec = sp + 0x60;
    float* const spB0 = reinterpret_cast<float*>(sp + 0xb0);

    uint8_t* const s4 = cameraWork;
    ::gamecore::CameraControlBlock* const s4Obj = reinterpret_cast<::gamecore::CameraControlBlock*>(s4);
    char* const distToLookAt = reinterpret_cast<char*>(&s4Obj->distToLookAt);
    uint8_t* const camTarget = reinterpret_cast<std::uint8_t*>(&s4Obj->camTarget);
    const int32_t kOk = 1;
    bool stepBuilt = false;

    // sp+176 = 1.0f (the `swc1 f0,176(sp)` is the jal's
    // delay slot, so it stores the literal, not the call's result).
    spB0[0] = 1.0f;
    *reinterpret_cast<void**>(&spB0[1]) = dynamicsOut;

    const float rewindBeginDist = ::get_rewind_begin_dist_to_target_camera_dist_to_look_at(1.0f, distToLookAt);
    // `mov.s f20,f0` is the NEXT jal's delay slot, so f20 captures the PREVIOUS
    // f0 -- the call above -- not is_acting's result.
    const float f20_step = rewindBeginDist;

    if (::is_acting_rewind_camera_dist_to_look_at(distToLookAt) == 1) {
        // sp+16 = toPos - fromPos, xyz only (vsub.xyz keeps the dest
        // w, i.e. toPos.w).
        {
            const vec4f vf5 = load(toPos);
            const vec4f vf6 = load(fromPos);
            const vec4f d = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w};
            store(toDir, d);
        }
        // normalize in place, length -> sp+176 (a0 = a2 = sp+16 is deliberate).
        const int32_t normOk = ::manager::GAMEUTIL_check_and_get_normalize_vector(toDir, spB0, toDir);
        // `bne v0,s5` with `lwc1 f0,176(sp)` in the delay slot: the
        // reload ALWAYS happens, so the length is read even on the reject path.
        const float steerLen = spB0[0];
        // the step only applies while the length is still under the
        // rewind step distance.
        if (normOk == kOk && steerLen < f20_step) {
            // v1 = the BITS of f20, qmtc2 into vf6, then
            // vmulbc.xyz.x -- only vf6.x is consumed, so only the low word matters.
            {
                const vec4f vf5 = load(toDir);
                vec4f vf6 = VF00;
                vf6.x = f20_step;                        // qmtc2 v1,vf6 (low word)
                store(stepVec, vmulbc_xyz_x(vf5, vf6));  // vmulbc.xyz.x vf5,vf5,vf6
            }
            // sp+0 = fromPos + scaled, xyz only (w = fromPos.w).
            {
                const vec4f vf5 = load(fromPos);
                const vec4f vf6 = load(stepVec);
                store(rayEnd, vadd_xyz(vf5, vf6));
            }
            stepBuilt = true;
        }
    }

    // `bnel s6,zero` (LIKELY -- its exception-object load runs only when
    // taken, and the fall-through repeats it).  When no step was
    // built, the ray end is a full 128-bit copy of *toPos, w included.
    if (!stepBuilt) {
        store(rayEnd, load(toPos));
    }
    const uint32_t t2_exceptionObj = s4Obj->camTarget.ridingObj;

    // EIGHT integer arguments --
    //   a0 = sp+96 (result), a1 = s1 (ray start), a2 = sp+0 (ray end), a3 = s8 (cameraman),
    //   t0 = 0, t1 = 0, t2 = *(s7+0x2C8) (exception object), t3 = 1 (add target).
    const std::int64_t hit =
        ::gamecore::camera_collision_check_direct(hitRec, const_cast<float*>(fromPos), rayEnd, cameraman,
                                                  false,  // t0 = 0
                                                  false,  // t1 = 0
                                                  t2_exceptionObj,
                                                  true);  // t3 = 1

    const bool s0_noHit = hit < 1;
    if (s0_noHit) {
        return kOk;
    }

    ::manager::ConvertFromCollisionPointToDynamics(dynamics, hitRec);

    if (::is_acting_rewind_camera_dist_to_look_at(distToLookAt) == 1) {
        // squared distance from fromPos to the hit point.
        // vsub is the FULL .xyzw form here; the dot3 is vmul.xyz then two vaddbc into .x.
        const vec4f vf5 = load(fromPos);
        const vec4f vf6 = load(dynamics);
        const vec4f vf7 = vsub(vf5, vf6);     // vsub.xyzw
        const float distSq = dot3(vf7, vf7);  // vmul.xyz, vaddbc.x.y, vaddbc.x.z
        // threshold = (the steer length now in sp+176) squared.
        const float lenNow = spB0[0];
        const float thresholdSq = lenNow * lenNow;
        // `bc1tl` is LIKELY and branches AWAY on TRUE: the success tail runs when
        // the hit is NOT closer than the step, i.e. !(distSq < thresholdSq).
        if (!(distSq < thresholdSq)) {
            ::end_rewind_camera_dist_to_look_at(distToLookAt);
            // One argument, not two.
            ::manager::GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(
                s4 + static_cast<int>(offsetof(::gamecore::CameraControlBlock, targetVisibility)) + 0x110);
            return kOk;
        }
    }

    // CopyCollisionDynamics(the spilled a0, sp+48); its delay slot zeroes s5, and
    // the function returns that zero.
    ::manager::CopyCollisionDynamics(reinterpret_cast<int32_t*>(*reinterpret_cast<void**>(&spB0[1])),
                                     reinterpret_cast<const int64_t*>(dynamics));
    return 0;
}

inline int32_t act_horse_look_at_ofst_decrease_camera_place_status(const char* placeStatus);
inline int32_t act_look_at_ofst_cut_camera_place_status(uint8_t* placeStatus);
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);
inline int32_t CAM_is_need_obstacle_avoid_ofst(void* cameraObj);
inline float updateCameraLookAtVsOffset(::gamecore::CameraTargetOffset* targetOffset, void* targetingState,
                                        ::gamecore::CameraControlBlock* cameraWork, float camParam);

// Exact port of hasTargetOffsetSideBlend (RETAIL GAMECORE 0x401E2510), unnamed FUN_401e2510
// Name invented: not in the binary
inline bool hasTargetOffsetSideBlend(const float* offsetParams, const ::gamecore::CameraControlBlock* ctrl) {
    const ::gamecore::SCameraModeCommonParam* const record = ctrl->commonParam.get();
    if (record->defaultAngleMode == ::gamecore::kCameraDefaultAngleStageStart) {
        return false;
    }
    const float vsSideScaled = offsetParams[2];
    if (vsSideScaled < 0.0f || 0.0f < vsSideScaled) {
        return true;
    }
    const float sideScaled = offsetParams[4];
    return sideScaled < 0.0f || 0.0f < sideScaled;
}

// Exact port of updateTargetOffsetSpringPosition (RETAIL GAMECORE 0x401DE780), unnamed FUN_401de780
// Name invented: not in the binary
// Retail form of the preview-only transformScaleAndClamp (0x401C3A58): the offset lands in
// work+0x60, a side-blend copy in work+0x70, and a spring at work+0x90 scales the 3D spring's parameters.
inline void updateTargetOffsetSpringPosition(uint8_t* out, ::gamecore::CameraTargetOffset* work,
                                             ::gamecore::CameraTargetingState* initOut, const uint8_t* src,
                                             ::gamecore::CameraControlBlock* ctrl, uint8_t* gameCam,
                                             const float* basis1, const float* basis2, const float* basisZ,
                                             bool didInit, float /*f12*/, float dt) {
    using namespace vu0;

    const float lookAtScale = ::gamecore::updateCameraLookAtVsOffset(work, initOut, ctrl, dt);
    const ::gamecore::SCameraModeCommonParam* const record = ctrl->commonParam.get();

    float vsSideScaled = ctrl->modeLocalParam[2];
    float sideScaled = ctrl->modeLocalParam[4];
    if (record->targetOfstPlaceReduce == 1) {
        char* const placeStatus = reinterpret_cast<char*>(&ctrl->placeStatus);
        if (::gamecore::act_look_at_ofst_cut_camera_place_status(reinterpret_cast<uint8_t*>(placeStatus)) == 1) {
            sideScaled = 0.0f;
            vsSideScaled = 0.0f;
        } else if (::gamecore::act_horse_look_at_ofst_decrease_camera_place_status(placeStatus) == 1 &&
                   ::gamecore::GAMEUTIL_get_riding_horse_object(ctrl->camTarget.targetObj) != 0) {
            sideScaled *= 0.5f;
            vsSideScaled *= 0.5f;
        }
    }

    const float scale1 = ctrl->baseLookAt.viewHalfWidth;
    const float scale2 = ctrl->baseLookAt.viewHalfHeight;
    alignas(16) float vec[4];
    vec[0] = ::vu0::ps2_fadd(
        ::vu0::ps2_fmul(lookAtScale, ::vu0::ps2_fadd(ctrl->modeLocalParam[1], ::vu0::ps2_fmul(vsSideScaled, scale1))),
        ::vu0::ps2_fadd(ctrl->modeLocalParam[3], ::vu0::ps2_fmul(sideScaled, scale1)));
    vec[1] = ::vu0::ps2_fadd(ctrl->modeLocalParam[5], ::vu0::ps2_fmul(ctrl->modeLocalParam[6], scale2));
    vec[2] = 0.0f;
    vec[3] = 0.0f;

    // Clamp |x| and |y| to the param record's +0x44/+0x48 limits, keeping the sign; a negative limit
    // disables its axis.
    if (work->nearObstacle == 1) {
        const float limX = record->offsetLimitX;
        if (0.0f <= limX) {
            const float x = vec[0];
            if (x < 0.0f ? limX < -x : limX < x)
                vec[0] = (0.0f <= x) ? limX : -limX;
        }
        const float limY = record->offsetLimitY;
        if (0.0f <= limY) {
            const float y = vec[1];
            if (y < 0.0f ? limY < -y : limY < y)
                vec[1] = (0.0f <= y) ? limY : -limY;
        }
    }

    ::manager::GAMEUTIL_get_offset_position_by_option_space(&work->offset[0], ::ZeroPoint, vec, 1, basis1, basis2,
                                                            basisZ);

    float springTarget = 1.0f;
    if (hasTargetOffsetSideBlend(ctrl->modeLocalParam, ctrl) == 1) {
        vec[0] = vec[0] * work->spring160.value;
        ::manager::GAMEUTIL_get_offset_position_by_option_space(&work->blendedOffset[0], ::ZeroPoint, vec, 1, basis1,
                                                                basis2, basisZ);
        springTarget = ::manager::GAMEUTIL_get_interp_value(1.0f, initOut->sideSpringScale, work->spring160.value);
    } else {
        std::memcpy(work->blendedOffset, work->offset, 16);
    }

    doit_double_spring_interp_cntrl(reinterpret_cast<uint8_t*>(work) + 0x90, springTarget, dt, 0);
    const float springScale = work->sideBlendRatio;

    ::manager::set_param_double_spring_interp_common(springScale * initOut->springK1, springScale * initOut->maxSpeed1,
                                                     springScale * initOut->springK2, -1.0f,
                                                     reinterpret_cast<float*>(work));
    doit_double_spring_interp_cntrl3D(reinterpret_cast<uint8_t*>(work),
                                      reinterpret_cast<uint8_t*>(&work->blendedOffset[0]), didInit, dt);
    store(out, vadd_xyz(load(src), load(work->springOffset)));
}

// Exact port of updateTargetOffsetObstacleHeight (RETAIL GAMECORE 0x401E2420), unnamed FUN_401e2420
// Name invented: not in the binary
// Retail form of the preview-only calculateCameraPositionWithOffset (0x401C3EE8): fixed spring
// parameters instead of the targeting state's, at work+0x40.
inline void updateTargetOffsetObstacleHeight(uint8_t* out, ::gamecore::CameraTargetOffset* work, const uint8_t* src,
                                             const float* /*a3*/, ::gamecore::CameraControlBlock* ctrl,
                                             uint8_t* gameCam, bool didInit, float distRatio, float dt) {
    float target = 0.0f;
    if (::gamecore::CAM_is_need_obstacle_avoid_ofst(gameCam) == 1) {
        const ::gamecore::SCameraNormalModeParam* const rec1e0 =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraNormalModeParam>(
                reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->ctrl2C44.modeParam);
        target = distRatio * ctrl->obstacleAvoidCntrl.height * rec1e0->obstacleAvoidOfstScale;
    }
    std::memcpy(out, src, 16);
    ::manager::set_param_double_spring_interp_common(5.0f, -1.0f, 2.5f, -1.0f,
                                                     reinterpret_cast<float*>(work->spring40));
    doit_double_spring_interp_cntrl(work->spring40, target, dt, didInit);
    *reinterpret_cast<float*>(out + 4) = *reinterpret_cast<const float*>(out + 4) + work->obstacleHeightOfst;
}

// Exact port of CAM_doit_target_offset (RETAIL GAMECORE 0x401DE160)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BFC08 -- CAM_reset_target_offset on reset, two retail steps replace the three preview ones
// UPGRADED: mods -- CAM_doit_target_offset is hookable
inline void CAM_doit_target_offset(::gamecore::CameraTargetOffset* work, uint8_t* targetGeom, uint8_t* gameCam,
                                   uint8_t* extraData, float angleParam) {
    AOM_MOD_HOOK(CAM_doit_target_offset, work, targetGeom, gameCam, extraData, angleParam);
    ::gamecore::CameraControlBlock* const targetGeomObj = reinterpret_cast<::gamecore::CameraControlBlock*>(targetGeom);
    using namespace vu0;

    const float* const approachVec = &targetGeomObj->camData[1].direction[0];
    bool didInit = false;

    const int32_t isReset = ::is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(gameCam));
    if (isReset == 1) {
        CAM_reset_target_offset(work);
        if (::act_camera_cutout_game_camera_param_manager(
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                    &reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->paramManager)),
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(gameCam))) != isReset) {
            return;
        }
        didInit = true;
    }

    ::acquireTargetByProximity(work, targetGeomObj, extraData);

    alignas(16) float rotMat[16] = {};  // sp+0x70
    ::manager::iosRotMatrixAxis(rotMat, approachVec, 1, targetGeomObj->rollSpring.value);

    alignas(16) float crossVec[4];  // sp+0xB0
    {
        const vec4f c1 = cross3(load(::YUnitVector), load(approachVec));
        store(crossVec, c1);
        const vec4f reload = load(crossVec);
        store(crossVec, vmove_xyz(reload, vmulq(reload, vrsqrt(VF00.w, dot3(reload, reload)))));
    }
    alignas(16) float basis1[4];  // sp+0x10
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(basis1),
                                *reinterpret_cast<const ::kernel::Mat4*>(rotMat),
                                *reinterpret_cast<const ::kernel::Mat4*>(crossVec));
    alignas(16) float crossVec2[4];  // sp+0xC0
    store(crossVec2, cross3(load(approachVec), load(crossVec)));
    alignas(16) float basis2[4];  // sp+0x20
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(basis2),
                                *reinterpret_cast<const ::kernel::Mat4*>(rotMat),
                                *reinterpret_cast<const ::kernel::Mat4*>(crossVec2));

    alignas(16)::gamecore::CameraTargetingState initOut;  // sp+0x30
    ::initCameraTargetingState(reinterpret_cast<uint32_t*>(&initOut), reinterpret_cast<uintptr_t>(work),
                               reinterpret_cast<uintptr_t>(targetGeom), reinterpret_cast<uintptr_t>(gameCam));

    float farVal;
    std::memcpy(&farVal, &initOut.farDist, sizeof(farVal));
    const float distRatio = ::manager::GAMEUTIL_get_dist_ratio(targetGeomObj->smoothLookAtDist, 0.5f, farVal);

    uint8_t* const offsetOut = reinterpret_cast<uint8_t*>(work->totalOffset);
    store(offsetOut, load(::ZeroVector));

    updateTargetOffsetSpringPosition(offsetOut, work, &initOut, offsetOut, targetGeomObj, gameCam, basis1, basis2,
                                     approachVec, didInit, distRatio, angleParam);
    updateTargetOffsetObstacleHeight(offsetOut, work, offsetOut, reinterpret_cast<const float*>(&initOut),
                                     targetGeomObj, gameCam, didInit, distRatio, angleParam);
}
}  // namespace gamecore
