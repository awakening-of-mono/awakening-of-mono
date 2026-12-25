#pragma once
// Mods: rest spots, the game side of player.rest_spot and player.resting.
// Included by mod_player_backend.h. No ported body changes.
//
// A spot is a place a mod declares (a lounger's seat). The player's control walk (collisionSubtaskDispatch, a host
// hook shared with mod_player_motions_backend.h) is where the press is taken: standing within a spot's reach in
// ControlMode_PLAYER_DEFAULT, with no colossus in the world and no mod fight, the action button's press (the control
// input's button flag bit 3, or the pad's press of the button the player's button record names the action button) is
// kept from the walk, so the button's own rows (the raised sword) do not run. The next tick puts his root on the spot,
// and the walks after raise the SCRPlayerSleepStart script control status, as the game's flow does at a load
// (st_gameflow): PLAYER_DEFAULT's row 154 passes on it, ControlMode_PLAYER_SLEEP and the sleep motions of animobj
// PLAYER_SLEEP. That mode's own rows wake him on a stick push or a button; the motion that leads into the wake-up
// turns his root half round (MotionKind changeRootTurnDeg 180), so the root is set facing away from the spot's facing.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_player_lua_backend.h"

namespace gamecore {
namespace mod_player_rest {

using ::kernel::platform::PlayerCall;
using ::kernel::platform::modhook::Frame;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;

inline constexpr float kDefaultReach = 1.5f;
inline constexpr float kMaxRise = 1.5f;   // the spot's height over or under the player's root, at most
inline constexpr int kPendingTicks = 30;  // ticks the sleep start is asked for before it is given up
inline constexpr int kPoseLogTicks = 40;  // ticks into the rest when the pose's nodes are logged
inline constexpr int kPlayerNodes = 29;   // player_A's skeleton
inline constexpr int kNodeHips = 0, kNodeHead = 12, kNodeToeL = 4, kNodeToeR = 8;
// The stage whose sheets hold the player's sleep animation (measured, retail PAL: group 233, the save event's, holds
// player_A_sleep). The game streams it only round its save points; without it the sleep motion does not resolve for a
// few frames and the root shift carries the resting player up (2.2 over the seat by the lounger in area 55).
inline constexpr int kSleepMotionStage = 347;
// The stage is held only while a rest is under way. It is a whole map area: held for the session it stayed laid out
// wherever he went (its path object one more than the four records a group of updatePathInfo's table holds: Agro's
// group overflowed at a far corner); mod_stage now takes such a layout down once the map's stream lets go of it.

struct Spot {
    std::string owner, name;
    float pos[3] = {0, 0, 0};
    float yaw = 0;  // degrees, the way the resting body faces (0 faces +z)
    float reach = kDefaultReach;
};

struct Rest {
    enum class St : std::uint8_t { Idle, Pending, Resting };
    std::vector<Spot> spots;
    St st = St::Idle;
    std::string owner, name;    // the spot taken
    float from[3] = {0, 0, 0};  // the root where the press was taken
    int ticks = 0;
    bool placedOn = false;
    bool pressedBefore = false;
    bool motionsOn = false;   // mod_player_motions_backend.h has its walk hook on
    bool ropeOn = false;      // a rope exists (mod_cloth_backend.h ropeHoldWanted) when the walk hook was last set
    bool holdCamera = false;  // the game camera kept in its reset while he lies
    bool laid = false;        // the sleep's own animation has played in this rest
    std::uint32_t lastMotion = 0;
    std::uint32_t modeDefault = 0, modeSleep = 0;
    int sleepBit = -1;
    bool sleepStageHeld = false;    // a reference on kSleepMotionStage while a rest is under way
    bool sleepStageFailed = false;  // its load failed: not asked again in this rest
    bool sleepStageTaken = false;   // the service fiber's hold has run and holds the reference
    int stageWait = 0;              // ticks a taken press has waited for the stage
};
inline Rest& rest() {
    static Rest r;
    return r;
}
// A rest waits for the sleep motion's stage before it asks for the sleep (a spot reached by a teleport can come
// sooner than the load), up to kStageWaitTicks.
inline constexpr int kStageWaitTicks = 300;
inline bool sleepStageReady(const Rest& r) {
    return r.sleepStageTaken || r.sleepStageFailed || r.stageWait >= kStageWaitTicks;
}

inline bool resolve() {
    Rest& r = rest();
    if (r.modeDefault == 0)
        r.modeDefault = mc::recordOf("ControlMode_PLAYER_DEFAULT");
    if (r.modeSleep == 0)
        r.modeSleep = mc::recordOf("ControlMode_PLAYER_SLEEP");
    if (r.sleepBit < 0) {
        const std::uint32_t def = mc::recordOf("ScriptCtrlDef_SCRPlayerSleepStart");
        if (def != 0 && ::kernel::ps2mem::isMapped(def, sizeof(::gamecore::ScriptCtrlDef)))
            r.sleepBit = static_cast<int>(ps2ptr<::gamecore::ScriptCtrlDef>(def)->statusBit);
    }
    return r.modeDefault != 0 && r.modeSleep != 0 && r.sleepBit >= 0;
}

// The animation a motion record plays, as its file names it ("player_A_sleep"); "" when it has none.
inline std::string motionAnim(std::uint32_t rec) {
    std::string s = mc::motionName(rec);
    if (s.compare(0, 5, "anim/") == 0)
        s.erase(0, 5);
    if (s.size() > 4 && s.compare(s.size() - 4, 4, ".anb") == 0)
        s.erase(s.size() - 4);
    return s;
}

// A fight: one of the game's colossi in the world (a boss-group object no mod spawned; a mod's props spawned as
// colossi, shrine_rope's rope among them, are not one), or a mod colossus's fight begun.
inline bool fightOn() {
    const std::uint32_t first = mc::bossGroupFirst();
    if (first != 0 && mc::slotOfObj(first) == nullptr)
        return true;
    for (const mc::Slot& s : mc::host().slots)
        if (s.fight)
            return true;
    return false;
}

inline Spot* findSpot(const std::string& owner, const std::string& name) {
    for (Spot& s : rest().spots)
        if (s.owner == owner && s.name == name)
            return &s;
    return nullptr;
}

// One line with the player's root, yaw and the pose's hips, head and toes in world places.
inline void logPose(const char* what, std::uint32_t p, const Spot& s) {
    ::manager::LayoutClass* const lc = mc::lcOf(p);
    float root[3] = {NAN, NAN, NAN};
    mc::posOf(p, root);
    const float yaw = lc != nullptr && lc->quatPtr.addr != 0
                          ? mc::rad2deg(mc::yawOfQuat(ps2ptr<const float>(lc->quatPtr.addr)))
                          : NAN;
    char nodes[256] = "no node matrices";
    if (lc != nullptr && lc->nodeMatrices4.addr != 0 && lc->nbNodes >= kPlayerNodes) {
        auto at = [lc](int i, int k) { return lc->nodeMatrices4.get()[i].m[3][k]; };
        std::snprintf(nodes, sizeof nodes,
                      "hips (%.2f, %.2f, %.2f) head (%.2f, %.2f, %.2f) toes (%.2f, %.2f, %.2f) (%.2f, %.2f, %.2f)",
                      at(kNodeHips, 0), at(kNodeHips, 1), at(kNodeHips, 2), at(kNodeHead, 0), at(kNodeHead, 1),
                      at(kNodeHead, 2), at(kNodeToeL, 0), at(kNodeToeL, 1), at(kNodeToeL, 2), at(kNodeToeR, 0),
                      at(kNodeToeR, 1), at(kNodeToeR, 2));
    }
    std::fprintf(stderr, "[player-rest] %s/%s %s: root (%.2f, %.2f, %.2f) yaw %.1f, %s\n", s.owner.c_str(),
                 s.name.c_str(), what, root[0], root[1], root[2], static_cast<double>(yaw), nodes);
}

// The first of the world's collision (colossi left out) under a place, from top down to 6 under it.
inline bool groundUnder(float x, float z, float top, float& y) {
    alignas(16) float from[4] = {x, top, z, 1.0f};
    alignas(16) float to[4] = {x, top - 6.0f, z, 1.0f};
    std::int32_t* const clip = ps2ptr<std::int32_t>(mc::block().clip);
    std::memset(clip, 0, 0x60);
    if (::manager::ClipCollisionDirectCallBack(clip, from, to,
                                               static_cast<std::int32_t>(mc::addrOf(&gcGlobal()->worldColiGroup)),
                                               &mc::notColossus, nullptr, nullptr, nullptr, nullptr) == 0)
        return false;
    y = reinterpret_cast<const float*>(clip + 0x40 / 4)[1];
    return true;
}

// The root on the spot, as high over it as it stood over its own ground where the press was taken, turned away from
// the spot's facing, while he still stands: DebugSetObjectGeometry, as the game's own flows put the player in place
// (it re-initialises the character, so the sleep starts after it). Writing the layout's cells alone does not hold:
// the character's own place is written back over them.
inline void placeOn(std::uint32_t p, const Spot& s) {
    Rest& r = rest();
    float ground = 0, lift = 0;
    if (groundUnder(r.from[0], r.from[2], r.from[1] + 0.5f, ground) && r.from[1] - ground > 0 &&
        r.from[1] - ground < 2.0f)
        lift = r.from[1] - ground;
    alignas(16) float pos[4] = {s.pos[0], s.pos[1] + lift, s.pos[2], 1.0f};
    alignas(16) float q[4];
    mc::quatOfYaw(mc::deg2rad(s.yaw + 180.0f), q);
    ::DebugSetObjectGeometry(p, q, pos);
    r.placedOn = true;
    std::fprintf(stderr,
                 "[player-rest] %s/%s: root put on the spot at (%.2f, %.2f, %.2f) (%.2f over it, as it stood over "
                 "the ground %.2f), yaw %.1f\n",
                 s.owner.c_str(), s.name.c_str(), pos[0], pos[1], pos[2], static_cast<double>(lift),
                 static_cast<double>(ground), static_cast<double>(s.yaw + 180.0f));
}

// Before the player's control walk. A press within a spot's reach is the rest's: the button flags it sets (bit 3, and
// bit 4 the weapon rows read) are taken out of the walk until the rest starts, and once he stands on the spot the
// sleep start is raised for the walk.
inline void beforeWalk(Frame& f) {
    Rest& r = rest();
    if (r.spots.empty())
        return;
    auto* const cc = ::kernel::platform::modhook::load<::manager::CharacterClass*>(f.args[1]);
    const std::uint32_t p = mc::playerObj();
    if (cc == nullptr || p == 0 || cc != ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) || !resolve())
        return;
    const bool flagged = ((static_cast<std::uint64_t>(cc->controlDef.buttonFlags) >> 3) & 1u) != 0;
    const std::uint32_t padBit = static_cast<std::uint32_t>(gcGlobal()->playerControlButtonContext[4]) & 31u;
    const bool padPressed = (::manager::padManagerData()->state.pressed & (1u << padBit)) != 0;
    const bool pressedNow = flagged || padPressed;
    const bool press = pressedNow && !r.pressedBefore;
    r.pressedBefore = pressedNow;
    if (r.st == Rest::St::Pending) {
        cc->controlDef.buttonFlags &= ~static_cast<std::int64_t>(0x18);
        if (r.placedOn && cc->controlMode == r.modeDefault && sleepStageReady(r))
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(ps2ptr<std::uint8_t>(p), r.sleepBit);
        return;
    }
    if (!press || r.st != Rest::St::Idle)
        return;
    float at[3];
    if (!mc::posOf(p, at))
        return;
    const Spot* best = nullptr;
    float bestDist = 0;
    for (const Spot& s : r.spots) {
        const float d = std::hypot(at[0] - s.pos[0], at[2] - s.pos[2]);
        if (d <= s.reach && std::fabs(at[1] - s.pos[1]) <= kMaxRise && (best == nullptr || d < bestDist)) {
            best = &s;
            bestDist = d;
        }
    }
    if (best == nullptr)
        return;
    const bool fight = fightOn();
    if (cc->controlMode != r.modeDefault || fight) {
        std::fprintf(stderr, "[player-rest] %s/%s: the action button %.2f from the spot, not now (mode %s%s)\n",
                     best->owner.c_str(), best->name.c_str(), static_cast<double>(bestDist),
                     mc::playerModeName(cc->controlMode), fight ? ", a fight" : "");
        return;
    }
    cc->controlDef.buttonFlags &= ~static_cast<std::int64_t>(0x18);
    r.st = Rest::St::Pending;
    r.owner = best->owner;
    r.name = best->name;
    std::memcpy(r.from, at, sizeof at);
    r.ticks = 0;
    r.stageWait = 0;
    r.placedOn = false;
    r.lastMotion = 0;
    std::fprintf(stderr,
                 "[player-rest] %s/%s: the action button (seen by %s%s) at (%.2f, %.2f, %.2f), %.2f from the spot: "
                 "taken for the rest\n",
                 best->owner.c_str(), best->name.c_str(), flagged ? "the button flag" : "",
                 padPressed ? (flagged ? " and the pad" : "the pad") : "", at[0], at[1], at[2],
                 static_cast<double>(bestDist));
}

inline bool hookWalk(Frame& f) {
    mc::cl::ropeBeforeWalk(::kernel::platform::modhook::load<::manager::CharacterClass*>(f.args[1]));
    beforeWalk(f);
    return ::gamecore::mod_player_motions::hookControlWalk(f);
}
// The sleep motion's stage, held on the colossus service fiber (a load waits frames) while a rest is under way. While
// the game still references it, the hold is let go at once, not on the service fiber, so that the game's own release
// is the last and its unload is queued in its stream's order.
inline void holdSleepStage(bool on) {
    Rest& r = rest();
    if (r.sleepStageHeld == on)
        return;
    r.sleepStageHeld = on;
    namespace ms = ::gamecore::mod_stage;
    if (on && !r.sleepStageTaken && ms::addRef(kSleepMotionStage)) {
        // Streamed by the game round its save points: one more reference, nothing to load.
        r.sleepStageTaken = true;
        std::fprintf(stderr, "[player-rest] the sleep motion's stage %d held (%u refs)\n", kSleepMotionStage,
                     static_cast<unsigned>(ms::refsOf(kSleepMotionStage)));
        return;
    }
    if (!on && r.sleepStageTaken && ms::dropRef(kSleepMotionStage)) {
        r.sleepStageTaken = false;
        std::fprintf(stderr, "[player-rest] the sleep motion's stage %d released (%u refs left)\n", kSleepMotionStage,
                     static_cast<unsigned>(ms::refsOf(kSleepMotionStage)));
        return;
    }
    mc::host().jobs.push_back([on]() {
        Rest& rs = rest();
        if (!on) {
            if (!rs.sleepStageTaken)
                return;
            rs.sleepStageTaken = false;
            ::gamecore::mod_stage::release(kSleepMotionStage);
            std::fprintf(stderr, "[player-rest] the sleep motion's stage %d released\n", kSleepMotionStage);
            return;
        }
        const bool ok = mc::holdStage(kSleepMotionStage);
        std::fprintf(stderr, "[player-rest] the sleep motion's stage %d %s\n", kSleepMotionStage,
                     ok ? "held" : "did not load: a rest away from the game's save points starts unresolved");
        rs.sleepStageTaken = ok;
        if (!ok) {
            rs.sleepStageHeld = false;
            rs.sleepStageFailed = true;
        }
    });
    mc::startService();
}
// Whether the sleep motion's stage is wanted: a rest under way on a declared spot. A failed load is not asked again in
// the same rest.
inline bool sleepStageWanted() {
    Rest& r = rest();
    const bool want = !r.spots.empty() && r.st != Rest::St::Idle;
    if (!want)
        r.sleepStageFailed = false;
    return want && !r.sleepStageFailed;
}
// The control walk's host hook, on while a spot is declared, player.motions has its walk on or a rope exists (a
// cloth chain the player's weight swings: mod_cloth_backend.h's ropeBeforeWalk).
inline bool walkHook(bool motionsOn) {
    Rest& r = rest();
    r.motionsOn = motionsOn;
    r.ropeOn = mc::cl::ropeHoldWanted();
    const bool want = motionsOn || !r.spots.empty() || r.ropeOn;
    holdSleepStage(sleepStageWanted());
    return ::kernel::platform::modHooksSetHost("collisionSubtaskDispatch", want ? &hookWalk : nullptr);
}

inline ::gamecore::GameCamera* gameCamera() {
    void* const cm = ::gamecore::get_main_cameraman();
    return cm != nullptr ? static_cast<::gamecore::GameCamera*>(::get_game_camera(cm)) : nullptr;
}

inline void logCamera(const Rest& r, const char* what) {
    const ::gamecore::GameCamera* const gc = gameCamera();
    if (gc == nullptr)
        return;
    const ::gamecore::CameraControlBlock& b = gc->controlBlock;
    const ::gamecore::CameraData& d = b.camData[1];
    std::fprintf(stderr,
                 "[player-rest] %s/%s camera %s: mode %d, reset %d, eye (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f "
                 "distance %.2f, aim yaw %.1f pitch %.1f\n",
                 r.owner.c_str(), r.name.c_str(), what, gc->curMode, gc->resetCountdown,
                 static_cast<double>(d.position[0]), static_cast<double>(d.position[1]),
                 static_cast<double>(d.position[2]), static_cast<double>(mc::rad2deg(d.yaw)),
                 static_cast<double>(mc::rad2deg(d.pitch)), static_cast<double>(d.distance),
                 static_cast<double>(mc::rad2deg(b.defaultAngle.aimYaw)),
                 static_cast<double>(mc::rad2deg(b.defaultAngle.aimPitch)));
}

// While he lies: the game camera kept in its reset (reset_game_camera each tick, as st_gameflow resets it once when it
// lays him down at a load). Once, it settles where the camera stood (behind his root or at his side) and then drifts
// for seconds in the normal mode; held, it stands still at the reset's view. Let go for good on the camera stick (the
// player looks round) and when he gets up.
inline void holdCamera(Rest& r, std::uint32_t motion) {
    if (!r.holdCamera)
        return;
    float stick[4];
    ::kernel::iosPadGetXZInputR(stick, &::manager::padManagerData()->state);
    const bool lying = motionAnim(motion) == "player_A_sleep";
    r.laid = r.laid || lying;
    const bool up = r.laid && !lying;
    ::gamecore::GameCamera* const gc = gameCamera();
    if (gc == nullptr || stick[0] != 0.0f || stick[2] != 0.0f || up) {
        r.holdCamera = false;
        std::fprintf(stderr, "[player-rest] %s/%s: the camera let go after %d ticks (%s)\n", r.owner.c_str(),
                     r.name.c_str(), r.ticks, up ? "getting up" : "the camera stick");
        return;
    }
    ::reset_game_camera(reinterpret_cast<char*>(gc));
    if (r.ticks % 20 == 0 && r.ticks <= 120)
        logCamera(r, "held");
}

// Once a tick: the walk's hook follows the ropes coming and going; the press taken becomes the rest (the root on the
// spot), followed until he is up again.
inline void tick() {
    Rest& r = rest();
    if (mc::cl::ropeHoldWanted() != r.ropeOn)
        walkHook(r.motionsOn);
    holdSleepStage(sleepStageWanted());
    if (r.st == Rest::St::Idle)
        return;
    const std::uint32_t p = mc::playerObj();
    ::manager::CharacterClass* const cc = p != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) : nullptr;
    const Spot* const taken = findSpot(r.owner, r.name);
    if (cc == nullptr || taken == nullptr || !resolve()) {
        r.st = Rest::St::Idle;
        return;
    }
    const std::uint32_t mode = cc->controlMode;
    if (r.st == Rest::St::Pending) {
        if (!r.placedOn)
            placeOn(p, *taken);
        if (mode == r.modeSleep) {
            r.st = Rest::St::Resting;
            r.ticks = 0;
            logCamera(r, "before the reset");
            if (::gamecore::GameCamera* const gc = gameCamera())
                ::reset_game_camera(reinterpret_cast<char*>(gc));
            r.holdCamera = true;
            r.laid = false;
            std::fprintf(stderr, "[player-rest] %s/%s: resting (ControlMode_PLAYER_SLEEP), the camera reset\n",
                         r.owner.c_str(), r.name.c_str());
        } else if (!sleepStageReady(r)) {
            ++r.stageWait;
            return;
        } else if (++r.ticks <= kPendingTicks) {
            if (mode == r.modeDefault)
                ::manager::CharaCtrlSetOutsideScriptCtrlStatus(ps2ptr<std::uint8_t>(p), r.sleepBit);
            return;
        } else {
            std::fprintf(stderr, "[player-rest] %s/%s: the sleep did not start (mode %s after %d ticks)\n",
                         r.owner.c_str(), r.name.c_str(), mc::playerModeName(mode), r.ticks);
            r.st = Rest::St::Idle;
            return;
        }
    }
    const std::uint32_t cur = cc->animation.curAnimation.addr;
    if (cur != r.lastMotion) {
        float at[3] = {NAN, NAN, NAN};
        mc::posOf(p, at);
        std::fprintf(stderr, "[player-rest] %s/%s: motion %s, mode %s, at (%.2f, %.2f, %.2f)\n", r.owner.c_str(),
                     r.name.c_str(), motionAnim(cur).c_str(), mc::playerModeName(mode), at[0], at[1], at[2]);
        r.lastMotion = cur;
    }
    if (++r.ticks == kPoseLogTicks)
        logPose("resting", p, *taken);
    if (mode != r.modeSleep) {
        logPose("up", p, *taken);
        r.st = Rest::St::Idle;
        r.holdCamera = false;
        return;
    }
    holdCamera(r, cur);
}

// op "rest_spot": name, args x, y, z, yaw, reach; no args removes it.
inline bool spotOp(PlayerCall& c) {
    Rest& r = rest();
    for (auto it = r.spots.begin(); it != r.spots.end(); ++it)
        if (it->owner == c.owner && it->name == c.name) {
            r.spots.erase(it);
            break;
        }
    if (c.args.empty()) {
        std::fprintf(stderr, "[player-rest] %s/%s: removed\n", c.owner.c_str(), c.name.c_str());
        walkHook(r.motionsOn);
        return true;
    }
    if (c.args.size() < 5) {
        c.err = "bad request";
        return false;
    }
    Spot s;
    s.owner = c.owner;
    s.name = c.name;
    for (int k = 0; k < 3; ++k)
        s.pos[k] = static_cast<float>(c.args[k]);
    s.yaw = static_cast<float>(c.args[3]);
    s.reach = static_cast<float>(c.args[4]);
    r.spots.push_back(s);
    if (!walkHook(r.motionsOn)) {
        r.spots.pop_back();
        holdSleepStage(sleepStageWanted());
        c.err = "the player's control walk is not hookable in this exe";
        return false;
    }
    std::fprintf(stderr, "[player-rest] %s/%s: at (%.2f, %.2f, %.2f) facing %.1f, reach %.2f\n", s.owner.c_str(),
                 s.name.c_str(), s.pos[0], s.pos[1], s.pos[2], static_cast<double>(s.yaw),
                 static_cast<double>(s.reach));
    return true;
}

// op "resting": outNames = spot name, its mod, phase ("lying" while the sleep's own animation plays, else
// "getting_up"); empty when the player rests on no spot.
inline void resting(PlayerCall& c) {
    const Rest& r = rest();
    if (r.st != Rest::St::Resting)
        return;
    const std::uint32_t p = mc::playerObj();
    ::manager::CharacterClass* const cc = p != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p)) : nullptr;
    if (cc == nullptr || cc->controlMode != r.modeSleep)
        return;
    c.outNames = {r.name, r.owner,
                  motionAnim(cc->animation.curAnimation.addr) == "player_A_sleep" ? "lying" : "getting_up"};
}

inline void forget(const std::string& owner) {
    Rest& r = rest();
    const std::size_t before = r.spots.size();
    r.spots.erase(std::remove_if(r.spots.begin(), r.spots.end(), [&](const Spot& s) { return s.owner == owner; }),
                  r.spots.end());
    if (r.st != Rest::St::Idle && r.owner == owner) {
        r.st = Rest::St::Idle;
        r.holdCamera = false;
    }
    if (r.spots.size() != before)
        walkHook(r.motionsOn);
}

}  // namespace mod_player_rest
}  // namespace gamecore
