#pragma once

#include <cstdint>
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of sheetFsLoadRootSegmentDone (PREVIEW MANAGER 0x402D6108)
// Name invented: not in the binary
// UPGRADED: mods -- sheetFsLoadRootSegmentDone is hookable
inline void sheetFsLoadRootSegmentDone(std::int32_t stream) {
    AOM_MOD_HOOK(sheetFsLoadRootSegmentDone, stream);
    sheetFileLoadStream(stream, 1);
}

// Exact port of sheetFsLoadSegmentIndexDone (PREVIEW MANAGER 0x402D60F0)
// Name invented: not in the binary
// UPGRADED: mods -- sheetFsLoadSegmentIndexDone is hookable
inline void sheetFsLoadSegmentIndexDone(std::int32_t stream) {
    AOM_MOD_HOOK(sheetFsLoadSegmentIndexDone, stream);
    sheetFileLoadStream(stream, 1);
}

// Exact port of sheetFsLoadStageTexDone (PREVIEW MANAGER 0x402D6120)
// Name invented: not in the binary
// UPGRADED: mods -- sheetFsLoadStageTexDone is hookable
inline void sheetFsLoadStageTexDone(std::int32_t stream) {
    AOM_MOD_HOOK(sheetFsLoadStageTexDone, stream);
    sheetFileLoadStream(stream, 0);
}

}  // namespace manager

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <vector>

// The _StageSegDef load-word seam, defined in link/link_bridges.h.
extern "C" std::int32_t aomcc_sheet_execMapEntryLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0,
                                                             std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                                             std::int32_t t0, std::int32_t t1, std::int32_t t2);

namespace manager {

// Exact port of sheetFileMapLoadCallback (RETAIL MANAGER 0x402E38D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D5AC8 -- 12-byte record headers; a data record reads a
// 16-byte block (data id, blob size, bytes to skip, payload size) and skips before the payload
// UPGRADED: mods -- sheetFileMapLoadCallback is hookable
inline void sheetFileMapLoadCallback(std::int32_t stream) {
    AOM_MOD_HOOK(sheetFileMapLoadCallback, stream);
    // s8+0..s8+95: the record header, the data block, the stream descriptor at +32 and the two handler
    // argument blocks at +48 / +80. The handler stores and reads them as PS2 words.
    static thread_local const std::uintptr_t s_F = ::kernel::ps2mem::createPartition(96, 0x10);
    std::int32_t* const W = reinterpret_cast<std::int32_t*>(s_F);
    const std::uint32_t base = static_cast<std::uint32_t>(s_F);
    static thread_local std::uintptr_t s_blob = 0;
    static thread_local std::size_t s_blobCap = 0;
    std::uint8_t drain[4096] = {};  // s8+112

    const std::int32_t count = sheetFileMapCount();
    if (count <= 0)
        return;
    std::int32_t stageSegDef = 0;
    std::int32_t texSegDef = 0;
    ::kernel::isysSearchSymbol(&stageSegDef, ::kernel::MakeStrHashValue("_StageSegDef"));
    ::kernel::isysSearchSymbol(&texSegDef, ::kernel::MakeStrHashValue("_TexSegDef"));
    const std::int32_t mapArg = sheetFileMapArg();

    for (std::int32_t i = 0;;) {
        sheetFsDataRead(stream, &W[0], 12);  // kind, t0, t1
        const std::int32_t handler =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetTypeEntry>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(stageSegDef))->entries)
                ->loadFunc;
        if (W[0] == 0) {
            W[8] = stream;
            W[9] = 0;
            W[10] = 0;
            if (handler != 0) {
                W[13] = 0;
                W[12] = static_cast<std::int32_t>(base + 32u);
                W[14] = 0;
                W[15] = 0;
                aomcc_sheet_execMapEntryLoadCallback(static_cast<std::uint32_t>(handler),
                                                     static_cast<std::int32_t>(base + 48u), 0, 0, 0, W[1], W[2],
                                                     mapArg);
            }
        } else {
            sheetFsDataRead(stream, &W[4], 16);  // data id, blob size, skip, payload size
            std::int32_t sdObjField = 0;
            const std::size_t blobBytes = (static_cast<std::size_t>(static_cast<std::uint32_t>(W[5] + 15) >> 4) << 4);
            if (blobBytes > s_blobCap) {
                s_blob = ::kernel::ps2mem::createPartition(blobBytes, 0x10);
                s_blobCap = blobBytes;
            }
            std::uint8_t* const blob = reinterpret_cast<std::uint8_t*>(s_blob);
            const std::int32_t sdObj = sheetMgrSheetHeaderSearchSheetDataObj(
                static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(texSegDef))
                        ->typeDescriptor),
                W[4]);
            if (sdObj != 0)
                sdObjField = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(sdObj))->desc;
            sheetFsDataRead(stream, blob, W[5]);
            if (W[6] != 0)
                sheetFsSkipRead(stream, W[6]);
            const std::int32_t payload = W[7];
            W[8] = stream;
            W[9] = payload;
            W[10] = 0;
            if (handler != 0 && payload != 0) {
                W[21] = 0;
                W[20] = static_cast<std::int32_t>(base + 32u);
                W[22] = 0;
                W[23] = 0;
                aomcc_sheet_execMapEntryLoadCallback(
                    static_cast<std::uint32_t>(handler), static_cast<std::int32_t>(base + 80u),
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(blob))),
                    sdObjField, payload, W[1], W[2], mapArg);
            }
            for (std::int32_t remaining = W[9] - W[10]; remaining > 0;) {
                const std::int32_t chunk = (remaining < 4097) ? remaining : 4096;
                remaining -= chunk;
                sheetFsDataRead(stream, drain, chunk);
            }
        }
        ++i;
        if (!(i < count))
            break;
        sheetFsSectorAlignSkip();
    }
}

}  // namespace manager
