#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_mode_status_struct.h"

namespace gamecore {
// Exact port of SCRFuncInputRotateMotionKey (RETAIL GAMECORE 0x402179A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F61F8 -- character class and script control work offsets; one multiply by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- SCRFuncInputRotateMotionKey is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
// (obj, input_scale) order of this signature is not decidable from the code — a0 and f12 are
// both live at entry and either declaration order compiles to the same PS2 instructions.  The
// CHOICE here is integer-first, which is what every other SCRFunc* port in this tree uses.
inline void SCRFuncInputRotateMotionKey(uint32_t obj, float input_scale) {
    AOM_MOD_HOOK(SCRFuncInputRotateMotionKey, obj, input_scale);
    using namespace vu0;

    alignas(16) float mtxRow0[4];
    alignas(16) float mtxRow1[4];
    alignas(16) float mtxRow2[4];
    alignas(16) float mtxRow3[4];
    alignas(16) float localDirXZ[4];

    // 0x401f6218 `mov.s f20,f12` is the DELAY SLOT of the first jal, so f20 latches the float
    // argument before any callee can clobber it.
    const float f20 = input_scale;

    ::gamecore::SCRDataCtrlWork* scrWork = ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(obj));
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::CharacterClass* charClass = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));

    const uint8_t* quatPtr = reinterpret_cast<const uint8_t*>(&charClass->rootQuaternion);
    const uint8_t* layoutMat =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(layoutClass->posPtr.addr));

    // ===== 0x401f6240 .. 0x401f629c — build the three basis rows =====
    vec4f vf11 = load(quatPtr);  // 0x401f6244

    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};

    // 0x401f6248/4c/50: .w = vf0.x = 0; xyz stay stale here and are fully assigned further down.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};

    vec4f acc = vopmula(vf11, vf12);

    vf11.x = acc.x;
    vf11.y = acc.y;
    vf11.z = acc.z;

    vec4f vf10;
    vf10.x = acc.x + vf11.x * vf12.x;
    vf10.y = acc.y + vf11.y * vf12.y;
    vf10.z = acc.z + vf11.z * vf12.z;
    vf10.w = 0.0f;  // stale lane, never read

    vec4f vf13;
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    vf13.w = 0.0f;  // stale lane, never read

    acc = vopmula(vf11, vf10);

    vf15.x = acc.x + vf10.x * vf11.w;
    vf15.y = acc.y + vf10.y * vf11.w;
    vf15.z = acc.z + vf10.z * vf11.w;

    vf16.x = acc.x - vf10.x * vf11.w;
    vf16.y = acc.y - vf10.y * vf11.w;
    vf16.z = acc.z - vf10.z * vf11.w;

    acc = vopmula(vf13, vf12);
    vec4f vf17;
    vf17.x = acc.x + vf13.x * vf12.x;
    vf17.y = acc.y + vf13.y * vf12.y;
    vf17.z = acc.z + vf13.z * vf12.z;
    vf17.w = 0.0f;  // stale lane, never read

    acc = vopmula(vf15, vf12);
    vf15.x = acc.x;
    vf15.y = acc.y;
    vf15.z = acc.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // 0x401f6284 .. 0x401f629c — seven vmoves, each reading the CURRENT value, in program order.
    vf17.y = vf14.y;
    vf17.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17.z;

    store(mtxRow0, vf14);  // 0x401f62a0
    store(mtxRow1, vf15);  // 0x401f62a4
    store(mtxRow2, vf16);  // 0x401f62a8

    vec4f vf4 = load(layoutMat);
    vf4.w = VF00.w;
    store(mtxRow3, vf4);

    // ===== 0x401f62b8 .. 0x401f6300 — negate that row, then transpose the 3x3 =====
    vec4f vf24 = load(mtxRow3);  // 0x401f62b8

    vec4f vf25 = {VF00.x - VF00.w, 0.0f, 0.0f, 0.0f};

    vec4f vf28 = {vf24.x * vf25.x, vf24.y * vf25.x, vf24.z * vf25.x, 0.0f};

    uint32_t row0[4], row1[4], row2[4];
    std::memcpy(row0, mtxRow0, 16);
    std::memcpy(row1, mtxRow1, 16);
    std::memcpy(row2, mtxRow2, 16);
    const uint32_t row3[4] = {0u, 0u, 0u, 0x3F800000u};  // vf0 = (0,0,0,1.0f)

    const uint32_t col0[4] = {row0[0], row1[0], row2[0], row3[0]};
    const uint32_t col1[4] = {row0[1], row1[1], row2[1], row3[1]};
    const uint32_t col2[4] = {row0[2], row1[2], row2[2], row3[2]};
    vec4f vf26;
    std::memcpy(&vf24, col0, 16);  // 0x401f62f8 qmtc2 t0,vf24
    std::memcpy(&vf25, col1, 16);  // 0x401f62fc qmtc2 t1,vf25
    std::memcpy(&vf26, col2, 16);  // 0x401f6300 qmtc2 t2,vf26

    // ===== 0x401f6304 .. 0x401f6318 — vf29 = M * vf28 =====
    vec4f accM = vmulabc_x(vf24, vf28);        // 0x401f6304 vmulabc.xyzw.x  ACC,vf24,vf28
    accM = vmaddabc_y(accM, vf25, vf28);       // 0x401f6308 vmaddabc.xyzw.y ACC,vf25,vf28
    accM = vmaddabc_z(accM, vf26, vf28);       // 0x401f630c vmaddabc.xyzw.z ACC,vf26,vf28
    vec4f vf29 = vmaddbc_w(accM, VF00, vf28);  // 0x401f6310 vmaddbc.xyzw.w  vf29,vf0,vf28
    vf29.w = 0.0f;                             // 0x401f6314 vsub.w vf29,vf29,vf29
    vf29.w = vf29.w + VF00.w;                  // 0x401f6318 vadd.w vf29,vf29,vf0

    store(mtxRow0, vf24);  // 0x401f631c
    store(mtxRow1, vf25);  // 0x401f6320
    store(mtxRow2, vf26);  // 0x401f6324
    store(mtxRow3, vf29);  // 0x401f6328

    ::manager::LayoutClass* const playerObj = scrWork->playerLayout.get();
    const uint8_t* playerMat =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(playerObj->posPtr.addr));
    vec4f vf8 = load(playerMat);

    vec4f m0 = load(mtxRow0);
    vec4f m1 = load(mtxRow1);
    vec4f m2 = load(mtxRow2);
    vec4f m3 = load(mtxRow3);

    // ===== 0x401f634c .. 0x401f6358 — vf10 = M * vf8 =====
    vec4f accF = vmulabc_x(m0, vf8);
    accF = vmaddabc_y(accF, m1, vf8);
    accF = vmaddabc_z(accF, m2, vf8);
    vf10 = vmaddbc_w(accF, m3, vf8);
    store(localDirXZ, vf10);  // 0x401f635c

    // 0x401f6360 `sw zero,68(sp)` — sp+0x44 is the Y lane of the vector just stored, so this
    // flattens the direction onto the XZ plane ahead of the atan2 below.
    localDirXZ[1] = 0.0f;

    // ===== 0x401f6364 .. 0x401f6384 — normalise xyz =====
    store(localDirXZ, normalize3(load(localDirXZ)));  // 0x401f6378 vrsqrt Q,vf0w,vf7w; vmulq.xyz; 0x401f6384

    const float dirAngle = ::kernel::iosGetATan2fExact(localDirXZ[0], localDirXZ[2]);

    const float angle = dirAngle;

    const float threshold = f20 * 0x1.1df46ap-6f;  // 0x3C8EFA35

    if (threshold < angle) {
        // 0x401f63c8/cc: `lw v1,0(&ScriptCtrlDef_SCRStopR)` then 0x401f63d4 `lw a1,4(v1)` —
        // the record+field DOUBLE dereference of a resolved script-definition import.
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(obj),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStopR",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else {
        if (angle < -threshold) {
            // 0x401f63f0/f8 + 0x401f6400 — the same shape on a DIFFERENT import.
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(obj),
                ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStopL",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
    }
}

}  // namespace gamecore
