// controller_light (PC upgrade): each player's grip feeds its port's controller light
// (kernel/pad/controller_light_backend.h).
#pragma once
#include <cstdint>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "../../kernel/pad/controller_light_backend.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_devices_backend.h"
#include "../../kernel/platform/settings_backend.h"

namespace gamecore {

inline std::int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h

// runtime::padRead, after the ports are fed (P1's context is live): port k shows player k's grip.
inline void aom_controllerLightTick() {
    namespace coop = ::kernel::platform::coop;
    const std::uint32_t now = SDL_GetTicks();
    for (int p = 0; p < ::kernel::controller_light::kPorts; ++p) {
        bool inPlay =
            p == 0 ? GAMEUTIL_get_player_obj() != 0 : ::kernel::platform::coopOn() && coop::playerObject(1) != 0;
        float grip = 0.0f, maxGrip = 0.0f;
        if (inPlay && coop::state().active == p) {
            grip = player_initstate_grip_cur;
            if (const float* fw = coopFWork())
                maxGrip = fw[0x0C];
        } else if (inPlay) {
            grip = coopRecords()[p].grip;
            maxGrip = coopRecords()[p].maxGrip;
        }
        inPlay = inPlay && maxGrip > 0.0f;
        SDL_GameController* const c = SDL_GameControllerFromInstanceID(::kernel::pad_backend_detail::rumbleInstance(p));
        ::kernel::controller_light::update(p, c, inPlay, inPlay ? grip / maxGrip : 0.0f,
                                           ::kernel::platform::coop_join::kLed[p], now);
    }
}

}  // namespace gamecore
