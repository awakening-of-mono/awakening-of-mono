#pragma once

#include <cstdint>
#include "../memory/ps2_memory.h"

// threadIdToRecord: iosInitThreadSystem clears 0x400 bytes, one word per EE thread id.
inline std::int32_t* threadIdToRecord() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::threadIdToRecord);
}
