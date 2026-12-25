#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

enum DsysFileMode : std::int32_t {  // guess
    kDsysModeHost = 0,              // guess
};

// One entry of dsysFileList (dsysFileInit: 8 at stride 0x10, linked through next).
struct DsysFile {
    std::int32_t fd;     // guess
    std::int32_t mode;   // guess
    std::int32_t flags;  // guess
    std::int32_t next;   // guess
};
static_assert(offsetof(DsysFile, fd) == 0x0);
static_assert(offsetof(DsysFile, mode) == 0x4);
static_assert(offsetof(DsysFile, flags) == 0x8);
static_assert(offsetof(DsysFile, next) == 0xC);
static_assert(sizeof(DsysFile) == 0x10);

// One row of the member table CreateCsvModChkTempFileIppatu passes: walked at stride 12 from memberTable - 12.
struct CsvModChkMember {
    std::int32_t name;         // guess
    std::int32_t intGetter;    // guess
    std::int32_t floatGetter;  // guess
};
static_assert(offsetof(CsvModChkMember, name) == 0x0);
static_assert(offsetof(CsvModChkMember, intGetter) == 0x4);
static_assert(offsetof(CsvModChkMember, floatGetter) == 0x8);
static_assert(sizeof(CsvModChkMember) == 0xC);

// The segment AddSegmentCsvModChkTempFile writes out as a SEGMENT block.
struct CsvModChkSegment {
    std::int32_t name;  // guess
    std::uint8_t pad04[0x8];
    std::int32_t rowCount;  // guess
    std::int32_t rows;      // guess
};
static_assert(offsetof(CsvModChkSegment, name) == 0x0);
static_assert(offsetof(CsvModChkSegment, rowCount) == 0xC);
static_assert(offsetof(CsvModChkSegment, rows) == 0x10);

// A node of the list CreateCsvModChkTempFileIppatu walks from CsvModChkRoot::firstNode through next.
struct CsvModChkNode {
    std::uint8_t pad00[0x38];
    std::int32_t segment;  // guess
    std::uint8_t pad3C[0x18];
    std::uint32_t next;  // guess
};
static_assert(offsetof(CsvModChkNode, segment) == 0x38);
static_assert(offsetof(CsvModChkNode, next) == 0x54);

// rootPS2 of CreateCsvModChkTempFileIppatu.
struct CsvModChkRoot {
    std::uint8_t pad00[0x38];
    std::uint32_t desc;  // guess
    std::uint8_t pad3C[0x4];
    std::uint32_t firstNode;  // guess
};
static_assert(offsetof(CsvModChkRoot, desc) == 0x38);
static_assert(offsetof(CsvModChkRoot, firstNode) == 0x40);

// The object processSheetEntriesWithCallback walks; flags holds the low 19 load flags, bit 19 and a 10-bit counter at bit 20.
struct SheetModule {
    std::int32_t partition;  // guess
    std::uint8_t pad04[0x18];
    std::int32_t elfInfo;  // guess
    std::int32_t entry;    // guess
    std::uint8_t pad24[0x14];
    std::int32_t desc;         // guess
    std::int32_t owner;        // guess
    std::int32_t elfInfoCopy;  // guess
    std::int32_t flags;        // guess
    std::int32_t group;        // isysInitGroup at the load callbacks  // guess
    std::int32_t nextLoad;     // sheetMgrAddSegLoadList  // guess
    std::int32_t nextInit;     // sheetMgrAddSegInitList  // guess
    std::int32_t nextInOwner;  // guess
    std::int32_t next;         // guess
    std::int32_t prev;         // guess
};
static_assert(offsetof(SheetModule, partition) == 0x00);
static_assert(offsetof(SheetModule, elfInfo) == 0x1C);
static_assert(offsetof(SheetModule, entry) == 0x20);
static_assert(offsetof(SheetModule, desc) == 0x38);
static_assert(offsetof(SheetModule, owner) == 0x3C);
static_assert(offsetof(SheetModule, elfInfoCopy) == 0x40);
static_assert(offsetof(SheetModule, flags) == 0x44);
static_assert(offsetof(SheetModule, group) == 0x48);
static_assert(offsetof(SheetModule, nextLoad) == 0x4C);
static_assert(offsetof(SheetModule, nextInit) == 0x50);
static_assert(offsetof(SheetModule, nextInOwner) == 0x54);
static_assert(offsetof(SheetModule, next) == 0x58);
static_assert(offsetof(SheetModule, prev) == 0x5C);

// SheetModule::flags: bits 0..18 the load flags sheetLoadObjAndLinkLoadedList stores; bits 20..29 the reference count
// sheetFileLoadStream raises (at most 511) and processSheetEntriesWithCallback lowers; the release paths wait for 0.
inline constexpr std::int32_t kSheetModuleLoadFlagsMask = 0x0007FFFF;
inline constexpr int kSheetModuleRefCountShift = 20;
inline constexpr std::int32_t kSheetModuleRefCountMask = 0x3FF;
static_assert(~(kSheetModuleRefCountMask << kSheetModuleRefCountShift) == static_cast<std::int32_t>(0xC00FFFFFu));

// A sheet type object: sheetCreateTypeDescriptor makes it with _isysCreateObj(type 4, base size 0x4C).
struct SheetTypeDescriptor {  // guess
    std::int32_t partition;   // guess
    std::uint8_t pad04[0x1C];
    std::int32_t entry;  // guess
    std::uint8_t pad24[0x14];
    std::int32_t desc;         // guess
    std::int32_t owner;        // guess
    std::int32_t firstModule;  // guess
    std::int32_t next;         // guess
    std::int32_t prev;         // guess
};
static_assert(offsetof(SheetTypeDescriptor, partition) == 0x00);
static_assert(offsetof(SheetTypeDescriptor, entry) == 0x20);
static_assert(offsetof(SheetTypeDescriptor, desc) == 0x38);
static_assert(offsetof(SheetTypeDescriptor, owner) == 0x3C);
static_assert(offsetof(SheetTypeDescriptor, firstModule) == 0x40);
static_assert(offsetof(SheetTypeDescriptor, next) == 0x44);
static_assert(offsetof(SheetTypeDescriptor, prev) == 0x48);
static_assert(sizeof(SheetTypeDescriptor) == 0x4C);

// One row of kernel::SheetHeader::entries (and SheetType::entries), stepped by 12.
struct SheetModuleEntry {
    std::int32_t sheet;     // guess
    std::int32_t nameHash;  // guess
    std::int32_t flags;     // guess
};
static_assert(offsetof(SheetModuleEntry, sheet) == 0x0);
static_assert(offsetof(SheetModuleEntry, nameHash) == 0x4);
static_assert(offsetof(SheetModuleEntry, flags) == 0x8);
static_assert(sizeof(SheetModuleEntry) == 0xC);

// SheetModuleEntry::flags bits 11..14: the language the row is for, 0 for every language; rows whose code is not
// sheetFsLanguageCode are skipped.
inline constexpr int kSheetEntryLanguageShift = 11;
inline constexpr std::int32_t kSheetEntryLanguageMask = 0xF;

}  // namespace manager
