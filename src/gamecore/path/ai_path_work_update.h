#pragma once

#include <cstdint>

#include "../../manager/animation/animation.h"   // manager::GetLayoutClass
#include "../../kernel/thread/thread_backend.h"  // kernel::isysGetThisSubThread()
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"

namespace gamecore {

extern void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr);  // GAMECORE 0x401d5b20

// Exact port of AI_UpdateLeaderPathWork (RETAIL GAMECORE 0x401AC648)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019BE70 -- the user path work is a pointer that may be null
// UPGRADED: mods -- AI_UpdateLeaderPathWork is hookable
extern "C" inline void AI_UpdateLeaderPathWork(std::uint8_t* userPathWork, std::uint8_t* kiteWorkRaw) {
    AOM_MOD_HOOK(AI_UpdateLeaderPathWork, userPathWork, kiteWorkRaw);
    ::gamecore::KitePathWork* const kiteWork = reinterpret_cast<::gamecore::KitePathWork*>(kiteWorkRaw);
    KitePathWork* const pw = kiteWork;
    if (userPathWork != nullptr && pw->userPathId >= 0) {
        updateUserPathWork(static_cast<std::uint32_t>(pw->childObj), reinterpret_cast<std::uintptr_t>(userPathWork));
        return;
    }

    const float* const termA = pw->leaderPoints[0].pos;
    const float* const termB = pw->leaderOfs;
    float centre[4];
    centre[0] = termA[0] + termB[0];
    centre[1] = termA[1] + termB[1];
    centre[2] = termA[2] + termB[2];
    centre[3] = termA[3];

    const float radius = pw->leaderRadius;
    const float radiusSq = radius * radius;
    const float height = pw->leaderHeight;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(pw->leaderObj)));

    bool inRange = false;
    if (layout != 0) {
        const float halfHeight = height * 0.5f;
        const float* const probe =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr));
        const float probeY = probe[1];
        if (!(probeY < centre[1] - halfHeight) && !(centre[1] + halfHeight < probeY)) {
            const float dx = probe[0] - centre[0];
            const float dz = probe[2] - centre[2];
            const float distSqXZ = dx * dx + dz * dz;
            inRange = !(radiusSq < distSqXZ);
        }
    }
    pw->leaderArrived = inRange;
}

// Exact port of AI_UpdateChildPathWork (PREVIEW GAMECORE 0x4019BF60)
// UPGRADED: mods -- AI_UpdateChildPathWork is hookable
extern "C" inline void AI_UpdateChildPathWork(std::uint8_t* kiteWorkRaw) {
    AOM_MOD_HOOK(AI_UpdateChildPathWork, kiteWorkRaw);
    ::gamecore::KitePathWork* const kiteWork = reinterpret_cast<::gamecore::KitePathWork*>(kiteWorkRaw);
    KitePathWork* const pw = kiteWork;

    (void)::kernel::isysGetThisSubThread();  // 0x4019bf74, v0 dead
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(  // 0x4019bf7c
            pw->childObj)));  // delay slot: s0 = *(s1+0xF0)

    // 0x4019bf84..0x4019bf98: radius^2 in f4, half-height source in f1.
    const float radius = pw->childRadius;
    const float radiusSq = radius * radius;
    const float height = pw->childHeight;

    // 0x4019bf88..0x4019bfa8: lq 16(s1) -> sq 0(sp) -> lqc2 vf5,0(sp),
    //   lqc2 vf6,0(a0) with a0 = s1+208, vadd.xyzw vf7,vf5,vf6.
    // Full xyzw here (the leader's is xyz), but only x/y/z are ever read back.
    const float* const termA = pw->childPoints[0].pos;
    const float* const termB = pw->childOfs;
    float centre[4];
    centre[0] = termA[0] + termB[0];
    centre[1] = termA[1] + termB[1];
    centre[2] = termA[2] + termB[2];
    centre[3] = termA[3] + termB[3];

    // 0x4019bfb4/0x4019bfb8: both flags cleared before the test.
    pw->childArrived = 0;
    pw->pointArrived = 0;

    const float halfHeight = height * 0.5f;  // lui at,0x3f00 -> 0.5f
    // +0x134 is a 4-byte PS2 pointer field (`lw`): the 8-byte host read carried +0x138.
    const float* const probe = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr));
    const float probeY = probe[1];

    // 0x4019bfd0..0x4019bfe4: `bc1t` (plain) then `bc1tl` (likely) -- both arms
    // just leave the two flags at 0, which the stores above already did.
    if (probeY < centre[1] - halfHeight) {
        return;
    }
    if (centre[1] + halfHeight < probeY) {
        return;
    }

    // 0x4019bfec..0x4019c008: identical XZ distance-squared reduction.
    const float dx = probe[0] - centre[0];
    const float dz = probe[2] - centre[2];
    const float distSqXZ = dx * dx + dz * dz;
    if (radiusSq < distSqXZ) {
        return;  // 0x4019c00c bc1t -> skip
    }
    pw->pointArrived = 1;  // 0x4019c014
    pw->childArrived = 1;  // 0x4019c018
}

// Exact port of AI_CheckPathPoint (PREVIEW GAMECORE 0x4019BD78)
// UPGRADED: mods -- AI_CheckPathPoint is hookable
inline std::int32_t AI_CheckPathPoint(std::int32_t objHandle, const std::uint8_t* point, float radius, float height) {
    AOM_MOD_HOOK(AI_CheckPathPoint, objHandle, point, radius, height);
    const float radiusSq = radius * radius;

    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (layout == 0) {
        return 0;
    }

    const float halfHeight = height * 0.5f;

    const float* const centre = reinterpret_cast<const float*>(point);
    const float centreY = centre[1];

    const float* const probe = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr));
    const float probeY = probe[1];  // 0x4019bdbc lwc1 f1,4(a1)

    // 0x4019bdc0..0x4019bdc8: sub.s f0,f2,f13 / c.olt.s f1,f0 / bc1t 0x4019be0c with
    // `daddu v0,zero,zero` in the (PLAIN) delay slot.
    if (probeY < centreY - halfHeight) {
        return 0;
    }
    // 0x4019bdd0..0x4019bdd8: add.s f0,f2,f13 / c.olt.s f0,f1 / bc1tl -- LIKELY, its
    // delay slot is only the s0 restore, and v0 is still 0 from 0x4019bdcc.
    if (centreY + halfHeight < probeY) {
        return 0;
    }

    const float dx = probe[0] - centre[0];
    const float dz = probe[2] - centre[2];
    const float distSqXZ = dx * dx + dz * dz;

    return (radiusSq < distSqXZ) ? 0 : 1;
}

}  // namespace gamecore
