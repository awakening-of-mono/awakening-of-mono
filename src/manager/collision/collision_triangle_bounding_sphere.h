#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                                 int t3);  // 0x40291798

namespace coll_clipdb_detail {

}  // namespace coll_clipdb_detail
}  // namespace manager
