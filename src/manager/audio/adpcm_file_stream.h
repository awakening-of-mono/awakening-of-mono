#pragma once

#include <cstdint>
#include <cstring>  // for std::memset
#include "adpcm_channel_struct.h"

// ADPCM next-voice seam (DEFINED in src/link/link_bridges.h): calls the PS2 code word an ADPCM
// pool record holds at +0x7C (_adpcmOpenReq's a2).
extern "C" std::int32_t aomcc_adpcmNextVoice(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                             std::int32_t a2, std::int32_t* outVoice, std::int32_t t0);

namespace manager {

extern int DldSysUndefSymbol;

// Exact port of adpcmGetNextReadChunk (RETAIL MANAGER 0x402DD9D0), unnamed FUN_402dd9d0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CF728 -- the hook gets the record's voice block and its
// result is not read; the next selector is the current one plus one
// UPGRADED: mods -- adpcmGetNextReadChunk is hookable
inline void adpcmGetNextReadChunk(::manager::AdpcmChannel* p, int32_t count, int32_t* outCount, int32_t* outEntry,
                                  int32_t* outCursor) {
    AOM_MOD_HOOK(adpcmGetNextReadChunk, p, count, outCount, outEntry, outCursor);
    using ::kernel::ps2mem::ps2ptr;
    const int32_t startSector = p->readSector;
    const uint32_t hook = static_cast<uint32_t>(p->readHook);
    const int32_t end = startSector + count;
    AdpcmFileHeader* const hdr = ps2ptr<AdpcmFile>(p->adpcmFile)->header.get();
    const int32_t size = hdr->sectorCount;

    if (hook != 0 && startSector < size && !(end < size)) {
        const uint32_t poolIdx =
            (cell::manager::adpcmChannels - static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p))) / 0x560u;
        int32_t sel = 0;  // sp+0, the hook's a3
        aomcc_adpcmNextVoice(hook, static_cast<int32_t>(poolIdx), size,
                             static_cast<int32_t>(reinterpret_cast<uintptr_t>(&p->openRequest)), &sel, p->readHookArg);
        uint64_t& flags = p->flags;
        sel = static_cast<int32_t>((flags >> ::manager::kAdpcmFileSelShift) & ::manager::kAdpcmFileSelMask) +
              1;  // 402dda9c overwrites the hook's selector
        uint32_t shFile = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_AdpcmFileDEFAULT"), shFile);
        if (shFile == static_cast<uint32_t>(DldSysUndefSymbol))  // 402ddaf4..b00 xor / movz
            shFile = 0;
        int32_t index;
        for (;;) {
            if (!(sel < 12))
                sel = 0;
            index = p->fileIndices[sel];  // sel 11 is the low word of flags
            if (index != 0)
                break;
            ++sel;
        }
        flags = (flags & ~(::manager::kAdpcmFileSelMask << ::manager::kAdpcmFileSelShift)) |
                (static_cast<uint64_t>(static_cast<uint32_t>(sel) & ::manager::kAdpcmFileSelMask)
                 << ::manager::kAdpcmFileSelShift);
        const uint32_t entry = ps2ptr<::kernel::SheetHeader>(shFile)->dataAdrs + static_cast<uint32_t>(index) * 20u;
        if (entry == p->adpcmFile) {
            *outCursor = ps2ptr<AdpcmFile>(entry)->header->loopStart + (end - size);
            *outCount = end - p->readSector;
        } else {
            *outCursor = ps2ptr<AdpcmFile>(entry)->header->loopStart;
            *outCount = size - p->readSector;
        }
        *outEntry = static_cast<int32_t>(entry);
        return;
    }

    if (startSector < size && !(end < size)) {
        *outCount = end - startSector;
        *outCursor = hdr->loopStart + (end - size);
        *outEntry = static_cast<int32_t>(p->adpcmFile);
        if (hdr->loop == 0)
            p->flags |= 1ull << 40;
        return;
    }
    *outCount = count;
    *outEntry = static_cast<int32_t>(p->adpcmFile);
    *outCursor = p->readSector + count;
}

// Exact port of adpcmQueueSectorReads (RETAIL MANAGER 0x402DDC18), unnamed FUN_402ddc18
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CF9B0 -- the 0x560 record's lists at +0x264..+0x27C
// UPGRADED: mods -- adpcmQueueSectorReads is hookable
inline void adpcmQueueSectorReads(::manager::AdpcmChannel* p, int32_t count) {
    AOM_MOD_HOOK(adpcmQueueSectorReads, p, count);
    using ::kernel::ps2mem::ps2ptr;
    p->flags |= 1ull << 34;
    while (count > 0) {
        int32_t sectors = 0, entry = 0, cursor = 0;  // sp+0/4/8
        adpcmGetNextReadChunk(p, count, &sectors, &entry, &cursor);
        int32_t wr = p->writePos;
        int32_t ringEnd = static_cast<int32_t>(p->iopBufferEnd);
        int32_t left = sectors;
        const int32_t curEntry = static_cast<int32_t>(p->adpcmFile);
        if (!(wr < ringEnd))
            __debugbreak();  // 402ddc80 break
        int32_t sector = p->readSector;
        while (left > 0) {
            int32_t room = ringEnd - wr;
            if (room < 0)
                room += 2047;
            int32_t chunk = room >> 11;
            if (left < chunk)
                chunk = left;
            if (!(chunk > 0))
                __debugbreak();  // 402ddcb4 break
            const uint32_t tail = p->queuedTail;
            AdpcmReadNode* const tailNode = ps2ptr<AdpcmReadNode>(tail);
            if (tail != 0 && tailNode->fileEntry == curEntry && tailNode->sector + tailNode->sectorCount == sector &&
                tailNode->dest + (tailNode->sectorCount << 11) == wr) {
                tailNode->sectorCount = tailNode->sectorCount + chunk;
            } else {
                uint32_t prev = 0;
                for (uint32_t n = p->issuedNodes; n != 0;) {
                    AdpcmReadNode* const doneNode = ps2ptr<AdpcmReadNode>(n);
                    const uint32_t next = doneNode->next;
                    const bool done =
                        doneNode->sectorCount == 0 || static_cast<uint32_t>(doneNode->status - 0xDEAF) < 2u;
                    if (done) {
                        doneNode->next = p->freeNodes;
                        p->freeNodes = n;
                        if (prev == 0)
                            p->issuedNodes = next;
                        else
                            ps2ptr<AdpcmReadNode>(prev)->next = next;
                    } else {
                        prev = n;
                    }
                    n = next;
                }
                const uint32_t n = p->freeNodes;
                AdpcmReadNode* const node = ps2ptr<AdpcmReadNode>(n);
                if (n != 0) {
                    p->freeNodes = node->next;
                    node->next = 0;
                }
                node->dest = wr;  // 402ddd64 beql slot / 402ddd78: page 0 when the list is empty
                node->sector = sector;
                node->sectorCount = chunk;
                node->fileEntry = curEntry;
                node->next = 0;
                const uint32_t last = p->queuedTail;
                if (last == 0)
                    p->queuedNodes = n;
                else
                    ps2ptr<AdpcmReadNode>(last)->next = n;
                p->queuedTail = n;
            }
            const int32_t newWr = p->writePos + (chunk << 11);
            const int32_t newSector = p->readSector + chunk;
            ringEnd = static_cast<int32_t>(p->iopBufferEnd);
            p->writePos = newWr;
            p->readSector = newSector;
            if (newWr == ringEnd)
                p->writePos = static_cast<int32_t>(p->iopBuffer);
            left -= chunk;
            sector = p->readSector;
            wr = p->writePos;
        }
        count -= sectors;
        p->adpcmFile = static_cast<uint32_t>(entry);
        p->readSector = cursor;
    }
}

}  // namespace manager

// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace manager {

extern "C" {
// Boot ELF 0x0010DDE0, rule-4(a) host equivalent in link/link_globals.cpp.  All three
// arguments are stored with `sw` into the 12-byte SIF RPC request block, and the result is
// the 4-byte reply -- so every one is a word, and none of them is a host pointer.
uint32_t sceSifAllocSysMemory(int32_t type, uint32_t size, uint32_t param);
// Boot ELF 0x00102830, body in link/link_globals.cpp.  a0 is a 32-bit IOP address that
// 00102888 stores with `sw`, so the parameter is a word and not a host pointer; v0 is the
// slot index, or -1 when the block is null or the 256-slot list is full.
int32_t LoaderSysEntryExternalIopMemoryList(uint32_t block);
}

// Exact port of adpcmFileInit (RETAIL MANAGER 0x402DE8E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0340 -- 0x560 records; in CD-boot mode the IOP buffer is zeroed
// Name invented: not in the binary
// UPGRADED: mods -- adpcmFileInit is hookable
inline void adpcmFileInit() {
    AOM_MOD_HOOK(adpcmFileInit);
    ::manager::AdpcmChannel* const pool = ::adpcmChannels();
    int32_t* const bufSize = &adpcmBufferSize();
    std::memset(pool, 0, 0x1020);
    uint32_t streamParam = 0x001E0000u;
    for (int32_t i = 0; i < 3; ++i) {
        ::manager::AdpcmChannel* const s0 = &pool[i];
        ::kernel::Sg2ExStAdpcmWorkClear(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&s0->adpcmWork)), 0);
        const uint32_t iop = sceSifAllocSysMemory(0, static_cast<uint32_t>(*bufSize), 0);
        s0->iopBuffer = iop;  // 402de974, the bne's delay slot
        if (iop == 0)
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errAdpcmIopBufAlloc)));
        s0->spuBuffer = streamParam;
        s0->iopBufferEnd = s0->iopBuffer + static_cast<uint32_t>(*bufSize);
        LoaderSysEntryExternalIopMemoryList(s0->iopBuffer);
        s0->queuedTail = 0;
        s0->queuedNodes = 0;
        s0->issuedNodes = 0;
        s0->freeNodes = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&s0->readNodes[0]));
        uint32_t link = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&s0->readNodes[18].next));
        uint32_t node = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&s0->readNodes[19]));
        for (int32_t k = 18; k >= 0; --k, link -= 24, node -= 24)
            *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(link)) = node;
        s0->readNodes[19].next = 0;  // 402de9e4, the beq's delay slot
        if (adpcmBoot() != 0) {
            void* const zero = ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(*bufSize), 16);
            std::memset(zero, 0, static_cast<size_t>(*bufSize));
            ::kernel::iosEE2IopRequest(static_cast<int32_t>(reinterpret_cast<uintptr_t>(zero)),
                                       *reinterpret_cast<int32_t*>(&s0->iopBuffer), *bufSize);
            while (::kernel::iosEE2IopEndChk() == 0) {
            }
            ::kernel::iosFree(zero);
        }
        streamParam += 0x8000;
    }
}

}  // namespace manager
