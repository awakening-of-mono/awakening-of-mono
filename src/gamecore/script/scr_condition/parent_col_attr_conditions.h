#pragma once
#include "scr_condition_decls.h"
#include <cstdint>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {

// Exact port of SCRConditionPlayerParentColAttr (RETAIL GAMECORE 0x4021D888)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FB858 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerParentColAttr is hookable
inline bool SCRConditionPlayerParentColAttr(void* ctx, uint64_t colAttrMask, uint64_t colAttrExpected,
                                            uint32_t refAddr) {
    AOM_MOD_HOOK(SCRConditionPlayerParentColAttr, ctx, colAttrMask, colAttrExpected, refAddr);
    ::gamecore::SCRDataCtrlWork* const scrWork = getSCRDataCtrlWork(ctx);  // 401fb87c
    const uint32_t word = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(refAddr));
    const uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t c = (back != 0 ? *::kernel::ps2mem::ps2ptr<const int32_t>(refAddr - back) : 0);  // 401fb8a4
    int32_t objPtr = 0;
    if (c != 0 && c != DldSysUndefSymbol) {
        objPtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(c))->dataAdrs);  // 401fb8c4
    }
    const uint32_t playerObj = scrWork->playerObj.addr;

    bool gate;
    if (objPtr != 0 &&
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(objPtr))->loadedObj) != 0) {
        const int32_t colCont2 = getPlayerColCont2(playerObj);  // 401fb8e4
        gate = ColCont2_IsParentObj(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(colCont2)),
                                    objPtr);  // 401fb8f0
    } else {
        gate = (back != 0 ? *::kernel::ps2mem::ps2ptr<const int32_t>(refAddr - back) : 0) == 0;  // 401fb924
    }
    if (!gate) {
        return false;
    }
    const int32_t colCont2 = getPlayerColCont2(playerObj);                     // 401fb934
    return ColCont2_IsColStatus(colCont2, colAttrMask, colAttrExpected) != 0;  // 401fb944/4c
}

// Exact port of SCRConditionPlayerParentColAttrAndEquipmentCheck (RETAIL GAMECORE 0x4021DA68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBA38 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerParentColAttrAndEquipmentCheck is hookable
inline bool SCRConditionPlayerParentColAttrAndEquipmentCheck(void* charaObj, void* parentRef, uint64_t colAttrMask,
                                                             uint64_t colAttrExpected) {
    AOM_MOD_HOOK(SCRConditionPlayerParentColAttrAndEquipmentCheck, charaObj, parentRef, colAttrMask, colAttrExpected);
    std::int32_t cloakOn = equipmentInvisibilityCloak();
    bool result = false;

    if (cloakOn == 0) {                                                    // Cloak NOT equipped
        ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(charaObj);  // 401fba70
        void* playerObj3 = reinterpret_cast<void*>(static_cast<uintptr_t>(ctrl->playerObj.addr));

        // Extract object pointer from heap metadata (PS2 heap pattern)
        uint32_t* heapPtr = reinterpret_cast<uint32_t*>(parentRef);
        uint32_t relOffset = (*heapPtr) & ::kernel::ps2mem::kBackRefOffsetMask;
        int objSheet;
        if (relOffset == 0) {
            objSheet = 0;
        } else {
            objSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(heapPtr) - relOffset);
        }

        int gameObj;
        // Check for null or global null marker
        if (objSheet == 0) {
            gameObj = 0;
        } else if (objSheet == DldSysUndefSymbol) {
            gameObj = 0;
        } else {
            // Get object data at +0x10
            gameObj = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(objSheet))->dataAdrs);
        }

        bool parentMatch;
        if ((gameObj == 0) ||
            (static_cast<int>(
                 ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj) ==
             0)) {
            // No valid geometry - check if base heap pointer is null
            relOffset = (*heapPtr) & ::kernel::ps2mem::kBackRefOffsetMask;
            int basePtr = (relOffset == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(heapPtr) - relOffset);
            parentMatch = (basePtr == 0);
        } else {
            // Check parent collision
            parentMatch = false;
            void* colCont7 = reinterpret_cast<void*>(static_cast<intptr_t>(
                getPlayerColCont2(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj3)))));
            bool isParent = ColCont2_IsParentObj(colCont7, gameObj);
            if (isParent) {
                parentMatch = true;
            }
        }

        result = false;
        if (parentMatch) {
            // Parent matches - check collision status
            int32_t colCont7b = getPlayerColCont2(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj3)));
            std::int32_t colStatus = ColCont2_IsColStatus(colCont7b, colAttrMask, colAttrExpected);
            result = (colStatus != 0);
        }
    }

    return result;
}

// Exact port of SCRConditionPlayerParentRangeColAttrAndEquipmentCheck (RETAIL GAMECORE 0x4021DB98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBB68 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerParentRangeColAttrAndEquipmentCheck is hookable
inline uint32_t SCRConditionPlayerParentRangeColAttrAndEquipmentCheck(void* charaObj, int64_t colAttrMask,
                                                                      int64_t attrFrom, int64_t attrTo) {
    AOM_MOD_HOOK(SCRConditionPlayerParentRangeColAttrAndEquipmentCheck, charaObj, colAttrMask, attrFrom, attrTo);
    int64_t cloakOn = equipmentInvisibilityCloak();
    bool matches;

    if (cloakOn == 0) {  // Cloak NOT equipped
        int64_t attrStep = 0x200000;
        ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(charaObj);  // 401fbba8
        void* playerObjR = reinterpret_cast<void*>(static_cast<uintptr_t>(ctrl->playerObj.addr));

        // Check initial collision type
        if ((colAttrMask != ::manager::kCollisionAttrEventMask) &&
            (attrStep = 0x800000000000, colAttrMask != ::manager::kCollisionAttrDpMask)) {
            return 0;
        }

        // Loop through range checking collision status
        std::int32_t colStatus = 0;
        do {
            if (attrTo < attrFrom) {
                return 0;
            }
            int32_t colCont4 = getPlayerColCont2(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(playerObjR)));
            colStatus = ColCont2_IsColStatus(colCont4, colAttrMask, attrFrom);
            attrFrom = attrFrom + attrStep;
        } while (colStatus == 0);

        matches = true;
    } else {
        matches = false;
    }

    return matches;
}

// Exact port of SCRConditionMyselfParentColAttr (RETAIL GAMECORE 0x4021DDC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBCE8 -- character class offsets
// UPGRADED: mods -- SCRConditionMyselfParentColAttr is hookable
inline bool SCRConditionMyselfParentColAttr(void* charaObj, uintptr_t colAttrMask, uintptr_t colAttrExpected) {
    AOM_MOD_HOOK(SCRConditionMyselfParentColAttr, charaObj, colAttrMask, colAttrExpected);
    ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    if (layoutClass->hasGeometryPointer == 0) {
        return false;
    }

    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    uint64_t colAttr = charaClass->parentColAttr;

    if (colAttrExpected == 0xffffffffffffffffULL) {
        // Any match (bitmask test)
        return (colAttr & colAttrMask) != 0;
    } else {
        // Exact match
        return colAttrExpected == (colAttr & colAttrMask);
    }
}
}  // namespace gamecore
