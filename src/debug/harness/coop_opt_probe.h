#pragma once
#if AOM_DEBUG_TOOLS
// AOM_COOP_OPT_PROBE=<every>: every <every> frames, each co-op player's position (layout class +0x10),
// its camera's direction (its cameraman's camera object) and its Vertical Camera Control word, to check
// the per-player Controls settings.
#include <cstdint>
#include <cstdlib>
#include <SDL.h>

#include "../../kernel/platform/coop_options_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
inline void* get_main_cameraman_camera_obj();  // camera/cameraman_manager.h
}

namespace manager {
inline std::uint8_t* get_camera_direction(std::uint8_t* cameraObj);  // camera/camera_context.h

namespace coop_opt_probe_detail {

inline bool mapped(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END && ::kernel::ps2mem::isMapped(a, 16);
}

inline void tick(long frame) {
    namespace coop = ::kernel::platform::coop;
    static const long every = std::getenv("AOM_COOP_OPT_PROBE") ? std::atol(std::getenv("AOM_COOP_OPT_PROBE")) : 0;
    if (every <= 0 || frame % every != 0 || coop::state().active != 0 || coop::playerObject(1) == 0)
        return;
    for (int p = 0; p < 2; ++p) {
        const std::uint32_t obj =
            p == 0 ? static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
                         static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))
                   : coop::playerObject(1);
        const std::uint32_t camObj = p == 0 ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                                  ::gamecore::get_main_cameraman_camera_obj()))
                                            : coop::view().cameraObj;
        float pos[3] = {0, 0, 0}, dir[3] = {0, 0, 0};
        if (mapped(obj)) {
            const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj))));
            if (mapped(lc))
                for (int i = 0; i < 3; ++i)
                    pos[i] = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(lc)->pos[i];
        }
        if (mapped(camObj)) {
            const float* d = reinterpret_cast<const float*>(
                ::manager::get_camera_direction(::kernel::ps2mem::ps2ptr<std::uint8_t>(camObj)));
            for (int i = 0; i < 3; ++i)
                dir[i] = d[i];
        }
        SDL_Log("[coop-opt-probe] f=%ld P%d pos %.2f %.2f %.2f camdir %.3f %.3f %.3f camUD %d", frame, p + 1, pos[0],
                pos[1], pos[2], dir[0], dir[1], dir[2], coop::cameraWord(p, coop::kFreeUD));
    }
}

}  // namespace coop_opt_probe_detail
}  // namespace manager
#endif
