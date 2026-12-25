// Exact port of SetGeometryPointerGlobalState (PREVIEW MANAGER 0x402ac800) — removed case-only duplicate

// Exact port of SetGeometryPointerGlobalStatePointer (PREVIEW MANAGER 0x402ac878):
// UPGRADED: mods -- SetGeometryPointerGlobalStatePointer is hookable
inline void SetGeometryPointerGlobalStatePointer(::manager::GeometryPointer* geoPtr, uint32_t nodeId, uint32_t boneId,
                                                 uint32_t* rotVec, uint32_t* posVec) {
    AOM_MOD_HOOK(SetGeometryPointerGlobalStatePointer, geoPtr, nodeId, boneId, rotVec, posVec);
    geoPtr->object = static_cast<std::int32_t>(nodeId);
    geoPtr->state = ::manager::kGeoPtrGlobalPointer;
    geoPtr->parentNodeId = static_cast<std::int32_t>(boneId);
    std::memcpy(geoPtr->position, rotVec, 16);
    std::memcpy(geoPtr->localOffset, posVec, 16);
}

// Exact port of SetGeometryPointerGlobalStatePosPointer (PREVIEW MANAGER 0x402ac8a0):
// UPGRADED: mods -- SetGeometryPointerGlobalStatePosPointer is hookable
inline void SetGeometryPointerGlobalStatePosPointer(::manager::GeometryPointer* geoPtr, uint32_t nodeId,
                                                    uint32_t boneId, uint32_t* posVec, uint32_t* rotVec) {
    AOM_MOD_HOOK(SetGeometryPointerGlobalStatePosPointer, geoPtr, nodeId, boneId, posVec, rotVec);
    geoPtr->object = static_cast<std::int32_t>(nodeId);
    geoPtr->state = ::manager::kGeoPtrGlobalPosPointer;
    geoPtr->parentNodeId = static_cast<std::int32_t>(boneId);
    std::memcpy(geoPtr->position, posVec, 16);
    std::memcpy(geoPtr->localOffset, rotVec, 16);
}

// Exact port of SetGeometryPointerNodePosStateGlobalRot (PREVIEW MANAGER 0x402ACB90):
// UPGRADED: mods -- SetGeometryPointerNodePosStateGlobalRot is hookable
inline void SetGeometryPointerNodePosStateGlobalRot(::manager::GeometryPointer* geoPtr, uint32_t nodeId,
                                                    uint32_t boneId, uint32_t* rotVec, uint32_t* posVec) {
    AOM_MOD_HOOK(SetGeometryPointerNodePosStateGlobalRot, geoPtr, nodeId, boneId, rotVec, posVec);
    geoPtr->object = static_cast<std::int32_t>(nodeId);
    geoPtr->state = ::manager::kGeoPtrNodePosGlobalRot;
    geoPtr->parentNodeId = static_cast<std::int32_t>(boneId);
    std::memcpy(geoPtr->position, rotVec, 16);
    std::memcpy(geoPtr->localOffset, posVec, 16);
}
