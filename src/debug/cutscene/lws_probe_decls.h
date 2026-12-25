#pragma once
#include <cstdint>

// Bodies: lws_probe.h (main.cpp TU only).
namespace aom::dbg {
#if AOM_DEBUG_TOOLS
void lwsP3SampleSlot(std::int32_t slotAddr, int slotIdx, const char* when);
void lwsP3Selftest();
bool lwsKeyframesResident(std::int32_t slotAddr);
#else
inline void lwsP3SampleSlot(std::int32_t, int, const char*) {}
inline void lwsP3Selftest() {}
inline bool lwsKeyframesResident(std::int32_t) {
    return false;
}
#endif
}  // namespace aom::dbg
