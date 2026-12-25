#pragma once

// Exact port of malloc_from_root_partition (PREVIEW MANAGER 0x40207ac8):
// UPGRADED: mods -- malloc_from_root_partition is hookable
inline void* malloc_from_root_partition(size_t size) {
    AOM_MOD_HOOK(malloc_from_root_partition, size);
    return kernel::iosMallocAlign(::kernel::rootPtn, size, 0x10);
}
