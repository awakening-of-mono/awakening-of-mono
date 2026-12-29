// Co-op on the pause map (PC upgrade, setting coop; no PS2 equivalent): player 2's trail and position
// marker beside player 1's, tinted with P2's ring colour, and a marker where a downed player lies. The trail
// is the game's own sprite-log ring (recordSplinePathPoint / animateSplinePath): P2 keeps a ring of the
// same shape, swapped into the game's cells around one record or one draw, so the faithful code runs on it
// unchanged.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/ui/map_work_struct.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <SDL.h>
#include "../../gamecore/boss/coop_colossus_target_backend.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../../kernel/platform/player_markers_backend.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
struct MapWork;
}
inline void animateSplinePath(::gamecore::MapWork* obj, int32_t flag, float r, float g, float b,
                              float a);                                 // gamecore/animation/spline_path.h
inline void recordSplinePathPoint(const float* coords, uint16_t flag);  // gamecore/animation/spline_path.h

namespace gamecore {
namespace coopMap {

namespace coop = ::kernel::platform::coop;

// Each player's trail and marker ink is its kMarkerInk; P2's is the blue-green of its grip ring's centre.
inline const std::uint8_t* tint(int player) {
    return ::kernel::platform::markers::kMarkerInk[aom_netInkOf(player) % ::kernel::platform::markers::kMaxMarkers];
}
// The down indicator's ink (aom_coopDownHud).
inline constexpr std::uint8_t kDownInk[3] = {0xFF, 0x90, 0x96};

// The sprite-log ring: 1440 records of 8 bytes, the tail/head/last words and the last record time.
inline constexpr std::size_t kRingBytes = 1440u * 8u;

struct Ring {
    std::uint8_t log[kRingBytes] = {};
    std::int32_t idx[3] = {};
    float lastTime = 0.0f;
    std::uint32_t obj = 0;  // the player object the ring was recorded for
};

// Player `player`'s ring (slots 1 and up; player 1's is the game's own).
inline Ring& ring(int player) {
    static Ring r[coop::kMaxPlayers];
    return r[player];
}

// Exchanges a player's ring with the game's cells.
inline void swapRing(int player) {
    Ring& r = ring(player);
    std::uint8_t* const log = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(cell::gamecore::sprLogWork));
    std::int32_t* const idx = reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::sprLogTail));
    float* const last = &sprLogLastTime();
    std::swap_ranges(r.log, r.log + kRingBytes, log);
    std::swap_ranges(r.idx, r.idx + 3, idx);
    std::swap(r.lastTime, *last);
}

// A registered player's object (slots 1 and up); 0 with coop off.
inline std::uint32_t otherPlayer(int player) {
    return ::kernel::platform::coopOn() ? coop::playerObject(player) : 0u;
}

inline bool anyOtherPlayer() {
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        if (otherPlayer(p) != 0)
            return true;
    return false;
}

inline void record(int player, std::uint16_t flag) {
    const std::uint32_t obj = otherPlayer(player);
    if (obj == 0)
        return;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    if (lc == nullptr)
        return;
    Ring& r = ring(player);
    if (r.obj != obj) {
        SDL_Log("[coop-map] player %d's trail starts (obj 0x%08x)", player + 1, static_cast<unsigned>(obj));
        r.obj = obj;
    }
    swapRing(player);
    const std::int32_t head =
        *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::sprLogTail + 4u));
    ::recordSplinePathPoint(reinterpret_cast<const float*>(static_cast<std::uintptr_t>(lc->posPtr.addr)), flag);
    const std::int32_t head2 =
        *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::sprLogTail + 4u));
    swapRing(player);
    if (head2 != head) {
        const float* const p = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(lc->posPtr.addr));
        SDL_Log("[coop-map] player %d's trail point %d at (%.1f, %.1f, %.1f)%s", player + 1, head, p[0], p[1], p[2],
                flag != 0 ? " (break)" : "");
    }
}

// The marker the game draws for player 1 (drawMapMarkers: map_cursor_vector, then map_cursor), at
// another position and direction, in `rgb`, with `alpha` on the layer fade.
inline void drawCursor(std::uint8_t* work, const float* pos, const float* dir, const std::uint8_t* rgb, float alpha,
                       float scale, bool vector) {
    const float* const w = reinterpret_cast<const float*>(work);
    float mapX = 0.0f, mapY = 0.0f;
    float at[4] = {pos[0], pos[1], pos[2], 1.0f};
    ::getPosOnMap(at, &mapX, &mapY);
    // updateMapLayerSprites' origin for this position, scaled by the zoom as drawMapMarkers does.
    const float originX = mapX * w[0x40 / 4] * 0x1.999998p-4f;
    const float originZ = -mapY * w[0x44 / 4] * 0x1.999998p-4f;
    const float yTerm = pos[1] * -0x1.126e96p-4f;
    const float x = originX * w[0x18 / 4];
    const float y = (originZ + yTerm) * w[0x18 / 4];
    const float rot = static_cast<float>(::kernel::iosGetATan2fExact(-dir[0], dir[2])) + 0x1.921fb4p+1f;
    const int32_t layer = reinterpret_cast<const ::gamecore::MapWork*>(work)->drawLayer - 24;
    auto c = [](std::uint8_t v) { return static_cast<std::uint8_t>((v * 0x80u + 0x7Fu) / 0xFFu); };
    for (const uint32_t texOff : {0x6Cu, 0x68u}) {
        if (texOff == 0x6Cu && !vector)
            continue;
        const uint32_t tex = *reinterpret_cast<const uint32_t*>(work + texOff);
        if (tex == 0)
            continue;
        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
        ::manager::spriteSetColor(spr, c(rgb[0]), c(rgb[1]), c(rgb[2]), 0x80);
        ::manager::spriteSetScale(spr, scale, scale);
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, rot);
        ::manager::spriteDrawSprite(spr, w[0x48 / 4] + w[0x50 / 4], w[0x4C / 4] + w[0x54 / 4], w[0x14 / 4] * alpha,
                                    0xFFFFFFu, 1.0f, 1.0f, 0.0f, static_cast<uint32_t>(layer), 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
    }
}

inline bool frontDir(std::uint32_t obj, float* dir) {
    const ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    if (cc == nullptr)
        return false;
    ::manager::GetCharacterClassControlFrontDirection(dir, cc);
    return true;
}

}  // namespace coopMap

// scriptLoopProcessPlayer and mapLogReset, after player 1's record: every other player's, into its own ring.
inline void aom_coopMapLogRecord(std::uint16_t flag) {
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        coopMap::record(p, flag);
}

// createPauseMenuMap: the trails start again with player 1's.
inline void aom_coopMapLogClear() {
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p) {
        coopMap::Ring& r = coopMap::ring(p);
        r.idx[0] = r.idx[1] = r.idx[2] = 0;
        r.lastTime = 0.0f;
    }
}

// updateMinimapCollectionUI, after player 1's trail: each other player's, in its colour.
inline void aom_coopMapTrail(int player, std::uint8_t* work, float alpha) {
    namespace m = coopMap;
    const std::uint32_t obj = m::otherPlayer(player);
    float pos[3];
    if (obj == 0 || !coopObjPos(obj, pos))
        return;
    float* const w = reinterpret_cast<float*>(work);
    // The strip starts at the player's own map position (work +0x28 / +0x2C / +0x30).
    const float keep[3] = {w[0x28 / 4], w[0x2C / 4], w[0x30 / 4]};
    float at[4] = {pos[0], pos[1], pos[2], 1.0f};
    ::getPosOnMap(at, &w[0x28 / 4], &w[0x30 / 4]);
    w[0x2C / 4] = pos[1];
    m::swapRing(player);
    static int logged = 0;
    if (logged < 2) {
        ++logged;
        const std::int32_t* const idx =
            reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(cell::gamecore::sprLogTail));
        SDL_Log("[coop-map] player %d's trail drawn: ring tail %d head %d, from (%.1f, %.1f) on the map", player + 1,
                idx[0], idx[1], w[0x28 / 4], w[0x30 / 4]);
    }
    const std::uint8_t* const ink = m::tint(player);
    ::animateSplinePath(reinterpret_cast<::gamecore::MapWork*>(work), 1, ink[0] / 255.0f, ink[1] / 255.0f,
                        ink[2] / 255.0f, alpha);
    m::swapRing(player);
    w[0x28 / 4] = keep[0];
    w[0x2C / 4] = keep[1];
    w[0x30 / 4] = keep[2];
}

inline void aom_coopMapTrail(std::uint8_t* work, float alpha) {
    for (int p = 1; p < ::kernel::platform::coop::kMaxPlayers; ++p)
        aom_coopMapTrail(p, work, alpha);
}

// updateMinimapCollectionUI, after player 1's marker: each other player's in its colour, and a pulsing marker
// over each downed player.
inline void aom_coopMapMarkers(std::uint8_t* work) {
    namespace m = coopMap;
    namespace coop = ::kernel::platform::coop;
    if (!m::anyOtherPlayer())
        return;
    static int logged = 0;
    const float t = gcGlobal()->systemTime;
    const float pulse = 0.55f + 0.45f * std::sin(t * 6.0f);
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        const std::uint32_t obj = coop::downPlayerObject(p);
        float pos[3], dir[4];
        if (obj == 0 || !coopObjPos(obj, pos) || !m::frontDir(obj, dir))
            continue;
        if (p >= 1)
            m::drawCursor(work, pos, dir, m::tint(p), 1.0f, 1.0f, true);
        if (coop::isDown(p))
            m::drawCursor(work, pos, dir, m::kDownInk, pulse, 1.6f, false);
        if (logged < 8) {
            ++logged;
            SDL_Log("[coop-map] marker player %d at (%.1f, %.1f, %.1f)%s%s", p + 1, pos[0], pos[1], pos[2],
                    p >= 1 ? " tinted" : "", coop::isDown(p) ? " + down marker" : "");
        }
    }
}

}  // namespace gamecore
