#pragma once

#include <cstdint>
#include "../../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of GetGeometryPointerObject (PREVIEW MANAGER 0x402AC8C8)
// UPGRADED: mods -- GetGeometryPointerObject is hookable
// a0 may be 0 (loadObj type-96 pass 1) or a host-stack buffer, hence the pointer lane.
// The jump table at 0x40319440 sends type-1 values 5 and 6 to the return-0 arm.
inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerObject, geo);
    ::manager::GeometryPointer* const g =
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(reinterpret_cast<uintptr_t>(geo));
    const uint32_t sel = static_cast<uint32_t>(g->state - 1);
    if (sel >= 10u || sel == 5u || sel == 6u)
        return 0;
    return g->object;
}

}  // namespace manager
