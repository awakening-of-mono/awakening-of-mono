// The on-screen touch pad's view of the game (kernel/pad/touch_pad_backend.h).
#pragma once
#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "../../debug/harness/touch_script.h"
#include "../../gamecore/camera/camera_options_backend.h"
#include "../../kernel/pad/pad_backend.h"
#include "../../kernel/pad/touch_pad_backend.h"
#include "../../kernel/render/imgui_bgfx_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/touch_pad_draw_backend.h"
#include "agro_coat.h"

namespace gamecore {

inline bool bootFirstStartActive();  // ui/boot_screens_backend.h
inline bool aom_photoModeOpen();     // photo_mode.h

inline bool aom_touchPadToSprite(float x, float y, float& sx, float& sy) {
    ::manager::menuui::DisplayMap dm;
    const ::kernel::touchpad::Pad& p = ::kernel::touchpad::pad();
    if (p.winW <= 0 || p.winH <= 0 || !::manager::menuui::displayMap(dm))
        return false;
    sx = (x * dm.winW / static_cast<float>(p.winW) - dm.vx) / dm.vw * dm.fbW - dm.orgX;
    sy = (y * dm.winH / static_cast<float>(p.winH) - dm.vy) / dm.vh * dm.fbH - dm.orgY;
    return true;
}

// The display's cutouts, read again when the window changes and every two seconds (a phone turned over swaps them).
// AOM_TOUCH_INSETS=<left>,<top>,<right>,<bottom> (tests): window pixels in their place.
inline void aom_touchPadInsets(::kernel::touchpad::Pad& p) {
    static std::uint32_t s_at = 0;
    static int s_w = 0, s_h = 0;
    const std::uint32_t now = SDL_GetTicks();
    if (s_at != 0 && s_w == p.winW && s_h == p.winH && now - s_at < 2000)
        return;
    s_at = now | 1u;
    s_w = p.winW;
    s_h = p.winH;
    float* const i = p.host.inset;
    if (const char* v = std::getenv("AOM_TOUCH_INSETS"))
        std::sscanf(v, "%f,%f,%f,%f", &i[0], &i[1], &i[2], &i[3]);
#if defined(__ANDROID__) && AOM_ANDROID_APK
    else if (::kernel::touchpad::feed().active || p.editing)
        ::kernel::touchpad::phoneInsets(p.host.inset);
#endif
}

// The tick of a press or of the lock. The motor is one: a tick would cut off a rumble the game is playing.
inline void aom_touchPadTicks(::kernel::touchpad::Pad& p) {
    if (p.tickQueue == 0)
        return;
    p.tickQueue = 0;
    if (!p.ticks)
        return;
    if (::kernel::touchpad::logOn())
        SDL_Log("[touch] tick");
#if defined(__ANDROID__) && AOM_ANDROID_APK
    if (::kernel::pad_backend_detail::androidRumble(0).level == 0)
        ::kernel::touchpad::phoneVibrate(255, 0);
#endif
}

// Once a host frame, between the window's events and the menus' mouse sample.
inline void aom_touchPadFrame(SDL_Window* window, bool controller) {
    namespace tp = ::kernel::touchpad;
    if (!tp::built())
        return;
    using ::kernel::ps2mem::ps2ptr;
    tp::Pad& p = tp::pad();
    if (window)
        SDL_GetWindowSize(window, &p.winW, &p.winH);
    aom_touchPadInsets(p);
    p.toSprite = aom_touchPadToSprite;
    p.host.windowAt = ::manager::imguiBgfxWindowAt;
    p.host.controller = controller;
    p.host.coop = ::kernel::platform::coopOn();
    p.host.setup = bootFirstStartActive();
    p.host.photo = aom_photoModeOpen();
    const std::int32_t player = GAMEUTIL_get_player_obj();
    p.host.freePlay = player != 0 && *ps2ptr<std::int32_t>(cell::gamecore::titleMenuOpen) == 0 &&
                      *ps2ptr<std::uint32_t>(cell::gamecore::__gameMode) == 0 && gcGlobal()->pauseGame == 0;
    p.host.aiming = false;
    p.host.aimRight = CameraOptionsBackend::aimRightStick();
    if (p.host.freePlay)
        if (void* const work = GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(player))))
            p.host.aiming = is_doing_nico_sight_on(static_cast<std::uint32_t>(
                                reinterpret_cast<std::uintptr_t>(&static_cast<PlayerWork*>(work)->sightOn190))) == 1;
    ::aom::dbg::touchScriptFrame();
    tp::frame();
    aom_touchPadTicks(p);
}

}  // namespace gamecore
