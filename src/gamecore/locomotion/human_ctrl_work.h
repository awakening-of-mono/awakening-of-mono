#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

inline void _initBaseMoveTmpWork(void* charaObj, uint32_t* tmpWorkWords, uint32_t* baseMoveWork, void* pathWork);
uint32_t _compPassagePos(uint8_t* stackBase);  // returns uint32_t (checked at 401EC050)
void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius);
inline void SCRCharaTurnDirectInput(uint8_t* arg0, float arg1);

bool setLockPassageWork(int pathWorkAddr, uint16_t lock);

// resetHumanCtrlTarget: empty stub (jr ra; nop)
// Name invented: not in the binary
inline void resetHumanCtrlTarget(uint8_t*) {
    // Empty stub verified at 0x401ECB90
}

}  // namespace gamecore

// iosInverseMatrix (KERNEL 0x4000CA08): GLOBAL namespace, C++ linkage, `const` on src -- the one
extern void iosInverseMatrix(uint8_t* dst, const uint8_t* src);  // defined at kernel/math/ios_matrix.h
// spelling of the three in this tree that has a DEFINITION.  Full derivation at the call site below.

extern int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout, const ::manager::CharacterClass* quatSource);

inline void characterMotionDirectionDuplicate(::gamecore::HumanTmpWork* tmp);
inline void characterAnglePursuit(uint8_t* targetPos, uint8_t* targetDir, int32_t skipCtrlFlags, int32_t attainFlag,
                                  ::gamecore::HumanTmpWork* tmp);

namespace gamecore {

// Exact port of updateHumanCtrlWork (RETAIL GAMECORE 0x4020B560)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBED0 -- user path work and character class offsets
// UPGRADED: mods -- updateHumanCtrlWork is hookable
inline void updateHumanCtrlWork(uint8_t* arg0, uint8_t* arg1, uint8_t* arg2) {
    AOM_MOD_HOOK(updateHumanCtrlWork, arg0, arg1, arg2);
    using namespace vu0;

    // Stack frame: 464 bytes (0x1D0)
    alignas(16)::gamecore::HumanTmpWork humanTmpWork;
    alignas(16) float dirXZ[4];
    alignas(16) float savedAttainRange[8];

    // Register assignments from prologue (401EBED0-401EBF10)
    uint8_t* s0 = arg0;
    uint8_t* s2 = arg1;
    uint8_t* s1 = arg2;
    ::gamecore::UserPathWork* const s1Obj = reinterpret_cast<::gamecore::UserPathWork*>(s1);
    uint8_t* tmpBytes = reinterpret_cast<uint8_t*>(&humanTmpWork);
    ::gamecore::HumanTmpWork* const tmp = &humanTmpWork;

    float f20 = 0.0f;

    // Unit 2: Call _initBaseMoveTmpWork (401EBF10-401EBF20)
    _initBaseMoveTmpWork(s0, reinterpret_cast<uint32_t*>(&humanTmpWork), reinterpret_cast<uint32_t*>(s2), s1);

    // 401EBF18-401EBF20: Load work struct pointer
    ::manager::CharacterClass* v2_base = tmp->base.characterClass.get();

    uint8_t* invRotRow = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);
    uint8_t* rootQuat = reinterpret_cast<uint8_t*>(&v2_base->rootQuaternion);

    vec4f vf12;
    vf12.x = VF00.x + VF00.w;  // 0 + 1 = 1
    vf12.y = VF00.y + VF00.w;  // 0 + 1 = 1
    vf12.z = VF00.z + VF00.w;  // 0 + 1 = 1
    // vf12 = (1, 1, 1, _)

    vec4f vf11 = load(rootQuat);

    // 401ebf2c/30/34 vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w written (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);

    // 401ebf3c: 4bc002e9  vmadd.xyz vf11,vf0,vf0 -- .xyz mask, so vf11.w is untouched
    //   and still holds the quaternion's w for the broadcasts at 401ebf4c/50.
    //   Nothing has to save it: only .xyz is assigned below.
    float saved_w_vf11 = vf11.w;
    vec4f temp = vmadd(ACC, VF00, VF00);
    vf11.x = temp.x;
    vf11.y = temp.y;
    vf11.z = temp.z;

    temp = vmadd(ACC, vf11, vf12);
    vec4f vf10;
    vf10.x = temp.x;
    vf10.y = temp.y;
    vf10.z = temp.z;

    vec4f vf13;
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;

    ACC = vopmula(vf11, vf10);

    temp = vmaddbc_xyz_w(ACC, vf10, vf11);
    vf15.x = temp.x;
    vf15.y = temp.y;
    vf15.z = temp.z;

    temp = vmsubbc_xyz_w(ACC, vf10, vf11);
    vf16.x = temp.x;
    vf16.y = temp.y;
    vf16.z = temp.z;

    ACC = vopmula(vf13, vf12);

    temp = vmadd(ACC, vf13, vf12);
    vec4f vf17;
    vf17.x = temp.x;
    vf17.y = temp.y;
    vf17.z = temp.z;

    ACC = vopmula(vf15, vf12);

    temp = vmadd(ACC, VF00, VF00);
    vf15.x = temp.x;
    vf15.y = temp.y;
    vf15.z = temp.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // Component shuffle (401ebf68-401ebf80)
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store matrix rows
    store(invRotRow + 0, vf14);
    store(invRotRow + 16, vf15);
    store(invRotRow + 32, vf16);
    invRotRow += 48;
    store(invRotRow, VF00);

    // Unit 4: VU0 + MMI matrix transpose (401EBF98-401EC00C)
    uint8_t* invRot = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);

    vec4f vf24 = load(invRot + 48);

    vec4f vf25;
    vf25.x = VF00.x - VF00.w;  // 0 - 1 = -1

    vec4f vf28 = vmulbc_xyz_x(vf24, vf25);

    vf28.w = vf28.w - vf28.w;  // = 0

    // MMI transpose (401ebfac-401ebfe4)
    vec4i t0 = load_i(invRot + 0);
    vec4i t1 = load_i(invRot + 16);
    vec4i t2 = load_i(invRot + 32);

    vec4i t3;
    t3.x = 0x00000000;
    t3.y = 0x00000000;
    t3.z = 0x00000000;
    t3.w = 0x3f800000;

    vec4i t4 = pextlw(t1, t0);
    vec4i t5 = pextuw(t1, t0);
    vec4i t6 = pextlw(t3, t2);
    vec4i t7 = pextuw(t3, t2);

    t0 = pcpyld(t6, t4);
    t1 = pcpyud(t4, t6);
    t2 = pcpyld(t7, t5);
    t3 = pcpyud(t5, t7);

    std::memcpy(&vf24, &t0, 16);
    std::memcpy(&vf25, &t1, 16);
    vec4f vf26;
    std::memcpy(&vf26, &t2, 16);

    // Matrix multiply (401ebfe8-401ebff4)
    ACC = vmulabc_x(vf24, vf28);
    ACC = vmaddabc_y(ACC, vf25, vf28);
    ACC = vmaddabc_z(ACC, vf26, vf28);
    vec4f vf29 = vmaddbc_w(ACC, VF00, vf28);

    // 401ebff8-401ebffc: set vf29.w = 1
    vf29.w = vf29.w - vf29.w;  // = 0
    vf29.w = vf29.w + VF00.w;  // = 1

    // Store transposed matrix
    store(invRot + 0, vf24);
    store(invRot + 16, vf25);
    store(invRot + 32, vf26);
    store(invRot + 48, vf29);

    f20 = 0.0f;
    ::iosInverseMatrix(reinterpret_cast<uint8_t*>(tmp->base.rotMatrix), invRot);

    // Unit 6: characterMotionDirectionDuplicate (401EC020-401EC028)
    // Store s2 to sp+0xCC before call
    uint32_t s2_ptr = reinterpret_cast<uintptr_t>(s2);
    tmp->humanCtrlWork.addr = s2_ptr;
    ::characterMotionDirectionDuplicate(tmp);

    // Unit 7: SCRCharaTurnDirectInput (401EC02C-401EC034)
    // Delay slot: mov.s f12,f20
    SCRCharaTurnDirectInput(s0, f20);

    float f12_loaded;
    std::memcpy(&f12_loaded, s2 + 0x34, 4);
    _initMovePathWork(tmpBytes, &tmp->base.movePathWork, f12_loaded);

    // Call _compPassagePos (401EC048) and capture return value
    uint32_t passage_result = _compPassagePos(tmpBytes);

    if (passage_result != 0) {
        uint8_t* v3 = tmp->base.passageWork[0].get();

        vec4f v0_quad = load(v3);
        store(s2 + 16, v0_quad);
        resetHumanCtrlTarget(s2);
    }

    // One declaration each: vf5/vf7/Q are single VU0 registers, live in both the 0x401EC0B4
    // and the 0x401EC240 block below.
    vec4f vf5;
    vec4f vf7;
    float Q;

    // Unit 10: First conditional (401EC068-401EC090)
    uint32_t v0_val;
    std::memcpy(&v0_val, s2 + 4, 4);

    if (v0_val == 0) {
        {
            const uint8_t* v3_global = ::kernel::ps2mem::ps2ptr<const uint8_t>(
                static_cast<std::uint32_t>(cell::gamecore::fltMaxVector));  // fltMaxVector

            vec4f v0_global = load(v3_global);
            store(s2 + 16, v0_global);
            resetHumanCtrlTarget(s2);
        }

        return;
    }
    // 401EC094-401EC098: delay slot from bnel + check
    v0_val = tmp->base.passageWork[0].addr;

    if (v0_val == 0) {
        return;
    }

    // Unit 11: Second conditional (401EC0A0-401EC174)
    uint32_t v0_flag;
    v0_flag = tmp->base.passageWork[1].addr;

    if (v0_flag != 0) {
        // Path when v0 != 0 (401EC0A8-401EC174)
        {
            uint8_t* v1_stack = reinterpret_cast<uint8_t*>(dirXZ);
            uint8_t* a2_ptr = reinterpret_cast<uint8_t*>(tmp->localAttainPos);
            uint8_t* v0_ptr2 = reinterpret_cast<uint8_t*>(tmp->localSelfPos);

            // VU0 operations (401EC0B4-401EC0C0)
            vf5 = load(a2_ptr);
            vec4f vf6 = load(v0_ptr2);
            vf7 = vsub(vf5, vf6);
            store(v1_stack, vf7);

            // Set float at offset 356 to 0
            std::memcpy(v1_stack + 4, &f20, 4);

            // VU0 length calculation (401EC0C8-401EC0DC)
            vf7 = load(v1_stack);
            vec4f vf7_sq;
            vf7_sq.x = vf7.x * vf7.x;
            vf7_sq.y = vf7.y * vf7.y;
            vf7_sq.z = vf7.z * vf7.z;

            // Dot product via vmulabc + vmaddabc chain
            ACC = vmulabc_x(VF00, vf7_sq);
            ACC = vmaddabc_y(ACC, VF00, vf7_sq);
            temp = vmaddbc_z(ACC, VF00, vf7_sq);
            vf7.w = temp.w;

            Q = vsqrt(vf7.w);

            // Extract Q and compute reciprocal (401EC0E4-401EC100)
            float len = Q;
            float f0 = 1.0f;
            f0 = ::vu0::ps2_div(f0, len);

            uint32_t v0_bits;
            std::memcpy(&v0_bits, &f0, 4);

            // Normalize via vmulbc
            vf5 = load(v1_stack);
            vec4f vf6_bc;
            std::memcpy(&vf6_bc, &v0_bits, 4);
            vf5 = vmulbc_xyz_x(vf5, vf6_bc);
            store(v1_stack, vf5);

            // Dot product with direction (401EC114-401EC138)
            uint8_t* a0_ptr = reinterpret_cast<uint8_t*>(tmp->localTargetDir);
            vf5 = load(v1_stack);
            vf6 = load(a0_ptr);

            vec4f vf6_prod;
            vf6_prod.x = vf5.x * vf6.x;
            vf6_prod.y = vf5.y * vf6.y;
            vf6_prod.z = vf5.z * vf6.z;

            // 0x401EC120 `4b0001c3 vaddbc.x.w vf7,vf0,vf0` -- dest mask .x, broadcast .w:
            // vf7.x = vf0.x + vf0.w = 1.0.  (The old comment put this at 0x401EC124, which is
            // the `4bc629aa vmul.xyz vf6,vf5,vf6` above it.)
            vec4f vf7_one;
            vf7_one.x = VF00.x + VF00.w;  // = 1

            ACC = vaddabc_x(VF00, vf6_prod);
            ACC = vmaddabc_y(ACC, vf7_one, vf6_prod);
            temp = vmaddbc_z(ACC, vf7_one, vf6_prod);
            vf6.x = temp.x;

            // Extract to float (401EC134-401EC13C)
            float f0_dot = qmfc2_x(vf6);

            // Check flag and call characterAnglePursuit (401EC13C-401EC170)
            uint32_t a1_flag;
            a1_flag = tmp->base.movePathWork.passage1HasRadius;

            uint8_t* a1_arg;
            int32_t a2_arg = 0;                      // 401ec148 / 401ec158  daddu a2,zero,zero
            ::gamecore::HumanTmpWork* t0_arg = tmp;  // 401ec14c / 401ec15c  daddu t0,s3,zero

            if (a1_flag == 0) {
                a1_arg = reinterpret_cast<uint8_t*>(tmp->localBisectDir);
            } else {
                a1_arg = reinterpret_cast<uint8_t*>(tmp->localPathDir);
            }

            int32_t a3_arg = 0;  // 401ec168 (delay slot) daddu a3,zero,zero
            ::characterAnglePursuit(a2_ptr, a1_arg, a2_arg, a3_arg, t0_arg);

            return;
        }
    }
    // Unit 12: Third conditional (401EC178-401EC29C)
    [&]() {
        // The attain range block (32 bytes) is saved with four `ld` to sp+368.
        std::memcpy(savedAttainRange, &s1Obj->attainRange[0], 8);
        std::memcpy(&savedAttainRange[2], &s1Obj->attainRange[2], 8);
        std::memcpy(&savedAttainRange[4], &s1Obj->attainRange[4], 8);
        std::memcpy(&savedAttainRange[6], &s1Obj->attainRange[6], 8);

        // Check flag and call setLockPassageWork (401EC188-401EC1C0)
        uint32_t a2_flag;
        std::memcpy(&a2_flag, &s1Obj->attainMode, 4);

        bool lock = a2_flag == 0;

        setLockPassageWork(static_cast<int>(reinterpret_cast<uintptr_t>(s1)), static_cast<uint16_t>(lock));

        // Load and check (401EC1C4-401EC204)
        ::manager::CharacterClass* const a3_ptrObj = tmp->base.characterClass.get();
        uint8_t* a3_ptr = reinterpret_cast<uint8_t*>(a3_ptrObj);

        uint32_t v1_val, v0_val2;
        std::memcpy(&v1_val, s2 + 32, 4);
        std::memcpy(&v0_val2, &a3_ptrObj->controlMode, 4);

        if (v0_val2 == v1_val) {
            // Path for equal (401EC1D8-401EC204)
            int32_t call_result = ::chkAttainExecLayout(
                s1, tmp->base.passageWork[0].get(),
                ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr));

            if (call_result == ::gamecore::kAttainExecInside) {
                // 0x401EC1F8 -- same reloc, same callee, a1 = 0 from the delay slot 0x401EC1FC.
                setLockPassageWork(static_cast<int>(reinterpret_cast<uintptr_t>(s1)), 0);
                return;
            }
        }

        // Check work struct flag (401EC208-401EC27C)
        v0_val = tmp->hasAttainDir;

        if (v0_val == 0) {
            // Path A (401EC280-401EC298)
            ::gamecore::HumanTmpWork* t0_arg2 = tmp;
            uint8_t* a0_arg2 = reinterpret_cast<uint8_t*>(tmp->localAttainPos);
            uint8_t* a1_arg2 = reinterpret_cast<uint8_t*>(tmp->localTargetDir);
            int32_t a2_arg2 = 0;  // 401ec28c  daddu a2,zero,zero
            int32_t a3_arg2 = 1;  // 401ec294 (delay slot) addiu a3,zero,1

            ::characterAnglePursuit(a0_arg2, a1_arg2, a2_arg2, a3_arg2, t0_arg2);
        } else {
            // Path B (401EC210-401EC27C)
            uint8_t* v0_mat = reinterpret_cast<uint8_t*>(tmp->attainDir);
            uint8_t* a1_vec = reinterpret_cast<uint8_t*>(dirXZ);

            // VU0 matrix multiply (401EC214-401EC238)
            vec4f vf8 = load(v0_mat);
            vec4f vf14_m = load(invRot + 0);
            vec4f vf15_m = load(invRot + 16);
            vec4f vf16_m = load(invRot + 32);
            vec4f vf17_m = load(invRot + 48);

            ACC = vmulabc_x(vf14_m, vf8);
            ACC = vmaddabc_y(ACC, vf15_m, vf8);
            ACC = vmaddabc_z(ACC, vf16_m, vf8);
            vec4f vf10_res = vmaddbc_w(ACC, vf17_m, vf8);

            store(a1_vec, vf10_res);

            // Clear w component
            uint32_t zero = 0;
            std::memcpy(a1_vec + 4, &zero, 4);

            // Normalize (401EC240-401EC260)
            vf5 = load(a1_vec);
            vf7.x = vf5.x * vf5.x;
            vf7.y = vf5.y * vf5.y;
            vf7.z = vf5.z * vf5.z;

            ACC = vmulabc_x(VF00, vf7);
            ACC = vmaddabc_y(ACC, VF00, vf7);
            temp = vmaddbc_z(ACC, VF00, vf7);
            vf7.w = temp.w;

            // vrsqrt
            Q = vrsqrt(VF00.w, vf7.w);
            vf5 = vmulq(vf5, Q);
            store(a1_vec, vf5);

            // Call characterAnglePursuit (401EC264-401EC278)
            ::gamecore::HumanTmpWork* t0_arg3 = tmp;
            uint8_t* a0_arg3 = reinterpret_cast<uint8_t*>(tmp->localAttainPos);
            int32_t a2_arg3 = 0;  // 401ec26c  daddu a2,zero,zero
            int32_t a3_arg3 = 1;  // 401ec274 (delay slot) addiu a3,zero,1

            ::characterAnglePursuit(a0_arg3, a1_vec, a2_arg3, a3_arg3, t0_arg3);
        }
    }();

    // Check final flag and restore (401EC29C-401EC2C0)
    std::memcpy(&v0_val, &s1Obj->attainMode, 4);

    if (v0_val == 0) {
        // Restored with four `sd`: exactly the 32 bytes saved, nothing past them.
        std::memcpy(&s1Obj->attainRange[0], savedAttainRange, 8);
        std::memcpy(&s1Obj->attainRange[6], &savedAttainRange[6], 8);
        std::memcpy(&s1Obj->attainRange[2], &savedAttainRange[2], 8);
        std::memcpy(&s1Obj->attainRange[4], &savedAttainRange[4], 8);
    }
}

}  // namespace gamecore
