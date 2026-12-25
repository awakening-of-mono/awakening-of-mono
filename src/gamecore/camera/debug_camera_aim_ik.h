#pragma once
// Exact port of debugCameraAimIkUpdate (RETAIL GAMECORE 0x40100AE8), unnamed FUN_40100af0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40100AF0 -- same 263 instructions; only relocations differ (gcGlobalVar +0x180 at 0x4022C670)
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so
// (obj, angle) and (angle, obj) compile to byte-identical code and the disassembly cannot
// order f12 against a0.  CHOICE: (obj, aimInfluence).  TIE-BREAKER: this file's existing
// spelling; the address has no caller in any of the six module images, so no call site votes.

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ZeroPoint {0,0,0,1}
#include "../../manager/input/pad_history.h"       // ::manager::padManagerData
#include "../../manager/geometry/layout_class_struct.h"

// GAMEUTIL_get_local_directionZ: the one program-wide extern "C" spelling (MANAGER 0x40203FE8).

inline void debugCameraAimIkUpdate(std::int32_t obj, float aimInfluence) {
    using namespace vu0;

    if (::manager::DEBUG_is_locking_debug_camera() != 1) {  // 0x40100b1c
        return;
    }

    // 0x40100b30/34 `lui v1,0x4002 / addiu s0,v1,496` is R_MIPS_HI16/LO16 name='padManagerData'
    // (sect=0, runtime-linked), addend 0 -- so 0x400201F0 is a bare-base decode, not the cell.
    const ::manager::PadManagerChannel* pad = ::manager::padManagerData();
    if ((pad->state.held & 3) != 0) {  // 0x40100b38
        return;
    }
    if ((pad[1].state.held & 3) != 0) {  // 0x40100b48
        return;
    }

    ::manager::LayoutClass* const layoutClassObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40100b58
    uint8_t* const layoutClass = reinterpret_cast<uint8_t*>(layoutClassObj);

    // 0x40100b60-0x40100bb8.  0x42FF0000 is 127.5f exactly.
    float stickY = -(static_cast<float>(pad[1].state.rightStickY) / 127.5f - 1.0f);
    float stickX = static_cast<float>(pad[1].state.rightStickX) / 127.5f - 1.0f;

    const float lenSq = stickX * stickX + stickY * stickY;  // 0x40100bbc
    if (lenSq < 0x1.47ae10p-3f) {                           // 0x3E23D708
        stickY = 0.0f;
        stickX = 0.0f;
    } else {
        const float len = ::vu0::ps2_sqrt(lenSq);  // 0x40100be0
        const float inv = ::vu0::ps2_div(1.0f, len);
        const float normY = stickY * inv;
        const float normX = stickX * inv;

        if (1.0f < len) {  // 0x40100bf0
            stickX = normX;
            stickY = normY;
        } else {
            const float absNormX = (normX < 0.0f) ? -normX : normX;  // 0x40100c18
            const float absNormY = (normY < 0.0f) ? -normY : normY;  // 0x40100c28
            const float threshY = absNormY * 0x1.999998p-2f;         // 0x3ECCCCCC
            const float threshX = absNormX * 0x1.999998p-2f;

            const float absStickX = (stickX < 0.0f) ? -stickX : stickX;
            float maskedX;
            if (absStickX < threshX) {  // 0x40100c64
                maskedX = 0.0f;         // 0x40100cc0
            } else {
                const float ratio = ::vu0::ps2_div(absNormX, (absNormX - threshX));  // 0x40100c88
                const float sign = (stickX < 0.0f) ? -1.0f : 1.0f;                   // 0xBF80 / 0x3F80
                maskedX = sign * ((absStickX - threshX) * ratio);                    // 0x40100cb4/cbc
            }

            const float absStickY = (stickY < 0.0f) ? -stickY : stickY;
            float maskedY;
            if (absStickY < threshY) {  // 0x40100cec
                maskedY = 0.0f;         // 0x40100d48
            } else {
                const float ratio = ::vu0::ps2_div(absNormY, (absNormY - threshY));  // 0x40100d10
                const float sign = (stickY < 0.0f) ? -1.0f : 1.0f;
                maskedY = sign * ((absStickY - threshY) * ratio);  // 0x40100d3c/d44
            }

            stickX = maskedX;  // 0x40100cd0
            stickY = maskedY;  // 0x40100d4c
        }
    }

    // 0x40100d50-0x40100da0: sign-preserving square of each axis, then one shared scale.
    // The scale is formed FIRST and applied once -- `sq * aimInfluence * 6.5f` associates the
    // other way and can differ in the last ulp.
    const float signedSqX = (stickX < 0.0f) ? stickX * -stickX : stickX * stickX;
    const float signedSqY = (stickY < 0.0f) ? stickY * -stickY : stickY * stickY;
    const float scale = aimInfluence * 6.5f;  // 0x40D00000
    stickX = signedSqX * scale;
    stickY = signedSqY * scale;

    alignas(16) float dirY[4];                            // sp+0x10 (s2)
    alignas(16) float dirZ[4];                            // sp+0x30 (s1)
    ::manager::GAMEUTIL_get_local_directionY(dirY, obj);  // 0x40100d9c
    ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(dirZ)),
                                             static_cast<int32_t>(static_cast<std::uint32_t>(obj)));  // 0x40100dac

    alignas(16) float axis[4];  // sp+0x00
    alignas(16) float rot[16];  // sp+0x50
    const float absX = (stickX < 0.0f) ? -stickX : stickX;
    const float absY = (stickY < 0.0f) ? -stickY : stickY;
    if (absY < absX) {                                        // 0x40100dd8/df0
        ::manager::GAMEUTIL_get_local_directionY(axis, obj);  // 0x40100dfc
        ::manager::iosRotMatrixAxis(rot, axis, 0, stickX);    // 0x40100e14, a2=0 f12=f20
    } else {
        ::manager::GAMEUTIL_get_local_directionX(axis, obj);  // 0x40100e28
        ::manager::iosRotMatrixAxis(rot, axis, 0, stickY);    // 0x40100e40, a2=0 f12=f21
    }

    // 0x40100e4c-0x40100e9c: two VU0 mat4xvec4 COLUMN combinations (vmulabc.x / vmaddabc.y /
    // vmaddabc.z / vmaddbc.w), NOT row dot products -- the two agree only for an orthonormal
    // matrix, so the transpose is an approximation and not a rewrite.
    alignas(16) float rotatedY[4];  // sp+0x20 (a3)
    alignas(16) float rotatedZ[4];  // sp+0x40 (a2)
    {
        const vec4f m0 = load(rot + 0);
        const vec4f m1 = load(rot + 4);
        const vec4f m2 = load(rot + 8);
        const vec4f m3 = load(rot + 12);
        store(rotatedY, mat4_mul_vec4(m0, m1, m2, m3, load(dirY)));  // 0x40100e70 -> a3
        store(rotatedZ, mat4_mul_vec4(m0, m1, m2, m3, load(dirZ)));  // 0x40100e9c -> a2
    }

    // 0x40100ea0-0x40100eac: FOUR live argument registers.  a1's HI16/LO16 pair is
    // R_MIPS_HI16/LO16 sym_idx=244 name='ZeroPoint'; the decoded 0x40033080 is the usual
    // +0x10-stale DATA-import decode, so the cell is 0x40033070 {0,0,0,1}.
    ::manager::create_original_view_matrix(reinterpret_cast<std::uint8_t*>(rot), ZeroPoint, rotatedZ, rotatedY);
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(rot),
                       reinterpret_cast<const std::uint8_t*>(rot));  // 0x40100eb4

    // 0x40100ebc `lw a0,316(s4)` -- a 32-bit PS2 pointer field, read as a word.
    ::kernel::GetQuaternionFromMatrix(
        reinterpret_cast<float*>(static_cast<std::uintptr_t>(layoutClassObj->quatPtr.addr)),
        rot);                                                        // 0x40100ec0
    ::manager::UpdateLayoutClassPastSimpleGeometry(layoutClassObj);  // 0x40100ec8

    // gcGlobalVar (retail symBase 0x4022C4F0) + 0x180.
    ::manager::UpdateLayoutClassSimpleGeometry(layoutClass,
                                               gcGlobal()->gameDelta);  // 0x40100ed8
}
