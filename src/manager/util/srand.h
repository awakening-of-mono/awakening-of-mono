#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

namespace manager {

// _rand_next of the newlib reent struct that _impure_ptr points at (*_impure_ptr + 0xA8). The boot
// ELF's data is not in the host image, so this host cell stands for it; srand and rand both use it.
inline std::uint64_t impureRandNext = 1;

// Exact port of srand (RETAIL MANAGER 0x402F3650)
// UPGRADED: mods -- srand is hookable
inline void srand(std::uint32_t seed) {
    AOM_MOD_HOOK(srand, seed);
    impureRandNext = static_cast<std::uint64_t>(seed);
}

}  // namespace manager
