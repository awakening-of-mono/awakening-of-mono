#pragma once

#include "script_conditions_path_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {
// Exact port of SCRConditionGameObjParentColAttr (RETAIL GAMECORE 0x4021DE48).
// UPGRADED: mods -- SCRConditionGameObjParentColAttr is hookable
inline int32_t SCRConditionGameObjParentColAttr(int32_t selfObj, int64_t unreadA1, int64_t unreadA2, int64_t unreadA3,
                                                int64_t colAttrMask, int64_t colAttrExpected, int64_t unreadT2,
                                                int32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRConditionGameObjParentColAttr, selfObj, unreadA1, unreadA2, unreadA3, colAttrMask, colAttrExpected,
                 unreadT2, gameObjRef);
    const int32_t ptrMask = ::kernel::ps2mem::kBackRefOffsetMask;

    // 4021de90/94 lui v0,%hi / lw v1,%lo -- R_MIPS_HI16/LO16 name='DldSysUndefSymbol'.
    int32_t* const dldSysUndefSymbol = &::gamecore::DldSysUndefSymbol;

    // 4021de68-de88: decode the packed descriptor in t3 into a game object.
    const int32_t desc = *gameObjRef;           // 4021de68 lw v1,0(t3)
    int32_t gameObj = 0;                        // 4021de88 daddu t3,zero
    if ((desc & ptrMask) != 0) {                // 4021de6c/de70
        gameObj = *reinterpret_cast<int32_t*>(  // 4021de78 subu, de80 lw
            reinterpret_cast<uint8_t*>(gameObjRef) - (desc & ptrMask));
    }

    // 4021de8c-dea8: objectInstance = *(gameObj + 0x10), unless gameObj is null or is the
    // DldSysUndefSymbol sentinel.
    int32_t objectInstance = 0;
    if (gameObj != 0 && gameObj != *dldSysUndefSymbol) {  // 4021de8c / de98
        objectInstance =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(gameObj))
                                     ->dataAdrs);  // 4021dea4 lw s0,16(t3)
    }
    if (objectInstance == 0) {  // 4021deac beq s0,zero
        return 0;               // 4021deb0 v0 = 0
    }

    const int32_t objState = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(objectInstance))->loadedObj);
    if (objState == 0) {  // 4021deb8 beql a0,zero
        return 0;
    }

    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objState)));
    if (layoutClass->hasGeometryPointer == 0) {
        return 0;  // 4021decc/ded0
    }

    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objState)));
    const uint64_t colAttr = charClass->parentColAttr;

    if (colAttrExpected == -1) {  // 4021dee4 beq s1,-1
        return ((colAttr & static_cast<uint64_t>(colAttrMask)) != 0) ? 1 : 0;
    }
    return ((static_cast<uint64_t>(colAttrExpected) ^ (colAttr & static_cast<uint64_t>(colAttrMask))) == 0) ? 1 : 0;
}

}  // namespace gamecore
