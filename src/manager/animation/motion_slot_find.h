#pragma once

#include <cstdint>
#include "../../kernel/isys/strhash_resolve.h"  // MotionKind_ALWAYS import resolve (reloc-trap fix)
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of findMotionSlotByKind (RETAIL MANAGER 0x40253138)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024E8B8 -- the motion slot record is 0x4C bytes, not 0x44
// 3 args (the original PS2 ABI).
// UPGRADED: mods -- findMotionSlotByKind is hookable
// NON-INLINE (this header is in exactly one TU, main.cpp via link_bridges.h) so it
// emits the external `?findMotionSlotByKind@manager@@YAHHHH@Z` symbol resolveAndCopyMotionSlot's
// block-scope extern decl demands.
int32_t findMotionSlotByKind(int32_t slotTableRef, int32_t kind, int32_t startIdx) {
    AOM_MOD_HOOK(findMotionSlotByKind, slotTableRef, kind, startIdx);
    extern int32_t DldSysUndefSymbol;
    const int32_t SENT = DldSysUndefSymbol;  // ISys null-node sentinel
    // t4 = &MotionKind_ALWAYS (R_MIPS_HI16/LO16 sect-0 import — see the
    // reloc-trap header note); NULLMOT = *(t4) = the ALWAYS motion-kind (wildcard row value).
    // hasAlways=false (import unregistered) -> the wildcard compare is a no-match.
    uint32_t kindCell = 0;
    {
        static uint32_t s_cachedCell = 0;  // lazy, idempotent (same as sad_MotionKindAlways)
        if (s_cachedCell == 0) {
            uint32_t a = 0;
            if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("MotionKind_ALWAYS"), a))
                s_cachedCell = a;
        }
        kindCell = s_cachedCell;
    }
    const bool hasAlways = (kindCell != 0);
    const int32_t NULLMOT =
        hasAlways ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(kindCell))) : 0;

    const uint32_t tableWord =
        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slotTableRef)));  // word = *(a0)

    // ---- block 1: resolve a1 = node data-ptr from a0's word ----
    int32_t resolvedNode;
    {
        uint32_t off = tableWord & ::kernel::ps2mem::kBackRefOffsetMask;
        resolvedNode =
            (off != 0)
                ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slotTableRef - static_cast<int32_t>(off)))
                : 0;
        if (resolvedNode != 0)
            resolvedNode = (resolvedNode == SENT)
                               ? 0
                               : static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                                          static_cast<uint32_t>(resolvedNode))
                                                          ->dataAdrs);
    }
    int32_t nodes = resolvedNode;  // resolved node
    if (nodes == 0)
        return 0;

    // ---- block 2: resolve a0 = entry count from the same word ----
    int32_t entryCount;
    {
        uint32_t off = tableWord & ::kernel::ps2mem::kBackRefOffsetMask;
        entryCount =
            (off != 0)
                ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slotTableRef - static_cast<int32_t>(off)))
                : 0;
        if (entryCount != 0)
            entryCount = (entryCount == SENT)
                             ? 0
                             : static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
                                                        static_cast<uint32_t>(entryCount))
                                                        ->count);  // entry count
    }
    const int32_t t2 = kind;

    if (t2 != 0) {
        // ---- search loop ----
        if (entryCount == 0)
            return 0;                        // count==0 -> 0
        int32_t remaining = entryCount - 1;  // t0 = count-1
        // a2(result) = node + startIdx*8 + 4 ; walks +0x4C per iter
        int32_t slotResult = nodes + (startIdx << 3) + 4;
        int32_t entry = nodes;
        for (;;) {
            uint32_t w =
                static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(entry)));  // *(a3)
            uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
            int32_t node =
                (off != 0)
                    ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(entry - static_cast<int32_t>(off)))
                    : 0;
            int32_t resolved;
            if (node == 0 || node == SENT) {
                resolved = 0;
            } else {
                const ::kernel::SheetHeader* const hdr =
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(node));
                int32_t dataAdrs = static_cast<int32_t>(hdr->dataAdrs);
                int32_t recordSize = static_cast<int32_t>(hdr->type->recordSize);
                resolved = dataAdrs + static_cast<int32_t>((w >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                           ::kernel::ps2mem::kBackRefIndexMask) *
                                          recordSize;
            }
            if (hasAlways && resolved == NULLMOT)
                return slotResult;
            if (resolved == t2)
                return slotResult;  // bnel v1,t2 false -> v0=a2
            remaining--;
            entry += 0x4c;
            slotResult += 0x4c;
            if (remaining == -1)
                return 0;  // bne t0,-1 false -> v0=0
        }
    } else {
        int32_t tableBytes = (entryCount << 2);
        tableBytes = tableBytes + entryCount;
        tableBytes = tableBytes << 2;
        tableBytes = tableBytes - entryCount;
        tableBytes = tableBytes << 2;
        int32_t lastEntry = (nodes + tableBytes) - 0x4c;
        uint32_t w =
            static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(lastEntry)));  // t0 = *(a3')
        uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t node =
            (off != 0)
                ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(lastEntry - static_cast<int32_t>(off)))
                : 0;
        int32_t resolved;
        if (node == 0 || node == SENT) {
            resolved = 0;
        } else {
            const ::kernel::SheetHeader* const hdr =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(node));
            int32_t dataAdrs = static_cast<int32_t>(hdr->dataAdrs);
            int32_t recordSize = static_cast<int32_t>(hdr->type->recordSize);
            resolved = dataAdrs + static_cast<int32_t>((w >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                       ::kernel::ps2mem::kBackRefIndexMask) *
                                      recordSize;
        }
        if (!hasAlways || resolved != NULLMOT)
            return 0;
        return lastEntry + (startIdx << 3) + 4;
    }
}

}  // namespace manager
