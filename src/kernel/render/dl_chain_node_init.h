#pragma once
// Exact port of dlChainNodeInit (PREVIEW KERNEL 0x400125A0)
// Name invented: not in the binary

#include "../kernel_decls.h"
#include "ios_dl_chain_struct.h"

namespace kernel {

// Exact port of dlChainNodeInit (PREVIEW KERNEL 0x400125A0)
// Name invented: not in the binary
// UPGRADED: mods -- dlChainNodeInit is hookable
// display list chain link initialization
inline void dlChainNodeInit() {
    AOM_MOD_HOOK(dlChainNodeInit);
    // The DLS record itself — sect-11 NOBITS 0x40036C40 + addend 0x1EAD8.  Named once so the
    // six sites that spelled it inline cannot drift apart again.
    constexpr uint32_t kDLS = cell::kernel::dlState;

    // Declare all MIPS registers once at function scope
    uint32_t v0, v1, a0, a1, a2, a3, t0, t1, chainTable, t3, vifDirect2, t5, dmaIdNext, curChainBase;
    uint64_t v0_64, t2_64;
    uint8_t* a3_base;
    uint8_t* t1_base;
    uint8_t* t0_base;

    // Entry prologue (400125a0-400125ac): build DLS pointer, check count
    a3 = 0x0002;
    t3 = 0;
    v1 = kDLS;  // 400125a8 addiu v1,a3,-5416
    a3_base = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(v1));
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 20);  // DLS.count
    if (static_cast<int32_t>(v0) <= 0) {
        a3 = kDLS;
    } else {
        // Main loop setup (400125b8-400125cc)
        t1 = v1;
        t1_base = a3_base;
        t5 = 0x1000;
        chainTable = t1 + 8;
        dmaIdNext = 0x2000;
        t0 = 0;

        // Loop: clear and link chain nodes (400125d0-400126dc, ~67 instructions)
        do {
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            t3++;
            v0 <<= 2;
            v0 += chainTable;
            a2 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
            v1 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a2 += t0;
            v1 <<= 2;
            v1 += chainTable;
            a1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v1));
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a1 += t0;
            v0 <<= 2;
            v0 += chainTable;
            a0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
            v1 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a0 += t0;
            v1 <<= 2;
            v1 += chainTable;
            v0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v1));
            v0 += t0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(v0)->dmaTagBVif1 = 0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a0)->dmaTagBVif0 = 0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a1)->dmaTagAVif1 = 0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a2)->dmaTagAVif0 = 0;
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            v0 <<= 2;
            v0 += chainTable;
            v1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
            v1 += t0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(v1)->dmaTagA = (static_cast<uint64_t>(t5) << 16);
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            v0 <<= 2;
            v0 += chainTable;
            a0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
            v1 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a0 += t0;
            v1 <<= 2;
            v1 += chainTable;
            v0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v1));
            v0 += t0;
            v0 += 48;
            v0_64 = static_cast<uint64_t>(v0) << 32;
            v0_64 |= (static_cast<uint64_t>(dmaIdNext) << 16);
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a0)->dmaTagB = v0_64;
            v1 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            v1 <<= 2;
            v1 += chainTable;
            a2 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v1));
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a2 += t0;
            v0 <<= 2;
            v0 += chainTable;
            a1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
            v1 = *reinterpret_cast<uint32_t*>(t1_base + 24);
            a1 += t0;
            v1 <<= 2;
            v1 += chainTable;
            a0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v1));
            a0 += t0;
            t0 += 48;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a1)->tail = a0;
            ::kernel::ps2mem::ps2ptr<IosDlChain>(a2)->head = a0;
            v0 = *reinterpret_cast<uint32_t*>(t1_base + 20);
            v0 = (static_cast<int32_t>(t3) < static_cast<int32_t>(v0)) ? 1 : 0;
        } while (v0 != 0);
        a3 = kDLS;  // 400126dc addiu a3,a3,-5416 -- REBASES a3 onto the DLS
    }
    // Post-loop: set up final chain state (400126e0-400128c8, ~122 instructions)
    t0 = 0x4003;
    a3_base = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a3));
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    t3 = a3 + 8;  // 400126e8 addiu t3,a3,8
    t0 = (t0 << 16) + 21072;
    t0_base = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t0));
    v1 = 2;
    v0 <<= 2;
    t2_64 = static_cast<uint64_t>(t0) << 32;
    v0 += a3;  // 400126fc addu v0,v0,a3
    t2_64 |= v1;
    a0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    vifDirect2 = 0x5000;
    vifDirect2 = (vifDirect2 << 16) | 2;
    t5 = 97;
    *reinterpret_cast<uint32_t*>(a3_base + 16) = a0;

    // First pattern: compute offset=(index*3+count*3)*16, store tags (40012718-40012764, 39 insns)
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    a1 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v0 <<= 2;
    v0 += t3;
    v1 = a1 << 1;
    curChainBase = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    v1 += a1;
    a0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    v1 <<= 4;
    a2 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v1 += curChainBase;
    a0 <<= 2;
    a0 += t3;
    v0 = a2 << 1;
    a1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0));
    v0 += a2;
    v0 <<= 4;
    v0 += a1;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v0)->dmaTagB = t2_64;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v1)->dmaTagA = t2_64;

    // Second iteration (40012768-400127b4, 20 insns): IDENTICAL pattern, clears fields
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    a1 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v0 <<= 2;
    v0 += t3;
    v1 = a1 << 1;
    curChainBase = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    v1 += a1;
    a0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    v1 <<= 4;
    a2 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v1 += curChainBase;
    a0 <<= 2;
    a0 += t3;
    v0 = a2 << 1;
    a1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0));
    v0 += a2;
    v0 <<= 4;
    v0 += a1;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v0)->dmaTagBVif0 = 0;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v1)->dmaTagAVif0 = 0;

    // Third iteration (400127b8-40012808, 21 insns): IDENTICAL offset calc, writes vifDirect2 tags
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    a1 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v0 <<= 2;
    v0 += t3;
    v1 = a1 << 1;
    curChainBase = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    v1 += a1;
    a0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    v1 <<= 4;
    a2 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v1 += curChainBase;
    a0 <<= 2;
    a0 += t3;
    v0 = a2 << 1;
    a1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0));
    v0 += a2;
    v0 <<= 4;
    v0 += a1;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v0)->dmaTagBVif1 = vifDirect2;
    v0_64 = 0;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(v1)->dmaTagAVif1 = vifDirect2;
    *reinterpret_cast<uint64_t*>(t0_base) = v0_64;
    *reinterpret_cast<uint64_t*>(t0_base + 8) = v0_64;

    // Byte field manipulation (40012810-40012850, 17 insns)
    v0 = *reinterpret_cast<uint8_t*>(t0_base + 1);
    v0 |= 0x80;
    *reinterpret_cast<uint8_t*>(t0_base + 1) = v0;
    v1 = *reinterpret_cast<uint8_t*>(t0_base + 7);
    v1 &= 0x0F;
    v1 |= 0x10;
    *reinterpret_cast<uint8_t*>(t0_base + 7) = v1;
    v0 = *reinterpret_cast<uint8_t*>(t0_base + 8);
    v0 &= 0xF0;
    v0 |= 0x0E;
    *reinterpret_cast<uint8_t*>(t0_base + 8) = v0;
    v1 = *reinterpret_cast<uint16_t*>(t0_base);
    v1 &= 0x8000;
    v1 |= 1;
    *reinterpret_cast<uint16_t*>(t0_base) = v1;
    *reinterpret_cast<uint64_t*>(t0_base + 16) = 0;
    *reinterpret_cast<uint64_t*>(t0_base + 24) = static_cast<uint64_t>(t5);

    // Final link setup (40012854-400128c8, 30 insns): compute node ptrs, establish links
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    v1 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    v0 <<= 2;
    v0 += t3;
    a2 = v1 << 1;
    a0 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    a2 += v1;
    v0 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    a2 <<= 4;
    v1 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    a2 += a0;
    v0 <<= 2;
    v0 += t3;
    a0 = v1 << 1;
    curChainBase = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(v0));
    a0 += v1;
    a1 = *reinterpret_cast<uint32_t*>(a3_base + 24);
    a0 <<= 4;
    t0 = *reinterpret_cast<uint32_t*>(a3_base + 20);
    a0 += curChainBase;
    a1 <<= 2;
    a1 += t3;
    v0 = t0 << 1;
    v1 = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a1));
    v0 += t0;
    v0 <<= 4;
    v1 += v0;
    ::kernel::ps2mem::ps2ptr<IosDlChain>(a0)->tail = v1;  // 400128c0
    // jr ra at 400128c4, delay slot:
    ::kernel::ps2mem::ps2ptr<IosDlChain>(a2)->head = v1;  // 400128c8
}

}  // namespace kernel
