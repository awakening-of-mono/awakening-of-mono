#pragma once
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

// Collision-DB filter callback passed to ClipCollisionFinderCallBack below.
// Declared at GLOBAL scope (NOT inside a namespace) so &fn resolves to the
// single extern-C symbol without an ambiguous overload set.
extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

// MANAGER unnamed functions in 0x4025d000-0x4025dfff range

#include "../motion/motion_includes.h"
// === end transitional wrapper ===
