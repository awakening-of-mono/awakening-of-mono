#pragma once

#include <cstddef>
#include <cstdint>
#include "isys_obj_struct.h"

namespace kernel {

enum IsysModuleFlags : std::uint32_t {        // guess
    kIsysModSymbolCountMask = 0x1FFFFFFFu,    // guess
    kIsysModRelocated = 0x20000000u,          // guess
    kIsysModPrelinked = 0x40000000u,          // guess
    kIsysModSymbolsRegistered = 0x80000000u,  // guess
    kIsysModFlagMask = 0xE0000000u,           // guess
};

// An isys module object. isysCreateModuleObjExisted creates type 1 with base size 0x38; isysCreateModuleObj
// and isysCreateModuleObjFromFile create type 2 with base size 0x40, the only kind with name / allocSize.
// elfInfo is the module's ElfInfoHeader.
struct IsysModuleObj {
    IsysObj header;
    std::uint32_t elfInfo;  // guess
    std::uint32_t entry;    // guess
    std::uint32_t symbolKeys;       // guess
    std::uint32_t importRecords;    // guess
    std::uint32_t flags;            // guess
    std::uint32_t undefRelocCount;  // guess
    std::uint32_t undefRelocs;      // guess
    std::uint32_t name;             // guess
    std::uint32_t allocSize;        // guess
};
static_assert(offsetof(IsysModuleObj, header) == 0x0);
static_assert(offsetof(IsysModuleObj, elfInfo) == 0x1C);
static_assert(offsetof(IsysModuleObj, entry) == 0x20);
static_assert(offsetof(IsysModuleObj, symbolKeys) == 0x24);
static_assert(offsetof(IsysModuleObj, importRecords) == 0x28);
static_assert(offsetof(IsysModuleObj, flags) == 0x2C);
static_assert(offsetof(IsysModuleObj, undefRelocCount) == 0x30);
static_assert(offsetof(IsysModuleObj, undefRelocs) == 0x34);
static_assert(offsetof(IsysModuleObj, name) == 0x38);
static_assert(offsetof(IsysModuleObj, allocSize) == 0x3C);
static_assert(sizeof(IsysModuleObj) == 0x40);

}  // namespace kernel
