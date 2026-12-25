#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/platform/display_adapt_backend.h"

namespace gamecore {
inline int32_t _optionWorkChk(int32_t index);
inline void* get_main_cameraman();
}  // namespace gamecore
// gamecore/camera/get_camera_obj.h:9 -- GLOBAL scope by design (that file says so at :4).
// (preview 0x401C5298; retail 0x401E3978)
inline uint32_t get_camera_obj(void* obj);
namespace manager {
inline void set_screen_wide_and_progressive(int isWide, int isProgressive);
inline void set_camera_obj_screen_size(uint8_t* camObj, int32_t width, int32_t height);
inline void update_camera_obj(uint8_t* camObj);
}  // namespace manager

// Exact port of setAspect (RETAIL GAMECORE 0x401E01E8)
// UPGRADED: display_options -- screen ratio and progressive are 0 (4:3, interlace); autofit follows the window
// UPGRADED: mods -- setAspect is hookable
inline void setAspect() {
    AOM_MOD_HOOK(setAspect);
    const bool fromOptions = ::kernel::platform::DisplayAdaptBackend::showDisplayOptions();
    const int32_t param2 = fromOptions ? ::gamecore::_optionWorkChk(2) : 0;  // 401e01f8
    const int32_t param6 = fromOptions ? ::gamecore::_optionWorkChk(6) : 0;  // 401e0204

    ::manager::set_screen_wide_and_progressive(param2, param6);  // 401e0210

    void* const cameraman = ::gamecore::get_main_cameraman();  // 401e0218
    if (cameraman == nullptr) {                                // 401e0220
        return;
    }

    const uint32_t config = get_camera_obj(cameraman);  // 401e0228
    if (config == 0) {                                  // 401e0234
        return;
    }

    const uint32_t width = static_cast<uint32_t>(::kernel::getDrawScreenWidth());    // 401e023c
    const uint32_t height = static_cast<uint32_t>(::kernel::getDrawScreenHeight());  // 401e0244

    uint8_t* const camObj = ::kernel::ps2mem::ps2ptr<uint8_t>(config);
    ::manager::set_camera_obj_screen_size(camObj, static_cast<int32_t>(width),
                                          static_cast<int32_t>(height));  // 401e0254
    ::manager::update_camera_obj(camObj);                                 // 401e026c (tail call)
}
