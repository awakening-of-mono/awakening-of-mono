#pragma once

#include <cstdint>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../../kernel/kernel_decls.h"
#include "../../../link/extern_c_forward_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../motion/move_ctrl_work_struct.h"
#include "../../script/scr_mode_status_struct.h"

namespace gamecore {
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);

inline float calcProgRotRatio(float, float, float, float, float);
// Exact port of _sendProgramRotInput (RETAIL GAMECORE 0x401FD100)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DDD58 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- _sendProgramRotInput is hookable
inline int _sendProgramRotInput(uint8_t* scriptObj, uint8_t* dataPtr, uint8_t* inputVec, float param) {
    AOM_MOD_HOOK(_sendProgramRotInput, scriptObj, dataPtr, inputVec, param);
    using namespace vu0;

    // Saved registers
    uint8_t* s1_scriptObj = scriptObj;
    uint8_t* s2_dataPtr = dataPtr;
    uint8_t* s3_inputVec = inputVec;
    float f22_param = param;

    // Stack frame (160 bytes)
    // sp+0..48: 4×4 matrix (built from quaternion)
    // sp+64: normalized vector
    alignas(16) float mtxRow0[4];
    alignas(16) float mtxRow1[4];
    alignas(16) float mtxRow2[4];
    alignas(16) float mtxRow3[4];
    alignas(16) float localInput[4];

    ::manager::CharacterClass* s4_result =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(s1_scriptObj));  // 401ddd8c

    ::manager::LayoutClass* a1_layoutClass = ::manager::GetLayoutClass(s1_scriptObj);  // 401ddd98

    // Load s0 = *(s4 + 448)
    ::manager::MotionKind* s0_state = s4_result->animation.curAnimation.get();

    // Check if *(s0 + 116) == 0.0f (converted from int)
    int32_t intVal = s0_state->rotationLimit;
    float rotLimitF = static_cast<float>(intVal);
    if (rotLimitF == 0.0f) {
        return 0;
    }

    // Check if *(s2 + 4) != 0 (branch-likely)
    if (reinterpret_cast<const ::gamecore::BaseMoveWork*>(s2_dataPtr)->exec != 0) {
        return 0;  // Early exit via branch-likely target
    }

    // Load pointers from layoutClass
    uint8_t* a0_ptr1 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1_layoutClass->posPtr.addr));
    uint8_t* v0_quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1_layoutClass->quatPtr.addr));

    const vec4f vf0c = VF00;  // vf0 = (0,0,0,1)

    vec4f vf12 = vf0c;
    vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 401dddd8 vaddbc.xyz.w vf12,vf0,vf0

    vec4f vf11 = load(v0_quatPtr);  // 401dddc  lqc2 vf11,0(v0)

    vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
    vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 401ddde0 vmr32.w vf14,vf0 -> .w = vf0.x = 0
    vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 401ddde4 vmr32.w vf15,vf0
    vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 401ddde8 vmr32.w vf16,vf0

    vec4f acc = vopmula(vf11, vf12);  // 401dddec vopmula.xyz ACC,vf11,vf12
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf11 = {t.x, t.y, t.z, vf11.w};
    }  // 401dddf0 vmadd.xyz vf11,vf0,vf0

    // STALE ACC deliberately reused -- no vopmula is issued between the two vmadds.
    vec4f vf10;
    {
        vec4f t = vmadd(acc, vf11, vf12);
        vf10 = {t.x, t.y, t.z, 0.0f};
    }  // 401dddf4 vmadd.xyz vf10,vf11,vf12

    vec4f vf13;
    {
        vec4f t = vmul(vf11, vf10);
        vf13 = {t.x, t.y, t.z, 0.0f};
    }  // 401dddf8 vmul.xyz vf13,vf11,vf10

    acc = vopmula(vf11, vf10);  // 401dddfc vopmula.xyz ACC,vf11,vf10
    {
        vec4f t = vmaddbc_w(acc, vf10, vf11);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // 401dde00 vmaddbc.xyz.w vf15,vf10,vf11
    {
        vec4f t = vmsubbc_w(acc, vf10, vf11);
        vf16 = {t.x, t.y, t.z, vf16.w};
    }  // 401dde04 vmsubbc.xyz.w vf16,vf10,vf11

    acc = vopmula(vf13, vf12);  // 401dde08 vopmula.xyz ACC,vf13,vf12
    vec4f vf17;
    {
        vec4f t = vmadd(acc, vf13, vf12);
        vf17 = {t.x, t.y, t.z, 0.0f};
    }  // 401dde0c vmadd.xyz vf17,vf13,vf12

    acc = vopmula(vf15, vf12);  // 401dde10 vopmula.xyz ACC,vf15,vf12
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // 401dde14 vmadd.xyz vf15,vf0,vf0

    {
        vec4f t = vsub(vf12, vf17);
        vf14 = {t.x, t.y, t.z, vf14.w};
    }  // 401dde18 vsub.xyz vf14,vf12,vf17

    // Field-masked transpose permute (0x401DDE1C..0x401DDE34).  vf17 is scratch; the y
    // group rotates vf14<-vf16<-vf15<-vf14 and the z group vf14<-vf15<-vf16<-vf14, and
    // .x / .w of all three are left untouched.
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store the three basis rows, then the position row.
    store(mtxRow0, vf14);  // 401dde38 sqc2 vf14,0(v1)
    store(mtxRow1, vf15);  // 401dde3c
    store(mtxRow2, vf16);  // 401dde40

    vec4f vf4 = load(a0_ptr1);  // 401dde44 lqc2 vf4,0(a0)
    vf4 = vmove_w(vf4, vf0c);   // 401dde48 vmove.w vf4,vf0 -> .w = 1.0
    store(mtxRow3, vf4);        // 401dde4c

    // ===== VU0 SECTION 2: invert the rigid transform (0x401DDE50..0x401DDEC0) =====
    // Byte-identical to horse.h's SCRFuncHorseBossCircumferenceMain block at
    // 0x40154414..0x40154488 (only the base register differs: sp here, a1 there).

    vec4f vf24 = load(mtxRow3);  // 401dde50 lqc2 vf24,48(sp)

    // 401dde54  4b000647  vsubbc.x.w vf25,vf0,vf0 -- dest mask (bits 24:21) = 1000 = .x
    //   ONLY, broadcast lane .w: vf25.x = vf0.x - vf0.w = -1.  vf25.{y,z,w} keep prior
    //   content and are never read before vf25 is rewritten wholesale by the qmtc2 below.
    vec4f vf25{};
    vf25.x = vf0c.x - vf0c.w;

    vec4f vf28{};
    vf28.x = vf24.x * vf25.x;
    vf28.y = vf24.y * vf25.x;
    vf28.z = vf24.z * vf25.x;
    vf28.w = vf28.w - vf28.w;

    vec4f r0 = load(mtxRow0);
    vec4f r1 = load(mtxRow1);
    vec4f r2 = load(mtxRow2);
    vf24 = {r0.x, r1.x, r2.x, vf0c.x};        // 401dde90 qmtc2 t0,vf24
    vf25 = {r0.y, r1.y, r2.y, vf0c.y};        // 401dde94 qmtc2 t1,vf25
    vec4f vf26 = {r0.z, r1.z, r2.z, vf0c.z};  // 401dde98 qmtc2 t2,vf26

    acc = vmulabc_x(vf24, vf28);              // 401dde9c vmulabc.xyzw.x
    acc = vmaddabc_y(acc, vf25, vf28);        // 401ddea0 vmaddabc.xyzw.y
    acc = vmaddabc_z(acc, vf26, vf28);        // 401ddea4 vmaddabc.xyzw.z
    vec4f vf29 = vmaddbc_w(acc, vf0c, vf28);  // 401ddea8 vmaddbc.xyzw.w vf29,vf0,vf28
    vf29.w = vf29.w - vf29.w;                 // 401ddeac vsub.w vf29,vf29,vf29 -> 0
    vf29.w = vf29.w + vf0c.w;                 // 401ddeb0 vadd.w vf29,vf29,vf0 -> 1.0

    store(mtxRow0, vf24);  // 401ddeb4
    store(mtxRow1, vf25);  // 401ddeb8
    store(mtxRow2, vf26);  // 401ddebc
    store(mtxRow3, vf29);  // 401ddec0

    // ===== VU0 SECTION 3: Mat4×vec4 and normalize =====
    // Lines 93-112

    uint8_t* v0_outVec = reinterpret_cast<uint8_t*>(localInput);

    // Load input vector and matrix
    vec4f vf8 = load(s3_inputVec);
    vec4f vf14_row0 = load(mtxRow0);
    vec4f vf15_row1 = load(mtxRow1);
    vec4f vf16_row2 = load(mtxRow2);
    vec4f vf17_row3 = load(mtxRow3);

    // Mat4×vec4: matrix × vf8 -> vf10
    vec4f vf10_result;
    vf10_result.x = vf14_row0.x * vf8.x + vf15_row1.x * vf8.y + vf16_row2.x * vf8.z + vf17_row3.x * vf8.w;
    vf10_result.y = vf14_row0.y * vf8.x + vf15_row1.y * vf8.y + vf16_row2.y * vf8.z + vf17_row3.y * vf8.w;
    vf10_result.z = vf14_row0.z * vf8.x + vf15_row1.z * vf8.y + vf16_row2.z * vf8.z + vf17_row3.z * vf8.w;
    vf10_result.w = vf14_row0.w * vf8.x + vf15_row1.w * vf8.y + vf16_row2.w * vf8.z + vf17_row3.w * vf8.w;

    store(v0_outVec, vf10_result);
    localInput[1] = 0.0f;

    // Normalize: vf5 = normalize3(vf5)
    vec4f vf5 = load(v0_outVec);

    // vmul.xyz vf7,vf5,vf5 - square components
    vec4f vf7;
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;

    // Dot product: sum into w component
    // vmulabc.w.x ACC,vf0,vf7; vmaddabc.w.y ACC,vf0,vf7; vmaddbc.w.z vf7,vf0,vf7
    // vf0.w = 1.0, so this is just summing the components
    vf7.w = vf7.x + vf7.y + vf7.z;  // 1.0 * vf7.x + 1.0 * vf7.y + 1.0 * vf7.z

    // vrsqrt Q, vf0.w, vf7.w - Q = 1/sqrt(length²)
    // vwaitq
    // vmulq.xyz vf5,vf5,Q
    float length_sq = vf7.w;
    float inv_length = ::vu0::vrsqrt(1.0f, length_sq);
    vf5.x = vf5.x * inv_length;
    vf5.y = vf5.y * inv_length;
    vf5.z = vf5.z * inv_length;

    store(v0_outVec, vf5);

    // ===== Scalar operations and conditionals =====

    // Load normalized vector components
    float localX = localInput[0];  // x
    float f13 = localInput[2];     // z

    float f20_angle = ::kernel::iosGetATan2fExact(localX, f13);  // 401ddf1c, reloc 'iosGetATan2fExact'

    // More scalar computations
    int32_t rotVal = s0_state->rotationLimit;
    f13 = static_cast<float>(rotVal);

    const float d2r = 0x1.1df46ap-6f;  // 0x3C8EFA35

    float f15_scaled = s4_result->rotationLimit;
    f15_scaled = f15_scaled * d2r;

    float f14_constant = gcGlobal()->animeDelta;
    f13 = f13 * d2r;

    // Call 0x401ED538 = calcProgRotRatio
    // Disasm: f12=f20, f13=computed, f14=constant, f15=f15_scaled, f16=*(s0+120) (delay slot)
    float f21_result = calcProgRotRatio(f20_angle, f13, f14_constant, f15_scaled, s0_state->rotationInterpTime);

    // Check if result is zero
    if (f21_result == 0.0f) {
        return 1;
    }

    // Conditional branches based on f22_param vs f20_angle
    if (f22_param < f20_angle) {
        // Path 1: negative rotation
        // Reloc at 401ddf9c: ScriptCtrlDef_SCRGoR (sect=0 runtime-linked)
        uint32_t a1_val = ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit));

        // 401ddfa8: a0=s1 (uint8_t*), a1=uint32_t from *(v0+4).
        ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(s1_scriptObj)),
                                                a1_val);
        ::gamecore::SCRCharaTurnDirectInput(s1_scriptObj, f21_result);  // 401ddfb4
        return 1;
    }

    float f0_neg = -f22_param;
    if (f20_angle < f0_neg) {
        // Path 2: positive rotation
        // Reloc at 401ddfd4: ScriptCtrlDef_SCRGoL (sect=0 runtime-linked)
        uint32_t a1_val = ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit));

        // 401ddfe0: a0=s1 (uint8_t*), a1=uint32_t from *(v0+4). Same CharaCtrlSetScriptCtrlStatus
        // resolution as the block above; the block-scope decl covers only its own block, so
        // repeat it here.
        ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(s1_scriptObj)),
                                                a1_val);
        ::gamecore::SCRCharaTurnDirectInput(s1_scriptObj, -f21_result);  // 401ddfec
        return 1;
    }

    return 1;
}

}  // namespace gamecore
