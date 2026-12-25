#pragma once

#include <cstdint>

namespace manager {

#include <cstdio>

// Exact port of fixedStringPrintfWrapper (PREVIEW MANAGER 0x402EB9D8)
// Name invented: not in the binary
// UPGRADED: mods -- fixedStringPrintfWrapper is hookable
inline void fixedStringPrintfWrapper(void* param) {
    AOM_MOD_HOOK(fixedStringPrintfWrapper, param);
    std::fprintf(stderr, "[MPEG ERROR]%s\n", reinterpret_cast<const char*>(param));
}

}  // namespace manager
