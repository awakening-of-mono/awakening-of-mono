#pragma once

#include <cstdint>

// Canonical real bodies declared by their exact in-tree signature so the mangled
// names match.
namespace kernel {
// debug recovery-point trampoline (the copied body's degenerate-entry path); the true
// form is variadic (kernel_decls.h).
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace manager {

void unpackPositionData(float* outVec, std::int32_t compType, float* data, std::int32_t frame);
// the MANAGER null-object sentinel (link_globals.cpp) — used by the copied node-count walk.
extern int DldSysUndefSymbol;

}  // namespace manager
