#pragma once

#include <cstdint>
#include "../../link/canonical_decls.h"  // ::manager::GetGeometryPointerObject / GetLayoutClass
#include "../geometry/layout_class_struct.h"

namespace manager {

// Exact port of getBootParent (PREVIEW MANAGER 0x402E1DA0)
// UPGRADED: mods -- getBootParent is hookable
inline int32_t getBootParent(int32_t geoPtr) {
    AOM_MOD_HOOK(getBootParent, geoPtr);
    int32_t result = 0;
    uint8_t* cur = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoPtr));
    while (true) {
        int32_t obj =
            ::manager::GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(cur));  // 40131db8
        if (obj == 0)
            return result;  // 40131dc4
        ::manager::LayoutClass* layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40131dcc
        if (layout == 0)
            return result;  // 40131dd4
        result = obj;       // 40131de4
        if (layout->hasGeometryPointer == 0)
            return obj;                                              // 40131ddc/e0
        cur = reinterpret_cast<uint8_t*>(&layout->geometryPointer);  // 40131dd8
    }
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
