#pragma once

#include "scr_func_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_mode_status_struct.h"

namespace gamecore {
// Exact port of SCRFuncRegressFromPlayer (RETAIL GAMECORE 0x40216D78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5680 -- degrees scale by one multiply by pi/180; the turn dead zone is 0x3D56774F
// UPGRADED: mods -- SCRFuncRegressFromPlayer is hookable
inline void SCRFuncRegressFromPlayer(uint32_t* scrWork, float threshold) {
    AOM_MOD_HOOK(SCRFuncRegressFromPlayer, scrWork, threshold);
    using namespace vu0;

    // Get various work pointers

    ::gamecore::SCRDataCtrlWork* ptr1 = getSCRDataCtrlWork(reinterpret_cast<void*>(scrWork));
    ::manager::LayoutClass* ptr2 = ::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(scrWork));
    ::manager::CharacterClass* ptr3 = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(scrWork));

    // Load positions from work structures
    ::gamecore::SCRDataCtrlWork* baseWork = ptr1;
    ::manager::LayoutClass* srcWork = ptr2;
    ::manager::CharacterClass* playerWork = ptr3;

    ::manager::LayoutClass* targetPtr = baseWork->playerLayout.get();
    ::manager::MotionKind* playerState = playerWork->animation.curAnimation.get();

    vec4f pos1 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(srcWork->posPtr.addr)));
    vec4f pos2 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(targetPtr->posPtr.addr)));

    // Calculate distance
    vec4f diff = vsub(pos1, pos2);
    vec4f distSq = vmul(diff, diff);
    vec4f ACC = vmulabc_x(VF00, distSq);
    ACC = vmaddabc_y(ACC, VF00, distSq);
    distSq = vmaddbc_z(ACC, VF00, distSq);
    float distance = vsqrt(distSq.w);

    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(scrWork);
    if (distance > threshold) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 40217050
        return;
    }

    // Load quaternion from srcWork+0x13c
    vec4f quat = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(srcWork->quatPtr.addr)));

    vec4f vf12 = vaddbc_w(VF00, VF00);  // 40216e14 -- .xyz = 1, .w unwritten
    vec4f vf10 = VF00;
    vec4f vf11 = quat;

    ACC = vopmula(vf11, vf12);  // 40216e28
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vf10 = vmadd(ACC, vf11, vf12);  // 40216e30
    vec4f vf13 = vmul(vf11, vf10);  // 40216e34

    ACC = vopmula(vf11, vf10);                // 40216e38
    vec4f vf15 = vmaddbc_w(ACC, vf10, vf11);  // 40216e3c
    vec4f vf16 = vmsubbc_w(ACC, vf10, vf11);  // 40216e40

    ACC = vopmula(vf13, vf12);            // 40216e44
    vec4f vf17 = vmadd(ACC, vf13, vf12);  // 40216e48

    ACC = vopmula(vf15, vf12);      // 40216e4c
    vf15 = vmadd(ACC, VF00, VF00);  // 40216e50

    vec4f vf14 = vsub(vf12, vf17);  // 40216e54

    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store matrix rows (this becomes a 3x4 matrix)
    vec4f mat_row0 = vf14;
    vec4f mat_row1 = vf15;
    vec4f mat_row2 = vf16;

    vec4f vf4 = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(srcWork->posPtr.addr)));
    vf4.w = VF00.w;  // 40216e84 vmove.w vf4,vf0 -> 1.0f
    vec4f mat_row3 = vf4;

    vec4f vf24_pos = mat_row3;                  // 40216e90
    vec4f vf25 = VF00;                          // seed: only .x is written below and
    vf25.x = VF00.x - VF00.w;                   //   only .x is ever read (40216e98)
    vec4f vf28 = vmulbc_xyz_x(vf24_pos, vf25);  // 40216e98 -- .xyz only
    vf28.w = 0.0f;                              // 40216e9c

    vec4f transposed_row0 = {mat_row0.x, mat_row1.x, mat_row2.x, 0.0f};  // 40216ed0 qmtc2 t0,vf24
    vec4f transposed_row1 = {mat_row0.y, mat_row1.y, mat_row2.y, 0.0f};  // 40216ed4 qmtc2 t1,vf25
    vec4f transposed_row2 = {mat_row0.z, mat_row1.z, mat_row2.z, 0.0f};  // 40216ed8 qmtc2 t2,vf26

    ACC = vmulabc_x(transposed_row0, vf28);        // 40216edc
    ACC = vmaddabc_y(ACC, transposed_row1, vf28);  // 40216ee0
    ACC = vmaddabc_z(ACC, transposed_row2, vf28);  // 40216ee4
    vec4f vf29 = vmaddbc_w(ACC, VF00, vf28);       // 40216ee8
    vf29.w = 0.0f;                                 // 40216eec
    vf29.w = vf29.w + VF00.w;                      // 40216ef0 -> 1.0f
    vec4f transposed_row3 = vf29;                  // 40216f00 sqc2 vf29,48(v0)

    // Matrix-vector multiply with target position
    vec4f targetPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(targetPtr->posPtr.addr)));
    vec4f result;
    ACC = vmulabc_x(transposed_row0, targetPos);
    ACC = vmaddabc_y(ACC, transposed_row1, targetPos);
    ACC = vmaddabc_z(ACC, transposed_row2, targetPos);
    result = vmaddbc_w(ACC, transposed_row3, targetPos);

    // Zero out Y and W for horizontal direction
    result.y = 0.0f;
    result.w = 0.0f;

    // Normalize the result vector
    vec4f normSq = vmul(result, result);
    ACC = vmulabc_x(VF00, normSq);
    ACC = vmaddabc_y(ACC, VF00, normSq);
    normSq = vmaddbc_z(ACC, VF00, normSq);
    float invLen = vrsqrt(1.0f, normSq.w);
    result = vmulq(result, invLen);

    // Calculate angle via atan2
    float angle = ::kernel::iosGetATan2fExact(result.x, result.z);

    // Load scaling parameters
    int32_t counterVal = playerState->rotationLimit;  // cvt.s.w, signed
    float counterFloat = static_cast<float>(counterVal);
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35, 40216f70
    float param1 = playerWork->rotationLimit;
    float param2 = gcGlobal()->animeDelta;  // gcGlobalVar+0x190, 40216f84
    float param3 = playerState->rotationInterpTime;

    param1 = param1 * kDegToRad;              // 40216f8c
    counterFloat = counterFloat * kDegToRad;  // 40216f98

    // f12 = angle, f13 = counter, f14 = the global, f15 = +0x71C, f16 = +0x78.
    float rotation = calcProgRotRatio(angle, counterFloat, param2, param1, param3);

    // The keys are DATA imports (`lui 0 / lw v0,0(v1) / lw a1,4(v0)`), named by the LO16 relocs.
    // Both turn arms fall through to the SCRLeoTorchBack set at 0x4021702C.
    if (rotation != 0.0f) {
        const float threshold1 = 0x1.acee9ep-5f;  // 0x3D56774F, 40216fb0
        const float threshold2 = -0x1.acee9ep-5f;
        if (angle > threshold1) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
                ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 40216fd0
            SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(scrWork), rotation);
        } else if (angle < threshold2) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
                ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 40217014
            SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(scrWork), -rotation);
        }
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
        ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRLeoTorchBack",
                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 40217034
}

}  // namespace gamecore
