#pragma once

#include "../small_manager_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../gex_init_wall_func.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr (page-0 shadow)

// Exact port of getSmallAnimalTypeField (RETAIL GAMECORE 0x401B5F78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A2018 -- small animal type entries 0x30 -> 0x34
// UPGRADED: mods -- getSmallAnimalTypeField is hookable
inline uint8_t* getSmallAnimalTypeField(uint8_t* param) {
    AOM_MOD_HOOK(getSmallAnimalTypeField, param);
    int32_t hasExtra = reinterpret_cast<const ::gamecore::SmallManagerNode*>(param)->tailsFlagSet;

    const uint32_t tableBase = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                   ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                   ->dataAdrs;

    int16_t typeIndex =
        reinterpret_cast<const ::gamecore::SmallManagerNode*>(param)->point20.animalType;  // lh -- SIGNED

    int32_t offset = typeIndex * 0x34;

    // The binary has NO tableBase==0 test here, so none is invented; ps2ptr keeps the
    // unlinked-import case (tableBase==0) on the zero shadow instead of faulting.
    int32_t fieldOffset = hasExtra ? 8 : 4;

    return ::kernel::ps2mem::ps2ptr<uint8_t>(tableBase + static_cast<uint32_t>(offset + fieldOffset));
}
