#pragma once

#include <cstdint>

#include "../../kernel/isys/isys_backend.h"  // kernel::_isysCreateObj, isysAddGroupWithLinkParam
#include "../../kernel/math/ios_matrix.h"    // kernel::iosUnitMatrix, kernel::Mat4
#include "../camera/camera_context_struct.h"
#include "line_object_struct.h"
namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace manager {

// Exact port of lineObjectCreate (PREVIEW MANAGER 0x4021A218)
// UPGRADED: mods -- lineObjectCreate is hookable
inline int32_t lineObjectCreate(int32_t typeIndex, int32_t r, int32_t g, int32_t b, int32_t a, int32_t blendMode,
                                int32_t alphaTestSel) {
    AOM_MOD_HOOK(lineObjectCreate, typeIndex, r, g, b, a, blendMode, alphaTestSel);
    // 4006a284 / 40066ca0: _isysCreateObj(rootPtn, 27, 416, 256, deleteCb, 16)
    const int32_t obj = ::kernel::_isysCreateObj(
        ::kernel::rootPtn, ::kernel::kDebugLineObject, 416, 256,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lineObjectDeleteNop), 16);

    LineObjectWork* const work = ::kernel::ps2mem::ps2ptr<LineObjectWork>(static_cast<uint32_t>(obj));

    // 4006a2bc..4006a320 / 40066ce4..40066d48: typeTable[typeIndex]
    work->typeDesc = reinterpret_cast<const uint32_t&>(lineObjectTypeTable()[static_cast<uint32_t>(typeIndex)]);

    uint8_t* const pkt = work->packet20;  // 4006a2b0

    // RGBAQ, 4006a274..4006a2e0 / 40066ca8..40066d08.
    const uint64_t rgbaq = static_cast<uint64_t>(static_cast<uint32_t>(r)) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(g)) << 8) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(b)) << 16) |
                           (static_cast<uint64_t>(static_cast<uint32_t>(a)) << 24) | (0xFE00ull << 46);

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

    // 4006a3d4: the source matrix of both VU0 passes.
    float* const unitMat = work->matrix140;
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(unitMat));

    // 4006a3f8..4006a498: two passes, base advancing by 0x60 (bgez on s2 starting at 1).
    for (int pass = 0; pass < 2; ++pass) {
        uint8_t* const dst = pkt + static_cast<uint32_t>(pass) * 0x60u;
        *reinterpret_cast<uint64_t*>(dst + 0x60) = 0x60000005ull;                  // 4006a3f8
        *reinterpret_cast<uint32_t*>(dst + 0x68) = 0u;                             // 4006a3fc
        *reinterpret_cast<uint32_t*>(dst + 0x6c) = 0x6C048000u;                    // 4006a404
        const float* const cam = ::manager::iosgluGetCameraContext()->viewMatrix;  // 4006a400/0c
        float* const out = reinterpret_cast<float*>(dst + 0x70);
        for (int row = 0; row < 4; ++row) {  // 4006a430..4006a47c: vmulabc/vmaddabc x3/vmaddbc per row
            const ::vu0::vec4f u = ::vu0::load(unitMat + row * 4);
            ::vu0::vec4f acc = ::vu0::vmulabc_x(::vu0::load(cam + 0), u);
            acc = ::vu0::vmaddabc_y(acc, ::vu0::load(cam + 4), u);
            acc = ::vu0::vmaddabc_z(acc, ::vu0::load(cam + 8), u);
            ::vu0::store(out + row * 4, ::vu0::vmaddbc_w(acc, ::vu0::load(cam + 12), u));
        }
        *reinterpret_cast<uint32_t*>(dst + 0xb0) = 0x14000010u;  // 4006a484
        *reinterpret_cast<uint32_t*>(dst + 0xb4) = 0u;           // 4006a488
        *reinterpret_cast<uint32_t*>(dst + 0xb8) = 0u;           // 4006a48c
        *reinterpret_cast<uint32_t*>(dst + 0xbc) = 0u;           // 4006a490
    }

    // 4006a49c..4006a4d0: set bit 32, clear bit 33.
    work->typeAndFlags = (work->typeAndFlags | kLineObjectLive) & ~kLineObjectBillboard;

    // 4006a4d8: isysAddGroupWithLinkParam(obj, sect13 + 0xE58, 0, 0)
    ::kernel::isysAddGroupWithLinkParam(obj, static_cast<std::int32_t>(cell::manager::lineObjectGroup), 0, 0);
    return obj;  // 4006a4e0
}

// Exact port of lineObjectDelete (PREVIEW MANAGER 0x4021A510):
// UPGRADED: mods -- lineObjectDelete is hookable
void lineObjectDelete(int32_t objPtr) {
    AOM_MOD_HOOK(lineObjectDelete, objPtr);
    kernel::isysRequestDeleteObj(objPtr);
}

}  // namespace manager
