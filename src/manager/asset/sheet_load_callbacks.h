#pragma once

#include <cstdint>

namespace manager {

// Exact port of registerSheetTypeDescriptor (PREVIEW MANAGER 0x402D8960)
// Name invented: not in the binary
// UPGRADED: mods -- registerSheetTypeDescriptor is hookable
// Storage 0x40313980 is spelled RAW (1:1 in globals), not via low-RAM shadow offset 0x9F00.
inline void registerSheetTypeDescriptor(std::int32_t xffData, std::int32_t typeIndex) {
    AOM_MOD_HOOK(registerSheetTypeDescriptor, xffData, typeIndex);
    // 40128974 jal 402D6540 with a0 = s0 = typeIndex (40128978, the delay slot) and
    // a1 = xffData (4012896C, which runs BEFORE the transfer because it precedes the jal).
    // sheetCreateTypeDescriptor wraps the loaded XFF image in an ISys module object and returns it.
    const std::int32_t desc = sheetCreateTypeDescriptor(typeIndex, xffData);  // 40128974 jal

    // 4012897C/40128984: the sect-6 sheet-type registry base (see the carry note in the banner).
    const std::int32_t table = sheetRegistryTable();

    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(table + typeIndex * 4)) = desc;
}

}  // namespace manager

#include <cstdint>
#include <cstddef>
#include <cstring>

namespace manager {

// Exact port of ensureSheetRegistry (PREVIEW MANAGER 0x402D89A0)
// Name invented: not in the binary
// UPGRADED: mods -- ensureSheetRegistry is hookable
inline void ensureSheetRegistry(std::int32_t xffData, std::int32_t typeIndex, std::int32_t maxType) {
    AOM_MOD_HOOK(ensureSheetRegistry, xffData, typeIndex, maxType);
    std::int32_t* const countCell = &sheetMgrSlotCount();
    std::int32_t* const tableCell = &sheetRegistryTable();

    const std::int32_t slots = maxType + 1;
    *countCell = slots;

    const std::int32_t table = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
        static_cast<std::int32_t>(::kernel::rootPtn), static_cast<std::size_t>(slots * 4), 16)));

    *tableCell = table;

    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(table)), 0,
                static_cast<std::size_t>(*countCell * 4));

    const std::int32_t desc = sheetCreateTypeDescriptor(typeIndex, xffData);

    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(*tableCell + typeIndex * 4)) = desc;
}

}  // namespace manager

#include <cstdint>

namespace manager {

// Exact port of streamOneLayoutBindAsset (RETAIL MANAGER 0x402E6A38) -- the SEGMENT LOAD CALLBACK: the completion callback
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D8A40 -- the object is 96 bytes and +0x58/+0x5C start cleared
// UPGRADED: mods -- streamOneLayoutBindAsset is hookable
inline std::int32_t streamOneLayoutBindAsset(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex) {
    AOM_MOD_HOOK(streamOneLayoutBindAsset, xffData, linkParam, typeIndex);
    // 40128A40/40128A48: the sect-6 sheet-type registry base (see the carry note in the banner).
    const std::int32_t table = sheetRegistryTable();

    const std::int32_t desc =
        *::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(table + typeIndex * 4));

    if (desc == 0) {                                                               // 40128A74 bne s2,zero
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                          cell::manager::errSegLoadSheetHeaderNotFound)),  // 402D8A80
                                      typeIndex);                                          // 40128A78 (delay) a1 = a2
    }

    const std::int32_t workSize = ::kernel::isysGetXffWorkSize(xffData);  // 40128A88 jal, 8C a0 = s1

    const std::int32_t obj = ::kernel::_isysCreateObj(static_cast<std::int32_t>(::kernel::rootPtn),
                                                      ::kernel::kSheetDataObj, 96, workSize, 0, 8);

    std::int32_t* const objW = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(obj));

    std::int32_t flags = objW[68 / 4];
    flags = flags & static_cast<std::int32_t>(0xC00FFFFFu);  // 40128ACC
    flags = flags & static_cast<std::int32_t>(0xFFF7FFFFu);  // 40128AD4

    objW[60 / 4] = desc;
    objW[88 / 4] = 0;
    objW[92 / 4] = 0;
    objW[68 / 4] = flags;
    ::kernel::isysInitGroup(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj + 72)));

    if (xffData != 0) {  // 40128AE8 beq s1,zero
        // 40128AE0 a0 = s1 ; 40128AE4 a1 = s3 ; 40128AEC (delay, always runs) a2 = s0.
        sheetLoadObjAndLinkLoadedList(xffData, linkParam, obj);  // 40128AF0 jal, 40128AF4 nop
    } else {
        objW[64 / 4] = 0;  // 40128B00 sw zero,64(s0)
    }
    // 40128AFC / 40128B04: v0 = s0 on both paths.
    return obj;
}

}  // namespace manager

#include <cstdint>

namespace manager {

// Exact port of rootSegmentLoadCallback (RETAIL MANAGER 0x402E6B28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D8B28 -- the object is 96 bytes and +0x58/+0x5C start cleared
// UPGRADED: mods -- rootSegmentLoadCallback is hookable
inline std::int32_t rootSegmentLoadCallback(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex) {
    AOM_MOD_HOOK(rootSegmentLoadCallback, xffData, linkParam, typeIndex);
    // 40128B28/40128B30: the sect-6 sheet-type registry base (see the carry note in the banner).
    const std::int32_t table = sheetRegistryTable();

    const std::int32_t desc =
        *::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(table + typeIndex * 4));

    if (desc == 0) {                                                               // 40128B5C bne s2,zero
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                          cell::manager::errSegLoadSheetHeaderNotFound)),  // 402D8B68
                                      typeIndex);                                          // 40128B60 (delay) a1 = a2
    }

    const std::int32_t workSize = ::kernel::isysGetXffWorkSize(xffData);  // 40128B70 jal, 74 a0 = s1

    const std::int32_t obj = ::kernel::_isysCreateObj(static_cast<std::int32_t>(::kernel::rootPtn),
                                                      ::kernel::kSheetDataObj, 96, workSize, 0, 8);

    std::int32_t* const objW = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(obj));

    std::int32_t flags = objW[68 / 4];
    flags = flags & static_cast<std::int32_t>(0xC00FFFFFu);  // 40128BB4
    flags = flags & static_cast<std::int32_t>(0xFFF7FFFFu);  // 40128BBC

    objW[60 / 4] = desc;
    objW[88 / 4] = 0;
    objW[92 / 4] = 0;
    objW[68 / 4] = flags;
    ::kernel::isysInitGroup(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj + 72)));

    if (xffData != 0) {  // 40128BD0 beq s1,zero
        // 40128BC8 a0 = s1 ; 40128BCC a1 = s3 ; 40128BD4 (delay, always runs) a2 = s0.
        sheetLoadObjAndLinkLoadedList(xffData, linkParam, obj);  // 40128BD8 jal, 40128BDC nop
    } else {
        objW[64 / 4] = 0;  // 40128BE8 sw zero,64(s0)
    }

    // 40128BE4 / 40128BEC read obj+0x44 once per path -- the same value, see the tail note.
    // 40128BF0 a0 = 00080000 ; 40128BF8 or ; 40128C00 sw v1,68(s0).
    objW[68 / 4] = objW[68 / 4] | static_cast<std::int32_t>(0x00080000);

    return obj;
}

}  // namespace manager

#include <cstdint>

namespace manager {

// Exact port of nameTableLoadCallback (RETAIL MANAGER 0x402E6C28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D8C20 -- the object is 96 bytes and +0x58/+0x5C start cleared
// UPGRADED: mods -- nameTableLoadCallback is hookable
inline std::int32_t nameTableLoadCallback(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex) {
    AOM_MOD_HOOK(nameTableLoadCallback, xffData, linkParam, typeIndex);
    // 40128C20/40128C28: the sect-6 sheet-type registry base (see the carry note in the banner).
    const std::int32_t table = sheetRegistryTable();

    const std::int32_t desc =
        *::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(table + typeIndex * 4));

    if (desc == 0) {                                                               // 40128C54 bne s2,zero
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                          cell::manager::errSegLoadSheetHeaderNotFound)),  // 402D8C60
                                      typeIndex);                                          // 40128C58 (delay) a1 = a2
    }

    const std::int32_t workSize = ::kernel::isysGetXffWorkSize(xffData);  // 40128C68 jal, 6C a0 = s1

    const std::int32_t obj = ::kernel::_isysCreateObj(static_cast<std::int32_t>(::kernel::rootPtn),
                                                      ::kernel::kSheetDataObj, 96, workSize, 0, 8);

    std::int32_t* const objW = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(obj));

    std::int32_t flags = objW[68 / 4];
    flags = flags & static_cast<std::int32_t>(0xC00FFFFFu);  // 40128CAC
    flags = flags & static_cast<std::int32_t>(0xFFF7FFFFu);  // 40128CB4

    objW[60 / 4] = desc;
    objW[88 / 4] = 0;
    objW[92 / 4] = 0;
    objW[68 / 4] = flags;
    ::kernel::isysInitGroup(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj + 72)));

    if (xffData != 0) {  // 40128CC8 beq s1,zero
        // 40128CC0 a0 = s1 ; 40128CC4 a1 = s3 ; 40128CCC (delay, always runs) a2 = s0.
        sheetLoadObjAndLinkLoadedList(xffData, linkParam, obj);  // 40128CD0 jal, 40128CD4 nop
    } else {
        objW[64 / 4] = 0;  // 40128CE0 sw zero,64(s0)
    }

    // Return value DISCARDED at 40128CE8's callee -- v0 is reloaded from s0 at 40128CF8.
    (void)::kernel::isysResolveAllModuleObjHasUndefSymbol();  // 40128CE4 jal, 40128CE8 nop

    objW[68 / 4] = objW[68 / 4] | static_cast<std::int32_t>(0x00080000);

    // 40128CF4/40128D0C: MANAGER .bss + A3F4 -- spelled RAW, see the banner.
    sheetMgrNoWaitObj() = obj;

    return obj;
}

}  // namespace manager

#include <cstdint>
#include <cstddef>
#include <vector>

extern "C" std::int32_t aomcc_sheet_execLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                     std::int32_t a2);

namespace manager {

// Exact port of sheetFileBootDataCallback (PREVIEW MANAGER 0x402D5D28)
// Name invented: not in the binary
// UPGRADED: mods -- sheetFileBootDataCallback is hookable
// the BOOT-DATA READER, i.e.
inline void sheetFileBootDataCallback(std::int32_t stream) {
    AOM_MOD_HOOK(sheetFileBootDataCallback, stream);
    // The three .bss cells are PS2 code words.  They are handed to the link-bridge dispatcher
    // rather than cast to a function pointer -- see the seam note in the banner.

    // The five frame locals the binary keeps at s8+0/4/8/12/16 (the saved registers live at
    // s8+64..s8+128 and are the host frame's business).
    std::int32_t sizeA = 0;   // s8+0
    std::int32_t sizeB = 0;   // s8+4
    std::int32_t count = 0;   // s8+8
    std::int32_t skipSz = 0;  // s8+12
    std::int32_t itemSz = 0;  // s8+16

    // MANAGER .bss + A3D0 -- the heap partition sheetFileLoadBootData latched from its a0.
    // 40125D50 lui s5 / 40125D6C addiu s0,s5,-23600 forms the ADDRESS; the loads are at
    // 40125D7C, 40125DA8 and 40125E68.
    std::int32_t* const ptnCell = &sheetFilePtn();  // 0xA3D0

    // ---------------------------------------------------------------- BLOCK A (header table)
    sheetFsDataRead(stream, &sizeA, 4);  // 40125D68 jal (a1 = s8+0)
    std::int32_t blockA = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(*ptnCell,                         // 40125D7C lw a0,0(s0)
                                 static_cast<std::size_t>(sizeA),  // 40125D74 lw a1,0(s8)
                                 16)));                            // 40125D70 addiu a2,zero,16
                                                                   // 40125D78 jal iosMallocAlign
    sheetFsDataRead(stream,
                    reinterpret_cast<void*>(                   // 40125D90 jal
                        static_cast<std::uintptr_t>(blockA)),  // 40125D8C daddu a1,s2
                    sizeA);                                    // 40125D88 lw a2,0(s8)
                                                               // 40125D94 (delay) s1 = s2

    // ---------------------------------------------------------------- BLOCK B (name table)
    sheetFsDataRead(stream, &sizeB, 4);  // 40125DA0 jal (a1 = s8+4)
    std::int32_t blockB = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(*ptnCell,                         // 40125DA8 lw a0,0(s0)
                                 static_cast<std::size_t>(sizeB),  // 40125DAC lw a1,4(s8)
                                 16)));                            // 40125DB4 addiu a2,zero,16
                                                                   // 40125DB0 jal iosMallocAlign
    sheetFsDataRead(stream,
                    reinterpret_cast<void*>(                   // 40125DC4 jal
                        static_cast<std::uintptr_t>(blockB)),  // 40125DC8 daddu a1,s2
                    sizeB);                                    // 40125DC0 lw a2,4(s8)

    // ---------------------------------------------------------------- RECORD COUNT
    sheetFsDataRead(stream, &count, 4);  // 40125DD4 jal (a1 = s8+8)

    // 40125DDC/E0: a3 = *(.bss+A3E0).  40125DE4 a0 = s1 (blockA), 40125DE8 a2 = count,
    // 40125DF0 (delay slot, runs BEFORE the transfer) a1 = 0.  v0 is DISCARDED here -- 40125DF8's
    // `lw v0` overwrites it before any read.
    (void)aomcc_sheet_execLoadCallback(static_cast<std::uint32_t>(sheetBootCallbackA()), blockA, 0,
                                       count);  // 40125DEC jalr ra,a3

    // 40125DF4/F8: v0 = *(.bss+A3DC).  40125DFC a0 = s2 (blockB), 40125E00 a1 = sizeB,
    // 40125E08 (delay slot) a2 = 0.  v0 is DISCARDED -- 40125E0C's `lw v1` is the next read and
    // nothing reads v0.
    (void)aomcc_sheet_execLoadCallback(static_cast<std::uint32_t>(sheetBootCallbackB()), blockB, sizeB,
                                       0);  // 40125E04 jalr ra,v0

    if (count > 0) {
        // 40125E14/E1C: the sect-6 sheet counter, relocation-true 40313978 (see the carry note
        // in the banner).  Seeded to 1 by the .data image.
        std::int32_t* const seqCell = &sheetBootSeqCounter();

        std::int32_t i = 0;  // 40125D48 daddu s4,zero
        do {
            sheetFsDataRead(stream, &skipSz, 4);  // 40125E2C jal (a1 = s8+12)
            ++i;                                  // 40125E30 (delay) addiu s4
            sheetFsDataRead(stream, &itemSz, 4);  // 40125E3C jal (a1 = s8+16)

            std::vector<std::uint8_t> scratch(static_cast<std::size_t>(static_cast<std::uint32_t>(skipSz + 15) >> 4)
                                              << 4);
            sheetFsDataRead(stream,          // 40125E60 jal
                            scratch.data(),  // 40125E64 a1 = sp
                            skipSz);         // 40125E48 lw a2,12(s8)

            std::int32_t item = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(*ptnCell,                          // 40125E68 lw a0,-23600(s5)
                                         static_cast<std::size_t>(itemSz),  // 40125E6C lw a1
                                         16)));                             // 40125E74 addiu a2,zero,16
                                                                            // 40125E70 jal iosMallocAlign
            sheetFsDataRead(stream,
                            reinterpret_cast<void*>(                 // 40125E84 jal
                                static_cast<std::uintptr_t>(item)),  // 40125E88 daddu a1,s2
                            itemSz);                                 // 40125E80 lw a2,16(s8)

            const std::int32_t seq = *seqCell;   // 40125E8C lw v0,0(s1)
            *seqCell = seq + 1;                  // 40125E9C/40125EA4 sw
            (void)aomcc_sheet_execLoadCallback(  // 40125EA0 jalr ra,v1
                static_cast<std::uint32_t>(      // 40125E90 lw v1,-23580(s6)
                    sheetBootCallbackC()),
                item, seq, itemSz);
            // 40125EB4 (delay slot of a plain bne, so it always runs) restores sp from s0 --
            // the host `scratch` leaves scope here, which is the same effect.
        } while (i < count);  // 40125EA8/AC/B0 lw/slt/bne
    }
}

}  // namespace manager
