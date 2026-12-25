#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "discharge_work_struct.h"
#include "fallen_leaf_data_struct.h"

namespace gamecore {

// Exact port of getFallenLeafSize (RETAIL GAMECORE 0x40153F58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014E5A0 -- 0x80-byte leaves after a 0x170 header (preview 0x90 / 0x110)
// UPGRADED: mods -- getFallenLeafSize is hookable
inline int getFallenLeafSize(const SpecialEffectDef* effectDef) {
    AOM_MOD_HOOK(getFallenLeafSize, effectDef);
    const ::kernel::ps2mem::BackRef<void>* link_ptr = &effectDef->groupRef;
    uint32_t val = link_ptr->word;
    uint32_t mask = val & ::kernel::ps2mem::kBackRefOffsetMask;

    int32_t groupSheet;
    if (mask == 0) {
        groupSheet = 0;
    } else {
        groupSheet = *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(link_ptr) - mask);
    }

    int32_t leafData;
    if (groupSheet == 0 || groupSheet == DldSysUndefSymbol) {
        leafData = 0;
    } else {
        const ::kernel::SheetHeader* const hdr =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(groupSheet));
        int32_t base = static_cast<int32_t>(hdr->dataAdrs);
        int32_t stride = static_cast<int32_t>(hdr->type->recordSize);
        int32_t index = (val >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        leafData = base + index * stride;
    }

    // Calculate leaf count
    int32_t leaf_count;
    if (effectDef->circleMode == 0) {
        leaf_count = effectDef->gridColumns * effectDef->gridRows;
    } else {
        leaf_count = effectDef->circleCount;
    }

    // Return total size
    return leaf_count * 0x80 + 0x170 +
           ::kernel::ps2mem::ps2ptr<FallenLeafData>(static_cast<uint32_t>(leafData))->blockCount * 0x40;
}

}  // namespace gamecore
