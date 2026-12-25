#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr — PS2 page-0 shadow
#include "layout_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"

namespace manager {

void ForceUnparentLayoutObj(int32_t obj);                               // 0x4026F6D0
int32_t DeleteAllTwoWayLink(uint8_t* head, void (*callback)(int32_t));  // 0x402C1360
int32_t modelGetName(const uint8_t* model);                             // 0x4021D178, defined in manager/model/model.h

// Exact port of layoutObjLinkOwnerClear (PREVIEW MANAGER 0x40270D70), unnamed FUN_40270d70 (image 0x400C0D70, two
// Name invented: not in the binary
// instructions: `jr ra` / `sw zero,0(a0)`).
inline void layoutObjLinkOwnerClear(int32_t owner) {
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(owner)) = 0;  // 400c0d74
}

// Exact port of layoutObjChildUnparentOrDelete (RETAIL MANAGER 0x40278B98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270D78 -- the same body at the retail address
//   400c0d88-400c0e04 is GetLayoutClass inlined (its own 14-entry table at ghidra 0x403181D0 --
//   reloc truetarget, NOT the 0x403081D0 the LO16 decodes to); 400c0e0c-400c0e50 is then
//   ForceUnparentLayoutObj (0x4026F6D0) inlined, which re-calls GetLayoutClass itself.
inline void layoutObjChildUnparentOrDelete(int32_t child) {
    if (GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child))) != 0) {  // 400c0e04
        ForceUnparentLayoutObj(child);                                                           // 400c0e0c..400c0e50
        return;
    }
    if (GetSubLinkClass(child) != nullptr) {    // 400c0e58/60
        ::kernel::isysRequestDeleteObj(child);  // 400c0e70 (tail call)
    }
}

// Exact port of layoutObjChildRequestDelete (PREVIEW MANAGER 0x40270E88), unnamed FUN_40270e88 (image 0x400C0E88, five
// Name invented: not in the binary
// instructions: frame, then `j isysRequestDeleteObj` -- R_MIPS_26 sym.sect=0, a KERNEL import).
inline void layoutObjChildRequestDelete(int32_t child) {
    ::kernel::isysRequestDeleteObj(child);  // 400c0e94 (tail call)
}

inline void FlushLayoutObjImmediate(int32_t obj);  // 0x4026E9D8
inline int64_t FlushLayoutObj(int32_t obj);        // 0x4026E8C8

// Exact port of layoutObjImmediateDeleteType10 (PREVIEW MANAGER 0x40270EA0)
// Name invented: not in the binary
// CreateLayoutObj's immediate-delete function for the type-10 object.
inline void layoutObjImmediateDeleteType10(int32_t obj) {
    FlushLayoutObjImmediate(obj);  // 400c0eac (tail call)
}

// Exact port of layoutObjDestructorType10 (PREVIEW MANAGER 0x40270EB8)
// Name invented: not in the binary
// CreateLayoutObj's destructor for the type-10 object.  The tail call passes FlushLayoutObj's v0 through; the
// reaper's jalr (KERNEL 0x40018630) ignores it.
inline void layoutObjDestructorType10(int32_t obj) {
    FlushLayoutObj(obj);  // 400c0ec4 (tail call)
}

// Exact port of ForceDeleteLayoutObjChildLink (PREVIEW MANAGER 0x4026F730)
// UPGRADED: mods -- ForceDeleteLayoutObjChildLink is hookable
inline void ForceDeleteLayoutObjChildLink(char* obj) {
    AOM_MOD_HOOK(ForceDeleteLayoutObjChildLink, obj);
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(GetLayoutClass(reinterpret_cast<uint8_t*>(obj))));  // 400bf738-400bf7b0
    DeleteAllTwoWayLink(lc->childLinks,
                        &layoutObjChildRequestDelete);  // 400bf7c4 tail call, a1 = 0x40270E88
}

// Exact port of ForceUnparentLayoutObjChildLink (PREVIEW MANAGER 0x4026F8C8)
// UPGRADED: mods -- ForceUnparentLayoutObjChildLink is hookable
inline void ForceUnparentLayoutObjChildLink(char* obj) {
    AOM_MOD_HOOK(ForceUnparentLayoutObjChildLink, obj);
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(GetLayoutClass(reinterpret_cast<uint8_t*>(obj))));  // 400bf8d0-400bf948
    DeleteAllTwoWayLink(lc->childLinks,
                        &layoutObjChildUnparentOrDelete);  // 400bf95c tail call, a1 = 0x40270D78
}

// Exact port of SetLayoutClassRootQuaternion (PREVIEW MANAGER 0x4026F968)
// UPGRADED: mods -- SetLayoutClassRootQuaternion is hookable
void SetLayoutClassRootQuaternion(uint8_t* layoutClassRaw, const float* quat) {
    AOM_MOD_HOOK(SetLayoutClassRootQuaternion, layoutClassRaw, quat);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClassRaw));
    ::manager::LayoutClass* const lc = layoutClass;
    uint8_t* rootQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr);  // 400bf984 lw v0,316(s0)
    std::memcpy(rootQuat, quat, 16);

    if (lc->hasGeometryPointer == 0)
        return;

    float parentQuat[4];
    GetGeometryPointerQuaternion(parentQuat, &lc->geometryPointer);
    kernel::DivQuaternion(&lc->parentLocalQuat[0], quat, parentQuat);
}

// Exact port of GetLayoutClassObjectName (PREVIEW MANAGER 0x4026FBA0)
// UPGRADED: mods -- GetLayoutClassObjectName is hookable
inline const char* GetLayoutClassObjectName(uint8_t* lcRaw) {
    AOM_MOD_HOOK(GetLayoutClassObjectName, lcRaw);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lcRaw));
    const uint32_t matBlock = lc->dispBlock.addr;
    if (matBlock != 0) {  // 400bfbac beql
        const uint32_t head = ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(matBlock)->model.addr;  // 400bfbb4
        if (head != 0) {                                                              // 400bfbb8 beq
            const uint32_t model = ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(head)->entry;  // 400bfbc0
            // 400bfbc4 `j 0x4021d178` -- R_MIPS_26, sym.sect=1, name modelGetName.
            return reinterpret_cast<const char*>(
                static_cast<uintptr_t>(static_cast<uint32_t>(modelGetName(::kernel::ps2mem::ps2ptr<uint8_t>(model)))));
        }
    }
    // PS2: returns the read-only EUC-JP string "nashi" ("none") (LO16 reloc true target; the bare
    // operand decodes 0x40313240).
    // PC: empty string is a safe equivalent for debug-name fallback.
    return "";
}

extern void SetClothAccessSwitch(uint32_t workPtr, char flag);  // 0x402b2ff0 (2-arg leaf)

// Exact port of SetLayoutObjAccessSwitchThisObjOnly (RETAIL MANAGER 0x402780D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402702B8 -- layout class: cloth def table +0x184 -> +0x180
// UPGRADED: mods -- SetLayoutObjAccessSwitchThisObjOnly is hookable
inline uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag) {
    AOM_MOD_HOOK(SetLayoutObjAccessSwitchThisObjOnly, obj, flag);
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(obj);  // same type-dispatch resolution as the binary
    uint8_t* lc = reinterpret_cast<uint8_t*>(lcObj);
    if (lc == 0) {
        return 0;
    }
    char* flagPtr = reinterpret_cast<char*>(&lcObj->collisionEnable);
    if (*flagPtr == static_cast<char>(flag)) {
        return 0;  // flag unchanged -> caller skips child walk
    }
    *flagPtr = static_cast<char>(flag);
    uint32_t clothMgr = lcObj->clothDefs.addr;
    if (clothMgr != 0) {
        uint32_t clothWork = lcObj->clothWork.addr;
        SetClothAccessSwitch(clothWork, static_cast<char>(flag));
    }
    return lc;
}

}  // namespace manager

#include "../root_dynamics/root_dynamics_motion.h"

#include "../character/character_class.h"
#include "layout_class_geometry_includes.h"
// === end transitional wrapper ===
