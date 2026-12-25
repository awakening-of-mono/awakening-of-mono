#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// A key in a StrHash table: strHashValue is the MakeStrHashValue of its name, next the next key in the
// bucket. A module's symbol keys (IsysModuleObj symbolKeys) keep their ElfInfoSymbol in symbol and the
// first import that is bound to them in firstImport.
struct StrHashKey {
    std::uint32_t strHashValue;
    std::uint32_t firstImport;  // guess
    std::uint32_t symbol;       // guess
    std::uint32_t next;         // guess
};
static_assert(offsetof(StrHashKey, strHashValue) == 0x0);
static_assert(offsetof(StrHashKey, firstImport) == 0x4);
static_assert(offsetof(StrHashKey, symbol) == 0x8);
static_assert(offsetof(StrHashKey, next) == 0xC);
static_assert(sizeof(StrHashKey) == 0x10);

// A module's import record (IsysModuleObj importRecords, stride 16), linked into the import list of the
// StrHashKey it is bound to. prev is the previous record, or the key itself tagged with 0x80000000 when the
// record is first (the key's firstImport then points back at it).
struct IsysImportRecord {        // guess
    std::uint32_t strHashValue;  // guess
    std::uint32_t symbol;        // guess
    std::uint32_t prev;          // guess
    std::uint32_t next;          // guess
};
static_assert(offsetof(IsysImportRecord, strHashValue) == 0x0);
static_assert(offsetof(IsysImportRecord, symbol) == 0x4);
static_assert(offsetof(IsysImportRecord, prev) == 0x8);
static_assert(offsetof(IsysImportRecord, next) == 0xC);
static_assert(sizeof(IsysImportRecord) == 0x10);

// The PS2 StrHash table header AddStrHashKey links keys into: a power-of-two bucket count and the bucket array.
struct StrHashRoot {            // guess
    std::uint32_t bucketCount;  // guess
    std::uint32_t buckets;      // guess
};
static_assert(offsetof(StrHashRoot, bucketCount) == 0x0);
static_assert(offsetof(StrHashRoot, buckets) == 0x4);
static_assert(sizeof(StrHashRoot) == 0x8);

}  // namespace kernel
