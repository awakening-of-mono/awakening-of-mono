#pragma once
#include "../../manager/collision/collision_point_struct.h"
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "camera_decls.h"
#include "cameraman_struct.h"

#include <cstring>  // std::memcpy -- the 128-bit `sq` stores in initCameraSlopeControl
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/camera/camera_region_struct.h"
#include "camera_manage_object_struct.h"
#include "camera_control_block_struct.h"
#include "camera_slope_cntrl_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// GAMEUTIL_constructor_col_plane_info_filter (0x401096D0): gamecore:: in
// game_util/col_plane_info_filter.h.
namespace gamecore {
inline void GAMEUTIL_constructor_col_plane_info_filter(char* work);
}

inline void resetCameraPlaceStatusWork(uintptr_t obj);  // body: camera_candidate_select.h

// Exact port of init_camera_place_status (RETAIL GAMECORE 0x401D9DD8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB988 -- the manage object id at +0x10 starts at -1
// UPGRADED: mods -- init_camera_place_status is hookable
inline void init_camera_place_status(int32_t* placeStatus) {
    AOM_MOD_HOOK(init_camera_place_status, placeStatus);
    placeStatus[4] = -1;
    placeStatus[0] = 0;
    placeStatus[1] = 0;
    placeStatus[2] = 0;
    placeStatus[3] = 0;
    placeStatus[5] = 0;
    ::resetCameraPlaceStatusWork(reinterpret_cast<uintptr_t>(placeStatus));

    char* base = reinterpret_cast<char*>(placeStatus);
    ::gamecore::GAMEUTIL_constructor_col_plane_info_filter(base + 0xd0);
    ::gamecore::GAMEUTIL_constructor_col_plane_info_filter(base + 0x150);
}

// Exact port of doit_camera_place_status (RETAIL GAMECORE 0x401D9E28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB9D0 -- the explicit object is at +0x18
// UPGRADED: mods -- doit_camera_place_status is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the
// float source position among the three integer parameters is not decidable here -- every
// interleaving compiles identically. CHOICE, with its tie-breaker: the float goes FIRST, matching
// both functions this one forwards its arguments to (updateCameraCollisionPlane(float, uintptr_t
// x3) and selectBossContactPoint(float, uintptr_t x2)). Every future call site must agree.
//
// This fragment sits at GLOBAL scope while its callees live at gamecore:: and manager::, hence
// the root qualification.
inline void doit_camera_place_status(float deltaTime, int32_t* placeStatus, uintptr_t scriptCtx,
                                     uintptr_t forwardedCtx) {
    AOM_MOD_HOOK(doit_camera_place_status, deltaTime, placeStatus, scriptCtx, forwardedCtx);
    ::updateCameraCollisionPlane(deltaTime, reinterpret_cast<uintptr_t>(placeStatus), scriptCtx, forwardedCtx);

    // 401bba04 a0=s1 / 401bba08 a1=s0 / 401bba0c jal 0x401bb5b0 / 401bba10 mov.s f12,f20
    ::gamecore::selectBossContactPoint(deltaTime, reinterpret_cast<uintptr_t>(placeStatus), scriptCtx);

    int32_t mode = 0;       // s0
    int32_t statusObj = 0;  // s2, 401bb9f0 daddu s2,zero,zero
    int32_t manageObj = 0;  // s3, 401bba00 daddu s3,zero,zero

    const int32_t explicitObj = placeStatus[6];
    if (explicitObj != 0) {          // 401bba18 beq v0,zero -> 401bba30
        mode = 2;                    // 401bba1c (delay, ALWAYS runs)
        statusObj = explicitObj;     // 401bba20 daddu s2,v0,zero
        manageObj = statusObj;       // 401bba28 (delay)
        placeStatus[2] = statusObj;  // 401bba64 sw s2,8(s1)
    } else {
        const int32_t parentObj = placeStatus[3];  // 401bba30 lw v0,12(s1)
        if (parentObj == 0) {                      // 401bba34 beq v0,zero -> 401bba60
            mode = 0;                              // 401bba60 daddu s0,zero,zero
            placeStatus[2] = statusObj;            // 401bba64, statusObj still 0
        } else {
            mode = 1;  // 401bba3c addiu s0,zero,1
            manageObj = ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(parentObj))
                            ->layoutObj;  // 401bba44 lw s3,16(v0) (delay, ALWAYS runs)

            // 401bba48 bnel v0,s0 (s0 == 1): taken when the test does NOT return 1, and its
            // delay slot `sw s2,8(s1)` runs on that arm only; when it DOES return 1 the delay is
            // nullified and control falls into the boss fetch.
            if (::manager::is_parent_obj_boss_camera_region(parentObj) == 1) {
                statusObj = ::gamecore::GAMEUTIL_get_boss_obj();  // 401bba50 / 401bba5c
                placeStatus[2] = statusObj;                       // 401bba64
            } else {
                placeStatus[2] = statusObj;  // 401bba4c (delay), still 0
            }
        }
    }

    placeStatus[0] = mode;       // 401bba68 sw s0,0(s1)
    placeStatus[1] = manageObj;  // 401bba6c sw s3,4(s1)
}

// Exact port of get_place_status_camera_place_status (PREVIEW GAMECORE 0x401BBA90):
// UPGRADED: mods -- get_place_status_camera_place_status is hookable
inline int32_t get_place_status_camera_place_status(const int32_t* placeStatus) {
    AOM_MOD_HOOK(get_place_status_camera_place_status, placeStatus);
    return reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(placeStatus)->placeStatus;
}

// Exact port of get_manage_obj_camera_place_status (PREVIEW GAMECORE 0x401BBA98):
// UPGRADED: mods -- get_manage_obj_camera_place_status is hookable
inline int32_t get_manage_obj_camera_place_status(const char* placeStatus) {
    AOM_MOD_HOOK(get_manage_obj_camera_place_status, placeStatus);
    return reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(placeStatus)->manageObj;
}

namespace gamecore {
extern int DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel value (link_globals.cpp)
// Exact port of get_mode_condition_segment_camera_place_status (RETAIL GAMECORE 0x401D9EF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBAA0 -- the mode-condition segment is at +0x24 of its head
// UPGRADED: mods -- get_mode_condition_segment_camera_place_status is hookable
// Returns the segment DATA pointer and writes the segment COUNT to *resultOut: resultOut is
// GAMEUTIL_get_segment_num_and_data's own out-parameter (0x401BBAFC, a0 = s0), and its return
// is this function's (0x401BBB08 `daddu s1,v0`).
inline int32_t get_mode_condition_segment_camera_place_status(int32_t* resultOut, int32_t modeType,
                                                              int32_t placeStatus) {
    AOM_MOD_HOOK(get_mode_condition_segment_camera_place_status, resultOut, modeType, placeStatus);
    const uint8_t* const ps = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(placeStatus));
    *resultOut = 0;  // 401bbac0 (delay slot)

    uint32_t segHead;
    if (modeType == 1) {
        const uint32_t inner = static_cast<uint32_t>(
            reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(ps)->hitCameraRegion);    // 401bbac4
        segHead = ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(inner)->resource;  // 401bbacc
    } else if (modeType == 2) {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(ps)->manageObj)));  // 401bbadc
        const uint32_t list = lc->cameraTargetParams.addr;                                                   // 401bbae4
        if (list == 0)
            return 0;                                                                           // 401bbae8
        segHead = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(list));  // 401bbaf0
        if (segHead == 0)
            return 0;  // 401bbaf4
    } else {
        // 401bbb10: the SH_SCameraModeConditionParamNORMAL object itself (addiu, a DATA import).
        uint32_t def = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_SCameraModeConditionParamNORMAL"), def);
        // 401bbb14/20 trap (`break`) when the import is null or still the DldSysUndefSymbol
        // sentinel. Host choice for the trap: return 0 with the count left 0.
        if (def == 0 || def == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            return 0;
        *resultOut = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(def))->count);  // 401bbb28/2c
        return static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(def))->dataAdrs);  // 401bbb34
    }
    return ::manager::GAMEUTIL_get_segment_num_and_data(  // 401bbafc
        reinterpret_cast<int64_t>(resultOut),
        reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(segHead) +
                                          offsetof(::gamecore::SCameraManageObjectParam, modeConditionSegment)));
}

// Exact port of get_hit_camera_region_camera_place_status (PREVIEW GAMECORE 0x401BBB58):
// UPGRADED: mods -- get_hit_camera_region_camera_place_status is hookable
inline int32_t get_hit_camera_region_camera_place_status(const char* placeStatus) {
    AOM_MOD_HOOK(get_hit_camera_region_camera_place_status, placeStatus);
    return reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(placeStatus)->hitCameraRegion;
}

// Exact port of get_cutout_mode_manager_segment_camera_place_status (RETAIL GAMECORE 0x401D9FB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBB60 -- the cutout segment is at +0x1C of its head
// UPGRADED: mods -- get_cutout_mode_manager_segment_camera_place_status is hookable
inline int32_t get_cutout_mode_manager_segment_camera_place_status(int32_t* resultOut, int32_t* placeStatusPtr) {
    AOM_MOD_HOOK(get_cutout_mode_manager_segment_camera_place_status, resultOut, placeStatusPtr);
    int32_t result = 0;                  // 401bbb6c daddu s0,zero,zero
    int32_t modeType = *placeStatusPtr;  // 401bbb7c lw v1,0(a1)
    *resultOut = 0;                      // 401bbb84 sw zero,0(s1) -- delay slot, always

    if (modeType == 1) {
        // Mode 1: get from placeStatusPtr[3] + 0x14, then +0x18
        int32_t innerPtr = placeStatusPtr[3];  // 401bbb88 lw v0,12(a1)
        int32_t segmentPtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<uint32_t>(innerPtr))->resource);  // 401bbb8c
        return ::manager::GAMEUTIL_get_segment_num_and_data(  // 401bbb90 jal
            reinterpret_cast<int64_t>(resultOut),
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(segmentPtr)) +
                                              offsetof(::manager::CameraRegionResource, cutoutModeManagerSegment)));
    }
    if (modeType != 2) {
        return result;  // 401bbba4 bnel v1,v0(2) -> v0 = s0 = 0
    }
    // Mode 2: via character work
    ::manager::LayoutClass* charWork = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(placeStatusPtr[1])));                              // 401bbbac jal / 401bbbb0 lw a0,4(a1)
    int32_t segArray = static_cast<int32_t>(charWork->cameraTargetParams.addr);  // 401bbbb4 lw v0,424(v0)
    if (segArray == 0) {
        return result;  // 401bbbb8 beql v0,zero
    }
    int32_t segPtr = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(segArray));  // 401bbbc0 lw v0,0(v0)
    if (segPtr == 0) {
        return result;  // 401bbbc4 beq v0,zero
    }
    return ::manager::GAMEUTIL_get_segment_num_and_data(  // 401bbbcc jal
        reinterpret_cast<int64_t>(resultOut),
        reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(segPtr)) +
                                          offsetof(::gamecore::SCameraManageObjectParam, cutoutModeManagerSegment)));
}

// Exact port of get_cam_region_col_attr_camera_place_status (PREVIEW GAMECORE 0x401BBBF0):
// UPGRADED: mods -- get_cam_region_col_attr_camera_place_status is hookable
inline int32_t get_cam_region_col_attr_camera_place_status(uint64_t* flagsOut, const char* placeStatus) {
    AOM_MOD_HOOK(get_cam_region_col_attr_camera_place_status, flagsOut, placeStatus);
    const ::gamecore::CameraPlaceStatus* const ps = reinterpret_cast<const ::gamecore::CameraPlaceStatus*>(placeStatus);
    *flagsOut = ps->colPlaneInfoFilterD0.colAttr;
    return ps->colPlaneInfoFilterD0.exist;
}

// Exact port of get_on_boss_camera_col_attr_camera_place_status (PREVIEW GAMECORE 0x401BBC08):
// UPGRADED: mods -- get_on_boss_camera_col_attr_camera_place_status is hookable
inline int32_t get_on_boss_camera_col_attr_camera_place_status(uint64_t* flagsOut,
                                                               const ::gamecore::CameraPlaceStatus* placeStatus) {
    AOM_MOD_HOOK(get_on_boss_camera_col_attr_camera_place_status, flagsOut, placeStatus);
    *flagsOut = placeStatus->colPlaneInfoFilter150.colAttr;
    return placeStatus->colPlaneInfoFilter150.exist;
}

// Exact port of is_approach_rise_ok_camera_place_status (RETAIL GAMECORE 0x401DA078)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBC20 -- region attributes 3, 6 and 12 all block the rise
// UPGRADED: mods -- is_approach_rise_ok_camera_place_status is hookable
inline int32_t is_approach_rise_ok_camera_place_status(const ::gamecore::CameraPlaceStatus* placeStatus) {
    AOM_MOD_HOOK(is_approach_rise_ok_camera_place_status, placeStatus);
    if (placeStatus->colPlaneInfoFilterD0.exist != 1) {
        return 1;
    }
    const uint64_t attr = placeStatus->colPlaneInfoFilterD0.colAttr & ::manager::kCollisionAttrCamOptMask;
    if (attr == ::manager::kCollisionCamOptNoNearEdgeUp || attr == ::manager::kCollisionCamOptNoNearUpLookAtOfstCut ||
        attr == ::manager::kCollisionCamOptNoNearUp) {
        return 0;
    }
    return 1;
}

// Exact port of is_cliff_rise_ok_camera_place_status (RETAIL GAMECORE 0x401DA108)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBC60 -- gated on the common param word +0xFC; attributes 4 and 6 block
// UPGRADED: mods -- is_cliff_rise_ok_camera_place_status is hookable
inline int32_t is_cliff_rise_ok_camera_place_status(const ::gamecore::CameraPlaceStatus* placeStatus,
                                                    const int32_t* paramPtr) {
    AOM_MOD_HOOK(is_cliff_rise_ok_camera_place_status, placeStatus, paramPtr);
    const ::gamecore::SCameraModeCommonParam* const record =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(static_cast<uint32_t>(*paramPtr));
    if (record->cliffRiseEnable != 1) {
        return 0;
    }
    if (placeStatus->colPlaneInfoFilterD0.exist != 1) {
        return 1;
    }
    const uint64_t attr = placeStatus->colPlaneInfoFilterD0.colAttr & ::manager::kCollisionAttrCamOptMask;
    if (attr == ::manager::kCollisionCamOptNoEdgeCamUp || attr == ::manager::kCollisionCamOptNoNearEdgeUp) {
        return 0;
    }
    return 1;
}

// Exact port of act_local_vs_ofst_camera_place_status (RETAIL GAMECORE 0x401DA1D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBCA0 -- the common param flag is at +0x30
// UPGRADED: mods -- act_local_vs_ofst_camera_place_status is hookable
inline int32_t act_local_vs_ofst_camera_place_status(const ::gamecore::CameraPlaceStatus* placeStatus,
                                                     int32_t* paramPtr) {
    AOM_MOD_HOOK(act_local_vs_ofst_camera_place_status, placeStatus, paramPtr);
    int32_t innerPtr = *paramPtr;
    int32_t val2c =
        ::kernel::ps2mem::ps2ptr<::gamecore::SCameraModeCommonParam>(static_cast<uint32_t>(innerPtr))->actLocalVsOfst;

    if (val2c == 1) {
        return 1;
    }

    int32_t vald8 = placeStatus->colPlaneInfoFilterD0.exist;

    if (vald8 != 1) {
        return 0;
    }

    uint64_t vale0 = placeStatus->colPlaneInfoFilterD0.colAttr;
    uint64_t masked = vale0 & ::manager::kCollisionAttrCamOptMask;

    if (masked != ::manager::kCollisionCamOptLocalVsOfst) {
        return 0;
    }

    return 1;
}

// Exact port of initCameraSlopeControl (PREVIEW GAMECORE 0x401BBD08)
// Name invented: not in the binary
// UPGRADED: mods -- initCameraSlopeControl is hookable
inline void initCameraSlopeControl(uint8_t* slopeCntrl) {
    AOM_MOD_HOOK(initCameraSlopeControl, slopeCntrl);
    ::gamecore::CameraSlopeCntrl* const slope = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(slopeCntrl);
    slope->state = 0;
    slope->sweepCount = 0;
    slope->latchedYaw = 3.4028234663852886e+38f;
    slope->resultHeld = 0;
    slope->holdTimer = 0.0f;
    std::memcpy(slope->heldPos, ::ZeroPoint, 0x10);
    slope->heldRatio = 0.0f;
    slope->heldAngle = 0.0f;
    std::memcpy(slope->sweepStart, ::ZeroPoint, 0x10);
    std::memcpy(slope->sweepEnd, ::ZeroPoint, 0x10);
    std::memcpy(slope->basePos, ::ZeroPoint, 0x10);
    std::memcpy(slope->maxAnglePos, ::ZeroPoint, 0x10);
    slope->maxAngle = 0.0f;
    std::memcpy(slope->targetPos, ::ZeroPoint, 0x10);
    slope->reachRatio = 0.0f;
    slope->targetAngle = 0.0f;
    slope->riseAngleThreshold = 0.0f;
    slope->riseAngleScale = 1.0f;
    slope->riseSnapStep = 0.0f;
    slope->reach = 1.0f;
    slope->nearDistance = 1.0f;
    slope->sweepSteps = 5;
    std::memcpy(slope->sweepPoint, ::ZeroPoint, 0x10);
    std::memcpy(slope->sweepProbe, ::ZeroPoint, 0x10);
    slope->sweepHit = 0;
    std::memcpy(slope->sweepHitPos, ::ZeroPoint, 0x10);
    std::memcpy(slope->targetProbeFrom, ::ZeroPoint, 0x10);
    std::memcpy(slope->targetProbeTo, ::ZeroPoint, 0x10);
    slope->targetProbeValid = 0;
    std::memcpy(slope->targetProbePos, ::ZeroPoint, 0x10);
}

// Declarations for the two cross-file callees CAM_reset_slope_cntrl issues below, each at the
// effective scope its own definition occupies (see the SCOPES note in that function's header
// comment).  Namespace scope, and `inline` to match the definitions exactly.
namespace gamecore {

inline void GAMEUTIL_constructor_col_plane_info_filter(char* work);  // 0x401096D0
}  // namespace gamecore
namespace manager {
inline void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl);  // 0x402091D0
}  // namespace manager

// Exact port of CAM_reset_slope_cntrl (PREVIEW GAMECORE 0x401BC7B8)
// UPGRADED: mods -- CAM_reset_slope_cntrl is hookable
inline void CAM_reset_slope_cntrl(uint8_t* slopeCntrl) {
    AOM_MOD_HOOK(CAM_reset_slope_cntrl, slopeCntrl);
    ::gamecore::CameraSlopeCntrl* const slope = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(slopeCntrl);
    ::manager::constructor_double_spring_interp_cntrl(1.0e-4f, reinterpret_cast<float*>(slopeCntrl));

    // 401bc7d8..401bc7f8: seven `sw zero` into slopeCntrl+0x20..+0x38.  Disjoint from the
    // 0x00..0x1c the double-spring constructor writes, so the ordering above is observable
    // only through that call, never through these stores.
    slope->groundSlopeAngle = 0.0f;
    slope->slopePitch = 0.0f;
    slope->directionWeight = 0.0f;
    slope->riseAngle = 0.0f;
    slope->risePitch = 0.0f;
    slope->riseRatio = 0.0f;
    slope->pitchAngle = 0.0f;

    ::gamecore::GAMEUTIL_constructor_col_plane_info_filter(reinterpret_cast<char*>(&slope->filter40));
    ::gamecore::GAMEUTIL_constructor_col_plane_info_filter(reinterpret_cast<char*>(&slope->filterC0));

    initCameraSlopeControl(slopeCntrl);
}

// Exact port of CAM_get_interp_slope_pitch_ofst (PREVIEW GAMECORE 0x401BC818)
// return -*(float*)(slopeCntrl+0x1c);
// UPGRADED: mods -- CAM_get_interp_slope_pitch_ofst is hookable
inline float CAM_get_interp_slope_pitch_ofst(const char* slopeCntrl) {
    AOM_MOD_HOOK(CAM_get_interp_slope_pitch_ofst, slopeCntrl);
    const ::gamecore::CameraSlopeCntrl* const slope = reinterpret_cast<const ::gamecore::CameraSlopeCntrl*>(slopeCntrl);
    return -slope->spring.value;
}

namespace gamecore {
inline int32_t player_collision_check_direct_water_surface_plus(void* resultOut, void* rayStart, void* rayEnd,
                                                                void* cameraman, intptr_t exceptionObj,
                                                                intptr_t addTarget);
}

// Exact port of waterSurfaceCollisionCheck (RETAIL GAMECORE 0x401DB078), unnamed FUN_401db078
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BCA90 -- the ground and water probes moved into player_collision_check_direct_water_surface_plus
// UPGRADED: mods -- waterSurfaceCollisionCheck is hookable
inline int32_t waterSurfaceCollisionCheck(void* resultOut, void* vecA, void* vecB,
                                          ::gamecore::CameraControlBlock* param, uint32_t ridingObj) {
    AOM_MOD_HOOK(waterSurfaceCollisionCheck, resultOut, vecA, vecB, param, ridingObj);
    const uint32_t targetRidingObj = ::CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&param->camTarget));
    return ::gamecore::player_collision_check_direct_water_surface_plus(
        resultOut, vecA, vecB, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ridingObj)),
        static_cast<intptr_t>(targetRidingObj), 1);
}

// ============================================================================
// CAM_doit_slope_cntrl dependencies (extern decls for callees)
// ============================================================================

// GAMECORE 0x401c26a0 -- leaf getter, ported in cam_target_accessors.h
extern uint32_t CAM_get_target_obj(const void* obj);

namespace gamecore {
float GAMEUTIL_get_object_move_noise(const void* obj);
}

namespace manager {
void GAMEUTIL_set_parameter_col_plane_info_filter(float p1, float p2, char* work);
}  // PHANTOM FIXED: the extern here sat at GLOBAL scope, so it named ::GAMEUTIL_... which has no definition under any spelling. Signature already matched :1805 exactly; only the namespace was wrong. Written OUTSIDE any gamecore block (precedent) -- a manager block opened inside gamecore would be gamecore::manager and shadow ::manager.

namespace gamecore {
inline void GAMEUTIL_doit_col_plane_info_filter(float deltaTime, uintptr_t filterWork, uintptr_t planeInfo);
}

namespace gamecore {
inline int32_t is_cliff_rise_delay_camera_place_status(const char* placeStatus);  // cam_doit_look_at.h
}

// Exact port of slopeCntrlInnerWorker (RETAIL GAMECORE 0x401DA570)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBF48 -- record +0x100..+0x114 with a pi/180 multiply; cliff-delay scales the reach 0.6
// UPGRADED: mods -- slopeCntrlInnerWorker is hookable
inline void slopeCntrlInnerWorker(uint8_t* camWork, uint8_t* cameraman, float* vec, uint8_t* param, float deltaTime) {
    AOM_MOD_HOOK(slopeCntrlInnerWorker, camWork, cameraman, vec, param, deltaTime);
    ::gamecore::CameraSlopeCntrl* const cw = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(camWork);
    ::gamecore::CameraControlBlock* const cameramanObj = reinterpret_cast<::gamecore::CameraControlBlock*>(cameraman);
    using namespace vu0;
    // s2=camWork s4=cameraman s6=param s7=vec f22=deltaTime
    alignas(16) uint8_t spRes[0x50];  // sp+0x00..0x4f: collision point (CopyCollisionPoint is 0x50 bytes)
    alignas(16) float spProbe[4];     // sp+0x50
    alignas(16) float spPoint[4];     // sp+0x60
    alignas(16) float spVec[4];       // sp+0x70
    alignas(16) float spDelta[4];     // sp+0x80

    if (is_cliff_rise_ok_camera_place_status(&cameramanObj->placeStatus, reinterpret_cast<const int32_t*>(cameraman)) !=
        1) {
        initCameraSlopeControl(camWork);
        return;
    }

    int32_t sweepState = cw->state;  // state
    bool commit = false;             // commit flag

    if (sweepState == 0) {
        // ==== STATE 0 (0x401bbfc4-0x401bc110): arm the sweep =====================
        ::gamecore::ColPlaneInfoFilter* filter = &cw->filterC0;
        // bnel *(s3+8) != 1 -> the state-4/5 check (with the s1==4 compare next)
        if (filter->exist == 1) {
            // slope gate: bc1tl (<= 80 -> continue), else initCameraSlopeControl + goto tail
            if (!(::manager::GetPlaneSlopeDegree(cw->filterC0.plane) <= 80.0f)) {
                initCameraSlopeControl(camWork);
                sweepState = cw->state;
            } else {
                {
                    ::gamecore::SCameraModeCommonParam* const cm0 =
                        cameramanObj->commonParam.get();     // bc1tl delay (taken-only)
                    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
                    cw->riseAngleThreshold = cm0->riseAngleThresholdDeg * kDegToRad;
                    cw->riseAngleScale = cm0->riseAngleScale;
                    cw->riseSnapStep = cm0->riseSnapStepDeg * kDegToRad;
                    cw->reach = cm0->riseReach;
                    cw->nearDistance = cm0->riseNearDistance;
                    cw->sweepSteps = cm0->riseSweepSteps;
                    if (::gamecore::is_cliff_rise_delay_camera_place_status(
                            reinterpret_cast<const char*>(&cameramanObj->placeStatus)) == 1) {
                        const float kDelay = 0x1.333332p-1f;  // 0x3F199999
                        cw->reach = cw->reach * kDelay;
                        cw->nearDistance = cw->nearDistance * kDelay;
                    }
                    // lq/sq: camWork+0x100 quad -> +0x180
                    std::memcpy(cw->sweepStart, filter->objPos, 16);
                    // spVec = vec * the reach at +0x1F4 (broadcast); +0x190 = *(+0x180) + spVec (xyz)
                    const float reach = cw->reach;
                    vec4f v5 = load(vec);
                    vec4f v6 = {reach, reach, reach, reach};
                    v5 = vmulbc_xyz_x(v5, v6);
                    store(spVec, v5);
                    vec4f base = load(cw->sweepStart);
                    vec4f sum = vadd_xyz(base, load(spVec));
                    store(cw->sweepEnd, sum);
                    // riding + collision probe
                    const uint32_t riding =
                        ::CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&cameramanObj->camTarget));
                    const int32_t hit = ::gamecore::player_collision_check_direct(
                        spRes, cw->sweepStart, cw->sweepEnd, param, static_cast<intptr_t>(riding), 1);
                    if (hit == 1) {
                        // lerp: +0x190 = hit*0.95 + start*0.05  (0x3F733333; vsubbc.w.x 1-0.95)
                        const float k = 0x1.e66666p-1f;  // 0x3F733333 = 0.95f
                        vec4f hp = load(spRes + 0x40);
                        vec4f st = load(cw->sweepStart);
                        vec4f out;
                        out.x = hp.x * k + st.x * (1.0f - k);
                        out.y = hp.y * k + st.y * (1.0f - k);
                        out.z = hp.z * k + st.z * (1.0f - k);
                        out.w = hp.w;
                        store(cw->sweepEnd, out);
                    }
                    // common: state=1, +0x1a0 = *(camWork+0xf0) quad, counter/maxangle reset
                    cw->state = 1;
                    std::memcpy(cw->basePos, filter->position, 16);
                    cw->sweepCount = 0;
                    cw->maxAngle = 0.0f;
                    sweepState = 1;
                }
            }
        }
    } else if (sweepState == 1) {
        // ==== STATE 1 (0x401bc118-0x401bc2e0): one sweep step per frame ==========
        int32_t counter = cw->sweepCount;
        const int32_t limit = cw->sweepSteps;
        bool s3flag = false;
        if (counter < limit) {
            // spDelta = (*(+0x190) − *(+0x180)) * (counter+1)/limit
            vec4f d = vmove_xyz(load(cw->sweepEnd), vsub(load(cw->sweepEnd), load(cw->sweepStart)));
            store(spDelta, d);
            const float t = ::vu0::ps2_div(static_cast<float>(counter + 1), static_cast<float>(limit));
            vec4f tv = {t, t, t, t};
            d = vmulbc_xyz_x(load(spDelta), tv);
            store(spDelta, d);
            // spPoint = *(+0x180) + spDelta
            vec4f p = vadd_xyz(load(cw->sweepStart), load(spDelta));
            store(spPoint, p);
            // f20 = xz distance (+0x180 -> spPoint); f21 = 0x3F860A91 (~pi/3)
            vec4f dd = vsub(load(cw->sweepStart), load(spPoint));
            const float xz = ::vu0::vsqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(dd.x, dd.x), ::vu0::ps2_fmul(dd.z, dd.z)));
            const float kAng = 0x1.0c1522p+0f;  // 0x3F860A91
            const float tanA = ::kernel::iosGetTanf(kAng);
            // probe = spPoint with y = *(+0x1a4) − xz*tan
            std::memcpy(spProbe, spPoint, 16);
            spProbe[1] = cw->basePos[1] - xz * tanA;
            const int32_t wr = waterSurfaceCollisionCheck(spRes, spPoint, spProbe, cameramanObj,
                                                          static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param)));
            if (wr == 1) {
                // hit: possible max-angle update from (baseY − hitY)/xz
                const float dy = cw->basePos[1] - reinterpret_cast<::manager::CollisionPoint*>(spRes)->hitPoint[1];
                if (0.0f < dy) {
                    const float ang = ::kernel::iosGetATanfExact(::vu0::ps2_div(dy, xz));
                    if (cw->maxAngle < ang) {
                        cw->maxAngle = ang;
                        std::memcpy(cw->maxAnglePos, spRes + 0x40, 16);
                    }
                }
                std::memcpy(cw->sweepHitPos, spRes + 0x40, 16);
                cw->sweepHit = 1;
            } else {
                s3flag = true;
                cw->maxAngle = kAng;
                std::memcpy(cw->maxAnglePos, spProbe, 16);
                cw->sweepHit = 0;
            }
            // common: record probe/point, advance counter
            counter = cw->sweepCount + 1;
            std::memcpy(cw->sweepProbe, spProbe, 16);
            std::memcpy(cw->sweepPoint, spPoint, 16);
            cw->sweepCount = counter;
        }
        if (!(counter < limit)) {
            s3flag = true;
        }  // movz
        if (!s3flag) {
            sweepState = cw->state;
        } else {
            // sweep finished (or miss): pick state 2 vs 5
            if (cw->riseAngleThreshold < cw->maxAngle) {
                sweepState = 2;
                cw->state = 2;
            } else {
                sweepState = 5;
                cw->state = 5;
            }
        }
    } else if (sweepState == 2) {
        // ==== STATE 2 (0x401bc2f0-0x401bc488): pick the adjusted target ==========
        const float k01 = 0x1.999998p-4f;  // 0x3DCCCCCC (0.1f − 1 ULP)
        std::memcpy(spProbe, cw->basePos, 16);
        spProbe[1] -= k01;
        std::memcpy(spPoint, cw->maxAnglePos, 16);
        const float tanA = ::kernel::iosGetTanf(cw->riseAngleThreshold);
        // xz distance +0x1a0 -> +0x1b0
        vec4f dd = vsub(load(cw->basePos), load(cw->maxAnglePos));
        const float xz = ::vu0::vsqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(dd.x, dd.x), ::vu0::ps2_fmul(dd.z, dd.z)));
        spPoint[1] = cw->basePos[1] - tanA * xz - k01;
        const uint32_t riding = ::CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&cameramanObj->camTarget));
        const int32_t hit =
            ::gamecore::player_collision_check_direct(spRes, spPoint, spProbe, param, static_cast<intptr_t>(riding), 1);
        if (hit == 1) {
            std::memcpy(cw->targetPos, spRes + 0x40, 16);
        } else {
            // +0x1d0 = spPoint + (spProbe − spPoint)*0.99  (0x3F7D70A3 = 0.99f − 1 ULP)
            const float k99 = 0x1.fae146p-1f;
            vec4f dv = vmove_xyz(load(spProbe), vsub(load(spProbe), load(spPoint)));
            store(spVec, dv);
            vec4f kv = {k99, k99, k99, k99};
            dv = vmulbc_xyz_x(load(spVec), kv);
            store(spVec, dv);
            vec4f res = vadd_xyz(load(spPoint), load(spVec));
            store(cw->targetPos, res);
        }
        // ratio from xz distance +0x1a0 -> +0x1d0 against +0x1f8/+0x1f4
        vec4f d2 = vsub(load(cw->basePos), load(cw->targetPos));
        const float xz2 = ::vu0::vsqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(d2.x, d2.x), ::vu0::ps2_fmul(d2.z, d2.z)));
        const float nearT = cw->nearDistance;
        if (xz2 <= nearT) {
            cw->reachRatio = 1.0f;
        } else {
            const float farT = cw->reach;
            cw->reachRatio = 1.0f - ::vu0::ps2_div((xz2 - nearT), (farT - nearT));
        }
        cw->targetAngle = cw->maxAngle;
        sweepState = 3;
        cw->state = 3;
        std::memcpy(cw->targetProbeFrom, spPoint, 16);
        std::memcpy(cw->targetProbeTo, spProbe, 16);
        cw->targetProbeValid = 1;
        std::memcpy(cw->targetProbePos, cw->targetPos, 16);
    } else if (sweepState == 3) {
        // ==== STATE 3 (0x401bc494-0x401bc5a8): final approach =====================
        float stepLen = ::vu0::ps2_div(cw->reach, static_cast<float>(cw->sweepSteps));
        // spVec = (+0x1b0 − +0x1a0) with Y ZEROED, scaled to length f20
        vec4f dv = vmove_xyz(load(cw->maxAnglePos), vsub(load(cw->maxAnglePos), load(cw->basePos)));
        store(spVec, dv);
        spVec[1] = 0.0f;  // sw zero,116(sp)
        {
            vec4f v = load(spVec);
            const float len = ::vu0::vsqrt(::vu0::dot3(v, v));
            const float s = ::vu0::ps2_div(stepLen, len);  // vrsqrt-free: vsqrt then div
            vec4f sv = {s, s, s, s};
            v = vmulbc_xyz_x(load(spVec), sv);
            store(spVec, v);
        }
        vec4f p = vadd_xyz(load(cw->targetPos), load(spVec));
        store(spProbe, p);
        const float tanA = ::kernel::iosGetTanf(cw->riseAngleThreshold);
        spProbe[1] -= tanA * stepLen;
        const uint32_t riding = ::CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&cameramanObj->camTarget));
        const int32_t hit = ::gamecore::player_collision_check_direct(spRes, cw->targetPos, spProbe, param,
                                                                      static_cast<intptr_t>(riding), 1);
        if (hit == 1) {
            cw->state = 5;
            cw->approachHit = hit;
            std::memcpy(cw->approachHitPos, spRes + 0x40, 16);
        } else {
            cw->approachHit = 0;
            cw->state = 4;
        }
        std::memcpy(cw->approachTo, spProbe, 16);
        std::memcpy(cw->approachFrom, cw->targetPos, 16);
        sweepState = cw->state;
    }

    // 0x401bc5b0 entry
    // 0x401bc5ac entry
    if (sweepState == 4) {
        commit = true;  // -> commit
    } else if (sweepState == 5) {
        commit = true;
        std::memcpy(cw->targetPos, ::ZeroPoint, 16);
        cw->reachRatio = 0.0f;
        cw->targetAngle = 0.0f;
    }
    if (commit) {
        // commit block 0x401bc5f0-0x401bc614
        cw->resultHeld = 1;
        std::memcpy(cw->heldPos, cw->targetPos, 16);
        cw->heldRatio = cw->reachRatio;
        cw->heldAngle = cw->targetAngle;
        cw->state = 0;
        cw->holdTimer = 0.0f;
    } else if (cw->resultHeld != 1) {
        cw->holdTimer = 0.0f;  // bnel delay (taken-only)
    } else {
        // hold timer: +0x150 += deltaTime; at >= 1.0 clear +0x150/+0x14c
        const float t = cw->holdTimer + deltaTime;
        cw->holdTimer = t;  // bc1f delay (always)
        if (1.0f <= t) {
            cw->holdTimer = 0.0f;
            cw->resultHeld = 0;
        }
    }
}

// Exact port of updateCameraYawLatch (RETAIL GAMECORE 0x401DAE20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BC828 -- the 3-degree threshold is 0x3D56774F, one ulp up
// UPGRADED: mods -- updateCameraYawLatch is hookable
inline void updateCameraYawLatch(uint8_t* camWork, uint8_t* cameraman, float* normalizedVec, uint8_t* param,
                                 float deltaTime) {
    AOM_MOD_HOOK(updateCameraYawLatch, camWork, cameraman, normalizedVec, param, deltaTime);
    ::gamecore::CameraSlopeCntrl* const cw = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(camWork);
    const float newYaw = ::manager::GAMEUTIL_get_yaw_by_direction(normalizedVec);  // f20
    float latched = cw->latchedYaw;                                                // f1
    bool store = false;
    if (latched == 3.4028235e38f) {  // c.eq.s FLT_MAX
        store = true;
    } else {
        const float diff = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(latched, newYaw);
        if (0x1.acee9ep-5f <= diff) {  // 0x3D56774F
            store = true;
        }
    }
    if (store) {
        cw->latchedYaw = newYaw;  // swc1 f20
    }
    {
        alignas(16) float dirBuf[4];                                       // sp+0
        ::manager::GAMEUTIL_get_direction_by_yaw(cw->latchedYaw, dirBuf);  // f12 = latched; sp+0 is never read
    }
    cw->riseAngle = 0.0f;
    cw->riseRatio = 0.0f;
    slopeCntrlInnerWorker(camWork, cameraman, normalizedVec, param, deltaTime);  // jal 0x401bbf48
    if (cw->resultHeld == 1) {                                                   // bnel skips
        cw->riseAngle = cw->heldAngle;                                           // lwc1 f1,372
        cw->riseRatio = cw->heldRatio;                                           // lwc1 f0,368
    }
}

namespace gamecore {
void computeDirectionWeight(uint8_t* obj, ::gamecore::CameraControlBlock* contextArray, uint8_t* normalizedDir);
}

extern void computeCameraPitchAngleInterpolated(int slopeCntrl, int* commonParamRef);

// UNRECOVERABLE: the POSITION of the pointer in the C signature.  PS2 EABI draws GPR and FP
// argument registers from independent pools, so `(ptr, f,f,f,f)` and `(f,f,f,f, ptr)` emit
// byte-identical PS2 code -- the binary cannot decide it.  The pools are NOT independent on
// x64, so the choice is load-bearing and every call site must agree.
// CHOICE: pointer LAST, tie-broken on call-site consistency per the rule.
// ⚠ The justification that stood here -- "Existing host decls pass (ptr, floats...) -- using
// that" -- was FALSE, and measurably so.  The twelve host spellings of this name partition
// exactly 6 / 6:
//   BACKED BY A DEFINITION (6) -- and every one of them puts the pointer LAST:
//     the two definitions, ::manager::...(float,float,float,float,float*) here in
//     game_util/interp_cntrl.h:186 and the raw-bit-pattern bridge
//     ::gamecore::...(unsigned int x4, unsigned int*) at link/link_bridges.h;
//     plus four declarations that match one of them exactly, two in ::manager and two in
//     ::gamecore.
//   BACKED BY NOTHING (6): four with the pointer FIRST, and two that put the pointer last
//     but whose types mangle to a name no definition carries (an interleaved uint32/float
//     spelling, and one whose fifth parameter was typed int32_t rather than an address).
// So the tie-breaker is not a majority vote among spellings -- it is that pointer-LAST is
// the only position with a definition behind it, in either namespace.
// ⚠ COUNT CORRECTED 2026-09-05: this block first read "the seven that put the pointer LAST
// are the only ones with a definition behind them ... all four pointer-FIRST spellings".
// Both figures were wrong.  Eight of the twelve put the pointer last POSITIONALLY, but only
// six are backed by a definition; "pointer last" and "actually links" are not the same
// predicate, and conflating them is what made the original justification look defensible.
//
// The declaration that stood here was `extern "C"`, which minted an UNDECORATED symbol that
// nothing in the build defines.  It was latent, not benign: dumpbin over all 18 objects of
// build_player1 finds no `set_param_double_spring_interp_common` without a mangling prefix,
// because CAM_doit_slope_cntrl below is `inline` and currently has no caller, so its body is
// never emitted and the symbol is never demanded.  The first caller would have turned it into
// an LNK2019.  Removed; the call below binds qualified to the real MANAGER body, the way
// cameraman_manager.h:810 already does in this same TU.

// MANAGER 0x40208048 (import via KERNEL 0x40008048): Binary a0=ctx, f12=in, f13=springK, a1=mode
extern "C" void doit_double_spring_interp_cntrl(uint8_t* ctx, float in, float springK, int32_t mode);

// Exact port of CAM_doit_slope_cntrl (RETAIL GAMECORE 0x401DA3F8)
// UPGRADED: mods -- CAM_doit_slope_cntrl is hookable
inline void CAM_doit_slope_cntrl(uint8_t* camWork, uint8_t* cameraman, uint8_t* param3, float deltaTime) {
    AOM_MOD_HOOK(CAM_doit_slope_cntrl, camWork, cameraman, param3, deltaTime);
    ::gamecore::CameraSlopeCntrl* const cw = reinterpret_cast<::gamecore::CameraSlopeCntrl*>(camWork);
    ::gamecore::CameraControlBlock* const cameramanObj = reinterpret_cast<::gamecore::CameraControlBlock*>(cameraman);
    uint32_t targetObj = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&cameramanObj->camTarget));

    // The vector at +0xC0 flattened (y = 0) and normalized; vmulq.xyz leaves W as loaded.
    alignas(16) float normalizedVec[4];
    std::memcpy(normalizedVec, cameramanObj->camData[1].direction, 16);
    normalizedVec[1] = 0.0f;

    // VU0 normalize: len^2 = x^2 + y^2 + z^2, then multiply by rsqrt
    {
        const ::vu0::vec4f v = ::vu0::load(normalizedVec);
        ::vu0::store(normalizedVec,
                     ::vu0::vmove_xyz(v, ::vu0::vmulq(v, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot3(v, v)))));
    }

    float noise1 =
        ::gamecore::GAMEUTIL_get_object_move_noise(reinterpret_cast<const void*>(static_cast<uintptr_t>(targetObj)));
    ::manager::GAMEUTIL_set_parameter_col_plane_info_filter(noise1, 0.5f, reinterpret_cast<char*>(&cw->filter40));

    float noise2 =
        ::gamecore::GAMEUTIL_get_object_move_noise(reinterpret_cast<const void*>(static_cast<uintptr_t>(targetObj)));
    ::manager::GAMEUTIL_set_parameter_col_plane_info_filter(noise2, 0.5f, reinterpret_cast<char*>(&cw->filterC0));

    ::gamecore::GAMEUTIL_doit_col_plane_info_filter(deltaTime, reinterpret_cast<uintptr_t>(&cw->filter40),
                                                    reinterpret_cast<uintptr_t>(cameramanObj->colPlaneInfo));

    ::gamecore::GAMEUTIL_doit_col_plane_info_filter(deltaTime, reinterpret_cast<uintptr_t>(&cw->filterC0),
                                                    reinterpret_cast<uintptr_t>(cameramanObj->colPlaneInfo));

    // NOTE: callee body MISSING (marked skip)
    updateCameraYawLatch(camWork, cameraman, normalizedVec, param3, deltaTime);

    ::gamecore::computeDirectionWeight(camWork, cameramanObj, reinterpret_cast<uint8_t*>(normalizedVec));

    ::gamecore::computeCameraPitchAngleInterpolated(reinterpret_cast<intptr_t>(camWork),
                                                    reinterpret_cast<int*>(cameraman));

    ::gamecore::SCameraModeCommonParam* const configPtr = cameramanObj->commonParam.get();
    float springKA = configPtr->slopePitchSpringKA;
    float maxSpeedA = configPtr->slopePitchSpringMaxSpeedA;
    float springKB = configPtr->slopePitchSpringKB;
    float maxSpeedB = -1.0f;
    ::manager::set_param_double_spring_interp_common(springKA, maxSpeedA, springKB, maxSpeedB,
                                                     reinterpret_cast<float*>(camWork));

    // Arguments: ctx=camWork, in=camWork[0x38], springK=deltaTime, mode=0
    float interpValue = cw->pitchAngle;
    doit_double_spring_interp_cntrl(reinterpret_cast<uint8_t*>(camWork), interpValue, deltaTime, 0);
}

namespace manager {
int32_t GetSkeletonFocusNode(uint32_t* refAddr);
int GAMEUTIL_get_parent_object(int32_t obj);
int GAMEUTIL_get_node_posi_by_id(float* outPos, int objPtr, int nodeId);
}

inline uint32_t CAM_get_target_obj(const void* obj);
// Exact port of getCameraFocusNodePosByType (RETAIL GAMECORE 0x401D7410)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9900 -- type 105 copies the control block quad at +0x70; retail offsets
// UPGRADED: mods -- getCameraFocusNodePosByType is hookable
inline uint64_t getCameraFocusNodePosByType(void* outPos, uint32_t typeCode, const uint32_t* refAddr,
                                            ::gamecore::CameraControlBlock* cameraWork) {
    AOM_MOD_HOOK(getCameraFocusNodePosByType, outPos, typeCode, refAddr, cameraWork);
    if (typeCode == static_cast<uint32_t>(::gamecore::kCameraObjLookAt)) {
        std::memcpy(outPos, cameraWork->camData[0].lookAt, 16);
        return 1;
    }

    std::int32_t focusNode = ::manager::GetSkeletonFocusNode(const_cast<uint32_t*>(refAddr));

    int32_t typeIndex = static_cast<int32_t>(typeCode) - 100;
    uint8_t* placeStatus = reinterpret_cast<std::uint8_t*>(&cameraWork->placeStatus);

    int32_t result = 0;

    // Jump table 0x402336A0: cases 0 and 5 go straight to the tail with a1 = 0.
    if (static_cast<uint32_t>(typeIndex) < 6) {
        switch (typeIndex) {
        case ::gamecore::kCameraObjTarget - 100:
            result = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&cameraWork->camTarget));
            break;

        case ::gamecore::kCameraObjTargetParent - 100: {
            int32_t placeStatusVal =
                get_place_status_camera_place_status(reinterpret_cast<const int32_t*>(placeStatus));
            if (placeStatusVal == 2) {
                result = get_manage_obj_camera_place_status(reinterpret_cast<const char*>(placeStatus));
            } else {
                int32_t targetObj = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&cameraWork->camTarget));
                result = ::manager::GAMEUTIL_get_parent_object(targetObj);
            }
        } break;

        case ::gamecore::kCameraObjPlaceStatus - 100:
            result = get_manage_obj_camera_place_status(reinterpret_cast<const char*>(placeStatus));
            break;

        case ::gamecore::kCameraObjBoss - 100:
            result = ::gamecore::GAMEUTIL_get_boss_obj();
            break;
        }
    }

    return static_cast<uint64_t>(
        ::manager::GAMEUTIL_get_node_posi_by_id(reinterpret_cast<float*>(outPos), result, static_cast<int>(focusNode)));
}
