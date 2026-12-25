#pragma once
#include "seamless_stage_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../ai/small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

uint8_t* getSmallAnimalTypeField(uint8_t* param);

namespace gamecore {

inline void stagemanager_unloadstageByStrptr_nowait_norefcount(const uint32_t* stageStrPtr);

// unloadObj (0x40119868): gamecore/stage/stage_layout_geometry_pointer.h.
void unloadObj(int objHandle);

float averagePackedInt16Values(uintptr_t sequenceData, int32_t* countOut);

// Exact port of unloadSingleStageSlot (RETAIL GAMECORE 0x401B3DE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1EF0 -- the type entry's +0x30 counts the nodes holding its stage
// UPGRADED: mods -- unloadSingleStageSlot is hookable
inline void unloadSingleStageSlot(uintptr_t slotNode) {
    AOM_MOD_HOOK(unloadSingleStageSlot, slotNode);
    int32_t* slot = reinterpret_cast<int32_t*>(slotNode);
    if (slot[1] != 0) {
        unloadObj(static_cast<int>(slot[1]));
    }
    if (slot[0] != 0) {
        unloadObj(static_cast<int>(slot[0]));
    }
    if (slot[2] == 0) {
        return;
    }
    const uintptr_t table = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                ->dataAdrs;
    const int32_t type = reinterpret_cast<const ::gamecore::SmallManagerNode*>(slotNode)->point20.animalType;
    int32_t* const loadCount = &reinterpret_cast<::gamecore::SmallAnimalType*>(table)[type].loadCount;
    *loadCount = *loadCount - 1;
    if (*loadCount != 0) {
        return;
    }
    stagemanager_unloadstageByStrptr_nowait_norefcount(
        reinterpret_cast<const uint32_t*>(::getSmallAnimalTypeField(reinterpret_cast<uint8_t*>(slot))));
}

// Exact port of unloadAllStageSlots (RETAIL GAMECORE 0x401B5E30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A1E48 -- each node goes through unloadSingleStageSlot
// UPGRADED: mods -- unloadAllStageSlots is hookable
inline void unloadAllStageSlots(uintptr_t smallManager) {
    AOM_MOD_HOOK(unloadAllStageSlots, smallManager);
    uintptr_t node = smallManager + 0x250;
    for (int32_t count = 0x13; count >= 0; --count) {
        unloadSingleStageSlot(node);
        node += 0x60;
    }
}

}  // namespace gamecore
