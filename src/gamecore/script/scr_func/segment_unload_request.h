#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"

namespace gamecore {

// Exact port of SCRFuncSegmentUnloadRequest (RETAIL GAMECORE 0x40219AD0)
// UPGRADED: mods -- SCRFuncSegmentUnloadRequest is hookable
inline void SCRFuncSegmentUnloadRequest(void* stageStrPtr) {
    AOM_MOD_HOOK(SCRFuncSegmentUnloadRequest, stageStrPtr);
    uint16_t alreadyRequested =
        stagemanager_checkstageAlreadyLoadRequestedByStrptr(reinterpret_cast<const uint32_t*>(stageStrPtr));
    if (alreadyRequested != 0) {
        stagemanager_unloadstageByStrptr(reinterpret_cast<const uint32_t*>(stageStrPtr));
    }
}

}  // namespace gamecore
