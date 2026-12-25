#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// One of the 8 records of the cell sg2VabTable, 44 bytes apart, indexed by vab id. type is 0 when
// the id is free; Sg2VabParseHeader fills it from an "SShd" header (hd holds it).
struct Sg2Vab {
    std::int32_t type;  // guess
    std::int32_t unused_hdAddr;  // written (the header address, as hd), never read
    std::int32_t unused_08;      // only zeroed
    std::int32_t bd;
    std::int32_t seMasterVol;
    std::int32_t hd;        // guess
    std::int32_t velCount;  // guess
    std::int32_t velTbl;
    std::int32_t lfoCount;  // guess
    std::int32_t lfoBase;   // guess
    std::int32_t lfoTbl;
};
static_assert(offsetof(Sg2Vab, type) == 0x0);
static_assert(offsetof(Sg2Vab, unused_hdAddr) == 0x4);
static_assert(offsetof(Sg2Vab, unused_08) == 0x8);
static_assert(offsetof(Sg2Vab, bd) == 0xC);
static_assert(offsetof(Sg2Vab, seMasterVol) == 0x10);
static_assert(offsetof(Sg2Vab, hd) == 0x14);
static_assert(offsetof(Sg2Vab, velCount) == 0x18);
static_assert(offsetof(Sg2Vab, velTbl) == 0x1C);
static_assert(offsetof(Sg2Vab, lfoCount) == 0x20);
static_assert(offsetof(Sg2Vab, lfoBase) == 0x24);
static_assert(offsetof(Sg2Vab, lfoTbl) == 0x28);
static_assert(sizeof(Sg2Vab) == 0x2C);

}  // namespace kernel

inline ::kernel::Sg2Vab* sg2VabTable() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2Vab>(cell::kernel::sg2VabTable);
}
