#pragma once
// The game side of the Lua `ball` table,
// in main.cpp's unity build, after mod_placed_backend.h and mod_water_backend.h. The game has no physics for props: a ball
// is a sphere with a small simulation of its own, stepped once a game tick (the colossus dispatch's events op, after
// the game's tick) with the game's step (gcGlobalVar.gameDelta). Everything it meets it finds with the game's own
// queries, as the player and creatures find theirs:
//   - the ground under it and the wall ahead: ClipCollisionDirectCallBack over the world collision group with the
//     player's ground judge (playerPlaneJudgeFunc), as groundDropTick casts it; the surface's plane from
//     GetGeometryPointerSurfacePlane, as the particles' getCollisionHitPointNormal reads one;
//   - water: CheckUnderVariableXZSurface over the same group, the query the player's root dynamics, the horse and
//     the cloth ask, so the game's lakes and mod water bodies (mod_water_backend.h) both float it;
//   - the player and Agro: their root, collision radius and root height (CharacterClass), their speed from their
//     last two places;
//   - the sword: the two sword nodes now and a tick ago (SkelFocusDef_PLAYER_SWORD / SWORDTOP), as the swing's ray
//     takes them, while the player is in control mode ATTACK; arrows: each flying arrow's move this tick, and an
//     arrow that meets it glances off as the game's arrow does off a surface it cannot stick in;
//   - other balls: two that meet bounce off each other.
// On water it plays the swimmer's own rings, wake and splash (PLAYER_PARTICLE's rows, kicked as his motions kick them).
// A ball never blocks anything: its drawn object's collision is switched off (SetLayoutObjCollisionEnableFlag), so the
// player runs through the place it stood while the ball is pushed out of his way. Its object is a layout object placed
// through the placed table's own path (po_add, owner "ball:<mod>"), and moved and turned each tick by writing its
// place and quaternion and rebuilding its matrices (UpdateLayoutClassSimpleGeometry). No ported body changes.
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_ball_lua_backend.h"

namespace gamecore {
namespace mod_ball {

namespace mc = ::gamecore::mod_colossus;
namespace mp = ::gamecore::mod_placed;
using ::kernel::platform::ColossusCall;
using ::kernel::ps2mem::ps2ptr;

// The game's fall acceleration: the arrows' (arrowProjectileUpdateLoop, 0x1.d66664p+3).
inline constexpr float kGravity = 14.7f;
// An impact slower than this along the surface's normal does not bounce: the ball settles onto the surface.
inline constexpr float kBounceMin = 1.0f;
// Still for this many ticks on the ground (slower than kSleepSpeed): the ball sleeps until something moves it.
inline constexpr float kSleepSpeed = 0.03f;
inline constexpr int kSleepTicks = 10;
// The ground ray reaches this far under the ball, for its state's ground height.
inline constexpr float kGroundReach = 60.0f;
inline constexpr int kMaxBalls = 32;
// Afloat, its turn follows its way through the water this many times as fast as the drag slows it.
inline constexpr float kWaterTurn = 6.0f;
// A hollow ball's r^2 m / I, for I = 2/3 m r^2: a hit's moment over its mass and r^2, times this, is its turn.
inline constexpr float kShell = 1.5f;
// The friction of what strikes it: a hit turns it by at most this share of its impulse at the rim, 0.75 of rolling at
// the speed it gave.
inline constexpr float kHitGrip = 0.5f;
// A push through its centre has no contact to turn it: it gives this share of rolling at the speed it gave (a choice).
inline constexpr float kPushSpin = 0.5f;
// A hit turns it no faster than this, 24 degrees a tick: near half its panels' 60 the drawn ball strobes.
inline constexpr float kMaxHitSpin = 25.0f;
// A pusher's root moving further than this in a tick was put there, not run there.
inline constexpr float kTeleport = 1.0f;

struct Vec {
    float x = 0, y = 0, z = 0;
};
inline Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec operator*(Vec a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len(Vec a) {
    return std::sqrt(dot(a, a));
}

// The settings and state of one ball.
struct Ball {
    std::string owner, name;
    std::string object, part, mod, group;  // its drawn layout object (placed.add's fields); no object: not drawn
    int index = 0, stage = -1;
    float radius = 0.5f, mass = 1.0f, bounce = 0.6f, friction = 0.15f, drag = 0.1f, waterDrag = 3.0f;
    float buoyancy = 8.0f, push = 1.0f, knock = 6.0f;
    float waterFx = 1.0f;                   // its rings, wake and splash: their size over its own; 0 none
    Vec p, v, w;                            // centre, velocity, angular velocity (radians a second, world axes)
    float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};  // turn, x y z w
    std::string placedId;                   // its object's placed.add id
    std::uint32_t obj = 0;                  // its object this tick, 0 while not laid out
    bool onGround = false, inWater = false, asleep = false, drawn = false, held = false;
    float groundY = NAN, slope = 0.0f, surfaceY = NAN, depth = 0.0f;
    Vec groundN{0.0f, 1.0f, 0.0f};
    int still = 0;
    long long bounces = 0, walls = 0, pushes = 0, knocks = 0, entries = 0, meets = 0;
    bool swordSpent = false;
    float swordNearest = 1e9f;          // the blade's nearest pass this swing, from its surface
    bool touching[2] = {false, false};  // the player, Agro: in contact last tick
    bool wallTouch = false;
    std::vector<std::uint32_t> arrowsMet;  // arrow nodes that already knocked it, while they fly
    // its water effects: counts, the effects of its last step, its emitters' sub-links still alive
    long long ripples = 0, wakes = 0, splashes = 0, fxSkipped = 0;
    float entrySpeed = 0.0f;  // how fast it fell into the water this step (0: it did not)
    float ringClock = 0.0f;   // seconds since its last ring
    float wakeRun = 0.0f;     // its travel along the surface since its last wake card
    float lastVy = 0.0f;      // its vertical speed a step ago, for the bob's turn
    int splashAgain = 0;      // steps to the splash's second kick
    float splashSide = 0.0f;  // the bearing of the splash's spray from its centre (radians, 0: +z)
    struct Fx {
        int kind;
        float x, y, z, surface, scale;
    };
    std::vector<Fx> fxNow;
    std::uint32_t fxStep = 0;
    std::vector<std::int32_t> fxLinks;
};

struct Pusher {
    std::uint32_t obj = 0;
    Vec last;
    bool valid = false;
};

struct State {
    std::vector<Ball> balls;
    Pusher pushers[2];                 // the player, Agro
    std::vector<std::string> meeting;  // the pairs of balls in contact last tick
    std::uint32_t lastTick = 0;
    std::uint32_t steps = 0;
    int lines = 0;
};
inline State& st() {
    static State s;
    return s;
}
inline bool diag() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_BALL");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}
inline void say(const Ball& b, const char* fmt, ...) {
    if (st().lines >= 4000)
        return;
    ++st().lines;
    char text[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    std::fprintf(stderr, "[ball] %s/%s: %s\n", b.owner.c_str(), b.name.c_str(), text);
}

// ------------------------------------------------ the game's queries

// The first surface of the world's collision from a to b, judged as the player's ground (playerPlaneJudgeFunc), with
// the hit and its plane's normal.
inline bool worldRay(Vec a, Vec b, Vec& hit, Vec& normal) {
    alignas(16) float from[4] = {a.x, a.y, a.z, 1.0f};
    alignas(16) float to[4] = {b.x, b.y, b.z, 1.0f};
    std::int32_t* const clip = ps2ptr<std::int32_t>(mc::block().clip);
    std::memset(clip, 0, 0x60);
    if (::manager::ClipCollisionDirectCallBack(clip, from, to,
                                               static_cast<std::int32_t>(mc::addrOf(&gcGlobal()->worldColiGroup)),
                                               nullptr, nullptr, nullptr,
                                               aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                                                   ::kernel::name_registry::fn::gamecore::playerPlaneJudgeFunc)),
                                               nullptr) == 0)
        return false;
    const float* const h = reinterpret_cast<const float*>(clip + 0x40 / 4);
    hit = {h[0], h[1], h[2]};
    const float* const pl =
        ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(clip));
    normal = {pl[0], pl[1], pl[2]};
    const float n = len(normal);
    if (!(n > 1e-6f))
        normal = {0.0f, 1.0f, 0.0f};
    else
        normal = normal * (1.0f / n);
    return true;
}

// The water over the ball's lowest point: the game's own query (its lakes, and mod bodies through the water hook).
// The surface's height, or false out of the water.
inline bool waterAt(Vec centre, float bottom, float& surface) {
    alignas(16) float pos[4] = {centre.x, centre.y, centre.z, 1.0f};
    alignas(16) float test[4] = {centre.x, bottom, centre.z, 1.0f};
    alignas(16) std::uint8_t out[0x50] = {};
    if (::CheckUnderVariableXZSurface(out, reinterpret_cast<const std::uint8_t*>(pos),
                                      reinterpret_cast<const std::uint8_t*>(test),
                                      reinterpret_cast<const std::uint8_t*>(&gcGlobal()->worldColiGroup)) == 0)
        return false;
    std::memcpy(&surface, out + 0x44, 4);
    return std::isfinite(surface);
}

// A mod water body's current where the surface is one of its: units a second along x and z.
inline Vec currentAt(Vec p, float surface) {
    const ::kernel::platform::WaterBody* const b = ::gamecore::mod_water::bodyAt(p.x, p.z);
    if (b == nullptr || std::fabs(b->y - surface) > 0.001f)
        return {};
    return {b->currentX, 0.0f, b->currentZ};
}

// The part of a sphere of radius r under a surface `d` above its lowest point: the cap's volume over the sphere's.
inline float submerged(float d, float r) {
    d = std::clamp(d, 0.0f, 2.0f * r);
    return d * d * (3.0f * r - d) / (4.0f * r * r * r);
}

// The point of segment ab nearest c.
inline Vec nearestOnSegment(Vec a, Vec b, Vec c) {
    const Vec ab = b - a;
    const float l2 = dot(ab, ab);
    const float t = l2 > 1e-12f ? std::clamp(dot(c - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
    return a + ab * t;
}
inline bool segmentMeets(Vec a, Vec b, Vec c, float r) {
    const Vec n = nearestOnSegment(a, b, c);
    return dot(n - c, n - c) <= r * r;
}
// Where segment ab first meets the sphere of radius r round c (a itself when it starts inside); false if it does not.
inline bool segmentEntry(Vec a, Vec b, Vec c, float r, Vec& at) {
    const Vec d = b - a, f = a - c;
    const float A = dot(d, d), B = 2.0f * dot(f, d), C = dot(f, f) - r * r;
    if (C <= 0.0f) {
        at = a;
        return true;
    }
    const float disc = B * B - 4.0f * A * C;
    if (A < 1e-12f || disc < 0.0f)
        return false;
    const float t = (-B - std::sqrt(disc)) / (2.0f * A);
    if (t < 0.0f || t > 1.0f)
        return false;
    at = a + d * t;
    return true;
}

inline Vec posOf(std::uint32_t obj) {
    float p[3] = {0, 0, 0};
    mc::posOf(obj, p);
    return {p[0], p[1], p[2]};
}

// ------------------------------------------------ its drawn object

inline std::string placedOwner(const Ball& b) {
    return "ball:" + b.owner;
}
inline bool placeObject(Ball& b, std::string& err) {
    if (b.object.empty())
        return true;
    ColossusCall p;
    p.op = "po_add";
    p.str = placedOwner(b) + '\x1f' + b.object + '\x1f' + b.part + '\x1f' + b.mod + '\x1f' + b.group;
    // x, y, z, rot x y z, scale (the model is a ball of radius 1), part index, stage, broken
    p.num = {b.p.x, b.p.y, b.p.z, 0, 0, 0, b.radius, static_cast<double>(b.index), static_cast<double>(b.stage), 0};
    if (!mc::placedOp(p)) {
        err = "object: " + p.err;
        return false;
    }
    b.placedId = p.outStr;
    say(b, "object %s%s%s to be placed as %s at (%.2f, %.2f, %.2f), radius %.3f", b.object.c_str(),
        b.group.empty() ? "" : " of group ", b.group.c_str(), b.placedId.c_str(), b.p.x, b.p.y, b.p.z, b.radius);
    return true;
}
inline void removeObject(Ball& b) {
    if (b.placedId.empty())
        return;
    ColossusCall p;
    p.op = "po_restore";
    p.str = placedOwner(b) + '\x1f' + b.placedId;
    mc::placedOp(p);
    b.placedId.clear();
    b.drawn = false;
}
// The object the placed path made for it, or 0 while its area's layout is not laid out.
inline std::uint32_t objectOf(const Ball& b) {
    if (b.placedId.empty())
        return 0;
    const std::string owner = placedOwner(b);
    for (const mp::Added& a : mp::placed().added)
        if (a.id == b.placedId && a.owner == owner && !a.gone)
            return a.obj;
    return 0;
}
// Its place and turn written to the object: the game's quaternion turns a row vector, so the conjugate of the
// ball's own (which turns a column vector) is written.
inline void poseObject(Ball& b, std::uint32_t obj) {
    ::manager::LayoutClass* const lc = mc::lcOf(obj);
    if (lc == nullptr || lc->posPtr.addr == 0 || lc->quatPtr.addr == 0)
        return;
    if (lc->collisionActive != 0)
        ::manager::SetLayoutObjCollisionEnableFlag(static_cast<std::int32_t>(obj), 0);
    float* const pos = ps2ptr<float>(lc->posPtr.addr);
    pos[0] = b.p.x;
    pos[1] = b.p.y;
    pos[2] = b.p.z;
    pos[3] = 1.0f;
    float* const quat = ps2ptr<float>(lc->quatPtr.addr);
    quat[0] = -b.q[0];
    quat[1] = -b.q[1];
    quat[2] = -b.q[2];
    quat[3] = b.q[3];
    ::manager::UpdateLayoutClassSimpleGeometry(reinterpret_cast<std::uint8_t*>(lc), 0.0f);
}

// ------------------------------------------------ what moves it

inline void wake(Ball& b) {
    b.asleep = false;
    b.still = 0;
}

// A hit's turn; its velocity is not touched. On the ground the step's rolling replaces it, in water the water's turn
// is the only one.
inline void addSpin(Ball& b, Vec dw) {
    if (b.inWater)
        return;
    const Vec w = b.w + dw;
    const float l = len(w), most = std::max(kMaxHitSpin, len(b.w));
    if (std::isfinite(l))
        b.w = l > most ? w * (most / l) : w;
}
// A hit at `arm` from its centre that changed its velocity by dv.
inline void spinFromHit(Ball& b, Vec arm, Vec dv) {
    const float r = b.radius, a = len(arm);
    if (a > r)
        arm = arm * (r / a);
    Vec m = cross(arm, dv);
    const float l = len(m), most = kHitGrip * r * len(dv);
    if (l > most)
        m = m * (most / l);
    addSpin(b, m * (kShell / (r * r)));
}
// A push through its centre that changed its velocity by dv: forward, as if it rolled that way, never past rolling.
inline void spinFromPush(Ball& b, Vec dv) {
    dv.y = 0.0f;
    const float s = len(dv);
    if (!(s > 1e-6f))
        return;
    const Vec dir = dv * (1.0f / s), axis = cross({0.0f, 1.0f, 0.0f}, dir);
    const float give = std::min(kPushSpin * s / b.radius, dot(b.v, dir) / b.radius - dot(b.w, axis));
    if (give > 0.0f)
        addSpin(b, axis * give);
}
// The friction of a surface pressed on it at `arm` (a radius from its centre) hard enough to change its speed by dvn,
// moving at `slip` against its own surface there: at most what stops the slip, `share` of it taken by this ball.
inline void spinFromRub(Ball& b, Vec arm, Vec slip, float dvn, float share) {
    const Vec n = arm * (1.0f / b.radius);
    const Vec along = slip - n * dot(slip, n);
    const float s = len(along);
    if (!(s > 1e-4f))
        return;
    const float dv = std::min(kHitGrip * dvn, s * share / (1.0f + kShell));
    addSpin(b, cross(arm, along * (dv / s)) * (kShell / (b.radius * b.radius)));
}

// The player (0) and Agro (1) running into it: its centre is put out of their body, and its speed along the line
// between them is at least theirs plus the ball's kick. Neither is slowed: the ball has no collision.
inline void pushers(Ball& b, float dt) {
    const std::uint32_t objs[2] = {mc::playerObj(), mc::wildHorse()};
    for (int k = 0; k < 2; ++k) {
        const Pusher& pu = st().pushers[k];
        const std::uint32_t obj = objs[k];
        bool touching = false;
        if (obj != 0 && pu.valid && pu.obj == obj) {
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
            const Vec P = posOf(obj);
            Vec u = (P - pu.last) * (dt > 0.0f ? 1.0f / dt : 0.0f);
            if (len(P - pu.last) > kTeleport)
                u = {};  // a teleport, not a run
            u.y = 0.0f;
            // the body: the sphere the root dynamics slide it with (collisionRadius is the collision finder's wider
            // search)
            const float reach = cc != nullptr && cc->collisionSphereRadius > 0.0f ? cc->collisionSphereRadius : 0.4f;
            const float rootH = cc != nullptr && cc->rootHeight > 0.0f ? cc->rootHeight : 0.8f;
            const float feet = P.y - rootH, top = feet + 2.0f * rootH + 0.2f;
            Vec d = b.p - P;
            d.y = 0.0f;
            const float dh = len(d);
            if (dh < b.radius + reach && b.p.y - b.radius < top && b.p.y + b.radius > feet) {
                touching = true;
                const Vec n = dh > 1e-4f ? d * (1.0f / dh) : (len(u) > 1e-4f ? u * (1.0f / len(u)) : Vec{1, 0, 0});
                b.p = b.p + n * (b.radius + reach - dh);
                const float un = dot(u, n), vn = dot(b.v, n);
                float dvn = 0.0f;
                if (un > 0.3f)
                    dvn = std::max(0.0f, un + b.push / std::max(b.mass, 0.01f) - vn);
                else if (vn < 0.0f)
                    dvn = -(1.0f + b.bounce) * vn;
                if (dvn > 0.0f) {
                    // where up his body it meets him is not known: his side rubs it round the up axis, and the rest is
                    // a push through its centre
                    const Vec arm = n * -b.radius;
                    Vec slip = u - (b.v + cross(b.w, arm));
                    slip.y = 0.0f;
                    b.v = b.v + n * dvn;
                    spinFromRub(b, arm, slip, dvn, 1.0f);
                    spinFromPush(b, n * dvn);
                }
                if (!b.touching[k]) {
                    ++b.pushes;
                    say(b,
                        "%s at (%.2f, %.2f, %.2f) runs into it at %.2f a second (%.2f toward it; body sphere %.2f, "
                        "finder radius %.2f, root height %.2f): ball at (%.2f, %.2f, %.2f), speed %.2f, spin %.2f",
                        k == 0 ? "the player" : "Agro", P.x, P.y, P.z, len(u), un, reach,
                        cc != nullptr ? cc->collisionRadius : 0.0f, rootH, b.p.x, b.p.y, b.p.z, len(b.v), len(b.w));
                }
                wake(b);
            }
        }
        b.touching[k] = touching;
    }
}

// The player's sword swing (control mode ATTACK, a sword in hand): the blade's two nodes now and a tick ago, as the
// swing's two-bone ray takes them. Once a swing.
inline void sword(Ball& b) {
    const std::uint32_t obj = mc::playerObj();
    ::manager::CharacterClass* const cc = obj != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj)) : nullptr;
    if (cc == nullptr)
        return;
    if (std::strcmp(mc::playerModeName(cc->controlMode), "ATTACK") != 0) {
        if (b.swordNearest < 1e8f && !b.swordSpent)
            say(b, "a swing passed %.2f from it", b.swordNearest);
        b.swordSpent = false;
        b.swordNearest = 1e9f;
        return;
    }
    const int weapon = ::gamecore::getSelectWeapon();
    if (b.swordSpent || weapon < 1 || weapon > 3)  // the three swords (WeaponList rows 1..3)
        return;
    using ::kernel::xff_import::importedRecordField;
    const std::int32_t n1 = static_cast<std::int32_t>(
        importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode)));
    const std::int32_t n2 = static_cast<std::int32_t>(
        importedRecordField("SkelFocusDef_PLAYER_SWORDTOP", offsetof(::manager::SkelFocusDef, focusNode)));
    alignas(16) float c1[4], c2[4], l1[4], l2[4];
    if (::manager::GetCharacterClassMotionInterpNodePosition(c2, cc, n2) == 0)
        return;
    ::manager::GetCharacterClassMotionInterpNodePosition(c1, cc, n1);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(l1, cc, n1);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(l2, cc, n2);
    const Vec C1{c1[0], c1[1], c1[2]}, C2{c2[0], c2[1], c2[2]}, L1{l1[0], l1[1], l1[2]}, L2{l2[0], l2[1], l2[2]};
    // the blade now, and the sweep from a tick ago, as segments; the nearest's gap to the ball's surface
    const Vec segs[5][2] = {{C1, C2}, {L1, C1}, {L2, C2}, {L1, C2}, {L2, C1}};
    float nearest = 1e9f;
    Vec arm;  // from its centre to that nearest point
    for (const auto& sg : segs) {
        const Vec to = nearestOnSegment(sg[0], sg[1], b.p) - b.p;
        if (len(to) - b.radius < nearest) {
            nearest = len(to) - b.radius;
            arm = to;
        }
    }
    b.swordNearest = std::min(b.swordNearest, nearest);
    if (nearest > 0.05f)
        return;
    Vec dir = C2 - L2;  // the tip's move this tick
    dir.y = 0.0f;
    if (len(dir) < 1e-3f) {
        dir = b.p - posOf(obj);
        dir.y = 0.0f;
    }
    dir = len(dir) > 1e-4f ? dir * (1.0f / len(dir)) : Vec{1, 0, 0};
    const float k = b.knock / std::max(b.mass, 0.01f);
    const Vec dv = dir * k + Vec{0.0f, 0.5f * k, 0.0f};
    b.v = b.v + dv;
    spinFromHit(b, arm, dv);
    b.swordSpent = true;
    ++b.knocks;
    wake(b);
    say(b,
        "the sword (weapon %d) meets it (%.2f, %.2f, %.2f) from its centre: tip (%.2f, %.2f, %.2f) moving (%.2f, %.2f, "
        "%.2f); knocked to speed %.2f, turn (%.2f, %.2f, %.2f)",
        weapon, arm.x, arm.y, arm.z, C2.x, C2.y, C2.z, C2.x - L2.x, C2.y - L2.y, C2.z - L2.z, len(b.v), b.w.x, b.w.y,
        b.w.z);
}

// An arrow that met a ball glances off it where it met it: what arrowProjectileUpdateLoop does with a hit it cannot
// stick in (hitKind 0): the arrow's own lws let go, its kind's rebound animation (the bomb's explosion) started at the
// hit along the arrow's turn, the arrow put there and passed to arrowListStateMachine (state Rebound, its object
// switched off; released 3 s on). The hit spark (ExecEff, which takes the hit's geometry pointer) is not played.
inline void glanceOff(::gamecore::ArrowNode* n, std::uint32_t node, Vec at) {
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    static const std::uintptr_t s_hit = ::kernel::ps2mem::createPartition(0x10, 0x10);
    float* const hit = reinterpret_cast<float*>(s_hit);
    const std::uint32_t hitW = static_cast<std::uint32_t>(s_hit);
    hit[0] = at.x;
    hit[1] = at.y;
    hit[2] = at.z;
    hit[3] = 1.0f;
    if (n->lws != 0 && n->lwsEnded == 0)
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(n->lws));
    n->lws = 0;
    n->lwsEnded = 0;
    n->hitKind = 0;
    const std::uint32_t kind = static_cast<std::uint32_t>(n->kind);
    const char* const rebound = kind == ::gamecore::kArrowKindBow        ? "ScriptAnimationObjDef_ARROW_REBOUND"
                                : kind == ::gamecore::kArrowKindHarpoon  ? "ScriptAnimationObjDef_HARPOON_REBOUND"
                                : kind == ::gamecore::kArrowKindSoundBow ? "ScriptAnimationObjDef_ARROW_SOUND_REBOUND"
                                                                         : nullptr;
    if (rebound != nullptr) {
        const std::uint64_t lws = ::gamecore::_SCRSetupLWS(rd32(resolveImport(rebound)), 0, hitW, node, 0);
        ::_SCRStartLWS(lws, -1, 3, 0);
    } else if (kind == ::gamecore::kArrowKindBombBow) {
        const std::uint32_t expHit = *ps2ptr<std::uint32_t>(cell::gamecore::arrowExpHitLws);
        if (::manager::GetScriptAnimationClass(ps2ptr<std::uint8_t>(expHit))->playMode != 1)
            ::_SCRStartLWS(expHit, -1, 1, 0);
        ::gamecore::SCRSetLWSGeometry(expHit, 0, reinterpret_cast<std::uint64_t*>(hit),
                                      reinterpret_cast<std::uint64_t*>(n->rotQuat));
        ::_SCRStartLWS(expHit, -1, 6, 0);
    }
    ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(n->layoutObj), 0);
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(n->layoutObj));
    std::memcpy(ps2ptr<float>(lc->posPtr.addr), hit, 16);
    ::gamecore::arrowListStateMachine(n);
    ::gamecore::buildMatrixFromDirection(static_cast<std::int32_t>(n->layoutObj), n);
    ::gamecore::copySubObjectData(n);
}

// The player's arrows: each flying arrow's move this tick (its object's place a tick ago to now), out of the water.
// One that meets the ball knocks it along its flight and glances off it there.
inline void arrows(Ball& b) {
    std::vector<std::uint32_t> flying;
    std::uint32_t node = *ps2ptr<std::uint32_t>(cell::gamecore::arrowActiveHead);
    for (int guard = 0; node != 0 && guard < 64; ++guard) {
        auto* const n = ps2ptr<::gamecore::ArrowNode>(node);
        flying.push_back(node);
        const ::manager::LayoutClass* const lc = mc::lcOf(n->layoutObj);
        Vec at;
        if (n->state == ::gamecore::kArrowStateFlight && n->inWater == 0 && lc != nullptr && lc->posPtr.addr != 0 &&
            lc->prevPosPtr.addr != 0 && std::find(b.arrowsMet.begin(), b.arrowsMet.end(), node) == b.arrowsMet.end()) {
            const float* const a = ps2ptr<const float>(lc->prevPosPtr.addr);
            const float* const c = ps2ptr<const float>(lc->posPtr.addr);
            const Vec past{c[0], c[1], c[2]};
            if (segmentEntry({a[0], a[1], a[2]}, past, b.p, b.radius + 0.05f, at)) {
                Vec dir{n->velocity[0], n->velocity[1], n->velocity[2]};
                const float l = len(dir);
                dir = l > 1e-4f ? dir * (1.0f / l) : Vec{0, 0, 1};
                const Vec dv = dir * (b.knock / std::max(b.mass, 0.01f));
                b.v = b.v + dv;
                spinFromHit(b, at - b.p, dv);
                b.arrowsMet.push_back(node);
                ++b.knocks;
                wake(b);
                glanceOff(n, node, at);
                say(b,
                    "an arrow (kind %d, %.1f a second) meets it at (%.2f, %.2f, %.2f), %.2f short of where it flew "
                    "to, and glances off (state %d): knocked to speed %.2f, spin %.2f",
                    n->kind, l, at.x, at.y, at.z, len(past - at), n->state, len(b.v), len(b.w));
            }
        }
        node = n->next.addr;
    }
    b.arrowsMet.erase(
        std::remove_if(b.arrowsMet.begin(), b.arrowsMet.end(),
                       [&](std::uint32_t a) { return std::find(flying.begin(), flying.end(), a) == flying.end(); }),
        b.arrowsMet.end());
}

// ------------------------------------------------ the step

// One part of a tick: gravity, the water, the air, the move, the wall ahead, the ground under it.
inline void substep(Ball& b, float h, bool& groundSeen) {
    const float r = b.radius;
    b.v.y -= kGravity * h;
    // the water: pushed up by the part of it under the surface, slowed by drag against the water's own flow
    float surface = 0.0f;
    const bool wet = waterAt(b.p, b.p.y - r, surface);
    if (wet && !b.inWater)
        b.entrySpeed = std::max(b.entrySpeed, -b.v.y);
    if (wet) {
        const float d = surface - (b.p.y - r);
        const float under = submerged(d, r);
        b.v.y += kGravity * b.buoyancy * under * h;
        const Vec flow = currentAt(b.p, surface);
        const float share = std::clamp(d / r, 0.0f, 1.0f);  // half under or more: the whole drag
        const float k = std::min(1.0f, b.waterDrag * share * h);
        b.v = b.v - (b.v - flow) * k;
        // the water drags on the part under the surface, below its centre: it turns as if it rolled on the water,
        // less as the surface passes its centre, not at all wholly under
        const float low = std::clamp(2.0f - d / r, 0.0f, 1.0f);
        const Vec roll = cross({0.0f, 1.0f, 0.0f}, b.v - flow) * (low / r);
        b.w = b.w + (roll - b.w) * (1.0f - std::exp(-kWaterTurn * b.waterDrag * share * h));
        if (!b.inWater) {
            ++b.entries;
            say(b, "into the water at (%.2f, %.2f, %.2f), surface %.3f, falling %.2f a second", b.p.x, b.p.y, b.p.z,
                surface, -b.v.y);
        }
        b.surfaceY = surface;
        b.depth = d;
    } else {
        b.surfaceY = NAN;
        b.depth = 0.0f;
    }
    b.inWater = wet;
    b.v = b.v * std::max(0.0f, 1.0f - b.drag * h);
    b.p = b.p + b.v * h;
    // the wall ahead: rays along the horizontal speed from the centre and half a radius under it
    Vec dir{b.v.x, 0.0f, b.v.z};
    const float speedH = len(dir);
    bool walled = false;
    if (speedH > 1e-3f) {
        dir = dir * (1.0f / speedH);
        const float reach = r + speedH * h + 0.05f;
        for (const float up : {0.0f, -0.5f * r}) {
            Vec hit, n;
            const Vec from = b.p + Vec{0.0f, up, 0.0f};
            if (!worldRay(from, from + dir * reach, hit, n) || n.y >= 0.7f)
                continue;
            const float dist = dot(b.p - hit, n);
            if (dist >= r)
                continue;
            b.p = b.p + n * (r - std::max(dist, -r));
            const float vn = dot(b.v, n);
            if (vn < 0.0f) {
                b.v = b.v - n * ((1.0f + b.bounce) * vn);
                walled = true;
                if (!b.wallTouch) {
                    ++b.walls;
                    say(b, "off a wall at (%.2f, %.2f, %.2f), normal (%.2f, %.2f, %.2f), at %.2f a second into it",
                        hit.x, hit.y, hit.z, n.x, n.y, n.z, -vn);
                }
            }
            break;
        }
    }
    b.wallTouch = walled;
    // the ground under it: a ray from a radius above its centre straight down. Rolling onto a steeper or flatter
    // surface (the foot of a slope) is not an impact: only a ball that was off the ground bounces.
    Vec hit, n;
    const bool rolling = b.onGround;
    b.onGround = false;
    if (worldRay(b.p + Vec{0.0f, r, 0.0f}, b.p - Vec{0.0f, kGroundReach, 0.0f}, hit, n) && n.y > 0.05f) {
        groundSeen = true;
        b.groundY = hit.y;
        b.groundN = n;
        b.slope = std::acos(std::clamp(n.y, -1.0f, 1.0f)) * 57.29578f;
        const float dist = (b.p.y - hit.y) * n.y;  // the centre's distance from the ground's plane
        if (dist < r + 0.02f) {
            b.onGround = true;
            if (dist < r)
                b.p = b.p + n * (r - dist);
            const float vn = dot(b.v, n);
            if (vn < 0.0f) {
                if (-vn > kBounceMin && !rolling) {
                    b.v = b.v - n * ((1.0f + b.bounce) * vn);
                    ++b.bounces;
                    if (diag())
                        say(b, "bounce %lld at y %.3f, %.2f a second down, %.2f up", b.bounces, b.p.y, -vn,
                            b.bounce * -vn);
                } else {
                    b.v = b.v - n * vn;
                }
            }
            // rolling: the speed along the ground loses friction x the ground's push, and the turn follows it
            Vec vt = b.v - n * dot(b.v, n);
            const float s = len(vt);
            const float loss = b.friction * kGravity * n.y * h;
            const Vec keep = s > loss ? vt * ((s - loss) / s) : Vec{};
            b.v = b.v - vt + keep;
            b.w = cross(n, keep) * (1.0f / r);
        }
    }
    if (!b.onGround && !wet)
        b.w = b.w * std::max(0.0f, 1.0f - 0.1f * h);
}

inline void turn(Ball& b, float dt) {
    const float a = len(b.w) * dt;
    if (a < 1e-7f)
        return;
    const Vec ax = b.w * (1.0f / len(b.w));
    const float s = std::sin(a * 0.5f), c = std::cos(a * 0.5f);
    const float d[4] = {ax.x * s, ax.y * s, ax.z * s, c};
    float* const q = b.q;
    const float x = d[3] * q[0] + d[0] * q[3] + d[1] * q[2] - d[2] * q[1];
    const float y = d[3] * q[1] - d[0] * q[2] + d[1] * q[3] + d[2] * q[0];
    const float z = d[3] * q[2] + d[0] * q[1] - d[1] * q[0] + d[2] * q[3];
    const float w = d[3] * q[3] - d[0] * q[0] - d[1] * q[1] - d[2] * q[2];
    const float l = std::sqrt(x * x + y * y + z * z + w * w);
    q[0] = x / l, q[1] = y / l, q[2] = z / l, q[3] = w / l;
}

inline void step(Ball& b, float dt) {
    const std::uint32_t obj = objectOf(b);
    b.obj = obj;
    if (!b.object.empty() && obj == 0) {
        if (b.drawn)
            say(b, "its object is gone with its area's layout: held at (%.2f, %.2f, %.2f)", b.p.x, b.p.y, b.p.z);
        b.drawn = false;
        return;  // not laid out (its area streamed out): held where it is
    }
    if (obj != 0 && !b.drawn)
        say(b, "its object 0x%08x is made", obj);
    b.drawn = obj != 0;
    pushers(b, dt);
    sword(b);
    arrows(b);
    if (!b.asleep) {
        // no ground streamed in under it at all (the game's unstreamed ground answers at its floor plane): held
        Vec hit, n;
        const bool ground = worldRay(b.p + Vec{0.0f, b.radius, 0.0f}, Vec{b.p.x, -4000.0f, b.p.z}, hit, n) &&
                            hit.y > mc::kFloorPlaneReject;
        if (ground && b.held)
            say(b, "ground under it again at %.3f", hit.y);
        else if (!ground && !b.held)
            say(b, "no ground streamed in under (%.2f, %.2f): held", b.p.x, b.p.z);
        b.held = !ground;
    }
    if (!b.asleep && !b.held) {
        const float speed = len(b.v);
        const int n = std::clamp(static_cast<int>(std::ceil(speed * dt / (0.4f * b.radius))), 1, 8);
        bool groundSeen = false;
        for (int i = 0; i < n; ++i)
            substep(b, dt / static_cast<float>(n), groundSeen);
        if (!groundSeen) {
            b.groundY = NAN;
            b.slope = 0.0f;
        }
        turn(b, dt);
        if (b.onGround && !b.inWater && len(b.v) < kSleepSpeed) {
            if (++b.still >= kSleepTicks) {
                b.asleep = true;
                b.v = {};
                b.w = {};
                say(b, "at rest at (%.3f, %.3f, %.3f) on ground %.3f (slope %.1f)", b.p.x, b.p.y, b.p.z, b.groundY,
                    b.slope);
            }
        } else {
            b.still = 0;
        }
        if (b.p.y < -2000.0f) {
            say(b, "fell out of the world at (%.2f, %.2f, %.2f): held there", b.p.x, b.p.y, b.p.z);
            b.v = {};
            b.asleep = true;
        }
    }
}

// ------------------------------------------------ its rings, wake and splash on the water

// The game's own cards: the rows of the player's particle sheet (PLAYER_PARTICLE, held wherever he plays) his swim
// and his fall into water kick from their motions' effect rows (animeTableKickEffKind -> SequenceKickParticle), kicked
// the same way here from a geometry pointer at the ball's place on the surface. The ripple and splash-down rows' LODs
// have heightSnapMode 1: each emitter asks GetWaterSurfacePositionY at its XZ when it boots (a mod water body's hook
// answers for its own water) and lays its cards on the surface it found.
//   rings      P_SWM_RIPPLE and P_SWM_RIPPLE_BUB, two of the five rows his swim kicks at each stroke and twice a cycle
//              of his float (the other two are his bubbles under the surface)
//   wake       the same two and, faster than he swims, P_SWM_SPLASH, along its path as his strokes lay them along his
//   splash     the seven P_SP_DOWN rows his fall into water kicks, twice 7 ticks apart, from any height; the four
//              spray rows (orient 2: P_SP_DOWN, _S, _BUB, _BUB_S) a radius out from its centre, on the side it moves
//              toward and then the other (from its centre they rose inside the drawn ball and hardly showed)
enum FxKind : int { kFxRing = 1, kFxWake = 2, kFxSplash = 3 };
enum FxRowId : int {
    kRowRipple,
    kRowRippleBub,
    kRowSwimSplash,
    kRowDown,
    kRowDownS,
    kRowDownBub,
    kRowDownBubS,
    kRowDownRipple,
    kRowDownInBub,
    kRowDownInBubSmk,
    kFxRowCount
};
inline const char* const kFxRowNames[kFxRowCount] = {
    "P_SWM_RIPPLE",  "P_SWM_RIPPLE_BUB", "P_SWM_SPLASH",     "P_SP_DOWN",        "P_SP_DOWN_S",
    "P_SP_DOWN_BUB", "P_SP_DOWN_BUB_S",  "P_SP_DOWN_PIRRLE", "P_SP_DOWN_IN_BUB", "P_SP_DOWN_IN_BUB_SMK"};
// The swimmer the rows are drawn for: his float's cycle (two sets every 67 ticks, held still in the pond) and his
// stroke's spacing (a set every 0.67 of his path at 1.2 a second: 2.2 times his body sphere's radius).
inline constexpr float kRingPeriod = 67.0f / 60.0f;
inline constexpr float kWakeSpacing = 2.2f;
inline constexpr float kSwimSpeed = 1.2f;
inline constexpr float kBodyRadius = 0.30f;  // CharacterClass.collisionSphereRadius of the player
// A fall into the water faster than this splashes; a bob back in does not.
inline constexpr float kSplashSpeed = 2.0f;
// A bob's turn at its lowest is a ring when it moved faster than this, at most every kBobGap.
inline constexpr float kBobSpeed = 0.15f;
inline constexpr float kBobGap = 0.25f;
inline constexpr int kSplashAgain = 7;
// Its cards alive at once stay within what the swimmer's own fall into water and one stroke kick (two kicks of the
// seven fall-in rows and one of the three stroke rows on the surface, each row's LOD maxParticles): a kick that would
// pass it is left out.
inline constexpr int kBudgetKicks = 2;

// The rows, looked up together by name in the loaded particle sheets; again, at most once a second, when one moved or
// went (its name at +0x24 no longer reads the same).
inline std::uint32_t fxRow(int id) {
    using ::kernel::ps2mem::isMapped;
    static std::uint32_t rows[kFxRowCount] = {};
    static std::uint32_t lookedAt = 0;
    static bool looked = false, missing = false;
    const auto valid = [](std::uint32_t row, const char* want) {
        if (row == 0 || !isMapped(row, 0x50))
            return false;
        const std::uint32_t name = mc::rd(row + 0x24u);
        return name != 0 && isMapped(name, 32) &&
               std::strcmp(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name)), want) == 0;
    };
    if (valid(rows[id], kFxRowNames[id]))
        return rows[id];
    const std::uint32_t now = st().steps;
    if (looked && now - lookedAt < 60)
        return 0;
    looked = true;
    lookedAt = now;
    std::vector<std::pair<std::string, std::uint32_t>> all;
    mc::particleRows(all);
    int found = 0;
    for (int i = 0; i < kFxRowCount; ++i) {
        rows[i] = 0;
        for (const auto& r : all)
            if (r.first.compare(r.first.find('/') + 1, std::string::npos, kFxRowNames[i]) == 0) {
                rows[i] = r.second;
                ++found;
                break;
            }
    }
    if (found < kFxRowCount && !missing)
        std::fprintf(stderr,
                     "[ball] %d of the %d water effect rows are in no loaded particle sheet: those not played\n",
                     kFxRowCount - found, kFxRowCount);
    missing = found < kFxRowCount;
    return rows[id];
}

// The cards of its water effects alive now; its sub-links whose emitter has gone are let go.
inline int fxLive(Ball& b) {
    if (b.fxLinks.empty())
        return 0;
    int n = 0;
    std::vector<std::int32_t> alive;
    mc::fx::forEachNode([&](std::uint32_t node) {
        const ::manager::ParticleEmitterList* const e = ps2ptr<::manager::ParticleEmitterList>(node);
        if (std::find(b.fxLinks.begin(), b.fxLinks.end(), e->emitter.subLink) == b.fxLinks.end())
            return;
        n += e->emitter.particles.count;
        alive.push_back(e->emitter.subLink);
    });
    b.fxLinks.erase(
        std::remove_if(b.fxLinks.begin(), b.fxLinks.end(),
                       [&](std::int32_t l) { return std::find(alive.begin(), alive.end(), l) == alive.end(); }),
        b.fxLinks.end());
    return n;
}

// Kicks one row at `at`, turned `yaw` about the up axis, its cards drawn `scale` times the game's size. The place the
// game reads back from the geometry pointer goes to `back`, the surface its emitter found (NaN: none) to `found`.
inline bool kickRow(int id, Vec at, float yaw, float scale, float* back, float& found,
                    std::vector<std::int32_t>& links) {
    const std::uint32_t row = fxRow(id);
    if (row == 0)
        return false;
    static thread_local const std::uintptr_t s_gp = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::GeometryPointer* const gp = reinterpret_cast<::manager::GeometryPointer*>(s_gp);
    std::memset(gp, 0, 0x40);
    alignas(16) float quat[4] = {0.0f, std::sin(0.5f * yaw), 0.0f, std::cos(0.5f * yaw)};
    alignas(16) float pos[4] = {at.x, at.y, at.z, 1.0f};
    ::manager::SetGeometryPointerGlobalState(gp, reinterpret_cast<const std::uint32_t*>(quat),
                                             reinterpret_cast<const std::uint32_t*>(pos));
    ::manager::GetGeometryPointerPosition(back, gp);
    const std::int32_t link = ::manager::SequenceKickParticle(
        static_cast<std::int32_t>(row), static_cast<std::int32_t>(static_cast<std::uint32_t>(s_gp)));
    if (link == 0)
        return false;
    mc::fx::forEachNode([&](std::uint32_t node) {
        ::manager::ParticleEmitterList* const n = ps2ptr<::manager::ParticleEmitterList>(node);
        if (n->emitter.subLink != link || n->effectSheet.addr != row)
            return;
        n->emitter.sizeScale = scale;
        if (n->emitter.waterSurfaceFound != 0 && !std::isfinite(found))
            found = n->emitter.waterSurfaceY;
    });
    if (links.size() >= 96)
        links.erase(links.begin());
    links.push_back(link);
    return true;
}

// The most cards a row's emitters hold at once (its main LOD's maxParticles), 0 when it is not loaded.
inline int rowCards(int id) {
    const std::uint32_t row = fxRow(id);
    const std::uint32_t lod = row != 0 ? ps2ptr<::manager::SParticleSheetData>(row)->mainLod.addr : 0u;
    return lod != 0 ? ps2ptr<::manager::ParticleEffectLod>(lod)->maxParticles : 0;
}

// One effect: its rows kicked at the ball's place on the surface (from row `centred` on, `side` from it), recorded for
// its state; left out while its cards would pass the budget.
inline void kickFx(Ball& b, int kind, const int* ids, int count, float yaw, float scale, int centred = -1,
                   Vec side = {}) {
    static const int kDown[] = {kRowDown,       kRowDownS,     kRowDownBub,     kRowDownBubS,
                                kRowDownRipple, kRowDownInBub, kRowDownInBubSmk};
    int budget = rowCards(kRowRipple) + rowCards(kRowRippleBub) + rowCards(kRowSwimSplash), cost = 0;
    for (const int id : kDown)
        budget += kBudgetKicks * rowCards(id);
    for (int i = 0; i < count; ++i)
        cost += rowCards(ids[i]);
    if (fxLive(b) + cost > budget) {
        ++b.fxSkipped;
        return;
    }
    const Vec at{b.p.x, b.surfaceY, b.p.z};
    alignas(16) float back[4] = {at.x, at.y, at.z, 1.0f}, got[4];
    float found = NAN;
    int kicked = 0;
    for (int i = 0; i < count; ++i)
        if (kickRow(ids[i], centred >= 0 && i >= centred ? at + side : at, yaw, scale, kicked == 0 ? back : got, found,
                    b.fxLinks))
            ++kicked;
    if (kicked == 0)
        return;
    (kind == kFxRing ? b.ripples : kind == kFxWake ? b.wakes : b.splashes) += 1;
    b.fxNow.push_back({kind, back[0], back[1], back[2], found, scale});
}

// After its step: a splash as it falls in, rings while it floats and at each bob, a wake along its path while it
// moves. Out of the water, wholly under it, held, or with water_fx 0: none.
inline void waterFx(Ball& b, float dt) {
    b.fxNow.clear();
    b.fxStep = st().steps;
    const float vy = b.v.y;
    const bool live = !b.held && (b.object.empty() || b.obj != 0) && b.waterFx > 0.0f;
    if (!live || !b.inWater || !std::isfinite(b.surfaceY) || b.depth >= 2.0f * b.radius) {
        b.ringClock = 0.0f;
        b.wakeRun = 0.0f;
        b.entrySpeed = 0.0f;
        b.splashAgain = 0;
        b.lastVy = vy;
        return;
    }
    // the size: a splash's the ball's against the swimmer's body sphere, a ring's and a wake card's its waterline's
    const float r = b.radius, up = r - b.depth;
    const float waterline = std::sqrt(std::max(0.0f, r * r - up * up));
    const float scale = b.waterFx * std::clamp(std::max(waterline, 0.5f * r) / kBodyRadius, 0.25f, 4.0f);
    const float splashScale = b.waterFx * std::clamp(r / kBodyRadius, 0.25f, 4.0f);
    static const int kSplash[] = {kRowDownRipple, kRowDownInBub, kRowDownInBubSmk, kRowDown,
                                  kRowDownS,      kRowDownBub,   kRowDownBubS};
    static const int kWake[] = {kRowRipple, kRowRippleBub, kRowSwimSplash};
    const auto spray = [&b, r]() { return Vec{r * std::sin(b.splashSide), 0.0f, r * std::cos(b.splashSide)}; };
    if (b.entrySpeed > kSplashSpeed) {
        b.splashSide = b.v.x * b.v.x + b.v.z * b.v.z > 0.01f ? std::atan2(b.v.x, b.v.z) : 0.0f;
        kickFx(b, kFxSplash, kSplash, 7, 0.0f, splashScale, 3, spray());
        b.splashAgain = kSplashAgain;
        b.ringClock = 0.0f;
    } else if (b.splashAgain > 0 && --b.splashAgain == 0) {
        b.splashSide += 3.14159265f;
        kickFx(b, kFxSplash, kSplash, 7, 0.0f, splashScale, 3, spray());
    }
    b.entrySpeed = 0.0f;
    const float speedH = std::sqrt(b.v.x * b.v.x + b.v.z * b.v.z);
    if (speedH > 0.5f * kSwimSpeed) {
        b.wakeRun += speedH * dt;
        if (b.wakeRun >= kWakeSpacing * std::max(waterline, 0.5f * r)) {
            b.wakeRun = 0.0f;
            b.ringClock = 0.0f;
            kickFx(b, kFxWake, kWake, speedH > kSwimSpeed ? 3 : 2, std::atan2(b.v.x, b.v.z), scale);
        }
    } else {
        b.wakeRun = 0.0f;
    }
    b.ringClock += dt;
    const bool bobTurn = b.lastVy < -kBobSpeed && vy >= 0.0f;
    if (b.ringClock >= kRingPeriod || (bobTurn && b.ringClock >= kBobGap)) {
        b.ringClock = 0.0f;
        kickFx(b, kFxRing, kWake, 2, 0.0f, scale);
    }
    b.lastVy = vy;
}

// Two balls that meet bounce off each other, whichever mods added them: their centres are put apart along the line
// between them, each by the other's share of their masses, and the impact along that line keeps the mean of their
// two bounces, momentum kept; the slip of one's surface on the other's turns both. A ball held still (not laid out, or no ground under it) meets none.
inline void meet(State& s) {
    std::vector<std::string> now;
    for (std::size_t i = 0; i < s.balls.size(); ++i) {
        Ball& a = s.balls[i];
        if (a.held || (!a.object.empty() && a.obj == 0))
            continue;
        for (std::size_t j = i + 1; j < s.balls.size(); ++j) {
            Ball& c = s.balls[j];
            if (c.held || (!c.object.empty() && c.obj == 0) || (a.asleep && c.asleep))
                continue;
            const Vec d = c.p - a.p;
            const float dist = len(d), reach = a.radius + c.radius;
            if (dist >= reach)
                continue;
            const Vec n = dist > 1e-5f ? d * (1.0f / dist) : Vec{1.0f, 0.0f, 0.0f};
            const float ia = 1.0f / std::max(a.mass, 0.01f), ic = 1.0f / std::max(c.mass, 0.01f);
            const float sum = ia + ic;
            a.p = a.p - n * ((reach - dist) * ia / sum);
            c.p = c.p + n * ((reach - dist) * ic / sum);
            const float vn = dot(c.v - a.v, n);
            if (vn < 0.0f) {
                const float j0 = -(1.0f + 0.5f * (a.bounce + c.bounce)) * vn / sum;
                const Vec armA = n * a.radius, armC = n * -c.radius;
                const Vec slip = (c.v + cross(c.w, armC)) - (a.v + cross(a.w, armA));
                a.v = a.v - n * (j0 * ia);
                c.v = c.v + n * (j0 * ic);
                spinFromRub(a, armA, slip, j0 * ia, ia / sum);
                spinFromRub(c, armC, slip * -1.0f, j0 * ic, ic / sum);
            }
            wake(a);
            wake(c);
            std::string key = a.owner + '\x1f' + a.name + '\x1e' + c.owner + '\x1f' + c.name;
            if (std::find(s.meeting.begin(), s.meeting.end(), key) == s.meeting.end()) {
                ++a.meets;
                ++c.meets;
                say(a,
                    "meets %s/%s at %.2f a second toward each other (centres %.3f apart, radii %.2f + %.2f): "
                    "sent at %.2f, the other at %.2f",
                    c.owner.c_str(), c.name.c_str(), -vn, dist, a.radius, c.radius, len(a.v), len(c.v));
            }
            now.push_back(std::move(key));
        }
    }
    s.meeting = std::move(now);
}

inline void stepAll() {
    State& s = st();
    if (s.balls.empty())
        return;
    float dt = gcGlobal()->gameDelta;
    if (!(dt > 0.0f) || dt > 0.1f)
        dt = 1.0f / 60.0f;
    ++s.steps;
    for (Ball& b : s.balls)
        step(b, dt);
    meet(s);
    for (Ball& b : s.balls)
        waterFx(b, dt);
    for (Ball& b : s.balls)
        if (b.obj != 0)
            poseObject(b, b.obj);
    const std::uint32_t objs[2] = {mc::playerObj(), mc::wildHorse()};
    for (int k = 0; k < 2; ++k) {
        s.pushers[k].obj = objs[k];
        s.pushers[k].valid = objs[k] != 0;
        if (objs[k] != 0)
            s.pushers[k].last = posOf(objs[k]);
    }
}

// ------------------------------------------------ the dispatch

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out(1);
    for (char ch : s) {
        if (ch == '\x1f')
            out.emplace_back();
        else
            out.back() += ch;
    }
    return out;
}
inline double num(const ColossusCall& c, int i) {
    return i < static_cast<int>(c.num.size()) ? c.num[static_cast<std::size_t>(i)] : NAN;
}
// A ball by "name" (this mod's) or "mod/name".
inline Ball* find(const std::string& owner, const std::string& name) {
    const std::size_t slash = name.find('/');
    const std::string o = slash == std::string::npos ? owner : name.substr(0, slash);
    const std::string n = slash == std::string::npos ? name : name.substr(slash + 1);
    for (Ball& b : st().balls)
        if (b.owner == o && b.name == n)
            return &b;
    return nullptr;
}
// The settings and place given in c's numbers (NaN: kept).
inline void apply(Ball& b, const ColossusCall& c) {
    using namespace ::kernel::platform;
    auto take = [&](int i, float& f) {
        const double v = num(c, i);
        if (std::isfinite(v))
            f = static_cast<float>(v);
    };
    take(kBallX, b.p.x);
    take(kBallY, b.p.y);
    take(kBallZ, b.p.z);
    take(kBallVX, b.v.x);
    take(kBallVY, b.v.y);
    take(kBallVZ, b.v.z);
    take(kBallRadius, b.radius);
    take(kBallMass, b.mass);
    take(kBallBounce, b.bounce);
    take(kBallFriction, b.friction);
    take(kBallDrag, b.drag);
    take(kBallWaterDrag, b.waterDrag);
    take(kBallBuoyancy, b.buoyancy);
    take(kBallPush, b.push);
    take(kBallKnock, b.knock);
    take(kBallWaterFx, b.waterFx);
    b.radius = std::clamp(b.radius, 0.05f, 20.0f);
    b.mass = std::max(b.mass, 0.01f);
    b.bounce = std::clamp(b.bounce, 0.0f, 1.0f);
    b.friction = std::max(b.friction, 0.0f);
    b.drag = std::max(b.drag, 0.0f);
    b.waterDrag = std::max(b.waterDrag, 0.0f);
    b.buoyancy = std::max(b.buoyancy, 0.0f);
    b.waterFx = std::max(b.waterFx, 0.0f);
    wake(b);
}

}  // namespace mod_ball

namespace mod_colossus {

inline void ballStep() {
    ::gamecore::mod_ball::stepAll();
}

// bl_* operations. str: the owner (the mod's id), then the ball's name and, for bl_add, its object, part, mod and
// group, each after a \x1f.
inline bool ballOp(ColossusCall& c) {
    namespace mb = ::gamecore::mod_ball;
    using namespace ::kernel::platform;
    mb::State& s = mb::st();
    const std::vector<std::string> parts = mb::split(c.str);
    const std::string& owner = parts[0];
    const std::string name = parts.size() > 1 ? parts[1] : std::string();
    if (c.op == "bl_add") {
        if (parts.size() < 6 || name.empty()) {
            c.err = "bad add";
            return false;
        }
        mb::Ball* same = nullptr;
        for (mb::Ball& b : s.balls)
            if (b.owner == owner && b.name == name)
                same = &b;
        if (same == nullptr && static_cast<int>(s.balls.size()) >= mb::kMaxBalls) {
            c.err = "at most " + std::to_string(mb::kMaxBalls) + " balls";
            return false;
        }
        if (same != nullptr) {
            mb::removeObject(*same);
            s.balls.erase(s.balls.begin() + (same - s.balls.data()));
        }
        mb::Ball b;
        b.owner = owner;
        b.name = name;
        b.object = parts[2];
        b.part = parts[3];
        b.mod = parts[4];
        b.group = parts[5];
        b.index = std::isfinite(mb::num(c, kBallIndex)) ? static_cast<int>(mb::num(c, kBallIndex)) : 0;
        b.stage = std::isfinite(mb::num(c, kBallStage)) ? static_cast<int>(mb::num(c, kBallStage)) : -1;
        mb::apply(b, c);
        if (!mb::placeObject(b, c.err))
            return false;
        mb::say(b,
                "added at (%.2f, %.2f, %.2f): radius %.3f mass %.3f bounce %.3f friction %.3f drag %.3f water drag "
                "%.3f buoyancy %.3f push %.3f knock %.3f water fx %.2f",
                b.p.x, b.p.y, b.p.z, b.radius, b.mass, b.bounce, b.friction, b.drag, b.waterDrag, b.buoyancy, b.push,
                b.knock, b.waterFx);
        s.balls.push_back(std::move(b));
        return true;
    }
    if (c.op == "bl_set" || c.op == "bl_push") {
        mb::Ball* const b = mb::find(owner, name);
        if (b == nullptr) {
            c.err = "no ball " + name;
            return false;
        }
        if (c.op == "bl_push") {
            const mb::Vec dv = mb::Vec{static_cast<float>(mb::num(c, 0)), static_cast<float>(mb::num(c, 1)),
                                       static_cast<float>(mb::num(c, 2))} *
                               (1.0f / std::max(b->mass, 0.01f));
            b->v = b->v + dv;
            mb::spinFromPush(*b, dv);
            mb::wake(*b);
            return true;
        }
        const float radius = b->radius;
        mb::apply(*b, c);
        if (std::isfinite(mb::num(c, kBallX)) || std::isfinite(mb::num(c, kBallY)) || std::isfinite(mb::num(c, kBallZ)))
            b->onGround = b->inWater = false;
        if (b->radius != radius && !b->placedId.empty()) {
            // its object is placed again at the new size
            mb::removeObject(*b);
            if (!mb::placeObject(*b, c.err))
                return false;
        }
        return true;
    }
    if (c.op == "bl_state") {
        mb::Ball* const b = mb::find(owner, name);
        if (b == nullptr)
            return true;
        c.out.assign(kBsCount, 0.0);
        c.out[kBsX] = b->p.x;
        c.out[kBsY] = b->p.y;
        c.out[kBsZ] = b->p.z;
        c.out[kBsVX] = b->v.x;
        c.out[kBsVY] = b->v.y;
        c.out[kBsVZ] = b->v.z;
        c.out[kBsSpin] = mb::len(b->w);
        c.out[kBsOnGround] = b->onGround ? 1 : 0;
        c.out[kBsGroundY] = b->groundY;
        c.out[kBsSlope] = b->slope;
        c.out[kBsInWater] = b->inWater ? 1 : 0;
        c.out[kBsSurfaceY] = b->surfaceY;
        c.out[kBsDepth] = b->depth;
        c.out[kBsAsleep] = b->asleep ? 1 : 0;
        c.out[kBsDrawn] = b->drawn ? 1 : 0;
        c.out[kBsBounces] = static_cast<double>(b->bounces);
        c.out[kBsWalls] = static_cast<double>(b->walls);
        c.out[kBsPushes] = static_cast<double>(b->pushes);
        c.out[kBsKnocks] = static_cast<double>(b->knocks);
        c.out[kBsEntries] = static_cast<double>(b->entries);
        c.out[kBsRadius] = b->radius;
        c.out[kBsMass] = b->mass;
        c.out[kBsHeld] = b->held ? 1 : 0;
        c.out[kBsMeets] = static_cast<double>(b->meets);
        // the drawn object's turn read back from the game, in the ball's own sense (the game's is its conjugate)
        const ::manager::LayoutClass* const lc = b->drawn ? lcOf(mb::objectOf(*b)) : nullptr;
        const float* const q = lc != nullptr && lc->quatPtr.addr != 0 ? ps2ptr<const float>(lc->quatPtr.addr) : nullptr;
        c.out[kBsTurnX] = q != nullptr ? -q[0] : NAN;
        c.out[kBsTurnY] = q != nullptr ? -q[1] : NAN;
        c.out[kBsTurnZ] = q != nullptr ? -q[2] : NAN;
        c.out[kBsTurnW] = q != nullptr ? q[3] : NAN;
        c.out[kBsRipples] = static_cast<double>(b->ripples);
        c.out[kBsWakes] = static_cast<double>(b->wakes);
        c.out[kBsSplashes] = static_cast<double>(b->splashes);
        c.out[kBsWaterFx] = b->waterFx;
        c.out[kBsFxLive] = mb::fxLive(*b);
        c.out[kBsFxStep] = b->fxStep;
        c.out[kBsFxSkipped] = static_cast<double>(b->fxSkipped);
        c.out[kBsFxCount] = static_cast<double>(b->fxNow.size());
        for (const mb::Ball::Fx& f : b->fxNow)
            for (const float v : {static_cast<float>(f.kind), f.x, f.y, f.z, f.surface, f.scale})
                c.out.push_back(v);
        c.outStr = b->placedId;
        return true;
    }
    if (c.op == "bl_remove" || c.op == "bl_clear" || c.op == "bl_forget") {
        const bool all = c.op != "bl_remove";
        const std::size_t before = s.balls.size();
        s.balls.erase(std::remove_if(s.balls.begin(), s.balls.end(),
                                     [&](mb::Ball& b) {
                                         const bool go = b.owner == owner && (all || b.name == name);
                                         if (go)
                                             mb::removeObject(b);
                                         return go;
                                     }),
                      s.balls.end());
        c.out.push_back(static_cast<double>(before - s.balls.size()));
        return true;
    }
    if (c.op == "bl_list") {
        for (const mb::Ball& b : s.balls) {
            for (double v : {static_cast<double>(b.p.x), static_cast<double>(b.p.y), static_cast<double>(b.p.z),
                             static_cast<double>(b.radius), b.drawn ? 1.0 : 0.0})
                c.out.push_back(v);
            c.outStr += b.owner + '\x1f' + b.name + '\x1e';
        }
        return true;
    }
    c.err = "no operation named " + c.op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
