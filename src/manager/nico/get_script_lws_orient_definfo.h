#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of GetScriptLwsOrientDefinfo (PREVIEW MANAGER 0x4028AE90):
// UPGRADED: mods -- GetScriptLwsOrientDefinfo is hookable
inline int GetScriptLwsOrientDefinfo(int objPtr) {
    AOM_MOD_HOOK(GetScriptLwsOrientDefinfo, objPtr);
    if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(objPtr))->type !=
        ::kernel::kScriptLwsOrientDefObj)  // lbu v1,8(a0)
        return 0;
    return objPtr + 0x20;
}

}  // namespace manager
