#pragma once

#include "scr_func_decls.h"
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../scr_mode_status_struct.h"

namespace manager {
inline ::manager::AnimationClass* GetAnimationClass(uint8_t* obj);
}
namespace gamecore {
inline void analyzeMotionProperty(uint8_t* obj, uint8_t* motionKind, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);
inline void setAttainMotScaleSlowLegCtrlWork(int legCtrlWork, float motScale);
extern int32_t DldSysUndefSymbol;
}
namespace gamecore {
// Exact port of SCRFuncProgramRotInputForGP (RETAIL GAMECORE 0x402158F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6170 -- inlined: scales the slow-leg motion to the goal distance and turns toward it
// UPGRADED: mods -- SCRFuncProgramRotInputForGP is hookable
// Arguments: a0 obj, f12 turn threshold (degrees), f13 distance kept, t2 / t3 record references of the
// walk motion and of its second motion.
inline void SCRFuncProgramRotInputForGP(void* obj, float thresholdDeg, float keep, uint32_t refWalk, uint32_t refNext) {
    AOM_MOD_HOOK(SCRFuncProgramRotInputForGP, obj, thresholdDeg, keep, refWalk, refNext);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    auto resolve = [](uint32_t ref) -> uint32_t {
        const uint32_t word = *ps2ptr<uint32_t>(ref);
        const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = off != 0 ? *ps2ptr<uint32_t>(ref - off) : 0u;
        if (base == 0 || base == static_cast<uint32_t>(DldSysUndefSymbol)) {
            return 0u;
        }
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };

    auto ptr = [](uint32_t a) -> uint8_t* { return a != 0 ? ps2ptr<uint8_t>(a) : nullptr; };  // a 0 word stays null

    uint8_t* const ctrl = reinterpret_cast<uint8_t*>(getSCRDataCtrlWork(obj));  // s3
    ::gamecore::UserPathWorkEx* const ctrlPathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(ctrl);
    ::gamecore::SCRDataCtrlWork* const ctrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrl);
    uint8_t* const goal =
        static_cast<uint8_t*>(getGoalPointDataByAreaIdx(ctrl, static_cast<uint32_t>(ctrlPathEx->gpIdx),
                                                        static_cast<uint32_t>(ctrlPathEx->gpAreaType)));  // s2
    if (goal == nullptr) {
        return;
    }
    ::manager::AnimationClass* const anim = ::manager::GetAnimationClass(static_cast<uint8_t*>(obj));  // s4
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));      // s5
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));    // s7
    const uint32_t motion = anim->curAnimation.addr;
    const int legCtrl = static_cast<int>(reinterpret_cast<std::uintptr_t>(ctrlObj->moveCtrlWork));

    const uint8_t* const pos = ps2ptr<uint8_t>(layout->posPtr.addr);
    const vec4f d = vsub(load(goal), load(pos));
    float remain = vsqrt(ps2_fadd(ps2_fmul(d.x, d.x), ps2_fmul(d.z, d.z))) - keep;  // 4021598c..a8
    if (remain < 0.0f) {
        remain = 0.0f;
    }

    alignas(16) float motionProps[4] = {};
    if (resolve(refWalk) == motion) {  // 40215a20
        analyzeMotionProperty(static_cast<uint8_t*>(obj), ptr(motion), &motionProps[0], &motionProps[1], nullptr, 1.0f,
                              anim->pastAnimationFrame);  // 40215a44
        analyzeMotionProperty(static_cast<uint8_t*>(obj), ptr(resolve(refNext)), &motionProps[2], nullptr, nullptr,
                              1.0f,
                              0.0f);                                                                  // 40215ac4
        setAttainMotScaleSlowLegCtrlWork(legCtrl, ps2_div(remain, motionProps[0] + motionProps[2]));  // 40215ae4

        // 40215aec..c34: the goal in the character's frame, flattened and normalised.
        vec4f r0, r1, r2;
        quat_matrix_rows(load(ps2ptr<uint8_t>(layout->quatPtr.addr)), r0, r1, r2);
        vec4f negT = vmulbc_xyz_x(vmove_w(load(pos), VF00), vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f c3 = mat4_mul_vec4(c0, c1, c2, VF00, negT);
        c3.w = vsub(c3, c3).w;
        c3.w = vadd(c3, VF00).w;
        vec4f local = mat4_mul_vec4(c0, c1, c2, c3, load(goal));
        local.y = 0.0f;
        local = vmove_xyz(local, vmulq(local, vrsqrt(VF00.w, dot3(local, local))));
        const float angle = ::kernel::iosGetATan2fExact(local.x, local.z);  // f6

        constexpr float kDegToRad = 0x1.1df46ap-6f;                 // 0x3C8EFA35
        const float threshold = ps2_fmul(thresholdDeg, kDegToRad);  // 40215c6c
        const float span = ps2_fmul(ps2_fmul(cc->motionSpeedScale, anim->motionSpeed), cc->motionPlaySpeedRatio);
        motionProps[1] = ps2_div(motionProps[1], span);  // 40215c90
        const float turnRate =
            ps2_fmul(motionProps[1],
                     ps2_fmul(static_cast<float>(ps2ptr<::manager::MotionKind>(motion)->rotationLimit), kDegToRad));
        const float rate = ps2_fmul(ps2_div(std::fabs(angle), turnRate), 0x1.0cccccp+0f);  // 0x3F866666
        if (threshold < angle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                obj, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                               offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            SCRCharaTurnDirectInput(static_cast<uint8_t*>(obj), rate);
        } else if (angle < -threshold) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                obj, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                               offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            SCRCharaTurnDirectInput(static_cast<uint8_t*>(obj), -rate);
        }
        return;
    }
    if (resolve(refNext) != motion) {  // 40215d7c
        return;
    }
    if (::manager::GetCharacterClass(static_cast<uint8_t*>(obj))->motionShifted == 0) {
        return;  // 40215d90
    }
    analyzeMotionProperty(static_cast<uint8_t*>(obj), ptr(motion), &motionProps[3], nullptr, nullptr, 1.0f,
                          anim->pastAnimationFrame);  // 40215db0
    setAttainMotScaleSlowLegCtrlWork(legCtrl, ps2_div(remain, motionProps[3]));
}

// Exact port of SCRFuncInputRotateMotionKeyToNextPoint (RETAIL GAMECORE 0x40217BB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6420 -- the threshold becomes radians by one multiply by pi/180
// UPGRADED: mods -- SCRFuncInputRotateMotionKeyToNextPoint is hookable
inline void SCRFuncInputRotateMotionKeyToNextPoint(uint32_t* scrWork, float threshold) {
    AOM_MOD_HOOK(SCRFuncInputRotateMotionKeyToNextPoint, scrWork, threshold);
    using namespace vu0;

    void* baseWork =
        reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(reinterpret_cast<void*>(scrWork))));
    ::manager::LayoutClass* playerWork = ::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(scrWork));
    void* waypointData = reinterpret_cast<void*>(getPassageWork(baseWork, 0));

    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(scrWork);
    if (waypointData == nullptr) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    ::manager::LayoutClass* player = playerWork;
    uint8_t* waypoint = reinterpret_cast<uint8_t*>(waypointData);

    // 0x40217C10..0x40217C84: the object's matrix (quaternion rows, position with w = 1).
    vec4f r0, r1, r2;
    quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(player->quatPtr.addr))), r0, r1,
                     r2);
    vec4f pos = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(player->posPtr.addr)));
    pos = vmove_w(pos, VF00);

    // 0x40217C8C..0x40217CE8: its rigid inverse.  The pextlw/pcpyld block transposes the rotation
    // with vf0 as the fourth row, so each transposed row has w = 0.
    vec4f minusOne = VF00;
    minusOne.x = detail_vu0::vuSub(VF00.x, VF00.w);
    vec4f negPos = vmulbc_xyz_x(pos, minusOne);
    negPos.w = 0.0f;  // vsub.w vf28,vf28,vf28
    const vec4f t0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f t1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f t2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f acc = vmulabc_x(t0, negPos);
    acc = vmaddabc_y(acc, t1, negPos);
    acc = vmaddabc_z(acc, t2, negPos);
    vec4f t3 = vmaddbc_w(acc, VF00, negPos);
    t3.w = 0.0f;  // vsub.w
    t3.w = detail_vu0::vuAdd(t3.w, VF00.w);

    // The waypoint in the object's frame, flattened and normalised.
    const vec4f waypointPos = load(waypoint);
    acc = vmulabc_x(t0, waypointPos);
    acc = vmaddabc_y(acc, t1, waypointPos);
    acc = vmaddabc_z(acc, t2, waypointPos);
    vec4f result = vmaddbc_w(acc, t3, waypointPos);
    result.y = 0.0f;
    result = normalize3(result);

    // Calculate angle
    float angle = ::kernel::iosGetATan2fExact(result.x, result.z);

    // Compare angle with threshold
    const float angleDeg = ps2_fmul(threshold, 0x1.1DF46Ap-6f);  // 0x3C8EFA35

    if (angleDeg < angle) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStopR",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else if (angle < -angleDeg) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStopL",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }
}
}  // namespace gamecore
