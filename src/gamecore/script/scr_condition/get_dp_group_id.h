#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"
#include "scr_condition_decls.h"
#include <cstdint>
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_dp_relate_struct.h"

namespace gamecore {

extern void* GetSCRCharaAIWorkPtr(void* obj);
extern int getPlayerColCont2(uint32_t param);
extern std::int32_t ColCont2_IsColStatus(int32_t colCont2, uint64_t param2, uint64_t param3);
extern bool ColCont2_IsParentObj(void* colCont2, int objPtr);

// Exact port of getDPGroupID (RETAIL GAMECORE 0x4021C6C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FA668 -- script control work offsets
// UPGRADED: mods -- getDPGroupID is hookable
inline int getDPGroupID(void* selfObj, void* dpRelateRef) {
    AOM_MOD_HOOK(getDPGroupID, selfObj, dpRelateRef);
    // Get AI work pointer and align to 16 bytes
    // The delay slot (`daddu s8,a0,zero`) only COPIES a0, so the callee receives
    // this function's own selfObj.
    intptr_t aiWork = reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(selfObj));
    // s7 = (aiWork + 19) & ~0xF - align up to 16-byte boundary with +3 padding
    ::gamecore::SCRDataCtrlWork* ctrlWork = reinterpret_cast<::gamecore::SCRDataCtrlWork*>((aiWork + 19) & ~0xF);

    uint8_t* s0 = reinterpret_cast<uint8_t*>(dpRelateRef);

    // First tagged pointer resolution: get entry list pointer
    uint32_t packedField = *reinterpret_cast<uint32_t*>(s0);
    uint32_t offset = packedField & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t base = 0;
    if (offset != 0) {
        base = *reinterpret_cast<int32_t*>(s0 - offset);
    }

    // Resolve to s2 (entry list pointer)
    int32_t entryList = 0;
    if (base != 0 && base != DldSysUndefSymbol) {
        entryList = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs);
    }

    if (entryList == 0) {
        return -1;
    }

    // Second resolution for count (s3) - using same packed field
    int32_t entryCount = 0;
    offset = packedField & ::kernel::ps2mem::kBackRefOffsetMask;
    base = 0;
    if (offset != 0) {
        base = *reinterpret_cast<int32_t*>(s0 - offset);
    }
    if (base != 0 && base != DldSysUndefSymbol) {
        entryCount = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->count);
    }

    if (entryCount <= 0) {
        return -1;
    }

    // Iterate through entries (32 bytes each)
    ::gamecore::SCRDpRelate* entry =
        ::kernel::ps2mem::ps2ptr<::gamecore::SCRDpRelate>(static_cast<std::uint32_t>(entryList));
    for (int32_t entryIdx = 0; entryIdx < entryCount; entryIdx++) {
        uint8_t* parentRef = reinterpret_cast<uint8_t*>(&entry->parentObj);

        // Tagged pointer resolution from s1
        uint32_t parentField = *reinterpret_cast<uint32_t*>(parentRef);
        uint32_t parentOffset = parentField & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t parentBase = 0;
        if (parentOffset != 0) {
            parentBase = *reinterpret_cast<int32_t*>(parentRef - parentOffset);
        }

        // Resolve s0 from s1
        int32_t parentObj = 0;
        if (parentBase != 0 && parentBase != DldSysUndefSymbol) {
            uint32_t indexField =
                (parentField >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            int32_t baseP8 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(parentBase))
                    ->type.addr);
            int32_t baseP16 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(parentBase))
                    ->dataAdrs);
            int32_t stride = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(baseP8))->recordSize);
            parentObj = baseP16 + (indexField * stride);
        }

        // Check collision status (s4)
        int32_t colStatusOk = 1;  // default: assume condition passes
        int64_t entryField8 = entry->colStatus0;
        if (entryField8 != -1) {
            // Get player collision container
            int32_t colCont2 = getPlayerColCont2(ctrlWork->playerObj.addr);
            // Check collision status
            int64_t entryField16 = entry->colStatus1;
            colStatusOk =
                ColCont2_IsColStatus(colCont2, static_cast<uint64_t>(entryField8), static_cast<uint64_t>(entryField16));
        }

        // Check parent object (s1 flag)
        bool parentOk = false;
        if (parentObj != 0) {
            // Get player collision container
            void* colCont2 =
                reinterpret_cast<void*>(static_cast<intptr_t>(getPlayerColCont2(ctrlWork->playerObj.addr)));
            // Check if parent object matches
            parentOk = ColCont2_IsParentObj(colCont2, parentObj) != 0;
        } else {
            // If no resolved pointer, check if the tagged pointer field itself was non-zero
            // s1Flag = (s1Field & 0x3ffff) == 0 ? 0 : 1, then invert
            // Actually: sltiu s1,v0,1 means s1 = (v0 < 1) = (v0 == 0) ? 1 : 0
            uint32_t parentRefOffset = parentField & ::kernel::ps2mem::kBackRefOffsetMask;
            if (parentRefOffset != 0) {
                int32_t taggedBase = *reinterpret_cast<int32_t*>(parentRef - parentRefOffset);
                parentOk = taggedBase == 0;  // sltiu v0,1 -> s1
            } else {
                parentOk = true;  // zero offset means no base, so s1 = 1
            }
        }

        // `beql s4,zero` and `beq s1,zero` BOTH branch PAST the call, so
        // the gate is s4 != 0 AND s1 != 0.
        if (colStatusOk != 0 && parentOk) {
            if (execCondition(reinterpret_cast<uint64_t>(selfObj), reinterpret_cast<uint64_t>(&entry->condition)) !=
                0) {
                return entry->groupId;
            }
        }

        ++entry;
    }

    // No match found
    return -1;
}

}  // namespace gamecore
