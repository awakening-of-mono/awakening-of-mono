#pragma once

#include <cstdint>
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"

int32_t get_place_status_camera_place_status(const int32_t* placeStatus);
int32_t get_manage_obj_camera_place_status(const char* placeStatus);

namespace manager {
extern int GAMEUTIL_get_parent_object(int32_t obj);
}

namespace gamecore {
extern std::int32_t GAMEUTIL_get_boss_obj();
}

// Exact port of getCameraObjById (RETAIL GAMECORE 0x401D7968), unnamed FUN_401b9e48
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9E48 -- place status +0x1270, CAM target +0x23C; a sixth (null) case
// UPGRADED: mods -- getCameraObjById is hookable
inline void* getCameraObjById(int32_t actionId, ::gamecore::CameraControlBlock* data) {
    AOM_MOD_HOOK(getCameraObjById, actionId, data);
    uint8_t* placeStatus = reinterpret_cast<std::uint8_t*>(&data->placeStatus);
    void* result = nullptr;

    int32_t adjusted = actionId - 100;
    if (adjusted >= 6)
        return nullptr;

    switch (adjusted) {
    case ::gamecore::kCameraObjTarget - 100:  // 0x401B9E88
        result = reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(CAM_get_target_obj(static_cast<void*>(&data->camTarget))));
        break;

    case ::gamecore::kCameraObjTargetParent - 100:  // 0x401B9E98
        if (::get_place_status_camera_place_status(reinterpret_cast<const int32_t*>(placeStatus)) == 2) {
            result = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                ::get_manage_obj_camera_place_status(reinterpret_cast<const char*>(placeStatus))));
        } else {
            result = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(CAM_get_target_obj(static_cast<void*>(&data->camTarget))));
            result = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                ::manager::GAMEUTIL_get_parent_object(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(result)))));
        }
        break;

    case ::gamecore::kCameraObjPlaceStatus - 100:  // 0x401B9ED8
        result = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::get_manage_obj_camera_place_status(reinterpret_cast<const char*>(placeStatus))));
        break;

    case ::gamecore::kCameraObjBoss - 100:  // 0x401B9EE8
        result = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::gamecore::GAMEUTIL_get_boss_obj()));
        break;

    default:  // actionId 100 or 105, or below 100 (the binary's `sltiu` rejects those)
        break;
    }

    return result;
}
