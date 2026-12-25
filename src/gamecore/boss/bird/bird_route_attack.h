#pragma once
#include "../../script/scr_mode_status_struct.h"
#include "bird_decls.h"
#include "../../math/move_angle_quaternion.h"
#include "../../math/directional_step_integration.h"
#include "bird_ctrl_is_target_obj.h"
#include "../../motion/move_ctrl_work_struct.h"

// GAMECORE 0x401E1E20, global scope; body included after this file.
inline int32_t getCalcAttackPassagePoint2(uint8_t* out, uint8_t* obj);

namespace gamecore {

inline float calcAngleTime(float angleDelta, float startRate, float targetRate, float interpTime);

inline void cameraIterativeAdjust(void* outPos, void* startPos, void* dirVec, void* camObj);

inline int32_t getPassageNum(void* pathWorkRaw);

// Exact port of routeAttackHelper (RETAIL GAMECORE 0x40201C38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E2928 -- the 40-degree pitch limits are 0x3F32B8C2/0xBF32B8C2
// UPGRADED: mods -- routeAttackHelper is hookable
inline void routeAttackHelper(uint8_t* posRef, uint8_t* dispArg, int32_t a2_flag, int32_t a3_flag, int32_t t0_flag,
                              uint8_t* tmpWork) {
    AOM_MOD_HOOK(routeAttackHelper, posRef, dispArg, a2_flag, a3_flag, t0_flag, tmpWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const auto f32 = [](const uint8_t* base, int off) -> float& {
        return *reinterpret_cast<float*>(const_cast<uint8_t*>(base) + off);
    };
    const auto i32 = [](const uint8_t* base, int off) -> int32_t& {
        return *reinterpret_cast<int32_t*>(const_cast<uint8_t*>(base) + off);
    };
    const auto keyOf = [](const char* def) {
        return ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                   ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(def)))
            ->statusBit;
    };

    uint8_t* const work = tmpWork;  // s2
    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(work);
    const auto setStatus = [tmp](uint32_t key) {
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr), key);
    };
    const auto target = [tmp]() { return *ps2ptr<uint32_t>(tmp->base.animationClass.addr); };

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    float sp60;
    float sp64;
    float axisTurn;
    float axisPitch;
    float* const pos = sp0;
    float* const dir = sp10;
    float& turn = sp60;
    float& pitch = sp64;

    int32_t s0 = t0_flag;
    bool steerActive = true;
    int32_t s7 = a2_flag;
    int32_t s8 = a3_flag;

    std::memcpy(pos, posRef, 16);
    BirdCtrlWork* const birdCtrl = tmp->birdCtrlWork.get();
    uint8_t* const pathWork = ps2ptr<uint8_t>(tmp->base.pathWork.addr);

    if (birdCtrl->routeAttack != 0) {
        ::getCalcAttackPassagePoint2(reinterpret_cast<uint8_t*>(sp0), work);
        s0 = 1;
    } else if (birdCtrl->hoverAttack == 1) {
        s0 = steerActive;  // movz s0,s6
    }

    if (s0 != 0) {
        if (i32(pathWork, 0xE0) == 2)
            collisionSteppingStateMachine(reinterpret_cast<uint8_t*>(sp0), work);
    } else if (getPassageNum(pathWork) == 2 && birdCtrl->routeAttackMode == 1) {
        std::memcpy(pos, tmp->passagePosLocal, 16);
        s7 = 0;
        s8 = 0;
        birdCtrl->approachLocked = 1;
    } else {
        cameraIterativeAdjust(sp0, posRef, dispArg, work);
    }

    store(dir, vsub(load(pos), load(tmp->ownerPosLocal)));
    float f20 = vsqrt(dot3(load(dir), load(dir)));  // distance
    {
        const vec4f d = load(dir);
        store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
    }
    getTurnAndPitchFromDir(dir, &turn, &pitch);

    {
        const float base = tmp->forwardPitch;
        const float sum = pitch + base;
        const float limit = __builtin_bit_cast(float, 0x3F860A91u);
        if (limit <= std::fabs(sum))
            pitch = (0.0f <= sum) ? limit - base : __builtin_bit_cast(float, 0xBF860A91u) - base;
    }

    if (s0 != 0) {
        if (birdCtrl->hoverAttack == 1) {
            if (target() == birdCtrl->hoverAttackMotion.addr) {
                steerActive = false;
                setStatus(keyOf("ScriptCtrlDef_SCRBirdHoveringAttack"));
            } else if (f20 < birdCtrl->hoverAttackDist) {
                steerActive = false;
                if (birdCtrl->moveSpeed < birdCtrl->hoverAttackSpeed)
                    birdCtrl->moveAccel = tmp->thrustNetAccel;
                setStatus(f20 < birdCtrl->hoverAttackDist ? keyOf("ScriptCtrlDef_SCRBirdHoveringAttack")
                                                          : keyOf("ScriptCtrlDef_SCRGlide"));
            }
        } else if (i32(pathWork, 0xE0) == 0) {
            if (target() == birdCtrl->stopMotion.addr) {
                steerActive = false;
                setStatus(keyOf("ScriptCtrlDef_SCRStop"));
            } else if (f20 < birdCtrl->stopApproachDist) {
                steerActive = false;
                if (birdCtrl->moveSpeed < birdCtrl->stopMotionSpeed)
                    birdCtrl->moveAccel = tmp->thrustNetAccel;
                setStatus(f20 < birdCtrl->stopMotionDist ? keyOf("ScriptCtrlDef_SCRStop")
                                                         : keyOf("ScriptCtrlDef_SCRGlide"));
            }
        } else {
            const int32_t mode = birdCtrl->routeAttackMode;
            if (mode >= 2) {
                steerActive = false;
                if (mode == 3 && birdCtrl->attackDelay <= birdCtrl->attackModeTime)
                    setStatus(keyOf("ScriptCtrlDef_SCRAttack0"));
                if (birdCtrl->moveSpeed < birdCtrl->routeAttackMinSpeed) {
                    const int32_t m = birdCtrl->routeAttackMode;
                    birdCtrl->moveAccel = tmp->thrustNetAccel;
                    if (static_cast<uint32_t>(m - 2) < 2u)
                        setStatus(keyOf("ScriptCtrlDef_SCRGlide"));
                    else if (birdCtrl->flapWing != 0)
                        setStatus(keyOf("ScriptCtrlDef_SCRFlapWing"));
                } else {
                    setStatus(keyOf("ScriptCtrlDef_SCRGlide"));
                }
            }
        }
    }

    bool s3flag = false;
    if (steerActive) {
        s0 = 0;
        const BirdCtrlWork* const body = tmp->birdCtrlWork.get();
        const float speedTime = f20 / birdCtrl->moveSpeed;  // f21
        f20 = calcAngleTime(turn, tmp->rotQuatTurn, body->maxTurnRate, body->rotInterpTime);
        const BirdCtrlWork* const body2 = tmp->birdCtrlWork.get();
        float pitchTime = calcAngleTime(pitch, tmp->rotQuatPitch, body2->maxPitchRate, body2->rotInterpTime);
        const float k105 = __builtin_bit_cast(float, 0x3F866666u);
        f20 = f20 * k105;
        if (!(f20 <= speedTime)) {
            s7 = 1;
        } else if (pitchTime = pitchTime * k105, !(pitchTime <= speedTime)) {
            s7 = 1;
        } else {
            const float turnLimit = birdCtrl->maxTurnRate;
            if (std::fabs(turn) < turnLimit * 0.5f) {
                if (!(std::fabs(pitch) < birdCtrl->maxPitchRate * 0.5f)) {
                    if (!(std::fabs(turn) < turnLimit) || !(std::fabs(pitch) < birdCtrl->maxPitchRate))
                        s7 = 1;
                } else {
                    const float d = tmp->groundClearance;
                    s3flag = true;
                    if (d == 0.0f || birdCtrl->flapClearanceDist <= d)
                        s0 = 1;
                }
            } else if (!(std::fabs(turn) < turnLimit) || !(std::fabs(pitch) < birdCtrl->maxPitchRate)) {
                s7 = 1;
            }
        }

        const float speed = birdCtrl->moveSpeed;
        if (speed < birdCtrl->minSpeed) {
            birdCtrl->moveAccel = tmp->thrustNetAccel;
            if (__builtin_bit_cast(float, 0xBDCCCCCCu) < tmp->thrustNetAccel) {
                if (s0 != 0) {
                    if (birdCtrl->flapWing != 0)
                        setStatus(keyOf("ScriptCtrlDef_SCRFlapWing"));
                } else if (birdCtrlIsFlapMotionPlaying(work) != 0) {
                    setStatus(keyOf("ScriptCtrlDef_SCRGlide"));
                }
            } else if (birdCtrl->hovering != 0) {
                setStatus(keyOf("ScriptCtrlDef_SCRHovering"));
            }
        } else if (s3flag && s8 == 0) {
            if (speed < birdCtrl->levelMinSpeed) {
                birdCtrl->moveAccel = tmp->thrustNetAccel;
                if (__builtin_bit_cast(float, 0xBDCCCCCCu) < tmp->thrustNetAccel && s0 != 0 && birdCtrl->flapWing != 0)
                    setStatus(keyOf("ScriptCtrlDef_SCRFlapWing"));
            }
        } else if (s7 != 0) {
            const float accel = tmp->brakeNetAccel;
            if (!(0.0f <= accel))
                birdCtrl->moveAccel = accel;
            else if (birdCtrl->hovering != 0)
                setStatus(keyOf("ScriptCtrlDef_SCRHovering"));
            else
                birdCtrl->moveAccel = accel;
        } else {
            const float accel = tmp->thrustNetAccel;
            birdCtrl->moveAccel = (0.0f < accel) ? 0.0f : accel;
        }
    }

    if (birdCtrl->routeAttackMode == 3)
        return;
    {
        const uint32_t t = target();
        if (t == birdCtrl->stopMotion.addr || t == birdCtrl->hoverAttackMotion.addr)
            return;
    }

    bool steep = false;  // s3
    f20 = pitch;
    float turnAngle = turn;
    {
        const float d = tmp->groundClearance;
        if (0.0f < d && 0.0f <= tmp->forwardPitch && 0.0f < birdCtrl->pitchClearanceDist &&
            d < birdCtrl->pitchClearanceDist) {
            const float a = std::fabs(::kernel::iosGetASinfExact(d / birdCtrl->pitchClearanceDist));
            if (a < f20 + tmp->forwardPitch)
                steep = true;
        }
    }

    float* const curQuat = birdCtrl->rotQuat;  // s4
    float* const moveQuat = sp30;
    calcMoveQuaternion(birdCtrl->rotInterpTime, moveQuat, const_cast<float*>(::IdentityQuaternion), curQuat);
    {
        // 402022f0..28: the rotated +Z axis, (2(xz - wy), 2(yz + wx), 1 - 2(x^2 + y^2), 0).
        const float x = moveQuat[0], y = moveQuat[1], z = moveQuat[2], w = moveQuat[3];
        float* const axis = sp40;
        axis[0] = (z * x - w * y) * 2.0f;
        axis[1] = (z * y + x * w) * 2.0f;
        axis[2] = ((0.0f - x * x) - y * y) * 2.0f + 1.0f;
        axis[3] = 0.0f;
        getTurnAndPitchFromDir(axis, &axisTurn, &axisPitch);
    }
    const float k105 = __builtin_bit_cast(float, 0x3F866666u);
    const auto clampTo = [](float v, float lim) {
        float r = std::fabs(v) / lim;
        if (1.0f < r)
            r = 1.0f;
        if (v < 0.0f)
            r = -r;
        return r * lim;
    };

    if (chkMoveAngle(axisTurn * k105, turnAngle) != 0)
        turnAngle = 0.0f;
    else
        turnAngle = clampTo(turnAngle, birdCtrl->maxTurnRate);

    const float base = tmp->forwardPitch;
    const float k30 = __builtin_bit_cast(float, 0x3F060A91u);
    const float k40 = __builtin_bit_cast(float, 0x3F32B8C2u);
    bool done = false;
    if (steep || (k30 <= base && f20 < 0.0f)) {
        f20 = -birdCtrl->maxPitchRate;
        done = true;
    } else if (0.0f <= base && f20 < 0.0f && __builtin_bit_cast(float, 0xBF060A91u) < f20 - base) {
        f20 = -birdCtrl->maxPitchRate;
        done = true;
    }
    if (!done) {
        if (base * (base + f20) < 0.0f && k40 < f20) {
            f20 = birdCtrl->maxPitchRate;
        } else if (base * (base + f20) < 0.0f && f20 < -k40) {
            f20 = -birdCtrl->maxPitchRate;
        } else if (chkMoveAngle(axisPitch * k105, f20) != 0) {
            f20 = 0.0f;
        } else {
            const float turnNow = turn;  // f3
            if (__builtin_bit_cast(float, 0x3F860A91u) <= std::fabs(turnNow)) {
                const float sum = base + f20;
                if (!(0.0f <= sum)) {
                    f20 = adjustAngleForLimit(f20 / (turnNow / birdCtrl->maxTurnRate), birdCtrl->maxPitchRate * 0.5f);
                } else {
                    const float k15 = __builtin_bit_cast(float, 0x3E860A91u);
                    if (k15 < sum)
                        f20 = k15 - base;
                    f20 = adjustAngleForLimit(adjustAngleForLimit(f20, k15), birdCtrl->maxPitchRate);
                }
            } else {
                f20 = clampTo(f20, birdCtrl->maxPitchRate);
            }
        }
    }

    const float roll = 0.0f;  // f22
    float* const stepQuat = sp20;
    ::kernel::GetQuaternionByEulerYXZ(stepQuat, f20, turnAngle, roll);
    {
        vec4f prev = load(curQuat);  // sp+80
        const float t = tmp->rollInterpRatio;
        const vec4f m = vmul(load(stepQuat), prev);
        const float dot4 = ((m.x + m.y) + m.z) + m.w;
        if (std::signbit(dot4))  // bgez on the stored word
            prev = vmulbc_x(prev, qmtc2(-1.0f));
        const vec4f s = load(stepQuat);
        const float u = 1.0f - t;
        vec4f q = {s.x * t + prev.x * u, s.y * t + prev.y * u, s.z * t + prev.z * u, s.w * t + prev.w * u};
        const vec4f qq = vmul(q, q);
        const float r = vrsqrt(VF00.w, ((qq.x + qq.y) + qq.z) + qq.w);
        store(curQuat, vmulq(q, r));
    }
    ::kernel::GetQuaternionByEulerYXZ(birdCtrl->routeQuat, pitch, turn, roll);
}

}  // namespace gamecore
