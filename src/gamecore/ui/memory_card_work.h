#pragma once
#include <cstddef>
#include <cstdint>
#include "memory_card_work_struct.h"

namespace gamecore {

inline MemoryCardWork& g_mcWork =
    *::kernel::ps2mem::ps2ptr<MemoryCardWork>(static_cast<std::uint32_t>(cell::gamecore::mcWork));

}  // namespace gamecore
