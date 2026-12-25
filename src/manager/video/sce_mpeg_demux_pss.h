#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ps2mem::ps2ptr -- sceMpegDemuxPss forwards a PS2
                                             // read address that may still be 0

namespace manager {

inline int32_t sceMpegDemuxPssRing(void* mpegCtx, uint8_t* inBuffer, int32_t inSize, uint8_t* ringBuffer,
                                   int32_t ringSize);

extern uint64_t g_sceMpegStreamTypeTable[10][2];

// Exact port of _sceMpegType2id (PREVIEW MANAGER 0x402EB930):
// UPGRADED: mods -- _sceMpegType2id is hookable
inline uint64_t _sceMpegType2id(uint32_t type, uint32_t subId) {
    AOM_MOD_HOOK(_sceMpegType2id, type, subId);
    if (type >= 10) {
        return 0;
    }

    const uint64_t cls = g_sceMpegStreamTypeTable[type][1];
    uint32_t shift = 0;
    if (cls == (0xffffULL << 24)) {
        shift = 24;
    } else if (cls == (0xff00ULL << 24)) {
        shift = 32;
    } else if (cls == 0xffffffffffULL) {
        shift = 0;
    } else {
        return 0;
    }

    return g_sceMpegStreamTypeTable[type][0] | (static_cast<uint64_t>(subId) << shift);
}

// Exact port of sceMpegDemuxPss (PREVIEW MANAGER 0x402EB7E0):
// UPGRADED: mods -- sceMpegDemuxPss is hookable
inline int32_t sceMpegDemuxPss(void* mpegCtx, int32_t readAddr, int32_t length) {
    AOM_MOD_HOOK(sceMpegDemuxPss, mpegCtx, readAddr, length);
    return sceMpegDemuxPssRing(mpegCtx, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(readAddr)), length,
                               nullptr, -1);
}

// Exact port of sceMpegAddStrCallback (PREVIEW MANAGER 0x402EB800)
// UPGRADED: mods -- sceMpegAddStrCallback is hookable
// UNRECOVERABLE: whether `subId` is signed is undecidable here -- the PS2 widens a2 to 64 bits
//   before `dsllv`, and both call sites pass literal 0, so sign- vs zero-extension is
//   unobservable.  CHOSEN unsigned to match _sceMpegType2id above (consistency tie-breaker).
inline uint32_t sceMpegAddStrCallback(uint8_t* mpegObj, uint32_t type, uint32_t subId, uint32_t callback,
                                      uint32_t userParam) {
    AOM_MOD_HOOK(sceMpegAddStrCallback, mpegObj, type, subId, callback, userParam);
    uint8_t* state = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 4013b800 lw t3,64(a0)
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    uint8_t* entries = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 4013b818 lw t2,96(t3)
        *reinterpret_cast<uint32_t*>(state + 0x60)));
    uint32_t prev = 0;  // 4013b808 t4 = 0
    uint64_t key = 0;   // 4013b80c v1 = 0
    uint64_t cls = 0;   // 0 stands in for the OOB read when type >= 10 (see note above)

    if (type < 10) {                              // 4013b810 sltiu v0,a1,10
        cls = g_sceMpegStreamTypeTable[type][1];  // 4013b834 ld v1,8(tbl+t*16)
        if (cls == (0xffffULL << 24)) {           // 4013b838 / 4013b87c
            key = g_sceMpegStreamTypeTable[type][0] | (static_cast<uint64_t>(subId) << 24);
        } else if (cls == 0xffffffffffULL) {  // 4013b868 / 4013b874
            key = g_sceMpegStreamTypeTable[type][0] | (static_cast<uint64_t>(subId) << 0);
        } else if (cls == (0xff00ULL << 24)) {  // 4013b850 / 4013b880
            key = g_sceMpegStreamTypeTable[type][0] | (static_cast<uint64_t>(subId) << 32);
        }
        // every other cls leaves key = 0 (4013b854 / 4013b86c `daddu a2,zero,zero`)
    }

    const int32_t count = *reinterpret_cast<int32_t*>(state + 0x64);
    int32_t i = 0;    // 4013b8a4 a0 = 0
    if (count > 0) {  // 4013b8a0 blez t1
        // 4013b8ac `bnel a2,v0` peels entry 0; its delay slot runs only on the taken (!=) arm.
        if (key == *reinterpret_cast<uint64_t*>(entries)) {
            prev = *reinterpret_cast<uint32_t*>(entries + 0x10);  // 4013b8b8 lw t4,16(t2)
        } else {
            for (i = 1; i < count; ++i) {
                uint8_t* e = entries + i * 32;
                if (key == *reinterpret_cast<uint64_t*>(e)) {
                    prev = *reinterpret_cast<uint32_t*>(e + 0x10);
                    break;
                }
            }
        }
    }

    // 4013b8e0 `slti v0,a0,64` -- signed, and the write happens even when the scan MATCHED an
    // existing entry (the binary overwrites it and still bumps the count; reproduced as-is).
    if (i < 64) {
        uint8_t* e = entries + i * 32;                          // 4013b8e8 sll v1,a0,5
        *reinterpret_cast<uint64_t*>(e + 0x00) = key;           // 4013b8fc sd a2,0(v1)
        *reinterpret_cast<uint64_t*>(e + 0x08) = cls;           // 4013b908/910 ld+sd +8
        *reinterpret_cast<uint32_t*>(e + 0x10) = callback;      // 4013b904 sw a3,16(v1)
        *reinterpret_cast<uint32_t*>(e + 0x14) = userParam;     // 4013b90c sw t0,20(v1)
        *reinterpret_cast<uint32_t*>(e + 0x18) = 0;             // 4013b91c sw gp,24(v1)
        *reinterpret_cast<int32_t*>(state + 0x64) = count + 1;  // 4013b918/924 reload+1
    }
    return prev;  // 4013b92c daddu v0,t4
}

}  // namespace manager
