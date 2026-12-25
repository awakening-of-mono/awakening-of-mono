#pragma once

#include <cstdint>

#include "../../kernel/isys/isys_backend.h"  // kernel::_isysCreateObj, isysAddGroupWithLinkParam
#include "../../kernel/math/ios_matrix.h"    // kernel::iosUnitMatrix, kernel::Mat4
#include "../../kernel/math/vu0_intrinsics.h"
#include "../camera/camera_context_struct.h"
#include "line_object_struct.h"
namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace manager {

extern void transMicroCode(std::int32_t microcodeId);

// Exact port of lineObjectCreatef (PREVIEW MANAGER 0x40216C10)
// UPGRADED: mods -- lineObjectCreatef is hookable
// UNRECOVERABLE: the PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools,
// so the SOURCE ORDER of the three ints and the four floats is not decidable from the
// code -- (int,int,int,float,float,float,float) and any interleaving compile identically.
// CHOICE (tie-breaker: it keeps the leading typeIndex/blend/sel triple in the same order
// lineObjectCreate uses, and there are no call sites in this namespace to satisfy):
//   (typeIndex, blendMode, alphaTestSel, r, g, b, a).
// The rest of the body is byte-identical to lineObjectCreate -- see the SHARED BODY NOTE
// in manager/model/line_object_create_delete.h for the full decode of the packet layout.
inline int32_t lineObjectCreatef(int32_t typeIndex, int32_t blendMode, int32_t alphaTestSel, float r, float g, float b,
                                 float a) {
    AOM_MOD_HOOK(lineObjectCreatef, typeIndex, blendMode, alphaTestSel, r, g, b, a);
    // 40066c28..40066c78: colours scaled then cvt.w.s.
    const int32_t ir = static_cast<int32_t>(r * 255.0f);
    const int32_t ig = static_cast<int32_t>(g * 255.0f);
    const int32_t ib = static_cast<int32_t>(b * 255.0f);
    const int32_t ia = static_cast<int32_t>(a * 128.0f);
    // 4006a284 / 40066ca0: _isysCreateObj(rootPtn, 27, 416, 256, deleteCb, 16)
    const int32_t obj = ::kernel::_isysCreateObj(
        ::kernel::rootPtn, ::kernel::kDebugLineObject, 416, 256,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lineObjectDeleteNop), 16);

    // 4006a2bc..4006a320 / 40066ce4..40066d48: obj+0x190 = typeTable[typeIndex]
    LineObjectWork* const lineObj = ::kernel::ps2mem::ps2ptr<LineObjectWork>(static_cast<uint32_t>(obj));
    lineObj->typeDesc = reinterpret_cast<const uint32_t&>(lineObjectTypeTable()[static_cast<uint32_t>(typeIndex)]);

    uint8_t* const pkt = lineObj->packet20;  // 4006a2b0

    // RGBAQ, 4006a274..4006a2e0 / 40066ca8..40066d08.
    const uint64_t rgbaq = static_cast<uint64_t>(static_cast<uint32_t>(ir)) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(ig)) << 8) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(ib)) << 16) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(ia)) << 24) | (0xFE00ull << 46);

    *reinterpret_cast<uint64_t*>(pkt + 0x00) = 0x60000005ull;                               // 4006a324
    *reinterpret_cast<uint32_t*>(pkt + 0x08) = 0x10000000u;                                 // 4006a328
    *reinterpret_cast<uint32_t*>(pkt + 0x0c) = 0u;                                          // 4006a358 (delay slot)
    *reinterpret_cast<uint32_t*>(pkt + 0x10) = 0x01000101u;                                 // 4006a32c
    *reinterpret_cast<uint32_t*>(pkt + 0x14) = 0x03000000u;                                 // 4006a330
    *reinterpret_cast<uint32_t*>(pkt + 0x18) = 0x020001C0u;                                 // 4006a334
    *reinterpret_cast<uint32_t*>(pkt + 0x1c) = 0x50000004u;                                 // 4006a338
    *reinterpret_cast<uint64_t*>(pkt + 0x20) = 0x1000000000008003ull;                       // 4006a33c
    *reinterpret_cast<uint64_t*>(pkt + 0x28) = 14ull;                                       // 4006a340
    *reinterpret_cast<uint64_t*>(pkt + 0x30) = rgbaq;                                       // 4006a344
    *reinterpret_cast<uint64_t*>(pkt + 0x38) = 1ull;                                        // 4006a348
    *reinterpret_cast<uint64_t*>(pkt + 0x40) = (alphaTestSel == 0) ? 3ull : 0x00050000ull;  // 4006a2e4 movz + 4006a34c
    *reinterpret_cast<uint64_t*>(pkt + 0x48) = 71ull;                                       // 4006a350

    // Blend ladder, 4006a354..4006a3c8.  Out-of-range modes leave +0x50 untouched.
    if (blendMode == 2)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000048ull;  // 4006a398
    else if (blendMode == 3)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000042ull;  // 4006a3b0
    else if (blendMode >= 0 && blendMode < 3)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000044ull;  // 4006a370
    *reinterpret_cast<uint64_t*>(pkt + 0x58) = 66ull;                // 4006a3c8

    // 4006a3d4: iosUnitMatrix(obj + 0x140) -- the source matrix of both VU0 passes.
    float* const unitMat = lineObj->matrix140;
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(unitMat));

    // 4006a3f8..4006a498: two passes, base advancing by 0x60 (bgez on s2 starting at 1).
    for (int pass = 0; pass < 2; ++pass) {
        uint8_t* const dst = pkt + static_cast<uint32_t>(pass) * 0x60u;
        *reinterpret_cast<uint64_t*>(dst + 0x60) = 0x60000005ull;                  // 4006a3f8
        *reinterpret_cast<uint32_t*>(dst + 0x68) = 0u;                             // 4006a3fc
        *reinterpret_cast<uint32_t*>(dst + 0x6c) = 0x6C048000u;                    // 4006a404
        const float* const cam = ::manager::iosgluGetCameraContext()->viewMatrix;  // 4006a400/0c
        float* const out = reinterpret_cast<float*>(dst + 0x70);
        for (int row = 0; row < 4; ++row) {  // 4006a430..4006a47c
            for (int c = 0; c < 4; ++c) {
                out[row * 4 + c] = cam[0 * 4 + c] * unitMat[row * 4 + 0] + cam[1 * 4 + c] * unitMat[row * 4 + 1] +
                                   cam[2 * 4 + c] * unitMat[row * 4 + 2] + cam[3 * 4 + c] * unitMat[row * 4 + 3];
            }
        }
        *reinterpret_cast<uint32_t*>(dst + 0xb0) = 0x14000010u;  // 4006a484
        *reinterpret_cast<uint32_t*>(dst + 0xb4) = 0u;           // 4006a488
        *reinterpret_cast<uint32_t*>(dst + 0xb8) = 0u;           // 4006a48c
        *reinterpret_cast<uint32_t*>(dst + 0xbc) = 0u;           // 4006a490
    }

    // 4006a49c..4006a4d0: set bit 32, clear bit 33, of the 64-bit word at obj+0x190.
    uint64_t* const flags64 = &lineObj->typeAndFlags;
    *flags64 = (*flags64 | kLineObjectLive) & ~kLineObjectBillboard;

    // 4006a4d8: isysAddGroupWithLinkParam(obj, sect13 + 0xE58, 0, 0)
    ::kernel::isysAddGroupWithLinkParam(obj, static_cast<std::int32_t>(cell::manager::lineObjectGroup), 0, 0);
    return obj;  // 4006a4e0
}

// Exact port of lineObjectDispImmediate (RETAIL MANAGER 0x40217DC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40216F38 -- microcode 11 (retail table)
// UPGRADED: mods -- lineObjectDispImmediate is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so
// source order of 8 GPR params + 3 FP params + 1 stack param is undecidable. CHOICE:
//   (typeIdx, matrix, p2, p3, p4, p5, alphaSel, blendMode, scaleX, scaleY, scaleZ, stackFlag).
inline void lineObjectDispImmediate(int32_t typeIdx,            // a0 â†’ s4
                                    const ::kernel::Mat4& mtx,  // a1 â†’ s8
                                    uint32_t p2,                // a2 â†’ s1
                                    uint32_t p3,                // a3 â†’ s2
                                    uint32_t p4,                // t1 â†’ s3
                                    uint32_t p5,                // t0 â†’ s0
                                    int32_t alphaSel,           // t3 â†’ s5
                                    int32_t blendMode,          // t2 â†’ s7
                                    float scaleX,               // f12 â†’ f20
                                    float scaleY,               // f13 â†’ f21
                                    float scaleZ,               // f14 â†’ f22
                                    uint32_t stackFlag)         // sp+0xb0
{
    AOM_MOD_HOOK(lineObjectDispImmediate, typeIdx, mtx, p2, p3, p4, p5, alphaSel, blendMode, scaleX, scaleY, scaleZ,
                 stackFlag);
    using namespace ::kernel;

    const int32_t obj = ::kernel::_isysCreateObj(
        ::kernel::rootPtn, ::kernel::kDebugLineObject, 416, 256,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lineObjectDeleteNop), 16);

    // 40066fd8-40067020: Pack parameters into 64-bit word.
    const uint64_t packed = (static_cast<uint64_t>(p2) << 32) | (static_cast<uint64_t>(p3) << 24) |
                            (static_cast<uint64_t>(p4) << 8) | (static_cast<uint64_t>(p5) << 16) | (0xFE00ull << 46);

    // 40066ffc-40067004: typeTable[typeIdx] â†’ obj+0x190.
    LineObjectWork* const lineObj = ::kernel::ps2mem::ps2ptr<LineObjectWork>(static_cast<uint32_t>(obj));
    lineObj->typeDesc = reinterpret_cast<const uint32_t&>(lineObjectTypeTable()[static_cast<uint32_t>(typeIdx)]);

    uint8_t* const pkt = lineObj->packet20;

    // 40067008-40067098: GIF packet setup.

    *reinterpret_cast<uint64_t*>(pkt + 0x00) = 0x60000005ull;
    *reinterpret_cast<uint32_t*>(pkt + 0x08) = 0x10000000u;
    *reinterpret_cast<uint32_t*>(pkt + 0x0c) = 0u;
    *reinterpret_cast<uint32_t*>(pkt + 0x10) = 0x01000101u;
    *reinterpret_cast<uint32_t*>(pkt + 0x14) = 0x03000000u;
    *reinterpret_cast<uint32_t*>(pkt + 0x18) = 0x020001C0u;
    *reinterpret_cast<uint32_t*>(pkt + 0x1c) = 0x50000004u;
    *reinterpret_cast<uint64_t*>(pkt + 0x20) = 0x1000000000008003ull;
    *reinterpret_cast<uint64_t*>(pkt + 0x28) = 14ull;
    *reinterpret_cast<uint64_t*>(pkt + 0x30) = packed;
    *reinterpret_cast<uint64_t*>(pkt + 0x38) = 1ull;
    *reinterpret_cast<uint64_t*>(pkt + 0x40) = (alphaSel == 0) ? 3ull : 0x00050000ull;
    *reinterpret_cast<uint64_t*>(pkt + 0x48) = 71ull;

    // 40067094-40067104: Blend mode ladder.
    if (blendMode == 2)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000048ull;
    else if (blendMode == 3)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000042ull;
    else if (blendMode >= 0 && blendMode < 3)
        *reinterpret_cast<uint64_t*>(pkt + 0x50) = 0x8000000044ull;
    *reinterpret_cast<uint64_t*>(pkt + 0x58) = 66ull;

    // 4006711c: iosUnitMatrix(obj+0x140).
    float* const unitMat = lineObj->matrix140;
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(unitMat));

    // 40067134-400671d8: Two-pass VU0 loop (camera Ã— unitMat).
    for (int pass = 0; pass < 2; ++pass) {
        uint8_t* const dst = pkt + static_cast<uint32_t>(pass) * 0x60u;
        *reinterpret_cast<uint64_t*>(dst + 0x60) = 0x60000005ull;
        *reinterpret_cast<uint32_t*>(dst + 0x68) = 0u;
        *reinterpret_cast<uint32_t*>(dst + 0x6c) = 0x6C048000u;

        const float* const cam = ::manager::iosgluGetCameraContext()->viewMatrix;
        float* const out = reinterpret_cast<float*>(dst + 0x70);

        // 40067150..400671bc: vf14-17 = camera rows, vf24-27 = unitMat rows, each row through the
        // vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w chain.
        const ::vu0::vec4f c0 = ::vu0::load(cam + 0), c1 = ::vu0::load(cam + 4);
        const ::vu0::vec4f c2 = ::vu0::load(cam + 8), c3 = ::vu0::load(cam + 12);
        for (int row = 0; row < 4; ++row) {
            ::vu0::store(out + row * 4, ::vu0::mat4_mul_vec4(c0, c1, c2, c3, ::vu0::load(unitMat + row * 4)));
        }

        *reinterpret_cast<uint32_t*>(dst + 0xb0) = 0x14000010u;
        *reinterpret_cast<uint32_t*>(dst + 0xb4) = 0u;
        *reinterpret_cast<uint32_t*>(dst + 0xb8) = 0u;
        *reinterpret_cast<uint32_t*>(dst + 0xbc) = 0u;
    }

    // 400671dc-40067220: Set bit 32, clear bit 33 at obj+0x190.
    uint64_t* const flags64 = &lineObj->typeAndFlags;
    *flags64 = (*flags64 | kLineObjectLive) & ~kLineObjectBillboard;

    // 4006721c: isysAddGroupWithLinkParam(obj, sect13+0xe58, 0, 0).
    isysAddGroupWithLinkParam(obj, static_cast<std::int32_t>(cell::manager::lineObjectGroup), 0, 0);

    iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(unitMat), mtx);

    // 40067234-4006725c: Store scales, OR stackFlag into obj+0x190 bit 33.
    lineObj->scale[0] = scaleX;
    lineObj->scale[1] = scaleY;
    lineObj->scale[2] = scaleZ;
    *flags64 = (*flags64 & ~kLineObjectBillboard) | (static_cast<uint64_t>(stackFlag & 1) << 33);

    // 40067258-40067268: Copy camera matrix to local buffer.
    ::kernel::Mat4 localCam;  // ::kernel:: for the same reason as above
    const float* const cam2 = ::manager::iosgluGetCameraContext()->viewMatrix;
    iosCopyMatrix(localCam, *reinterpret_cast<const ::kernel::Mat4*>(cam2));

    // 402180fc-40218124: s1 is obj+0x20, so 368(s1) is obj+0x190: bit 33, and its low word the descriptor.
    const bool bit33 = ((*flags64 >> 33) & 1) != 0;
    const uint32_t desc = static_cast<uint32_t>(*flags64);
    const int32_t idx = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;
    const uint32_t matOff = static_cast<uint32_t>((idx * 3) << 5);
    ::kernel::Mat4* const targetMat = reinterpret_cast<::kernel::Mat4*>(pkt + matOff + 0x70);

    if (bit33) {
        // VU0 multiply, iosUnitRotation, iosScaleMatrixV.
        for (int row = 0; row < 4; ++row) {
            for (int c = 0; c < 4; ++c) {
                targetMat->m[row][c] =
                    localCam.m[0][c] * unitMat[row * 4 + 0] + localCam.m[1][c] * unitMat[row * 4 + 1] +
                    localCam.m[2][c] * unitMat[row * 4 + 2] + localCam.m[3][c] * unitMat[row * 4 + 3];
            }
        }
        iosUnitRotation(*targetMat);
        const float* const scaleVec = lineObj->scale;
        iosScaleMatrixV(*targetMat, *targetMat, scaleVec);

    } else {
        // iosScaleMatrixV then VU0 multiply.
        const float* const scaleVec = lineObj->scale;
        iosScaleMatrixV(*targetMat, *reinterpret_cast<const ::kernel::Mat4*>(unitMat), scaleVec);

        ::kernel::Mat4 temp = *targetMat;  // targetMat is ::kernel::Mat4*
        for (int row = 0; row < 4; ++row) {
            for (int c = 0; c < 4; ++c) {
                targetMat->m[row][c] = localCam.m[0][c] * temp.m[row][0] + localCam.m[1][c] * temp.m[row][1] +
                                       localCam.m[2][c] * temp.m[row][2] + localCam.m[3][c] * temp.m[row][3];
            }
        }
    }

    // 40067408. Declared above the first namespace line --
    // a linkage specification is illegal at BLOCK scope (C2598).
    transMicroCode(11);

    // 40067410-4006745c: Cleanup.
    iosDlLockObj(obj);
    iosDlChainTailCurrent(obj + 0x20);

    const int32_t idx2 = ::kernel::ps2mem::ps2ptr<const ::manager::LineObjectTypeDesc>(desc)->flip;  // 402182b0..b4
    const uint32_t off2 = static_cast<uint32_t>((idx2 * 3) << 5);
    iosDlChainTailCurrent(static_cast<uintptr_t>(static_cast<uint32_t>(obj) + 0x20u + off2 + 0x60u));

    const int32_t tailArg =
        *::kernel::ps2mem::ps2ptr<const int32_t>(desc + static_cast<uint32_t>(idx2) * 4u + 8u);  // 402182d0..e4
    iosDlChainTailCurrent(tailArg);

    ::kernel::isysRequestDeleteObj(obj);
}

}  // namespace manager
