#pragma once
// Exact port of debugPartitionDumpNoLock (PREVIEW KERNEL 0x40003E98)
// Name invented: not in the binary
// KERNEL function at 0x40003E98 (8 instructions):

// BODY FRAGMENT: must be included at global scope inside namespace kernel.

// Exact port of debugPartitionDumpNoLock (PREVIEW KERNEL 0x40003E98)
// Name invented: not in the binary
// UPGRADED: mods -- debugPartitionDumpNoLock is hookable
static void debugPartitionDumpNoLock(MallocPtn* arg_a0, uint32_t arg_a1) {
    AOM_MOD_HOOK(debugPartitionDumpNoLock, arg_a0, arg_a1);
    // Declare MIPS registers once at function scope
    uint32_t a0, a1, a2, a3;

    // Prologue: 40003e98-40003ea0
    // sp-=16, save ra

    // 40003e9c: move a1 to a2
    a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(arg_a0));  // a0 = partition ptr
    a2 = arg_a1;                              // a2 = flag (was a1)

    // 40003ea4: set a3 to -1
    a3 = static_cast<uint32_t>(-1);

    // 40003ea8: set a1 to 0
    a1 = 0;

    // 40003eac-40003eb4: restore ra, tail jump to 0x400031f8 with sp+=16 in delay slot
    partitionDumpRecursive(a0, static_cast<int32_t>(a1), static_cast<int32_t>(a2), static_cast<int32_t>(a3));
}
