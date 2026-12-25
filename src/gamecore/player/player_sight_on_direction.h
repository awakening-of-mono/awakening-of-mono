#ifndef AOM_PLAYER_SIGHT_RING2_RE_H
#define AOM_PLAYER_SIGHT_RING2_RE_H

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport: the ScriptCtrlDef_* sect-0 imports
#include "../../manager/geometry/layout_class_struct.h"
#include "../nico/sight_on_work_struct.h"
#include "../nico/yaw_pitch_cntrl.h"

// ---------------------------------------------------------------------------
// In-TU callee forward-decls (exact EE-derived signatures).
// ---------------------------------------------------------------------------
namespace gamecore {
inline std::uint32_t is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);    // 0x4010D310
inline std::uint32_t is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);  // 0x4010D318
inline float get_base_yaw_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);                      // 0x4010D340
inline float get_base_pitch_nico_yaw_pitch_cntrl(const YawPitchCntrl* cntrl);                    // 0x4010D348
inline float update_base_yaw_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);               // 0x4010D0C8
inline float update_base_pitch_nico_yaw_pitch_cntrl(float value, YawPitchCntrl* yp);             // 0x4010D140
inline float get_merge_yaw_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl);                           // 0x4010D350
inline float get_merge_pitch_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl);                         // 0x4010D3C8
inline std::int64_t is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(float inX, float inZ,
                                                                           YawPitchCntrl* yp);     // 0x4010C4B8
inline void setHorseForceScriptKey(std::uintptr_t obj, std::uintptr_t keyData);                    // 0x40154D20
inline void SCRRequestMotionDirect(std::uintptr_t obj, std::uintptr_t motion);                     // 0x4013CAF8
inline std::int32_t GAMEUTIL_get_riding_horse_object(std::uint32_t obj);                           // 0x40108F38
inline std::int64_t GAMEUTIL_get_horse_move_status(std::uint8_t* outStruct, std::uint32_t horse);  // 0x40109020
}  // namespace gamecore
namespace manager {
struct DoubleSpringInterpCntrl;
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);             // 0x40209238
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src);  // 0x40209350
}  // namespace manager
inline int32_t get_boss_interest_position_game_camera(float* posOut, const char* gameCam);  // 0x401CDFA8

extern "C" {
std::int64_t get_look_at_position_game_camera(std::uint8_t* outQuad,
                                              std::uint32_t cam);  // 0x401CDB98 (a0=out,a1=cam; ret v0)

// ---- GAMECORE GAMEUTIL self-text + KERNEL/MANAGER imports ----
std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);  // 0x40108C28 (GAMECORE)
// Fixed return type: int64_t → int32_t (asm 0x40108C60: addiu v0,zero,1 is 32-bit)
std::int32_t GAMEUTIL_is_player_obj_standing_on_horse(std::uint32_t obj);  // 0x40108C60 (GAMECORE; ret v0==1)
// imports (runtime-linked at boot; a0/f12 EE shapes read from the call sites):
void GAMEUTIL_get_divide_vector_value(
    std::uint8_t* outX, std::uint8_t* outY, int zero, std::uint8_t* dir, std::uint8_t* axX, std::uint8_t* axY,
    std::uint8_t* basis);  // 0x40004C80 (a0=outX,a1=outY,a2=0,a3=dir,t0=axX,t1=axY,t2=basis)

// ---- MANAGER misc: GetLayoutClass reached via ::manager::GetLayoutClass at the
//      call sites (NOT redeclared — avoids contradicting the in-scope C++ decl). ----

void doit_double_spring_interp_cntrl(std::uint8_t* ctx, float in, float springK, int mode);  // 0x40208048

// ---- the SEVEN row symbols (defined below; MATCH player_sight_on_yaw_pitch.h
//      so the wave-5 cascade links these) ----
void computeSightOnDirection(std::uint32_t obj, float vx, float vz);                      // 0x401644A0
void updateYawPitchController(std::uint32_t obj, int branch, int flag);                   // 0x40164EC0
void requestSightOnTurnNone(std::uint32_t obj);                                           // 0x40164FD0
void get_hope_camera_direction_nico_sight_on(std::uint8_t* outBasis, std::uint32_t obj);  // 0x40164D88
void computeCameraVelocityFromHorse(std::uint8_t* outVec, std::uint32_t obj, std::uint8_t* axX, std::uint8_t* axY,
                                    std::uint8_t* basis);                                             // 0x40163770
float decideYawPitchControl(float inX, float inZ, std::uint32_t obj, std::int32_t zero);              // 0x40163DC0
void requestPlayerOrHorseMotion(std::uint32_t obj, std::uint32_t playerDef, std::uint32_t horseDef);  // 0x40164FF0
}

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {
namespace player_sight_ring2_re {

static constexpr std::uintptr_t SR_ZEROVECTOR = cell::kernel::ZeroVector;      // ZeroVector quad (0,0,0,0)
static constexpr std::uintptr_t SR_GCGLOBALVAR = cell::gamecore::gcGlobalVar;  // gcGlobalVar (sect5)

}  // namespace player_sight_ring2_re
}  // namespace gamecore

namespace manager {
std::int32_t GAMEUTIL_check_and_get_normalize_vector(float* out, float* lenOut, const float* in);  // 0x40204BA8
std::int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw, float* pitch, const float* dir);      // 0x40206368
}
// Exact port of computeSightOnDirection (RETAIL GAMECORE 0x4016E180)
// Name invented: not in the binary
// UPGRADED: mods -- computeSightOnDirection is hookable
extern "C" inline void computeSightOnDirection(std::uint32_t obj, float vx, float vz) {
    AOM_MOD_HOOK(computeSightOnDirection, obj, vx, vz);
    using namespace gamecore::player_sight_ring2_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    const float f20 = vx, f21 = vz;
    ::gamecore::YawPitchCntrl* const yp = &work->yawPitchCntrl;

    const std::uint32_t man =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman()));
    // get_game_camera is void*(void*) after the 0x401C5388 convergence (jr ra with delay
    // slot `addiu v0,a0,32`). `cam` is consumed below as an integer handle, so the
    // conversion happens here rather than at every consumer.
    const std::uint32_t cam = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        get_game_camera(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(man)))));

    bool fallback = true;  // -> ZeroVector latch
    const std::int64_t baseYawEnabled = ::gamecore::is_enable_base_yaw_rot_nico_yaw_pitch_cntrl(yp);  // s0
    if (baseYawEnabled == 1) {
        const std::int64_t basePitchEnabled = ::gamecore::is_enable_base_pitch_rot_nico_yaw_pitch_cntrl(yp);  // s1
        // continue only if pitch enabled AND inX==0 AND inZ==0
        if (basePitchEnabled == 1 && f20 == 0.0f && f21 == 0.0f) {
            std::uint8_t spBoss[16];
            std::memset(spBoss, 0, sizeof(spBoss));  // sp+0
            std::uint8_t spLook[16];
            std::memset(spLook, 0, sizeof(spLook));  // sp+16
            std::uint8_t spDir[16];
            std::memset(spDir, 0, sizeof(spDir));  // sp+32
            const std::int64_t bossOk = ::get_boss_interest_position_game_camera(
                reinterpret_cast<float*>(spBoss),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cam)));  // s5
            if (bossOk == 1) {
                get_look_at_position_game_camera(spLook, cam);
                // VU0 vsub.xyz: dir.xyz = boss - look ; dir.w = boss.w (preserved)
                for (int i = 0; i < 3; ++i)
                    *reinterpret_cast<float*>(spDir + 4u * i) =
                        *reinterpret_cast<float*>(spBoss + 4u * i) - *reinterpret_cast<float*>(spLook + 4u * i);
                *reinterpret_cast<std::uint32_t*>(spDir + 0xC) = *reinterpret_cast<std::uint32_t*>(spBoss + 0xC);
                const std::int64_t nrm = ::manager::GAMEUTIL_check_and_get_normalize_vector(  // s2
                    reinterpret_cast<float*>(spDir), nullptr, reinterpret_cast<const float*>(spDir));
                if (nrm == bossOk &&  // 0x4016458C bne s2,s5
                    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&work->aimYawPitch[0], &work->aimYawPitch[1],
                                                                   reinterpret_cast<const float*>(spDir)) ==
                        nrm) {  // 0x4016459C bne v0,s2
                    const float curYaw = work->aimYawPitch[0];
                    work->aimYawPitch[0] = ::manager::GAMEUTIL_increase_yaw(curYaw, -work->yawPitchCntrl.offsetYawBase,
                                                                            nullptr);  // EE f12=cur,f13=target,a0=0
                    work->doing = 2;
                    fallback = false;
                }
            }
        }
    }

    if (fallback) {
        work->doing = 1;
        std::memcpy(work->aimYawPitch, ps2ptr<std::uint32_t>(SR_ZEROVECTOR), 16);  // lq/sq ZeroVector
    }
}

extern "C" {
void doit_double_spring_interp_cntrl3D(std::uint8_t* ctx, std::uint8_t* valVec, int mode, float springK);  // 0x40209390
}
// Exact port of updateYawPitchController (RETAIL GAMECORE 0x4016ECD8)
// Name invented: not in the binary
// UPGRADED: mods -- updateYawPitchController is hookable
extern "C" inline void updateYawPitchController(std::uint32_t obj, int branch, int flag) {
    AOM_MOD_HOOK(updateYawPitchController, obj, branch, flag);
    using namespace gamecore::player_sight_ring2_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    ::gamecore::YawPitchCntrl* const ypp = &work->yawPitchCntrl;

    const float by =
        ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(ypp);  // sp+16 (set in doit's delay slot, == base_yaw)
    const float bp = ::gamecore::get_base_pitch_nico_yaw_pitch_cntrl(ypp);  // sp+20

    // valVec(16) = { base_yaw, base_pitch, 0, 0 }
    std::uint8_t valVec[16];
    std::memset(valVec, 0, sizeof(valVec));
    *reinterpret_cast<float*>(valVec + 0x0) = by;
    *reinterpret_cast<float*>(valVec + 0x4) = bp;
    // +8/+12 already zero (sw zero,24/28)

    std::uint8_t* const springCtx = reinterpret_cast<std::uint8_t*>(&work->spring160);
    if (branch == 2) {                                       // 4016ed40 beq s0,a2(=2)
        std::memcpy(&work->spring160.value[0], valVec, 16);  // 4016ed60 sq v0,400(s1): output and param2Copy
    } else {
        ::manager::reset_double_spring_interp_cntrl3D(work->spring160, reinterpret_cast<const float*>(valVec));
    }
    const float springK = gcGlobal()->gameDelta;
    doit_double_spring_interp_cntrl3D(springCtx, reinterpret_cast<std::uint8_t*>(work->aimYawPitch), 0, springK);

    if (flag == 1) {
        const float by2 = ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(ypp);
        const float r = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(by2, work->spring160.value[0]);
        ::gamecore::update_base_yaw_nico_yaw_pitch_cntrl(r, ypp);
    }

    const float bp2 = ::gamecore::get_base_pitch_nico_yaw_pitch_cntrl(ypp);
    const float r2 = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(bp2, work->spring160.value[1]);
    ::gamecore::update_base_pitch_nico_yaw_pitch_cntrl(r2, ypp);
}

// Exact port of requestSightOnTurnNone (PREVIEW GAMECORE 0x40164FD0)
// Name invented: not in the binary
// UPGRADED: mods -- requestSightOnTurnNone is hookable
extern "C" inline void requestSightOnTurnNone(std::uint32_t obj) {
    AOM_MOD_HOOK(requestSightOnTurnNone, obj);
    requestPlayerOrHorseMotion(
        obj, 0u,
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRHorseSightOnTurnNone")));
}

// Exact port of get_hope_camera_direction_nico_sight_on (RETAIL GAMECORE 0x4016EBA0)
// UPGRADED: mods -- get_hope_camera_direction_nico_sight_on is hookable
extern "C" inline void get_hope_camera_direction_nico_sight_on(std::uint8_t* outBasis, std::uint32_t obj) {
    AOM_MOD_HOOK(get_hope_camera_direction_nico_sight_on, outBasis, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::YawPitchCntrl* const yp = &ps2ptr<::gamecore::SightOnWork>(obj)->yawPitchCntrl;
    const float yaw = ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(yp);
    const float pitch = ::gamecore::get_base_pitch_nico_yaw_pitch_cntrl(yp);
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(outBasis), yaw, pitch);
}

// Exact port of computeCameraVelocityFromHorse (RETAIL GAMECORE 0x4016D450)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40163770 -- pitch clamp +/-0x3FBDE44E (preview 0x3FBDE44C)
// UPGRADED: mods -- computeCameraVelocityFromHorse is hookable
extern "C" inline void computeCameraVelocityFromHorse(std::uint8_t* outVec, std::uint32_t obj, std::uint8_t* axX,
                                                      std::uint8_t* axY, std::uint8_t* basis) {
    AOM_MOD_HOOK(computeCameraVelocityFromHorse, outVec, obj, axX, axY, basis);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);

    float yawGain = 0.0f, pitchGain = 0.0f, compLimit = 0.0f;
    float yawComp = 0.0f, pitchComp = 0.0f;  // sp+52 / sp+56 (init 0.0)

    const std::int64_t horse = ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj);  // s2
    if (horse != 0) {
        std::uint8_t moveStat[64];
        std::memset(moveStat, 0, sizeof(moveStat));       // sp+48 (sp+48 = 1 first)
        *reinterpret_cast<std::uint32_t*>(moveStat) = 1;  // sw s1,48(sp)
        const std::int64_t moveStatus =
            ::gamecore::GAMEUTIL_get_horse_move_status(moveStat, static_cast<std::uint32_t>(horse));  // s3
        const std::int32_t standing =
            GAMEUTIL_is_player_obj_standing_on_horse(work->charaObj);  // v0 — fixed: was int64_t
        if (standing == 1) {
            yawGain = 2.0f;
            pitchGain = __builtin_bit_cast(float, 0x3e999999u);
            compLimit = __builtin_bit_cast(float, 0x3c75c28fu);  // 2.0 / 0.3 / 0.015
        } else if (moveStatus == 1) {
            pitchGain = __builtin_bit_cast(float, 0x3e4cccccu);
            compLimit = __builtin_bit_cast(float, 0x3c23d70au);
            yawGain = pitchGain;  // 0.2 / 0.01 / f20=0.2
        } else {
            // f20/f22/f21 remain 0 (disasm jumps over the assignment, no band)
        }

        if (0.0f < compLimit) {  // c.olt.s 0.0,f21
            std::uint8_t look[16];
            std::memset(look, 0, sizeof(look));  // sp+16
            ::manager::LayoutClass* const lcA =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->charaObj)));
            const std::uintptr_t nodeA = static_cast<std::uintptr_t>(lcA->posPtr.addr);
            std::memcpy(look, reinterpret_cast<void*>(nodeA), 16);  // sp+16 = *nodeA quad
            ::manager::LayoutClass* const lcB =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse)));  // a0 = s2
            const std::uintptr_t nodeB = static_cast<std::uintptr_t>(lcB->posPtr.addr);
            std::uint8_t dir[16];
            std::memset(dir, 0, sizeof(dir));  // sp+0
            // VU0 vsub.xyz: dir.xyz = look - *nodeB ; dir.w = look.w
            for (int i = 0; i < 3; ++i)
                *reinterpret_cast<float*>(dir + 4u * i) =
                    *reinterpret_cast<float*>(look + 4u * i) - *ps2ptr<float>(nodeB + 4u * i);
            *reinterpret_cast<std::uint32_t*>(dir + 0xC) = *reinterpret_cast<std::uint32_t*>(look + 0xC);

            if (work->prevLookDirValid == 1) {
                // delta2(sp+32) = dir - *(obj+0x1B0) (vsub.xyz; w=dir.w)
                std::uint8_t delta2[16];
                std::memset(delta2, 0, sizeof(delta2));  // sp+32 (a3)
                for (int i = 0; i < 3; ++i)
                    *reinterpret_cast<float*>(delta2 + 4u * i) =
                        *reinterpret_cast<float*>(dir + 4u * i) - work->prevLookDir[i];
                *reinterpret_cast<std::uint32_t*>(delta2 + 0xC) = *reinterpret_cast<std::uint32_t*>(dir + 0xC);

                std::uint8_t outX[4], outY[4];
                std::memset(outX, 0, 4);
                std::memset(outY, 0, 4);
                // a3 = delta2 (sp+32), NOT raw dir
                GAMEUTIL_get_divide_vector_value(outX, outY, 0, delta2, axX, axY, basis);
                yawComp = *reinterpret_cast<float*>(outX) * yawGain;      // mul.s f20,f0,f20
                pitchComp = *reinterpret_cast<float*>(outY) * pitchGain;  // mul.s f1,f1,f22

                // --- clamp yawComp into [-f21, f21] (sign-aware, EE order 0x401638ec..) ---
                if (yawComp < 0.0f) {            // c.olt.s f20,f23(0.0) true
                    const float neg = -yawComp;  // neg.s f0,f20
                    if (compLimit < neg) {       // c.olt.s f21,f0 true
                        if (0.0f <= neg)
                            yawComp = -compLimit;  // c.ole.s 0,f1: -> -f21
                        else
                            yawComp = compLimit;
                    }
                } else {  // c.olt.s f21,f20
                    if (compLimit < yawComp) {
                        if (0.0f <= yawComp)
                            yawComp = compLimit;
                        else
                            yawComp = -compLimit;
                    }
                }
                // --- clamp pitchComp into [-f21, f21] (sign-aware, 0x40163948..) ---
                if (pitchComp < 0.0f) {
                    const float neg = -pitchComp;
                    if (compLimit < neg) {
                        if (0.0f <= neg)
                            pitchComp = -compLimit;
                        else
                            pitchComp = compLimit;
                    }
                } else {
                    if (compLimit < pitchComp) {
                        if (0.0f <= pitchComp)
                            pitchComp = compLimit;
                        else
                            pitchComp = -compLimit;
                    }
                }

                if (work->invertYawComp == 1)  // lw v1,664(s0)
                    yawComp = -yawComp;        // neg.s f20,f0 ; sp+52
            }

            // both paths (0x401639bc/c0/c8): *(obj+0x1A4)=1 ; *(obj+0x1B0)=dir
            work->prevLookDirValid = 1;
            std::memcpy(work->prevLookDir, dir, 16);
        } else {
            work->prevLookDirValid = 0;
        }
    } else {
        work->prevLookDirValid = 0;
    }

    // --- MERGE (0x401639d4) ---
    ::gamecore::YawPitchCntrl* const yp = &work->yawPitchCntrl;
    const float mY = ::gamecore::get_merge_yaw_nico_yaw_pitch_cntrl(yp);
    const float yaw = ::manager::GAMEUTIL_increase_yaw(mY, yawComp, nullptr);  // EE f12=mY,f13=yawComp,a0=0
    const float mP = ::gamecore::get_merge_pitch_nico_yaw_pitch_cntrl(yp);
    // increase_pitch(a0=0, a1=0, f12=mP, f13=pitchComp, f14=+1.4835298, f15=-1.4835298).
    const float pitch = ::manager::GAMEUTIL_increase_pitch(mP, pitchComp, __builtin_bit_cast(float, 0x3fbde44eu),
                                                           __builtin_bit_cast(float, 0xbfbde44eu), nullptr, 0);
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(outVec), yaw,
                                                   pitch);  // a0=outVec,f12=yaw,f13=pitch
}

// Exact port of decideYawPitchControl (RETAIL GAMECORE 0x4016DAA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40163DC0 -- the +-20 degree band limits are +-0x3EB2B8C2 (preview +-0x3EB2B8C1)
// UPGRADED: mods -- decideYawPitchControl is hookable
extern "C" inline float decideYawPitchControl(float inX, float inZ, std::uint32_t obj, std::int32_t zero) {
    AOM_MOD_HOOK(decideYawPitchControl, inX, inZ, obj, zero);
    using namespace gamecore::player_sight_ring2_re;
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    const float f21 = inX;

    if (zero == 1) {
        ::manager::reset_double_spring_interp_cntrl(&work->spring20C, 0.0f);
        return 0.0f;
    }

    ::gamecore::YawPitchCntrl* const yp = &work->yawPitchCntrl;
    const std::int32_t star = work->doing;  // s1
    int turnSide = 0;
    if (star == 1) {
        const std::int64_t pa =
            ::gamecore::is_predict_to_acting_base_yaw_rot_nico_yaw_pitch_cntrl(inX, inZ, yp);  // f12=inX,f13=inZ,a0=yp
        if (pa == 1) {
            turnSide = (0.0f < f21) ? 1 : -1;
        }
    } else {
        const float by = ::gamecore::get_base_yaw_nico_yaw_pitch_cntrl(yp);
        const float radi = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(by, work->aimYawPitch[0]);
        // 0x40163e78/90 are bc1tl: each delay-slot store runs only when its branch is taken,
        // so inside the +-20 degree band s2 stays 0.
        if (__builtin_bit_cast(float, 0x3eb2b8c2u) <= radi)
            turnSide = 1;
        else if (radi <= __builtin_bit_cast(float, 0xbeb2b8c2u))
            turnSide = -1;
    }

    float yawOfsTarget;
    if (turnSide == 1) {
        yawOfsTarget = work->posSideYawOfs;
    } else if (turnSide == -1) {
        yawOfsTarget = work->negSideYawOfs;
    } else {
        yawOfsTarget = work->centerYawOfsMin;
        const float bound = work->spring20C.value;
        if (!(yawOfsTarget < bound)) {  // c.olt.s f20,f1 false -> continue
            yawOfsTarget = work->centerYawOfsMax;
            if (!(bound < yawOfsTarget))
                yawOfsTarget = bound;  // 0x40163ee0 bc1fl: mov.s f20,f1 when false
        }
    }

    const float springK = gcGlobal()->gameDelta;
    std::uint8_t* springCtx = reinterpret_cast<std::uint8_t*>(&work->spring20C);
    doit_double_spring_interp_cntrl(springCtx, yawOfsTarget, springK, 0);
    return work->spring20C.value;
}

// Exact port of requestPlayerOrHorseMotion (PREVIEW GAMECORE 0x40164FF0)
// Name invented: not in the binary
// UPGRADED: mods -- requestPlayerOrHorseMotion is hookable
extern "C" inline void requestPlayerOrHorseMotion(std::uint32_t obj, std::uint32_t playerDef, std::uint32_t horseDef) {
    AOM_MOD_HOOK(requestPlayerOrHorseMotion, obj, playerDef, horseDef);
    using ::kernel::ps2mem::ps2ptr;
    const ::gamecore::SightOnWork* const work = ps2ptr<::gamecore::SightOnWork>(obj);
    if (GAMEUTIL_is_player_obj(work->charaObj) != 1)
        return;
    const std::int64_t horse = ::gamecore::GAMEUTIL_get_riding_horse_object(work->charaObj);
    if (horse != 0) {
        ::gamecore::setHorseForceScriptKey(static_cast<std::uint32_t>(horse), horseDef);
    } else {
        ::gamecore::SCRRequestMotionDirect(work->charaObj, playerDef);
    }
}

#endif  // AOM_PLAYER_SIGHT_RING2_RE_H
