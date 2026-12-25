#pragma once

#include <cstdint>
#include "../geometry/geometry_pointer_struct.h"

namespace manager {
inline void kprintfContextCentering(void* ctx, const char* fmt, ...);
}

namespace manager {

// Exact port of DEBUG_disp_center_collision_attribute_info (RETAIL MANAGER 0x40201290)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40201280 -- PATH (bit 61) on the first line, DP as a name from 0x403195E8 on the second
// UPGRADED: mods -- DEBUG_disp_center_collision_attribute_info is hookable
inline void DEBUG_disp_center_collision_attribute_info(void* charColAttr, void* ctx) {
    AOM_MOD_HOOK(DEBUG_disp_center_collision_attribute_info, charColAttr, ctx);
    const uint64_t attr = reinterpret_cast<uint64_t>(charColAttr);
    auto name = [](uint32_t table, uint64_t idx) {
        return ::kernel::ps2mem::ps2ptr<const char>(
            *::kernel::ps2mem::ps2ptr<const uint32_t>(table + static_cast<uint32_t>(idx) * 4u));
    };

    ::manager::kprintfContextCentering(
        ctx, "BOSS:%d SLIP:%d GRIP:%d EVENT:%d DAMAGE %d PATH:%d \n", static_cast<int32_t>(attr & 1),
        static_cast<int32_t>((attr & 2) >> 1), static_cast<int32_t>((attr & 4) >> 2),
        static_cast<int32_t>((attr & ::manager::kCollisionAttrEventMask) >> ::manager::kCollisionAttrEventShift),
        static_cast<int32_t>((attr & 8) >> 3), static_cast<int32_t>((attr >> 61) & 1));
    ::manager::kprintfContextCentering(
        ctx, "PARTS:%s MATERIAL:%s ACTION:%s ETC:%s DP:%s \n",
        name(cell::manager::collisionPartsNames,
             (attr & ::manager::kCollisionAttrPartsMask) >> ::manager::kCollisionAttrPartsShift),
        name(cell::manager::collisionMaterialNames,
             (attr & ::manager::kCollisionAttrMaterialMask) >> ::manager::kCollisionAttrMaterialShift),
        name(cell::manager::collisionActionNames,
             (attr & ::manager::kCollisionAttrActionMask) >> ::manager::kCollisionAttrActionShift),
        name(cell::manager::collisionEtcNames,
             (attr & ::manager::kCollisionAttrEtcMask) >> ::manager::kCollisionAttrEtcShift),
        name(cell::manager::collisionDpNames,
             (attr & ::manager::kCollisionAttrDpMask) >> ::manager::kCollisionAttrDpShift));
    ::manager::kprintfContextCentering(
        ctx, "CAMERA %d CAM_PLACE:%s CAM_OPT:%s\n",
        static_cast<int32_t>((attr & ::manager::kCollisionAttrCameraMask) >> ::manager::kCollisionAttrCameraShift),
        name(cell::manager::collisionCamPlaceNames,
             (attr & ::manager::kCollisionAttrCamPlaceMask) >> ::manager::kCollisionAttrCamPlaceShift),
        name(cell::manager::collisionCamOptNames, (attr & ::manager::kCollisionAttrCamOptMask) >>
                                                      ::manager::kCollisionAttrCamOptShift));  // 402013ec tail call
}

}  // namespace manager
