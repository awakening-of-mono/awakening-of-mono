// Co-op colossus look-at camera (PC upgrade, setting coop; no PS2 equivalent): st_gameflow's per-frame
// check runs once per registered player in that player's context (its pad block, its Wander's distance),
// and the player whose chord booted the one main-type LWS slot owns it. The slot is hidden from every
// other context (kernel/platform/coop_lookcam_backend.h), so only the owner's cameraman takes it.
#pragma once
#include <cstdint>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "../../kernel/platform/coop_lookcam_backend.h"

inline void check_and_boot_boss_subjective_camera_lws_animation(float innerRadius,
                                                                float outerRadius);  // camera/game_camera.h

namespace gamecore {

// st_gameflow's per-frame call of check_and_boot_boss_subjective_camera_lws_animation.
inline void aom_coopCheckBossLookCam(float innerRadius, float outerRadius) {
    namespace coop = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn() || coop::playerObject(1) == 0) {
        coop::lookCam().owner = -1;
        ::check_and_boot_boss_subjective_camera_lws_animation(innerRadius, outerRadius);
        return;
    }
    coopForEachPlayer([&](int player) {
        void* const before = ::manager::get_camera_lws_animation_by_type(0);
        ::check_and_boot_boss_subjective_camera_lws_animation(innerRadius, outerRadius);
        void* const after = ::manager::get_camera_lws_animation_by_type(0);
        coop::LookCam& l = coop::lookCam();
        if (after != nullptr && after != before) {
            l.owner = player;
            l.slot = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(after));
            l.res = *static_cast<const std::int32_t*>(after);
            SDL_Log("[coop-lookcam] player %d booted the look-at camera (slot 0x%08x)", player + 1, l.slot);
        } else if (before != nullptr && after == nullptr && l.owner == player) {
            SDL_Log("[coop-lookcam] player %d ended the look-at camera", player + 1);
            l.owner = -1;
        }
    });
}

}  // namespace gamecore
