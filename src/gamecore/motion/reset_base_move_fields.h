#pragma once
#include "../ios/isys_accessors.h"  // self-relative: resolves on DIRECT inclusion too.
#include "../../manager/character/character_class_struct.h"
// The old "../ios/..." only resolved via MSVC's
// include-stack search from a src/gamecore/ subdir,
// so any probe of this file C1083'd at line 2.

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "move_ctrl_work_struct.h"
#include "../script/scr_mode_status_struct.h"

// Forward declarations
namespace kernel {
float iosGetATan2fExact(float x, float y);  // KERNEL atan2 (0x4000F688)
}

namespace gamecore {}

extern "C" void PredictMotionGeometryPotentialWithScaleElem(std::uint8_t* out_vec, std::uint8_t* temp,
                                                            std::uint8_t* src1, std::uint8_t* src2, float f12,
                                                            float f13);
namespace gamecore {
float calcProgRotRatioForMove2(float angle, void* moveObj);  // 0x401DF7F8
}
namespace gamecore {}

namespace gamecore {
inline void _resetBaseMoveWork(void*, void*);
}  // 0x401DF408
// calcAngleTime @0x401ed440 — PS2 EE ABI: four single-float args in f12,f13,f14,f15
// (independent from the a0.. integer bank).
extern float calcAngleTime(float angleDelta, float startRate, float targetRate, float interpTime);
namespace gamecore {
inline float calcAngleTime(float, float, float, float);
}
namespace manager {
inline void PredictMotionGeometryPotentialWithScaleElem(std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                                        float, float);
}

// Exact port of reset_base_move_fields (RETAIL GAMECORE 0x40210588)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F0ED0 -- character class offsets
// UPGRADED: mods -- reset_base_move_fields is hookable
inline void reset_base_move_fields(void* charaObj, std::uint8_t* slowLegWorkBytes) {
    AOM_MOD_HOOK(reset_base_move_fields, charaObj, slowLegWorkBytes);
    ::gamecore::SlowLegCtrlWork* const work = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(slowLegWorkBytes);
    ::gamecore::_resetBaseMoveWork(charaObj, slowLegWorkBytes);           // jal 0x401df408, a0/a1 forwarded
    work->dash = 0;                                                       // sw   zero,0x30
    reinterpret_cast<std::uint32_t&>(work->attainMotScale) = 0x3f800000;  // swc1 1.0f,0x40
    work->guardMode = 0;
    work->moveMode = 0;
    reinterpret_cast<std::uint32_t&>(work->motScaleDelta) = 0;
    reinterpret_cast<std::uint32_t&>(work->prevMotScale) = 0;
    work->stabilizeY = 0;
    // jal 0x401f0f40 (a0 = slowLegWorkBytes): leaf = { sw zero,0x94(a0); jr ra } — inlined.
    work->unused_94 = 0;
    ::manager::CharacterClass* obj = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 401f0f18
    work->prevHasMotionRootDir =                                                                          // sw v1,0x98
        static_cast<int32_t>(static_cast<int8_t>(obj->hasMotionRootDir));
}

// Exact port of calc_angle_time (PREVIEW GAMECORE 0x401F1028)
// Name invented: not in the binary
// UPGRADED: mods -- calc_angle_time is hookable
inline float calc_angle_time(float angleDelta, std::uint8_t* tmpWorkBytes) {
    AOM_MOD_HOOK(calc_angle_time, angleDelta, tmpWorkBytes);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(tmpWorkBytes);
    const std::uintptr_t motion_list = static_cast<std::uintptr_t>(tmp->animationClass.addr);
    const std::uintptr_t motion = static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(motion_list));
    return ::gamecore::calcAngleTime(angleDelta, tmp->rotationLimit, tmp->motionRotationLimit,
                                     reinterpret_cast<::manager::MotionKind*>(motion)->rotationInterpTime);
}

// Exact port of update_root_scale_from_motion (PREVIEW GAMECORE 0x401F1050)
// Name invented: not in the binary
// UPGRADED: mods -- update_root_scale_from_motion is hookable
//   Computes a motion property; if the output and caller-supplied float have
//   opposite signs, clamps root scale to work+0x58, otherwise divides +0x154 by
//   motionDist into +0x160.
inline void update_root_scale_from_motion(float motionDist, std::uint8_t* tmpWorkBytes, const float* targetValue) {
    AOM_MOD_HOOK(update_root_scale_from_motion, motionDist, tmpWorkBytes, targetValue);
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(tmpWorkBytes);
    std::uint8_t* work = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(tmp->slowLegCtrlWork.addr));  // 401f1098 lw s2,204(s0)
    ::gamecore::SlowLegCtrlWork* const slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(work);
    float motion_value[4] = {};
    alignas(16) std::uint8_t vec[16] = {};
    std::uintptr_t motion_list = static_cast<std::uintptr_t>(tmp->base.animationClass.addr);  // 401f1084 lw v0,28(s0)

    ::manager::PredictMotionGeometryPotentialWithScaleElem(
        vec, reinterpret_cast<std::uint8_t*>(motion_value),
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(tmp->base.object.addr)),
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(*reinterpret_cast<const std::uint32_t*>(motion_list)),
        reinterpret_cast<::manager::AnimationClass*>(motion_list)->pastAnimationFrame, -1.0f);

    if (motion_value[0] < 0.0f || *targetValue < 0.0f) {
        if (0.0f < motion_value[0] || 0.0f < *targetValue) {
            reinterpret_cast<std::uint32_t&>(tmp->motScale) = reinterpret_cast<std::uint32_t&>(slow->motScaleMin);
            return;
        }
    }

    tmp->motScale = ::vu0::ps2_div(tmp->goalDist, motionDist);
}

// Exact port of transformAndComputeAngle (PREVIEW GAMECORE 0x401F0F48)
// Name invented: not in the binary
// UPGRADED: mods -- transformAndComputeAngle is hookable
//   Transform input vector by matrix, compute distance to reference point, normalize, compute angle.
//   Stores the XZ distance at obj+0x154 and the heading angle at obj+0x158.
inline void transformAndComputeAngle(uint8_t* obj, const uint8_t* input_vec) {
    AOM_MOD_HOOK(transformAndComputeAngle, obj, input_vec);
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(obj);
    using namespace vu0;

    // Store input vector at obj+0x120
    vec4f vf8 = load(input_vec);
    store(tmp->goalPos, vf8);

    // Load matrix rows from obj+0x20
    vec4f vf14 = load(tmp->base.invRotMatrix[0]);
    vec4f vf15 = load(tmp->base.invRotMatrix[1]);
    vec4f vf16 = load(tmp->base.invRotMatrix[2]);
    vec4f vf17 = load(tmp->base.invRotMatrix[3]);

    // Mat4×vec4 multiply: vf10 = matrix * vf8
    vec4f ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f vf10 = vmaddbc_w(ACC, vf17, vf8);

    // Store result at obj+0x130
    store(tmp->localGoalOffset, vf10);

    // Load reference vector from obj+0x110
    vec4f vf6 = load(tmp->localSelfPos);

    // Compute difference: vf7 = vf10 - vf6
    vec4f vf7 = vsub(vf10, vf6);

    // Store difference back at obj+0x130
    store(tmp->localGoalOffset, vf7);

    // Build temp vector on stack: (vf7.x, 0, vf7.z, 1.0)
    float temp[4];
    temp[0] = vf7.x;
    temp[1] = 0.0f;
    temp[2] = vf7.z;
    temp[3] = 1.0f;

    // Compute squared length
    vf7 = load(temp);
    vec4f vf7_sq = vmul(vf7, vf7);
    ACC = vmulabc_x(VF00, vf7_sq);
    ACC = vmaddabc_y(ACC, VF00, vf7_sq);
    vf7_sq = vmaddbc_z(ACC, VF00, vf7_sq);

    // The sum lands in the .w lane (0x401F0FCC vmaddbc.w.z); 0x401F0FD0 vsqrt Q,vf7w.
    const float len_sq = vf7_sq.w;
    tmp->goalDist = vsqrt(len_sq);

    const float inv_len = vrsqrt(1.0f, len_sq);

    vec4f vf5 = load(temp);
    vf5 = vmulq(vf5, inv_len);
    store(temp, vf5);

    // 0x401F1008 f12 = x, 0x401F1010 f13 = z; iosGetATan2fExact tail-jumps atan2f(f12, f13).
    tmp->goalAngle = ::kernel::iosGetATan2fExact(temp[0], temp[2]);
}

// Exact port of processTurnControlInput (RETAIL GAMECORE 0x4020FC80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F05C8 -- character class offsets, 0x3D56774F
// UPGRADED: mods -- processTurnControlInput is hookable
//   a0 = the slow-leg work, f12 = the heading angle, a1 = the move mode. Every path reaches
//   calcProgRotRatioForMove2 (0x401F0744); the 3-degree tests read the adjusted angle (f20).
inline void processTurnControlInput(uint8_t* obj, float input_angle, uint32_t mode) {
    AOM_MOD_HOOK(processTurnControlInput, obj, input_angle, mode);
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(obj);
    using namespace vu0;
    constexpr float kHalfPi = 0x1.921fb4p+0f;  // 0x3FC90FDA
    constexpr float kPi = 0x1.921fb4p+1f;      // 0x40490FDA

    uint8_t* const ctrl = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->slowLegCtrlWork.addr));
    ::gamecore::SlowLegCtrlWork* const slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(ctrl);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(tmp->base.characterClass.addr));

    float turnAngle = input_angle;
    if (cc->controlMode == slow->slideCtrlMode) {
        if (slow->moveMode == 1u) {
            uint8_t* const src = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->base.pathWork.addr));
            alignas(16) uint8_t temp[16];
            store(temp,
                  mat4_mul_vec4(load(tmp->base.invRotMatrix[0]), load(tmp->base.invRotMatrix[1]),
                                load(tmp->base.invRotMatrix[2]), load(tmp->base.invRotMatrix[3]), load(src + 0xB0)));
            *reinterpret_cast<float*>(temp + 4) = 0.0f;
            const vec4f v = load(temp);
            const vec4f sq = vmul(v, v);
            store(temp, vmulq(v, vrsqrt(1.0f, sq.x + sq.y + sq.z)));  // 0x401F0658 vrsqrt Q,vf0w,vf7w
            turnAngle =
                ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(temp), *reinterpret_cast<float*>(temp + 8));
        } else if (mode != ::gamecore::kSlowLegMoveStop || cc->rootScaleRatio != 0.0f) {
            // 0x401F0698: both arms of each sign test produce the same value.
            turnAngle = (0.0f <= turnAngle) ? turnAngle - kHalfPi : turnAngle + kHalfPi;
        }
    } else if (mode - ::gamecore::kSlowLegMoveBack < 2u) {
        turnAngle = (0.0f <= turnAngle) ? turnAngle + -kPi : turnAngle + kPi;
    }

    const float ratio = ::gamecore::calcProgRotRatioForMove2(turnAngle, obj);
    if (ratio == 0.0f)
        return;

    constexpr float k3deg = 0x1.acee9ep-5f;  // 0x3D56774F
    void* const target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(tmp->base.object.addr));
    if (k3deg < turnAngle) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            target, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                              offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(static_cast<uint8_t*>(target), ratio);
    } else if (turnAngle < -k3deg) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            target, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                              offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(static_cast<uint8_t*>(target), -ratio);
    }
}
