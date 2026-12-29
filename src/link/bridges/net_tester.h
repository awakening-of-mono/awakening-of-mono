#pragma once
// Online co-op on one device (setting online_test; no PS2 equivalent): several copies of the game, each a player. The
// copy whose window is in front and played on answers to its player. In every other the pad follows the host here: it
// enters the host's game, walks or rides after it, and stands by it. All it does goes through pad 0, as a player's own
// presses do, so what it meets a player meets too.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include <SDL.h>

#include "net_world.h"

namespace gamecore {
namespace net_tester {

namespace net = ::kernel::net;
namespace PadButton = ::kernel::PadButton;
using ::kernel::ps2mem::ps2ptr;

// HOST CHOICE: how near the follower stands, from where it walks, runs, and leaves for its horse or spurs it; how near
// a horse must be to climb on.
inline constexpr float kStand = 4.0f, kWalk = 9.0f, kFar = 30.0f, kSpur = 15.0f, kMount = 2.0f, kBeside = 5.0f,
                       kBehind = 8.0f;
// HOST CHOICE: ticks between two presses of a button that asks for one thing, and how long each is held.
inline constexpr std::uint32_t kPressEvery = 45, kScreenEvery = 90, kCallEvery = 240, kPressFor = 6;
// HOST CHOICE: the stick of a walk; and farther than this from the host for that many ticks, it enters the host's game
// anew, which puts it beside the host.
inline constexpr float kSlow = 0.75f, kLost = 250.0f;
inline constexpr int kLostTicks = 600;
// HOST CHOICE: ticks in the hub before it goes on, and ticks without a step while it wants one before it is noted.
inline constexpr int kHubTicks = 180, kStillTicks = 300;

struct State {
    bool played = false;  // its player has the pad, until the window is left
    bool met = false;     // it has been connected
    int hubTicks = 0;
    int still = 0, lost = 0;
    bool noted = false;
    float at[2] = {};
    std::uint32_t tick = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline void press(State& s, std::uint16_t button, std::uint32_t every = kPressEvery) {
    if (s.tick % every != 0)
        return;
    ::kernel::hostPadPress().bits = button;
    ::kernel::hostPadPress().ticks = kPressFor;
}

inline std::uint8_t stickByte(float v) {
    return static_cast<std::uint8_t>(std::clamp(128.0f + 127.0f * v, 0.0f, 255.0f));
}

// The left stick towards a direction of the world, as the main camera sees it.
inline void steer(float dx, float dz, float much) {
    const auto* const camera = reinterpret_cast<const ::manager::CameraObj*>(get_main_cameraman_camera_obj());
    if (camera == nullptr)
        return;
    const float fx = camera->direction[0], fz = camera->direction[2];
    const float len = std::sqrt((fx * fx + fz * fz) * (dx * dx + dz * dz));
    if (len <= 0.0f)
        return;
    const float ahead = (dx * fx + dz * fz) / len, right = (dx * fz - dz * fx) / len;
    std::uint8_t (&sticks)[4] = ::kernel::hostPadPress().sticks;
    sticks[0] = sticks[1] = 128;
    sticks[2] = stickByte(right * much);
    sticks[3] = stickByte(-ahead * much);
    ::kernel::hostPadPress().stickTicks = 2;
}

inline bool hostLeft(State& s) {
    const bool connected = net::onlineStatus().state == net::OnlineState::Connected;
    s.met = s.met || connected;
    return s.met && !connected;
}

inline bool playerHasPad(State& s) {
    const ::kernel::PadSystem& pads = ::kernel::getPadSystem();
    if (SDL_GetKeyboardFocus() == nullptr || !pads.fed(0)) {
        s.played = false;
        return false;
    }
    const bool was = s.played;
    s.played = s.played || pads.rawButtons(0) != 0xFFFF || ::kernel::PadSystem::sticksPastDeadzone(pads.rawSticks(0));
    if (s.played && !was)
        SDL_Log("[net-tester] its player takes the pad");
    return s.played;
}

// A follower that wants to move and stays where it is: the place is worth a look.
inline void noteStill(State& s, const float* at, bool wants) {
    const float dx = at[0] - s.at[0], dz = at[2] - s.at[1];
    if (!wants || dx * dx + dz * dz > 1.0f) {
        s.at[0] = at[0];
        s.at[1] = at[2];
        s.still = 0;
        s.noted = false;
        return;
    }
    if (++s.still < kStillTicks || s.noted)
        return;
    s.noted = true;
    SDL_Log("[net-tester] stays at %.1f, %.1f, %.1f and wants to go on", at[0], at[1], at[2]);
}

inline float nearestOther(const net::PlayerState& own) {
    float nearest = 1e9f;
    net::PlayerState other;
    for (int slot = 0; slot < net::kMaxPlayers; ++slot)
        if (slot != net::onlineLocalSlot() && net::onlineSlotPresent(slot) && net::onlineNewestState(slot, other) &&
            (other.flags & net::kPlayerHasHorse) != 0)
            nearest = std::min(nearest, std::hypot(other.horsePos[0] - own.pos[0], other.horsePos[2] - own.pos[2]));
    return nearest;
}

inline void follow(State& s, const net::PlayerState& own, const net::PlayerState& host) {
    // Each follower has its own place behind the host, out of its way.
    const float (&q)[4] = host.quat;
    const float ahead[2] = {2.0f * (q[0] * q[2] + q[3] * q[1]), 1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])};
    const float side = kBeside * static_cast<float>(net::onlineLocalSlot() - 2);
    const float dx = host.pos[0] - kBehind * ahead[0] + side * ahead[1] - own.pos[0];
    const float dz = host.pos[2] - kBehind * ahead[1] - side * ahead[0] - own.pos[2];
    const float away = std::sqrt(dx * dx + dz * dz);
    const bool rides = own.ridingSlot < net::kMaxPlayers, hostRides = host.ridingSlot < net::kMaxPlayers;
    noteStill(s, own.pos, away > kWalk);
    s.lost = away > kLost ? s.lost + 1 : 0;
    if (s.lost == kLostTicks && net::onlineLocalSlot() != 0) {
        SDL_Log("[net-tester] left behind at %.1f, %.1f, %.1f: enters anew", own.pos[0], own.pos[1], own.pos[2]);
        net::onlineEnterWorld();
        return;
    }
    if (rides) {
        if (!hostRides && away < kWalk) {
            press(s, PadButton::TRIANGLE);
            return;
        }
        if (away > kWalk)
            steer(dx, dz, 1.0f);
        if (away > kSpur)
            press(s, PadButton::CROSS);
        return;
    }
    if (hostRides && away > kWalk && (own.flags & net::kPlayerHasHorse) != 0) {
        const float hx = own.horsePos[0] - own.pos[0], hz = own.horsePos[2] - own.pos[2];
        const float toHorse = std::sqrt(hx * hx + hz * hz);
        if (toHorse > 0.0f)
            steer(hx, hz, toHorse > kBeside ? 1.0f : kSlow);
        if (toHorse >= kBeside)
            press(s, PadButton::CROSS, kCallEvery);
        // A press climbs on the nearest horse, which may be another player's.
        else if (toHorse <= kMount && toHorse < nearestOther(own))
            press(s, PadButton::TRIANGLE);
        return;
    }
    if (away > kStand)
        steer(dx, dz, away > kWalk ? 1.0f : kSlow);
}

#if AOM_DEBUG_TOOLS
// AOM_NET_ROUTE=[w]<x>,<z>[;...]: the host's pad goes that way and starts again at its end; to a 'w' point, on foot.
inline void route(State& s, const net::PlayerState& own) {
    static const char* const text = std::getenv("AOM_NET_ROUTE");
    static const char* next = text;
    if (text == nullptr)
        return;
    if (next == nullptr || *next == '\0')
        next = text;
    const bool walks = *next == 'w';
    net::PlayerState goal = own;
    if (std::sscanf(next + (walks ? 1 : 0), "%f,%f", &goal.pos[0], &goal.pos[2]) != 2)
        return;
    const float dx = goal.pos[0] - own.pos[0], dz = goal.pos[2] - own.pos[2];
    if (dx * dx + dz * dz < kWalk * kWalk) {
        SDL_Log("[net-tester] at %.1f, %.1f of its way", goal.pos[0], goal.pos[2]);
        const char* const more = std::strchr(next, ';');
        next = more != nullptr ? more + 1 : text;
        return;
    }
    goal.ridingSlot = walks ? 255 : 0;
    goal.pos[0] += dx, goal.pos[2] += dz;  // on past the point, as the follower stops before its place
    std::fill_n(goal.quat, 4, 0.0f);       // no place behind it
    follow(s, own, goal);
}
#endif

}  // namespace net_tester

// aom_netFrame, once a tick, with this machine's player where it is in play.
// Name invented: not in the binary
inline void aom_netTesterFrame(const net::PlayerState* own) {
    namespace nt = net_tester;
    const int copy = ::kernel::platform::onlineTestCopy();
    if (copy == 0)
        return;
    nt::State& s = nt::state();
    ++s.tick;
    if (copy != 1 && nt::hostLeft(s)) {
        SDL_Log("[net-tester] the host left: this copy closes");
        s.met = false;
        SDL_Event quit{};
        quit.type = SDL_QUIT;
        SDL_PushEvent(&quit);
        return;
    }
    if (nt::playerHasPad(s))
        return;
    // The screens before the title's list, which the way into the host's game waits for.
    if (copy != 1 && !net_world::state().entering &&
        (bootFirstStartActive() || (opflowSelector() == 0 && !net_world::inOpening() && titlePadOn() != 1))) {
        nt::press(s, nt::PadButton::CROSS, nt::kScreenEvery);
        return;
    }
    if (net::onlineWorld() == net::OnlineWorld::Hub) {
        if (s.hubTicks == 0 && net::onlineLook() == net::OnlineLook{})  // tells the players apart
            net::onlineChooseLook({0, 0, static_cast<std::uint8_t>(copy - 1),
                                   static_cast<std::uint8_t>(copy % 2 == 0 && net::onlineMonoReady() ? 1 : 0)});
        if (++s.hubTicks == nt::kHubTicks)
            net::onlineEnterWorld();
        return;
    }
    s.hubTicks = 0;
    if (own == nullptr || !net_look::playSteady() || gcGlobal()->pauseGame != 0 ||
        ::kernel::platform::coop::isDown(0) || ::kernel::hostPadPress().ticks != 0)
        return;
#if AOM_DEBUG_TOOLS
    if (copy == 1)
        nt::route(s, *own);
#endif
    net::PlayerState host;
    if (net::onlineLocalSlot() != 0 && net::onlineSlotPresent(0) && net::onlineNewestState(0, host))
        nt::follow(s, *own, host);
}

}  // namespace gamecore
