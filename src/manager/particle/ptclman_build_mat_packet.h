#pragma once

#include <cstdint>

#include "../../kernel/render/dl_backend.h"
#include "particle_effect_struct.h"

namespace manager {

// ParticleManagerState struct (8 bytes, PS2 RAM 0x00000e68).
// Guarded to avoid redefinition when particle.h is also included.
#ifndef PARTICLE_MANAGER_STATE_DEFINED
#define PARTICLE_MANAGER_STATE_DEFINED
struct ParticleManagerState {
    int32_t packetPtr;   // +0x00  path-1 DMA packet base (iosGetPacketPtrPath1's result)
    int32_t entryIndex;  // +0x04  entry index; ptclmanGet returns packetPtr + entryIndex*0x10
    int32_t primMode;    // +0x08  (identical to particle/particle.h)
};
#endif  // PARTICLE_MANAGER_STATE_DEFINED

extern ParticleManagerState g_ptclmanState;

// Exact port of ptclmanBuildMatPacket (PREVIEW MANAGER 0x4021D790):
// UPGRADED: mods -- ptclmanBuildMatPacket is hookable
inline void ptclmanBuildMatPacket(float alpha1, float alpha2, int32_t blendMode) {
    AOM_MOD_HOOK(ptclmanBuildMatPacket, alpha1, alpha2, blendMode);
    int32_t* pkt = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(g_ptclmanState.packetPtr)) +
                                   static_cast<uintptr_t>(g_ptclmanState.entryIndex) * 0x10));
    // GS register setup
    *reinterpret_cast<int64_t*>(&pkt[8]) = 0x51011;
    *reinterpret_cast<int64_t*>(&pkt[10]) = 0x47;
    *reinterpret_cast<int64_t*>(&pkt[14]) = 8;
    uint64_t flags = (alpha1 <= 1.0f ? 1 : 0) | (alpha2 <= 1.0f ? 4 : 0);
    *reinterpret_cast<uint64_t*>(&pkt[12]) = flags;
    // ALPHA_1: A in bits 0-1 (4006d844/50 `dsll32`+`dsrl32` zero-extends it), B in bits 2-3,
    // D = Cd, FIX = 0x80.  1 -> 0x48 additive, 2 -> 0x42 reverse-subtract, else 0x44.
    uint64_t blendA = 0, blendB = 1;
    if (blendMode == 1)
        blendB = 2;
    else if (blendMode == 2) {
        blendA = 2;
        blendB = 0;
    }
    *reinterpret_cast<uint64_t*>(&pkt[16]) = blendA | 0x8000000000ULL | (blendB << 2) | 0x40;
    *reinterpret_cast<int64_t*>(&pkt[18]) = 0x42;
    *reinterpret_cast<int64_t*>(&pkt[6]) = 0xe;
    pkt[0] = 0x10000004;
    pkt[2] = 0x13000000;
    pkt[3] = 0x50000004;
    *reinterpret_cast<int64_t*>(&pkt[4]) = 0x1000000000008003LL;
    pkt[1] = 0;
    g_ptclmanState.entryIndex += 5;  // 4006d8bc `addiu v0,v0,5` / `sw v0,4(a3)`
}

// Exact port of ptclmanBuildVtxPacket (PREVIEW MANAGER 0x4021D8C8)
// UPGRADED: mods -- ptclmanBuildVtxPacket is hookable
inline void ptclmanBuildVtxPacket(void* vertexData, int32_t count) {
    AOM_MOD_HOOK(ptclmanBuildVtxPacket, vertexData, count);
    uint8_t* const base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(  // s2
        static_cast<uintptr_t>(static_cast<uint32_t>(g_ptclmanState.packetPtr)) +
        static_cast<uintptr_t>(g_ptclmanState.entryIndex) * 0x10));

    uint32_t remaining = static_cast<uint32_t>(count);        // t8 = a1
    uintptr_t src = reinterpret_cast<uintptr_t>(vertexData);  // s1 = a0
    int32_t qw = 0;                                           // s0

    // 4006D8FC `beq t8,zero,0x4006DAD4` -- zero vertices skips straight to the epilogue.
    if (remaining != 0) {
        do {
            uint32_t* const hdr = reinterpret_cast<uint32_t*>(  // t5 = s2 + (s0<<4)
                base + static_cast<size_t>(qw) * 16);
            qw += 4;  // 4006D90C

            hdr[0] = 0x10000002u;
            hdr[3] = 0x6C028000u;
            hdr[2] = 0x01000101u;
            hdr[1] = 0;

            // 4006D944/54 `sltiu v0,t8,31` + `movn t6,t8,v0`: an UNSIGNED compare, so
            // n = (remaining < 31) ? remaining : 30 -- at most 30 vertices per packet.
            const uint32_t n = (remaining < 31u) ? remaining : 30u;  // t6
            const uint32_t qwCount = n * 3;                          // t9 = t6*3

            // 4006D950 `lw v1,8(a1)` then the 9-entry jump table at 0x40316080 (read out of
            // MANAGER_relocated2.bin at file offset 0x116080), keyed by the mode ptclmanBuildEnvPacket
            // stored.
            uint64_t a0v = 1;                                         // 4006D934
            uint32_t nloop = 0, primIdA = 0, primIdB = 0, tagLo = 0;  // a3, t4, a2, t7
            switch (g_ptclmanState.primMode) {
            case kPtclmanSprite:  // 4006D990
                a0v = static_cast<uint64_t>(1) << 32;
                nloop = 2;
                primIdA = 126;
                primIdB = 3;
                tagLo = 1042;
                break;
            case kPtclmanCameraCard:
            case kPtclmanMatrixCard:
            case kPtclmanStreak:
            case kPtclmanCellCard:  // 4006D9A0
                a0v = static_cast<uint64_t>(1) << 32;
                nloop = 4;
                primIdA = 124;
                primIdB = 3;
                tagLo = 1042;
                break;
            case kPtclmanLitCard:
            case kPtclmanLitStreak:  // 4006D9B0
                a0v = static_cast<uint64_t>(1) << 32;
                nloop = 6;
                primIdA = 125;
                primIdB = 3;
                tagLo = 1042;
                break;
            case kPtclmanNoPrim:  // 4006D9F0
                a0v = static_cast<uint64_t>(1) << 32;
                break;
            case kPtclmanFlat:  // 4006D9C8
                a0v = 0;
                nloop = 4;
                primIdA = 108;
                primIdB = 3;
                tagLo = 1042;
                break;
            default:  // 4006D9E0
                // `ori a0,zero,0x8000` + `dsll a0,a0,17` = the same 1<<32 the others build.
                a0v = static_cast<uint64_t>(0x8000) << 17;
                break;
            }

            // 4006D9F8/FC + 4006DA04/0C: a0 = (a0 >>u 28) | 77 | 32.
            const uint32_t a0f = static_cast<uint32_t>(a0v >> 28) | 77u | 32u;

            // 4006DA08/00/14/10/38 and 4006DA44/48/6C: the GIF tag.
            const uint64_t gifTag = (static_cast<uint64_t>(nloop) | 0x8000u) | (static_cast<uint64_t>(primIdB) << 60) |
                                    (static_cast<uint64_t>(primIdA) << 47) | (static_cast<uint64_t>(0x8000) << 31);

            // 4006DA1C/20 `dsll32`+`dsra32` sign-extends a0's low 32 bits before the shift.
            const uint64_t regTag = (static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(a0f))) << 47) |
                                    (static_cast<uint64_t>(0x30004000) << 32) | 0x8000u;

            const uint32_t eop = (qwCount << 16) | 0x6C008002u;  // 4006DA58/78
            const uint32_t dmaCnt = qwCount | 0x30000000u;       // 4006DA84
            // 4006DA80 `and t0,s1,t0` uses the CURRENT src, before the advance below.
            const uint32_t dmaAddr = static_cast<uint32_t>(src) & 0x0FFFFFFFu;

            uint32_t* const tag = reinterpret_cast<uint32_t*>(  // a2 = s2 + (s0<<4)
                base + static_cast<size_t>(qw) * 16);
            qw += 1;  // 4006DA40

            // Stores in binary order -- 4006DABC `sw t6,28(t5)` deliberately overwrites the
            // high word of the 64-bit 4006DA98 `sd t7,24(t5)`, so the order is load-bearing.
            uint64_t* const hdr64 = reinterpret_cast<uint64_t*>(hdr);
            hdr64[3] = tagLo;
            hdr[15] = eop;
            hdr64[2] = gifTag;
            hdr64[4] = regTag;
            hdr64[5] = 1042;
            hdr[12] = dmaCnt;
            hdr[13] = dmaAddr;
            hdr[14] = 0x01000101u;
            hdr[7] = n;

            tag[3] = 0x17000000u;
            tag[0] = 0x10000000u;
            tag[1] = 0;
            tag[2] = 0;

            remaining -= n;                         // 4006DA94
            src += static_cast<uintptr_t>(n) * 48;  // 4006DA9C (t3 = t6*48)
        } while (remaining != 0);  // 4006DACC
    }

    // 4006DAD4..DAF0: entryIndex += the quadwords emitted.
    g_ptclmanState.entryIndex += qw;
}

// Exact port of ptclDisplayListPut (PREVIEW MANAGER 0x4021db00):
// UPGRADED: mods -- ptclDisplayListPut is hookable
inline void ptclDisplayListPut(int32_t layerIndex) {
    AOM_MOD_HOOK(ptclDisplayListPut, layerIndex);
    const int32_t packetPtr = ::kernel::iosGetPacketPtrPath1();  // 4006db0c
    const int32_t offset = packetPtr + (layerIndex * 48);        // 4006db14/18/1c, 4006db24
    ::kernel::iosSetPacketPtrPath1(offset);                      // 4006db20
}

// Exact port of ptclDisplayListGet (PREVIEW MANAGER 0x4021DB38):
// UPGRADED: mods -- ptclDisplayListGet is hookable
inline void* ptclDisplayListGet(int32_t index) {
    AOM_MOD_HOOK(ptclDisplayListGet, index);
    int32_t packetPtr = ::kernel::iosGetPacketPtrPath1();
    int32_t endAddr = ::kernel::iosDlGetEndAdrs();
    int32_t targetPtr = packetPtr + index * 48;  // Each display list entry is 48 bytes
    // Bounds check: if target is beyond end address, return null
    if (endAddr < targetPtr) {
        return nullptr;
    }
    return reinterpret_cast<void*>(static_cast<uintptr_t>(packetPtr));
}

// Exact port of ptclmanBegin (PREVIEW MANAGER 0x4021db88):
// UPGRADED: mods -- ptclmanBegin is hookable
inline void ptclmanBegin() {
    AOM_MOD_HOOK(ptclmanBegin);
    g_ptclmanState.packetPtr = ::kernel::iosGetPacketPtrPath1();  // 4006db90, sw v0,0(v1)
    g_ptclmanState.entryIndex = 0;                                // 4006dba8, sw zero,4(v1)
}

}  // namespace manager
