#pragma once

#include <cstddef>
#include <cstdint>

// An ios message queue: iosCreateMsgQueue clears 28 bytes and sets buffer / capacity; iosSendMsg and
// iosRecvMsg run the ring and the two wait lists (IosThreadRecord chains).
namespace kernel {

struct IosMsgQueue {
    std::int32_t buffer;      // 8-byte message slots  // guess
    std::int32_t capacity;    // guess
    std::int32_t count;       // guess
    std::int32_t writeIndex;  // guess
    std::uint8_t pad10[0x4];
    std::int32_t recvWait;  // guess
    std::int32_t sendWait;  // guess
};
static_assert(offsetof(IosMsgQueue, buffer) == 0x0);
static_assert(offsetof(IosMsgQueue, capacity) == 0x4);
static_assert(offsetof(IosMsgQueue, count) == 0x8);
static_assert(offsetof(IosMsgQueue, writeIndex) == 0xC);
static_assert(offsetof(IosMsgQueue, recvWait) == 0x14);
static_assert(offsetof(IosMsgQueue, sendWait) == 0x18);
static_assert(sizeof(IosMsgQueue) == 0x1C);

}  // namespace kernel
