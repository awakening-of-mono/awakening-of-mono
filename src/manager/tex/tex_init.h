#pragma once

#include "../camera/camera_context_struct.h"
#include "nto_header_struct.h"
#include <cstdint>

#include "../../kernel/isys/isys_backend.h"  // kernel::isysInitGroup        (KERNEL 0x40019bd8)
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign       (KERNEL 0x40003848)
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/math/ios_math.h"  // kernel::iosGetATan2fExact    (KERNEL 0x40011480)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../camera/camera_context.h"  // manager::CameraContext

constexpr uintptr_t kTexSlotCountCell = cell::manager::texSlotCountCell;    // .bss+0x166c
constexpr uintptr_t kTexSlotArrayACell = cell::manager::texSlotArrayACell;  // .bss+0x1664
constexpr uintptr_t kTexSlotArrayBCell = cell::manager::texSlotArrayBCell;  // .bss+0x1668
extern "C" float texLodScale;       // 0x4030fd50  (`swc1 f0,-688(v1)` @0x4022c294)
extern "C" float texLodScaleCoeff;  // 0x4030fd4c  (`lwc1 f1,-692(v0)` @0x4022c28c)
extern "C" int32_t texObjListHead;  // 0x4030fd54  — texture-object list head
extern "C" int32_t texInitDone;     // 0x4030fd48  — "texture system ready" flag

// Palette/texture animation tables read by updateTexturePaletteAnimation
// (0x4022b950).
extern "C" int32_t texClutEntryCount[64];   // Palette/texture animation table
extern "C" uint8_t texCsm1IndexTable[256];  // Palette index remap table

namespace manager {

CameraContext* iosgluGetCameraContext();  // 0x40213570
void vramReset();                         // 0x4022d548
void updateTexturePaletteAnimation(float deltaTime, int32_t texObj);

// Exact port of texInit (RETAIL MANAGER 0x4022FA18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022C1D8 -- the LOD scale is the camera context's +0xC over 500
// UPGRADED: mods -- texInit is hookable
inline void texInit(int32_t layerCount) {
    AOM_MOD_HOOK(texInit, layerCount);
    // Bound as REFERENCES into the 1:1 window -- one PS2 cell, one host storage.  See the
    // reloc table at the head of this file.
    int32_t& slotCount = *reinterpret_cast<int32_t*>(kTexSlotCountCell);    // .bss+0x166c
    int32_t& slotArrayA = *reinterpret_cast<int32_t*>(kTexSlotArrayACell);  // .bss+0x1664
    int32_t& slotArrayB = *reinterpret_cast<int32_t*>(kTexSlotArrayBCell);  // .bss+0x1668

    // 0x4022c1e4/0x4022c1ec: s1 = &.bss[0x166c]; sw a0,0(s1)
    slotCount = layerCount;

    ::kernel::isysInitGroup(static_cast<std::int32_t>(cell::manager::texModuleGroup));

    slotArrayA = static_cast<int32_t>(
        reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, slotCount << 2, 0x10)));
    slotArrayB = static_cast<int32_t>(
        reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, slotCount << 2, 0x10)));

    CameraContext* ctx = iosgluGetCameraContext();
    if (ctx != nullptr) {
        // 4022fa98..fab4: RETAIL .bss 0x4031F720; the host keeps the cell in texLodScale.
        texLodScale = ::vu0::ps2_div(ctx->distFromEyeToScreen, 500.0f);
    }

    // 0x4022c29c..0x4022c2e0: zero both slot arrays, iRam0000166c entries each.
    if (0 < slotCount) {
        int32_t slotIndex = 0;
        do {
            int32_t slotOfs = slotIndex * 4;
            slotIndex = slotIndex + 1;
            uint32_t* slotA = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotOfs + slotArrayA));
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotOfs + slotArrayB)) = 0;
            *slotA = 0;
        } while (slotIndex < slotCount);
    }

    vramReset();  // 0x4022c2e4

    // 0x4022c2ec..0x4022c324: walk the texture-object list at texObjListHead,
    // zeroing +0x10/+0x14/+0x18/+0x1c of *(*(*(node+4)+0x28)+0x20)+0xc.
    // The back edge is a BNEL (0x54a0fff7) whose delay slot reloads *(node+4).
    if (texObjListHead != 0) {
        int32_t node = texObjListHead;
        int32_t entry = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->clutRecord);
        while (true) {
            int32_t texObj = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexClutRecord>(static_cast<std::uint32_t>(entry))->texObject);
            int32_t res = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(texObj))->ntoHeader);
            int32_t regs = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(static_cast<std::uint32_t>(res))->clutRecord);
            ::manager::TexClutRecord* const regsRec =
                ::kernel::ps2mem::ps2ptr<::manager::TexClutRecord>(static_cast<std::uint32_t>(regs));
            regsRec->texVram = 0;
            regsRec->regPacket[1] = 0;
            regsRec->regPacket[0] = 0;
            regsRec->clutVram = 0;
            node = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->next);
            if (node == 0)
                break;
            entry = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->clutRecord);
        }
    }

    texInitDone = 1;  // 0x4022c334/0x4022c344
}

// Exact port of texReset (RETAIL MANAGER 0x40230570)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022CC60 -- the LOD scale is the camera context's +0xC over 500
// UPGRADED: mods -- texReset is hookable
inline void texReset(int32_t animatePalettes, float deltaTime) {
    AOM_MOD_HOOK(texReset, animatePalettes, deltaTime);
    // Same three cells as texInit, bound as REFERENCES into the 1:1 window.
    int32_t& slotCount = *reinterpret_cast<int32_t*>(kTexSlotCountCell);    // .bss+0x166c
    int32_t& slotArrayA = *reinterpret_cast<int32_t*>(kTexSlotArrayACell);  // .bss+0x1664
    int32_t& slotArrayB = *reinterpret_cast<int32_t*>(kTexSlotArrayBCell);  // .bss+0x1668

    CameraContext* ctx = iosgluGetCameraContext();
    if (ctx != nullptr) {
        // RETAIL .bss 0x4031F720; the host keeps the cell in texLodScale.
        texLodScale = ::vu0::ps2_div(ctx->distFromEyeToScreen, 500.0f);
    }

    // 0x4022ccc8..0x4022cd18: zero both slot arrays.
    if (0 < slotCount) {
        int32_t slotIdx = 0;
        do {
            int32_t slotOfs = slotIdx * 4;
            slotIdx = slotIdx + 1;
            uint32_t* slotA = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotOfs + slotArrayA));
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slotOfs + slotArrayB)) = 0;
            *slotA = 0;
        } while (slotIdx < slotCount);
    }

    vramReset();  // 0x4022cd1c

    if (texObjListHead != 0) {
        int32_t node = texObjListHead;
        int32_t entry = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->clutRecord);
        while (true) {
            int32_t texObj = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexClutRecord>(static_cast<std::uint32_t>(entry))
                    ->texObject);  // = a0
            int32_t res = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(texObj))->ntoHeader);
            int32_t regs = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(static_cast<std::uint32_t>(res))->clutRecord);
            ::manager::TexClutRecord* const regsRec =
                ::kernel::ps2mem::ps2ptr<::manager::TexClutRecord>(static_cast<std::uint32_t>(regs));
            regsRec->texVram = 0;
            regsRec->regPacket[1] = 0;
            regsRec->regPacket[0] = 0;
            regsRec->clutVram = 0;
            if (animatePalettes != 0) {
                updateTexturePaletteAnimation(deltaTime, texObj);
            }
            node = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->next);
            if (node == 0)
                break;
            entry = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexListNode>(static_cast<std::uint32_t>(node))->clutRecord);
        }
    }
}

}  // namespace manager

#include "../animation/animation.h"
// === end transitional wrapper ===
