#pragma once

// The MSVC intrinsics and types the tree spells directly, for non-MSVC compilers. Reached through
// compat/intrin.h, which stands in for <intrin.h> off MSVC.
#ifndef _MSC_VER

// The R5900 `break` traps: SIGTRAP, as __debugbreak raises a breakpoint exception on Windows.
#define __debugbreak() __builtin_debugtrap()

using __int64 = long long;

#endif
