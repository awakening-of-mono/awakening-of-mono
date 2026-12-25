#pragma once

#include <cstddef>
#include <cstdint>
#include "shadow_model_struct.h"

namespace kernel {
using Partition = int32_t;
void* iosMallocAlign(Partition partition, std::size_t size, std::size_t alignment);
}

namespace manager {

// Exact port of shadowModelInit (PREVIEW MANAGER 0x40221010)
// UPGRADED: mods -- shadowModelInit is hookable
// UNRECOVERABLE: the HOST argument ORDER.  PS2 EABI draws GPR and FP argument registers from
// independent pools, so (int32, uint8_t*, float) and (float, int32, uint8_t*) compile to
// byte-identical PS2 code.  CHOICE: GPRs first, then the FP lane -- the spelling this tree
// already uses for every other mixed-pool seam, and the one that keeps the existing
// (shadowLength, shadowObj) pair recognisable at the single call site.
//
// dmaPacket is the binary's 32-bit `sw`, and shadowModelReInit below reads it back with the
// matching 4-byte load.  Lossless because iosMallocAlign returns a low-4GB arena address
// -- ONE PS2 CELL, ONE HOST STORAGE, both halves 32-bit.
inline void shadowModelInit(::kernel::Partition partition, ShadowModel* shadowObj, float shadowLength) {
    AOM_MOD_HOOK(shadowModelInit, partition, shadowObj, shadowLength);
    uint8_t* buffer = reinterpret_cast<uint8_t*>(::kernel::iosMallocAlign(partition, 32, 16));  // 4007102C

    const int64_t qwc = static_cast<int64_t>(shadowObj->dataSize >> 4);
    const uint64_t addr = static_cast<uint64_t>(shadowObj->dataAddr) << 32;
    const uint64_t tag = addr | static_cast<uint64_t>(qwc) | 0x30000000ULL;

    *reinterpret_cast<uint64_t*>(buffer + 0x10) = 0x60000000ULL;  // 40071054
    *reinterpret_cast<uint64_t*>(buffer + 0x00) = tag;            // 40071058
    *reinterpret_cast<uint32_t*>(buffer + 0x08) = 0;              // 4007105c
    *reinterpret_cast<uint32_t*>(buffer + 0x0c) = 0;              // 40071060
    *reinterpret_cast<uint32_t*>(buffer + 0x18) = 0;              // 40071064
    *reinterpret_cast<uint32_t*>(buffer + 0x1c) = 0;              // 40071068

    shadowObj->shadowLength = shadowLength;                                             // 40071070
    shadowObj->dmaPacket = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buffer));  // 40071074 `sw v0,28(s0)`
}

// Exact port of shadowModelReInit (PREVIEW MANAGER 0x40221088)
// UPGRADED: mods -- shadowModelReInit is hookable
inline void shadowModelReInit(ShadowModel* obj) {
    AOM_MOD_HOOK(shadowModelReInit, obj);
    const int64_t qwc = static_cast<int64_t>(obj->dataSize >> 4);
    const uint64_t addr = static_cast<uint64_t>(obj->dataAddr) << 32;
    const uint64_t tag = addr | static_cast<uint64_t>(qwc) | 0x30000000ULL;
    // 40071098 `lw a1,28(a0)`; its producer shadowModelInit stores 32 bits to match.
    uint8_t* packet = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj->dmaPacket));
    *reinterpret_cast<uint64_t*>(packet) = tag;
}

}  // namespace manager
