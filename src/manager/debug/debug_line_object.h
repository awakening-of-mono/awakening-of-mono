#pragma once

#include <cstdint>
#include <bgfx/bgfx.h>

#include "../model/mesh_backend.h"
#include "../render/micro_code_manager.h"         // manager::transMicroCode (0x40290260)
#include "../model/line_object_disp_immediate.h"  // manager::lineObjectCreatef (0x40216C10)
#include "../camera/camera_context_struct.h"
namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace manager {

extern int32_t debugLineCurAttribute;  // defined src/link/link_globals.cpp

// Exact port of debugLineObjectSetup (RETAIL MANAGER 0x4021A790)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40219900 -- microcode 11 (retail table)
// UPGRADED: mods -- debugLineObjectSetup is hookable
inline void debugLineObjectSetup() {
    AOM_MOD_HOOK(debugLineObjectSetup);
    debugLineCurAttribute = -1;  // 40069914 sw v0,-2232(v1), v0 = `addiu v0,zero,-1`
    transMicroCode(11);          // 4006991c
}

// Exact port of lineObjectFlip (RETAIL MANAGER 0x4021A470)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402195E0 -- microcode 11 (retail table)
// UPGRADED: mods -- lineObjectFlip is hookable
inline void lineObjectFlip() {
    AOM_MOD_HOOK(lineObjectFlip);
    // ---- 1. count the group -------------------------------------------------------------
    int32_t count = 0;       // s0
    int32_t lastCursor = 0;  // s1
    {
        int32_t cursor =
            ::kernel::isysGroupForFirst(static_cast<std::int32_t>(cell::manager::lineObjectGroup));  // 40069608
        while (cursor != 0) {                             // 40069610/40069628
            lastCursor = cursor;                          // 40069624 (host seam)
            cursor = ::kernel::isysGroupForNext(cursor);  // 40069620
            count++;                                      // 4006962c
        }
    }
    if (lastCursor != 0) {                       // 40069630
        ::kernel::isysGroupForExit(lastCursor);  // 40069638
    }

    if (count != 0) {  // 40069640
        // ---- 2. layer + microcode + camera matrix ---------------------------------------
        ::kernel::iosDlPushLayer(23);  // 40069648
        transMicroCode(11);            // 40069650
        ::kernel::Mat4 camMat;         // sp+0x00..0x3F
        ::kernel::iosCopyMatrix(
            camMat,
            *reinterpret_cast<const ::kernel::Mat4*>(::manager::iosgluGetCameraContext()->viewMatrix));  // 40069658/64

        // ---- 3. per-object matrix build + DL submission ---------------------------------
        int32_t cursor =
            ::kernel::isysGroupForFirst(static_cast<std::int32_t>(cell::manager::lineObjectGroup));  // 40069670
        int32_t obj = 0;                                                                             // s2
        while (cursor != 0) {                                        // 4006967c/40069898
            obj = cursor;                                            // 40069688 (host seam)
            const uint32_t base = static_cast<uint32_t>(obj) + 32u;  // 40069690 s0
            const ::manager::LineObjectWork* const work =
                ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectWork>(static_cast<std::uint32_t>(obj));
            const uint64_t flags = work->typeAndFlags;        // 40069694 ld
            if ((flags & ::manager::kLineObjectLive) != 0) {  // 4006969c/a0/a4
                // 400696b0 sets a1 = obj+0x140 in a delay slot, so BOTH arms below use it.
                const ::kernel::Mat4& srcMat = *reinterpret_cast<const ::kernel::Mat4*>(work->matrix140);
                // 40069764 / 40069794: a2 = obj+0x180, the (x,y,z) scale vector.
                const float* const scale = work->scale;
                if ((flags & ::manager::kLineObjectBillboard) != 0) {  // 40069698/a8/ac
                    // ---- billboard arm, 400696b4-40069788 --------------------------------
                    // 400696b4/b8 then bc-cc: desc = *(obj+0x190), flip = *(desc+4),
                    //   v0 = (obj+32) + flip*96 + 112 = obj+0x90 + flip*96.
                    uint32_t desc = work->typeDesc;
                    int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    uint32_t mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
                    ::kernel::Mat4 prod;
                    for (int row = 0; row < 4; ++row) {
                        for (int c = 0; c < 4; ++c) {
                            prod.m[row][c] = camMat.m[0][c] * srcMat.m[row][0] + camMat.m[1][c] * srcMat.m[row][1] +
                                             camMat.m[2][c] * srcMat.m[row][2] + camMat.m[3][c] * srcMat.m[row][3];
                        }
                    }
                    *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)) = prod;
                    // 40069740-5c: desc/flip RE-LOADED, then iosUnitRotation(matrix).
                    desc = work->typeDesc;
                    flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
                    ::kernel::iosUnitRotation(
                        *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)));  // 40069758
                    // 40069760-84: desc/flip RE-LOADED again; the delay slot sets a1 = a0, so
                    // this is an in-place row scale.
                    desc = work->typeDesc;
                    flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
                    ::kernel::iosScaleMatrixV(
                        *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)),
                        *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(mat)),
                        scale);  // 40069780
                } else {
                    // ---- plain arm, 40069790-4006983c ------------------------------------
                    // 40069790-b0: desc/flip, then
                    //   iosScaleMatrixV(obj+0x90+flip*96, obj+0x140, obj+0x180).
                    uint32_t desc = work->typeDesc;
                    int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    uint32_t mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
                    ::kernel::iosScaleMatrixV(
                        *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)), srcMat,
                        scale);  // 400697ac
                    // 400697b4-cc: desc/flip RE-LOADED, then the same 4x4 multiply in place.
                    desc = work->typeDesc;
                    flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
                    ::kernel::Mat4& live = *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat));
                    ::kernel::Mat4 prod;  // 400697d0-4006982c
                    for (int row = 0; row < 4; ++row) {
                        for (int c = 0; c < 4; ++c) {
                            prod.m[row][c] = camMat.m[0][c] * live.m[row][0] + camMat.m[1][c] * live.m[row][1] +
                                             camMat.m[2][c] * live.m[row][2] + camMat.m[3][c] * live.m[row][3];
                        }
                    }
                    live = prod;  // 40069830-3c
                }
                // ---- convergence, 40069840-84 ---------------------------------------
                ::kernel::iosDlLockObj(obj);                                  // 40069840 a0=s2
                ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(base));  // 40069848 a0=s0
                {
                    // 40069850-6c: desc/flip RE-LOADED; a0 = (obj+32) + flip*96 + 96.
                    const uint32_t desc = work->typeDesc;
                    const int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    ::kernel::iosDlChainTailCurrent(
                        static_cast<int32_t>(base + static_cast<uint32_t>(flip) * 96u + 96u));
                }
                {
                    // 40069870-84: desc/flip RE-LOADED; a0 = *(int*)(desc + flip*4 + 8).
                    const uint32_t desc = work->typeDesc;
                    const int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
                    ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->packets[flip]));
                }
            }
            cursor = ::kernel::isysGroupForNext(cursor);  // 4006988c
        }
        // 400698a0-ac: the `bnel` delay slot is nullified on fall-through, so obj still holds
        // the last live cursor.
        if (obj != 0) {
            ::kernel::isysGroupForExit(obj);  // 400698a8
        }
        ::kernel::iosDlPopLayer();  // 400698b0
    }

    // ---- 4. flip every type descriptor's parity bit --------------------------------------
    uint32_t entry = cell::manager::lineObjectTypeTable;  // 400698b8/c0
    for (int32_t i = 25; i >= 0; --i) {                   // 400698bc/d0/dc
        const uint32_t desc =                             // 400698c8
            *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(entry));
        entry += 4u;                                                                                     // 400698cc
        int32_t* const flipCell = &::kernel::ps2mem::ps2ptr<::manager::LineObjectTypeDesc>(desc)->flip;  // 400698d4
        *flipCell = *flipCell ^ 1;                                                                       // 400698d8/e0
    }
}

// Exact port of debugLineObjectSetAttribute (PREVIEW MANAGER 0x40219928)
// UPGRADED: mods -- debugLineObjectSetAttribute is hookable
inline void debugLineObjectSetAttribute(int32_t newId) {
    AOM_MOD_HOOK(debugLineObjectSetAttribute, newId);
    int32_t curId = debugLineCurAttribute;
    if (curId != -1 && newId == curId) {
        return;
    }
    if (newId == -1) {
        debugLineCurAttribute = newId;
    } else {
        kernel::iosDlChainTailCurrent(newId);
        debugLineCurAttribute = newId;
    }
}

// Exact port of debugLineObjectCreateAttributre (PREVIEW MANAGER 0x40219980)
// (image
// UNRECOVERABLE: the INTERLEAVING of the GPR and FP arguments in the original source.  The PS2
// EABI draws the two register classes from INDEPENDENT pools, so f(int,int,int,float,float,
// float,float) and any interleaving of the same 3 ints and 4 floats compile to byte-identical
// code; the binary cannot distinguish them.  Recoverable and NOT a choice: the count (3 + 4)
// and the order WITHIN each pool (a0,a1,a2 and f12,f13,f14,f15).  THE CHOICE MADE HERE is
// GPRs first, then the floats in register order -- the same tie-breaker the sibling
// debugLineObjectSetBillboardMatrix below took, for the same reason (consistency across the
// family), and there is no in-namespace call site to anchor a different one: the name draws
// ZERO relocations across the whole of preview MANAGER's .text and has no host caller.
//
// The float pool's roles ARE recoverable and corroborate the pairing: the four values are
// packed into one 32-bit word as f12*255 -> bits 0..7, f13*255 -> bits 8..15, f14*255 ->
// bits 16..23, f15*128 -> bits 24..31, and that word is written to the qword at +0x30 whose
// A+D register address (+0x38) is 1 = GS RGBAQ, with the upper 32 bits set to 0x3F800000
// (Q = 1.0f) by the `ori v0,zero,0xfe00` / `dsll32 v0,v0,14` pair at 40219a74/78.  So the
// floats are (r, g, b, a) in f12..f15 order, with alpha on the GS 0..128 scale.
//
// The three integers likewise land in identifiable GS register fields, which is the
// cross-check that the argument count is right:
//   a1 -> +0x40 bits 17.. via `addiu a0,s1,1` / `dsll a0,a0,17` (40219b44/b58), OR'd with
//         0x00011001 when a2 == 0 and 0x00011000 when a2 != 0 (40219b5c-b80).  The +0x48
//         register address is 0x47 = GS TEST_1, where bit 0 = ATE, bit 12 = AFAIL,
//         bit 16 = ZTE and bits 17-18 = ZTST -- so a1 selects the depth test and a2 turns the
//         alpha test off.
//   a0 -> +0x50, register address 0x42 = GS ALPHA_1 (+0x58): 0x0000008000000048 when a0 == 2
//         (40219b90/bc0-bc8), 0x0000008000000042 when a0 == 3, and 0x0000008000000044
//         otherwise -- the `xori v1,s0,3` + `movn a1,v0,v1` pair at 40219b98/bb8, where movn
//         assigns when v1 != 0, i.e. when a0 != 3.
//
// The remaining stores are fixed words; they are reproduced verbatim, at the exact widths the
// binary uses (`sw` = 4 bytes, `sd` = 8), since a 64-bit store of a 32-bit constant is not the
// same 96 bytes as a 32-bit one.
//
// ⚠ jr-ra delay slot (40219c00 `addiu sp,sp,64`) is frame teardown only -- no hidden store.
// The last packet write, 40219bf8 `sd a1,80(t2)`, sits BEFORE the `jr ra` and after v0 has
// already been loaded with the return value at 40219bf4; both are reproduced.
inline int32_t debugLineObjectCreateAttributre(int32_t blendModeSel, int32_t zTestSel, int32_t alphaTestOff, float r,
                                               float g, float b, float a) {
    // 4021998c/402199c0: iosAllocPacketPtrPath1(96) -- 96 bytes, and the body writes exactly
    // +0x00..+0x5F.
    uint8_t* const buf = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(96))));  // 402199d8 t2 = v0

    // ----- fixed header words -------------------------------------------------------------
    *reinterpret_cast<uint64_t*>(buf + 0x00) = 0x60000005ull;
    *reinterpret_cast<uint32_t*>(buf + 0x08) = 0x10000000u;
    *reinterpret_cast<uint32_t*>(buf + 0x0c) = 0u;
    *reinterpret_cast<uint32_t*>(buf + 0x10) = 0x01000101u;
    *reinterpret_cast<uint32_t*>(buf + 0x14) = 0x03000000u;
    *reinterpret_cast<uint32_t*>(buf + 0x18) = 0x020001c0u;
    *reinterpret_cast<uint32_t*>(buf + 0x1c) = 0x50000004u;
    *reinterpret_cast<uint64_t*>(buf + 0x20) = 0x1000000000008003ull;
    *reinterpret_cast<uint64_t*>(buf + 0x28) = 14ull;

    const float colorScale = 255.0f;           // 0x437F0000 (402199d0/40219a60/ab0 lui 0x437f)
    const float unsignedBias = 2147483648.0f;  // 0x4F000000 (402199dc/a6c/abc/b00 lui 0x4f00)
    const float alphaScale = 128.0f;           // 0x43000000 (40219af4 lui 0x4300) -- GS 0..128
    // Evaluated below in the binary's own order: r, then b, then g, then a.
    uint32_t rBits;  // -> bits 0..7
    {
        const float x = r * colorScale;
        if (unsignedBias <= x) {  // 40219a08 c.ole.s f1,f0
            rBits = static_cast<uint32_t>(static_cast<int32_t>(x - unsignedBias)) | 0x80000000u;  // 40219a4c-5c
        } else {
            rBits = static_cast<uint32_t>(static_cast<int32_t>(x));  // 40219a24/28
        }
    }
    uint32_t bBits;  // -> bits 16..23
    {
        const float x = b * colorScale;
        if (unsignedBias <= x) {  // 40219a88 c.ole.s f14,f0
            bBits = static_cast<uint32_t>(static_cast<int32_t>(x - unsignedBias)) | 0x80000000u;  // 40219a9c-ac
        } else {
            bBits = static_cast<uint32_t>(static_cast<int32_t>(x));  // 40219a8c/90
        }
    }
    uint32_t gBits;  // -> bits 8..15
    {
        const float x = g * colorScale;
        if (unsignedBias <= x) {  // 40219acc c.ole.s f13,f0
            gBits = static_cast<uint32_t>(static_cast<int32_t>(x - unsignedBias)) | 0x80000000u;  // 40219ae0-f0
        } else {
            gBits = static_cast<uint32_t>(static_cast<int32_t>(x));  // 40219ad0/d4
        }
    }
    uint32_t aBits;  // -> bits 24..31
    {
        const float x = a * alphaScale;
        if (unsignedBias <= x) {  // 40219b18 c.ole.s f15,f0
            aBits = static_cast<uint32_t>(static_cast<int32_t>(x - unsignedBias)) | 0x80000000u;  // 40219b2c-3c
        } else {
            aBits = static_cast<uint32_t>(static_cast<int32_t>(x));  // 40219b1c/20
        }
    }
    const uint64_t rgbaq = static_cast<uint64_t>(rBits) | (static_cast<uint64_t>(gBits) << 8) |
                           (static_cast<uint64_t>(bBits) << 16) | (static_cast<uint64_t>(aBits) << 24) |
                           (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT);
    *reinterpret_cast<uint64_t*>(buf + 0x30) = rgbaq;  // 40219b54 sd v0
    *reinterpret_cast<uint64_t*>(buf + 0x38) = 1ull;   // 40219b60 sd v1 (delay)

    // ----- TEST_1 --------------------------------------------------------------------------
    // 40219b44 `addiu a0,s1,1` then 40219b58 `dsll a0,a0,17`: a 32-bit add, sign-extended into
    // the 64-bit register, then a 64-bit shift.
    uint64_t testWord = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(zTestSel + 1))) << 17;
    if (alphaTestOff != 0) {
        testWord |= 0x00011000ull;  // 40219b78-80
    } else {
        testWord |= 0x00011001ull;  // 40219b64-70
    }
    *reinterpret_cast<uint64_t*>(buf + 0x40) = testWord;  // 40219b8c sd a0
    *reinterpret_cast<uint64_t*>(buf + 0x48) = 71ull;     // 40219b94 sd v0 (delay)

    // ----- ALPHA_1 -------------------------------------------------------------------------
    uint64_t alphaWord;
    if (blendModeSel == 2) {                // 40219b90 beq s0,v1
        alphaWord = 0x0000008000000048ull;  // 40219bc0-c8
    } else if (blendModeSel == 3) {         // 40219b98 xori/bb8 movn
        alphaWord = 0x0000008000000042ull;  // 40219ba8-b0
    } else {
        alphaWord = 0x0000008000000044ull;  // 40219b9c-a4
    }
    *reinterpret_cast<uint64_t*>(buf + 0x58) = 66ull;      // 40219bf0 sd v0
    *reinterpret_cast<uint64_t*>(buf + 0x50) = alphaWord;  // 40219bf8 sd a1

    return static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf)));  // 40219bf4 daddu v0,t2
}

//   UNRECOVERABLE: the RETURN TYPE.  0x40069D40 is a `jal` (not a tail `j`) into
//   iosDlChainTailCurrent and nothing writes v0 afterwards, so v0 at `jr ra` is that callee's
//   return value -- byte-identical to both `void f(){ g(x); }` and `int f(){ return g(x); }`.
//   CHOICE: `void`, tie-broken by the two existing declarations (this one and the gamecore
//   `extern "C"`), and by the sibling debugLineObjectSetBillboardMatrix's identical shape.
//
// a0 AT THE CAMERA CALL IS DEAD, NOT AN ARGUMENT.  0x40069C68 `ld a0,56(v0)` /
//   0x40069C70 `sd a0,56(s1)` is the last of the eight template ld/sd pairs, and the `sd` sits
//   in the `jal iosgluGetCameraContext` delay slot -- so a0 carries template bytes 56..63
//   (0x1500001000000000) into a function that takes none.  The delay slot here is a STORE, so
//   it neither supplies an argument nor captures a previous v0; the `addiu v0,v0,416` at
//   0x40069C74 reads the CAMERA CONTEXT returned by that call, not the template pointer that
//   was in v0 before it.
inline void debugLineObjectSetMatrix(float* matrix) {
    // 40069c0c-40069c1c: frame, s0 = matrix, then allocate the 64-byte path-1 packet.
    const int32_t buf = ::kernel::iosAllocPacketPtrPath1(64);  // 40069c1c, a0 = 64

    static const uint8_t packetTemplate[64] = {
        0x03, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x04, 0x68, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x15,
    };
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(buf)), packetTemplate, 64);

    // 40069c6c-40069cd4: camera x input matrix into the 64-byte stack scratch at sp[0..0x3F].
    // The camera matrix is at iosgluGetCameraContext() + 416 (40069c74 `addiu v0,v0,416`),
    // loaded as vf14..vf17; the input matrix at s0 is loaded as vf24..vf27.
    ::kernel::Mat4 transformed;
    {
        using namespace ::vu0;  // vu0 is a TOP-LEVEL namespace (kernel/math/vu0_intrinsics.h:18)
        const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();  // 40069c6c
        const vec4f* const camRows = reinterpret_cast<const vec4f*>(camCtx->viewMatrix);     // 40069c74
        const vec4f* const inRows = reinterpret_cast<const vec4f*>(matrix);
        vec4f* const outRows = reinterpret_cast<vec4f*>(transformed.m);

        for (int row = 0; row < 4; ++row) {
            outRows[row] = mat4_mul_vec4(camRows[0], camRows[1], camRows[2], camRows[3], inRows[row]);
        }
        // 40069cd8-40069ce4: sqc2 vf24..vf27 -> sp+0/16/32/48.
    }

    uint8_t* const dst = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(buf + 12));  // 40069ce8 t0 = s1+12
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col) {
            const float val = transformed.m[row][col];
            std::memcpy(dst + row * 12 + col * 4, &val, 4);
        }
    }

    // 40069d40: iosDlChainTailCurrent(s1).  40069d48-40069d58: epilogue.
    ::kernel::iosDlChainTailCurrent(buf);
}

// Exact port of debugLineObjectSetBillboardMatrix (PREVIEW MANAGER 0x40219D60)
// UPGRADED: mods -- debugLineObjectSetBillboardMatrix is hookable
inline void debugLineObjectSetBillboardMatrix(float* matrix, float sx, float sy, float sz) {
    AOM_MOD_HOOK(debugLineObjectSetBillboardMatrix, matrix, sx, sy, sz);
    // 40069d8c: allocate 64-byte packet.
    int32_t buf = ::kernel::iosAllocPacketPtrPath1(64);

    // 40069d94-40069db8: build scale vector at sp+0x40.  The 1.0f is `lui at,0x3f80` + `mtc1`,
    // i.e. the exact bits 0x3F800000.
    float scale[4];
    scale[0] = sx;
    scale[1] = sy;
    scale[2] = sz;
    scale[3] = 0x1.0p0f;  // hex-float literal for exact 0x3F800000

    static const uint8_t packetTemplate[64] = {
        0x03, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x04, 0x68, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x15,
    };
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(buf)), packetTemplate, 64);

    // 40069df4-40069e6c: camera × input matrix → sp.  The camera is at
    // iosgluGetCameraContext()+416 (40069dfc `addiu v0,v0,416`).
    ::kernel::Mat4 transformed;
    {
        using namespace ::vu0;  // vu0 is a TOP-LEVEL namespace (kernel/math/vu0_intrinsics.h:18), not kernel::vu0
        const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();
        const vec4f* const camRows = reinterpret_cast<const vec4f*>(camCtx->viewMatrix);
        const vec4f* const inRows = reinterpret_cast<const vec4f*>(matrix);
        vec4f* const outRows = reinterpret_cast<vec4f*>(transformed.m);

        // 40069e00-40069e1c: lqc2 vf14..vf17 from camera, vf24..vf27 from input matrix.
        // 40069e20-40069e5c: four vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w groups.
        for (int row = 0; row < 4; ++row) {
            outRows[row] = mat4_mul_vec4(camRows[0], camRows[1], camRows[2], camRows[3], inRows[row]);
        }
    }

    // 40069e70: iosUnitRotation(sp) -- rewrites rows 0/1/2 to identity, leaves row 3 (the
    // translation) alone.  Rotation discarded, translation kept: the billboard.
    ::kernel::iosUnitRotation(transformed);

    // 40069e80: iosScaleMatrixV(sp, sp, sp+0x40) -- in place, by the three-float scale vector.
    ::kernel::iosScaleMatrixV(transformed, transformed, scale);

    uint8_t* const dst = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(buf + 12));
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col) {
            const float val = transformed.m[row][col];
            std::memcpy(dst + row * 12 + col * 4, &val, 4);
        }
    }

    // 40069ee0: iosDlChainTailCurrent(s1).
    ::kernel::iosDlChainTailCurrent(buf);
}

// Exact port of lineObjectDispImmediatef (RETAIL MANAGER 0x4021ADD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40219F48 -- microcode 11 (retail table)
// UPGRADED: mods -- lineObjectDispImmediatef is hookable
// UNRECOVERABLE: the argument ORDER.  The PS2 EABI draws GPR and FP argument registers from
// INDEPENDENT pools, so any interleaving of this function's five ints and seven floats compiles
// to byte-identical code and the source order is not decidable from the binary.  What IS
// decided, from reads-before-writes over 40069f48..40069fa0:
//   GPRs, in register order: a0 = typeIndex (never written before the 40069f9c jal, so it is
//     forwarded straight through), a1 = the caller's matrix pointer (-> s1), a2 = blendMode,
//     a3 = alphaTestSel, t0 = the billboard flag (only bit 0 survives).
//   FPs, in register order:  f12/f13/f14 = scale x/y/z, f15/f16/f17/f18 = r/g/b/a.
// CHOICE (labelled as a choice, not a derivation).  Tie-breakers, in order: (1) there is no
// call site anywhere -- in this namespace or the binary's MANAGER text -- to anchor an order,
// so nothing is being contradicted; (2) each pool is listed in its own register order, which is
// the only ordering the binary does fix; (3) the relative order of typeIndex/blendMode/
// alphaTestSel and of r/g/b/a matches the choice already made for
// lineObjectCreatef (model/line_object_disp_immediate.h), which this function feeds directly --
// so the two agree by construction.
//   -> (typeIndex, matrix, blendMode, alphaTestSel, billboard, sx, sy, sz, r, g, b, a)
// The old `(int32_t lineObj, float param)` was not a narrower choice, it was two invented
// parameters: nothing in the body reads a single `lineObj`, and a1 is a matrix pointer.
inline void lineObjectDispImmediatef(int32_t typeIndex, float* matrix, int32_t blendMode, int32_t alphaTestSel,
                                     int32_t billboard, float sx, float sy, float sz, float r, float g, float b,
                                     float a) {
    AOM_MOD_HOOK(lineObjectDispImmediatef, typeIndex, matrix, blendMode, alphaTestSel, billboard, sx, sy, sz, r, g, b,
                 a);
    // 40069f88/90/a0: only bit 0 of t0 reaches obj+0x190, pre-shifted into bit 33.
    const uint64_t billboardBit = (static_cast<uint64_t>(static_cast<uint32_t>(billboard)) & 1ull) << 33;

    // 40069f9c: the colour floats and the two trailing ints shift down one register each.
    const int32_t obj = lineObjectCreatef(typeIndex, blendMode, alphaTestSel, r, g, b, a);
    const uint32_t objAddr = static_cast<uint32_t>(obj);
    const uint32_t base = objAddr + 32u;  // 40069fb0 s1
    ::manager::LineObjectWork* const work = ::kernel::ps2mem::ps2ptr<::manager::LineObjectWork>(objAddr);
    ::kernel::Mat4& srcMat = *reinterpret_cast<::kernel::Mat4*>(work->matrix140);  // 40069fac s3

    // 40069fb4: iosCopyMatrix(obj+0x140, callerMatrix) -- a1 is the PRE-reuse s1.
    ::kernel::iosCopyMatrix(srcMat, *reinterpret_cast<const ::kernel::Mat4*>(matrix));

    // 40069fbc/d8/e0: the scale vector at obj+0x180..0x188.  obj+0x18C is left untouched.
    float* const scale = work->scale;
    scale[0] = sx;
    scale[1] = sy;
    scale[2] = sz;

    // 40069fc0-e4/ec: replace bit 33 of the 64-bit word at obj+0x190, leaving every other bit
    // (including the descriptor pointer in the low word) alone.  Mask = ~(1<<33).
    uint64_t* const flags64 = &work->typeAndFlags;
    *flags64 = (*flags64 & ~kLineObjectBillboard) | billboardBit;

    // 40069fe8/f0/f4: the camera matrix into a 64-byte stack copy.
    ::kernel::Mat4 camMat;  // sp+0x00..0x3F
    ::kernel::iosCopyMatrix(camMat,
                            *reinterpret_cast<const ::kernel::Mat4*>(::manager::iosgluGetCameraContext()->viewMatrix));

    // 40069ffc-4006a008: bit 33 only.  4006a00c loads desc in the delay slot, so it is live in
    // BOTH arms.
    const uint64_t flags = work->typeAndFlags;
    uint32_t desc = work->typeDesc;
    if ((flags & kLineObjectBillboard) != 0) {
        // ---- billboard arm, 4006a010-4006a0e4 ----------------------------------------
        int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
        uint32_t mat = base + static_cast<uint32_t>(flip) * 96u + 112u;  // 4006a014-24
        // 4006a028-34 lqc2 vf14..vf17 from sp; 4006a038-44 lqc2 vf24..vf27 from s3;
        // 4006a048-84 the four vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w groups;
        // 4006a088-94 sqc2 to v0.  All eight rows are read before the first store.
        ::kernel::Mat4 prod;
        for (int row = 0; row < 4; ++row) {
            for (int c = 0; c < 4; ++c) {
                prod.m[row][c] = camMat.m[0][c] * srcMat.m[row][0] + camMat.m[1][c] * srcMat.m[row][1] +
                                 camMat.m[2][c] * srcMat.m[row][2] + camMat.m[3][c] * srcMat.m[row][3];
            }
        }
        *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)) = prod;
        // 4006a098-b4: desc/flip RE-LOADED, then iosUnitRotation on the same matrix.
        desc = work->typeDesc;
        flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
        mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
        ::kernel::iosUnitRotation(
            *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)));  // 4006a0b0
        // 4006a0b8-dc: desc/flip RE-LOADED again; the delay slot sets a1 = a0, so the row
        // scale is in place.
        desc = work->typeDesc;
        flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
        mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
        ::kernel::iosScaleMatrixV(*::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)),
                                  *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(mat)),
                                  scale);  // 4006a0d8
    } else {
        // ---- plain arm, 4006a0e8-4006a194 -------------------------------------------
        // 4006a0f0 consumes the desc loaded in the branch's delay slot, WITHOUT reloading it.
        int32_t flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
        uint32_t mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
        ::kernel::iosScaleMatrixV(*::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat)), srcMat,
                                  scale);  // 4006a104
        // 4006a10c-24: desc/flip RE-LOADED, then the same 4x4 multiply in place.
        desc = work->typeDesc;
        flip = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
        mat = base + static_cast<uint32_t>(flip) * 96u + 112u;
        ::kernel::Mat4& live = *::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(mat));
        ::kernel::Mat4 prod;  // 4006a128-84
        for (int row = 0; row < 4; ++row) {
            for (int c = 0; c < 4; ++c) {
                prod.m[row][c] = camMat.m[0][c] * live.m[row][0] + camMat.m[1][c] * live.m[row][1] +
                                 camMat.m[2][c] * live.m[row][2] + camMat.m[3][c] * live.m[row][3];
            }
        }
        live = prod;  // 4006a188-94
    }

    // ---- submission, 4006a198-4006a1e8 ----------------------------------------------
    transMicroCode(11);                                           // 4006a198
    ::kernel::iosDlLockObj(obj);                                  // 4006a1a0
    ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(base));  // 4006a1a8
    {
        // 4006a1b0-cc: desc/flip RE-LOADED; a0 = (obj+32) + flip*96 + 96.
        const uint32_t d = work->typeDesc;
        const int32_t f = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(d)->flip;
        ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(base + static_cast<uint32_t>(f) * 96u + 96u));
    }
    {
        // 4006a1d0-e4: desc/flip RE-LOADED; a0 = *(int*)(desc + flip*4 + 8).
        const uint32_t d = work->typeDesc;
        const int32_t f = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(d)->flip;
        ::kernel::iosDlChainTailCurrent(
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(d)->packets[f]));
    }
    ::kernel::isysRequestDeleteObj(obj);  // 4006a1e8
}

// Exact port of debugLineObjectDisp (PREVIEW MANAGER 0x40219F08)
// UPGRADED: mods -- debugLineObjectDisp is hookable
// UNRECOVERABLE: the RETURN TYPE.  40069f40 is a tail `j` into iosDlChainTailCurrent, which does
// return a value, so `void` and `int32_t` compile to byte-identical code here (a sibling call is
// emitted either way when the caller ignores the result).  CHOICE: `void`, tie-breaker = the
// caller's declaration says void (gamecore/debug/debug_render_bone_transforms.h
// `extern "C" void debugLineObjectDisp(int)`).
//
// Its descriptor is the 0x4031BFF0 cell lineObjectInit fills; the binary has no null check and
// neither does this.  The one call site in the tree -- debug_render_bone_transforms
// .h passing 7 -- reaches a global-scope `extern "C"` phantom, not this namespace-scoped symbol;
// that wiring is a separate, pre-existing defect and is not silently "fixed" here.
inline void debugLineObjectDisp(int32_t typeIndex) {
    AOM_MOD_HOOK(debugLineObjectDisp, typeIndex);
    // 40069f0c-40069f20
    const uint32_t desc = lineObjectTypeTable()[static_cast<uint32_t>(typeIndex)];
    // 40069f24
    const int32_t bufId = ::kernel::iosDlGetWorkBufId();
    // 40069f2c-40069f38
    const int32_t chainTarget = *::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(desc + static_cast<uint32_t>(bufId) * 4u + 8u));
    // 40069f40 -- tail call
    ::kernel::iosDlChainTailCurrent(chainTarget);
}

}  // namespace manager
