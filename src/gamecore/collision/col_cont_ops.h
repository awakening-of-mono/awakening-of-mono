#pragma once

#include <cstdint>

namespace manager {
void InitTwoWayLink(std::uint8_t* link, std::uint8_t* owner);  // 0x402C12F0
}

// ColCont2_Release's tail call: a runtime-linked MANAGER import (0x402C1328), named by its reloc.

namespace gamecore {

// Exact port of ColCont_Reset (PREVIEW GAMECORE 0x40157fb8)
// UPGRADED: mods -- ColCont_Reset is hookable
inline void ColCont_Reset(char* p) {
    AOM_MOD_HOOK(ColCont_Reset, p);
    ColCont* const colCont = reinterpret_cast<ColCont*>(p);
    colCont->colStatus = 0;
    colCont->colStatusTime = 0.0f;
}

// Exact port of ColCont2_Init (RETAIL GAMECORE 0x4015EB58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401580A8 -- ColCont2 offsets; the new +8 and +0x24 are zeroed
// UPGRADED: mods -- ColCont2_Init is hookable
inline void ColCont2_Init(ColCont2* p) {
    AOM_MOD_HOOK(ColCont2_Init, p);
    p->colStatus = 0;
    p->eventAttr = 0;
    p->parentObj = 0;
    p->colStatusTime = 0.0f;
    ::manager::InitTwoWayLink(p->twoWayLink, reinterpret_cast<uint8_t*>(&p->linkActive));
    p->linkActive = 0;
}

// Exact port of ColCont_IsColStatus (PREVIEW GAMECORE 0x40158068).
// UPGRADED: mods -- ColCont_IsColStatus is hookable
// expected == -1 selects "any bit set", otherwise "exactly these bits"; all operands are 64-bit (`ld` / `and`).
inline int32_t ColCont_IsColStatus(const void* status, uint64_t mask, uint64_t expected) {
    AOM_MOD_HOOK(ColCont_IsColStatus, status, mask, expected);
    const uint64_t value = *reinterpret_cast<const uint64_t*>(status) & mask;
    if (expected == 0xFFFFFFFFFFFFFFFFull) {  // beql a2,v0 with v0 = -1
        return (value != 0) ? 1 : 0;          // 40158094 bne v1,zero
    }
    return (value == expected) ? 1 : 0;  // 4015807c bnel v0,a2
}

// Exact port of ColCont2_Release (RETAIL GAMECORE 0x4015EBA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401580E0 -- ColCont2 offsets; the new +8 and +0x24 are zeroed
// UPGRADED: mods -- ColCont2_Release is hookable
// The +0x24 clear sits in a plain beq delay slot (runs with no link); the link is cleared before the tail call.
inline void ColCont2_Release(char* p) {
    AOM_MOD_HOOK(ColCont2_Release, p);
    ColCont2* const work = reinterpret_cast<ColCont2*>(p);
    work->eventAttr = 0;
    const uint32_t link = work->linkActive;
    work->colStatus = 0;
    work->parentObj = 0;
    work->colStatusTime = 0.0f;
    if (link != 0) {
        work->linkActive = 0;
        ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(work->twoWayLink)));
    }
}

}  // namespace gamecore
