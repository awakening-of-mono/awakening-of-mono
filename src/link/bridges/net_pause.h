#pragma once
// Online co-op (setting online; no PS2 equivalent): one pause for everyone. Whoever opens the pause menu opens it for all,
// and whoever closes it closes it for all. Each game does so by its own menu, with the buttons a player would press, so
// everyone can use the menu meanwhile. A game that cannot pause yet, as in a scene, does when it can.
//
// The hub and the title are apart from it: their player is not in the host's game.
#include <cstdint>
#include <string>

#include "net_scenes.h"
#include "net_world.h"

namespace gamecore {
namespace net_pause {

namespace net = ::kernel::net;

// HOST CHOICE: a menu that opens or closes this soon after a press of ours does so by it, not by its player; how often
// the host says again that the game is paused, for who comes meanwhile; and how long the word of its end shows.
inline constexpr std::uint32_t kOursMs = 1500, kAgainMs = 1000, kEndShowsMs = 3000;

struct State {
    bool menu = false;     // this game's pause menu has been opened, and its pause still holds
    bool wasOpen = false;  // as it was in the last tick
    bool on = false;       // the game is paused for everyone
    std::uint8_t serial = 0, by = 0;
    bool wanted = false;  // what the last press was for
    std::uint32_t pressedAt = 0, saidAt = 0, endedAt = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline void say(State& s, std::uint32_t now) {
    s.saidAt = now;
    net::onlineSendPause({s.by, static_cast<std::uint8_t>(s.on ? 1 : 0), s.serial});
}

inline void set(State& s, bool on, std::uint8_t by, std::uint8_t serial, std::uint32_t now) {
    if (s.on != on) {
        SDL_Log("[net-pause] player %d %s the game", by + 1, on ? "pauses" : "resumes");
        s.endedAt = on ? 0u : now | 1u;
    }
    s.on = on;
    s.by = by;
    s.serial = serial;
}

inline void press(State& s, std::uint32_t now) {
    if (s.pressedAt != 0 && net_puppet::elapsed(now, s.pressedAt) < net_scenes::kPressEveryMs)
        return;
    // Start skips a scene, which is not what is meant.
    if (s.on &&
        ((::__gameMode() & 1) != 0 || gcGlobal()->pauseGame != 0 || ::gameflowState() != 0 || getDemoBarFade() < 1.0f))
        return;
    s.pressedAt = now | 1u;
    s.wanted = s.on;
    ::kernel::hostPadPress().bits = s.on                                 ? ::kernel::PadButton::START
                                    : ::kernel::platform::backIsCircle() ? ::kernel::PadButton::CIRCLE
                                                                         : ::kernel::PadButton::TRIANGLE;
    ::kernel::hostPadPress().ticks = net_scenes::kPressReads;
}

}  // namespace net_pause

// st_menupause, with the game paused.
// Name invented: not in the binary
inline void aom_netMenuOpened() {
    net_pause::state().menu = true;
}

// This game stands still in its pause menu.
// Name invented: not in the binary
inline bool aom_netMenuHolds() {
    return net_puppet::on() && net_pause::state().menu && gcGlobal()->pauseGame != 0;
}

// Who paused the game, for as long as it is, and who let it go on, for a moment; else "".
// Name invented: not in the binary
inline std::string aom_netPauseLine() {
    const net_pause::State& s = net_pause::state();
    if (!net_puppet::on() ||
        (!s.on && (s.endedAt == 0 || net_puppet::elapsed(SDL_GetTicks(), s.endedAt) > net_pause::kEndShowsMs)))
        return "";
    std::string line = pauseSaveText::text(s.on ? "online_paused" : "online_resumed");
    if (const std::size_t at = line.find("{n}"); at != std::string::npos)
        line.replace(at, 3, std::to_string(s.by + 1));
    return line;
}

// pauseListDraw and aom_coopDownHud: that line at the top of the screen, clear of the menus.
// Name invented: not in the binary
inline void aom_netPauseDraw() {
    namespace mui = ::manager::menuui;
    const std::string line = aom_netPauseLine();
    // Time Attack's pause menu, which a Boss Rush has too, leaves the play's display on under Options.
    constexpr std::int32_t kOptions = 16;
    if (line.empty() || (aom_netMenuHolds() && ::gstatTimeAttackMode() != 0 && g_TimeAttack()->menuState >= kOptions))
        return;
    const mui::DrawCtx ctx;
    const float size = ::manager::textRoleLine(::manager::TextRole::Title);
    const float w = mui::textWidth(line, size);
    mui::drawFill(-w * 0.5f - 12.0f, -206.0f, w * 0.5f + 12.0f, -178.0f, 0x000000u, 0.45f, ctx);
    mui::drawText(line, 0.0f, -192.0f, size, 0xFFFFFFu, mui::Align::Centre, 1.0f, ctx);
}

// aom_netFrame, once a tick.
// Name invented: not in the binary
inline void aom_netPauseFrame() {
    namespace np = net_pause;
    np::State& s = np::state();
    const std::uint32_t now = SDL_GetTicks();
    s.menu = s.menu && gcGlobal()->pauseGame != 0;
    const std::uint8_t me = net::onlineSessionSlot();
    if (me >= net::kMaxPlayers || aom_netApart() || opflowSelector() == 0) {
        for (net::PauseMsg m; net::onlineNextPause(m);)
            np::set(s, false, m.slot, m.serial, now);
        if (s.on && s.by == me) {  // it left with the game paused
            np::set(s, false, me, static_cast<std::uint8_t>(s.serial + 1u), now);
            np::say(s, now);
        }
        s.on = false;
        s.endedAt = 0;
        s.wasOpen = s.menu;
        return;
    }
    if (s.menu != s.wasOpen) {
        s.wasOpen = s.menu;
        const bool ours = s.pressedAt != 0 && s.wanted == s.menu && net_puppet::elapsed(now, s.pressedAt) < np::kOursMs;
        if (s.menu != s.on && !ours) {
            np::set(s, s.menu, me, static_cast<std::uint8_t>(s.serial + 1u), now);
            np::say(s, now);
        }
    }
    for (net::PauseMsg m; net::onlineNextPause(m);) {
        const int newer = static_cast<std::int8_t>(static_cast<std::uint8_t>(m.serial - s.serial));
        if (m.slot < net::kMaxPlayers && (newer > 0 || (newer == 0 && m.slot < s.by)))
            np::set(s, m.on != 0, m.slot, m.serial, now);
    }
    if (me == 0 && s.on && net_puppet::elapsed(now, s.saidAt) >= np::kAgainMs)
        np::say(s, now);
    if (s.menu != s.on)
        np::press(s, now);
}

}  // namespace gamecore
