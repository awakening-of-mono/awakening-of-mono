#pragma once

#include "../kernel_decls.h"
#include "dl_state_record_struct.h"

namespace kernel {

// Exact port of initDLChainContext (PREVIEW KERNEL 0x400129C0)
// Name invented: not in the binary
// UPGRADED: mods -- initDLChainContext is hookable
inline void initDLChainContext(uint32_t dlPacketQwords, uint32_t dlLayerMax) {
    AOM_MOD_HOOK(initDLChainContext, dlPacketQwords, dlLayerMax);
    uint32_t s0, s1, s2, s5, v0, a4, allocBytes, allocAlign;

    // NOBITS address: HI16 0x0002 + LO16 -5416 = 0x1EAD8, base 0x40036C40 → 0x40055718
    constexpr uint32_t dlState = cell::kernel::dlState;
    s0 = dlState;
    s1 = 1;
    s5 = dlLayerMax;

    // Store frameIndex (reloc 0x4003314C)
    reinterpret_cast<uint32_t&>(::dlPacketQwords()) = dlPacketQwords;

    // First loop: allocate 2 buffers
    for (int count = 1; count >= 0; count--) {
        allocBytes = reinterpret_cast<uint32_t&>(::dlPacketQwords());
        a4 = ::kernel::rootPtn;  // rootPtn symbol
        allocAlign = 16;
        s1 = s1 - 1;
        allocBytes = allocBytes << 4;
        v0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(iosMallocAlign(
            static_cast<Partition>(a4), static_cast<std::size_t>(allocBytes), static_cast<std::size_t>(allocAlign))));
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0)) = v0;
        s0 = s0 + 4;
    }

    s0 = dlState + 8;
    s2 = dlState;
    ps2mem::ps2ptr<DlStateRecord>(dlState)->layerNum = static_cast<int32_t>(s5);

    s1 = 1;

    // Second loop: allocate 2 more buffers with different offset
    for (int count = 1; count >= 0; count--) {
        v0 = static_cast<uint32_t>(ps2mem::ps2ptr<DlStateRecord>(s2)->layerNum);
        a4 = ::kernel::rootPtn;
        allocAlign = 16;
        s1 = s1 - 1;
        allocBytes = v0 << 1;
        allocBytes = allocBytes + v0;
        allocBytes = allocBytes << 4;
        allocBytes = allocBytes + 48;
        v0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(iosMallocAlign(
            static_cast<Partition>(a4), static_cast<std::size_t>(allocBytes), static_cast<std::size_t>(allocAlign))));
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0)) = v0;
        s0 = s0 + 4;
    }

    s0 = dlState;
    ::kernel::ps2mem::ps2ptr<DlStateRecord>(static_cast<std::uint32_t>(s0))->workBufId = 0;
    s2 = s0 + 32;
    dlChainNodeInit();

    ::kernel::ps2mem::ps2ptr<DlStateRecord>(static_cast<std::uint32_t>(s0))->workBufId = 1;
    dlChainNodeInit();

    s1 = 0;
    v0 = s5 - 1;
    ::kernel::ps2mem::ps2ptr<DlStateRecord>(static_cast<std::uint32_t>(s0))->workBufId = 0;
    ::kernel::ps2mem::ps2ptr<DlStateRecord>(static_cast<std::uint32_t>(s0))->layer = v0;
    s0 = s0 + 40;

    // Third loop: initialize groups
    for (int count = 0; count < 2; count++) {
        a4 = s2;
        s2 = s2 + 4;
        isysInitGroup(static_cast<int32_t>(a4));
        s1 = s1 + 1;
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0)) = 0;
        s0 = s0 + 4;
    }
}

}  // namespace kernel
