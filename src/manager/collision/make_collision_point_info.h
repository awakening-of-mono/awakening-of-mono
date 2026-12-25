// Exact port of MakeCollisionPointGlobalInfo (PREVIEW MANAGER 0x402A41A0):
// UPGRADED: mods -- MakeCollisionPointGlobalInfo is hookable
inline void MakeCollisionPointGlobalInfo(uint8_t* colPoint, uint32_t* posVec) {
    AOM_MOD_HOOK(MakeCollisionPointGlobalInfo, colPoint, posVec);
    ::manager::CollisionPoint* const point = reinterpret_cast<::manager::CollisionPoint*>(colPoint);
    point->geometryPointer00.state = 0;
    std::memcpy(point->hitPoint, posVec, 16);  // vec4 copy
}

// Exact port of MakeGeometryPointerCollisionEdgeInfo (PREVIEW MANAGER 0x402A2D60):
// UPGRADED: mods -- MakeGeometryPointerCollisionEdgeInfo is hookable
//   UNRECOVERABLE: t arrives in the FP pool (swc1 f12) while geoPtr/edgeData/param4
//   are GPRs, so PS2 EABI cannot order the int and float arguments relative to each other.
//   The declaration below keeps the existing order.
//   Sets geometry pointer for collision edge. Mode=4.
inline void MakeGeometryPointerCollisionEdgeInfo(float t, ::manager::GeometryPointer* geoPtr, uint32_t* edgeData,
                                                 uint32_t param4) {
    AOM_MOD_HOOK(MakeGeometryPointerCollisionEdgeInfo, t, geoPtr, edgeData, param4);
    geoPtr->edge[0] = static_cast<std::int32_t>(edgeData[0]);
    geoPtr->edge[1] = static_cast<std::int32_t>(edgeData[1]);
    uint32_t val2 = edgeData[2];
    geoPtr->state = ::manager::kGeoPtrCollisionEdge;
    geoPtr->edge[2] = static_cast<std::int32_t>(val2);
    geoPtr->t = t;
    geoPtr->otherSide = static_cast<std::int32_t>(param4);
}

// Exact port of MakeCollisionEdgePointer (PREVIEW MANAGER 0x402a2c00):
// UPGRADED: mods -- MakeCollisionEdgePointer is hookable
inline void MakeCollisionEdgePointer(uint32_t* dest, uint32_t* src, uint32_t edgeParam) {
    AOM_MOD_HOOK(MakeCollisionEdgePointer, dest, src, edgeParam);
    dest[0] = src[0];
    uint32_t val1 = src[1];
    dest[2] = edgeParam;
    dest[1] = val1;
}

// Exact port of RelocateModifiedManager (PREVIEW MANAGER 0x402c11c8):
// UPGRADED: mods -- RelocateModifiedManager is hookable
inline int RelocateModifiedManager(::manager::ModifiedManager* mgr, int count, int bufferOffset) {
    AOM_MOD_HOOK(RelocateModifiedManager, mgr, count, bufferOffset);
    int byteWidth;
    if (count >= 0x10000) {
        byteWidth = 4;
    } else if (count >= 0x100) {
        byteWidth = 2;
    } else {
        byteWidth = 1;
    }
    if (count != 0) {
        mgr->entryIndices = bufferOffset;
        bufferOffset += (byteWidth * count + 0xf) & ~0xf;
        mgr->modifiedFlags = bufferOffset;
        bufferOffset += (count + 0xf) & ~0xf;
    }
    return bufferOffset;
}
