#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A _FallenLeafData record (fallenleaf_data, 20 bytes, refs 0/4/0xC): the SpecialEffectDef::groupRef target
// of the FALLEN_LEAF and ARROWWATER effects. Ref names come from the record types the retail rows point to.
struct FallenLeafData {
    ::kernel::ps2mem::BackRef<void> effectTexTableRef;   // guess
    ::kernel::ps2mem::BackRef<void> texListRef;          // guess
    std::int32_t blockCount;                             // 0x40-byte blocks in the effect work  // guess
    ::kernel::ps2mem::BackRef<void> effectBoneTableRef;  // guess
    float boundsMargin;                                  // guess
};
static_assert(offsetof(FallenLeafData, effectTexTableRef) == 0x0);
static_assert(offsetof(FallenLeafData, texListRef) == 0x4);
static_assert(offsetof(FallenLeafData, blockCount) == 0x8);
static_assert(offsetof(FallenLeafData, effectBoneTableRef) == 0xC);
static_assert(offsetof(FallenLeafData, boundsMargin) == 0x10);
static_assert(sizeof(FallenLeafData) == 0x14);

}  // namespace gamecore
