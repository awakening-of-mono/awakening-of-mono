#pragma once
#include "../kernel_decls.h"

namespace kernel {

inline uint32_t isysCreateModuleObjFromFile(uint8_t* src, int32_t size, int32_t partition);
static_assert(sizeof(&::kernel::isysCreateModuleObjFromFile) > 0, "loadtest: fwd decl must be ::kernel");

// Exact port of loadtest (PREVIEW KERNEL 0x4000A890)
// UPGRADED: mods -- loadtest is hookable
inline uint32_t loadtest(const char* name, int32_t partition) {
    AOM_MOD_HOOK(loadtest, name, partition);
    const int32_t size = iosLoaderGetFileSizeName(name);  // 4000a8a4 (delay: stash name in s1)

    uint32_t result = 0;                                          // 4000a8bc, delay slot, always runs
    if (size >= 0) {                                              // 4000a8b8 bltz -> 4000a8cc
        result = isysCreateModuleObjFromFile(                     // 4000a8c0
            reinterpret_cast<uint8_t*>(const_cast<char*>(name)),  // 4000a8b0 a0 = s1
            size,                                                 // 4000a8ac a1 = v0
            partition);                                           // 4000a8b4 a2 = s0
    }  // 4000a8c8 v1 = v0
    return result;  // 4000a8d0 v0 = v1
}

}  // namespace kernel
