#pragma once

#include "../kernel_decls.h"
#include "isys_link_struct.h"

namespace kernel {

// Exact port of isysObjNodeLink (PREVIEW KERNEL 0x40018700)
// (161 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isysObjNodeLink is hookable
inline void isysObjNodeLink(void* a0, void* a1, int32_t a2) {
    AOM_MOD_HOOK(isysObjNodeLink, a0, a1, a2);
    const uintptr_t base = cell::kernel::isysObjNodePool;
    const uint32_t magic = 0xAAAAAAABu;  // division-by-24 constant

    auto idx = [base, magic](void* ptr) -> uint16_t {
        if (!ptr)
            return 0;
        uint32_t offset = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr) - base);
        uint32_t quotient = static_cast<uint32_t>(static_cast<int32_t>(offset) >> 3) * magic;
        return static_cast<uint16_t>(quotient);
    };

    auto node_ptr = [base](uint16_t index) -> IsysLink* {
        if (index == 0)
            return nullptr;
        return reinterpret_cast<IsysLink*>(base + index * 24);
    };

    // A null a1 still reads and writes through PS2 address 0 (0x40019A18 lw a0,4(a1) in the delay slot of its test).
    IsysLink* a1_node = ps2mem::ps2ptr<IsysLink>(reinterpret_cast<uintptr_t>(a1));

    // a0 == 0 case (0x40018704-0x40018774): initialize node as standalone
    if (a0 == nullptr) {
        if (a1) {
            uint8_t* data = ps2mem::ps2ptr<uint8_t>(a1_node->group);
            uint16_t a1_idx = idx(a1);
            reinterpret_cast<IsysGroupHead*>(data)->head = a1_idx;
        } else {
            uint8_t* data = ps2mem::ps2ptr<uint8_t>(a1_node->group);
            reinterpret_cast<IsysGroupHead*>(data)->head = 0;
        }

        if (a1) {
            uint8_t* data = ps2mem::ps2ptr<uint8_t>(a1_node->group);
            uint16_t a1_idx = idx(a1);
            reinterpret_cast<IsysGroupHead*>(data)->tail = a1_idx;
        } else {
            uint8_t* data = ps2mem::ps2ptr<uint8_t>(a1_node->group);
            reinterpret_cast<IsysGroupHead*>(data)->tail = 0;
        }

        a1_node->groupSrhPrev = 0;
        a1_node->groupSrhNext = 0;
        return;
    }

    IsysLink* a0_node = static_cast<IsysLink*>(a0);

    // Mode switch (0x40018778-0x4001878c)
    if (a2 == 0) {
        // Mode 0: insert BEFORE (0x40018790-0x4001889c)
        uint16_t a0_self = a0_node->groupSrhPrev;
        uint16_t a0_val = a0_self;
        a1_node->groupSrhPrev = a0_val;

        if (a0_val != 0) {
            uint16_t a0_idx_again = a0_node->groupSrhPrev;
            IsysLink* prevNode = node_ptr(a0_idx_again);

            if (a1) {
                uint16_t a1_idx = idx(a1);
                prevNode->groupSrhNext = a1_idx;
            } else {
                prevNode->groupSrhNext = 0;
            }
        } else {
            uint8_t* data = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a0_node->group));
            if (a1) {
                uint16_t a1_idx = idx(a1);
                reinterpret_cast<IsysGroupHead*>(data)->head = a1_idx;
            } else {
                reinterpret_cast<IsysGroupHead*>(data)->head = 0;
            }
        }

        if (a0) {
            uint16_t a0_idx = idx(a0);
            a1_node->groupSrhNext = a0_idx;
        } else {
            a1_node->groupSrhNext = 0;
        }

        if (a1) {
            uint16_t a1_idx = idx(a1);
            a0_node->groupSrhPrev = a1_idx;
        } else {
            a0_node->groupSrhPrev = 0;
        }
    } else if (a2 == 1) {
        // Mode 1: insert AFTER (0x400188A0-0x4001896c)
        uint16_t a1_idx_init = idx(a0);
        a1_node->groupSrhPrev = a1_idx_init;

        uint16_t a0_prev = a0_node->groupSrhNext;
        a1_node->groupSrhNext = a0_prev;

        if (a0_prev != 0) {
            IsysLink* nextNode = node_ptr(a0_prev);
            if (a1) {
                uint16_t a1_idx = idx(a1);
                nextNode->groupSrhPrev = a1_idx;
            } else {
                nextNode->groupSrhPrev = 0;
            }
        } else {
            uint8_t* data = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a0_node->group));
            if (a1) {
                uint16_t a1_idx = idx(a1);
                reinterpret_cast<IsysGroupHead*>(data)->tail = a1_idx;
            } else {
                reinterpret_cast<IsysGroupHead*>(data)->tail = 0;
            }
        }

        if (a1) {
            uint16_t a1_idx = idx(a1);
            a0_node->groupSrhNext = a1_idx;
        } else {
            a0_node->groupSrhNext = 0;
        }
    } else {
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strAddGroupLinkModeError)));  // error string addr from reloc
    }
}

}  // namespace kernel
