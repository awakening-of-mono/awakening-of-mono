#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of SetVIF1MarkCallbackFunc (PREVIEW MANAGER 0x40272D58)
// UPGRADED: mods -- SetVIF1MarkCallbackFunc is hookable
// a0 is overwritten before any read; the tail `j iosSetSyncNoReturnFunc` returns its v0.
inline int32_t SetVIF1MarkCallbackFunc() {
    AOM_MOD_HOOK(SetVIF1MarkCallbackFunc);
    return ::kernel::iosSetSyncNoReturnFunc(::kernel::ps2mem::ps2ptr<void>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::vif1MarkCallbackNop)));
}

}  // namespace manager
