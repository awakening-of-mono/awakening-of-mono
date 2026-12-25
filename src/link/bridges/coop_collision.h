// Co-op push-apart (PC upgrade, setting coop; no PS2 equivalent, user 2026-11-01): the game has no
// character-against-character pushout, so every pair of Wanders, and of horses, is kept apart here as
// vertical cylinders. Runs once a frame in the afterobjgeo task, after every character's root dynamics
// and before the cameras and the draw read the positions. Only a character whose root dynamics is the
// free ground step (MotRootDyn_XZ / XZFIT) is moved; mounted Wanders leave the pair to the horses. Only
// this machine's players and horses move (coop::isLocal); a remote one is its owner's to place.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
extern std::uint32_t MotRootDyn_XZ, MotRootDyn_XZFIT;  // link/bridges/charactrl_wire_adapters.h
inline int32_t UnlinkSecureParentInfo(int32_t info);   // collision/secure_parent_info_link.h
inline int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart,
                                         const float* pos,
                                         float negInput);  // root_dynamics/charrootdyn_landing_water.h
inline int32_t ParentLayoutObj(int32_t childObj,
                               ::manager::GeometryPointer* parentGeoPtr);  // geometry/layout_obj_parent_link.h
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
}  // namespace manager

namespace gamecore {
inline std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);  // horse/player_horse_riding_control.h

namespace coop_collision_detail {

using ::kernel::ps2mem::ps2ptr;

// UNRECOVERABLE: the game has no character cylinder height. Choice: two characters overlap only while
// their roots are less than 1.5 apart vertically (Wander's standing height), so one on a ledge above
// the other is not pushed.
inline constexpr float kHeight = 1.5f;
// UNRECOVERABLE: the step a push may climb or drop. Choice: 0.5, about the rise the ground step walks
// up unaided; with no ground within it (a ledge, a wall's foot) the push stops there.
inline constexpr float kStep = 0.5f;
// Overlaps under this are left alone: the ground re-anchor settles each root to within a few mm.
inline constexpr float kSlop = 0.005f;
// The height above the root the wall probe runs at (placeBeside's chest line).
inline constexpr float kProbeHeight = 1.0f;

struct Body {
    std::int32_t obj = 0;
    std::uint8_t* cc = nullptr;
    float* pos = nullptr;   // root position, *(cc+0x134)
    float* past = nullptr;  // the previous frame's, *(cc+0x138)
    float radius = 0.0f;    // the root collision finder's sphere radius, cc+0xE0C
    std::uint32_t rootDyn = 0;
    bool movable = false;
};

inline bool readBody(std::int32_t obj, Body& b) {
    b = Body{};
    if (obj == 0)
        return false;
    ::manager::CharacterClass* const ccObj =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    if (cc == nullptr)
        return false;
    const std::uint32_t pos = ccObj->layout.posPtr.addr;
    const std::uint32_t past = ccObj->layout.prevPosPtr.addr;
    if (pos == 0 || past == 0)
        return false;
    b.obj = obj;
    b.cc = cc;
    b.pos = ps2ptr<float>(pos);
    b.past = ps2ptr<float>(past);
    b.radius = ccObj->collisionSphere[3];
    b.rootDyn = ccObj->curMotionRootDyn;
    b.movable = b.rootDyn != 0 && (b.rootDyn == ::manager::MotRootDyn_XZ || b.rootDyn == ::manager::MotRootDyn_XZFIT);
    if (ccObj->layout.hasGeometryPointer == 0)  // no ground point: airborne
        b.movable = false;
    return b.radius > 0.0f;
}

// Moves `b` up to `want` along (nx, nz): no closer than its radius to a wall, and only onto ground
// within kStep of its own height. Returns the distance moved.
inline float push(Body& b, float nx, float nz, float want) {
    if (!b.movable || want <= 0.0f)
        return 0.0f;
    float* const p = b.pos;
    const float from[3] = {p[0], p[1] + kProbeHeight, p[2]};
    const float to[3] = {from[0] + nx * (want + b.radius), from[1], from[2] + nz * (want + b.radius)};
    float hit[3];
    float d = want;
    if (coop_detail::probe(from, to, hit)) {
        const float hx = hit[0] - from[0], hz = hit[2] - from[2];
        d = std::fmin(d, std::sqrt(hx * hx + hz * hz) - b.radius);
    }
    if (d <= 1e-4f)
        return 0.0f;
    // A grounded character's position is its ground point's (UpdateLayoutClassParentGeometry), so the
    // ground point moves too: found under the new spot by the root dynamics' own landing test against
    // the character's collision cache (cc+0xE20), and parented as xz parents it. The root rides
    // cc+0x6D0's height above it.
    static const std::uintptr_t buf = ::kernel::ps2mem::createPartition(0xC0, 0x10);
    std::uint8_t* const gp = reinterpret_cast<std::uint8_t*>(buf);
    float* const at = reinterpret_cast<float*>(buf + 0x80u);
    float* const start = reinterpret_cast<float*>(buf + 0x90u);
    const float lift = reinterpret_cast<::manager::CharacterClass*>(b.cc)->motionInterpRootOfs[1];
    at[0] = p[0] + nx * d, at[1] = p[1], at[2] = p[2] + nz * d, at[3] = 1.0f;
    start[0] = at[0], start[1] = at[1] + kStep, start[2] = at[2], start[3] = 1.0f;
    std::memset(gp, 0, 0x80);
    if (::manager::charrootdyn_getLandingSurface(
            gp, &reinterpret_cast<::manager::CharacterClass*>(b.cc)->collisionFinderCount, start, at,
            -(lift + kStep)) == 0)
        return 0.0f;
    ::manager::ParentLayoutObj(b.obj, reinterpret_cast<::manager::GeometryPointer*>(gp));
    alignas(16) float ground[4];
    ::manager::GetGeometryPointerPosition(ground, reinterpret_cast<::manager::GeometryPointer*>(gp));
    const float dy = ground[1] + lift - p[1];
    const float dx = nx * d, dz = nz * d;
    for (float* v : {b.pos, b.past, &reinterpret_cast<::manager::CharacterClass*>(b.cc)->collisionFinderPos[0],
                     &reinterpret_cast<::manager::CharacterClass*>(b.cc)->prevCollisionFinderPos[0]}) {
        v[0] += dx;
        v[1] += dy;
        v[2] += dz;
    }
    // A standing character is also pinned to a linked ground point (charrootdyn_restoreposition); the
    // link is dropped as the root dynamics drops it when the character moves, and relinked at the new
    // spot by charrootdyn_memoryposition.
    ::manager::UnlinkSecureParentInfo(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        &reinterpret_cast<::manager::CharacterClass*>(b.cc)->positionMemoryInfo.geometryPointer)));
    return d;
}

struct Stats {
    std::uint32_t frame = 0;
    std::uint32_t logged = 0;
    bool radiiLogged = false;
};
inline Stats& stats() {
    static Stats s;
    return s;
}

// Separates one pair; the overlap is split between two movable bodies, else taken by the one that can
// move. Whatever one side cannot take (a wall, a ledge) is offered to the other.
inline void separate(const char* label, Body& a, Body& b) {
    const float minDist = a.radius + b.radius;
    const float dy = b.pos[1] - a.pos[1];
    float dx = b.pos[0] - a.pos[0], dz = b.pos[2] - a.pos[2];
    const float dist = std::sqrt(dx * dx + dz * dz);
    Stats& s = stats();
    if ((s.frame % 120u) == 0)
        SDL_Log("[coop-coll] %s dist %.3f (min %.3f, dy %.2f) movable %d/%d", label, dist, minDist, dy,
                a.movable ? 1 : 0, b.movable ? 1 : 0);
    if (std::fabs(dy) >= kHeight || dist >= minDist - kSlop)
        return;
    // UNRECOVERABLE: two roots at one point have no separating direction. Choice: world +X.
    if (dist > 1e-4f) {
        dx /= dist;
        dz /= dist;
    } else {
        dx = 1.0f;
        dz = 0.0f;
    }
    const float overlap = minDist - dist;
    const float shareA = a.movable ? (b.movable ? 0.5f : 1.0f) : 0.0f;
    float movedA = push(a, -dx, -dz, overlap * shareA);
    const float movedB = push(b, dx, dz, overlap - movedA);
    if (movedA + movedB < overlap - 1e-4f)
        movedA += push(a, -dx, -dz, overlap - movedA - movedB);
    if (s.logged < 400 || (s.frame % 60u) == 0) {
        ++s.logged;
        SDL_Log("[coop-coll] %s frame %u: dist %.3f < %.3f, overlap %.3f -> moved %.3f / %.3f, now %.3f", label,
                s.frame, dist, minDist, overlap, movedA, movedB, dist + movedA + movedB);
    }
}

// Slot `p`'s Wander and horse: player 1's from the faithful groups, player 2's the second pair (spawned before it
// registers), the others' their registered objects.
inline void slotBodies(int p, std::int32_t& player, std::int32_t& horse) {
    namespace coop = ::kernel::platform::coop;
    if (p == 0) {
        player = GAMEUTIL_get_player_obj();
        horse = GAMEUTIL_get_horse_obj();
    } else if (p == 1) {
        player = aom_coopSecondPlayer();
        horse = aom_coopSecondHorse();
    } else {
        player = static_cast<std::int32_t>(coop::state().playerObj[p]);
        horse = static_cast<std::int32_t>(coop::state().horseObj[p]);
    }
}

inline const char* pairLabel(const char* kind, int i, int j) {
    static char buf[32];
    if (i == 0 && j == 1)
        return kind;
    std::snprintf(buf, sizeof buf, "%s %d-%d", kind, i + 1, j + 1);
    return buf;
}

}  // namespace coop_collision_detail

// The afterobjgeo task's frame (gameMainLoop): every pair of Wanders, then of horses.
inline void aom_coopCollisionFrame() {
    namespace D = coop_collision_detail;
    namespace coop = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn())
        return;
    constexpr int kN = coop::kMaxPlayers;
    std::int32_t pl[kN] = {}, ho[kN] = {};
    bool others = false;
    for (int p = 1; p < kN; ++p) {
        D::slotBodies(p, pl[p], ho[p]);
        others = others || pl[p] != 0 || ho[p] != 0;
    }
    if (!others)
        return;
    D::Stats& s = D::stats();
    ++s.frame;
    const std::int32_t gameMode = ::__gameMode();
    const std::int32_t paused = gcGlobal()->pauseGame;
    if ((gameMode & 1) != 0 || paused != 0)
        return;
    D::slotBodies(0, pl[0], ho[0]);
    D::Body w[kN], h[kN];
    bool hasW[kN] = {}, hasH[kN] = {};
    for (int p = 0; p < kN; ++p) {
        hasW[p] = D::readBody(pl[p], w[p]);
        hasH[p] = D::readBody(ho[p], h[p]);
    }
    if (!s.radiiLogged && hasW[0] && hasW[1] && hasH[0] && hasH[1]) {
        s.radiiLogged = true;
        SDL_Log("[coop-coll] radii (cc+0xE0C): P1 %.3f P2 %.3f horse1 %.3f horse2 %.3f; root dyn P1 0x%08x P2 0x%08x "
                "h1 0x%08x h2 0x%08x (XZ 0x%08x XZFIT 0x%08x)",
                w[0].radius, w[1].radius, h[0].radius, h[1].radius, w[0].rootDyn, w[1].rootDyn, h[0].rootDyn,
                h[1].rootDyn, ::manager::MotRootDyn_XZ, ::manager::MotRootDyn_XZFIT);
    }
    for (int p = 0; p < kN; ++p) {
        // A downed player stays where he fell (plan item 10): another player's HP is in its record while P1 runs.
        if (hasW[p] && (p == 0 ? player_initstate_hp_cur : coopRecords()[p].hp) <= 0.0f)
            w[p].movable = false;
        if (!coop::isLocal(p)) {
            w[p].movable = false;
            h[p].movable = false;
        }
    }
    for (int i = 0; i < kN; ++i)
        for (int j = i + 1; j < kN; ++j) {
            if (!hasW[i] || !hasW[j])
                continue;
            const bool mounted = nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint32_t>(pl[i])) != 0 ||
                                 nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint32_t>(pl[j])) != 0;
            if (!mounted)
                D::separate(D::pairLabel("wanders", i, j), w[i], w[j]);
        }
    for (int i = 0; i < kN; ++i)
        for (int j = i + 1; j < kN; ++j)
            if (hasH[i] && hasH[j])
                D::separate(D::pairLabel("horses", i, j), h[i], h[j]);
}

}  // namespace gamecore
