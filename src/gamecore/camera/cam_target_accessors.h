#pragma once
#include <cstdint>
#include "camera_control_block_struct.h"
// CAM_* camera-target leaf accessors (preview 0x401c26a0/a8/b0) -- GLOBAL scope BY DESIGN

// Exact port of CAM_get_target_obj (PREVIEW GAMECORE 0x401C26A0):
// UPGRADED: mods -- CAM_get_target_obj is hookable
//   Returns uint32_t value at obj+0. Single-instruction leaf getter. Read-only.
inline uint32_t CAM_get_target_obj(const void* obj) {
    AOM_MOD_HOOK(CAM_get_target_obj, obj);
    return *(const uint32_t*)obj;
}

// Exact port of CAM_get_target_riding_obj (RETAIL GAMECORE 0x401E13D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C26A8 -- the riding object is at CAM target +0x2C8
// UPGRADED: mods -- CAM_get_target_riding_obj is hookable
inline uint32_t CAM_get_target_riding_obj(const void* obj) {
    AOM_MOD_HOOK(CAM_get_target_riding_obj, obj);
    return static_cast<const ::gamecore::CameraTarget*>(obj)->ridingObj;
}

// Exact port of CAM_get_ground_contact_obj (RETAIL GAMECORE 0x401E13D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C26B0 -- the riding object is at CAM target +0x2C8
// UPGRADED: mods -- CAM_get_ground_contact_obj is hookable
//   Returns the riding object if non-null, otherwise the target object at +0.
inline uint32_t CAM_get_ground_contact_obj(void* obj) {
    AOM_MOD_HOOK(CAM_get_ground_contact_obj, obj);
    uint32_t* riding = &static_cast<::gamecore::CameraTarget*>(obj)->ridingObj;
    if (*riding != 0)
        return *riding;
    return *(uint32_t*)obj;
}
