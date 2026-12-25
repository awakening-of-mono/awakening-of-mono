#pragma once

#include "camera_decls.h"

namespace gamecore {
// Exact port of set_camera_parameter_cameraman (PREVIEW GAMECORE 0x401C5430), VERIFIED vs raw disasm:
// UPGRADED: mods -- set_camera_parameter_cameraman is hookable
inline void set_camera_parameter_cameraman(uint32_t* cameraman, float f_param, const void* eye, const void* dir,
                                           const void* up) {
    AOM_MOD_HOOK(set_camera_parameter_cameraman, cameraman, f_param, eye, dir, up);
    uint32_t cam_handle = *cameraman;
    uint8_t* camObj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cam_handle));

    ::manager::set_camera_position(camObj, static_cast<const float*>(eye));
    ::manager::set_camera_direction(camObj, static_cast<const float*>(dir));
    ::manager::set_camera_up_direction(camObj, static_cast<const float*>(up));
    uint8_t* clipScreen = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::get_clip_screen(camObj)));

    // Tail call (returns immediately)
    ::manager::set_view_angle(clipScreen, f_param);
}

}  // namespace gamecore
