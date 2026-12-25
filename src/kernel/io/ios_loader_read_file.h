#pragma once

#include <cstdint>

namespace kernel {

// Forward declarations for file I/O functions (defined in file_backend.h)
inline int32_t iosLoaderFOpen(const char* filename);
inline int32_t iosLoaderFRead(int32_t handle, void* buffer, int32_t size);
inline void iosLoaderFClose(int32_t handle);

// Exact port of iosLoaderReadFile (PREVIEW KERNEL 0x4000A2D8)
// Name invented: not in the binary
// UPGRADED: mods -- iosLoaderReadFile is hookable
//   Opens file, reads 'size' bytes into 'buffer', then closes file.
//   This is a simpler variant of iosFileRead (0x4000AA40) that takes size as parameter
//   instead of reading the entire file.
inline void iosLoaderReadFile(void* buffer, const char* filename, int32_t size) {
    AOM_MOD_HOOK(iosLoaderReadFile, buffer, filename, size);
    int32_t handle = iosLoaderFOpen(filename);

    iosLoaderFRead(handle, buffer, size);

    iosLoaderFClose(handle);
}

}  // namespace kernel
