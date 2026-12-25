#pragma once
// The game side of the Lua `water` table,
// in main.cpp's unity build, after mod_colossus_backend.h (whose helpers it uses). The game finds water with one query,
// CheckUnderVariableXZSurface over a character's collision slot: every root-dynamics lane, the landing, the horse, the
// cloth and the torch ask it, and the swim motions follow from what it answers. A mod body answers that same query
// where the game's own water does not: the hit is written as the game writes one (anchored on the bed's object), so
// waterIn, the surface height, the intrusion and the depth come from the game's own code. While any body exists the
// stage holding the swim animations is held, as the game's lakes stream it. A current is a push on the swimmer's root
// before the game's swim root dynamics run, so its collision still stops the drift; like the wind's push, it keeps the
// root from settling onto its anchor (swim passes restoreposition 0 when the wind moved it). A body's surface model
// is a layout object placed through the placed table's own path (mod_placed_backend.h, po_add), scaled to the area;
// its look under the surface is mod_ambient_backend.h's, which also raises the game's underwater flag there. The
// effects' own water queries (particles snapping to the surface, the particle manager's camera probe, arrows) are
// answered the same way. No ported body changes.
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/platform/mod_water_lua_backend.h"
#include "../../kernel/platform/water_reflection_backend.h"

namespace gamecore {
namespace mod_water {

using ::kernel::platform::WaterBody;
using ::kernel::platform::WaterCall;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;
namespace mh = ::kernel::platform::modhook;

// The stage whose sheets hold the player's swim animations (measured, retail PAL). The game streams it only around
// its lakes; without it the swim motions' animation does not resolve, their start frame is -1 and the root shift adds
// a whole loop's travel each frame, carrying the swimmer up out of the water.
inline constexpr int kSwimMotionStage = 353;

// The game's lake material (measured, retail PAL): the placeable lake surface LAKESIDE_WATER_SURF (group 213) draws
// water_color and the two ripple layers water_wave (ud_wave_add over ud_wave_nor) and z_water_wave (ud_wave_add over
// ud_wave_sub); stage 327 loads that group, which exports all four textures. Its drawn surface spans x -134.42..139.72,
// z -163.68..175.89 at y 22.98 in its own frame.
inline constexpr const char* kLakeObject = "LAKESIDE_WATER_SURF";
inline constexpr int kLakeStage = 327;
inline constexpr float kLakeX0 = -134.42f, kLakeX1 = 139.72f, kLakeZ0 = -163.68f, kLakeZ1 = 175.89f, kLakeY = 22.98f;
// Pelagia's and Avion's lakes draw a fourth layer, ud_wave_f0 over ud_wave_f1 (their chips' zzz_water_rip records),
// which no lakeside stage exports; the smallest stage that does is 51 (group 46, measured, retail PAL). Pelagia's own
// bases (water_color_pose, water_color_alp) are only in its area's terrain texture set, which the map streams with its
// chips and no stage holds: the set of chip (38, 44)'s area, stagetexseg 26 (measured, retail PAL).
inline constexpr int kLakeRippleStage = 51;
// The game's lakes draw their base layer this far under the surface their water answers (Avion's 4.97 under 5.00,
// Pelagia's 11.05 under 11.08; measured, retail PAL), their ripple layers 0.02 over it and Avion's top layer at 5.013:
// the splash, wake and ripple rings stand on the answered surface, over every layer but the topmost. A body's own
// surface model (base at its y 0) is placed as low.
inline constexpr float kSurfaceUnder = 0.03f;
inline constexpr std::int32_t kPelagiaChipX = 38, kPelagiaChipZ = 44;

struct Water {
    std::vector<WaterBody> bodies;
    std::uint32_t serial = 0;  // the last body's WaterBody::serial
    // the texture stages each body holds ("owner/name" -> stages), filled on the service fiber as each loads
    std::vector<std::pair<std::string, std::vector<int>>> texHeld;
    std::vector<std::string> areaSetHeld;  // the bodies ("owner/name") holding Pelagia's area texture set
    bool swimStageHeld = false;            // a reference on kSwimMotionStage while any body exists
    bool hooked = false;
    std::uint32_t pushedObj = 0;  // the swimmer the current moved in the swim call now running
    long long hits = 0, pushes = 0, unsettled = 0, cameraCalls = 0, bedAnswers = 0;
    int bedLines = 0;
    long long answers[3][3] = {};  // [surfaceY, around, camera][game, mod, none]
    int diagLines = 0;
};
inline Water& wat() {
    static Water w;
    return w;
}
inline bool diag() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_WATER");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}

// The highest mod body over (x, z) whose surface is above y; nullptr for none.
inline const WaterBody* bodyOver(float x, float z, float y) {
    const WaterBody* best = nullptr;
    for (const WaterBody& b : wat().bodies)
        if (y < b.y && ::kernel::platform::waterBodyHolds(b, x, z) && (best == nullptr || b.y > best->y))
            best = &b;
    return best;
}
inline const WaterBody* bodyAt(float x, float z) {
    const WaterBody* best = nullptr;
    for (const WaterBody& b : wat().bodies)
        if (::kernel::platform::waterBodyHolds(b, x, z) && (best == nullptr || b.y > best->y))
            best = &b;
    return best;
}

// The game's own answer first: the body runs once more with its hook line consumed.
inline std::int64_t gameAnswer(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                               const std::uint8_t* group) {
    mh::g_consume[::aom_mod_id::CheckUnderVariableXZSurface] = 1;
    return ::CheckUnderVariableXZSurface(out, p1, p2, group);
}

// A mod body's hit as testVariableXZSurfaceHit writes one: the test point's XZ when it is below the surface, else the
// position's, at the surface's height. The object is the bed's; +0x10 is the hit in its frame.
inline std::int64_t modAnswer(std::uint8_t* out, const float* p1, const float* p2, std::int32_t group) {
    const WaterBody* b = nullptr;
    float hx = 0, hz = 0;
    if ((b = bodyOver(p2[0], p2[2], p2[1])) != nullptr) {
        hx = p2[0];
        hz = p2[2];
    } else if ((b = bodyOver(p2[0], p2[2], p1[1])) != nullptr) {
        hx = p1[0];
        hz = p1[2];
    } else {
        return 0;
    }
    // The object is the bed's, as the game's water entry lives in its bed's object: the first of the slot a ray
    // from the position straight down 1000 hits. No bed, no water, as with the game's.
    std::int32_t obj = 0, last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        alignas(16) float ray[4] = {p1[0], p1[1] - 1000.0f, p1[2], 1.0f};
        alignas(16) std::uint8_t res[0x50] = {};
        if (::manager::ClipCollisionDirectCallBackOneObj(
                res, p1, ray, static_cast<unsigned long long>(static_cast<std::uint32_t>(o)), 0, 0, 0, 0) != 0) {
            obj = o;
            break;
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    if (obj == 0)
        return 0;
    if (out != nullptr) {
        alignas(16) const float hit[4] = {hx, b->y, hz, 1.0f};
        std::memcpy(out + 0x40, hit, 16);
        std::memcpy(out, &obj, 4);
        const ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
        float local[4] = {hx, b->y, hz, 1.0f};
        if (lc != nullptr && lc->nodeMatrices2.addr != 0) {
            // the rigid inverse of the object's matrix, as CheckUnderVariableXZSurface forms it
            const float* m = ps2ptr<const float>(lc->nodeMatrices2.addr);
            const float t[3] = {hx - m[12], b->y - m[13], hz - m[14]};
            for (int k = 0; k < 3; ++k)
                local[k] = m[4 * k + 0] * t[0] + m[4 * k + 1] * t[1] + m[4 * k + 2] * t[2];
        }
        std::memcpy(out + 0x10, local, 16);
        const std::int32_t ten = 10;
        std::memcpy(out + 0x30, &ten, 4);
    }
    ++wat().hits;
    return obj;
}

inline bool hookCheckUnder(mh::Frame& f) {
    if (wat().bodies.empty())
        return false;
    auto* out = static_cast<std::uint8_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    const auto* p1 = static_cast<const std::uint8_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    const auto* p2 = static_cast<const std::uint8_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[2].i)));
    const auto* group = static_cast<const std::uint8_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[3].i)));
    if (p1 == nullptr || p2 == nullptr || group == nullptr)
        return false;
    std::int64_t r = gameAnswer(out, p1, p2, group);
    const bool game = r != 0;
    if (r == 0)
        r = modAnswer(out, reinterpret_cast<const float*>(p1), reinterpret_cast<const float*>(p2),
                      static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(group))));
    if (diag() && wat().diagLines < 3000) {
        ++wat().diagLines;
        const float* a = reinterpret_cast<const float*>(p1);
        const float* b = reinterpret_cast<const float*>(p2);
        std::fprintf(stderr, "[water] query group %08x p1 %.3f,%.3f,%.3f p2 %.3f,%.3f,%.3f out %d -> %s %08x\n",
                     static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(group)), a[0], a[1], a[2], b[0], b[1],
                     b[2], out != nullptr ? 1 : 0,
                     game     ? "game"
                     : r != 0 ? "mod"
                              : "none",
                     static_cast<std::uint32_t>(r));
    }
    f.ret.i = static_cast<long long>(r);
    return true;
}

// The current: before swim moves the root, the root is carried by the body's current for the frame.
inline bool hookSwim(mh::Frame& f) {
    wat().pushedObj = 0;
    if (wat().bodies.empty())
        return false;
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[0].i);
    if (obj == 0)
        return false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    if (cc == nullptr || cc->layout.posPtr.addr == 0)
        return false;
    float* const pos = ps2ptr<float>(cc->layout.posPtr.addr);
    const float dt = static_cast<float>(f.args[3].f);
    if (diag() && wat().diagLines < 3000) {
        ++wat().diagLines;
        const float* mv = ps2ptr<const float>(static_cast<std::uint32_t>(f.args[5].i));
        std::fprintf(stderr,
                     "[water] swim pos %.3f,%.3f,%.3f waterIn %d surf %.3f dt %.4f move %.3f,%.3f,%.3f motion %08x\n",
                     pos[0], pos[1], pos[2], cc->waterIn, cc->waterSurfaceY, dt, mv[0], mv[1], mv[2],
                     cc->animation.curAnimation.addr);
    }
    // the root this frame: over the body, not above its surface and at most 3 under it
    const WaterBody* b = bodyAt(pos[0], pos[2]);
    if (b == nullptr || (b->currentX == 0.0f && b->currentZ == 0.0f) || pos[1] > b->y + 0.5f || pos[1] < b->y - 3.0f)
        return false;
    pos[0] += b->currentX * dt;
    pos[2] += b->currentZ * dt;
    ++wat().pushes;
    wat().pushedObj = obj;
    return false;
}

// A settled swimmer's root is put back on its anchor (restoreposition with its flag set), which undoes the current's
// move: swim passes 0 when the wind has moved the root, and the current is the same kind of push.
inline bool hookRestore(mh::Frame& f) {
    Water& w = wat();
    if (w.pushedObj == 0)
        return false;
    if (mh::addrToHost(static_cast<std::uint64_t>(f.args[1].i)) != ps2ptr<std::uint8_t>(w.pushedObj))
        return false;
    w.pushedObj = 0;
    if (f.args[5].i != 0) {
        f.args[5].i = 0;
        f.argsChanged = true;
        ++w.unsettled;
    }
    return false;
}

// The effects' water queries walk the slot's water entries themselves and never reach CheckUnderVariableXZSurface:
// GetWaterSurfacePositionY (a vertical segment at one XZ: particle emitters snapping to the surface, arrows, the
// camera's footing), IsWaterSurfaceExistAround (the lowest surface whose triangle comes within a radius) and the
// particle manager's camera probe (particleCameraWaterSetup: GetWaterSurfacePositionYExtend or
// ClipCollisionVariableXZSurfaceNoBottomCheck from y 100 to -500 at the camera, then IsWaterSurfaceExistAround 50).
// Each is answered as for the water query: the game's own answer first, a mod body only where it has none.

// The highest bed under (x, y, z) in a group: a ray straight down 1000 against each object, as the game's water
// tests measure a surface's depth. False with no bed.
inline bool bedUnder(std::int32_t group, float x, float y, float z, float& bedY) {
    bool found = false;
    std::int32_t last = 0;
    alignas(16) const float from[4] = {x, y, z, 1.0f};
    alignas(16) float to[4] = {x, y - 1000.0f, z, 1.0f};
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        alignas(16) std::uint8_t res[0x50] = {};
        if (::manager::ClipCollisionDirectCallBackOneObj(
                res, from, to, static_cast<unsigned long long>(static_cast<std::uint32_t>(o)), 0, 0, 0, 0) != 0) {
            float hy = 0;
            std::memcpy(&hy, res + 0x44, 4);
            if (!found || hy > bedY)
                bedY = hy;
            found = true;
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return found;
}

// A mod body crossing the segment at (x, z) from y top down to y bottom: the highest one strictly between, as the
// game's triangle test takes a surface. needBed: the depth test of GetWaterSurfacePositionYExtend's mode 1 (a bed
// under the surface at least minDepth down).
inline const WaterBody* bodyCrossing(float x, float z, float top, float bottom, bool needBed, std::int32_t group,
                                     float minDepth) {
    const WaterBody* best = nullptr;
    for (const WaterBody& b : wat().bodies) {
        if (!(bottom < b.y && b.y < top) || !::kernel::platform::waterBodyHolds(b, x, z))
            continue;
        if (best != nullptr && b.y <= best->y)
            continue;
        float bed = 0;
        if (needBed && !(bedUnder(group, x, b.y, z, bed) && minDepth <= b.y - bed))
            continue;
        best = &b;
    }
    return best;
}

// The point of a body's area nearest (x, z): the point itself inside it.
inline void nearestInArea(const WaterBody& b, float x, float z, float& nx, float& nz) {
    nx = x;
    nz = z;
    if (::kernel::platform::waterBodyHolds(b, x, z))
        return;
    if (b.kind == WaterBody::kBox) {
        nx = std::min(std::max(x, b.x - b.w * 0.5f), b.x + b.w * 0.5f);
        nz = std::min(std::max(z, b.z - b.d * 0.5f), b.z + b.d * 0.5f);
        return;
    }
    if (b.kind == WaterBody::kCircle) {
        const float dx = x - b.x, dz = z - b.z, l = std::sqrt(dx * dx + dz * dz);
        nx = l > 0 ? b.x + dx / l * b.r : b.x;
        nz = l > 0 ? b.z + dz / l * b.r : b.z;
        return;
    }
    float bestD = -1;
    const std::size_t n = b.pts.size() / 2;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const float ax = b.pts[2 * j], az = b.pts[2 * j + 1], bx = b.pts[2 * i], bz = b.pts[2 * i + 1];
        const float ex = bx - ax, ez = bz - az, ll = ex * ex + ez * ez;
        float t = ll > 0 ? ((x - ax) * ex + (z - az) * ez) / ll : 0;
        t = std::min(std::max(t, 0.0f), 1.0f);
        const float px = ax + ex * t, pz = az + ez * t, d = (px - x) * (px - x) + (pz - z) * (pz - z);
        if (bestD < 0 || d < bestD) {
            bestD = d;
            nx = px;
            nz = pz;
        }
    }
}

inline void diagLine(const char* fmt, ...) {
    if (!diag() || wat().diagLines >= 3000)
        return;
    ++wat().diagLines;
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
}

inline bool hookWaterY(mh::Frame& f) {
    if (wat().bodies.empty())
        return false;
    auto* out = static_cast<float*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    const auto* pos = static_cast<const float*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    const std::int32_t group = static_cast<std::int32_t>(f.args[2].i);
    const float top = static_cast<float>(f.args[3].f), bottom = static_cast<float>(f.args[4].f);
    if (out == nullptr || pos == nullptr)
        return false;
    mh::g_consume[::aom_mod_id::GetWaterSurfacePositionY] = 1;
    std::int32_t r =
        ::manager::GetWaterSurfacePositionY(out, reinterpret_cast<const std::uint8_t*>(pos), group, top, bottom);
    const bool game = r != 0;
    if (!game)
        if (const WaterBody* b = bodyCrossing(pos[0], pos[2], top, bottom, false, group, 0.0f)) {
            *out = b->y;
            r = 1;
        }
    ++wat().answers[0][game ? 0 : r != 0 ? 1 : 2];
    diagLine("[water] surfaceY group %08x at %.3f,%.3f y %.3f..%.3f -> %s %.3f\n", static_cast<std::uint32_t>(group),
             pos[0], pos[2], top, bottom,
             game     ? "game"
             : r != 0 ? "mod"
                      : "none",
             r != 0 ? *out : 0.0f);
    f.ret.i = r;
    return true;
}

inline bool hookExistAround(mh::Frame& f) {
    if (wat().bodies.empty())
        return false;
    auto* out = static_cast<float*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    const auto* pos = static_cast<const float*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    const std::int32_t group = static_cast<std::int32_t>(f.args[2].i);
    const float radius = static_cast<float>(f.args[3].f), minDepth = static_cast<float>(f.args[4].f);
    if (out == nullptr || pos == nullptr)
        return false;
    mh::g_consume[::aom_mod_id::IsWaterSurfaceExistAround] = 1;
    float gy = 0;
    const std::int32_t g =
        ::manager::IsWaterSurfaceExistAround(&gy, reinterpret_cast<const std::uint8_t*>(pos), group, radius, minDepth);
    // the game keeps the lowest surface any triangle near enough carries; a surface with a bed under it must be
    // minDepth deep, one with none counts
    const WaterBody* low = nullptr;
    for (const WaterBody& b : wat().bodies) {
        float nx = 0, nz = 0, bed = 0;
        nearestInArea(b, pos[0], pos[2], nx, nz);
        if ((nx - pos[0]) * (nx - pos[0]) + (nz - pos[2]) * (nz - pos[2]) > radius * radius)
            continue;
        if ((g != 0 && !(b.y < gy)) || (low != nullptr && !(b.y < low->y)))
            continue;
        if (bedUnder(group, nx, b.y, nz, bed) && !(minDepth <= b.y - bed))
            continue;
        low = &b;
    }
    std::int32_t r = g;
    if (g != 0)
        *out = gy;
    if (low != nullptr) {
        *out = low->y;
        r = 1;
    }
    ++wat().answers[1][low != nullptr ? 1 : g != 0 ? 0 : 2];
    diagLine("[water] around group %08x at %.3f,%.3f r %.1f -> %s %.3f\n", static_cast<std::uint32_t>(group), pos[0],
             pos[2], radius,
             low != nullptr ? "mod"
             : g != 0       ? "game"
                            : "none",
             r != 0 ? *out : 0.0f);
    f.ret.i = r;
    return true;
}

// The camera probe: the body runs as the game's; where its direct probe found none and a body crosses the segment
// under the camera, the block holds that body's surface as the direct probe would have written it.
inline bool hookParticleCamera(mh::Frame& f) {
    if (wat().bodies.empty())
        return false;
    const std::int32_t mode = static_cast<std::int32_t>(f.args[0].i);
    mh::g_consume[::aom_mod_id::particleCameraWaterSetup] = 1;
    ::manager::particleCameraWaterSetup(mode);
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    auto* const blk = reinterpret_cast<::manager::GlobalXformBlock*>(::globalXformMatrix());
    const std::int32_t group = ::particleWaterGroup();
    float y = 0;
    std::int32_t direct = 0;
    if (mode == 1) {
        direct = ::manager::GetWaterSurfacePositionYExtend(&y, reinterpret_cast<const std::uint8_t*>(ctx->position),
                                                           group, 1, 100.0f, -500.0f, 1.0f);
    } else {
        static thread_local const std::uintptr_t s_probe = ::kernel::ps2mem::createPartition(0x80, 0x10);
        float* const top = reinterpret_cast<float*>(s_probe + 0x60);
        float* const bottom = reinterpret_cast<float*>(s_probe + 0x70);
        std::memcpy(top, ctx->position, 16);
        top[1] = 100.0f;
        std::memcpy(bottom, ctx->position, 16);
        bottom[1] = -500.0f;
        direct = ::manager::ClipCollisionVariableXZSurfaceNoBottomCheck(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(s_probe)),
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(top))),
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bottom))), group);
    }
    const WaterBody* b = nullptr;
    if (direct == 0 &&
        (b = bodyCrossing(ctx->position[0], ctx->position[2], 100.0f, -500.0f, mode == 1, group, 1.0f)) != nullptr) {
        blk->waterFound = 1;
        blk->waterSurfaceY = b->y;
        blk->waterSurfaceYDelta = blk->waterSurfaceY - blk->prevWaterSurfaceY;
    }
    ++wat().answers[2][b != nullptr ? 1 : blk->waterFound != 0 ? 0 : 2];
    if (diag() && (++wat().cameraCalls % 60) == 1)
        diagLine("[water] particle camera mode %d at %.3f,%.3f,%.3f: found %d surface %.3f (%s) under water %d\n", mode,
                 ctx->position[0], ctx->position[1], ctx->position[2], blk->waterFound, blk->waterSurfaceY,
                 direct != 0    ? "game"
                 : b != nullptr ? "mod"
                                : "game's fallback",
                 blk->fogUnderWater);
    return true;
}

// The lake bed (bed = "lake"). The attribute's MATERIAL field, bits 10..14 (& 0x7c00): the game's lake beds read
// WATER1_BOTTOM (18, 0x4800) under a swimmer, open ground SOIL (6, 0x1800) or another (measured, retail PAL). Every
// attribute query of a surface goes through GetCollisionDBAttribute (the copy GetGeometryPointerSurfaceAttribute
// returns: the swimmer's ground, the control rows' HColAttr, the plane info) or GetCollisionDBAttributeAdr (its
// address). A surface of a lake-bed body answers with that MATERIAL, its other fields its own.
inline constexpr std::uint64_t kMaterialMask = 0x7c00, kLakeBedMaterial = 0x4800;
inline constexpr int kBedCopies = 64;

inline bool anyLakeBed() {
    for (const WaterBody& b : wat().bodies)
        if (b.bedLake)
            return true;
    return false;
}

// The lake-bed body a collision surface belongs to: the triangle's centre inside its area and under its surface.
// A character's own surfaces (Agro, a colossus) keep theirs.
inline const WaterBody* lakeBedOf(const std::int32_t* cr) {
    if (cr == nullptr || cr[0] == 0)
        return nullptr;
    std::uint8_t* const obj = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cr[0]));
    if (::manager::GetCharacterClass(obj) != nullptr)
        return nullptr;
    const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(obj);
    if (lc == nullptr || lc->collisionData.addr == 0)
        return nullptr;
    alignas(16) float e1[4] = {}, e2[4] = {};
    const std::int32_t v0a = ::manager::GetCollisionDBVectorPlane(e1, e2, cr);
    if (v0a == 0)
        return nullptr;
    const float* const v0 = ps2ptr<const float>(static_cast<std::uint32_t>(v0a));
    const float cx = v0[0] + (e1[0] + e2[0]) / 3.0f, cy = v0[1] + (e1[1] + e2[1]) / 3.0f,
                cz = v0[2] + (e1[2] + e2[2]) / 3.0f;
    const WaterBody* best = nullptr;
    for (const WaterBody& b : wat().bodies)
        if (b.bedLake && cy < b.y && ::kernel::platform::waterBodyHolds(b, cx, cz) &&
            (best == nullptr || b.y > best->y))
            best = &b;
    return best;
}

inline std::uint64_t lakeBedWord(std::uint64_t w) {
    return (w & ~kMaterialMask) | kLakeBedMaterial;
}

inline void diagBed(const std::int32_t* cr, std::uint64_t before, const char* via) {
    ++wat().bedAnswers;
    if (diag() && wat().bedLines < 40) {
        ++wat().bedLines;
        diagLine("[water] bed: surface %08x/%08x (%s) attribute %016llx -> %016llx\n",
                 static_cast<std::uint32_t>(cr[0]), static_cast<std::uint32_t>(cr[1]), via,
                 static_cast<unsigned long long>(before), static_cast<unsigned long long>(lakeBedWord(before)));
    }
}

inline bool hookBedAttr(mh::Frame& f) {
    if (!anyLakeBed())
        return false;
    auto* out = static_cast<std::int32_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    const auto* cr = static_cast<const std::int32_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[1].i)));
    if (out == nullptr || cr == nullptr)
        return false;
    mh::g_consume[::aom_mod_id::GetCollisionDBAttribute] = 1;
    ::manager::GetCollisionDBAttribute(out, cr);
    if (lakeBedOf(cr) != nullptr) {
        std::uint64_t w = 0;
        std::memcpy(&w, out, 8);
        diagBed(cr, w, "copy");
        w = lakeBedWord(w);
        std::memcpy(out, &w, 8);
    }
    return true;
}

// The address form answers with a copy of the surface's record carrying the lake bed's MATERIAL, in a ring of
// records in game memory (each read at once by its caller).
inline bool hookBedAttrAdr(mh::Frame& f) {
    if (!anyLakeBed())
        return false;
    const auto* cr = static_cast<const std::uint8_t*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    if (cr == nullptr)
        return false;
    mh::g_consume[::aom_mod_id::GetCollisionDBAttributeAdr] = 1;
    std::int32_t at = ::manager::GetCollisionDBAttributeAdr(cr);
    const auto* crw = reinterpret_cast<const std::int32_t*>(cr);
    if (at != 0 && lakeBedOf(crw) != nullptr) {
        static const std::uintptr_t s_ring = ::kernel::ps2mem::createPartition(kBedCopies * 16, 0x10);
        static int s_next = 0;
        std::uint8_t* const rec = reinterpret_cast<std::uint8_t*>(s_ring) + (s_next++ % kBedCopies) * 16;
        std::memcpy(rec, ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(at)), 16);
        std::uint64_t w = 0;
        std::memcpy(&w, rec, 8);
        diagBed(crw, w, "address");
        w = lakeBedWord(w);
        std::memcpy(rec, &w, 8);
        at = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rec)));
    }
    f.ret.i = static_cast<long long>(at);
    return true;
}

// AOM_DIAG_WATER: the SE and effect condition lists whose control rows read a surface's MATERIAL, once per list:
// each entry's rows (kind, mask, value, invert) and the record it kicks.
inline std::uint32_t diagRef(std::uint32_t ref) {
    const std::uint32_t undef = static_cast<std::uint32_t>(::manager::DldSysUndefSymbol);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    if (base == 0 || base == undef)
        return 0;
    return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
}
inline void diagCondList(const char* what, std::int32_t node) {
    static std::vector<std::int32_t> seen;
    if (seen.size() >= 4096 || std::find(seen.begin(), seen.end(), node) != seen.end())
        return;
    seen.push_back(node);
    const std::uint32_t list = diagRef(static_cast<std::uint32_t>(node));
    if (list == 0)
        return;
    const std::uint32_t always =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlDef_ELSE_ALWAYS"));
    std::string text;
    bool keyed = false;
    char buf[160];
    for (int k = 0; k < 32; ++k) {
        const std::uint32_t entry = list + static_cast<std::uint32_t>(k) * 8u;
        const std::uint32_t rows = diagRef(entry);
        if (rows == 0)
            break;
        std::snprintf(buf, sizeof buf, " | entry %d kicks %08x:", k, diagRef(entry + 4u));
        text += buf;
        if (rows == always) {
            text += " always";
            continue;
        }
        for (int r = 0; r < 32; ++r) {
            const ::manager::ControlDef* const row =
                ps2ptr<const ::manager::ControlDef>(rows + static_cast<std::uint32_t>(r) * 0x30u);
            if (row->conditionKind == ::manager::kCtrlCondEnd)
                break;
            std::snprintf(buf, sizeof buf, " kind %02x", static_cast<std::uint32_t>(row->conditionKind));
            text += buf;
            if ((static_cast<std::uint64_t>(row->mask) & kMaterialMask) != 0) {
                keyed = true;
                std::snprintf(buf, sizeof buf, " mask %llx value %llx invert %d",
                              static_cast<unsigned long long>(row->mask),
                              static_cast<unsigned long long>(row->compareValue), row->invert);
                text += buf;
            }
        }
    }
    if (keyed && wat().diagLines < 3000) {
        ++wat().diagLines;
        std::fprintf(stderr, "[water] rows: %s node %08x list %08x%s\n", what, static_cast<std::uint32_t>(node), list,
                     text.c_str());
    }
}
inline bool hookDiagSECond(mh::Frame& f) {
    diagCondList("SE condition", static_cast<std::int32_t>(f.args[0].i));
    return false;
}
inline bool hookDiagEffCond(mh::Frame& f) {
    diagCondList("effect condition", static_cast<std::int32_t>(f.args[0].i));
    return false;
}

inline void hook() {
    Water& w = wat();
    if (w.hooked)
        return;
    w.hooked = ::kernel::platform::modHooksSetHost("CheckUnderVariableXZSurface", &hookCheckUnder) &&
               ::kernel::platform::modHooksSetHost("swim", &hookSwim) &&
               ::kernel::platform::modHooksSetHost("charrootdyn_restoreposition", &hookRestore);
    if (!w.hooked)
        std::fprintf(stderr, "[water] the water query, swim or restoreposition is not hookable in this exe\n");
    if (w.hooked && !(::kernel::platform::modHooksSetHost("GetWaterSurfacePositionY", &hookWaterY) &&
                      ::kernel::platform::modHooksSetHost("IsWaterSurfaceExistAround", &hookExistAround) &&
                      ::kernel::platform::modHooksSetHost("particleCameraWaterSetup", &hookParticleCamera)))
        std::fprintf(stderr, "[water] the effects' water queries are not hookable in this exe\n");
    if (w.hooked && !(::kernel::platform::modHooksSetHost("GetCollisionDBAttribute", &hookBedAttr) &&
                      ::kernel::platform::modHooksSetHost("GetCollisionDBAttributeAdr", &hookBedAttrAdr)))
        std::fprintf(stderr, "[water] the surface attribute queries are not hookable in this exe\n");
    if (w.hooked && diag()) {
        ::kernel::platform::modHooksSetHost("animeTableKickSECondKind", &hookDiagSECond);
        ::kernel::platform::modHooksSetHost("animeTablePickEffCondKind", &hookDiagEffCond);
    }
}

// The swim motions' stage, held on the colossus service fiber (a load waits frames) from the first body to the last.
inline void holdSwimStage(bool on) {
    Water& w = wat();
    if (w.swimStageHeld == on)
        return;
    w.swimStageHeld = on;
    mc::host().jobs.push_back([on]() {
        if (!on) {
            ::gamecore::mod_stage::release(kSwimMotionStage);
            std::fprintf(stderr, "[water] swim motions' stage %d released\n", kSwimMotionStage);
            return;
        }
        const bool ok = mc::holdStage(kSwimMotionStage);
        std::fprintf(stderr, "[water] swim motions' stage %d %s\n", kSwimMotionStage,
                     ok ? "held" : "did not load: swimming over ground away from the game's lakes fails");
        if (!ok)
            wat().swimStageHeld = false;
    });
    mc::startService();
}

// The texture stages a body holds while it exists: its own list, and with the lake material the stage exporting the
// lake's textures. Held on the colossus service fiber (a load waits frames) and let go with the body, each line giving
// the stage's reference count, so a game texture its model imports by name draws wherever the player is. The import
// resolves when the model's group loads, so the surface is placed after the stages are held.
inline std::string bodyKey(const WaterBody& b) {
    return b.owner + "/" + b.name;
}
inline std::vector<int> textureStagesOf(const WaterBody& b) {
    std::vector<int> st(b.texStages.begin(), b.texStages.end());
    if (b.hasSurface && b.surfLake && std::find(st.begin(), st.end(), kLakeStage) == st.end())
        st.push_back(kLakeStage);
    if (b.hasSurface && b.surfLake && b.surfLakeSet != WaterBody::kLakeShore &&
        std::find(st.begin(), st.end(), kLakeRippleStage) == st.end())
        st.push_back(kLakeRippleStage);
    return st;
}

// The bodies' planes for the reflection layer (water_reflection_backend.h): every body that draws a surface.
inline void publishPlanes() {
    std::vector<::kernel::platform::WaterReflectPlane>& v = ::kernel::platform::waterReflectPlanes();
    v.clear();
    for (const WaterBody& b : wat().bodies) {
        if (!b.hasSurface)
            continue;
        float cx = 0, cz = 0, sx = 0, sz = 0;
        ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
        ::kernel::platform::WaterReflectPlane p;
        p.y = b.y;
        p.x0 = cx - sx * 0.5f;
        p.x1 = cx + sx * 0.5f;
        p.z0 = cz - sz * 0.5f;
        p.z1 = cz + sz * 0.5f;
        v.push_back(p);
    }
}
// Pelagia's area texture set, held or let go as the map does for an area it streams: the game's stageTexLoadTask /
// stageTexUnloadTask on the area spawnGridObjectAtPixelCoords computes for the chip. The set is reference counted
// (sheetFsAddStageTexSegIndex), so the map's own streaming of the area loads or drops it only at the count's ends.
inline bool pelagiaBody(const WaterBody& b) {
    return b.hasSurface && b.surfLake && b.surfLakeSet == WaterBody::kLakePelagia;
}
inline void pelagiaAreaSet(const std::string& key, bool on) {
    if (::gamecore::stageAreaCellsX == 0 || ::gamecore::stageAreaCellsZ == 0)
        return;
    const std::int32_t p1 = ::gamecore::stageOriginCellX + kPelagiaChipX / ::gamecore::stageAreaCellsX;
    const std::int32_t p2 =
        -(::gamecore::stageOriginCellZ + (::gamecore::stageAreaCountZ - kPelagiaChipZ / ::gamecore::stageAreaCellsZ));
    const std::int32_t seg = ::manager::sheetFsGetStageTexSegIndex(p1, p2);
    auto refs = [seg]() { return *ps2ptr<std::int32_t>(::stageTexSegTable() + static_cast<std::uint32_t>(seg) * 8u); };
    const std::int32_t before = refs();
    std::int32_t* const work = static_cast<std::int32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x20, 0x10));
    work[0] = p1;
    work[1] = p2;
    const std::uint64_t arg = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(work));
    if (on)
        ::stageTexLoadTask(arg);
    else
        ::stageTexUnloadTask(arg);
    std::fprintf(stderr, "[water] %s: Pelagia's area texture set (area %d,%d, stagetexseg %d) %s, refcount %d -> %d\n",
                 key.c_str(), p1, p2, seg, on ? "held" : "released", before, refs());
}
inline bool placeSurface(WaterBody& b, std::string& err);
inline void holdTextureStages(const WaterBody& b) {
    const std::vector<int> want = textureStagesOf(b);
    if (want.empty())
        return;
    const std::string key = bodyKey(b);
    const std::uint32_t serial = b.serial;
    const bool pelagia = pelagiaBody(b);
    wat().texHeld.emplace_back(key, std::vector<int>());
    mc::host().jobs.push_back([key, want, serial, pelagia]() {
        if (pelagia) {
            pelagiaAreaSet(key, true);
            wat().areaSetHeld.push_back(key);
        }
        const auto pending = [&key]() -> std::vector<int>* {
            for (auto& h : wat().texHeld)
                if (h.first == key && h.second.empty())
                    return &h.second;
            return nullptr;
        };
        if (pending() != nullptr) {
            std::vector<int> got;
            for (int st : want) {
                const unsigned before = ::gamecore::mod_stage::refsOf(st);
                const bool ok = mc::holdStage(st);
                if (ok)
                    got.push_back(st);
                std::fprintf(stderr, "[water] %s: texture stage %d %s, refcount %u -> %u\n", key.c_str(), st,
                             ok ? "held" : "did not load", before, ::gamecore::mod_stage::refsOf(st));
            }
            // holdStage yields this fiber while the sheets load: a body added meanwhile grows texHeld and moves its
            // entries, so the entry is found again after the holds.
            if (std::vector<int>* const h = pending())
                *h = std::move(got);
        }
        for (WaterBody& b : wat().bodies)
            if (b.serial == serial && b.hasSurface && b.surfaceId.empty()) {
                std::string err;
                if (!placeSurface(b, err))
                    std::fprintf(stderr, "[water] %s: %s\n", key.c_str(), err.c_str());
            }
    });
    mc::startService();
}
inline void releaseTextureStages(const WaterBody& b) {
    if (textureStagesOf(b).empty())
        return;
    const std::string key = bodyKey(b);
    mc::host().jobs.push_back([key]() {
        auto& a = wat().areaSetHeld;
        const auto held = std::find(a.begin(), a.end(), key);
        if (held != a.end()) {
            a.erase(held);
            pelagiaAreaSet(key, false);
        }
        auto& v = wat().texHeld;
        for (auto it = v.begin(); it != v.end(); ++it) {
            if (it->first != key)
                continue;
            const std::vector<int> stages = std::move(it->second);
            v.erase(it);
            for (int st : stages) {
                const unsigned before = ::gamecore::mod_stage::refsOf(st);
                ::gamecore::mod_stage::release(st);
                std::fprintf(stderr, "[water] %s: texture stage %d released, refcount %u -> %u\n", key.c_str(), st,
                             before, ::gamecore::mod_stage::refsOf(st));
            }
            return;
        }
    });
    mc::startService();
}

// The body's surface model: placed.add's path under the owner "water:<mod>", at the area's centre and the surface's
// height, scaled along x and z to the area's bounding box (the model is one unit across). With the lake material and
// no object, the game's own lake surface from its stage, scaled so its drawn surface covers the bounding box. False
// with err set.
inline std::string surfaceOwner(const WaterBody& b) {
    return "water:" + b.owner;
}
inline bool placeSurface(WaterBody& b, std::string& err) {
    float cx = 0, cz = 0, sx = 1, sz = 1;
    ::kernel::platform::waterBodyBounds(b, cx, cz, sx, sz);
    float px = cx, py = b.y - kSurfaceUnder, pz = cz;
    std::string object = b.surfObject;
    std::int32_t stage = b.surfStage;
    if (object.empty()) {
        object = kLakeObject;
        stage = kLakeStage;
        sx /= kLakeX1 - kLakeX0;
        sz /= kLakeZ1 - kLakeZ0;
        px = cx - (kLakeX0 + kLakeX1) * 0.5f * sx;
        pz = cz - (kLakeZ0 + kLakeZ1) * 0.5f * sz;
        py = b.y - kLakeY;
    }
    ::kernel::platform::ColossusCall p;
    p.op = "po_add";
    p.str = surfaceOwner(b) + '\x1f' + object + '\x1f' + b.surfPart + '\x1f' + b.surfMod + '\x1f' + b.surfGroup;
    // x, y, z, rot x y z, scale, part index, stage, broken, scale x, scale z
    p.num = {px, py, pz, 0, 0, 0, 1, static_cast<double>(b.surfIndex), static_cast<double>(stage), 0, sx, sz};
    if (!mc::placedOp(p)) {
        err = "surface: " + p.err;
        return false;
    }
    b.surfaceId = p.outStr;
    std::fprintf(stderr, "[water] %s/%s: surface %s (%s%s%s%s) %s at (%.2f, %.3f, %.2f) scaled %.4f x %.4f\n",
                 b.owner.c_str(), b.name.c_str(), object.c_str(), b.surfGroup.empty() ? "" : "group ",
                 b.surfGroup.c_str(), b.surfGroup.empty() ? "a game stage's" : "", b.surfLake ? ", lake material" : "",
                 b.surfaceId.c_str(), px, py, pz, sx, sz);
    return true;
}
inline void removeSurface(const WaterBody& b) {
    if (b.surfaceId.empty())
        return;
    ::kernel::platform::ColossusCall p;
    p.op = "po_restore";
    p.str = surfaceOwner(b) + '\x1f' + b.surfaceId;
    mc::placedOp(p);
}

inline const char* kindName(std::int32_t k) {
    return k == WaterBody::kBox ? "box" : k == WaterBody::kCircle ? "circle" : "polygon";
}

inline bool dispatch(WaterCall& c) {
    Water& w = wat();
    const std::string& op = c.op;
    if (op == "add") {
        hook();
        if (!w.hooked) {
            c.err = "the water query is not hookable in this exe";
            return false;
        }
        WaterBody* same = nullptr;
        for (WaterBody& b : w.bodies)
            if (b.owner == c.owner && b.name == c.name)
                same = &b;
        if (same == nullptr && w.bodies.size() >= 256) {
            c.err = "at most 256 bodies";
            return false;
        }
        if (same != nullptr) {
            removeSurface(*same);
            releaseTextureStages(*same);
            same->surfaceId.clear();
        }
        c.body.serial = ++w.serial;
        // a surface drawing game textures is placed once they are held (holdTextureStages); its group is checked now
        bool later = c.body.hasSurface && !textureStagesOf(c.body).empty();
        if (later && !c.body.surfGroup.empty() &&
            ::kernel::nicoOverlay().modGroupSegment(c.body.surfMod, c.body.surfGroup) < 0) {
            c.err = "surface: no asset group '" + c.body.surfMod + "/" + c.body.surfGroup +
                    "' is loaded (mod.json \"groups\" lists them; they load when the game starts)";
            later = false;
        }
        if (!c.err.empty() || (c.body.hasSurface && !later && !placeSurface(c.body, c.err))) {
            if (same != nullptr)
                w.bodies.erase(w.bodies.begin() + (same - w.bodies.data()));
            publishPlanes();
            if (w.bodies.empty())
                holdSwimStage(false);
            return false;
        }
        holdTextureStages(c.body);
        if (same != nullptr) {
            *same = c.body;
            publishPlanes();
            return true;
        }
        w.bodies.push_back(c.body);
        publishPlanes();
        holdSwimStage(true);
        std::fprintf(stderr, "[water] %s/%s: %s, surface %.3f, current %.3f,%.3f%s\n", c.owner.c_str(), c.name.c_str(),
                     kindName(c.body.kind), c.body.y, c.body.currentX, c.body.currentZ,
                     c.body.bedLake ? ", lake bed" : "");
        return true;
    }
    if (op == "remove" || op == "clear") {
        const std::size_t before = w.bodies.size();
        w.bodies.erase(std::remove_if(w.bodies.begin(), w.bodies.end(),
                                      [&](const WaterBody& b) {
                                          const bool go = b.owner == c.owner && (op == "clear" || b.name == c.name);
                                          if (go) {
                                              removeSurface(b);
                                              releaseTextureStages(b);
                                          }
                                          return go;
                                      }),
                       w.bodies.end());
        c.out.push_back(static_cast<double>(before - w.bodies.size()));
        publishPlanes();
        if (w.bodies.empty())
            holdSwimStage(false);
        return true;
    }
    if (op == "list") {
        for (const WaterBody& b : w.bodies) {
            for (double v : {static_cast<double>(b.kind), static_cast<double>(b.y), static_cast<double>(b.currentX),
                             static_cast<double>(b.currentZ)})
                c.out.push_back(v);
            c.outNames.push_back(b.owner);
            c.outNames.push_back(b.name);
            c.outNames.push_back(b.surfaceId);
        }
        return true;
    }
    if (op == "at") {
        if (const WaterBody* b = bodyAt(c.x, c.z)) {
            c.out.push_back(b->y);
            c.outStr = b->name;
        }
        return true;
    }
    if (op == "state") {
        const std::uint32_t p = mc::playerObj();
        if (p == 0) {
            c.err = "no player object";
            return false;
        }
        const ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p));
        if (cc == nullptr || cc->layout.posPtr.addr == 0) {
            c.err = "no player object";
            return false;
        }
        const float* pos = ps2ptr<const float>(cc->layout.posPtr.addr);
        for (double v : {static_cast<double>(cc->waterIn), static_cast<double>(cc->waterSurfaceY),
                         static_cast<double>(cc->waterDepth), static_cast<double>(cc->waterIntrusion),
                         static_cast<double>(pos[0]), static_cast<double>(pos[1]), static_cast<double>(pos[2])})
            c.out.push_back(v);
        c.outStr = mc::playerModeName(cc->controlMode);
        const WaterBody* b = bodyAt(pos[0], pos[2]);
        if (cc->waterIn != 0 && b != nullptr && std::fabs(cc->waterSurfaceY - b->y) <= 0.001f)
            c.outStr += "|" + b->name;
        if (diag())
            std::fprintf(stderr,
                         "[water] hits %lld pushes %lld unsettled %lld lake-bed answers %lld; effects' queries "
                         "game/mod/none: surfaceY %lld/%lld/%lld around %lld/%lld/%lld camera %lld/%lld/%lld\n",
                         w.hits, w.pushes, w.unsettled, w.bedAnswers, w.answers[0][0], w.answers[0][1], w.answers[0][2],
                         w.answers[1][0], w.answers[1][1], w.answers[1][2], w.answers[2][0], w.answers[2][1],
                         w.answers[2][2]);
        return true;
    }
    c.err = "unknown operation " + op;
    return false;
}

}  // namespace mod_water
}  // namespace gamecore

#include "mod_water_horse_backend.h"
