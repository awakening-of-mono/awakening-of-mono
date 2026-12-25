#pragma once

#include <cstdint>
#include <cstring>
#include "../ios/isys_accessors.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"

namespace manager {
// MANAGER 0x402061E0.  The argument ORDER carries the UNRECOVERABLE note at its body.
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
inline int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);
inline void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl);
inline float GAMEUTIL_get_limit_clip_yaw_abs(float currentYaw, float targetYaw, float posLimit, float negLimit,
                                             int* outClipped);
inline float GAMEUTIL_increase_pitch_limit_clip(float pitch, float delta, float maxUp, float maxDown, int* outChanged,
                                                bool clampToLimit);
}
namespace gamecore {
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);
}
namespace manager {
inline void GAMEUTIL_act_axis_rot_root_quaternion_abs(uint8_t* object, const float* axis, float angleRad);
}
#include "../camera/camera_options_backend.h"

extern "C" void get_hope_camera_direction_nico_sight_on(std::uint8_t* outBasis, std::uint32_t obj);

extern "C" void sightOnApplyBaseYaw(std::uint32_t obj, int zero, float range);
extern "C" void sightOnApplyMergePitch(std::uint32_t obj, int zero, float inX, float inZ);
namespace manager {
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src);  // 0x40209350
}

inline int32_t get_boss_interest_position_game_camera(float* posOut, const char* gameCam);

#include "yaw_pitch_cntrl.h"
#include "sight_on_work_struct.h"
#include "yaw_pitch_cntrl.h"
#include <cstdint>

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {

// Exact port of end_nico_sight_on (PREVIEW GAMECORE 0x40164C48):
// UPGRADED: mods -- end_nico_sight_on is hookable
inline void end_nico_sight_on(int sightWorkPtr) {
    AOM_MOD_HOOK(end_nico_sight_on, sightWorkPtr);
    ::gamecore::SightOnWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::SightOnWork>(static_cast<std::uint32_t>(sightWorkPtr));
    work->doing = 0;                                 // 0x40164c58  active
    work->charaObj = 0;                              // 0x40164c60  targetObj
    work->buttonCtx = 0;                             // 0x40164c64  buttonCtx
    end_nico_yaw_pitch_cntrl(&work->yawPitchCntrl);  // 0x40164c68 tail
}

// Object type IDs â€” confirmed from decompilation
// Checked at obj_data+0x360 (short)
namespace ObjType {
constexpr int16_t PLAYER = 2;    // GAMEUTIL_is_player_obj: type == 2
constexpr int16_t HORSE = 3;     // GAMEUTIL_is_horse_obj: type == 3
constexpr int16_t BOSS = 4;      // GAMEUTIL_is_boss_obj: type == 4
constexpr int16_t INVALID = -1;  // default when obj_data is null (-1000000 cast to short)
}

// --- Sight-On Accessors (taking AIWork or parent struct base pointer) ---

// Exact port of get_hope_yaw_nico_sight_on (RETAIL GAMECORE 0x4016EB70)
// UPGRADED: mods -- get_hope_yaw_nico_sight_on is hookable
//   Returns float at [param + 0x208] (hope yaw).
//   Assembly: jr ra; lwc1 f0,520(a0)
inline float get_hope_yaw_nico_sight_on(const char* basePtr) {
    AOM_MOD_HOOK(get_hope_yaw_nico_sight_on, basePtr);
    return reinterpret_cast<const ::gamecore::SightOnWork*>(basePtr)->hopeYaw;
}

// Exact port of get_hope_pitch_nico_sight_on (RETAIL GAMECORE 0x4016EB78)
// UPGRADED: mods -- get_hope_pitch_nico_sight_on is hookable
//   Returns float at [param + 0x204] (hope pitch).
//   Assembly: jr ra; lwc1 f0,516(a0)
inline float get_hope_pitch_nico_sight_on(const char* basePtr) {
    AOM_MOD_HOOK(get_hope_pitch_nico_sight_on, basePtr);
    return reinterpret_cast<const ::gamecore::SightOnWork*>(basePtr)->hopePitch;
}

extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);
extern "C" std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);
inline void SCRGetLocalDirZ(void* outDir, void* obj);

// Exact port of nico_playerSightOnDirection (RETAIL GAMECORE 0x401794A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170990 -- character work offsets
// UPGRADED: mods -- nico_playerSightOnDirection is hookable
inline void nico_playerSightOnDirection(void* outDir, void* obj) {
    AOM_MOD_HOOK(nico_playerSightOnDirection, outDir, obj);
    std::int32_t isPlayer = static_cast<std::int32_t>(
        GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
    if (isPlayer != 1) {
        SCRGetLocalDirZ(outDir, obj);
        return;
    }

    int aiWork = static_cast<int>(reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj)));
    const int sightOn = aiWork + static_cast<int>(offsetof(::gamecore::PlayerWork, sightOn190));
    std::int32_t isSightOn = static_cast<std::int32_t>(is_doing_nico_sight_on(static_cast<std::uint32_t>(sightOn)));
    if (isSightOn == 1) {
        ::get_hope_camera_direction_nico_sight_on(static_cast<std::uint8_t*>(outDir),
                                                  static_cast<std::uint32_t>(sightOn));
        return;
    }

    SCRGetLocalDirZ(outDir, obj);
}

#include "../../kernel/math/vu0_intrinsics.h"

extern void* get_main_cameraman();
inline uint32_t is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(const ::gamecore::YawPitchCntrl* cntrl);
inline uint32_t is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(const ::gamecore::YawPitchCntrl* cntrl);

// Exact port of get_object_local_base_yaw_nico_sight_on (PREVIEW GAMECORE 0x40164CA0) --
// UPGRADED: mods -- get_object_local_base_yaw_nico_sight_on is hookable
inline float get_object_local_base_yaw_nico_sight_on(std::uint8_t* work) {
    AOM_MOD_HOOK(get_object_local_base_yaw_nico_sight_on, work);
    ::gamecore::SightOnWork* const workObj = reinterpret_cast<::gamecore::SightOnWork*>(work);
    float dir[4];        // sp+0x00 .. sp+0x0F
    float yaw = 0.0f;    // sp+0x10, zeroed at 40164cc4
    float pitch = 0.0f;  // sp+0x14, zeroed at 40164cbc

    ::manager::GAMEUTIL_get_local_directionZ(                            // 40164cc0
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(dir)),  // 40164cb4
        static_cast<int32_t>(workObj->charaObj));                        // 40164cb8

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, dir);  // 40164cd0/cc8/ccc/cd4

    return ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(  // 40164cdc
        yaw,                                                     // 40164ce0 (f12)
        workObj->spring250.value[0]);                            // 40164cd8 (f13)
}

// Exact port of getYawFromVector (PREVIEW GAMECORE 0x40164DE0)
// Name invented: not in the binary
// UPGRADED: mods -- getYawFromVector is hookable
// ALL SIXTEEN instructions, 0x40164DE0
inline float getYawFromVector(std::uint32_t obj) {
    AOM_MOD_HOOK(getYawFromVector, obj);
    float dir[4];        // sp+0x00 .. sp+0x0F
    float yaw = 0.0f;    // sp+0x10, zeroed at 40164dfc
    float pitch = 0.0f;  // sp+0x14, zeroed at 40164df4

    ::manager::GAMEUTIL_get_local_directionZ(                            // 40164df8
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(dir)),  // 40164dec
        static_cast<int32_t>(obj));                                      // 40164de8

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, dir);  // 40164e08/e00/e04/e0c

    return yaw;  // 40164e10 lwc1 f0,16(sp)
}

// Exact port of begin_nico_sight_on (PREVIEW GAMECORE 0x40164B38) -- ALL 67 instructions,
// UPGRADED: AOM_CAM_AIM_TURNS_PLAYER -- the aim starts at the camera's yaw and pitch (pitch clipped to +0x12C/+0x130): on foot the target is set facing it, or, when +0x294 is 2, left to turn to it through the merge yaw +0x280 (the aim camera's entry is told so only when it comes later this frame); riding the yaw is kept whole: the bow's and harpoon's turn requests and side poses carry the rider to it, past the mounted sword's twist limits Agro turns (updateYawPitchControllerFromInput)
// UPGRADED: mods -- begin_nico_sight_on is hookable
// UNRECOVERABLE: the POSITION of the float relative to the three GPRs.  PS2 EABI draws
// GPR and FP argument registers from independent pools, so f(float,u32,u32,u32) and
// f(u32,u32,u32,float) compile to byte-identical PS2 code and the disassembly cannot
// decide between them.  CHOICE: the float goes FIRST.  TIE-BREAKER: the only two
// in-tree declarations of THIS symbol -- player/player_control.h and
// player/weapon/weapon_combat_decls.h -- and both of its call sites already put it first, so
// this keeps every site consistent.  Do NOT "correct" it without moving all five
// together: the pools are NOT independent on the x64 host.
// (The declared TYPE was not a choice and is fixed here: both declarations spelled the
// range `uint32_t` and both call sites handed over the float's BIT PATTERN through a
// reinterpret_cast.  0x40170BD0 `jal GetWeaponRange` returns in f0 and 0x40170BF4
// `mov.s f12,f0` puts it straight into the FP argument register -- it is a float, and
// the pun is deleted at both sites in the same commit.)
//
// Arms sight-on: zero a scratch quadword, seed it with the target's yaw, latch
// active/target/buttonCtx, start the embedded yaw/pitch controller at +0x0C from that
// yaw, then reset the +0x150/+0x160 spring state from the same quadword and the two
// KERNEL constants before applying the base yaw (with the weapon range) and merging
// the pitch from zero.
inline void begin_nico_sight_on(float range, std::uint32_t sightWork, std::uint32_t target, std::uint32_t buttonCtx) {
    AOM_MOD_HOOK(begin_nico_sight_on, range, sightWork, target, buttonCtx);
    ::gamecore::SightOnWork* const work = ::kernel::ps2mem::ps2ptr<::gamecore::SightOnWork>(sightWork);  // s0

    using Opt = ::gamecore::CameraOptionsBackend;
    const bool fromCamera = Opt::aimTurnsPlayer() && Opt::cameraAngles().valid;
    float aimYaw = 0.0f;
    float aimPitch = 0.0f;
    if (fromCamera) {
        aimYaw = Opt::cameraAngles().yaw;
        aimPitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(0.0f, Opt::cameraAngles().pitch,
                                                                 work->yawPitchCntrl.maxMinPitchMax,
                                                                 work->yawPitchCntrl.maxMinPitchMin, nullptr, 0);
        Opt::aimTurnsBody() = false;
        if (GAMEUTIL_get_riding_horse_object(target) == 0) {
            // The aim camera's entry reads the flag later this frame; the sword's raise puts its entry first.
            if (work->aimTurnMode == ::gamecore::kSightOnAimTurnFollow)
                Opt::aimTurnsBody() = Opt::aimKind() != 7;
            else
                ::manager::GAMEUTIL_act_axis_rot_root_quaternion_abs(::kernel::ps2mem::ps2ptr<std::uint8_t>(target),
                                                                     ::YUnitVector, aimYaw);
        } else {
            Opt::aimHold().aimYaw = aimYaw;
            Opt::aimHold().armed = true;
        }
    }

    // 0x40164B54..0x40164B78: memset(sp+0x10, 0, 16).
    alignas(16) float yawVec[4];  // sp+0x10
    std::memset(yawVec, 0, 16);

    // 0x40164B70 / 0x40164B7C: f21 banks the FP argument, f20 = 0.0f.

    // 0x40164B80/0x40164B8C: the yaw lands in the quadword's first lane.  a0 = s1.
    yawVec[0] = fromCamera ? aimYaw : getYawFromVector(target);  // swc1 f0,16(sp)
    if (fromCamera)
        yawVec[1] = aimPitch;

    // 0x40164B94..0x40164B9C: latch the three header words.
    work->buttonCtx = buttonCtx;  // sw s3,8(s0)
    work->charaObj = target;      // sw s1,4(s0)
    work->doing = 1;              // sw v0,0(s0)

    // 0x40164BA0..0x40164BB0: two ld/sd pairs copy the quadword sp+0x10 -> sp+0x00.
    // The second `sd` is the next jal's delay slot, so the copy completes first.
    alignas(16) float springVec[4];  // sp+0x00
    std::memcpy(springVec, yawVec, 16);

    // 0x40164BAC..0x40164BC0: a0 = sightWork+0x0C, f12 = the yaw, f13 = 0.0f.
    begin_nico_yaw_pitch_cntrl(work->yawPitchCntrl, fromCamera ? aimYaw : getYawFromVector(target), aimPitch);

    work->yawLimitExceeded = 0;  // 0x40164BC4

    // 0x40164BC8..0x40164BE0: the ZeroVector store is the jal's delay slot.
    std::memcpy(work->aimYawPitch, ::ZeroVector, 16);  // sq v0,336(s0)
    ::manager::reset_double_spring_interp_cntrl3D(work->spring160,
                                                  reinterpret_cast<const float*>(springVec));  // a0=s0+352, a1=sp

    work->unused_1A0 = 0;        // 0x40164BE4
    work->prevLookDirValid = 0;  // 0x40164BE8

    // 0x40164BEC..0x40164C08: the ZeroPoint store is this jal's delay slot.
    std::memcpy(work->prevLookDir, ::ZeroPoint, 16);  // sq v1,432(s0)
    sightOnApplyBaseYaw(sightWork, 1, range);         // f12 = f21

    // 0x40164C0C..0x40164C1C: f12 = f20 = 0.0f, then f13 = f12, so BOTH are zero.
    sightOnApplyMergePitch(sightWork, 1, 0.0f, 0.0f);
}

// Exact port of get_object_local_merge_yaw_nico_sight_on (PREVIEW GAMECORE 0x40164610) --
// UPGRADED: mods -- get_object_local_merge_yaw_nico_sight_on is hookable
inline float get_object_local_merge_yaw_nico_sight_on(std::uint8_t* work) {
    AOM_MOD_HOOK(get_object_local_merge_yaw_nico_sight_on, work);
    ::gamecore::SightOnWork* const workObj = reinterpret_cast<::gamecore::SightOnWork*>(work);
    float dir[4];        // sp+0x00 .. sp+0x0F
    float yaw = 0.0f;    // sp+0x10, zeroed at 40164634
    float pitch = 0.0f;  // sp+0x14, zeroed at 4016462c

    ::manager::GAMEUTIL_get_local_directionZ(                            // 40164630
        reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(dir)),  // 40164624
        static_cast<int32_t>(workObj->charaObj));                        // 40164628

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, dir);  // 40164640/638/63c/644

    const float moveRadi = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(  // 4016464c
        yaw,                                                                     // 40164650 (f12)
        workObj->spring250.value[0]);                                            // 40164648 (f13)

    return ::manager::GAMEUTIL_increase_yaw(  // 4016465c
        moveRadi,                             // 40164660 (f12)
        workObj->spring22C.value,             // 40164658 (f13)
        nullptr);                             // 40164654 (a0 = 0)
}

// Exact port of get_merge_yaw_nico_sight_on (PREVIEW GAMECORE 0x40164D00):
// UPGRADED: mods -- get_merge_yaw_nico_sight_on is hookable
//   Tail-calls GAMEUTIL_increase_yaw(outChanged = 0, obj+0x280, obj+0x248) (0x40164D0C..1C).
inline float get_merge_yaw_nico_sight_on(void* obj) {
    AOM_MOD_HOOK(get_merge_yaw_nico_sight_on, obj);
    ::gamecore::SightOnWork* const work = static_cast<::gamecore::SightOnWork*>(obj);
    return ::manager::GAMEUTIL_increase_yaw(work->spring250.value[0], work->spring22C.value, nullptr);
}

// Exact port of get_merge_pitch_nico_sight_on (RETAIL GAMECORE 0x4016EB30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40164D28 -- the pitch limits are +-0x3FBDE44E (preview +-0x3FBDE44C)
// UPGRADED: mods -- get_merge_pitch_nico_sight_on is hookable
//   Tail-calls GAMEUTIL_increase_pitch with pitch from obj+0x284 and clamped range.
inline float get_merge_pitch_nico_sight_on(void* obj) {
    AOM_MOD_HOOK(get_merge_pitch_nico_sight_on, obj);
    return ::manager::GAMEUTIL_increase_pitch(static_cast<::gamecore::SightOnWork*>(obj)->spring250.value[1], 0.0f,
                                              1.4835298f, -1.4835298f, nullptr, 0);
}

// Exact port of get_radiate_direction_nico_sight_on (RETAIL GAMECORE 0x4016E358)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40164678 -- the pitch limits are +-0x3FBDE44E (preview +-0x3FBDE44C)
// UPGRADED: mods -- get_radiate_direction_nico_sight_on is hookable
// Computes yaw value from work+0x280 (via GAMEUTIL_increase_yaw) and pitch from work+0x284
// (via GAMEUTIL_increase_pitch with +/-1.4835298f limits), then writes direction vector
// via GAMEUTIL_get_direction_by_yaw_pitch to obj.
inline void get_radiate_direction_nico_sight_on(void* obj, void* work) {
    AOM_MOD_HOOK(get_radiate_direction_nico_sight_on, obj, work);
    ::gamecore::SightOnWork* const w = static_cast<::gamecore::SightOnWork*>(work);

    float yaw = ::manager::GAMEUTIL_increase_yaw(w->spring250.value[0], w->spring22C.value, nullptr);

    float pitch = ::manager::GAMEUTIL_increase_pitch(w->spring250.value[1], 0.0f, 1.4835298f, -1.4835298f, nullptr, 0);

    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(obj), yaw, pitch);
}

// Exact port of constructor_nico_sight_on (RETAIL GAMECORE 0x4016D070)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40163390 -- the spring speed limit is 0x40490FDA, not 0x40490FD9
// UPGRADED: mods -- constructor_nico_sight_on is hookable
inline void constructor_nico_sight_on(::gamecore::SightOnWork* work) {
    AOM_MOD_HOOK(constructor_nico_sight_on, work);
    constexpr float DAMPING = 0x1.a36e2ep-14f;  // 0x38d1b717
    constexpr float ANGLE_9 = 9.0f;
    constexpr float PI = 0x1.921fb4p+1f;  // 0x40490fda
    constexpr float ANGLE_4_5 = 4.5f;
    constexpr float NEG_ONE = -1.0f;
    constexpr float ANGLE_12 = 12.0f;
    constexpr float ANGLE_6 = 6.0f;

    work->doing = 0;
    work->charaObj = 0;
    work->buttonCtx = 0;
    constructYawPitchCntrl(work->yawPitchCntrl);

    work->yawLimitExceeded = 0;

    {
        std::memcpy(work->aimYawPitch, ZeroVector, 16);
    }

    ::manager::constructor_double_spring_interp_cntrl3D(DAMPING, 0.0f, work->spring160);
    ::manager::set_param_double_spring_interp_common(ANGLE_9, PI, ANGLE_4_5, NEG_ONE,
                                                     reinterpret_cast<float*>(&work->spring160));
    ::manager::set_rot_radi_value_flag_double_spring_interp_cntrl3D(work->spring160, 1, 0, 0);

    work->unused_1A0 = 0;
    work->prevLookDirValid = 0;

    {
        std::memcpy(work->prevLookDir, ZeroPoint, 16);
    }

    {
        std::memcpy(work->snipePosition, ZeroPoint, 16);
    }

    {
        work->predictHitFound = 0;
        std::memcpy(work->predictHitPosition, ZeroPoint, 16);
    }

    {
        work->hopeYaw = 0.0f;
        std::memcpy(work->predictDir, ZUnitVector, 16);
    }

    work->hopePitch = 0.0f;
    work->predictYaw = 0.0f;

    ::manager::constructor_double_spring_interp_cntrl(0.0001f, reinterpret_cast<float*>(&work->spring20C));
    ::manager::set_param_double_spring_interp_common(ANGLE_9, NEG_ONE, ANGLE_4_5, NEG_ONE,
                                                     reinterpret_cast<float*>(&work->spring20C));
    ::manager::constructor_double_spring_interp_cntrl(0.0001f, reinterpret_cast<float*>(&work->spring22C));
    ::manager::set_param_double_spring_interp_common(ANGLE_12, NEG_ONE, ANGLE_6, NEG_ONE,
                                                     reinterpret_cast<float*>(&work->spring22C));
    ::manager::constructor_double_spring_interp_cntrl3D(DAMPING, 0.0f, work->spring250);
    ::manager::set_param_double_spring_interp_common(ANGLE_12, NEG_ONE, ANGLE_6, NEG_ONE,
                                                     reinterpret_cast<float*>(&work->spring250));
    ::manager::set_rot_radi_value_flag_double_spring_interp_cntrl3D(work->spring250, 1, 0, 0);

    work->turnBodyToAim = 0;
    work->yawLimitCenter = 0.0f;
    work->lookHeight = 0.0f;
    work->centerYawOfsMax = 0.0f;
    work->centerYawOfsMin = 0.0f;
    work->negSideYawOfs = 0.0f;
    work->posSideYawOfs = 0.0f;
    work->yawBandNeg = 0.0f;
    work->yawBandPos = 0.0f;
    work->yawNegLimit = 0.0f;
    work->yawPosLimit = 0.0f;
    work->yawNegLimitAlt = 0.0f;
    work->yawPosLimitAlt = 0.0f;
    work->aimTurnMode = 0;
    work->invertYawComp = 0;
    work->useAltNegLimit = 0;
    work->useAltPosLimit = 0;
    work->yawLimitOn = 0;
}

// Exact port of GAMEUTIL_set_sight_on_reverse_cntrlLR (PREVIEW GAMECORE 0x40108368).
// UPGRADED: mods -- GAMEUTIL_set_sight_on_reverse_cntrlLR is hookable
inline void GAMEUTIL_set_sight_on_reverse_cntrlLR(std::int32_t value) {
    AOM_MOD_HOOK(GAMEUTIL_set_sight_on_reverse_cntrlLR, value);
    sightOnReverseCntrlLR() = value;
}

// Exact port of GAMEUTIL_get_sight_on_reverse_cntrlLR_int (PREVIEW GAMECORE 0x40108378).
// UPGRADED: mods -- GAMEUTIL_get_sight_on_reverse_cntrlLR_int is hookable
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlLR_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_reverse_cntrlLR_int);
    return sightOnReverseCntrlLR();
}

// Exact port of GAMEUTIL_set_sight_on_reverse_cntrlUD (PREVIEW GAMECORE 0x40108398).
// UPGRADED: mods -- GAMEUTIL_set_sight_on_reverse_cntrlUD is hookable
inline void GAMEUTIL_set_sight_on_reverse_cntrlUD(std::int32_t value) {
    AOM_MOD_HOOK(GAMEUTIL_set_sight_on_reverse_cntrlUD, value);
    sightOnReverseCntrlUD() = value;
}

// Exact port of GAMEUTIL_get_sight_on_reverse_cntrlUD_int (PREVIEW GAMECORE 0x401083A8).
// UPGRADED: mods -- GAMEUTIL_get_sight_on_reverse_cntrlUD_int is hookable
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlUD_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_reverse_cntrlUD_int);
    return sightOnReverseCntrlUD();
}

// Exact port of GAMEUTIL_set_sight_on_angle_vel_ratio (PREVIEW GAMECORE 0x401083C8).
// UPGRADED: mods -- GAMEUTIL_set_sight_on_angle_vel_ratio is hookable
inline void GAMEUTIL_set_sight_on_angle_vel_ratio(std::int32_t setting) {
    AOM_MOD_HOOK(GAMEUTIL_set_sight_on_angle_vel_ratio, setting);
    sightOnAngleVelRatio() = setting;
}

// Exact port of GAMEUTIL_get_sight_on_angle_vel_ratio_int (PREVIEW GAMECORE 0x401083D8).
// UPGRADED: mods -- GAMEUTIL_get_sight_on_angle_vel_ratio_int is hookable
inline std::int32_t GAMEUTIL_get_sight_on_angle_vel_ratio_int() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_angle_vel_ratio_int);
    return sightOnAngleVelRatio();
}

inline void* nico_playerGetSightOn(std::uint32_t obj);

// Exact port of AI_CheckSightOn (RETAIL GAMECORE 0x401982D8)
// 46 COP2
// UPGRADED: mods -- AI_CheckSightOn is hookable
//   UNRECOVERABLE: the C-source ORDER of the two parameters.  PS2 EABI draws GPR and FP argument
//   registers from independent pools, so `f(uint32_t,float)` and `f(float,uint32_t)` compile to
//   byte-identical code and the binary cannot decide between them.  CHOSEN: (obj, radius).
//   Tie-breaker: a0 is set in the `jal` delay slot at both call sites, i.e. it is the argument
//   the caller treats as primary, and every sibling in this file leads with the object.  There
//   are no host call sites yet, so nothing has to be kept consistent with.
//
//   WHAT IT DOES: take the first object of the gcGlobalVar+0x2B0 group; if it has a sight-on
//   work block and is actively sighting, build the sight ray (snipe position + radiate
//   direction) and test the argument object's layout position against it -- first that the
//   object is within `radius` of the RAY (perpendicular distance, computed as
//   |A|^2 - (A.B)^2/|B|^2 against radius^2), then that it lies in FRONT (dot of the radiate
//   direction with the normalized object direction > 0), and finally that the sight-on system's
//   own predicted hit point is not more than `radius` NEARER than the object.  Returns 1 when
//   the object is the thing being sighted, 0 otherwise.
//
//   VU0 -- 46 macro-mode ops, read from raw words; the masks are the whole content here:
//     4019836c 4bc62968  vadd.xyz  -- mask 0b1110, so the sum's .w is the SNIPE POSITION's .w
//     40198388/4019839c/4019841c 4bc6296c vsub.xyz -- mask 0b1110, .w survives from vfs
//     401984cc 4be629ec  vsub.xyzw -- mask 0b1111.  THE ONE FULL-WIDTH SUBTRACT in the body;
//                        reading it as another .xyz would silently change the .w that the
//                        following vmul.xyz then leaves in place.
//     401983ac/40198484 4b0001c3 `vaddbc.x.w vf7,vf0,vf0` -- mask 0b1000 = .x ONLY, broadcast
//                        lane w: vf7.x = vf0.x + vf0.w = 0 + 1 = 1.0f (vf0 is (0,0,0,1), NOT
//                        zero).  It is the multiplicand of the two vmadds that follow, so
//                        substituting a zero collapses the dot product to its first term.
//     Two DIFFERENT horizontal-sum idioms appear, and they sum into DIFFERENT LANES:
//       .x lane (401983b4/b8/bc and 4019848c/90/94): vaddabc.x.x + vmaddabc.x.y + vmaddbc.x.z,
//          each mask 0b1000, read out with `qmfc2` + `mtc1` (the .x word of the 128-bit move).
//       .w lane (4019842c/30/34, 40198450/54/58, 401984d4/d8/dc): vmulabc.w.x + vmaddabc.w.y
//          + vmaddbc.w.z, each mask 0b0001, consumed by vsqrt/vrsqrt's ftf=w field.
//     401983d0/d4 and 401983e8/ec 4b0739c1/c2 `vaddbc.x.y|z vf7,vf7,vf7` -- mask 0b1000: the
//          running sum lives in .x and y/z/w are left alone.
//     40198438/401984e0 4ba703bd `vsqrt Q,vf7w` then 40198440 `cfc2 v0,vc22` -- vc22 IS the Q
//          register, so this reads the square root back into a GPR and then into f21/f0.
//     4019845c 4be703be `vrsqrt Q,vf0w,vf7w` + 40198464 4bc0295c `vmulq.xyz vf5,vf5,Q` --
//          numerator is vf0.w = 1.0f and the mask is 0b1110, so .w is NOT scaled.  This is not
//          vu0::normalize3 (different zero-denominator result, and that helper is written for a
//          length divisor), so the ops are written out.
inline std::int32_t AI_CheckSightOn(std::uint32_t obj, float radius) {
    AOM_MOD_HOOK(AI_CheckSightOn, obj, radius);
    using namespace vu0;

    extern std::uint8_t* const gcGlobalVar;

    // Frame: `addiu sp,sp,-160`; callee saves occupy sp+0x60..0x97, so sp+0x00..0x5F is local.
    alignas(16) float snipePos[4];       // sp+0x00  snipe position
    alignas(16) float snipeRayEnd[4];    // sp+0x10  snipe position + radiate direction
    alignas(16) float radiateVec[4];     // sp+0x20  radiate direction            (s2)
    alignas(16) float toObjDir[4];       // sp+0x30  object direction, then normalized
    alignas(16) float toObj[4];          // sp+0x40  object direction
    alignas(16) float predictHitPos[4];  // sp+0x40  the predicted hit position
    alignas(16) float rayDir[4];         // sp+0x50  ray direction                (v1)

    const float f20 = radius;  // 401982f8 mov.s f20,f12

    // 40198304 SCRGetFirstObj(gcGlobalVar + 0x2B0).  The parameter is uint32_t across the whole
    // tree (a PS2 handle), so the host address is narrowed exactly as every other call site does.
    const std::uint64_t firstObj =
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));

    // 40198310 -- this call happens BEFORE the `beq s0,zero` below, with the possibly-zero
    // handle; the order is the binary's, not a convenience.
    void* const sightWork = nico_playerGetSightOn(static_cast<std::uint32_t>(firstObj));  // 4019831c s3 = v0

    if (firstObj == 0)
        return 0;  // 40198320/24 beq + v0 = 0

    // 40198328/30: `beql` -- branch-likely, so its `daddu v0,zero,zero` runs only when taken.
    if (nico_playerIsActingSightOn(static_cast<std::uint32_t>(firstObj)) == 0)
        return 0;

    // 40198338 GetLayoutClass(obj); its v0 is latched at 4019834c, i.e. in the NEXT jal's delay
    // slot, so the layout class is in hand before get_snipe_position runs.
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<std::intptr_t>(obj))));

    get_snipe_position_nico_sight_on(  // 40198348 (a0 = sp+0x00)
        snipePos, reinterpret_cast<const char*>(sightWork));
    get_radiate_direction_nico_sight_on(radiateVec, sightWork);  // 40198358 (a0 = sp+0x20)

    // 40198364..40198370  sp+0x10 = snipe + dir.  vadd.xyz: .w stays the snipe position's.
    {
        const vec4f vf5 = load(snipePos);
        const vec4f vf6 = load(radiateVec);
        store(snipeRayEnd, vec4f{vf5.x + vf6.x, vf5.y + vf6.y, vf5.z + vf6.z, vf5.w});
    }

    const float* const objPos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));

    // 40198380..4019838c  sp+0x40 = objPos - snipe   (A)
    {
        const vec4f vf5 = load(objPos);
        const vec4f vf6 = load(snipePos);
        store(toObj, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});
    }

    // 40198394..401983a0  sp+0x50 = (snipe + dir) - snipe   (B)
    {
        const vec4f vf5 = load(snipeRayEnd);
        const vec4f vf6 = load(snipePos);
        store(rayDir, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});
    }

    // 401983a4..401983c4  f0 = A . B, accumulated in the .x lane.
    float f0;
    {
        const vec4f vf5 = load(toObj);
        vec4f vf6 = load(rayDir);
        const float vf7x = VF00.x + VF00.w;                          // 401983ac -> 1.0f
        vf6 = {vf5.x * vf6.x, vf5.y * vf6.y, vf5.z * vf6.z, vf6.w};  // 401983b0 vmul.xyz
        float accx = VF00.x + vf6.x;                                 // 401983b4 vaddabc.x.x
        accx += vf7x * vf6.y;                                        // 401983b8 vmaddabc.x.y
        vf6.x = accx + vf7x * vf6.z;                                 // 401983bc vmaddbc.x.z
        f0 = vf6.x;                                                  // 401983c0/c4 qmfc2 + mtc1
    }

    // 401983c8..401983dc  f1 = |A|^2   (same .x-lane idiom)
    float f1;
    {
        vec4f vf7 = load(toObj);
        vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // 401983cc vmul.xyz
        vf7.x = vf7.x + vf7.y;                                       // 401983d0 vaddbc.x.y
        vf7.x = vf7.x + vf7.z;                                       // 401983d4 vaddbc.x.z
        f1 = vf7.x;                                                  // 401983d8/dc
    }

    // 401983e0..401983f4  f2 = |B|^2
    float rayLenSq;
    {
        vec4f vf7 = load(rayDir);
        vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // 401983e4 vmul.xyz
        vf7.x = vf7.x + vf7.y;                                       // 401983e8 vaddbc.x.y
        vf7.x = vf7.x + vf7.z;                                       // 401983ec vaddbc.x.z
        rayLenSq = vf7.x;                                            // 401983f0/f4
    }

    f0 = f0 * f0;                       // 401983f8 mul.s f0,f0,f0
    f0 = ::vu0::ps2_div(f0, rayLenSq);  // 4019840c div.s f0,f0,f2
    f1 = f1 - f0;                       // 40198410 sub.s -- perp dist^2

    // 401983fc/40198414..40198420  sp+0x30 = objPos - snipe, recomputed from a fresh
    // `lw v1,308(s0)` (the binary reloads the pointer; reproduced, not cached).
    {
        const vec4f vf5 = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr)));
        const vec4f vf6 = load(snipePos);
        store(toObjDir, vec4f{vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w});
    }

    // 40198424..40198444  f21 = |sp+0x30| via vsqrt into Q, read back through vc22.
    float objDist;
    {
        vec4f vf7 = load(toObjDir);
        vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // 40198428 vmul.xyz
        float accw = VF00.w * vf7.x;                                 // 4019842c vmulabc.w.x
        accw += VF00.w * vf7.y;                                      // 40198430 vmaddabc.w.y
        vf7.w = accw + VF00.w * vf7.z;                               // 40198434 vmaddbc.w.z
        objDist = vsqrt(vf7.w);                                      // 40198438 vsqrt (+3c vwaitq)
    }

    // 40198448..40198468  normalize sp+0x30 in place; vmulq.xyz leaves .w alone.
    {
        vec4f vf5 = load(toObjDir);
        vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // 4019844c vmul.xyz (.w dead)
        float accw = VF00.w * vf7.x;                                      // 40198450 vmulabc.w.x
        accw += VF00.w * vf7.y;                                           // 40198454 vmaddabc.w.y
        vf7.w = accw + VF00.w * vf7.z;                                    // 40198458 vmaddbc.w.z
        const float qn = vrsqrt(VF00.w, vf7.w);                           // 4019845c vrsqrt (+60 vwaitq)
        vf5 = {vf5.x * qn, vf5.y * qn, vf5.z * qn, vf5.w};                // 40198464 vmulq.xyz
        store(toObjDir, vf5);                                             // 40198468 sqc2
    }

    // 4019846c/70/74  c.ole.s f1,f0 (f0 = radius^2), bc1f -> return 0.
    if (!(f1 <= f20 * f20))
        return 0;

    // 4019847c..4019849c  f1 = radiateDir . normalize(objDir), accumulated in the .x lane.
    float dotDir;
    {
        const vec4f vf5 = load(radiateVec);
        vec4f vf6 = load(toObjDir);
        const float vf7x = VF00.x + VF00.w;                          // 40198484 -> 1.0f
        vf6 = {vf5.x * vf6.x, vf5.y * vf6.y, vf5.z * vf6.z, vf6.w};  // 40198488 vmul.xyz
        float accx = VF00.x + vf6.x;                                 // 4019848c vaddabc.x.x
        accx += vf7x * vf6.y;                                        // 40198490 vmaddabc.x.y
        vf6.x = accx + vf7x * vf6.z;                                 // 40198494 vmaddbc.x.z
        dotDir = vf6.x;                                              // 40198498/9c
    }

    // 401984a0..401984ac  c.olt.s f0(=0.0f),f1 ; bc1f -> 0x40198510 which sets v0 = 0.
    if (!(0.0f < dotDir))
        return 0;

    // 401984b4  get_predict_hit_position_nico_sight_on(sp+0x40, sightWork).  The callee sets v0
    // with `lw v0,480(a1)` in its `jr ra` delay slot, so this is the integer word, tested at
    // 401984bc with `beq v0,zero`.
    const std::int32_t predictHit =
        get_predict_hit_position_nico_sight_on(predictHitPos, reinterpret_cast<const char*>(sightWork));
    if (predictHit == 0) {
        return 1;  // 401984c0 delay slot v0 = 1
    }

    float f0b;
    {
        const vec4f vf5 = load(predictHitPos);
        const vec4f vf6 = load(snipePos);
        vec4f vf7 = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w - vf6.w};  // 401984cc vsub.xyzw
        vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};                // 401984d0 vmul.xyz
        float accw = VF00.w * vf7.x;                                               // 401984d4 vmulabc.w.x
        accw += VF00.w * vf7.y;                                                    // 401984d8 vmaddabc.w.y
        vf7.w = accw + VF00.w * vf7.z;                                             // 401984dc vmaddbc.w.z
        f0b = vsqrt(vf7.w);                                                        // 401984e0 vsqrt (+e4 vwaitq)
    }

    f0b = f0b - objDist;  // 401984f0 sub.s f0,f0,f21
    if (f0b < -f20)
        return 0;
    return 1;  // 40198508
}

}  // namespace gamecore

#include <cstdint>
#include "nico_script_funcs.h"

#include "nico_script_funcs.h"
// === end transitional wrapper ===
