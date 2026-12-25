#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_field_backend.h"

namespace kernel {

// The record a NICO.DAT `_<TypeName>` export points at. Size: the export's own symbol size, 257 of 257.
struct SheetType {
    std::uint32_t name;  // guess
    std::uint32_t
        initFunc;  // a symbol hash (initGameObject...), resolved in place by sheetCreateTypeDescriptor  // guess
    std::uint32_t deleteFunc;      // a symbol hash (deleteGameObject...), resolved in place likewise  // guess
    std::uint32_t recordSize;      // the stride of SheetHeader::dataAdrs  // guess
    std::uint32_t nRef;            // guess
    std::uint32_t refOffsetTable;  // guess
    std::uint32_t entryCount;      // guess
    std::uint32_t entries;         // guess
    std::uint32_t linkCount;       // count of fields holding import indices  // guess
    std::uint32_t linkTable;       // offsets of those fields  // guess
    std::uint32_t unused_sheetCount;  // 0..0x154B, grows with the sheets of the type on the disc; never read; guess
    std::uint32_t typeDescriptor;  // written at load by sheetCreateTypeDescriptor  // guess
    std::uint8_t pad30[0x4];
};
static_assert(offsetof(SheetType, name) == 0x0);
static_assert(offsetof(SheetType, initFunc) == 0x4);
static_assert(offsetof(SheetType, deleteFunc) == 0x8);
static_assert(offsetof(SheetType, recordSize) == 0xC);
static_assert(offsetof(SheetType, nRef) == 0x10);
static_assert(offsetof(SheetType, refOffsetTable) == 0x14);
static_assert(offsetof(SheetType, entryCount) == 0x18);
static_assert(offsetof(SheetType, entries) == 0x1C);
static_assert(offsetof(SheetType, linkCount) == 0x20);
static_assert(offsetof(SheetType, linkTable) == 0x24);
static_assert(offsetof(SheetType, unused_sheetCount) == 0x28);
static_assert(offsetof(SheetType, typeDescriptor) == 0x2C);
static_assert(offsetof(SheetType, pad30) == 0x30);
static_assert(sizeof(SheetType) == 0x34);

// The record a NICO.DAT `SH_*` export points at, and what a resolved BackRef slot holds.
// type is stored as a hash and replaced with the SheetType address at load (sheetLoadObjAndLinkLoadedList).
struct SheetHeader {
    std::uint32_t name;             // guess
    std::uint32_t nameHash;         // guess
    ps2mem::Ptr32<SheetType> type;  // guess
    std::uint32_t count;            // guess
    std::uint32_t dataAdrs;  // sheetFileGetDataAdrs
    std::uint32_t owner;     // guess
    std::uint32_t entryCount;  // guess
    std::uint32_t entries;     // guess
    std::uint32_t linkCount;   // guess
    std::uint32_t linkTable;   // guess
};
static_assert(offsetof(SheetHeader, name) == 0x0);
static_assert(offsetof(SheetHeader, nameHash) == 0x4);
static_assert(offsetof(SheetHeader, type) == 0x8);
static_assert(offsetof(SheetHeader, count) == 0xC);
static_assert(offsetof(SheetHeader, dataAdrs) == 0x10);
static_assert(offsetof(SheetHeader, owner) == 0x14);
static_assert(offsetof(SheetHeader, entryCount) == 0x18);
static_assert(offsetof(SheetHeader, entries) == 0x1C);
static_assert(offsetof(SheetHeader, linkCount) == 0x20);
static_assert(offsetof(SheetHeader, linkTable) == 0x24);
static_assert(sizeof(SheetHeader) == 0x28);

// One SheetType::entries element (12 bytes): sheetFileLoadStream adds fieldOffset to a record and, when
// loadFunc is set, hands the streamed sub-block to it.
struct SheetTypeEntry {        // guess
    std::int32_t fieldOffset;  // guess
    std::int32_t loadFunc;     // guess
    std::uint32_t unloadFunc;  // the map-unload callback sheetRequestServicerThread calls  // guess
};
static_assert(offsetof(SheetTypeEntry, fieldOffset) == 0x0);
static_assert(offsetof(SheetTypeEntry, loadFunc) == 0x4);
static_assert(offsetof(SheetTypeEntry, unloadFunc) == 0x8);
static_assert(sizeof(SheetTypeEntry) == 0xC);

// The record field a SheetTypeEntry names: sheetFileLoadStream stores the streamed size and the load
// callback's result in it.
struct SheetEntryLoadSlot {  // guess
    std::uint32_t word00;
    std::int32_t size;    // guess
    std::int32_t result;  // guess
};
static_assert(offsetof(SheetEntryLoadSlot, word00) == 0x0);
static_assert(offsetof(SheetEntryLoadSlot, size) == 0x4);
static_assert(offsetof(SheetEntryLoadSlot, result) == 0x8);

}  // namespace kernel
