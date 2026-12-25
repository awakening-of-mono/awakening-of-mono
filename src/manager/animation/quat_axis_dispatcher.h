#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "object_animation_frame_struct.h"
#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of quatAxisDispatch (RETAIL MANAGER 0x40280560)
// Name invented: not in the binary
// UPGRADED: mods -- quatAxisDispatch is hookable
inline void quatAxisDispatch(uint8_t* obj, float blend) {
    AOM_MOD_HOOK(quatAxisDispatch, obj, blend);
    ::manager::ObjectAnimationFrame* const frame = reinterpret_cast<::manager::ObjectAnimationFrame*>(obj);
    using namespace vu0;

    // Declare MIPS registers once at function scope (per porting brief section 4)
    uint32_t v0, v1, a0_reg, t0;
    uint32_t t1, t2, t3, t4, t5, t6, t7, t8, t9;
    float f0;
    vec4f vf5, vf6, vf7, vf8, vf9, vf14, vf15;

    // a1/a2 carry the cases' pointers to the shared lerp below
    uint8_t* a1;
    uint8_t* a2;

    // Additional variables used across cases
    vec4f identQuat, acc;
    float dotResult, lenSq, invLen;
    int32_t v0_signed;
    uint32_t target;  // jump-table target

    // Stack frame: 160 bytes
    alignas(16) uint8_t stack[160];

    // Load case index from obj[0] and adjust
    uint32_t caseIdx;
    std::memcpy(&caseIdx, &frame->trackType, 4);
    caseIdx -= 1;  // Original values 1..45 → 0..44

    // Bounds check: if caseIdx >= 45, jump to default (just return)
    if (caseIdx >= 45) {
        return;
    }

    // The binary's 45-entry jump table, by the case each slot lands on (0 = the return).
    static const uint8_t jumpTable[45] = {
        1, 2, 0, 3, 1,  // 0-4
        4, 5, 0, 6, 0,  // 5-9
        7, 0, 0, 0, 0,  // 10-14
        0, 0, 0, 0, 0,  // 15-19
        0, 0, 0, 0, 0,  // 20-24
        0, 0, 0, 0, 0,  // 25-29
        0, 0, 0, 0, 0,  // 30-34
        0, 0, 6, 0, 0,  // 35-39
        0, 0, 0, 0, 8   // 40-44
    };
    target = jumpTable[caseIdx];
    bool lerped = false;  // cases 1 and 2 lerp in place and skip the shared sign check
    switch (target) {
    case 1:
        // 0x400c8190..0x400c8218: Cases 0 and 4
        // Loads IdentityQuaternion, computes dot product, checks sign, lerps and stores
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));  // obj+0x20
        a1 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        // Load IdentityQuaternion constant to stack
        identQuat = load(::IdentityQuaternion);
        store(&stack[0], identQuat);

        // Load input quaternion from obj+32
        vf14 = load(obj + 32);
        vf15 = load(&stack[0]);

        // Compute dot product: vf15 = dot4(vf14, vf15)
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;  // sum.x += sum.y
        vf15.x = vaddbc_z(vf15, vf15).x;  // sum.x += sum.z
        vf15.x = vaddbc_w(vf15, vf15).x;  // sum.x += sum.w

        // Extract dot product result to f0 and stack[128]
        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[128], &dotResult, 4);
        std::memcpy(&v0, &stack[128], 4);

        // Check if dot < 0 (bgez v0 skips negate block)
        v0_signed = static_cast<int32_t>(v0);
        if (v0_signed < 0) {
            // Negate the identity quaternion on stack
            float negOne = -1.0f;
            uint32_t negOneBits;
            std::memcpy(&negOneBits, &negOne, 4);
            vf5 = load(&stack[0]);
            vf6 = qmtc2(negOne);
            vf5 = vmulbc_x(vf5, vf6);  // vf5 *= -1
            store(&stack[0], vf5);
        }

        // Lerp operation with blend factor from f12
        std::memcpy(&t0, &blend, 4);
        vf7 = qmtc2(blend);

        // vsubbc.w.x vf8, vf0, vf7: vf8 = (1,1,1,1) - blend
        vf8 = vsubbc_x(VF00, vf7);
        vf8.w = VF00.w - vf7.x;  // Correct .w component

        // Load input and reference quats
        vf5 = load(a1);         // input quat
        vf6 = load(&stack[0]);  // identity (possibly negated)

        // vmulabc ACC = vf5 * vf7.x (input * blend)
        acc = vmulabc_x(vf5, vf7);

        // vmaddbc vf9 = ACC + vf6 * vf8.w (add identity * (1-blend))
        vf9 = vmaddbc_w(acc, vf6, vf8);

        // Store result back to obj+32
        store(obj + 32, vf9);

        lerped = true;
        break;
    case 2:
        // 0x400c82b0..0x400c8360: Case 1 - includes normalization of intermediate result
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        // Load IdentityQuaternion to stack[48]
        t1 = cell::kernel::IdentityQuaternion;  // LO16 'IdentityQuaternion': the retail KERNEL cell
        v0 = t1 + 0;                            // Full address
        identQuat = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v0)));
        store(&stack[48], identQuat);

        // Load input quat and compute dot
        vf14 = load(obj + 32);
        vf15 = load(&stack[48]);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[140], &dotResult, 4);
        std::memcpy(&v0, &stack[140], 4);

        v0_signed = static_cast<int32_t>(v0);
        if (v0_signed < 0) {
            float negOne = -1.0f;
            vf5 = load(&stack[48]);
            vf6 = qmtc2(negOne);
            vf5 = vmulbc_x(vf5, vf6);
            store(&stack[48], vf5);
        }

        // Lerp with blend factor
        vf7 = qmtc2(blend);
        vf5 = load(a2);
        vf6 = load(&stack[48]);
        vf8 = vsubbc_x(VF00, vf7);
        vf8.w = VF00.w - vf7.x;

        acc = vmulabc_x(vf5, vf7);
        vf9 = vmaddbc_w(acc, vf6, vf8);
        store(a1, vf9);

        // Normalize the lerp result before storing final
        vf14 = load(a1);
        vf15 = vmul(vf14, vf14);  // self dot
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        lenSq = qmfc2_x(vf15);
        invLen = vrsqrt(1.0f, lenSq);
        vf15 = vmulq(vf14, invLen);
        store(a1, vf15);

        lerped = true;
        break;
    case 3:
        // 0x400c8220..0x400c8264: Case 3 - dot product variant
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = &stack[16];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::IdentityQuaternion);
        store(&stack[16], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[132], &dotResult, 4);

        // Jump to common sign check at 0x400c8484
        std::memcpy(&v0, &stack[132], 4);
        break;
    case 4:
        // 0x400c8440..0x400c8480: Case 5
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = &stack[112];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::IdentityQuaternion);
        store(&stack[112], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[156], &dotResult, 4);
        std::memcpy(&v0, &stack[156], 4);
        break;
    case 5:
        // 0x400c8268..0x400c82ac: Case 6 - another dot variant
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = &stack[32];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::IdentityQuaternion);
        store(&stack[32], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[136], &dotResult, 4);
        std::memcpy(&v0, &stack[136], 4);
        break;
    case 6:
        // 0x400c83f8..0x400c843c: Cases 8 and 37
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = &stack[96];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::IdentityQuaternion);
        store(&stack[96], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[152], &dotResult, 4);
        std::memcpy(&v0, &stack[152], 4);
        break;
    case 7:
        // 0x400c83b0..0x400c83f4: Case 10
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        a1 = &stack[80];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::IdentityQuaternion);
        store(&stack[80], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[148], &dotResult, 4);
        std::memcpy(&v0, &stack[148], 4);
        break;
    case 8:
        // 0x400c8368..0x400c83ac: Case 44
        a0_reg = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(frame->rotate));
        // Note: there's a branch at 0x400c8360 that can also reach here
        // from case 10's path. The code reloads t1/v0.

        t1 = cell::kernel::IdentityQuaternion;  // LO16 'IdentityQuaternion': the retail KERNEL cell
        v0 = t1 + 0;
        a1 = &stack[64];
        a2 = ::kernel::ps2mem::ps2ptr<uint8_t>(a0_reg);

        identQuat = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(v0)));
        store(&stack[64], identQuat);

        vf14 = load(obj + 32);
        vf15 = load(a1);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;

        dotResult = qmfc2_x(vf15);
        std::memcpy(&stack[144], &dotResult, 4);
        std::memcpy(&v0, &stack[144], 4);
        break;
    default:
        // 0x400c84ec: just return
        return;
    }

    if (!lerped) {
        v0_signed = static_cast<int32_t>(v0);
        if (v0_signed < 0) {
            float negOne = -1.0f;
            // a1 is already set by the case that jumped here
            vf5 = load(a1);
            vf6 = qmtc2(negOne);
            vf5 = vmulbc_x(vf5, vf6);
            store(a1, vf5);
        }

        vf7 = qmtc2(blend);
        vf5 = load(a2);
        vf6 = load(a1);
        vf8 = vsubbc_x(VF00, vf7);
        vf8.w = VF00.w - vf7.x;

        acc = vmulabc_x(vf5, vf7);
        vf9 = vmaddbc_w(acc, vf6, vf8);
        store(obj + 32, vf9);
    }

    // 0x400c84c8..0x400c84f0: Final normalization of result
    vf14 = load(obj + 32);
    vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;

    lenSq = qmfc2_x(vf15);
    invLen = vrsqrt(1.0f, lenSq);
    vf15 = vmulq(vf14, invLen);
    store(obj + 32, vf15);

    // Return (0x400c84ec: jr ra + delay slot addiu sp,sp,160)
}

}  // namespace manager
