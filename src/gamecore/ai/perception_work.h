#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "perception_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of createEyeWork (RETAIL GAMECORE 0x402225C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF8C0 -- script control work offsets
// UPGRADED: mods -- createEyeWork is hookable
inline void createEyeWork(uint64_t charaObj, uint32_t* eyeDefRef) {
    AOM_MOD_HOOK(createEyeWork, charaObj, eyeDefRef);
    using namespace vu0;

    ::gamecore::SCRDataCtrlWork* scrWork =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)));

    // Resolve handle to actual pointer
    uint32_t offset = (*eyeDefRef) & ::kernel::ps2mem::kBackRefOffsetMask;
    int basePtr = 0;
    if (offset != 0) {
        basePtr = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(eyeDefRef) - offset);
    }

    int dataPtr = 0;
    if (basePtr != 0) {
        extern int DldSysUndefSymbol;
        if (basePtr == DldSysUndefSymbol) {
            dataPtr = 0;
        } else {
            dataPtr =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(basePtr))->dataAdrs) +
                (((*eyeDefRef) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    (static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(basePtr))
                            ->type->recordSize));
        }
    }

    // Initialize eye work structure
    scrWork->eyeDef.addr = dataPtr;
    scrWork->eyeMode.addr = 0;
    reinterpret_cast<uint32_t&>(scrWork->eyeModeLapsedTime) = 0;

    // VF00 into the five quads (`sqc2 vf0`).
    vec4f vf00 = {0.0f, 0.0f, 0.0f, 1.0f};
    vec4f* vectors = reinterpret_cast<vec4f*>(&scrWork->eyeColorScale[0]);
    for (int i = 0; i < 5; i++) {
        vectors[i] = vf00;
    }
}

// Exact port of forceSetPerceptionWork (PREVIEW GAMECORE 0x40200AF0):
// UPGRADED: mods -- forceSetPerceptionWork is hookable
inline void forceSetPerceptionWork(void* selfObj, uint32_t* perceptionWords) {
    AOM_MOD_HOOK(forceSetPerceptionWork, selfObj, perceptionWords);
    if (perceptionWords[0x10] != 0) {
        // lc+0x134 is a 4-byte cell: 40200b00 / 40200b0c `lw v1,308(a0)`.
        uint32_t* geomPtr = &::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(perceptionWords[0x13])->posPtr.addr;
        uint32_t* posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(*geomPtr);

        // Copy first vec4 (positions 0-3)
        uint32_t posY = posCell[1];
        uint32_t posZ = posCell[2];
        uint32_t posW = posCell[3];
        perceptionWords[0] = posCell[0];
        perceptionWords[1] = posY;
        perceptionWords[2] = posZ;
        perceptionWords[3] = posW;

        // Copy second vec4 (positions 4-7)
        posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(*geomPtr);
        posY = posCell[1];
        posZ = posCell[2];
        posW = posCell[3];
        perceptionWords[4] = posCell[0];
        perceptionWords[5] = posY;
        perceptionWords[6] = posZ;
        perceptionWords[7] = posW;

        // Set height offset at position 8-10
        float lostSeconds = ::kernel::ps2mem::ps2ptr<SCRPerceptionParam>(perceptionWords[0x10])->lostTime;
        perceptionWords[8] = 0;
        perceptionWords[9] = 0;
        *reinterpret_cast<float*>(&perceptionWords[10]) = -lostSeconds;
    }
}

// Exact port of forceRenewLastPosPerceptionWork (PREVIEW GAMECORE 0x40200B38):
// UPGRADED: mods -- forceRenewLastPosPerceptionWork is hookable
inline void forceRenewLastPosPerceptionWork(uint64_t selfObj, uint32_t* perceptionWords) {
    AOM_MOD_HOOK(forceRenewLastPosPerceptionWork, selfObj, perceptionWords);
    // lc+0x134 is a 4-byte cell: 40200b3c / 40200b48 `lw v1,308(a0)`.
    uint32_t* geomPtr = &::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(perceptionWords[0x13])->posPtr.addr;
    uint32_t* posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(*geomPtr);

    // Copy first vec4 (positions 0-3)
    uint32_t posY = posCell[1];
    uint32_t posZ = posCell[2];
    uint32_t posW = posCell[3];
    perceptionWords[0] = posCell[0];
    perceptionWords[1] = posY;
    perceptionWords[2] = posZ;
    perceptionWords[3] = posW;

    // Copy second vec4 (positions 4-7)
    posCell = ::kernel::ps2mem::ps2ptr<uint32_t>(*geomPtr);  // Re-load pointer
    posY = posCell[1];
    posZ = posCell[2];
    posW = posCell[3];
    perceptionWords[4] = posCell[0];
    perceptionWords[5] = posY;
    perceptionWords[6] = posZ;
    perceptionWords[7] = posW;
}

// Exact port of setPerceptionParam (PREVIEW GAMECORE 0x40200A18):
// UPGRADED: mods -- setPerceptionParam is hookable
// UNRECOVERABLE: a1's signedness -- `sw` is a plain 32-bit store, which constrains the WIDTH
//   but not the sign, and the value is never compared or extended.  CHOICE: `uint32_t`, this
//   definition's existing spelling, with the DEFINITION as tie-breaker (the
//   getPathColiGroupByType precedent).  Both declarations said `int` and are converged to it in
//   the same pass -- leaving them would have left the two sides different entities still.
inline void setPerceptionParam(uint32_t* perceptionWork, uint32_t objectParam) {
    AOM_MOD_HOOK(setPerceptionParam, perceptionWork, objectParam);
    reinterpret_cast<PerceptionWork*>(perceptionWork)->param = objectParam;
}

}  // namespace gamecore
