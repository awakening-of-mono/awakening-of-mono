#ifndef AOM_PLAYER_SIGHT_SUBWORKERS_RE_H
#define AOM_PLAYER_SIGHT_SUBWORKERS_RE_H

#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport: the ScriptCtrlDef_* sect-0 imports
#include "camera_space_axis.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../camera/camera_options_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../nico/sight_on_work_struct.h"
#include "../nico/yaw_pitch_cntrl.h"
#include "../../manager/motion/motion_kind_struct.h"

// ---------------------------------------------------------------------------
// In-TU callee forward-decls (exact EE-derived signatures).
// ---------------------------------------------------------------------------
namespace gamecore {
struct YawPitchCntrl;
inline std::int64_t is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(float inX, float inZ,
                                                                           YawPitchCntrl* yp);  // 0x4010C4B8
inline float get_base_yaw_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);                     // 0x4010D340
inline void set_base_yaw_nico_yaw_pitch_cntrl(float baseYaw, YawPitchCntrl* cntrl);             // 0x4010D330
inline void set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl,
                                                             std::uint32_t stop);   // 0x4010D070
inline void doit_nico_yaw_pitch_cntrl(float inX, float inZ, YawPitchCntrl* yp);     // 0x4010CF58
inline void SCRPlayableCharaTurnDirectInput(std::uintptr_t obj, float turnAmount);  // 0x4013C818
inline std::int32_t GAMEUTIL_get_riding_horse_object(std::uint32_t obj);            // 0x40108F38
}  // namespace gamecore
namespace manager {
struct DoubleSpringInterpCntrl;
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);             // 0x40209238
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src);  // 0x40209350
}  // namespace manager

extern "C" {
// ---- MANAGER GAMEUTIL helpers (0x402xxxxx; ported in manager/game_util.h
//      etc. — sym.addr is the relocated2 offset shown by dump_xff_reloc) ----
std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);  // 0x40108C28 (GAMECORE)

void doit_double_spring_interp_cntrl(std::uint8_t* ctx, float in, float springK, int mode);                // 0x40208048
void doit_double_spring_interp_cntrl3D(std::uint8_t* ctx, std::uint8_t* valVec, int mode, float springK);  // 0x40209390

// ---- the 6 sibling sub-workers in THIS family that the rows below call but
//      that are NOT LANE-S rows (deeper residual; signatures EE-verified) ----
void computeSightOnDirection(std::uint32_t obj, float vx, float vz);  // 0x401644A0 (#33 calls)
void updateYawPitchController(std::uint32_t obj, int branch,
                              int flag);         // 0x40164EC0 (#33 calls; a0=obj,a1=cur,a2=flag)
void requestSightOnTurnNone(std::uint32_t obj);  // 0x40164FD0 (#33 calls)
void get_hope_camera_direction_nico_sight_on(std::uint8_t* outBasis,
                                             std::uint32_t obj);  // 0x40164D88 (#34 first sibling: builds camera basis)
void computeCameraVelocityFromHorse(std::uint8_t* outVec, std::uint32_t obj, std::uint8_t* axX, std::uint8_t* axY,
                                    std::uint8_t* basis);  // 0x40163770 (#34 second sibling: builds sight dir)
float decideYawPitchControl(float inX, float inZ, std::uint32_t obj,
                            std::int32_t zero);  // 0x40163DC0 (#35; ret f0=base pitch target)
void requestPlayerOrHorseMotion(std::uint32_t obj, std::uint32_t playerDef,
                                std::uint32_t horseDef);  // 0x40164FF0 (#36/#37 tail)

// ---- the row symbols themselves (defined below; match sight_on_doit.h) ----
void updateYawPitchControllerFromInput(std::uint32_t obj, float inX, float inZ);  // 0x40164128 (#33)
void sightOnApplyBaseYaw(std::uint32_t obj, int zero, float range);               // 0x401635D0 (#34)
void sightOnApplyMergePitch(std::uint32_t obj, int zero, float inX, float inZ);   // 0x40163A78 (#35)
void requestSightOnTurnRight(std::uint32_t obj);                                  // 0x40164E98 (#36)
void requestSightOnTurnLeft(std::uint32_t obj);                                   // 0x40164E70 (#37)
void rotateRiderOrHorseYawAbs(std::uint32_t obj, float v);                        // 0x40164E20 (#38)
}

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {
inline void get_snipe_position_decide_parameter_game_camera(float* lookAtOut, float* pitchYawOut,
                                                            int32_t gameCam);  // 0x401CDD48, cam_doit_look_at.h
}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // 0x402A7D28
}
extern "C" std::int32_t (*aomcc_clip_ccdFilterFn(std::uint32_t ps2CodeWord))(void*, void*);
extern "C" std::int32_t (*aomcc_clip_ccdObjPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*, void*, float);
extern "C" std::int32_t (*aomcc_clip_ccdLeafPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*);
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);

namespace gamecore {
namespace player_sight_re {

// Absolute PS2 .data globals (1:1 memory model).
static constexpr std::uintptr_t SS_GCGLOBALVAR = cell::gamecore::gcGlobalVar;  // gcGlobalVar (sect5)

}  // namespace player_sight_re
}  // namespace gamecore

// Exact port of updateYawPitchControllerFromInput (RETAIL GAMECORE 0x4016DE08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40164128 -- the dead-zone and ratio limits are the 0x...B8C2 roundings, and the final doit_nico_yaw_pitch_cntrl gets inZ unnegated
// UPGRADED: AOM_CAM_AIM_TURNS_PLAYER -- riding, +0x290 (the mounted sword's) no longer pins the aim to the body: the mounted bow's arm runs, and Agro takes its sight-on turn only while the aim's base yaw is past the twist limits
// UPGRADED: coop -- a passenger's raised sword aims freely as the mounted bow does, and asks no turn of the horse (the passenger turns on the seat, link/bridges/coop_pillion.h)
// UPGRADED: mods -- updateYawPitchControllerFromInput is hookable
extern "C" inline void updateYawPitchControllerFromInput(std::uint32_t obj, float inX, float inZ) {
    AOM_MOD_HOOK(updateYawPitchControllerFromInput, obj, inX, inZ);
    using namespace gamecore::player_sight_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    ::gamecore::YawPitchCntrl* const yp = &work->yawPitchCntrl;
    const float f24 = inX, f25 = inZ;

    bool goto_temp_stop_1 = false;  // LAB_4016443c
    bool fell_to_temp_stop_0 = false;
    std::int32_t doingAfter = 0;  // the doing word the temp-stop test reads

    if (work->yawLimitExceeded == 1) {  // work[0x53]==1
        work->doing = 1;                // *work = 1
        goto_temp_stop_1 = true;        // -> LAB_4016443c
    } else {
        const std::int32_t doingBefore = work->doing;  // *work
        computeSightOnDirection(obj, f24, f25);        // h1644a0(obj, inX, inZ)

        bool checkTempStopByMode = false;
        const bool passenger = ::aom_coopPillion(static_cast<std::int32_t>(work->charaObj),
                                                 ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj));
        if (work->turnBodyToAim == 0 || passenger ||
            (::gamecore::CameraOptionsBackend::aimTurnsPlayer() &&
             ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj) != 0)) {  // work[0xa4]==0
            if (work->doing == 2) {                                                 // *work == 2
                updateYawPitchController(obj, doingBefore, 1);
                doingAfter = work->doing;
                checkTempStopByMode = true;
            } else {
                fell_to_temp_stop_0 = true;  // -> set_temp_stop(yp,0)
            }
            // The mounted sword's poses cannot turn the rider: past the twist limits Agro takes the sight-on turn
            // the binary's arm requests from the stick, until the aim's base yaw is back within reach.
            if (work->turnBodyToAim != 0 && work->yawLimitOn == 1 && !passenger) {
                float dir[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                float facing = 0.0f, facingPitch = 0.0f;
                ::manager::GAMEUTIL_get_local_directionZ(dir, static_cast<std::int32_t>(work->charaObj));
                ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&facing, &facingPitch, dir);
                const float twist = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(
                    facing, ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(yp));
                if (work->yawPosLimit < twist)
                    requestSightOnTurnRight(obj);
                else if (twist < work->yawNegLimit)
                    requestSightOnTurnLeft(obj);
                else
                    requestSightOnTurnNone(obj);
            }
        } else {  // work[0xa4] != 0
            bool did_merge = false;
            std::int32_t mergeChara = 0;  // the character word the merge reads (work[1])
            if (work->doing == 1) {       // *work == 1
                const std::int64_t pa = ::gamecore::is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(
                    f24, f25, yp);  // (f12=inX,f13=inZ,a0=yp)
                bool turnNone = false;
                if (pa == 1) {
                    if (0.0f < f24) {
                        requestSightOnTurnRight(obj);
                        mergeChara = static_cast<std::int32_t>(work->charaObj);
                    } else if (0.0f <= f24) {
                        turnNone = true;
                    } else {
                        requestSightOnTurnLeft(obj);
                        mergeChara = static_cast<std::int32_t>(work->charaObj);
                    }
                } else {
                    turnNone = true;
                }
                if (turnNone) {
                    requestSightOnTurnNone(obj);
                    mergeChara = static_cast<std::int32_t>(work->charaObj);
                }
            } else {                                                                 // *work != 1
                const float by = ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(yp);  // (a0=yp; ret f0=yaw)
                const float yawGap = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(by, work->aimYawPitch[0]);
                std::int64_t lk = ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj);
                std::uint32_t hk = (lk == 0) ? work->charaObj : static_cast<std::uint32_t>(lk);
                const std::int64_t motionKind = ::manager::GAMEUTIL_get_motion_kind(static_cast<std::int32_t>(hk));
                bool turnAllowed = true;
                if (motionKind != 0) {
                    turnAllowed = false;
                    if (static_cast<std::uint32_t>(
                            ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motionKind))
                                ->rotationLimit) == 0)
                        turnAllowed = true;
                }
                if (doingBefore != 2)
                    work->unused_1A0 = 0;  // work[0x68]=0
                if (turnAllowed) {
                    float absGap = (yawGap < 0.0f) ? -yawGap : yawGap;
                    if (__builtin_bit_cast(float, 0x3e860a91u) < absGap) {  // 0.26179937
                        if (0.0f < yawGap)
                            requestSightOnTurnRight(obj);
                        else
                            requestSightOnTurnLeft(obj);
                        work->unused_1A0 = 1;  // LAB_401643c8: work[0x68]=1
                    } else {
                        requestSightOnTurnNone(obj);
                        work->unused_1A0 = 0;
                    }
                } else {
                    float absGapNear = (yawGap < 0.0f) ? -yawGap : yawGap;
                    const float turnRatio = ::manager::GAMEUTIL_get_dist_ratio(
                        absGapNear, __builtin_bit_cast(float, 0x3e32b8c2u), __builtin_bit_cast(float, 0x3f32b8c2u));
                    bool turnBeyondDeadZone = false;
                    if (yawGap < 0.0f) {
                        if (yawGap < -__builtin_bit_cast(float, 0x3e32b8c2u))
                            turnBeyondDeadZone = true;
                    } else {
                        if (__builtin_bit_cast(float, 0x3e32b8c2u) < yawGap)
                            turnBeyondDeadZone = true;
                    }
                    if (turnBeyondDeadZone) {
                        if (0.0f < yawGap) {
                            requestSightOnTurnRight(obj);
                            ::gamecore::SCRPlayableCharaTurnDirectInput(work->charaObj, turnRatio);
                        } else {
                            requestSightOnTurnLeft(obj);
                            ::gamecore::SCRPlayableCharaTurnDirectInput(work->charaObj, -turnRatio);
                        }
                        work->unused_1A0 = 1;  // LAB_401643c8
                    } else {
                        requestSightOnTurnNone(obj);
                        ::gamecore::SCRPlayableCharaTurnDirectInput(work->charaObj, turnRatio);
                        work->unused_1A0 = 0;
                    }
                }
                updateYawPitchController(obj, doingBefore, 0);
                mergeChara = static_cast<std::int32_t>(work->charaObj);
            }
            did_merge = true;
            if (did_merge) {
                // ---- merge (0x401643fc): build (0,0)-seeded local-Z dir, set base yaw ----
                float sp_yaw = 0.0f;  // uStack_70 (out yaw)
                std::uint8_t localDirZ[16];
                std::memset(localDirZ, 0, sizeof(localDirZ));  // auStack_80
                std::uint8_t pitchOut[16];
                std::memset(pitchOut, 0, sizeof(pitchOut));  // auStack_6c + pitch
                ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(localDirZ),
                                                         static_cast<int32_t>(static_cast<std::uint32_t>(mergeChara)));
                ::manager::GAMEUTIL_get_yaw_pitch_by_direction(reinterpret_cast<float*>(&sp_yaw),
                                                               reinterpret_cast<float*>(pitchOut),
                                                               reinterpret_cast<const float*>(localDirZ));
                ::gamecore::set_base_yaw_nico_yaw_pitch_cntrl(sp_yaw, yp);
                doingAfter = work->doing;
                checkTempStopByMode = true;
            }
        }

        if (checkTempStopByMode) {  // LAB_40164430
            if (doingAfter == 2)
                goto_temp_stop_1 = true;  // -> 0x4016443c
            else
                fell_to_temp_stop_0 = true;
        }
    }

    if (goto_temp_stop_1) {  // LAB_4016443c
        ::gamecore::set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl(yp, 1);
    } else if (fell_to_temp_stop_0) {
        ::gamecore::set_temp_stop_base_rot_flag_nico_yaw_pitch_cntrl(yp, 0);
    }
    // tail (ALWAYS): doit_nico_yaw_pitch_cntrl(f12=inX, f13=inZ, a0=yp)
    ::gamecore::doit_nico_yaw_pitch_cntrl(f24, f25, yp);
}

// Exact port of sightOnApplyBaseYaw (PREVIEW GAMECORE 0x401635D0)
// Name invented: not in the binary
// UPGRADED: mods -- sightOnApplyBaseYaw is hookable
extern "C" inline void sightOnApplyBaseYaw(std::uint32_t obj, int zero, float range) {
    AOM_MOD_HOOK(sightOnApplyBaseYaw, obj, zero, range);
    using namespace gamecore::player_sight_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);

    // ---- camera snipe parameters + camera-space axes ----
    std::uint8_t snipeA[16];  // auStack_110
    float snipeB[4];          // auStack_100 / fStack_f8
    std::uint8_t axisX[16];   // auStack_f0
    std::uint8_t axisY[16];   // auStack_e0
    std::uint8_t basis[16];   // auStack_d0
    std::uint8_t dirVec[16];  // auStack_c0 (the broadcast dir)
    std::memset(snipeA, 0, sizeof(snipeA));
    std::memset(snipeB, 0, sizeof(snipeB));
    std::memset(axisX, 0, sizeof(axisX));
    std::memset(axisY, 0, sizeof(axisY));
    std::memset(basis, 0, sizeof(basis));
    std::memset(dirVec, 0, sizeof(dirVec));

    void* man = ::gamecore::get_main_cameraman();
    void* cam = get_game_camera(man);
    ::gamecore::get_snipe_position_decide_parameter_game_camera(
        reinterpret_cast<float*>(snipeA), snipeB,
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(cam)));  // -> snipeA, snipeB(+fStack_f8)
    get_hope_camera_direction_nico_sight_on(basis, obj);                    // 0x40164d88(a0=basis,a1=obj)
    ::gamecore::CAM_get_camera_space_axisXY(axisX, axisY, basis, 0.0f);     // 40163644 mtc1 zero,f12
    // base point seed:
    (void)::manager::GAMEUTIL_get_offset_position_by_option_space(
        work->snipePosition, reinterpret_cast<const float*>(snipeA),
        reinterpret_cast<const float*>(reinterpret_cast<std::uint8_t*>(snipeB)), static_cast<int32_t>(1),
        reinterpret_cast<const float*>(axisX), reinterpret_cast<const float*>(axisY),
        reinterpret_cast<const float*>(basis));
    computeCameraVelocityFromHorse(dirVec, obj, axisX, axisY,
                                   basis);  // 0x40163770(a0=dir,a1=obj,a2=axisX,a3=axisY,t0=basis)

    // ---- VU0 broadcast block (per-lane, w preserved) ----
    // 0x40163690 `lwc1 f0,40(sp)` with snipeB at sp+32: lane 2, the -distance the
    // camera sits behind the look-at, so the ray starts at the look-at depth.
    const float negFsf = -snipeB[2];
    // pass 1: base += dir * negFsf
    for (int i = 0; i < 3; ++i)
        work->snipePosition[i] = work->snipePosition[i] + *reinterpret_cast<float*>(dirVec + 4u * i) * negFsf;
    // pass 2: obj+0x1D0 = base + dir * range
    for (int i = 0; i < 3; ++i)
        work->predictHitPosition[i] = work->snipePosition[i] + *reinterpret_cast<float*>(dirVec + 4u * i) * range;
    // (w lanes: obj+0x1CC and obj+0x1DC keep their prior values — vadd.xyz only.)

    work->predictHitFound = 0;

    if (zero == 0) {
        const std::int32_t horse = ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj);  // 0x401636F0
        std::uint8_t scratch[0x50];                                                               // auStack_a0
        std::memset(scratch, 0, sizeof(scratch));
        const std::int64_t hit = ::manager::ClipCollisionDirectCallBack(  // 0x40163720
            reinterpret_cast<std::int32_t*>(scratch), work->snipePosition, work->predictHitPosition,
            static_cast<std::int32_t>(work->buttonCtx),
            aomcc_clip_ccdFilterFn(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::CollisionObjectJudgeCallbackExceptOneObj)),
            nullptr, nullptr,
            aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::CollisionPlaneJudgeCallbackArrow)),
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(horse)));
        if (hit == 1) {
            // 0x40163738 `lq v0,192(sp)` with the record at sp+128: the hit point is record+0x40.
            std::memcpy(work->predictHitPosition, scratch + 0x40, 16);
            work->predictHitFound = 1;
        }
    }
}

// Exact port of sightOnApplyMergePitch (PREVIEW GAMECORE 0x40163A78)
// Name invented: not in the binary
// UPGRADED: mods -- sightOnApplyMergePitch is hookable
extern "C" inline void sightOnApplyMergePitch(std::uint32_t obj, int zero, float inX, float inZ) {
    AOM_MOD_HOOK(sightOnApplyMergePitch, obj, zero, inX, inZ);
    using namespace gamecore::player_sight_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    const float f21 = inX;  // f12 in

    std::uint8_t localDirZ[16];
    std::uint8_t yawPitchOut[16];
    std::memset(localDirZ, 0, sizeof(localDirZ));
    std::memset(yawPitchOut, 0, sizeof(yawPitchOut));
    ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(localDirZ), static_cast<int32_t>(work->charaObj));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(reinterpret_cast<float*>(yawPitchOut),
                                                   reinterpret_cast<float*>(yawPitchOut + 4),
                                                   reinterpret_cast<const float*>(localDirZ));
    const float baseYaw = *reinterpret_cast<float*>(yawPitchOut);

    std::uint8_t spInterp[16];  // uStack_70..uStack_6c
    std::memset(spInterp, 0, sizeof(spInterp));

    // layout node point (look target)
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->charaObj)));
    const std::uintptr_t node = static_cast<std::uintptr_t>(lc->posPtr.addr);
    std::uint8_t look[16];
    *reinterpret_cast<std::uint32_t*>(look + 0x0) = *ps2ptr<std::uint32_t>(node + 0x0);  // uStack_80 = *node.x
    *reinterpret_cast<float*>(look + 0x4) =
        *ps2ptr<float>(node + 0x4) + work->lookHeight;                                   // .y = node.y + *(obj+0x29C)
    *reinterpret_cast<std::uint32_t*>(look + 0x8) = *ps2ptr<std::uint32_t>(node + 0x8);  // .z = *(node+8)
    *reinterpret_cast<std::uint32_t*>(look + 0xC) = *ps2ptr<std::uint32_t>(node + 0xC);  // .w = *(node+0xc)

    // VU0 vsub.xyz : look dir = *(obj+0x1D0) - look ; store obj+0x1F0
    for (int i = 0; i < 3; ++i)
        work->predictDir[i] = work->predictHitPosition[i] - *reinterpret_cast<float*>(look + 4u * i);
    std::memcpy(&work->predictDir[3], &work->predictHitPosition[3], 4);  // w lane preserved (vsub.xyz only)

    ::manager::GAMEUTIL_check_and_get_normalize_vector(work->predictDir, nullptr, work->predictDir);
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&work->predictYaw, &work->hopePitch, work->predictDir);

    const float baseTarget =
        decideYawPitchControl(f21, inZ, obj, static_cast<std::int32_t>(zero));  // (a0=obj,a1=zero,f12=inX,f13=inZ)
    work->hopeYaw = ::manager::GAMEUTIL_increase_yaw(work->predictYaw, baseTarget, nullptr);

    if (work->useAltPosLimit == 1 || work->useAltNegLimit == 1) {  // 700=0x2bc, 0x2c0
        const float a = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawLimitCenter, nullptr);
        const float b = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawPosLimitAlt, nullptr);
        const float c = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawNegLimitAlt, nullptr);
        work->hopeYaw = ::manager::GAMEUTIL_get_limit_clip_yaw_abs(work->hopeYaw, a, b, c, nullptr);
    }

    if (zero == 1) {
        // EE: f12=0.0, a0=s2+0x22C  (reset spring cntrl to value 0)
        ::manager::reset_double_spring_interp_cntrl(&work->spring22C, 0.0f);
        *reinterpret_cast<float*>(spInterp) = baseYaw;  // uStack_70 = baseYaw
        ::manager::reset_double_spring_interp_cntrl3D(work->spring250, reinterpret_cast<const float*>(spInterp));
        return;
    }

    // ---- double-spring drive (0x40163c18..0x40163d28) ----
    const std::uintptr_t gvar = reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta);  // gcGlobalVar+0x180 spring k
    *reinterpret_cast<float*>(spInterp + 4) = work->hopePitch;                             // uStack_6c = *(obj+0x204)
    // gvar == gcGlobalVar+0x180 (the spring-k float addr); EE passes f13=*(gvar).
    const float springK = *ps2ptr<float>(gvar);
    std::int32_t yawLimitOn;
    if (work->yawBandPos == 0.0f && work->yawBandNeg == 0.0f) {
        // EE: a0=s2+0x22C, f12=0.0(in), f13=springK, a1=0(mode)
        doit_double_spring_interp_cntrl(reinterpret_cast<std::uint8_t*>(&work->spring22C), 0.0f, springK, 0);
        *reinterpret_cast<float*>(spInterp) = work->hopeYaw;  // uStack_70 = *(obj+0x208)
        // EE: a0=s2+0x250, a1=spInterp(valVec), a2=0(mode), f12=springK
        doit_double_spring_interp_cntrl3D(reinterpret_cast<std::uint8_t*>(&work->spring250), spInterp, 0, springK);
        yawLimitOn = work->yawLimitOn;
    } else {
        const float radi = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(work->spring250.value[0], work->hopeYaw);
        bool inBand;
        if (0.0f <= radi)
            inBand = radi < work->yawBandPos;
        else
            inBand = work->yawBandNeg < radi;
        float driveIn = inBand ? radi : work->spring22C.value;
        // EE: a0=s2+0x22C, f12=driveIn(in), f13=springK, a1=0(mode)
        doit_double_spring_interp_cntrl(reinterpret_cast<std::uint8_t*>(&work->spring22C), driveIn, springK, 0);
        if (!inBand)
            *reinterpret_cast<float*>(spInterp) =
                ::manager::GAMEUTIL_increase_yaw(work->hopeYaw, -work->spring22C.value, nullptr);
        else
            *reinterpret_cast<float*>(spInterp) = work->spring250.value[0];
        // EE: a0=s2+0x250, a1=spInterp(valVec), a2=0(mode), f12=springK
        doit_double_spring_interp_cntrl3D(reinterpret_cast<std::uint8_t*>(&work->spring250), spInterp, 0, springK);
        yawLimitOn = work->yawLimitOn;
    }

    if (yawLimitOn == 1) {  // LAB_40163d30
        const float a = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawLimitCenter, nullptr);
        const float b = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawPosLimit, nullptr);
        const float c = ::manager::GAMEUTIL_increase_yaw(baseYaw, work->yawNegLimit, nullptr);
        work->spring250.value[0] =
            ::manager::GAMEUTIL_get_limit_clip_yaw_abs(work->spring250.value[0], a, b, c, nullptr);
    }
}

// Exact port of rotateRiderOrHorseYawAbs (PREVIEW GAMECORE 0x40164E20)
// Name invented: not in the binary
// UPGRADED: mods -- rotateRiderOrHorseYawAbs is hookable
extern "C" inline void rotateRiderOrHorseYawAbs(std::uint32_t obj, float v) {
    AOM_MOD_HOOK(rotateRiderOrHorseYawAbs, obj, v);
    using namespace gamecore::player_sight_re;
    using ::kernel::ps2mem::ps2ptr;
    const ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    const std::int64_t horse = ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj);
    const std::uint32_t turnObj = (horse != 0) ? static_cast<std::uint32_t>(horse) : work->charaObj;
    ::manager::GAMEUTIL_act_axis_rot_root_quaternion_abs(ps2ptr<std::uint8_t>(turnObj),
                                                         reinterpret_cast<const float*>(::YUnitVector), v);
}

// Name invented: not in the binary
extern "C" inline void requestSightOnTurnLeft(std::uint32_t obj) {
    requestPlayerOrHorseMotion(
        obj, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerSightOnTurnLeft")),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRHorseSightOnTurnLeft")));
}

// Name invented: not in the binary
extern "C" inline void requestSightOnTurnRight(std::uint32_t obj) {
    requestPlayerOrHorseMotion(
        obj, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerSightOnTurnRight")),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRHorseSightOnTurnRight")));
}

#endif  // AOM_PLAYER_SIGHT_SUBWORKERS_RE_H
