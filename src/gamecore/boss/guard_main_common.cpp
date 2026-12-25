#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../boot/gc_global_var_struct.h"
#include <cmath>
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32 / importedRecordField
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {

// Exact port of guardMainCommon (RETAIL GAMECORE 0x40154DF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F110 -- dead zone 0x3DB2B8C2; degrees by one multiply (0x3C8EFA35); character class offsets
// UPGRADED: mods -- guardMainCommon is hookable
void guardMainCommon(std::int32_t selfAddr, std::uint32_t* outWayFinished, std::uintptr_t userPathWork,
                     std::uintptr_t humanCtrlWork, float angleParam, float scaleParam, std::uintptr_t stackParam) {
    AOM_MOD_HOOK(guardMainCommon, selfAddr, outWayFinished, userPathWork, humanCtrlWork, angleParam, scaleParam,
                 stackParam);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    namespace xi = ::kernel::xff_import;

    // A layout class's +0x134 / +0x13C are 4-byte PS2 pointers to its position / quaternion.
    const auto posOf = [](const std::uint8_t* layout) {
        return ps2ptr<float>(reinterpret_cast<const ::manager::LayoutClass*>(layout)->posPtr.addr);
    };
    const auto motionOf = [](std::uint32_t obj) {
        return *reinterpret_cast<const std::uint32_t*>(::manager::GetAnimationClass(ps2ptr<std::uint8_t>(obj)));
    };
    // vmul.xyz, then vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z against vf0: |v.xyz|^2 in the w lane.
    const auto lenSqW = [](vec4f v) {
        const vec4f sq = vmul(v, v);
        return vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, sq), VF00, sq), VF00, sq).w;
    };
    std::uint8_t* const self = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(selfAddr));
    void* const selfHandle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(selfAddr)));

    alignas(16) float shamanToDormin[4];
    alignas(16) float attainPos[4];
    alignas(16)::kernel::Mat4 rotMatrixY;  // iosRotMatrixY's matrix, then sp+0x50 reuses the slot below
    alignas(16) float invPlacement[4][4];
    alignas(16) float dorminDirXZ[4];

    const std::uint32_t shaman =
        xi::importedRecordField("GameObject_SHAMAN_P", offsetof(::gamecore::GameObject, loadedObj));  // s2
    std::uint8_t* const shamanLayout =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(shaman)));  // s3
    std::uint8_t* const dorminLayout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(
        xi::importedRecordField("GameObject_DORMIN_P", offsetof(::gamecore::GameObject, loadedObj)))));  // s8
    ::manager::LayoutClass* const selfLayoutObj = ::manager::GetLayoutClass(self);                       // s4
    std::uint8_t* const selfLayout = reinterpret_cast<uint8_t*>(selfLayoutObj);

    ::manager::GetCharacterClass(self)->motionPlaySpeedRatio = 1.0f;  // 0x4014f1bc, a delay slot

    if (motionOf(shaman) == xi::rd32(xi::resolveImport("MotionKind_SHAMAN_WALK")) ||
        motionOf(shaman) == xi::rd32(xi::resolveImport("MotionKind_SHAMAN_RUN"))) {
        // 0x4014f1fc..208: vsub, vmul.xz, vaddbc.x.z, vsqrt Q,vf7x
        vec4f d = vsub(load(posOf(shamanLayout)), load(posOf(selfLayout)));
        d = vmul(d, d);
        if (vsqrt(vaddbc_z(d, d).x) < 3.0f) {
            ::manager::GetCharacterClass(self)->motionPlaySpeedRatio = 0x1.666666p-1f;  // 0x3F333333
        }
        setAttainModePathWork(static_cast<std::intptr_t>(userPathWork), 1);
    } else {
        setAttainModePathWork(static_cast<std::intptr_t>(userPathWork), 0);
    }

    {
        vec4f d = vsub(load(posOf(selfLayout)), load(posOf(shamanLayout)));
        d = vmul(d, d);
        setDashHumanCtrlWork(static_cast<int>(humanCtrlWork), (5.0f < vsqrt(vaddbc_z(d, d).x)) ? 1u : 0u);
    }

    // 0x4014f2bc..2f4: the shaman-to-dormin direction, flattened (y = 0) and normalised (xyz).
    store(shamanToDormin, vsub(load(posOf(dorminLayout)), load(posOf(shamanLayout))));
    shamanToDormin[1] = 0.0f;
    {
        const vec4f v = load(shamanToDormin);
        store(shamanToDormin, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, lenSqW(v)))));
    }
    shamanToDormin[3] = 1.0f;  // 0x4014f310, the delay slot of the iosRotMatrixY jal
    ::kernel::iosRotMatrixY(rotMatrixY, angleParam);
    {
        const float* const m = &rotMatrixY.m[0][0];
        vec4f v = mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12), load(shamanToDormin));
        v = vmulbc_xyz_x(v, vec4f{scaleParam, 0.0f, 0.0f, 0.0f});
        store(attainPos, vadd(v, load(posOf(shamanLayout))));
    }
    attainPos[3] = 1.0f;  // 0x4014f370, the delay slot of the setAttainmentPos jal
    setAttainmentPos(static_cast<std::intptr_t>(userPathWork), attainPos);

    if (motionOf(shaman) != xi::rd32(xi::resolveImport("MotionKind_SHAMAN_SPELL_START")) &&
        motionOf(shaman) != xi::rd32(xi::resolveImport("MotionKind_SHAMAN_SPELL_LOOP")) &&
        motionOf(shaman) != xi::rd32(xi::resolveImport("MotionKind_SHAMAN_SPELL_END"))) {
        _setExecBaseMoveWork(reinterpret_cast<void*>(humanCtrlWork), 1u);  // 0x4014f698
        *outWayFinished = 0;
        return;
    }

    if (*outWayFinished == 0) {
        const bool finished = getWayFinish(static_cast<int>(userPathWork));
        *outWayFinished = finished;  // 0x4014f3e4, the delay slot: stored on both outcomes
        if (!finished) {
            _setExecBaseMoveWork(reinterpret_cast<void*>(humanCtrlWork), 1u);  // 0x4014f680
            return;
        }
    }

    // 0x4014f3ec..4e0: the inverse of the guard's own placement, as a 4x4 at sp+0x50.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(ps2ptr<float>(selfLayoutObj->quatPtr.addr)), r0, r1, r2);
        const vec4f pos = vmove_w(load(posOf(selfLayout)), VF00);  // vmove.w vf4,vf0: w = 1
        // vmulbc.xyz.x by vf25.x = -1, then vsub.w: (-pos.xyz, 0)
        const vec4f negPos = {-pos.x, -pos.y, -pos.z, 0.0f};
        // pextlw/pextuw/pcpyld/pcpyud against vf0: the rotation transposed, w lanes = vf0.xyz = 0
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f t = mat4_mul_vec4(c0, c1, c2, VF00, negPos);
        t.w = 1.0f;  // vsub.w then vadd.w vf0
        store(invPlacement[0], c0);
        store(invPlacement[1], c1);
        store(invPlacement[2], c2);
        store(invPlacement[3], t);
    }

    // 0x4014f4e4..538: the dormin's position in the guard's frame, flattened and normalised.
    store(dorminDirXZ, mat4_mul_vec4(load(invPlacement[0]), load(invPlacement[1]), load(invPlacement[2]),
                                     load(invPlacement[3]), load(posOf(dorminLayout))));
    dorminDirXZ[1] = 0.0f;
    {
        const vec4f v = load(dorminDirXZ);
        store(dorminDirXZ, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, lenSqW(v)))));
    }

    const float angle = ::kernel::iosGetATan2fExact(dorminDirXZ[0], dorminDirXZ[2]);  // f20
    if (std::fabs(angle) < __builtin_bit_cast(float, 0x3DB2B8C2u)) {
        if (stackParam != 0) {
            ::manager::CharaCtrlSetScriptCtrlStatus(selfHandle,
                                                    *reinterpret_cast<const std::uint32_t*>(stackParam + 4));
        }
        _setExecBaseMoveWork(reinterpret_cast<void*>(humanCtrlWork), 0u);  // 0x4014f66c
        return;
    }

    // 0x4014f588..5ec: s0 = the first word of the animation class (the delay slot of the
    // GetCharacterClass jal); +0x74 is an int degree count, +0x78 a float.
    const std::uint32_t motion = *reinterpret_cast<const std::uint32_t*>(::manager::GetAnimationClass(self));
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(self);
    const ::manager::MotionKind* const motionRec = ps2ptr<::manager::MotionKind>(motion);
    const float deg13 = static_cast<float>(motionRec->rotationLimit);
    const float kDegToRad = __builtin_bit_cast(float, 0x3C8EFA35u);  // 40155294
    const float rad13 = deg13 * kDegToRad;
    const float rad15 = charClass->rotationLimit * kDegToRad;
    const float frameSec = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const float ratio = calcProgRotRatio(angle, rad13, frameSec, rad15, motionRec->rotationInterpTime);

    if (0.0f < angle) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            selfHandle,
            xi::importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        SCRCharaTurnDirectInput(self, ratio);
    } else if (angle < 0.0f) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            selfHandle,
            xi::importedRecordField("ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        SCRCharaTurnDirectInput(self, -ratio);
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        selfHandle, xi::importedRecordField("ScriptCtrlDef_SCRAccel", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    _setExecBaseMoveWork(reinterpret_cast<void*>(humanCtrlWork), 0u);
}

}  // namespace gamecore
