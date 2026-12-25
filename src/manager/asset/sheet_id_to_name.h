// Exact port of sheetFileRead (PREVIEW MANAGER 0x402D5EE8)
void sheetFileRead(uint32_t* handlePtr, uint64_t param2, int32_t bytesToRead);

// Exact port of sheetIdToName (PREVIEW MANAGER 0x402d7de0)
// UPGRADED: mods -- sheetIdToName is hookable
inline uint32_t sheetIdToName(int sheetId) {
    AOM_MOD_HOOK(sheetIdToName, sheetId);
    const uint32_t globalBase = reinterpret_cast<uint32_t&>(sheetRegistryTable());
    const uint32_t headerPtr =
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(globalBase + sheetId * 4));
    const uint32_t modDesc = static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<SheetTypeDescriptor>(static_cast<std::uint32_t>(headerPtr))->desc);
    return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(modDesc));
}

inline int GetCollisionFinderWorkSize(int numEntries);  // 0x402a4ae0

// Exact port of GetCalcNumObjWorkSize (RETAIL MANAGER 0x40246FA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242BB0 -- a 5th argument picks 378 or 298 bytes per motion (preview 315)
// UPGRADED: mods -- GetCalcNumObjWorkSize is hookable
inline int32_t GetCalcNumObjWorkSize(int32_t numBones, int32_t motionCount, int32_t ikCount, int32_t collParam,
                                     int32_t wideMotion) {
    AOM_MOD_HOOK(GetCalcNumObjWorkSize, numBones, motionCount, ikCount, collParam, wideMotion);
    int32_t size = numBones * 0x108 + 0x33;
    if (ikCount != 0) {
        size += ikCount * 8 + (numBones * 0x10 + 0x80) * ikCount + 0x66;
    }
    if (motionCount != 0) {
        size += motionCount * (wideMotion != 0 ? 378 : 298) + 0x33;  // 40246ff0 beq t0
    }
    size += 0x333;
    return size + GetCollisionFinderWorkSize(collParam);
}
