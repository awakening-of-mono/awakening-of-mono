#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One cut of a _DemoLWSCutDef: three packed sheet refs. InitLwsDemoOrient builds an orient object from
// sequence and, when nodeObj resolves, a node-position GeometryPointer from nodeObj and nodeSel.
struct DemoLWSCut {          // guess
    std::uint32_t sequence;  // guess
    std::uint32_t nodeObj;   // packed _GameObject reference (NICO.DAT SH_DemoLWSCutDefDEMO1_1 import)  // guess
    std::uint32_t nodeSel;   // packed _SkelFocusDef reference  // guess
};
static_assert(offsetof(DemoLWSCut, sequence) == 0x0);
static_assert(offsetof(DemoLWSCut, nodeObj) == 0x4);
static_assert(offsetof(DemoLWSCut, nodeSel) == 0x8);
static_assert(sizeof(DemoLWSCut) == 0xC);

// The _DemoLWSCutDef sheet record (108 bytes, 27 refs): nine cuts.
struct DemoLWSCutDef {
    DemoLWSCut cuts[9];
};
static_assert(offsetof(DemoLWSCutDef, cuts) == 0x0);
static_assert(sizeof(DemoLWSCutDef) == 0x6C);

}  // namespace manager
