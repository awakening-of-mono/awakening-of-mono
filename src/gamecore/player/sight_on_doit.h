#ifndef AOM_PLAYER_WEAPONSIGHT_LEAVES_RE_H
#define AOM_PLAYER_WEAPONSIGHT_LEAVES_RE_H

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "player_expression_params.h"
#include "../nico/sight_on_work_struct.h"
#include "../nico/yaw_pitch_cntrl.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

namespace manager {
inline int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);
}  // game_util/pitch.h
namespace gamecore {
inline float get_base_yaw_move_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);  // 0x4010D320
inline float get_base_yaw_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);       // 0x4010D340
}  // nico/yaw_pitch_cntrl.h

extern "C" {
// --- doit_nico_sight_on callees ---
std::int64_t is_doing_nico_sight_on(std::uint32_t sightPtr);  // 0x40164C70 (ported, sight_on.h)
// MANAGER GAMEUTIL angle helpers (0x402xxxxx, ported elsewhere):

// doit_nico_sight_on's THREE static sight sub-workers (no symbol; deep
// sub-leaves, NOT in the LANE-B leaf list — NOT-CLOSED, must be ported by a
// later wave; signatures EE-verified from the call sites in doit):
void updateYawPitchControllerFromInput(std::uint32_t obj, float inX, float inZ);  // 0x40164128
void sightOnApplyBaseYaw(std::uint32_t obj, int zero, float range);               // 0x401635D0
void sightOnApplyMergePitch(std::uint32_t obj, int zero, float inX, float inZ);   // 0x40163A78
void requestSightOnTurnRight(std::uint32_t obj);                                  // 0x40164E98
void requestSightOnTurnLeft(std::uint32_t obj);                                   // 0x40164E70
void rotateRiderOrHorseYawAbs(std::uint32_t obj, float v);                        // 0x40164E20

void CancelSwordEffect();                                                    // 0x401AD8B0 (ported)
void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);  // 0x401A98D8 (ported)
extern std::uint32_t SH_WeaponListDEFAULT[8];                                // GAMECORE runtime-linked
}

// Exact port of doit_nico_sight_on (RETAIL GAMECORE 0x4016DC00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40163F20 -- the band limit is 0x3E32B8C2 (preview 0x3E32B8C1) and the turn threshold 0x4011361D (preview 0x3FF5BE09)
// UPGRADED: mods -- doit_nico_sight_on is hookable
extern "C" inline void doit_nico_sight_on(std::uint32_t sightPtr, float range, float inX, float inZ) {
    AOM_MOD_HOOK(doit_nico_sight_on, sightPtr, range, inX, inZ);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(sightPtr);
    const float f22 = range;  // f12
    const float f20 = inX;    // f13
    const float f21 = inZ;    // f14

    const std::int64_t doingState = is_doing_nico_sight_on(sightPtr);
    if (doingState != 1)
        return;

    // h164128(obj, f12=f20, f13=f21) ; h1635d0(obj, 0, f12=f22) ; h163a78(obj, 0, f12=f20, f13=f21)
    updateYawPitchControllerFromInput(sightPtr, f20, f21);
    sightOnApplyBaseYaw(sightPtr, 0, f22);
    sightOnApplyMergePitch(sightPtr, 0, f20, f21);

    work->yawLimitExceeded = 0;

    const std::int32_t v1state = work->aimTurnMode;

    const ::gamecore::YawPitchCntrl* const yp = &work->yawPitchCntrl;
    if (v1state == ::gamecore::kSightOnAimTurnFollow) {
        bool s2flag = false;
        if (work->doing == static_cast<std::int32_t>(doingState)) {
            const float bym = ::gamecore::get_base_yaw_move_nico_yaw_pitch_cntrl(yp);
            if (::manager::GAMEUTIL_is_nearly_equal_zero(bym, __builtin_bit_cast(float, 0x399d4951u)) == 0)
                s2flag = true;
        } else {
            const float by = ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(yp);
            const float dy = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(by, work->aimYawPitch[0]);
            if (__builtin_bit_cast(float, 0x3e32b8c2u) <= dy)
                s2flag = true;  // bc1tl
        }
        if (s2flag) {
            const float mr = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(work->spring250.value[0],
                                                                                 work->spring250.midValue[0]);
            if (::manager::GAMEUTIL_is_nearly_equal_zero(mr, __builtin_bit_cast(float, 0x399d4951u)) == 0) {
                if (0.0f < mr)
                    requestSightOnTurnRight(sightPtr);
                else
                    requestSightOnTurnLeft(sightPtr);
            }
        }
        rotateRiderOrHorseYawAbs(sightPtr, work->spring250.value[0]);  // every arm
        return;
    }

    if (v1state != static_cast<std::int32_t>(doingState))
        return;
    const std::int32_t yawLimitOn = work->yawLimitOn;
    if (yawLimitOn != v1state)
        return;

    // sp+0 is the direction vector, sp+16 / sp+20 the yaw / pitch out cells.
    alignas(16) float sp[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(sp)),
                                             static_cast<int32_t>(work->charaObj));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(reinterpret_cast<float*>(&sp[4]), reinterpret_cast<float*>(&sp[5]),
                                                   reinterpret_cast<const float*>(sp));
    const float incY = ::manager::GAMEUTIL_increase_yaw(sp[4], work->yawLimitCenter, nullptr);
    const float dy2 = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(incY, work->predictYaw);
    if (__builtin_bit_cast(float, 0x4011361du) <= dy2)  // bc1tl
        work->yawLimitExceeded = yawLimitOn;
}

// Exact port of get_sight_on_cntrl_param_player_expression (RETAIL GAMECORE 0x4018D8C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40182338 -- character class offsets; the kind field is bits 10..14 (0x4018D92C srl 10)
extern "C" inline void get_sight_on_cntrl_param_player_expression(
    float* p1, std::uint8_t* p2, std::uint8_t* p3, std::uint8_t* p4, std::uint8_t* p5, std::uint8_t* p6,
    std::uint8_t* p7, std::uint8_t* p8, std::uint8_t* p9, std::uint8_t* p10, std::uint8_t* p11, std::uint8_t* p12,
    std::uint8_t* p13, std::uint8_t* p14, std::uint8_t* p15, std::uint8_t* p16, std::uint8_t* p17, std::uint8_t* p18,
    std::uint8_t* p19, std::uint8_t* p20, std::uint8_t* /*pad21*/, std::uint8_t* /*pad22*/) {
    using ::kernel::ps2mem::ps2ptr;

    std::uint8_t* a1f = reinterpret_cast<std::uint8_t*>(p1);  // p1 is float* but treated as raw slot

    // --- kind index s0 ---
    const std::int32_t obj = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p20));
    std::int32_t cameraKind;
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // wave-4: canonical ported overload
    // The kind word is read through the class pointer at p_564, not from cc.
    const std::uint32_t kindRec = static_cast<std::uint32_t>(cc->latestMotion);
    if (kindRec == 0) {
        cameraKind = ::gamecore::kPlayerExpressionDefault;  // beql v0,zero -> addiu s0,1
    } else {
        const std::uint32_t w = static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(kindRec))->cameraFlags);
        cameraKind = static_cast<std::int32_t>((w >> ::manager::kMotionCameraExpressionShift) &
                                               ::manager::kMotionCameraExpressionMask);
    }

    // --- initial fills (0x401823ac..0x40182458) ---
    const float c89 = __builtin_bit_cast(float, 0x42b20000u);                      // 89.0
    const float cn89 = __builtin_bit_cast(float, 0xc2b20000u);                     // -89.0
    *reinterpret_cast<std::int32_t*>(a1f) = 0;                                     // p1 <- 0
    const bool kindBelow13 = (cameraKind < ::gamecore::kPlayerExpressionHarpoon);  // slti v1,s0,13
    *reinterpret_cast<std::int32_t*>(p2) = 2;                                      // p2 <- 2
    *reinterpret_cast<std::int32_t*>(p3) = 0;                                      // p3 <- 0
    *reinterpret_cast<std::int32_t*>(p4) = 0;                                      // p4 <- 0
    const float f0 = *reinterpret_cast<float*>(p4);                                // f0 = *(p4) = 0.0 (lwc1 f0,0(s1))
    *reinterpret_cast<float*>(p6) = f0;
    *reinterpret_cast<float*>(p5) = f0;
    *reinterpret_cast<float*>(p8) = f0;
    *reinterpret_cast<float*>(p7) = f0;  // p6,p5,p8,p7 <- 0.0
    *reinterpret_cast<float*>(p10) = f0;
    *reinterpret_cast<float*>(p9) = f0;  // p10,p9 <- 0.0
    *reinterpret_cast<std::int32_t*>(p13) = 0;
    *reinterpret_cast<std::int32_t*>(p12) = 0;
    *reinterpret_cast<std::int32_t*>(p11) = 0;  // p13,p12,p11 <- 0
    *reinterpret_cast<float*>(p16) = f0;
    *reinterpret_cast<float*>(p15) = f0;
    *reinterpret_cast<float*>(p14) = f0;  // p16,p15,p14 <- 0.0
    *reinterpret_cast<float*>(p17) = c89;
    *reinterpret_cast<float*>(p18) = cn89;  // p17 <- 89.0 ; p18 <- -89.0
    *reinterpret_cast<float*>(p19) = f0;    // p19 <- 0.0

    if (kindBelow13) {                                                         // beq v1,zero skip when s0>=13
        if (!(cameraKind < ::gamecore::kPlayerExpressionHorseStandBowBack)) {  // bnel v0(=s0<11) -> skip when s0<11
            *reinterpret_cast<std::int32_t*>(p3) = 1;                          // s0 in {11,12}: p3 <- 1
        }
    }
    bool kindBelow24 = (cameraKind < ::gamecore::kPlayerExpressionSwordHoist);  // slti s3,s0,24

    // --- 0x4018245c: p4 default (0.5 if 13<=s0<24, else 0.3) ---
    if (kindBelow24 && !kindBelow13) {                                           // s3!=0 && v1==0  => 13<=s0<24
        *reinterpret_cast<float*>(p4) = __builtin_bit_cast(float, 0x3f000000u);  // 0.5
    } else {
        *reinterpret_cast<float*>(p4) = __builtin_bit_cast(float, 0x3e999999u);  // 0.3
    }

    // --- 0x40182490: s0 in {25,26} sets p5..p8 to +/-10, +/-80 ---
    // binary: if (s0>=27) skip; if (s0<25) skip; only s0 in {25,26} falls through.
    if ((cameraKind <= ::gamecore::kPlayerExpressionHorseStandSwordHoist) &&
        !(cameraKind < ::gamecore::kPlayerExpressionHorseSwordHoist)) {
        *reinterpret_cast<float*>(p5) = __builtin_bit_cast(float, 0x41200000u);  // 10.0
        *reinterpret_cast<float*>(p6) = __builtin_bit_cast(float, 0xc1200000u);  // -10.0
        *reinterpret_cast<float*>(p7) = __builtin_bit_cast(float, 0x42a00000u);  // 80.0
        *reinterpret_cast<float*>(p8) = __builtin_bit_cast(float, 0xc2a00000u);  // -80.0
    }

    // --- 0x401824dc: s0 in {2,13,24} sets p9=+30, p10=-30 ---
    bool set_3030 = false;
    if (cameraKind == ::gamecore::kPlayerExpressionHarpoon) {
        set_3030 = true;
    } else if (cameraKind < ::gamecore::kPlayerExpressionHorseHarpoon) {
        if (cameraKind == ::gamecore::kPlayerExpressionBow)
            set_3030 = true;
    } else {
        if (cameraKind == ::gamecore::kPlayerExpressionSwordHoist)
            set_3030 = true;
    }
    if (set_3030) {
        *reinterpret_cast<float*>(p9) = __builtin_bit_cast(float, 0x41f00000u);   // 30.0
        *reinterpret_cast<float*>(p10) = __builtin_bit_cast(float, 0xc1f00000u);  // -30.0
    }

    const std::uint32_t jidx = static_cast<std::uint32_t>(cameraKind - 3);
    // The table at 0x4020DEB0 (24 words, read out of the image): every entry is 0x40182550
    // except [10] (s0=13) and [21] (s0=24), which are 0x401825FC -- the tail, i.e. the default
    // block is skipped for those two and for anything out of range.
    if (jidx < 24u && cameraKind != ::gamecore::kPlayerExpressionHarpoon &&
        cameraKind != ::gamecore::kPlayerExpressionSwordHoist) {
        {
            // ---- 0x40182550 default case ----
            if (static_cast<std::uint32_t>(cameraKind - ::gamecore::kPlayerExpressionHorseSwordHoist) < 2u) {
                *reinterpret_cast<std::int32_t*>(a1f) = 1;  // p1 <- 1
                *reinterpret_cast<std::int32_t*>(p2) = 0;   // 0x4018256C delay slot: p2 <- 0
            } else {
                *reinterpret_cast<std::int32_t*>(p2) = 1;  // p2 <- 1 (p1 unchanged)
            }
            ::gamecore::PlayerExpressionParams local;
            std::memset(&local, 0, sizeof(local));
            ::gamecore::initPlayerExpressionParams(&local, static_cast<std::uint32_t>(cameraKind));
            const std::uint32_t l_c = local.posMotion;
            const std::uint32_t l_14 = local.negMotion;
            const float l_4 = local.baseYaw;
            const float l_8 = local.posDeltaLimit;
            const float l_10 = local.negDeltaLimit;

            *reinterpret_cast<std::int32_t*>(p11) = 1;  // p11 <- 1
            *reinterpret_cast<float*>(p14) = l_4;       // p14 <- local+4 (delay slot, ALWAYS)
            if (l_c == 0)
                *reinterpret_cast<std::int32_t*>(p12) = 1;  // p12 <- 1 iff local+0xc==0
            if (l_14 == 0)
                *reinterpret_cast<std::int32_t*>(p13) = 1;  // p13 <- 1 iff local+0x14==0
            *reinterpret_cast<float*>(p17) = l_8;           // p17 <- local+8
            *reinterpret_cast<float*>(p15) = l_8;           // p15 <- local+8
            *reinterpret_cast<float*>(p18) = l_10;          // p18 <- local+0x10
            *reinterpret_cast<float*>(p16) = l_10;          // p16 <- local+0x10
            // p17 += 1.0 ; p18 -= 1.0
            {
                float a = 0.0f;
                std::memcpy(&a, p17, 4);
                a += 1.0f;
                *reinterpret_cast<float*>(p17) = a;
            }
            {
                float a = 0.0f;
                std::memcpy(&a, p18, 4);
                a -= 1.0f;
                *reinterpret_cast<float*>(p18) = a;
            }
        }
    }

    // ---- 0x401825FC/0x40182600 tail, reached from the default block, from the two table
    // entries that point straight at it, and from the out-of-range branch ----
    if (cameraKind < ::gamecore::kPlayerExpressionHorseStandSwordHoist) {  // 401825FC/40182600
        if (kindBelow24)
            *reinterpret_cast<float*>(p19) = __builtin_bit_cast(float, 0x40a00000u);  // 40182608 taken -> 40182620: 5.0
        else
            *reinterpret_cast<float*>(p19) = __builtin_bit_cast(float, 0xc0a00000u);  // 40182610..1C: -5.0
    } else {
        *reinterpret_cast<float*>(p19) = __builtin_bit_cast(float, 0x40a00000u);  // 40182620..2C: 5.0
    }
}

#endif  // AOM_PLAYER_WEAPONSIGHT_LEAVES_RE_H
