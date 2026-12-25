#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f / load / store / mat4_mul_vec4
#include "../../kernel/math/ios_matrix.h"      // ::kernel::iosScaleMatrix
#include "../character/character_class_struct.h"
#include "layout_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../model/shadow_model_struct.h"
#include "../camera/camera_context_struct.h"
#include "../../kernel/render/gs_hw_fields.h"
namespace manager {}  // 0x4026F1A0
namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
inline float getWideRatio();
}  // 0x40213570

// --- PS2 GS/DMA/GIF geometry-emit boundary -> bgfx host seam (Rule 7) ---
#include "gs_mesh_backend.h"  // manager::getGsMeshBackend().modelDisp — host modelDisp

namespace manager {
inline void transMicroCode(int32_t microcodeId);
}  // namespace manager

extern "C" {
// Exact port of shadowDisp (RETAIL MANAGER 0x40223090)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402210B0 -- microcodes 5/0 and 9/8 (retail table)
// UPGRADED: mods -- shadowDisp is hookable
inline void shadowDisp(int32_t packet, int32_t shadowModel, int32_t posPtr, int32_t nodeMatrices, int32_t nodeCount,
                       int32_t collFinderCount, int32_t skeleton, float collRadius) {
    AOM_MOD_HOOK(shadowDisp, packet, shadowModel, posPtr, nodeMatrices, nodeCount, collFinderCount, skeleton,
                 collRadius);
    if (shadowModel == 0)
        return;  // beq s1,zero @0x400710c8
    if (::shadowGate() == 0) {
        return;  // beq v1,zero @0x400710d8
    }
    const int32_t mode = shadowDebug();
    // movz a0,v1,v0 @0x400710fc / @0x400711ac: MOVZ writes when rt == 0, so mode == 0
    // selects 7 and any other value selects 3.  Same expression in both arms.
    ::kernel::iosDlPushLayer(mode == 0 ? 7 : 3);
    // beq t2,zero @0x400710e0 picks the arm; the two differ ONLY in the microcode ids.
    ::manager::transMicroCode(skeleton != 0 ? 5 : 0);  // jal @0x40221100/@0x402211b0
    ::kernel::iosDlChainTailCurrent(packet);           // jal @0x40221108/@0x402211b8
    // beq v0,zero @0x40221114 / @0x402211c4 re-reads the SAME mode cell.
    if (shadowDebug() != 0) {
        ::kernel::gsRegBegin();
        ::kernel::gsReg(
            ::kernel::gsp1::R_ALPHA_1,
            (static_cast<int64_t>(64) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // ALPHA_1 (addiu 64 / dsll32 / ori 0x64)
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0000000000051001LL);       // TEST_1  (lui 0x0005 / ori 0x1001)
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_2, (static_cast<int64_t>(64) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_2, 0x0000000000051001LL);
        ::kernel::gsRegEnd();
    }
    ::manager::transMicroCode(skeleton != 0 ? 9 : 8);  // jal @0x40221174/@0x40221224
    ::kernel::iosDlChainTailCurrent(
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::ShadowModel>(static_cast<std::uint32_t>(shadowModel))
                                 ->dmaPacket));  // jal @0x4022117c/@0x4022122c
    ::kernel::iosDlPopLayer();                   // jal @0x40221184/@0x40221234
}
}

namespace manager {
// (extern "C" defined at global scope below so the C-linkage symbols match the
//  canonical decls in link/extern_c_forward_decls.h.)
}

extern "C" {

// Exact port of layoutObjModelDrawType36 (RETAIL MANAGER 0x40278F30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40271130 -- bit 43 frame cache as in the skin path, and a model whose definition has +0x3C set scales its transformed matrices by the camera's projection over the wide ratio
// UPGRADED: mods -- layoutObjModelDrawType36 is hookable
inline void layoutObjModelDrawType36(int64_t ctx, int64_t layoutAddr, int64_t charClass) {
    AOM_MOD_HOOK(layoutObjModelDrawType36, ctx, layoutAddr, charClass);
    using namespace vu0;
    auto W = [](uint32_t a) -> uint32_t {
        return *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(a));
    };
    auto H = [](uint32_t a) -> int32_t {
        return *::kernel::ps2mem::ps2ptr<const int16_t>(static_cast<std::uint32_t>(a));
    };
    auto P = [](uint32_t a) -> void* { return reinterpret_cast<void*>(static_cast<uintptr_t>(a)); };

    const uint32_t layout = static_cast<uint32_t>(layoutAddr);
    ::manager::LayoutClass* const layoutObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(layout);

    auto packet = [&](uint32_t obj, int32_t i) {
        return ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(obj)->dispBlock->currentPacket->nodeMatrices +
               static_cast<uint32_t>(i * 4 + ((i + 1) >> 6)) * 0x10;
    };
    auto transform = [&](uint32_t obj) {
        ::manager::LayoutClass* const objLc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(obj);
        const int32_t count = H(obj + 0x1b4);
        const float* const cam = ::manager::iosgluGetCameraContext()->viewMatrix;
        uint32_t src = W(obj + 0x15c);
        for (int32_t i = 0; i < count; ++i, src += 0x40) {
            const uint32_t dst = packet(obj, i);
            const vec4f m0 = load(cam + 0);
            const vec4f m1 = load(cam + 4);
            const vec4f m2 = load(cam + 8);
            const vec4f m3 = load(cam + 12);
            for (uint32_t k = 0; k < 0x40; k += 0x10)
                store(P(dst + k), mat4_mul_vec4(m0, m1, m2, m3, load(P(src + k))));
        }
        reinterpret_cast<uint64_t&>(objLc->dispBlock->scale) |= ::manager::kDispModelMatricesDone;

        float scale = 1.0f;
        const uint32_t modelDef = W(W(objLc->dispBlock->model.addr + 0x20) + 8);
        if (modelDef != 0 && W(modelDef + 0x3c) != 0) {
            const ::manager::CameraContext* const cc = ::manager::iosgluGetCameraContext();
            if (cc != nullptr) {
                const float wide = ::manager::getWideRatio() * 500.0f;
                scale = ps2_div(1.0f, ps2_div(cc->distFromEyeToScreen, wide));
            }
        }
        if (scale == 1.0f)
            return;
        alignas(16) float scaleMtx[16];
        ::kernel::iosScaleMatrix(scaleMtx, scale, scale, scale);
        const int32_t n = H(obj + 0x1b4);
        for (int32_t i = 0; i < n; ++i) {
            const uint32_t dst = packet(obj, i);
            const vec4f d0 = load(P(dst + 0x00));
            const vec4f d1 = load(P(dst + 0x10));
            const vec4f d2 = load(P(dst + 0x20));
            const vec4f d3 = load(P(dst + 0x30));
            for (int k = 0; k < 4; ++k)
                store(P(dst + 0x10u * k), mat4_mul_vec4(d0, d1, d2, d3, load(scaleMtx + 4 * k)));
        }
    };

    const int32_t sharedId = static_cast<int32_t>(layoutObj->aliasTarget.addr);
    if (sharedId == 0) {
        transform(layout);
    } else {
        const uint32_t source = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sharedId)))));
        ::manager::LayoutClass* const sourceObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(source);
        if ((reinterpret_cast<uint64_t&>(sourceObj->dispBlock->scale) & ::manager::kDispModelMatricesDone) == 0)
            transform(source);
        layoutObj->dispBlock->currentPacket = sourceObj->dispBlock->currentPacket;
    }

    const int32_t matBlock = static_cast<int32_t>(layoutObj->dispBlock.addr);
    if ((::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->dispFlags &
         ::manager::kDispModelHideModel) == 0)
        ::manager::getGsMeshBackend().modelDisp(matBlock, static_cast<int32_t>(layoutObj->nodeMatrices4.addr),
                                                static_cast<int32_t>(layout));
    if (layoutObj->aliasTarget.addr != 0)
        return;
    if (layoutObj->dispBlock->shadowModel.addr == 0)
        return;
    ::kernel::iosDlLockObj(static_cast<int32_t>(layoutObj->dispBlock->shadowModel.addr));
    ::manager::DispModelClass* const mb = layoutObj->dispBlock.get();
    if ((mb->dispFlags & ::manager::kDispModelHideShadow) != 0)
        return;
    const int32_t segHandle =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(mb->shadowModel.addr)->entry);
    const int32_t vbuf =
        static_cast<int32_t>(segHandle == 0 ? layoutObj->nodeMatrices4.addr : layoutObj->nodeMatrices8.addr);
    shadowDisp(static_cast<int32_t>(mb->currentPacket.addr), segHandle, static_cast<int32_t>(layoutObj->posPtr.addr),
               vbuf, static_cast<int32_t>(layoutObj->nbNodes), 0, 0, 0.0f);
}

// Exact port of layoutObjModelDrawType10 (RETAIL MANAGER 0x40279488)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402712F0 -- material block +0x250 bit 43 marks the matrices transformed this frame; a shared instance transforms its source's matrices when the source has not
// UPGRADED: mods -- layoutObjModelDrawType10 is hookable
inline void layoutObjModelDrawType10(int64_t ctx, int64_t layoutAddr, int64_t charClassAddr) {
    AOM_MOD_HOOK(layoutObjModelDrawType10, ctx, layoutAddr, charClassAddr);
    using namespace vu0;
    auto W = [](uint32_t a) -> uint32_t {
        return *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(a));
    };

    const uint32_t layout = static_cast<uint32_t>(layoutAddr);
    ::manager::LayoutClass* const layoutObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(layout);
    const uint32_t charClass = static_cast<uint32_t>(charClassAddr);
    ::manager::CharacterClass* const charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charClass);

    auto transform = [&](uint32_t obj) {
        ::manager::LayoutClass* const objLc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(obj);
        const int32_t count = objLc->nbNodes;
        const float* const cam = ::manager::iosgluGetCameraContext()->viewMatrix;
        uint32_t src = W(obj + 0x160);
        for (int32_t i = 0; i < count; ++i, src += 0x40) {
            const uint32_t dst =
                objLc->dispBlock->currentPacket->nodeMatrices + static_cast<uint32_t>(i * 4 + ((i + 1) >> 6)) * 0x10;
            const vec4f m0 = load(cam + 0);
            const vec4f m1 = load(cam + 4);
            const vec4f m2 = load(cam + 8);
            const vec4f m3 = load(cam + 12);
            for (uint32_t k = 0; k < 0x40; k += 0x10)
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dst + k)),
                      mat4_mul_vec4(m0, m1, m2, m3,
                                    load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src + k)))));
        }
        reinterpret_cast<uint64_t&>(objLc->dispBlock->scale) |= ::manager::kDispModelMatricesDone;
    };

    const int32_t sharedId = static_cast<int32_t>(layoutObj->aliasTarget.addr);
    if (sharedId == 0) {
        transform(layout);
    } else {
        const uint32_t source = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sharedId)))));
        ::manager::LayoutClass* const sourceObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(source);
        if ((reinterpret_cast<uint64_t&>(sourceObj->dispBlock->scale) & ::manager::kDispModelMatricesDone) == 0)
            transform(source);
        layoutObj->dispBlock->currentPacket = sourceObj->dispBlock->currentPacket;
    }

    const int32_t matBlock = static_cast<int32_t>(layoutObj->dispBlock.addr);
    if ((::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->dispFlags &
         ::manager::kDispModelHideModel) == 0)
        ::manager::getGsMeshBackend().modelDisp(matBlock, static_cast<int32_t>(layoutObj->nodeMatrices8.addr),
                                                static_cast<int32_t>(layout));
    if (layoutObj->aliasTarget.addr != 0)
        return;
    if (layoutObj->dispBlock->shadowModel.addr == 0)
        return;
    ::kernel::iosDlLockObj(static_cast<int32_t>(layoutObj->dispBlock->shadowModel.addr));
    ::manager::DispModelClass* const mb = layoutObj->dispBlock.get();
    if ((mb->dispFlags & ::manager::kDispModelHideShadow) != 0)
        return;
    const int32_t segHandle =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(mb->shadowModel.addr)->entry);
    const int32_t vbuf =
        static_cast<int32_t>(segHandle == 0 ? layoutObj->nodeMatrices4.addr : layoutObj->nodeMatrices8.addr);
    shadowDisp(
        static_cast<int32_t>(mb->currentPacket.addr), segHandle, static_cast<int32_t>(layoutObj->posPtr.addr), vbuf,
        layoutObj->nbNodes,
        static_cast<int32_t>(charClass + static_cast<int>(offsetof(::manager::CharacterClass, collisionFinderCount))),
        static_cast<int32_t>(static_cast<std::uint32_t>(charClassObj->skeleton)), charClassObj->collisionRadius);
}

}  // extern "C"
