#pragma once

#include "../kernel_decls.h"
#include "ios_msg_queue_struct.h"
#include <intrin.h>

namespace kernel {

// Exact port of iosCreateMsgQueue (PREVIEW KERNEL 0x40004AD0).  PORTED 2026-09-01 (KERNEL skip second
// UPGRADED: mods -- iosCreateMsgQueue is hookable
inline void iosCreateMsgQueue(int32_t queue, int32_t buffer, int32_t capacity) {
    AOM_MOD_HOOK(iosCreateMsgQueue, queue, buffer, capacity);
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(queue)), 0,
                28);                    // 40004af4 'memset'(a0,0,28)
    if (buffer != 0 && capacity > 0) {  // 40004afc beql / 40004b04 blezl
        std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(buffer)), 0,
                    static_cast<size_t>(capacity) * 8u);  // 40004b14 'memset'(a1,0,n*8)
    }
    ::kernel::ps2mem::ps2ptr<IosMsgQueue>(static_cast<uint32_t>(queue))->capacity = capacity;  // sw s0,4(s2)
    ::kernel::ps2mem::ps2ptr<IosMsgQueue>(static_cast<uint32_t>(queue))->buffer = buffer;      // sw s1,0(s2)
}

}  // namespace kernel
