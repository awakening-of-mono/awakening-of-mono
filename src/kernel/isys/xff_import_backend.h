#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_set>

#include "strhash_resolve.h"       // kernel::xff2sym (gSymbolHash model)
#include "../memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr (low-RAM shadow)

namespace kernel {
namespace xff_import {

// EE-window 32-bit accessors; sub-64KB routes through the low-RAM shadow.
static inline uint32_t rd32(uint32_t addr) {
    return *::kernel::ps2mem::ps2ptr<uint32_t>(addr);
}
static inline void wr32(uint32_t addr, uint32_t val) {
    *::kernel::ps2mem::ps2ptr<uint32_t>(addr) = val;
}

static inline uint32_t resolveImport(const char* name) {
    uint32_t addr = 0;
    if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), addr))
        return addr;
    static std::unordered_set<std::string> s_reported;
    if (!s_reported.insert(name).second)
        return 0;
    std::fprintf(stderr,
                 "[player-start-re] import '%s' UNRESOLVED (script-support module "
                 "not streamed?) — null route\n",
                 name);
    return 0;
}

// importedRecordField — *( *(export) + fieldOff ): the double-deref a resolved
// DATA import performs (lw defPtr,0(export); lw field,off(defPtr)). Use
// rd32(resolveImport(name)) instead where the binary does ONE deref.
static inline uint32_t importedRecordField(const char* name, uint32_t fieldOff) {
    uint32_t exportAddr = resolveImport(name);
    if (exportAddr == 0)
        return 0;
    uint32_t defPtr = rd32(exportAddr);
    if (defPtr == 0)
        return 0;
    return rd32(defPtr + fieldOff);
}

}
}  // namespace kernel::xff_import
