#include "character_class_struct.h"
#include "../geometry/layout_class_struct.h"
struct MotShiftCallBackElem {
    int32_t motionId;
    void* entryFunc;  // code*
    void* leaveFunc;  // code*
    int32_t userData;
};

// Exact port of CallMotShiftCallBackElemLeaveFunc (PREVIEW MANAGER 0x402439b8)

// Exact port of CalcRootFitting (PREVIEW MANAGER 0x40262150)

// Exact port of CharaCtrlSetOutsideScriptCtrlStatus (RETAIL MANAGER 0x40251798)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CEF8 -- character class offsets
// UPGRADED: mods -- CharaCtrlSetOutsideScriptCtrlStatus is hookable
// a0 is the OBJECT, not a resolved CharacterClass.
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex) {
    AOM_MOD_HOOK(CharaCtrlSetOutsideScriptCtrlStatus, obj, bitIndex);
    const int32_t objId = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    if (charClass == 0) {
        uint8_t* const layoutClass =
            reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId))));
        ::manager::LayoutClass* const layoutClassObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
        if (layoutClass == 0)
            return;
        if (layoutClassObj->hasGeometryPointer == 0)
            return;
        const int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);
        if (geoObj == 0)
            return;
        if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(geoObj))->type !=
            ::kernel::kScriptLwsOrientObj)
            return;
        charClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
        if (charClass == 0)
            return;
    }
    uint64_t status;
    std::memcpy(&status, &charClass->controlDef.outsideScriptCtrlStatus, sizeof(uint64_t));
    status |= (1ULL << (static_cast<uint32_t>(bitIndex) & 63u));  // 4009cf6c dsllv
    std::memcpy(&charClass->controlDef.outsideScriptCtrlStatus, &status, sizeof(uint64_t));
}
