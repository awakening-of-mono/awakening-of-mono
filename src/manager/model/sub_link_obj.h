#pragma once

#include <cstdint>
#include <cstring>
#include "sub_link_class_struct.h"

namespace manager {

// Exact port of CreateSubLinkObj (PREVIEW MANAGER 0x4028fbb8):

// Exact port of CreateSubLinkObjByGeometryPointer (PREVIEW MANAGER 0x4028fd20):

// Exact port of CreateWindowObj (PREVIEW MANAGER 0x402CF5B0):

// Exact port of DeleteModifiedManager (PREVIEW MANAGER 0x402C1298):
// UPGRADED: mods -- DeleteModifiedManager is hookable
inline void DeleteModifiedManager() {
    AOM_MOD_HOOK(DeleteModifiedManager);
}

inline int32_t DeleteTwoWayLink(int32_t nodeAddr);
// Exact port of DeleteSubLinkObjLink (PREVIEW MANAGER 0x4028FCF8)
// UPGRADED: mods -- DeleteSubLinkObjLink is hookable
inline void DeleteSubLinkObjLink(uint8_t* obj) {
    AOM_MOD_HOOK(DeleteSubLinkObjLink, obj);
    uint8_t* link =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kSubLinkObj) ? (obj + 0x1c) : nullptr;
    // j 0x002c1328 (tail call, always taken — a0 may be null)
    DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(link)));
}

// Exact port of GetSubLinkClass (PREVIEW MANAGER 0x4028fb98):
// UPGRADED: mods -- GetSubLinkClass is hookable
inline SubLinkClass* GetSubLinkClass(int objPtr) {
    AOM_MOD_HOOK(GetSubLinkClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kSubLinkObj
               ? &::kernel::ps2mem::ps2ptr<SubLinkObj>(o)->subLink1C
               : nullptr;  // movn v0,zero,v1
}

// Exact port of SetSubLinkObjDeleteFuncInfo (PREVIEW MANAGER 0x4028FCA8)
// 0x400dfce0 `j 0x4012821c` relocates R_MIPS_26 name='memcpy' sym.sect=0: the boot ELF's memcpy
// (vaddr 0x0012821C), not a GAMECORE address. a2 is the memcpy SOURCE, so it is a host pointer:
// callers hand over host stack buffers as well as arena blocks.
// UPGRADED: mods -- SetSubLinkObjDeleteFuncInfo is hookable
inline void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc, int64_t infoSize) {
    AOM_MOD_HOOK(SetSubLinkObjDeleteFuncInfo, obj, deleteFunc, infoSrc, infoSize);
    SubLinkClass* const link = (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kSubLinkObj)
                                   ? &reinterpret_cast<SubLinkObj*>(obj)->subLink1C
                                   : ::kernel::ps2mem::ps2lowp<SubLinkClass>(0);
    link->deleteFunc = static_cast<uint32_t>(deleteFunc);  // 400dfccc sw a1,12(v0)
    if (infoSrc != nullptr) {                           // 400dfcd0 beq v1,zero
        std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(  // 400dfcd8 lw a0,16(v0)
                        link->deleteFuncInfo),
                    infoSrc, static_cast<size_t>(infoSize));  // 400dfce0 j memcpy
    }
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
