#pragma once

#include <cstdint>
#include "script_obj_def_struct.h"

namespace manager {

// Exact port of GetLayoutObjWorkSize (RETAIL MANAGER 0x40277238)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026F428 -- setup block +0x0C is a resource entry (model data at its +8)
// UPGRADED: mods -- GetLayoutObjWorkSize is hookable
inline int32_t GetLayoutObjWorkSize(int32_t params) {
    AOM_MOD_HOOK(GetLayoutObjWorkSize, params);
    ::manager::LayoutObjCreateParam* const paramsObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<std::uint32_t>(params));
    int32_t modelWorkSize = 0;
    int32_t modelEntry = static_cast<int32_t>(paramsObj->clothModel.addr);
    if (modelEntry != 0) {
        int32_t modelData = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<std::uint32_t>(modelEntry))->resource);
        int32_t modelResource = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(modelData))->entry);
        modelWorkSize = GetClothWorkSize(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(modelResource)));
    }

    return modelWorkSize + calculateSkeletonBufferSize(params);
}

}  // namespace manager
