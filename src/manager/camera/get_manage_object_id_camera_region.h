#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "camera_region_struct.h"

namespace manager {

// Exact port of get_manage_object_id_camera_region (RETAIL MANAGER 0x402EA658)
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- no region or no resource returns -1
// UPGRADED: mods -- get_manage_object_id_camera_region is hookable
inline int32_t get_manage_object_id_camera_region(int32_t regionPtr) {
    AOM_MOD_HOOK(get_manage_object_id_camera_region, regionPtr);
    if (regionPtr == 0)
        return -1;
    const int32_t resourcePtr = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegion>(static_cast<std::uint32_t>(regionPtr))->resource);
    if (resourcePtr == 0)
        return -1;
    return ::kernel::ps2mem::ps2ptr<const ::manager::CameraRegionResource>(static_cast<std::uint32_t>(resourcePtr))
        ->manageObjectId;
}

}  // namespace manager
