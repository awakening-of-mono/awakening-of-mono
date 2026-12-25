#pragma once
#include <cstdint>
#include <cstring>
#include "iop/sg2iop_module_backend.h"  // the ported SG2IOPM1 driver and the IOP kernel under it
#include "../../debug/debug_hooks_backend.h"

namespace kernel {
namespace sg2iop {

inline constexpr std::uint32_t kClient = cell::kernel::sg2RemoteClient;  // Sg2RemoteInit's sceSifClientData

// IOP RAM allocator: SYSMEM AllocSysMemory mode 0 (FIRST fit) as FILEIO's heap service calls it.
// Requests round up to 256-byte blocks (IOPRP300 SYSMEM 0x720 `addiu a1,a1,255` / `srl t2,a1,8`)
// and a block's address is its index << 8. The address is a real offset into the host IOP RAM
// (iop/iop_ram_backend.h), which iosEE2IopRequest and iosIopRead fill.
// UNRECOVERABLE: which IOP RAM is free when the game runs -- it depends on the IOP ROM, the
//   IOPRP300 and SG2IOPM1 modules and every IOP-side allocation, none of which fixes an address.
//   CHOICE: the heap is [0x80000, 0x200000), the top 1.5 MB of the 2 MB IOP RAM.
//   Tie-breaker: it holds the whole EE demand on this SYSMEM the preview image makes at once (three
//   0x58000 ADPCM rings, the 0x10000 BD staging area, the 0x8000 movie PCM buffer = 0x120000), and
//   the EE only compares an IOP address with 0 and hands it back, so only capacity is observable.
struct IopHeap {
    static constexpr std::uint32_t kBase = 0x80000u, kEnd = 0x200000u, kBlock = 0x100u;
    struct Block {
        std::uint32_t addr, size;
        bool used;
    };
    Block block[512];
    int32_t count = 0;
};

inline IopHeap& iopHeap() {
    static IopHeap h = [] {
        IopHeap x{};
        x.block[0] = {IopHeap::kBase, IopHeap::kEnd - IopHeap::kBase, false};
        x.count = 1;
        return x;
    }();
    return h;
}

inline std::uint32_t allocSysMemoryFirst(std::uint32_t size) {
    IopHeap& h = iopHeap();
    const std::uint32_t bytes = ((size + IopHeap::kBlock - 1u) / IopHeap::kBlock) * IopHeap::kBlock;
    if (bytes == 0)
        return 0;
    for (int32_t i = 0; i < h.count; ++i) {
        IopHeap::Block& b = h.block[i];
        if (b.used || b.size < bytes)
            continue;
        if (b.size > bytes) {
            if (h.count == static_cast<int32_t>(sizeof(h.block) / sizeof(h.block[0])))
                return 0;
            for (int32_t j = h.count; j > i + 1; --j)
                h.block[j] = h.block[j - 1];
            h.block[i + 1] = {b.addr + bytes, b.size - bytes, false};
            ++h.count;
            b.size = bytes;
        }
        b.used = true;
        return b.addr;
    }
    return 0;
}

inline std::int32_t freeSysMemory(std::uint32_t addr) {
    IopHeap& h = iopHeap();
    for (int32_t i = 0; i < h.count; ++i) {
        if (h.block[i].addr != addr || !h.block[i].used)
            continue;
        h.block[i].used = false;
        if (i + 1 < h.count && !h.block[i + 1].used) {
            h.block[i].size += h.block[i + 1].size;
            for (int32_t j = i + 1; j + 1 < h.count; ++j)
                h.block[j] = h.block[j + 1];
            --h.count;
        }
        if (i > 0 && !h.block[i - 1].used) {
            h.block[i - 1].size += h.block[i].size;
            for (int32_t j = i; j + 1 < h.count; ++j)
                h.block[j] = h.block[j + 1];
            --h.count;
        }
        return 0;
    }
    return -1;
}

}  // namespace sg2iop

// The server sceSifBindRpc bound to Sg2RemoteInit's client, the only one this host serves.
inline iop::SifServeData*& sg2BoundServer() {
    static iop::SifServeData* s_sd = nullptr;
    return s_sd;
}

// sceSifBindRpc: the IOP answers with its serve-data address, which the EE stores at client+0x24
// and Sg2RemoteInit polls until it is non-zero. CHOICE: 1 stands for that address, which lives on
// the IOP RPC thread's stack and is never dereferenced by the EE.
inline std::int32_t sceSifBindRpc(std::uint32_t client, std::uint32_t rpcNumber, std::int32_t /*mode*/) {
    if (client != sg2iop::kClient)
        return -1;
    iop::SifServeData* const sd = iop::findRpcServer(rpcNumber);
    sg2BoundServer() = sd;
    *ps2mem::ps2ptr<std::int32_t>(client + 0x24u) = sd != nullptr ? 1 : 0;
    return 0;
}

// sceSifCallRpc: the send data lands in the server's receive buffer, the RPC thread is woken
// and the IOP runs until it waits again; the reply is in the EE buffer before this returns.
// The SPU2 first advances one field: Sg2RemoteTickProc runs once per Sg2Ctrl tick, one per EE
// VBlank, so this is the game clock the mixer and the driver share. CHOICE: return 0;
// Sg2RemoteTickProc discards it.
inline std::int32_t sceSifCallRpc(std::uint32_t client, std::int32_t rpcNumber, std::int32_t /*mode*/,
                                  std::uint32_t send, std::int32_t ssize, std::uint32_t recv, std::int32_t rsize,
                                  std::uint32_t /*endFunc*/, std::uint32_t /*endParam*/) {
    iop::SifServeData* const sd = client == sg2iop::kClient ? sg2BoundServer() : nullptr;
    if (sd == nullptr)
        return -1;
    {
        AOM_HOST_PROF(Spu2);
        spu2::advanceField(::kernel::platform::displaymode() == 1 ||
                           ::kernel::platform::getKernelPlatform().vintr.movieClock50);
    }
    if (ssize > 0)
        iop::iopWrite(iop::iopAddrOf(sd->buff), ps2mem::ps2ptr<const std::uint8_t>(send),
                      static_cast<std::uint32_t>(ssize));
    sd->fno = rpcNumber;
    sd->size = ssize;
    sd->recv = recv;
    sd->rsize = rsize;
    sd->pending = true;
    iop::WakeupThread(sd->base->thread_id);
    iop::iopRun();
    return 0;
}

// sceSifCheckStatRpc: non-zero while the last NOWAIT call has not been executed by the IOP.
inline std::int32_t sceSifCheckStatRpc(std::uint32_t client) {
    iop::SifServeData* const sd = client == sg2iop::kClient ? sg2BoundServer() : nullptr;
    return sd != nullptr && sd->pending ? 1 : 0;
}

// sceSifAllocIopHeap (boot ELF 0x0010DD70): FILEIO heap-service RPC 1, whose IOP handler is
// AllocSysMemory(0, size, 0). The reply is the block's IOP address, 0 when the heap is full.
inline std::uint32_t sceSifAllocIopHeap(std::uint32_t size) {
    return sg2iop::allocSysMemoryFirst(size);
}

// sceSifFreeIopHeap (boot ELF 0x0010DED8 -> 0x0010DE60): RPC 2, FreeSysMemory(addr).
// CHOICE: -1 for an address this heap did not hand out; iosFreeIopHeap discards the value.
inline std::int32_t sceSifFreeIopHeap(std::uint32_t addr) {
    return sg2iop::freeSysMemory(addr);
}

}  // namespace kernel
