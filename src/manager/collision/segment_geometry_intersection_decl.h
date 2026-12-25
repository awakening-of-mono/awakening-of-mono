#pragma once

#include <cstdint>
#include <cstring>

namespace manager {

uint64_t testSegmentGeometryIntersection(float margin, int32_t* outHit, int32_t* outPlane, const float* segStart,
                                         const float* segEnd, uint64_t surface);

}  // namespace manager
