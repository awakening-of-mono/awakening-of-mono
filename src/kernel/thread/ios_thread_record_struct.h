#pragma once

#include <cstddef>
#include <cstdint>

// One of the 32 ios thread records iosInitThreadSystem lays out at stride 44; iosCreateThread hands out its
// address as the thread handle.
namespace kernel {

struct IosThreadRecord {
    std::int32_t serial;       // 0 while the record is free  // guess
    std::int32_t eeThreadId;   // guess
    std::int32_t threadParam;  // the ThreadParam block CreateThread takes  // guess
    std::int32_t reapHook;     // guess
    std::uint8_t pad10[0x4];
    std::int32_t priority;  // the ios-level priority, not the EE one  // guess
    std::int32_t flags;     // bit 0: the stack came from iosMallocAlign  // guess
    std::int32_t prev;      // guess
    std::int32_t next;      // guess
    std::uint8_t pad24[0x4];
    std::int32_t sendWaitNext;  // the next record in a message queue's send-wait list  // guess
};
static_assert(offsetof(IosThreadRecord, serial) == 0x0);
static_assert(offsetof(IosThreadRecord, eeThreadId) == 0x4);
static_assert(offsetof(IosThreadRecord, threadParam) == 0x8);
static_assert(offsetof(IosThreadRecord, reapHook) == 0xC);
static_assert(offsetof(IosThreadRecord, priority) == 0x14);
static_assert(offsetof(IosThreadRecord, flags) == 0x18);
static_assert(offsetof(IosThreadRecord, prev) == 0x1C);
static_assert(offsetof(IosThreadRecord, next) == 0x20);
static_assert(offsetof(IosThreadRecord, sendWaitNext) == 0x28);
static_assert(sizeof(IosThreadRecord) == 0x2C);

}  // namespace kernel
