int32_t GetSizeOfModifiedManagerWork(int32_t count);

// Exact port of collWorkSizeCalc (PREVIEW MANAGER 0x4029B1E0)
// Name invented: not in the binary
// UPGRADED: mods -- collWorkSizeCalc is hookable

inline int32_t collWorkSizeCalc(int32_t params) {
    AOM_MOD_HOOK(collWorkSizeCalc, params);
    int32_t groupCount =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(params))->groupCount;

    // Base size: groupCount * 96 + 144
    int32_t total = groupCount * 96 + 144;

    // Process each group if groupCount > 0
    if (groupCount > 0) {
        const ::manager::CollisionDbGroup* const arrayBase =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbGroup>(static_cast<std::uint32_t>(static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(params))
                    ->groups.addr)));

        for (int32_t i = 0; i < groupCount; i++) {
            const ::manager::CollisionDbGroup* const entry = &arrayBase[i];
            int32_t vertCount = entry->vertexCount;
            int32_t surfCount = entry->surfaceCount;

            // Add size for vertex arrays (called twice, each adds result + count*16)
            int32_t vertSize = GetSizeOfModifiedManagerWork(vertCount);
            total += vertSize * 2 + vertCount * 32;

            // Add size for surface arrays (called twice, each adds result + count*16)
            int32_t surfSize = GetSizeOfModifiedManagerWork(surfCount);
            total += surfSize * 2 + surfCount * 32;
        }
    }

    // Add shared array sizes (each called twice, adds result + count*16 per call)
    int32_t sharedA =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(params))->multiDepVertexCount;
    int32_t sharedB = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(params))
                          ->multiDepSurfaceCount;

    int32_t sharedASize = GetSizeOfModifiedManagerWork(sharedA);
    total += sharedASize * 2 + sharedA * 32;

    int32_t sharedBSize = GetSizeOfModifiedManagerWork(sharedB);
    total += sharedBSize * 2 + sharedB * 32;

    return total;
}
