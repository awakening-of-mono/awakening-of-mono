#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// Every word is a 32-bit PS2 address or count. RelocateElfInfoHeader turns moduleSize and the offsets at
// +0x50..+0x6C into addresses at +0x18 and +0x20..+0x48.
struct ElfInfoHeader {
    std::uint8_t pad00[0x4];
    std::uint32_t
        mallocAnchor;  // prelinked modules: isysGetModuleObjMallocSize reads the size word just before it  // guess
    std::uint32_t nextHeader;
    std::uint8_t lastLocalSymbol;  // guess
    std::uint8_t pad0D[0x3];
    std::uint32_t entry;                   // guess
    std::uint32_t moduleSize;              // getModuleSize
    std::uint32_t unused_moduleEnd;        // written (base + moduleSize), never read; guess
    std::uint32_t importCount;             // guess
    std::uint32_t importTable;             // guess
    std::uint32_t symbolCount;             // guess
    std::uint32_t symbols;                 // guess
    std::uint32_t symbolNames;             // guess
    std::uint32_t sections;                // guess
    std::uint32_t symbolValues;            // guess
    std::uint32_t relocCount;              // guess
    std::uint32_t relocs;                  // guess
    std::uint32_t sectionCount;            // guess
    std::uint32_t sectionNameIndex;        // guess
    std::uint32_t sectionNames;            // guess
    std::uint32_t entryOffset;             // guess
    std::uint32_t importTableOffset;       // guess
    std::uint32_t symbolsOffset;           // guess
    std::uint32_t symbolNamesOffset;       // guess
    std::uint32_t sectionsOffset;          // guess
    std::uint32_t symbolValuesOffset;      // guess
    std::uint32_t relocsOffset;            // guess
    std::uint32_t sectionNameIndexOffset;  // guess
    std::uint32_t sectionNamesOffset;      // guess
};
static_assert(offsetof(ElfInfoHeader, pad00) == 0x0);
static_assert(offsetof(ElfInfoHeader, mallocAnchor) == 0x4);
static_assert(offsetof(ElfInfoHeader, nextHeader) == 0x8);
static_assert(offsetof(ElfInfoHeader, lastLocalSymbol) == 0xC);
static_assert(offsetof(ElfInfoHeader, pad0D) == 0xD);
static_assert(offsetof(ElfInfoHeader, entry) == 0x10);
static_assert(offsetof(ElfInfoHeader, moduleSize) == 0x14);
static_assert(offsetof(ElfInfoHeader, unused_moduleEnd) == 0x18);
static_assert(offsetof(ElfInfoHeader, importCount) == 0x1C);
static_assert(offsetof(ElfInfoHeader, importTable) == 0x20);
static_assert(offsetof(ElfInfoHeader, symbolCount) == 0x24);
static_assert(offsetof(ElfInfoHeader, symbols) == 0x28);
static_assert(offsetof(ElfInfoHeader, symbolNames) == 0x2C);
static_assert(offsetof(ElfInfoHeader, sections) == 0x30);
static_assert(offsetof(ElfInfoHeader, symbolValues) == 0x34);
static_assert(offsetof(ElfInfoHeader, relocCount) == 0x38);
static_assert(offsetof(ElfInfoHeader, relocs) == 0x3C);
static_assert(offsetof(ElfInfoHeader, sectionCount) == 0x40);
static_assert(offsetof(ElfInfoHeader, sectionNameIndex) == 0x44);
static_assert(offsetof(ElfInfoHeader, sectionNames) == 0x48);
static_assert(offsetof(ElfInfoHeader, entryOffset) == 0x4C);
static_assert(offsetof(ElfInfoHeader, importTableOffset) == 0x50);
static_assert(offsetof(ElfInfoHeader, symbolsOffset) == 0x54);
static_assert(offsetof(ElfInfoHeader, symbolNamesOffset) == 0x58);
static_assert(offsetof(ElfInfoHeader, sectionsOffset) == 0x5C);
static_assert(offsetof(ElfInfoHeader, symbolValuesOffset) == 0x60);
static_assert(offsetof(ElfInfoHeader, relocsOffset) == 0x64);
static_assert(offsetof(ElfInfoHeader, sectionNameIndexOffset) == 0x68);
static_assert(offsetof(ElfInfoHeader, sectionNamesOffset) == 0x6C);
static_assert(sizeof(ElfInfoHeader) == 0x70);  // the size of the exported initialElfInfo

// Stride 32: DecodeSection `s += 32`, ResolveRelocation `index << 5`.
struct ElfInfoSection {
    std::uint32_t addr;        // guess
    std::uint32_t fileData;    // guess
    std::uint32_t size;        // guess
    std::uint32_t align;       // guess
    std::uint32_t type;        // guess
    std::uint32_t allocFlag;   // guess
    std::uint32_t placement;   // guess
    std::uint32_t fileOffset;  // guess
};
static_assert(offsetof(ElfInfoSection, addr) == 0x0);
static_assert(offsetof(ElfInfoSection, fileData) == 0x4);
static_assert(offsetof(ElfInfoSection, size) == 0x8);
static_assert(offsetof(ElfInfoSection, align) == 0xC);
static_assert(offsetof(ElfInfoSection, type) == 0x10);
static_assert(offsetof(ElfInfoSection, allocFlag) == 0x14);
static_assert(offsetof(ElfInfoSection, placement) == 0x18);
static_assert(offsetof(ElfInfoSection, fileOffset) == 0x1C);
static_assert(sizeof(ElfInfoSection) == 0x20);

// Stride 16: RelocateSelfSymbol `sym += 16`, ResolveRelocation `(tyix >> 8) << 4`.
struct ElfInfoSymbol {
    std::uint32_t name;   // guess
    std::uint32_t value;  // guess
    std::uint8_t pad08[0x4];
    std::uint8_t info;           // guess
    std::uint8_t other;          // guess
    std::uint16_t sectionIndex;  // guess
};
static_assert(offsetof(ElfInfoSymbol, name) == 0x0);
static_assert(offsetof(ElfInfoSymbol, value) == 0x4);
static_assert(offsetof(ElfInfoSymbol, pad08) == 0x8);
static_assert(offsetof(ElfInfoSymbol, info) == 0xC);
static_assert(offsetof(ElfInfoSymbol, other) == 0xD);
static_assert(offsetof(ElfInfoSymbol, sectionIndex) == 0xE);
static_assert(sizeof(ElfInfoSymbol) == 0x10);

// Stride 28: RelocateElfInfoHeader `i * 28`, RelocateCode `tab += 28`.
struct ElfInfoRelocation {
    std::uint32_t type;            // guess
    std::uint32_t count;           // guess
    std::uint32_t sectionIndex;    // guess
    std::uint32_t elements;        // guess
    std::uint32_t addends;         // guess
    std::uint32_t elementsOffset;  // guess
    std::uint32_t addendsOffset;   // guess
};
static_assert(offsetof(ElfInfoRelocation, type) == 0x0);
static_assert(offsetof(ElfInfoRelocation, count) == 0x4);
static_assert(offsetof(ElfInfoRelocation, sectionIndex) == 0x8);
static_assert(offsetof(ElfInfoRelocation, elements) == 0xC);
static_assert(offsetof(ElfInfoRelocation, addends) == 0x10);
static_assert(offsetof(ElfInfoRelocation, elementsOffset) == 0x14);
static_assert(offsetof(ElfInfoRelocation, addendsOffset) == 0x18);
static_assert(sizeof(ElfInfoRelocation) == 0x1C);

// Stride 8: ResolveRelocation `index << 3`; isysDisposeModuleObjRelocationElement sizes the array as count * 8.
// +0x04 is read as a word (symbol index << 8 | type) and as its low byte (the type).
// ElfInfoRelocationElement::type: the MIPS ELF relocation types (ELF ABI MIPS supplement R_MIPS_*).
enum ElfMipsRelocType : std::uint32_t {
    kRMipsNone = 0,
    kRMips32 = 2,
    kRMips26 = 4,
    kRMipsHi16 = 5,
    kRMipsLo16 = 6,
};

struct ElfInfoRelocationElement {
    std::uint32_t offset;  // guess
    union {
        std::uint32_t info;  // guess
        struct {
            std::uint8_t type;  // guess
            std::uint8_t pad05[0x3];
        };
    };
};
static_assert(offsetof(ElfInfoRelocationElement, offset) == 0x0);
static_assert(offsetof(ElfInfoRelocationElement, info) == 0x4);
static_assert(offsetof(ElfInfoRelocationElement, type) == 0x4);
static_assert(offsetof(ElfInfoRelocationElement, pad05) == 0x5);
static_assert(sizeof(ElfInfoRelocationElement) == 0x8);

}  // namespace kernel
