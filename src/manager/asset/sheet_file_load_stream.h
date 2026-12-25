#pragma once
#include <cstdint>
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstddef>
#include <cstring>
#include <vector>

extern "C" std::int32_t aomcc_sheet_execLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                     std::int32_t a2);
// Class-word seams for the 40125898 / 40125928 `jalr`s, also defined in link/link_bridges.h.
extern "C" std::int32_t aomcc_sheet_execEntryLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                          std::int32_t a2);
extern "C" void aomcc_sheet_execSegInitCallback(std::uint32_t ps2CodeWord, std::int32_t a0);

namespace manager {

// Exact port of sheetFileLoadStream (RETAIL MANAGER 0x402E3300)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D54C8 -- a sub-record header is one 20-byte read whose 5th word is a skip
// UPGRADED: mods -- sheetFileLoadStream is hookable
inline void sheetFileLoadStream(std::int32_t stream, std::int32_t resolveArg) {
    AOM_MOD_HOOK(sheetFileLoadStream, stream, resolveArg);
    using ::kernel::ps2mem::ps2ptr;
    // F is the s8 frame (s8+0 .. s8+132). The entry callbacks receive pointers into it, so it lives
    // in PS2 memory. The servicer thread is the only caller and no callee re-enters this function.
    static const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(34 * 4, 0x40);
    std::int32_t* const F = reinterpret_cast<std::int32_t*>(s_frame);
    std::memset(F, 0, 34 * 4);
    static std::uintptr_t s_sub = 0;
    static std::size_t s_subCap = 0;
    F[25] = resolveArg;

    sheetFsDataRead(stream, &F[20], 4);
    const std::int32_t modCount = F[20];
    // Two allocas (`srl`, a logical shift): a 16-byte record per module and align16(modCount*4)
    // bytes of residency flags. Neither address is stored into PS2 memory.
    std::vector<std::int32_t> modTable(
        static_cast<std::size_t>((static_cast<std::uint32_t>((modCount - 1) * 16 + 16)) / 4u));
    std::vector<std::int32_t> resident(
        static_cast<std::size_t>((static_cast<std::uint32_t>(((modCount - 1) * 4 + 19)) & ~15u) / 4u));
    F[26] = 0;
    sheetFsDataRead(stream, modTable.data(), (modCount - 1) * 16 + 16);

    // PASS 1: per-module presence + load.
    if (modCount > 0) {
        do {
            const std::int32_t i = F[26];
            F[26] = i + 1;
            const std::int32_t sheetId = modTable[i * 4 + 0];
            const std::int32_t dataId = modTable[i * 4 + 1];
            std::int32_t obj = sheetMgrSearchSheetDataObj(sheetId, dataId);
            if (obj != 0) {
                sheetFsSkipRead(stream, modTable[i * 4 + 2]);
                resident[i] = 1;
            } else {
                resident[i] = 0;
                sheetFsDataRead(stream, &F[21], 4);  // name length
                sheetFsDataRead(stream, &F[22], 4);  // blob size
                // The name is read only to advance the stream.
                std::vector<std::uint8_t> nameBuf(static_cast<std::size_t>(static_cast<std::uint32_t>(F[21] + 15) >> 4)
                                                  << 4);
                sheetFsDataRead(stream, nameBuf.data(), F[21]);

                const std::int32_t blob = static_cast<std::int32_t>(
                    reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(sheetFilePtn(),  // retail .bss+0xA530
                                                                              static_cast<std::size_t>(F[22]), 16)));
                sheetFsDataRead(stream, reinterpret_cast<void*>(static_cast<std::uintptr_t>(blob)), F[22]);

                std::int32_t header = sheetHeaderObjSearchSheetId(sheetId);
                if (header == 0) {
                    const std::uint32_t nameA1 = sheetIdToName(sheetId);
                    ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                                      cell::manager::errLoadSegIndexSheetNotFound)),
                                                  reinterpret_cast<const char*>(static_cast<std::uintptr_t>(nameA1)));
                }
                obj = aomcc_sheet_execLoadCallback(
                    static_cast<std::uint32_t>(sheetFileCompletion()),  // retail .bss+0xA52C
                    blob, F[22], ps2ptr<SheetTypeDescriptor>(static_cast<std::uint32_t>(header))->owner);
                sheetMgrAddSegInitList(obj);
            }
            sheetMgrAddSegLoadList(obj);
        } while (F[26] < modCount);
    }
    sheetMgrResolve(F[25]);
    F[26] = 0;

    // PASS 2: per-module sub-record init, in TOC order.
    if (modCount > 0) {
        F[27] = modCount;
        do {
            const std::int32_t i = F[26];
            // Record word 3 is the payload size; zero skips the record.
            const std::int32_t payload = modTable[i * 4 + 3];
            if (payload != 0) {
                if (resident[i] != 0) {
                    // The beql's delay slot is nullified, so a1 still holds the payload size.
                    sheetFsSkipRead(stream, payload);
                } else {
                    sheetFsDataRead(stream, &F[23], 4);  // sub-record count
                    sheetFsDataRead(stream, &F[24], 4);  // header size
                    const std::int32_t sheetId = modTable[i * 4 + 0];
                    const std::int32_t dataId = modTable[i * 4 + 1];
                    // The header is read only as the %s argument of the error report below.
                    std::vector<std::uint8_t> hdrBuf(
                        static_cast<std::size_t>(static_cast<std::uint32_t>(F[24] + 15) >> 4) << 4);
                    sheetFsDataRead(stream, hdrBuf.data(), F[24]);

                    const std::int32_t obj = sheetMgrSearchSheetDataObj(sheetId, dataId);
                    if (obj == 0) {
                        const std::uint32_t nameA1 = sheetIdToName(sheetId);
                        ::kernel::iosJumpRecoverPoint(
                            ::kernel::ps2mem::ps2ptr<const char>(
                                static_cast<std::uint32_t>(cell::manager::errLoadSegIndexSdobjNotFound)),
                            reinterpret_cast<const char*>(static_cast<std::uintptr_t>(nameA1)),
                            reinterpret_cast<const char*>(hdrBuf.data()), dataId);
                    }
                    const std::int32_t dataObj = ps2ptr<SheetModule>(static_cast<std::uint32_t>(obj))->desc;
                    // 402E35DC is the delay slot of a plain blez: read even when the loop is skipped.
                    const std::int32_t desc = static_cast<std::int32_t>(
                        ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(dataObj))->type.addr);
                    if (F[23] > 0) {
                        std::int32_t k = 0;
                        do {
                            // F[0..4]: index multiplier, entry index, sub length, callee size, trailing skip.
                            sheetFsDataRead(stream, &F[0], 20);
                            const std::int32_t stride = static_cast<std::int32_t>(
                                ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(desc))->recordSize);
                            const std::int32_t entry =
                                static_cast<std::int32_t>(
                                    ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(desc))->entries) +
                                F[1] * static_cast<std::int32_t>(sizeof(::kernel::SheetTypeEntry));
                            const std::int32_t entryOff =
                                ps2ptr<::kernel::SheetTypeEntry>(static_cast<std::uint32_t>(entry))->fieldOffset;
                            const std::int32_t entryFn =
                                ps2ptr<::kernel::SheetTypeEntry>(static_cast<std::uint32_t>(entry))->loadFunc;
                            // 402E3618 `mult t0,t0,a1` is the R5900 three-operand form: t0 = stride * F[0].
                            const std::int32_t slot =
                                static_cast<std::int32_t>(
                                    ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(dataObj))->dataAdrs) +
                                stride * F[0] + entryOff;

                            const std::size_t subLen =
                                static_cast<std::size_t>(static_cast<std::uint32_t>(F[2] + 15) >> 4) << 4;
                            if (subLen > s_subCap) {
                                s_sub = ::kernel::ps2mem::createPartition(subLen, 0x10);
                                s_subCap = subLen;
                            }
                            std::uint8_t* const subBuf = reinterpret_cast<std::uint8_t*>(s_sub);
                            F[9] = F[3];
                            F[8] = stream;
                            F[10] = 0;
                            sheetFsDataRead(stream, subBuf, F[2]);
                            if (F[4] != 0)
                                sheetFsSkipRead(stream, F[4]);

                            if (entryFn != 0 && sheetMgrCheckSegInitList(obj) != 0) {
                                F[14] = F[0];
                                F[15] = entryOff;
                                F[13] = dataObj;
                                F[12] = static_cast<std::int32_t>(
                                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&F[8])));
                                F[16] = F[3];
                                ps2ptr<::kernel::SheetEntryLoadSlot>(static_cast<std::uint32_t>(slot))->size = F[3];
                                const std::int32_t r = aomcc_sheet_execEntryLoadCallback(
                                    static_cast<std::uint32_t>(entryFn),
                                    static_cast<std::int32_t>(
                                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&F[12]))),
                                    static_cast<std::int32_t>(
                                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(subBuf))),
                                    F[9]);
                                ps2ptr<::kernel::SheetEntryLoadSlot>(static_cast<std::uint32_t>(slot))->result = r;
                            }
                            // Whatever the callee did not consume is skipped.
                            const std::int32_t remain = F[9] - F[10];
                            if (remain != 0)
                                sheetFsSkipRead(stream, remain);
                            ++k;
                        } while (k < F[23]);
                    }
                }
            }
            F[26] = F[26] + 1;
        } while (F[26] < F[27]);
    }

    // --------------------------------------- PASS 3: run each queued segment's init entry point
    {
        std::int32_t node = sheetMgrGetSegInitHeader();
        if (node != 0) {
            std::int32_t rec = ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->owner;
            for (;;) {
                const std::int32_t fn = static_cast<std::int32_t>(
                    ps2ptr<::kernel::SheetType>(
                        static_cast<std::uint32_t>(ps2ptr<SheetTypeDescriptor>(static_cast<std::uint32_t>(rec))->desc))
                        ->initFunc);
                if (fn != 0) {
                    aomcc_sheet_execSegInitCallback(static_cast<std::uint32_t>(fn),
                                                    ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->desc);
                }
                node = ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->nextInit;
                if (node == 0)
                    break;
                rec = ps2ptr<SheetModule>(static_cast<std::uint32_t>(node))->owner;
            }
        }
    }

    // ------------------------------- PASS 4: bump every loaded segment's reference count, and
    //                                 every resolved entry's target's reference count with it
    {
        std::int32_t seg = sheetMgrGetSegLoadHeader();
        if (seg == 0)
            return;
        // The 10-bit reference count is bits 29..20 of the +0x44 word.
        const std::int32_t keepMask = ~(kSheetModuleRefCountMask << kSheetModuleRefCountShift);
        extern int DldSysUndefSymbol;

        do {
            std::int32_t refWord = ps2ptr<SheetModule>(static_cast<std::uint32_t>(seg))->flags;
            const std::int32_t segData = ps2ptr<SheetModule>(static_cast<std::uint32_t>(seg))->desc;

            std::int32_t refCnt = static_cast<std::int32_t>(static_cast<std::uint32_t>(refWord) << 2) >> 22;
            if (refCnt < 511) {
                refWord =
                    (refWord & keepMask) | ((((refCnt + 1) & kSheetModuleRefCountMask)) << kSheetModuleRefCountShift);
                ps2ptr<SheetModule>(static_cast<std::uint32_t>(seg))->flags = refWord;
            } else {
                ::kernel::iosJumpRecoverPoint(
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSegRefOver)),
                    reinterpret_cast<const char*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                        *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                            ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segData))->type.addr)))))),
                    reinterpret_cast<const char*>(static_cast<std::uintptr_t>(
                        static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(segData))))));
            }

            const std::int32_t entCount = static_cast<std::int32_t>(
                ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segData))->entryCount);
            if (entCount > 0) {
                std::int32_t k = 0;
                std::int32_t entOff = 0;
                do {
                    const std::int32_t ent =
                        static_cast<std::int32_t>(
                            ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segData))->entries) +
                        entOff;
                    const std::int32_t flags = ps2ptr<SheetModuleEntry>(static_cast<std::uint32_t>(ent))->flags;
                    const std::int32_t kind = (flags >> kSheetEntryLanguageShift) & kSheetEntryLanguageMask;
                    if (kind != 0 && kind != ::sheetFsLanguageCode) {
                        ++k;
                        entOff += 12;
                        continue;
                    }
                    // The resolved target is rejected when it is 0 or the DldSysUndefSymbol sentinel.
                    const std::int32_t raw = ps2ptr<SheetModuleEntry>(static_cast<std::uint32_t>(ent))->sheet;
                    const std::int32_t target = (raw != 0 && raw != DldSysUndefSymbol) ? raw : 0;
                    if (target == 0 || (((flags >> 10) & 1) != 0)) {
                        ++k;
                        entOff += 12;
                        continue;
                    }
                    const std::int32_t holder = static_cast<std::int32_t>(
                        ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(target))->owner);
                    const std::int32_t hRefWord = ps2ptr<SheetModule>(static_cast<std::uint32_t>(holder))->flags;
                    if (((hRefWord >> 19) & 1) != 0) {
                        ++k;
                        entOff += 12;
                        continue;
                    }
                    const std::int32_t hRefCnt =
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(hRefWord) << 2) >> 22;
                    if (hRefCnt < 511) {
                        ps2ptr<SheetModule>(static_cast<std::uint32_t>(holder))->flags =
                            (hRefWord & keepMask) |
                            ((((hRefCnt + 1) & kSheetModuleRefCountMask)) << kSheetModuleRefCountShift);
                    } else {
                        const std::int32_t hData = ps2ptr<SheetModule>(static_cast<std::uint32_t>(holder))->desc;
                        ::kernel::iosJumpRecoverPoint(
                            ::kernel::ps2mem::ps2ptr<const char>(
                                static_cast<std::uint32_t>(cell::manager::errSegRefOver)),
                            reinterpret_cast<const char*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                                *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                                    ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(hData))->type.addr)))))),
                            reinterpret_cast<const char*>(static_cast<std::uintptr_t>(
                                static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(hData))))));
                    }
                    ++k;
                    entOff += 12;
                } while (k < entCount);
            }
            seg = ps2ptr<SheetModule>(static_cast<std::uint32_t>(seg))->nextLoad;
        } while (seg != 0);
    }
}

}  // namespace manager
