#pragma once
// Still When Down (PC upgrade, setting lying_still; no PS2 equivalent). Knocked out (ControlMode_PLAYER_FAINT) or
// dead (ControlMode_PLAYER_DEATH), a player lies in the XZFIT step (xzfitRootDynamics, RETAIL MANAGER 0x4026FC40),
// which fits him to the ground each pass with two vertical probes. ClipCollisionDB's VU0 lerp rounds toward zero, so
// the lift probe's hit lands an ulp inside its start on x and z, and the parent link made from the second probe reads
// back an ulp inside the place it was made from: he creeps two ulps a pass toward the world origin.
// With the setting on, the pass's write of his place takes x and z
// from the lift probe's start, less the read-back rounding of the link the pass started from (measured when that link
// was made, and only while it is still his parent). Only the roundings go: the motion's root travel, a slip, a slide
// and the parent carrying him are all in the probe's start, and a wall push, the slide collision moving him further
// than its own rounding, is added back. Off, nothing changes.
// Collapsed after a colossus falls (ControlMode_PLAYER_BATTLE_END) he is in the XZ step (xz, RETAIL MANAGER 0x4026CB38)
// instead. Lying, his collision sphere reaches below the ground: each pass the slide collision pushes it out along the
// ground's normal and the landing probe drops him straight down, so on a slope he slides downhill. With the setting on,
// holdOnSlope undoes the sideways part of such a push.
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../character/character_class_struct.h"
#include "../geometry/geometry_pointer_struct.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/platform/settings_backend.h"

namespace manager {

void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

namespace lying_still {

// A link's read-back rounding: the place it was made from less the place it reads back, on x and z.
struct Link {
    std::uint32_t cc = 0;  // the character class (host address), 0 for a free slot
    ::manager::GeometryPointer geo{};
    float back[2] = {};
};

inline Link (&links())[4] {
    static Link s[4];
    return s;
}

inline Link* linkOf(const ::manager::CharacterClass* cc) {
    const std::uint32_t key = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc));
    for (Link& l : links())
        if (l.cc == key)
            return &l;
    return nullptr;
}

inline bool lying(const ::manager::CharacterClass* cc) {
    static std::uint32_t faint = 0, death = 0, battleEnd = 0;
    if (faint == 0 || death == 0 || battleEnd == 0) {
        const std::uint32_t f = ::kernel::xff_import::resolveImport("ControlMode_PLAYER_FAINT");
        const std::uint32_t d = ::kernel::xff_import::resolveImport("ControlMode_PLAYER_DEATH");
        const std::uint32_t b = ::kernel::xff_import::resolveImport("ControlMode_PLAYER_BATTLE_END");
        faint = f != 0 ? ::kernel::xff_import::rd32(f) : 0u;
        death = d != 0 ? ::kernel::xff_import::rd32(d) : 0u;
        battleEnd = b != 0 ? ::kernel::xff_import::rd32(b) : 0u;
    }
    const std::uint32_t mode = cc->controlMode;
    return mode != 0 && (mode == faint || mode == death || mode == battleEnd);
}

inline bool active(const ::manager::CharacterClass* cc) {
    return ::kernel::platform::lyingStillOn() && cc->characterType == ::manager::kCharacterTypePlayer && lying(cc);
}

// A probe is vertical when its end has its start's x and z to the bit: the exact hit then has them too.
inline bool vertical(const float* start, const float* end) {
    return std::memcmp(&start[0], &end[0], 4) == 0 && std::memcmp(&start[2], &end[2], 4) == 0;
}

// |d| is at most n ulps of at.
inline bool within(float d, float at, int n) {
    const float ulp = std::ldexp(1.0f, std::ilogb(at == 0.0f ? 1.0f : at) - 23);
    return std::fabs(d) <= static_cast<float>(n) * ulp;
}

// After ParentLayoutObj links him to the parent probe's hit: measure the link's read-back rounding.
inline void linked(::manager::CharacterClass* cc, const float* from, const float* end) {
    Link* l = linkOf(cc);
    if (!active(cc) || !vertical(from, end)) {
        if (l != nullptr)
            l->cc = 0;
        return;
    }
    if (l == nullptr) {
        for (Link& s : links())
            if (s.cc == 0) {
                l = &s;
                break;
            }
        if (l == nullptr)
            return;
    }
    alignas(16) float back[4];
    GetGeometryPointerPosition(back, &cc->layout.geometryPointer);
    l->cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cc));
    std::memcpy(&l->geo, &cc->layout.geometryPointer, sizeof l->geo);
    l->back[0] = from[0] - back[0];
    l->back[1] = from[2] - back[2];
    if (!within(l->back[0], from[0], 16) || !within(l->back[1], from[2], 16))
        l->cc = 0;
}

// The pass's place once the wall slide has run (pos is nextPos, or the slide's result): x and z from the lift probe's
// start, given back the read-back rounding of the link this pass started from, plus the slide's move off nextPos when
// it is more than the slide's own rounding (2 ulps).
inline void place(::manager::CharacterClass* cc, float* pos, const float* next, const float* probeStart,
                  const float* probeEnd) {
    if (!active(cc) || cc->layout.hasGeometryPointer == 0 || !vertical(probeStart, probeEnd))
        return;
    float x = probeStart[0], z = probeStart[2];
    const Link* l = linkOf(cc);
    if (l != nullptr && std::memcmp(&l->geo, &cc->layout.geometryPointer, sizeof l->geo) == 0) {
        x += l->back[0];
        z += l->back[1];
    }
    const float pushX = pos[0] - next[0], pushZ = pos[2] - next[2];
    if (!within(pushX, next[0], 2) || !within(pushZ, next[2], 2)) {
        x += pushX;
        z += pushZ;
    }
    pos[0] = x;
    pos[2] = z;
}

// After xz's slide collision: x and z go back to `free` (the place without the collision) when the push is a ground's, no
// more sideways than up. The push of a wall or a colossus is mostly sideways and stays.
inline void holdOnSlope(const ::manager::CharacterClass* cc, float* pos, const float* free) {
    if (!active(cc) || cc->layout.hasGeometryPointer == 0)
        return;
    const float dx = pos[0] - free[0], dy = pos[1] - free[1], dz = pos[2] - free[2];
    if (dy < 0.0f || dx * dx + dz * dz > dy * dy)
        return;
    pos[0] = free[0];
    pos[2] = free[2];
}

}  // namespace lying_still
}  // namespace manager
