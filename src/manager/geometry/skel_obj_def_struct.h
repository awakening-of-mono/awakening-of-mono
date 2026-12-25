#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A `_SkelObjDef` record (csv skelobj_def, 0x24): skelSegInit steps the sheet by 0x24.
struct SkelObjDef {
    std::uint8_t pad00[0x8];
    std::uint32_t
        skeletonResource;  // loadCdXffFile's IsysModuleObj (SheetEntryLoadSlot::result); entry is the SkeletonRec  // guess
    std::uint8_t pad0C[0xC];
    std::uint32_t nameTables[2];  // packed refs, each handed to MatchLayoutChildrenAgainstNameTables  // guess
    std::uint32_t layoutNodes;    // packed ref copyLayoutNodeIDs resolves  // guess
};
static_assert(offsetof(SkelObjDef, skeletonResource) == 0x8);
static_assert(offsetof(SkelObjDef, nameTables) == 0x18);
static_assert(offsetof(SkelObjDef, layoutNodes) == 0x20);
static_assert(sizeof(SkelObjDef) == 0x24);

// One record of the sheet SkelObjDef::layoutNodes resolves to (retail stride 0x34, preview 0x30): copyLayoutNodeIDs
// copies the +0x08 halfword of each packed ref's target into the halfword after the ref.
struct SkelLayoutNodeEntry {  // guess
    std::uint8_t pad00[0x4];
    std::uint32_t nodeRef;  // guess
    std::uint16_t nodeId;   // guess
    std::uint8_t pad0A[0x12];
    std::uint32_t parentNodeRef;  // guess
    std::uint16_t parentNodeId;   // guess
    std::uint8_t pad22[0x12];
};
static_assert(offsetof(SkelLayoutNodeEntry, nodeRef) == 0x4);
static_assert(offsetof(SkelLayoutNodeEntry, nodeId) == 0x8);
static_assert(offsetof(SkelLayoutNodeEntry, parentNodeRef) == 0x1C);
static_assert(offsetof(SkelLayoutNodeEntry, parentNodeId) == 0x20);
static_assert(sizeof(SkelLayoutNodeEntry) == 0x34);

}  // namespace manager
