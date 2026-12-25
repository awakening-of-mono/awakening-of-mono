#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "pad_manager_channel_struct.h"

namespace manager {
// padManagerData: preview MANAGER .data 0x403111F0 (reloc @0x4011465C/60 = sect6 + 0x7770).
// UPGRADED: coop -- in player 2's context (or on a thread player 2's pad drives) the base is port 1's block,
// so channel 0 reads pad 2. The PS2 array holds kLocalPlayers blocks: a remote slot's thread reads an idle host block
static inline PadManagerChannel* padManagerData() {
    namespace coop = ::kernel::platform::coop;
    const int p = coop::padBlockPlayer();
    if (p >= coop::kLocalPlayers) {
        static const std::uintptr_t s_idle = [] {
            const std::uintptr_t at = ::kernel::ps2mem::createPartition(coop::kPadBlockStride, 0x10);
            std::memset(reinterpret_cast<void*>(at), 0, coop::kPadBlockStride);
            return at;
        }();
        return reinterpret_cast<PadManagerChannel*>(s_idle);
    }
    return reinterpret_cast<PadManagerChannel*>(
        static_cast<uintptr_t>(cell::manager::padManagerData + static_cast<uint32_t>(p) * coop::kPadBlockStride));
}
}  // namespace manager
