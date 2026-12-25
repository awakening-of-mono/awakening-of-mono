#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "../game_util.h"
#include "../effects/wind.h"
#include "../camera/camera_obj_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "skel_obj_def_struct.h"
#include "../animation/skel_focus_def_struct.h"

namespace manager {

// Forward declarations for external dependencies
extern ::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* obj);

// Exact port of copyLayoutNodeIDs (RETAIL MANAGER 0x40281F00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40279B20 -- skeleton node entries are 0x34 bytes (preview 0x30)
// UPGRADED: mods -- copyLayoutNodeIDs is hookable
inline void copyLayoutNodeIDs(uint32_t* objRef) {
    AOM_MOD_HOOK(copyLayoutNodeIDs, objRef);
    extern int32_t DldSysUndefSymbol;  // global marker value

    // Decode object handle to get base/index
    uint32_t handleValue = *objRef;
    uint32_t offsetMask = handleValue & ::kernel::ps2mem::kBackRefOffsetMask;

    int32_t objBase = 0;
    if (offsetMask != 0) {
        objBase = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(objRef) - offsetMask);
    }

    int32_t entryCount = 0;
    if (objBase != 0 && objBase != DldSysUndefSymbol) {
        entryCount = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objBase))->count);
    }

    if (entryCount == 0)
        return;

    // Get entry table base
    int32_t entryTableBase = 0;
    if (offsetMask != 0) {
        objBase = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(objRef) - offsetMask);
    }
    if (objBase != 0 && objBase != DldSysUndefSymbol) {
        int32_t resourceTablePtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objBase))->type.addr);
        int32_t stride = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(resourceTablePtr))->recordSize);
        uint32_t index = (handleValue >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        entryTableBase =
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objBase))->dataAdrs) +
            index * stride;
    }

    // Iterate through entries
    for (int i = 0; i < entryCount; i++) {
        ::manager::SkelLayoutNodeEntry* const entry = ::kernel::ps2mem::ps2ptr<::manager::SkelLayoutNodeEntry>(
            static_cast<std::uint32_t>(entryTableBase + i * static_cast<int>(sizeof(::manager::SkelLayoutNodeEntry))));

        // Copy node ID from resource ref at entry+0x04 to entry+0x08
        uint32_t resRef = entry->nodeRef;
        uint32_t resOffsetMask = resRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t resBase = 0;
        if (resOffsetMask != 0) {
            resBase = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(&entry->nodeRef) - resOffsetMask);
        }
        int32_t resourcePtr = 0;
        if (resBase != 0 && resBase != DldSysUndefSymbol) {
            int32_t resTable = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(resBase))->type.addr);
            int32_t resStride = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(resTable))->recordSize);
            uint32_t resIndex = (resRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            resourcePtr =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(resBase))->dataAdrs) +
                resIndex * resStride;
        }
        // 0x40279c44 `lhu v0,8(v0)` runs with v0 = 0 for an unresolved ref: a page-0 read.
        entry->nodeId =
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<uint32_t>(resourcePtr))->focusNodeHalves[0];

        // Copy parent node ID from parent ref at entry+0x1c to entry+0x20
        uint32_t parentRef = entry->parentNodeRef;
        uint32_t parentOffsetMask = parentRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t parentBase = 0;
        if (parentOffsetMask != 0) {
            parentBase =
                *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(&entry->parentNodeRef) - parentOffsetMask);
        }
        int32_t parentPtr = 0;
        if (parentBase != 0 && parentBase != DldSysUndefSymbol) {
            int32_t parentTable = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(parentBase))->type.addr);
            int32_t parentStride = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(parentTable))->recordSize);
            uint32_t parentIndex =
                (parentRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            parentPtr =
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(parentBase))->dataAdrs) +
                parentIndex * parentStride;
        }

        if (parentPtr == 0) {
            entry->parentNodeId = 0xffff;
        } else {
            entry->parentNodeId =
                ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(parentPtr))
                    ->focusNodeHalves[0];
        }
    }
}

// Forward decl: MatchLayoutChildrenAgainstNameTables (0x40279930).
void MatchLayoutChildrenAgainstNameTables(int* skeleton, uint32_t* nameTableRef);

// Exact port of skelSegInit (PREVIEW MANAGER 0x4027EFA8):
// UPGRADED: mods -- skelSegInit is hookable
inline void skelSegInit(int skelSheet) {
    AOM_MOD_HOOK(skelSegInit, skelSheet);
    int32_t count = static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(skelSheet))->count) -
                    1;
    if (count == -1)
        return;  // beq s4,v0(-1)
    int32_t record = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(skelSheet))->dataAdrs);  // s3
    do {
        int32_t skelRes = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<SkelObjDef>(static_cast<std::uint32_t>(record))->skeletonResource);
        // Inner loop: two name-table passes (a1 = record+0x18, then record+0x1c).
        int32_t nameTable = record + static_cast<int32_t>(offsetof(SkelObjDef, nameTables));
        for (int32_t pass = 1; pass != -1; --pass) {
            int32_t moduleEntry = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(skelRes))->entry);
            int32_t curNameTable = nameTable;
            nameTable += 4;
            MatchLayoutChildrenAgainstNameTables(reinterpret_cast<int*>(static_cast<uintptr_t>(moduleEntry)),
                                                 reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(curNameTable)));
        }
        copyLayoutNodeIDs(&::kernel::ps2mem::ps2ptr<SkelObjDef>(static_cast<std::uint32_t>(record))->layoutNodes);
        --count;
        record += static_cast<int32_t>(sizeof(SkelObjDef));
    } while (count != -1);
}

}  // namespace manager

#include "layout_obj_init_flush.h"
// === end transitional wrapper ===
