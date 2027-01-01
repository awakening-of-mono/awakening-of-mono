#pragma once
#if AOM_DEBUG_TOOLS
// AOM_JM_PLACE=frame:lx:lz:yawoff,...  places the player at horse-local (lx, lz), facing the horse
// (plus yawoff degrees), at each listed frame. AOM_JM_TRACE=n: one [jm] line per frame for n frames
// after each placement (the VCol / landing-record cells the mount rows test). Does nothing unset.
// AOM_JM_PLACE_P2: the same for co-op player 2 at horse 2, or at player 1's with AOM_JM_P2_HORSE1=1.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);

namespace gamecore {
inline std::int32_t GAMEUTIL_get_riding_horse_object(std::uint32_t obj);  // horse/gameutil_get_riding_horse_object.h
inline std::int32_t aom_coopSecondPlayer();                               // link/bridges/coop_second_pair.h
inline std::int32_t aom_coopSecondHorse();
}  // namespace gamecore

namespace manager {
namespace horse_mount_place_detail {

inline std::uint32_t rd(std::uint32_t a) {
    return ::kernel::xff_import::rd32(a);
}
inline float rf(std::uint32_t a) {
    const std::uint32_t w = rd(a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
inline bool ok(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END && ::kernel::ps2mem::isMapped(a, 16);
}

struct Place {
    long frame;
    float lx, lz, yawOff;
};

inline int parse(const char* s, Place* out, int cap) {
    int n = 0;
    while (s && *s && n < cap) {
        char* e;
        Place p;
        p.frame = std::strtol(s, &e, 10);
        if (*e != ':')
            break;
        p.lx = std::strtof(e + 1, &e);
        if (*e != ':')
            break;
        p.lz = std::strtof(e + 1, &e);
        if (*e != ':')
            break;
        p.yawOff = std::strtof(e + 1, &e);
        out[n++] = p;
        s = (*e == ',') ? e + 1 : e;
        if (*e != ',')
            break;
    }
    return n;
}

// Horse-local axes from the layout quaternion: r0 = local x, r2 = local z, in world XZ.
inline void axes(std::uint32_t q, float r0[3], float r2[3]) {
    const float x = rf(q), y = rf(q + 4), z = rf(q + 8), w = rf(q + 12);
    r0[0] = 1 - 2 * (y * y + z * z);
    r0[1] = 2 * (x * y + w * z);
    r0[2] = 2 * (x * z - w * y);
    r2[0] = 2 * (x * z + w * y);
    r2[1] = 2 * (y * z - w * x);
    r2[2] = 1 - 2 * (x * x + y * y);
}

template <int Who> inline void tickFor(long frame) {
    static const char* const env = std::getenv(Who == 0 ? "AOM_JM_PLACE" : "AOM_JM_PLACE_P2");
    if (env == nullptr)
        return;
    static Place places[16];
    static const int count = parse(env, places, 16);
    static const long traceLen = [] {
        const char* t = std::getenv("AOM_JM_TRACE");
        return t ? std::strtol(t, nullptr, 10) : 120L;
    }();
    static int next = 0;
    static long traceUntil = -1;

    const std::uint32_t player = static_cast<std::uint32_t>(Who == 0 ? ::gamecore::GAMEUTIL_get_player_obj()
                                                                     : ::gamecore::aom_coopSecondPlayer());
    const std::uint32_t horse = static_cast<std::uint32_t>(Who == 0 || std::getenv("AOM_JM_P2_HORSE1") != nullptr
                                                               ? ::gamecore::GAMEUTIL_get_horse_obj()
                                                               : ::gamecore::aom_coopSecondHorse());
    if (!ok(player) || !ok(horse))
        return;
    const std::uint32_t hlc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(horse))));
    ::manager::LayoutClass* const hlcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(hlc);
    const std::uint32_t plc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player))));
    ::manager::LayoutClass* const plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(plc);
    if (!ok(hlc) || !ok(plc))
        return;
    const std::uint32_t hp = hlcObj->posPtr.addr, hq = hlcObj->quatPtr.addr;
    if (!ok(hp) || !ok(hq))
        return;
    float r0[3], r2[3];
    axes(hq, r0, r2);

    if (next < count && frame >= places[next].frame) {
        const Place& p = places[next];
        alignas(16) float pos[4] = {rf(hp) + p.lx * r0[0] + p.lz * r2[0], rf(hp + 4),
                                    rf(hp + 8) + p.lx * r0[2] + p.lz * r2[2], 1.0f};
        const float yaw = std::atan2(rf(hp) - pos[0], rf(hp + 8) - pos[2]) * 57.29578f + p.yawOff;
        alignas(16) float quat[4];
        ::kernel::GetQuaternionByDegEulerYXZ(quat, 0.0f, yaw, 0.0f);
        SDL_Log("[jm-place] P%d frame=%ld #%d local=(%.2f,%.2f) yawoff=%.1f -> pos=(%.2f %.2f %.2f) yaw=%.1f", Who + 1,
                frame, next, p.lx, p.lz, p.yawOff, pos[0], pos[1], pos[2], yaw);
        DebugSetObjectGeometry(player, quat, pos);
        ++next;
        traceUntil = frame + traceLen;
    }

    if (frame <= traceUntil) {
        const std::uint32_t cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player))));
        ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
        const std::uint32_t pp = plcObj->posPtr.addr;
        if (!ok(cc) || !ok(pp))
            return;
        const float d[3] = {rf(pp) - rf(hp), rf(pp + 4) - rf(hp + 4), rf(pp + 8) - rf(hp + 8)};
        const float lx = r0[0] * d[0] + r0[2] * d[2], lz = r2[0] * d[0] + r2[2] * d[2];
        const std::uint64_t d90 = static_cast<std::uint64_t>(ccObj->vColPlaneAttr);
        const std::uint32_t d90lo = static_cast<std::uint32_t>(d90), d90hi = static_cast<std::uint32_t>(d90 >> 32);
        SDL_Log("[jm] frame=%ld mot=0x%08x ctl=0x%08x d80=%u d84=%.2f d90=0x%08x%08x ea0=%u 358=%u "
                "local=(%.2f %.2f %.2f) riding=0x%08x",
                frame, ccObj->animation.curAnimation.addr, ccObj->controlMode,
                static_cast<std::uint32_t>(ccObj->vColFindInfo.linked), ccObj->vColDistance, d90hi, d90lo,
                static_cast<std::uint32_t>(ccObj->hColFindInfo.linked),
                static_cast<std::uint32_t>(static_cast<std::uint8_t>(ccObj->lostGround)), lx, d[1], lz,
                static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_riding_horse_object(player)));
    }
}

inline void tick(long frame) {
    tickFor<0>(frame);
    tickFor<1>(frame);
}

}  // namespace horse_mount_place_detail
}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
