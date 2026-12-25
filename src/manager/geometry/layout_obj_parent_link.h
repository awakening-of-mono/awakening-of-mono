#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2lowp — low-RAM shadow
#include "layout_class_struct.h"
#include "../particle/particle_effect_struct.h"

namespace manager {

// Exact port of SetLayoutObjSubDispFunc (PREVIEW MANAGER 0x4026F538):
// UPGRADED: mods -- SetLayoutObjSubDispFunc is hookable
inline void SetLayoutObjSubDispFunc(int32_t obj, void* func, void* param) {
    AOM_MOD_HOOK(SetLayoutObjSubDispFunc, obj, func, param);
    // 400bf54c-400bf5c0: inlined GetLayoutClass dispatch; there is NO null test on obj.
    ::manager::LayoutClass* const base = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (base == 0)
        return;  // 400bf5c4 beql
    const int32_t ptr = static_cast<int32_t>(base->sortObj);
    // HOST EQUIVALENT, reason: the binary has no null test on ptr, so ptr == 0 writes PS2
    // addresses 0xE4 / 0xD4 — inside Windows' reserved [0,0x10000) window. Route the stores
    // through the low-RAM shadow instead of faulting.
    const uint32_t pa = static_cast<uint32_t>(ptr);
    ::manager::GeoDispClass* const disp = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(pa);
    disp->preDispArg = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));  // 400bf5d0
    disp->preDispFunc = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(func));  // 400bf5d4
}

// Exact port of ParentLayoutObj (RETAIL MANAGER 0x40277408)
// UPGRADED: mods -- ParentLayoutObj is hookable
inline int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr) {
    AOM_MOD_HOOK(ParentLayoutObj, childObj, parentGeoPtr);
    ::manager::LayoutClass* layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childObj)))));
    float parentQuat[4];
    GetGeometryPointerQuaternion(parentQuat, parentGeoPtr);
    kernel::DivQuaternion(
        &layoutClass->parentLocalQuat[0],
        reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<int32_t>(layoutClass->quatPtr.addr))),
        parentQuat);

    int32_t parentObj = GetGeometryPointerObject(parentGeoPtr);
    int32_t oldParentObj = GetGeometryPointerObject(&layoutClass->geometryPointer);
    CopyGeometryPointer(&layoutClass->geometryPointer, parentGeoPtr);

    if (layoutClass->hasGeometryPointer == 0) {
        layoutClass->hasGeometryPointer = 1;
    } else {
        if (oldParentObj == parentObj)
            return 0;
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass->parentLink)));
    }

    if (parentObj != 0) {
        AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                              reinterpret_cast<uint8_t*>(
                                  GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)))) +
                              offsetof(::manager::LayoutClass, childLinks))),
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass->parentLink)));
    }
    return 0;
}

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
