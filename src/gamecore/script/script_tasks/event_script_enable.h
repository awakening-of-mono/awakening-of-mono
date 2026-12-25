#pragma once
#include "../../camera/game_camera_struct.h"
#include "script_tasks_boss_decls.h"
#include "../../camera/cameraman_struct.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::ZeroPoint, ::ZUnitVector
#include "../../game_util/status_manager.h"  // gamecore::StatusManager, gamecore::GAMEUTIL_get_status_continue_time_status_manager -- safe to include (data struct + leaf accessors only), same choice camera/camera/camera_default_angle_and_dist_to_look_at.h:8 already made
#include "../../camera/camera_control_block_struct.h"

inline void copyObjPosDirToResult(uint8_t* dest, uint8_t* source);
inline int32_t checkProximityWithTimeAccumulation(uint8_t* playerObj, ::gamecore::CameraControlBlock* targetObj,
                                                  float deltaTime);

namespace gamecore {
bool CAM_is_visible_now_target_visibility(const char* visWork);
int32_t CAM_is_return_cam_posi_target_visibility(const char* visWork);
int64_t camera_invisible_collision_check_direct_by_exception_obj(void* resultOut, void* rayStart, void* rayEnd,
                                                                 void* cameraman, void* exceptionObj, bool addTarget);
}  // namespace gamecore
bool is_safety_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);
uint32_t CAM_get_target_riding_obj(const void* obj);

// Exact port of checkDefaultAngleVisibility (RETAIL GAMECORE 0x401D8018), unnamed FUN_401ba4f8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA4F8 -- retail game camera (+0x1360/+0x1364/+0x2C44) and control block offsets
// UPGRADED: mods -- checkDefaultAngleVisibility is hookable
extern "C" inline int32_t checkDefaultAngleVisibility(uint8_t* result, uint8_t* obj, uint8_t* gameCam,
                                                      uint8_t* targetWork) {
    AOM_MOD_HOOK(checkDefaultAngleVisibility, result, obj, gameCam, targetWork);
    const ::gamecore::GameCamera* const gc = reinterpret_cast<const ::gamecore::GameCamera*>(gameCam);
    ::gamecore::CameraControlBlock* const objObj = reinterpret_cast<::gamecore::CameraControlBlock*>(obj);
    uint8_t* const posA = reinterpret_cast<std::uint8_t*>(&objObj->targetVisibility);
    ::gamecore::CameraDistToLookAt* const rewind = reinterpret_cast<::gamecore::CameraDistToLookAt*>(
        result - offsetof(::gamecore::CameraDistToLookAt, rewindStatus));

    int32_t resultState = rewind->rewindStatus;                                // 0x401BA524
    bool goStraightToCall = (resultState == ::gamecore::kCameraRewindActive);  // 0x401BA528
    bool skipCallEntirely = false;

    if (!goStraightToCall) {
        int32_t gc13b8 = gc->prevMode;
        int32_t* statePtr = nullptr;
        bool haveStatePtr;
        if (gc13b8 == ::gamecore::kGameCameraModeNormal) {
            statePtr = ::kernel::ps2mem::ps2ptr<int32_t>(gc->ctrl2C44.modeParam);
            haveStatePtr = true;
        } else {
            int32_t gc13b4 = gc->curMode;
            if (gc13b4 != ::gamecore::kGameCameraModeNormal) {
                goStraightToCall = true;  // 0x401BA544
                haveStatePtr = false;
            } else {
                statePtr = ::kernel::ps2mem::ps2ptr<int32_t>(gc->ctrl2C44.modeParam);
                haveStatePtr = true;
            }
        }
        if (haveStatePtr) {
            int32_t v1check =
                reinterpret_cast<::gamecore::SCameraNormalModeParam*>(statePtr)->returnVisibilityCheck;  // 0x401BA550
            if (v1check != 1) {
                skipCallEntirely = true;  // 0x401BA554 -> L5B0
            }
            // else falls through to the call, same as goStraightToCall's target.
        }
    }

    if (!skipCallEntirely) {
        // 0x401BA55C
        int32_t camResult = ::gamecore::CAM_is_return_cam_posi_target_visibility(reinterpret_cast<const char*>(posA));
        if (camResult == 1) {
            return 1;  // 0x401BA568 -> L614 (early return, v0 == camResult == 1)
        }

        // 0x401BA570
        bool visibleNow = ::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(posA));
        if (!visibleNow) {
            // 0x401BA580
            bool safe = ::is_safety_camera_default_angle(&objObj->defaultAngle);
            if (!safe) {
                return 2;  // 0x401BA588 -> L610
            }
            // 0x401BA590
            float continueTime =
                ::gamecore::GAMEUTIL_get_status_continue_time_status_manager(objObj->targetVisibility.status);
            if (continueTime >= 3.0f) {  // 0x401BA598-5A4: hi16=0x4040 -> 3.0f
                return 2;                // 0x401BA5A4 -> L610
            }
            // else falls through to L5B0 below.
        }
        // else (visibleNow): 0x401BA578 branches straight to L5B0 below.
    }

    int32_t gcModeAtTail = gc->curMode;
    if (gcModeAtTail != ::gamecore::kGameCameraModeNormal) {
        return 0;  // 0x401BA5B4 -> L610
    }

    // 0x401BA5BC-5C4
    int32_t* p2c54b = ::kernel::ps2mem::ps2ptr<int32_t>(gc->ctrl2C44.modeParam);
    int32_t stateVal = reinterpret_cast<::gamecore::SCameraNormalModeParam*>(p2c54b)->visibleNowCheck;
    if (stateVal != 1) {
        return 0;  // 0x401BA5C4 -> L610
    }

    // 0x401BA5CC-5D8
    bool visibleNow2 = ::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(posA));
    int32_t s2 = visibleNow2 ? 1 : 0;
    if (s2 != stateVal) {
        return 0;  // 0x401BA5D8 -> L610
    }

    uint32_t ridingObj = ::CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&objObj->camTarget));

    // 0x401BA5EC: sp+0, an 80-byte scratch region (the untouched part of this function's own
    // 128-byte frame: bytes 0-79, since s0..s4/ra occupy 80-127) that this function never
    // reads back itself -- it only hands the address to the callee as an out-param.
    alignas(16) uint8_t resultBuf[0x50];

    // 0x401BA5FC: a0=sp, a1=s1(posA), a2=s3+96(obj+96), a3=s4(targetWork, forwarded), t0=the
    // riding-object handle above, t1=1 (addTarget=true, literal in the jal's own delay slot).
    int64_t hit = ::gamecore::camera_invisible_collision_check_direct_by_exception_obj(
        resultBuf, posA, obj + 0x60, targetWork, reinterpret_cast<void*>(static_cast<uintptr_t>(ridingObj)), true);
    if (hit != s2) {
        return 0;  // 0x401BA604 -> L610
    }

    return 2;  // 0x401BA60C -> L610
}

namespace gamecore {

// Exact port of setEventScriptEnable (RETAIL GAMECORE 0x401BB000)
// UPGRADED: mods -- setEventScriptEnable is hookable
inline void setEventScriptEnable(uint32_t enable) {
    AOM_MOD_HOOK(setEventScriptEnable, enable);
    g_eventScriptEnable = enable;
}

inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);

// Exact port of checkEventDistanceState (RETAIL GAMECORE 0x401D7BD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA0B8 -- visibility +0x520; the mode-local threshold is at +0x14
// UPGRADED: mods -- checkEventDistanceState is hookable
inline void checkEventDistanceState(uint8_t* result, uint8_t* obj, float deltaTime, uint8_t* gameCam,
                                    uint8_t* targetWork) {
    AOM_MOD_HOOK(checkEventDistanceState, result, obj, deltaTime, gameCam, targetWork);
    ::gamecore::CameraControlBlock* const objObj = reinterpret_cast<::gamecore::CameraControlBlock*>(obj);
    ::gamecore::CameraDistToLookAt* const rewind = reinterpret_cast<::gamecore::CameraDistToLookAt*>(
        result - offsetof(::gamecore::CameraDistToLookAt, rewindStatus));
    using namespace vu0;

    // 0x401ba0f0, truetarget=0x401cda80 -> is_reset_or_lws_movie_or_cutout_game_camera(gameCam).
    int32_t state_check = ::is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(gameCam));

    // 0x401ba0f8 `bnel v0,s4(=1),0x401ba140` [likely]: branches to the "check result state"
    // logic when v0 != 1; falls through to the init-state-0 block when v0 == 1. INVERTED vs
    // the placeholder's `if (state_check != 1)`.
    if (state_check == 1) {
        // Initialize state 0 (0x401ba100-0x401ba13c).
        rewind->rewindStatus = ::gamecore::kCameraRewindIdle;
        rewind->rewindBeginDistToTarget = 1.0f;
        rewind->rewindWaitTime = 0.0f;

        // 0x401ba108/110 truetarget=ZeroPoint (reloc sym.addr 0x33080 is +0x10 stale; the NAME
        // is authoritative) -> result+16. 0x401ba118/120 truetarget=ZUnitVector -> result+32.
        store(rewind->savedLookAt, load(::ZeroPoint));
        rewind->visibleTime = 0.0f;
        store(rewind->savedDirection, load(::ZUnitVector));
        return;
    }

    // Check result state
    uint32_t result_state = static_cast<uint32_t>(rewind->rewindStatus);

    if (result_state < static_cast<uint32_t>(::gamecore::kCameraRewindActive)) {
        // State 0 or 1 processing.
        // vaddr=0x401ba154/0x401ba200, truetarget=0x401ba4f8 (called twice from this function).
        int32_t process_result = ::checkDefaultAngleVisibility(result, obj, gameCam, targetWork);

        if (process_result == 0) {
            rewind->rewindWaitTime = 0.0f;
            return;
        }

        // Update time accumulator
        float time = rewind->rewindWaitTime;
        time += deltaTime;
        rewind->rewindWaitTime = time;

        // Check state transition conditions
        uint8_t* obj_580 = reinterpret_cast<std::uint8_t*>(&objObj->targetVisibility);
        uint32_t cond_b0 = static_cast<uint32_t>(objObj->targetVisibility.collisionInfoB0.state);

        bool should_transition = false;
        if (process_result == 1) {
            if (cond_b0 != ::gamecore::kDynCollisionInfoOffPlane) {
                float threshold = objObj->modeLocalParam[0];
                should_transition = threshold <= time;  // c.ole.s f0,f12
            } else {
                should_transition = true;
            }
        } else {
            should_transition = true;
        }

        if (!should_transition) {
            rewind->rewindStatus = ::gamecore::kCameraRewindWaiting;  // 0x401d7cc4 bnel slot
            return;
        }

        // Transition to state 2
        rewind->rewindStatus = ::gamecore::kCameraRewindActive;

        // VU0: Compute distance between obj+0x60 and the target visibility
        uint8_t* pos_a = reinterpret_cast<std::uint8_t*>(&objObj->camData[0]);  // obj+96
        uint8_t* pos_b = obj_580;

        vec4f vf5 = load(pos_a);                             // lqc2 vf5, 0(v1)
        vec4f vf6 = load(pos_b);                             // lqc2 vf6, 0(a1)
        vec4f vf7 = vsub(vf5, vf6);                          // vsub.xyzw vf7, vf5, vf6
        float length = ::vu0::vsqrt(::vu0::dot3(vf7, vf7));  // 0x401ba1d0 vsqrt Q,vf7w

        rewind->rewindBeginDistToTarget = length;  // swc1 f0, 8(s0)

        // vaddr=0x401ba1e8, truetarget=0x401ba730 -> ::copyObjPosDirToResult(result, obj).
        ::copyObjPosDirToResult(result, obj);

        rewind->rewindWaitTime = 0.0f;
        return;
    }

    // State >= 2 processing.
    // vaddr=0x401ba200, truetarget=0x401ba4f8 (same callee as the state<2 branch above).
    //
    // UNRECOVERABLE: this call's 4th argument (a3, "targetWork" in checkDefaultAngleVisibility's own
    // signature) is not statically determinable. 0x401ba204's delay slot sets only a2
    // (`daddu a2,s2,zero`); nothing between the first call's own a3 setup (0x401ba148
    // `daddu a3,s3,zero`) and this second jal re-touches the a3 register, and a3 is
    // caller-saved -- checkDefaultAngleVisibility itself (see its declaration comment above) reads its
    // incoming a3 into s4 and forwards it into a NESTED call on one data-dependent branch, so
    // by the time the first call returns here, the physical a3 register holds whatever that
    // nested call chain last left in it, not `targetWork`. Which branch runs is gated on
    // runtime object state (obj/result fields), not on anything decidable from the
    // disassembly alone, so there is no way to derive the true value from static analysis.
    // Choice made: pass `targetWork` again (the value this exact argument slot held, correctly,
    // one call earlier) as the least-arbitrary substitute, consistent with "prefer whatever
    // keeps existing call sites consistent." A future full re-port of checkDefaultAngleVisibility that
    // proves this branch is unreachable from this call site (or is a genuine no-op on it)
    // would settle this for good.
    int32_t final_result = ::checkDefaultAngleVisibility(result, obj, gameCam, targetWork);

    if (final_result != 0) {
        // 0x401ba230 `j 0x401ba730` -- a TAIL CALL (not jal), matching the epilogue running
        // first (s0..s4/ra/f20 restored at 0x401ba214-2c) before the jump.
        ::copyObjPosDirToResult(result, obj);
        return;
    }

    final_result = ::checkProximityWithTimeAccumulation(result, objObj, deltaTime);
    if (final_result == 1) {
        rewind->rewindStatus = ::gamecore::kCameraRewindIdle;
    }
}
}  // namespace gamecore
