#pragma once

// Exact port of allocAndReadSheetFile (PREVIEW MANAGER 0x402BBEC0)
// Name invented: not in the binary
// UPGRADED: mods -- allocAndReadSheetFile is hookable
//   Allocates buffer via malloc_from_root_partition, then reads data into it via sheetFileRead.
//   Returns allocated buffer pointer.
inline void* allocAndReadSheetFile(uint32_t* handlePtr, int32_t size) {
    AOM_MOD_HOOK(allocAndReadSheetFile, handlePtr, size);
    void* buffer = malloc_from_root_partition(size);
    sheetFileRead(handlePtr, reinterpret_cast<uint64_t>(buffer), size);
    return buffer;
}
