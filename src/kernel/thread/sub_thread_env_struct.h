#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// The sub-thread execution environment at object +0x20 (object kinds 6, 9, 11-14, 22, 29, 33).
struct IsysSubThreadEnv {
    std::uint32_t resumePc;  // guess
    std::uint32_t entry;     // guess
    std::uint8_t pad08[0x4];
    std::uint32_t stackBase;  // guess
    std::uint32_t stackTop;   // guess
    std::uint32_t stackSize;  // guess
    std::uint32_t ownsStack;  // isysDeleteSubThread frees stackBase when set  // guess
    std::uint32_t finished;   // isysWakeupSubThread returns 1 without waking when set  // guess
};
static_assert(offsetof(IsysSubThreadEnv, resumePc) == 0x00);
static_assert(offsetof(IsysSubThreadEnv, entry) == 0x04);
static_assert(offsetof(IsysSubThreadEnv, stackBase) == 0x0C);
static_assert(offsetof(IsysSubThreadEnv, stackTop) == 0x10);
static_assert(offsetof(IsysSubThreadEnv, stackSize) == 0x14);
static_assert(offsetof(IsysSubThreadEnv, ownsStack) == 0x18);
static_assert(offsetof(IsysSubThreadEnv, finished) == 0x1C);

}  // namespace kernel
