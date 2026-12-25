#pragma once

namespace manager {

// Exact port of unloadCdNfbFile (PREVIEW MANAGER 0x4027F560)
// UPGRADED: mods -- unloadCdNfbFile is hookable
inline void unloadCdNfbFile(int32_t unused_a0, int32_t unused_a1, void* buffer) {
    AOM_MOD_HOOK(unloadCdNfbFile, unused_a0, unused_a1, buffer);
    if (buffer != nullptr) {        // 400CF568 beq a2,zero
        ::kernel::iosFree(buffer);  // 400CF574 j 0x40003b38
    }
}

}  // namespace manager
