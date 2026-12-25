#pragma once
#include "../kernel_decls.h"
#include <cstring>      // sprBlockCopy (std::memcpy)
#include <cstdio>       // loadersys file backend (fopen/fread/fwrite/fclose)
#include <sys/types.h>  // _stat64 (LoaderSysGetstat)
#include <sys/stat.h>
#include "../sound/sg2_iop_backend.h"      // sceSifAllocIopHeap / sceSifFreeIopHeap (the IOP heap)
#include "../sound/iop/iop_ram_backend.h"  // iosEE2IopRequest writes IOP RAM

namespace kernel {
// Host equivalent of iosGetCpuRapCountPar1Int (PREVIEW KERNEL 0x40000CC0)
inline float iosGetCpuRapCountPar1Int() {
    return 0.0f;
}

// Host equivalent of iosEE2IopRequest (PREVIEW KERNEL 0x40000F40)
// The sceSifSetDma of {eeSrc, iopDst, size} completes before the sceSifDmaStat loop exits, so the
// copy is synchronous. UNRECOVERABLE: the bytes past `size` up to the next quadword, which the
// DMA also moves. CHOICE: exactly `size` bytes; tie-breaker: the tail is the EE buffer's stale
// content either way. The binary returns FlushCache(0)'s v0, which every caller discards; 0 is kept.
inline int32_t iosEE2IopRequest(int32_t eeSrc, int32_t iopDst, int32_t size) {
    if (size > 0)
        iop::iopWrite(static_cast<std::uint32_t>(iopDst),
                      ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(eeSrc)),
                      static_cast<std::uint32_t>(size));
    return 0;
}

// Host equivalent of iosNetRecv (PREVIEW KERNEL 0x40005148)
inline int32_t iosNetRecv(int32_t /*sock*/, void* /*buf*/, int32_t /*size*/) {
    return 0;
}
// Host equivalent of iosNetRecvMsg (PREVIEW KERNEL 0x40004E30)
// Same family as iosNetRecv above (106 instructions): both arms are the IOP (sceInet import or
// a sect-11 request block through sceSifCallRpc), so no host transport answers either.
inline int32_t iosNetRecvMsg(int32_t /*sock*/, void* /*buf*/, int32_t /*size*/) {
    return 0;
}
// Host equivalent of iosNetRecvMsgWithStateCallback (PREVIEW KERNEL 0x40005360)
inline int32_t iosNetRecvMsgWithStateCallback(int32_t /*s*/, void* /*b*/, int32_t /*sz*/, void* /*cb*/) {
    return 0;
}
// Host equivalent of iosNetSend (PREVIEW KERNEL 0x40005270)
// Same family as iosNetRecv above (60 instructions, 0x40005270..0x4000535C): boot mode selects
// sceInetSend (indexed off a 0x44-stride descriptor table) or the sect-11 RPC marshal path.
inline int32_t iosNetSend(int32_t /*sock*/, const void* /*data*/, int32_t /*size*/) {
    return 0;
}

// Host equivalent of iosKeybdGetInfo (PREVIEW KERNEL 0x4001DD78)
inline int32_t iosKeybdGetInfo(void* /*infoOut*/) {
    return 0;
}

// Host equivalent of iosNetOpen (PREVIEW KERNEL 0x400055C0)
// The four remaining iosNet* members (Recv/RecvMsg/RecvMsgWithStateCallback/Send) stay
inline int32_t iosNetOpen(const char* /*name*/) {
    return -1; /* no SIF RPC transport */
}

// Host equivalent of iosKeybdSetCallBackFunc (PREVIEW KERNEL 0x4001DD30)
inline std::int32_t iosKeybdSetCallBackFunc(void* /*cb*/) {
    return 0;  // IOP keyboard driver never becomes ready on the host; see above
}

// Host equivalent of iosMouseSetCallBackFunc (PREVIEW KERNEL 0x4001E080)
inline std::int32_t iosMouseSetCallBackFunc(void* /*cb*/) {
    return 0;  // IOP mouse driver never becomes ready on the host; see above
}

// Host equivalent of iosLoadIopModule (PREVIEW KERNEL 0x4001D928)
inline int32_t iosLoadIopModule(const char* /*path*/, const char* /*moduleArg*/, int32_t /*arg3*/, int32_t /*arg4*/) {
    return -1;  // no IOP, so no module id -- the binary's own open-failure value
}

// Host equivalent of sceCdGetError (PREVIEW KERNEL 0x400329D8)
inline int32_t sceCdGetError() {
    return 0; /* no CD errors on PC filesystem */
}

// Host equivalent of sceCdRead (RETAIL KERNEL 0x40034158)
// The host has no disc sectors: files load through the loadersys backend. CHOICE: 1, the
// command-accepted value, so cdFillReadRing's `bne v0,s7` (s7 = 1) retry loop does not spin.
inline int sceCdRead(uint32_t /*lsn*/, uint32_t /*sectors*/, void* /*buffer*/, void* /*mode*/) {
    return 1;
}

// Host equivalent of sceCdReadIOPm (PREVIEW KERNEL 0x40032880)
inline int sceCdReadIOPm(uint32_t lsn, uint32_t sectors, void* buffer, void* mode) {
    (void)lsn;
    (void)sectors;
    (void)buffer;
    (void)mode;
    return 1;  // Return success
}

// Host equivalent of sceCdStatus (RETAIL KERNEL 0x40034528)
// CHOICE: 2, SCECdStatSpin (disc spinning, ready); not the binary's -1 RPC-bind failure, which
// cdFillReadRing's status polls would read as an error.
inline int sceCdStatus() {
    return 2;
}

inline int32_t sceCdDiskReady(int32_t /*mode*/) {
    return 2;  // same "always ready" status sceCdStatus() returns above, so both retry loops
               // (status_check_loop's `bne v0,s6` with s6==2, and the disk-ready wait loop) fall
               // through immediately instead of spinning on a disc that will never appear.
}

inline int32_t sceCdSearchFile(void* /*fp*/, const char* /*path*/) {
    return 1;
}

inline int32_t sceCdSync(int32_t mode) {
    if (mode == 0)
        getThreadSystem().WaitCdSync();
    return 0;
}

// Host stand-in for the GS IMR register behind the GsGetIMR / GsPutIMR syscalls. CHOICE: 0x7F00, the
// GS reset value (all five interrupt sources masked); nothing on the host reads the mask.
inline int hostGsImr = 0x7F00;

// Host equivalent of sceGsGetIMR (RETAIL KERNEL 0x400340F8)
inline int sceGsGetIMR() {
    return hostGsImr;
}

// Host equivalent of sceGsPutIMR (RETAIL KERNEL 0x400340B8)
inline int sceGsPutIMR(int mask) {
    const int previous = hostGsImr;
    hostGsImr = mask;
    return previous;
}

// Host equivalent of isceGsPutIMR (RETAIL KERNEL 0x40034118)
inline int isceGsPutIMR(int mask) {
    const int previous = hostGsImr;
    hostGsImr = mask;
    return previous;
}

inline void DelayThread(uint32_t usec) {
    getThreadSystem().DelayThread(usec);
}

// FlushCache -- the EE-kernel cache-writeback import at 0x40107260.  It is NOT a KERNEL.XFF
extern "C" void FlushCache(int32_t /*mode*/) {}

extern "C" int32_t LoaderSysFOpen(const char* path, int32_t mode, int32_t perms);
extern "C" int32_t LoaderSysFRead(int32_t fd, void* buf, int32_t len);
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void* buf, int32_t len);
extern "C" int32_t LoaderSysFClose(int32_t fd);
extern "C" int32_t LoaderSysGetstat(const char* path, void* statOut);
extern "C" int64_t LoaderSysFSeek64(int32_t fd, uint64_t offset, int32_t whence);

// Host equivalent of sprBlockCopy (PREVIEW KERNEL 0x40000FC0)
// Name invented: not in the binary
inline void sprBlockCopy(void* dst, const void* src, std::size_t byteSize) {
    const std::size_t quadwords = byteSize >> 4;
    if (quadwords == 0 || dst == nullptr || src == nullptr) {
        return;  // 40000FCC sltiu/bne guards the zero-length case
    }
    // The heap's garbage collection moves a block down by less than its size.
    std::memmove(dst, src, quadwords << 4);
}

// Host equivalent of iosKeybdInit (PREVIEW KERNEL 0x4001DCF8)
// Partner of iosKeybdSetCallBackFunc above -- one IOP keyboard driver, shared READY cell
inline void iosKeybdInit() { /* IOP RPC keyboard bring-up — SDL replaces; see above */ }

// Host equivalent of iosMouseInit (PREVIEW KERNEL 0x4001E058)
// Partner of iosMouseSetCallBackFunc above -- one IOP mouse driver, shared READY cell
inline void iosMouseInit() { /* IOP RPC mouse bring-up — SDL replaces; see above */ }

// Host equivalent of iosNetClose (PREVIEW KERNEL 0x40005528)
inline void iosNetClose(int32_t /*sock*/) { /* rule 4(a): IOP sceInet / SIF RPC, see above */ }

// Host equivalent of IosCdvdManagerSimulation (PREVIEW KERNEL 0x400091D0)
inline void IosCdvdManagerSimulation() { /* file_backend replaces CDVD */ }

// Host equivalent of iosMemToSprDmaAdrCopy (PREVIEW KERNEL 0x40006230)
inline void iosMemToSprDmaAdrCopy(const void* madr, uint32_t qwc, uint32_t sadr) {
    // ch9 CHCR = 0x101 -> STR | DIR=1, i.e. main memory -> scratchpad.
    uint8_t* const spr = ps2mem::ps2ptr<uint8_t>(sadr);
    std::memcpy(spr, madr, static_cast<size_t>(qwc) * 16u);
    getIsysManager().carryGroupHeaders(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr)),
                                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(madr)), qwc * 16u);
}

// Host equivalent of iosSprToMemDmaAdrCopy (PREVIEW KERNEL 0x40006298)
inline void iosSprToMemDmaAdrCopy(void* madr, uint32_t qwc, uint32_t sadr) {
    // ch8 CHCR = 0x100 -> STR with DIR clear, i.e. scratchpad -> main memory.
    const uint8_t* const spr = ps2mem::ps2ptr<const uint8_t>(sadr);
    std::memcpy(madr, spr, static_cast<size_t>(qwc) * 16u);
    getIsysManager().carryGroupHeaders(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(madr)),
                                       static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr)), qwc * 16u);
}

// Host equivalent of iosDI (PREVIEW KERNEL 0x40000D38)
// Rule 4(a): EE-kernel DIntr plus a nesting count only iosDI/iosEI touch, kept to assert the interrupt
// state DIntr returns.
inline void iosDI() { /* EE-kernel DIntr, nesting-counted; iosEI must stay symmetric */ }

// Host equivalent of iosEI (PREVIEW KERNEL 0x40000DB0)
// Rule 4(a): EE-kernel EIntr once that count returns to 0, asserting the interrupt state EIntr returns.
inline void iosEI() { /* EE-kernel EIntr, nesting-counted; iosDI must stay symmetric */ }

}  // namespace kernel

#include "iop_heap.h"
#include "ee_libm.h"
#include "ios_platform.h"
