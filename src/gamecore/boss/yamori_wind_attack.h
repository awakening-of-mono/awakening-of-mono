#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace kernel {
inline float iosGetATan2fExact(float y, float x);
}  // namespace kernel
namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
inline ::manager::AnimationClass* GetAnimationClass(uint8_t* obj);
inline void CharaCtrlSetScriptCtrlStatus(void* objPtr, std::uint32_t key);
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
}  // namespace manager
inline uint32_t arrowFilter(int32_t collResult);

namespace gamecore {
void* GetSCRCharaAIWorkPtr(void* obj);
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline void analyzeMotionProperty(uint8_t* obj, uint8_t* motionKind, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);              // 0x401ED7C0
inline void setAttainMotScaleSlowLegCtrlWork(int legCtrlWork, float motScale);                          // 0x401F0EB8
inline int _sendProgramRotInput(uint8_t* scriptObj, uint8_t* dataPtr, uint8_t* inputVec, float param);  // 0x401DDD58
inline void updateAimIKWork(void* charaObj, const float* vec4);                                         // 0x402016D8
extern int32_t DldSysUndefSymbol;
inline std::int32_t equipmentInvisibilityCloak();

// Exact port of SCRFuncYamoriBProgramRotForWindAttack (RETAIL GAMECORE 0x401D29E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6848 -- the key is matched against cc+0x1C0; the aim is the target's position when uncloaked and visible from the BOSS_OPT_ATTACK node
// UPGRADED: mods -- SCRFuncYamoriBProgramRotForWindAttack is hookable
// a0 = script object, t2 = packed reference, f12 and f14; a1..a3, t0, t1 and f13 are not read.
inline void SCRFuncYamoriBProgramRotForWindAttack(void* scriptObj, uint32_t packedRef, float rotDeg, float unreadF13,
                                                  float attainOffset) {
    AOM_MOD_HOOK(SCRFuncYamoriBProgramRotForWindAttack, scriptObj, packedRef, rotDeg, unreadF13, attainOffset);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::gamecore::Yamori2Work* const aiWork =
        static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(scriptObj));   // s4
    ::gamecore::SCRDataCtrlWork* const ctrlWork = getSCRDataCtrlWork(scriptObj);  // s5
    const std::uintptr_t objAddr = reinterpret_cast<std::uintptr_t>(scriptObj);
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(objAddr))));
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(objAddr));

    uint32_t target = 0;
    {
        const uint32_t tag = *ps2ptr<uint32_t>(packedRef);
        const uint32_t lo = tag & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = lo != 0 ? *ps2ptr<uint32_t>(packedRef - lo) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            target = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    uint8_t* const aimPos = reinterpret_cast<uint8_t*>(aiWork->attainPoint);  // s1
    if (target == cc->animation.curAnimation.addr) {
        float reach;  // sp+0xD0
        analyzeMotionProperty(static_cast<uint8_t*>(scriptObj),
                              ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(target)), &reach, nullptr,
                              nullptr, 1.0f, cc->animation.pastAnimationFrame);

        // 401b6950..6a38: [rows; pos with w = 1] inverted in place at sp+0.
        vec4f r0, r1, r2;
        quat_matrix_rows(load(ps2ptr<uint8_t>(lc->quatPtr.addr)), r0, r1, r2);
        const vec4f t = vmove_w(load(ps2ptr<uint8_t>(lc->posPtr.addr)), VF00);
        vec4f negT = vmulbc_xyz_x(t, vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f c3 = mat4_mul_vec4(c0, c1, c2, VF00, negT);
        c3.w = vsub(c3, c3).w;
        c3.w = vadd(c3, VF00).w;

        vec4f local = mat4_mul_vec4(c0, c1, c2, c3, load(aimPos));  // sp+0x40
        local.y = 0.0f;
        const float xzLen = vsqrt(dot3(local, local));

        uint8_t* const legCtrl = ctrlWork->moveCtrlWork;  // s0
        setAttainMotScaleSlowLegCtrlWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(legCtrl)),
                                         ps2_div(ps2_fsub(xzLen, attainOffset), reach));
        _sendProgramRotInput(static_cast<uint8_t*>(scriptObj), legCtrl, aimPos,
                             ps2_fmul(rotDeg, __builtin_bit_cast(float, 0x3C8EFA35u)));  // 401d2c40..54, pi/180
    }

    if (equipmentInvisibilityCloak() != 0)
        return;
    alignas(16) float nodeQuat[4];  // sp+192
    alignas(16) float nodePos[4];   // sp+176
    const uint32_t focus =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK"));
    ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos, static_cast<uint8_t*>(scriptObj),
                                          ps2ptr<::manager::SkelFocusDef>(focus)->focusNode, 1);
    const uint32_t aimTarget = ctrlWork->playerLayout->posPtr.addr;
    alignas(16) int32_t hit[20];  // sp+96
    if (::manager::ClipCollisionDirectCallBack(
            hit, nodePos, reinterpret_cast<float*>(ps2ptr<uint8_t>(aimTarget)),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), nullptr, nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&::arrowFilter), nullptr) != 0)
        return;
    updateAimIKWork(scriptObj, reinterpret_cast<const float*>(ps2ptr<uint8_t>(ctrlWork->playerLayout->posPtr.addr)));
}

inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);

// Exact port of SCRFuncYamoriAdjustment (RETAIL GAMECORE 0x401D2E78)
// UPGRADED: mods -- SCRFuncYamoriAdjustment is hookable
// a0 = script object, f12 = frame, t2 = packed reference to the motion it adjusts during.
inline void SCRFuncYamoriAdjustment(void* scriptObj, float frame, uint32_t packedRef) {
    AOM_MOD_HOOK(SCRFuncYamoriAdjustment, scriptObj, frame, packedRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) uint8_t goal[16];  // sp+0: the .rodata point at sect 8 +0x5020
    std::memcpy(goal, ps2ptr<uint8_t>(cell::gamecore::yamoriAdjustmentGoal), 16);
    const std::uintptr_t objAddr = reinterpret_cast<std::uintptr_t>(scriptObj);
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(objAddr));          // s2
    ::manager::AnimationClass* const anim = ::manager::GetAnimationClass(ps2ptr<uint8_t>(objAddr));  // s1

    uint32_t motion = 0;
    {
        const uint32_t tag = *ps2ptr<uint32_t>(packedRef);
        const uint32_t lo = tag & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = lo != 0 ? *ps2ptr<uint32_t>(packedRef - lo) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            motion = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (anim->curAnimation.addr != motion)
        return;

    const vec4f q = load(ps2ptr<uint8_t>(lc->quatPtr.addr));
    vec4f fwd = quat_axis_z(q);  // sp+64
    fwd.y = 0.0f;
    fwd = vmove_xyz(fwd, vmulq(fwd, vrsqrt(VF00.w, dot3(fwd, fwd))));

    vec4f toGoal = vsub(load(goal), load(ps2ptr<uint8_t>(lc->posPtr.addr)));  // sp+16
    toGoal.y = 0.0f;
    toGoal = vmove_xyz(toGoal, vmulq(toGoal, vrsqrt(VF00.w, dot3(toGoal, toGoal))));

    vec4f sideA = VF00;  // sp+32
    vec4f sideB = VF00;  // sp+48
    sideB.x = toGoal.z;
    sideA.z = toGoal.x;
    sideA.x = -toGoal.z;
    sideB.z = -toGoal.x;
    const float dotA = dot3(fwd, sideA);
    const float dotB = dot3(fwd, sideB);
    const vec4f side = (dotB < dotA) ? sideA : sideB;  // sp+80

    const float scale = anim->invMotionStretchRatio;
    const float start = ps2_fmul(anim->animationFrame, scale);
    ::manager::MotionKind* motDef = anim->curAnimation.get();
    const float frames = static_cast<float>(motDef->frameRate);
    if (frame < start)
        return;
    const float remain = ps2_div(ps2_fmul(ps2_fsub(frame, start), scale), frames);  // f20

    // [rows; translation (0,0,0,1)] inverted in place at sp+96.
    vec4f r0, r1, r2;
    quat_matrix_rows(q, r0, r1, r2);
    vec4f negT = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));
    negT.w = vsub(negT, negT).w;
    const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f c3 = mat4_mul_vec4(c0, c1, c2, VF00, negT);
    c3.w = vsub(c3, c3).w;
    c3.w = vadd(c3, VF00).w;
    const vec4f local = mat4_mul_vec4(c0, c1, c2, c3, side);

    const float angle = ::kernel::iosGetATan2fExact(local.x, local.z);
    const float oneDeg = __builtin_bit_cast(float, 0x3C8EFA35u);
    if (!(oneDeg < std::fabs(angle)))
        return;
    const float perFrame = ps2_div(angle, remain);
    const float maxRate = ps2_fmul(static_cast<float>(motDef->rotationLimit), oneDeg);
    float input = ps2_div(perFrame, maxRate);
    if (1.0f < input)
        input = 1.0f;
    else if (input < -1.0f)
        input = -1.0f;
    ::manager::CharaCtrlSetScriptCtrlStatus(
        scriptObj,
        ::kernel::xff_import::importedRecordField(0.0f < angle ? "ScriptCtrlDef_SCRGoR" : "ScriptCtrlDef_SCRGoL",
                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    SCRCharaTurnDirectInput(static_cast<uint8_t*>(scriptObj), input);
}

}  // namespace gamecore
