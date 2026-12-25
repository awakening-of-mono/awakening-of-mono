#pragma once

#include <cstdint>

// ---- faithful descriptive bodies, forward-declared by their EXACT real ABI ----
// (defined in toxic headers — never #include'd here; forward-declare instead).
namespace manager {

void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);

void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);

std::int32_t AddTwoWayLinkNext(std::int32_t headAddr, std::int32_t nodeAddr);
std::int32_t DeleteTwoWayLink(std::int32_t nodeAddr);

int clipVectorPlaneVolume(float* outPoint, float* outNormal, const float* v0, const float* v1, const float* v2,
                          const float* v3, const float* v4, const float* v5);

}  // namespace manager
