#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of _SCRMallocAlign (PREVIEW GAMECORE 0x4013C388)
// 0x4013c394 `j 0x40003848`: a tail call of iosMallocAlign with a0..a2 untouched.
// UPGRADED: mods -- _SCRMallocAlign is hookable
void* _SCRMallocAlign(void* part, int size, int align) {
    AOM_MOD_HOOK(_SCRMallocAlign, part, size, align);
    return ::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(part))),
        static_cast<size_t>(static_cast<uint32_t>(size)), static_cast<size_t>(align));
}
}  // namespace gamecore
