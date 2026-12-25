#pragma once

#include <cstdint>
#include "../geometry/layout_class_struct.h"

namespace manager {

// Exact port of GetColMultiDepVtxInfoVertexNormal (PREVIEW MANAGER 0x402a3870):
// UPGRADED: mods -- GetColMultiDepVtxInfoVertexNormal is hookable
inline int32_t GetColMultiDepVtxInfoVertexNormal(int32_t layoutClassRaw, const int32_t* info) {
    AOM_MOD_HOOK(GetColMultiDepVtxInfoVertexNormal, layoutClassRaw, info);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClassRaw));
    if (info[0] != -1) {
        int32_t base = ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups;
        return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(info[0] * 0x60 + base + 0x2C)) +
               info[1] * 0x10;
    }
    return ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)
               ->multiDepVertexNormals.elements +
           info[1] * 0x10;
}

// Exact port of GetColMultiDepVtxInfoVertexNormalWork (PREVIEW MANAGER 0x402a38c0):
// UPGRADED: mods -- GetColMultiDepVtxInfoVertexNormalWork is hookable
inline void GetColMultiDepVtxInfoVertexNormalWork(int32_t* out, int32_t layoutClassRaw, const int32_t* info) {
    AOM_MOD_HOOK(GetColMultiDepVtxInfoVertexNormalWork, out, layoutClassRaw, info);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClassRaw));
    out[0] = info[1];
    if (info[0] != -1) {
        out[1] = ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)->groups +
                 info[0] * 0x60 + 0x18;
    } else {
        out[1] = static_cast<int32_t>(layoutClass->collisionWork) +
                 static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexNormals));
    }
}

}  // namespace manager

#include "clip_finder.h"
#include "../geometry/geometry_pointer.h"

#include "collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
// === end transitional wrapper ===
