#pragma once

// Exact port of GetGeometryPointerObjectParentNodeId (PREVIEW MANAGER 0x402ac908):
// UPGRADED: mods -- GetGeometryPointerObjectParentNodeId is hookable
//   Motion field accessor with type guard. Returns field at +4 if type at +0x30 is 1, else -1.
inline int32_t GetGeometryPointerObjectParentNodeId(::manager::GeometryPointer* geoPtr) {
    AOM_MOD_HOOK(GetGeometryPointerObjectParentNodeId, geoPtr);
    if (geoPtr->state == ::manager::kGeoPtrObjectNode) {
        return geoPtr->parentNodeId;
    }
    return -1;  // 0xffffffff
}
