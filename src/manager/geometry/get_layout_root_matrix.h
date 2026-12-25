#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "layout_class_struct.h"

namespace manager {

// Exact port of GetLayoutRootMatrix (PREVIEW MANAGER 0x40270AA8):
// UPGRADED: mods -- GetLayoutRootMatrix is hookable
inline void GetLayoutRootMatrix(float* out, int32_t lcRaw) {
    AOM_MOD_HOOK(GetLayoutRootMatrix, out, lcRaw);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lcRaw));
    using namespace vu0;
    // Load quaternion from *(lc+0x13C) and build rotation matrix
    const float* qPtr = ::kernel::ps2mem::ps2ptr<const float>(  // 400c0aac lw v0,316(a1)
        lc->quatPtr.addr);
    float i = qPtr[0], j = qPtr[1], k = qPtr[2], s = qPtr[3];
    float ii = i * i, jj = j * j, kk = k * k;
    float ij = i * j, ik = i * k, jk = j * k, si = s * i, sj = s * j, sk = s * k;
    out[0] = 1 - 2 * (jj + kk);
    out[1] = 2 * (ij - sk);
    out[2] = 2 * (ik + sj);
    out[3] = 0;  // vf14
    out[4] = 2 * (ij + sk);
    out[5] = 1 - 2 * (ii + kk);
    out[6] = 2 * (jk - si);
    out[7] = 0;  // vf15
    out[8] = 2 * (ik - sj);
    out[9] = 2 * (jk + si);
    out[10] = 1 - 2 * (ii + jj);
    out[11] = 0;  // vf16
    // Copy position from *(lc+0x134) as 4th row, w=1
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    const float* pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));
    out[12] = pos[0];
    out[13] = pos[1];
    out[14] = pos[2];
    out[15] = 1.0f;
}

// Exact port of GetAliasLayoutObjWorkSize (RETAIL MANAGER 0x402789C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270BB0 -- the cloth def is read through (+0x0C)->+0x08->+0x20
// UPGRADED: mods -- GetAliasLayoutObjWorkSize is hookable
inline int32_t GetAliasLayoutObjWorkSize(void* objPtr) {
    AOM_MOD_HOOK(GetAliasLayoutObjWorkSize, objPtr);
    const uint32_t clothModelAddr =
        reinterpret_cast<::manager::LayoutObjCreateParam*>(objPtr)->clothModel.addr;  // 402789d0
    if (clothModelAddr == 0)
        return 0;
    const uint32_t inner =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(clothModelAddr)->resource;  // 402789dc lw v0,8(v1)
    int32_t modelRes =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(inner)->entry);  // 402789e4 lw a0,32(v0)
    return GetClothWorkSize(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(modelRes)));
}

// Exact port of GetLayoutParentObj (PREVIEW MANAGER 0x40270b30):
// UPGRADED: mods -- GetLayoutParentObj is hookable
inline int GetLayoutParentObj(uint8_t* layoutClassRaw) {
    AOM_MOD_HOOK(GetLayoutParentObj, layoutClassRaw);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClassRaw));
    ::manager::LayoutClass* const lc = layoutClass;
    if (lc->hasGeometryPointer == 0)
        return 0;
    return GetGeometryPointerObject(&lc->geometryPointer);
}

// Exact port of getSeqNo (PREVIEW MANAGER 0x40270B60)
// UPGRADED: mods -- getSeqNo is hookable
inline uint16_t getSeqNo() {
    AOM_MOD_HOOK(getSeqNo);
    static uint16_t* g_seqNo = &::layoutSeqNo();
    uint16_t val = *g_seqNo;
    (*g_seqNo)++;
    return val;
}

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
