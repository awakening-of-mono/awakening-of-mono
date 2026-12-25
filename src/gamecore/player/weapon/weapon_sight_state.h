#pragma once
#include "../player_loop_decls.h"
#include "../../camera/camera_options_backend.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/character_work_struct.h"
#include "../../../manager/motion/motion_kind_struct.h"

namespace manager {
inline float GAMEUTIL_get_dist_ratio(float val, float near, float far);  // game_util/pitch.h
struct DoubleSpringInterpCntrl;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);
}  // namespace manager
extern "C" void doit_double_spring_interp_cntrl(std::uint8_t* ctx, float in, float springK, int32_t mode);
inline bool is_enable_reach_src_yaw_nico_sight_on(float targetAngle, uint8_t* outAngle,
                                                  uint8_t* cameraWork);  // game_util/cleanup_object_resources.h

namespace gamecore {
struct YawPitchCntrl;
inline float get_merge_yaw_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl);
inline void get_radiate_direction_nico_sight_on(void* obj, void* work);

namespace player_start_re {

// Exact port of resetAccumulateAttackFlagUnlessMotion49 (RETAIL GAMECORE 0x4017A7A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401717A0 -- character work offsets
// UPGRADED: mods -- resetAccumulateAttackFlagUnlessMotion49 is hookable
inline void resetAccumulateAttackFlagUnlessMotion49(std::uint32_t obj, std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(resetAccumulateAttackFlagUnlessMotion49, obj, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    namespace L = plh_link;
    if (aiwork->accumulateAttack == 1) {
        // a0 flows in unchanged from entry — the jal's delay slot (0x401717c4) is a nop.
        std::int64_t mk = ::manager::GAMEUTIL_get_motion_kind(  // 401717c0
            static_cast<std::int32_t>(obj));
        if (mk != 0 &&
            static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(mk))->motionType) ==
                ::manager::kMotionTypeGripAttack)
            return;  // beql v0,49 -> keep flag
        aiwork->accumulateAttack = 0;
    }
}

// Exact port of configureSightControlParams (RETAIL GAMECORE 0x401777D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016F2D8 -- the player-data block at aiwork+0x184 moved its fields 0x74..0xE0 up by 4
// UPGRADED: mods -- configureSightControlParams is hookable
inline void configureSightControlParams(std::uint32_t obj, std::uint32_t aiwork) {
    AOM_MOD_HOOK(configureSightControlParams, obj, aiwork);
    ::gamecore::PlayerWork* const aiworkObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiwork);
    namespace L = plh_link;
    const std::uint32_t sightBase = aiwork + offsetof(::gamecore::PlayerWork, sightOn190);  // s2 = a0 to set_parameter
    ::gamecore::PlayerEditWorkInitData* pd = aiworkObj->editWorkInitData.get();

    // --- 1. 19-slot expression scratch (all pre-zeroed by the binary) ---
    float sc[19];
    for (int i = 0; i < 19; ++i)
        sc[i] = 0.0f;

    {
        std::uint8_t* P[19];
        for (int i = 0; i < 19; ++i)
            P[i] = reinterpret_cast<std::uint8_t*>(&sc[i]);
        // a0..t3 (8) + 11 stack ptrs + obj (the 0x182338 ABI: 19 out-ptrs then obj).
        L::get_sight_on_cntrl_param_player_expression(
            reinterpret_cast<float*>(P[0]), P[1], P[2], P[3], P[4], P[5], P[6], P[7], P[8], P[9], P[10], P[11], P[12],
            P[13], P[14], P[15], P[16], P[17], P[18],
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)), nullptr, nullptr);
    }

    const float s120 = sc[8], s124 = sc[9], s128 = sc[10], s12c = sc[11];
    const float s130 = sc[12], s134 = sc[13], s138 = sc[14], s13c = sc[15];
    const float s140 = sc[16], s144 = sc[17], s148 = sc[18];
    const float s14c = sc[0], s150 = sc[1], s154 = sc[2], s158 = sc[3];
    const float s15c = sc[4], s160 = sc[5], s164 = sc[6], s168 = sc[7];

    // --- 3. the negated / scaled half-extents (disasm-verified) ---
    const float halfYawRange = pd->ofstYawRange * 0.5f;
    const float halfPitchRange = pd->ofstPitchRange * 0.5f;
    const float negHalfYawRange = -halfYawRange;      // neg.s f4,f20
    const float negHalfPitchRange = -halfPitchRange;  // neg.s f5,f21

    // The int-typed set_parameter_nico_sight_on params take the float's bits: the EE passes the
    // same 32-bit word, and the callee writes it raw then deg2rad-scales.

    {
        using ::gamecore::set_parameter_nico_sight_on;
        set_parameter_nico_sight_on(
            /*p1 (sight+0x1c) f12*/ s158,
            /*p2 (sight+0x20) f13*/ s15c,
            /*p3 (sight+0x24) f14*/ s160,
            /*p4 (sight+0x28) f15*/ s164,
            /*p5 (sight+0x2c) f16*/ s168,
            /*p6 (sight+0x30) f17*/ s120,
            /*p7 (sight+0x34) f18*/ s124,
            /*p8 (sight+0x44) f19*/ s134,
            /*p9  base   a0 */ reinterpret_cast<char*>(static_cast<std::uintptr_t>(sightBase)),
            /*p10(sight+0x10) a1*/ __builtin_bit_cast(int, s14c),
            /*p11(sight+0x14) a2*/ __builtin_bit_cast(int, s150),
            /*p12(sight+0x18) a3*/ __builtin_bit_cast(int, s154),
            /*p13(sight+0x38) t0*/ __builtin_bit_cast(int, s128),
            /*p14(sight+0x3c) t1*/ __builtin_bit_cast(int, s12c),
            /*p15(sight+0x40) t2*/ __builtin_bit_cast(int, s130),
            /*p16          t3*/ 1,  // 4016f40c addiu t3,zero,1
            /*p17(sight+0x48) sp+0x00*/ s138,
            /*p18(sight+0x4c) sp+0x08*/ s13c,
            /*p19(sight+0x50) sp+0x10*/ s140,
            /*p20(sight+0x54) sp+0x18*/ s144,
            //'s two FP arguments
            /*p21 sp+0x20*/ pd->yawInputBorder,    // 4016f424 / 4016f42c
            /*p22 sp+0x28*/ pd->pitchInputBorder,  // 4016f434 / 4016f440
                                                   //: eight register floats plus the ninth on its stack
            /*p23 sp+0x30*/ s148,                  // 4016f420 / 4016f438
            /*p24 sp+0x38*/ halfYawRange,          // 4016f43c
            /*p25 sp+0x40*/ negHalfYawRange,       // 4016f444
            /*p26 sp+0x48*/ pd->ofstYawInitVel,    // 4016f44c / 4016f454
            /*p27 sp+0x50*/ pd->ofstYawAccel,      // 4016f45c / 4016f484
            /*p28 sp+0x58*/ pd->ofstYawDecAngle,   // 4016f488 / 4016f48c
            /*p29 sp+0x60*/ pd->ofstYawDecRatioPow,
            /*p30 sp+0x68*/ pd->ofstYawNormMaxVel,
            /*p31 sp+0x70*/ pd->ofstYawDecMaxVel,  // 4016f4a0 / 4016f4a4
                                                   //'s six FP arguments
            /*p32 sp+0x78*/ pd->baseYawInitVel,
            /*p33 sp+0x80*/ pd->baseYawAccel,
            /*p34 sp+0x88*/ pd->baseYawBrake,
            /*p35 sp+0x90*/ pd->baseYawMaxVel,
            /*p36 sp+0x98*/ pd->baseYawLimitDecAngle,
            /*p37 sp+0xa0*/ pd->baseYawLimitDecRatioPow,
            //: f13..f19 plus the ninth on its stack (the callee zeroes f12)
            /*p38 sp+0xa8*/ halfPitchRange,     // 4016f4d4
            /*p39 sp+0xb0*/ negHalfPitchRange,  // 4016f4d8
            /*p40 sp+0xb8*/ pd->ofstPitchInitVel,
            /*p41 sp+0xc0*/ pd->ofstPitchAccel,
            /*p42 sp+0xc8*/ pd->ofstPitchDecAngle,
            /*p43 sp+0xd0*/ pd->ofstPitchDecRatioPow,
            /*p44 sp+0xd8*/ pd->ofstPitchNormMaxVel,
            /*p45 sp+0xe0*/ pd->ofstPitchDecMaxVel,  // 4016f508 / 4016f50c
            /*p46 sp+0xe8*/ 1,                       // 4016f3fc addiu v1,zero,1 / 4016f510 sw v1,232(sp)
                                                     //'s six FP arguments
            /*p47 sp+0xf0*/ pd->basePitchInitVel,    // 4016f514 / 4016f518
            /*p48 sp+0xf8*/ pd->basePitchAccel,
            /*p49 sp+0x100*/ pd->basePitchBrake,
            /*p50 sp+0x108*/ pd->basePitchMaxVel,
            /*p51 sp+0x110*/ pd->basePitchLimitDecAngle,
            /*p52 sp+0x118*/ pd->basePitchLimitDecRatioPow);  // 4016f53c / 4016f544, the jal's delay slot
    }

    std::int64_t lr = L::GAMEUTIL_get_sight_on_reverse_cntrlLR_bool();  // s1 = v0 (a1)
    std::int64_t ud = L::GAMEUTIL_get_sight_on_reverse_cntrlUD_bool();  // s0 = v0 (a2)
    float velRatio = L::GAMEUTIL_get_sight_on_angle_vel_ratio_float();  // f12 = f0
    // The bit-pattern memcpy that stood here existed only because the callee declared its
    // f12 argument uint32_t; the callee now takes a float, so the ratio is passed directly.
    ::gamecore::set_option_parameter_nico_sight_on(
        velRatio,                         // effectiveRatio (f12)
        static_cast<int>(sightBase),      // sightOnAddr (a0; +0xc inside)
        static_cast<std::uint64_t>(lr),   // reverseYaw (a1, discarded by body)
        static_cast<std::uint64_t>(ud));  // reversePitch (a2)
}

// Exact port of getWeaponSightAimPoint (RETAIL GAMECORE 0x40177618), unnamed FUN_40177618
// Name invented: not in the binary
// The sight-on hit prediction blended toward the radiate ray through the double spring at +0x470:
// the spring tracks 1 - GAMEUTIL_get_dist_ratio(|yaw miss|, 10 deg, 35 deg), or 1 when the yaw is reachable.
// a2 (the object) is set by the caller but never read.
inline void getWeaponSightAimPoint(std::uint8_t* out, std::uint32_t aiworkRaw) {
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    using namespace vu0;
    ::gamecore::SightOnWork* const sight = &aiwork->sightOn190;
    float missYaw = 0.0f;  // sp+0x40
    const float yaw = ::gamecore::get_merge_yaw_nico_yaw_pitch_cntrl(&sight->yawPitchCntrl);
    float target = 1.0f;
    if (!::is_enable_reach_src_yaw_nico_sight_on(yaw, reinterpret_cast<std::uint8_t*>(&missYaw),
                                                 reinterpret_cast<std::uint8_t*>(sight))) {
        float a = missYaw;
        if (a < 0.0f)
            a = -a;
        target = 1.0f - ::manager::GAMEUTIL_get_dist_ratio(a, 0x1.657184p-3f, 0x1.38c352p-1f);
    }
    ::doit_double_spring_interp_cntrl(aiwork->sightAimSpring, target, gcGlobal()->gameDelta, 0);
    alignas(16) float hit[4];      // sp+0x20
    alignas(16) float radiate[4];  // sp+0x30
    alignas(16) float ray[4];      // sp+0x10
    alignas(16) float aim[4];      // sp+0x00
    ::gamecore::get_predict_hit_position_nico_sight_on(hit, reinterpret_cast<const char*>(sight));
    ::gamecore::get_radiate_direction_nico_sight_on(radiate, sight);
    const float* const ik = &aiwork->attentionPos[0];
    const float dx = ik[0] - hit[0], dy = ik[1] - hit[1], dz = ik[2] - hit[2];
    const float len = vsqrt(dx * dx + dy * dy + dz * dz);
    radiate[0] *= len;
    radiate[1] *= len;
    radiate[2] *= len;
    ray[0] = ik[0] + radiate[0];
    ray[1] = ik[1] + radiate[1];
    ray[2] = ik[2] + radiate[2];
    ray[3] = ik[3];
    const float t = reinterpret_cast<const float&>(aiwork->sightAimSpring[28]);
    aim[0] = hit[0] * t + ray[0] * (1.0f - t);
    aim[1] = hit[1] * t + ray[1] * (1.0f - t);
    aim[2] = hit[2] * t + ray[2] * (1.0f - t);
    aim[3] = hit[3];
    // 0x4017776c/70 vaddbc.x.y, vaddbc.x.z: lane x holds the full squared distance.
    const float ex = ik[0] - aim[0];
    const float ey = ik[1] - aim[1];
    const float ez = ik[2] - aim[2];
    if ((ex * ex + ey * ey) + ez * ez < 0x1.47ae14p-7f)
        std::memcpy(aim, hit, 16);
    std::memcpy(out, aim, 16);
    reinterpret_cast<float*>(out)[3] = 1.0f;
}

// Exact port of updateWeaponSightState (RETAIL GAMECORE 0x401774E8), unnamed FUN_401774e8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016F1B8 -- the aim point comes from getWeaponSightAimPoint, the sight parameters are skipped while +0x180 is set, and the double spring at +0x470 resets when sight-on ends; character work offsets
// UPGRADED: AOM_AIM_RIGHT_STICK -- the aim reads the right stick (pad record +0x56/+0x57, two bytes past the left stick's) with the same per-axis threshold
// UPGRADED: mods -- updateWeaponSightState is hookable
inline void updateWeaponSightState(std::uint32_t obj, std::uint32_t aiwork) {
    AOM_MOD_HOOK(updateWeaponSightState, obj, aiwork);
    ::gamecore::PlayerWork* const aiworkObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiwork);
    namespace L = plh_link;
    const std::uint32_t sightPtr = aiwork + offsetof(::gamecore::PlayerWork, sightOn190);

    std::memcpy(aiworkObj->prevWeaponMarkerPos, aiworkObj->weaponMarkerPos, 16);
    aiworkObj->prevWeaponTargetMarker = aiworkObj->weaponTargetMarker;

    const std::int64_t active = L::is_doing_nico_sight_on(sightPtr);
    using Opt = ::gamecore::CameraOptionsBackend;
    Opt::aimingWithRightStick() = active == 1 && Opt::aimRightStick();
    if (active == 1) {
        float aimX = 0.0f, aimZ = 0.0f;  // sp+0, sp+4
        if (Opt::aimingWithRightStick()) {
            alignas(16) float v[4];
            ::kernel::iosPadGetXZInputLwithThresholdIndepAxis(
                v, reinterpret_cast<const std::uint8_t*>(::manager::padManagerData()) + 2, 0x1.333332p-2f);
            aimX = v[0];
            aimZ = v[2];
        } else {
            L::GAMEUTIL_get_1p_left_analog_input_extend(&aimX, &aimZ, 0x1.333332p-2f, 0);
        }
        if (aiworkObj->actionDamageFlag == 0) {
            configureSightControlParams(obj, aiwork);
            const float range = L::GetWeaponRange();
            L::doit_nico_sight_on(sightPtr, range, aimX, aimZ);
        }
        getWeaponSightAimPoint(reinterpret_cast<std::uint8_t*>(&aiworkObj->weaponMarkerPos[0]), aiwork);
        aiworkObj->weaponTargetMarker = static_cast<std::uint8_t>(active);
        ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        ::gamecore::sprWeaponSetMarker(
            reinterpret_cast<const std::uint8_t*>(&aiworkObj->weaponMarkerPos[0]),
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(lc->posPtr.addr)), 1);
        aiworkObj->player1State = static_cast<std::uint32_t>(active);
    } else {
        ::manager::reset_double_spring_interp_cntrl(
            reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(&aiworkObj->sightAimSpring[0]), 1.0f);
        std::memcpy(aiworkObj->weaponMarkerPos, ZeroPoint, 16);
        aiworkObj->weaponTargetMarker = 0;
        ::gamecore::sprWeaponSetMarker(nullptr, nullptr, 0);
    }
}
}  // namespace player_start_re
}  // namespace gamecore
