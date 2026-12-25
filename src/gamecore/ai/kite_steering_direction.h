#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector / ::YUnitVector
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace kernel {
inline std::int32_t isysGetThisSubThread();  // 0x4001C5D8
inline void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b,
                                                      const float* fallbackAxis);  // 0x4000FEC8
}
namespace gamecore {
inline std::int32_t Kite_CmpPathPoint(const std::int32_t* a, const std::int32_t* b);                     // 0x4019BE28
inline float AI_GetInterRatio(float value, float rangeMin, float rangeMax, float outMin, float outMax);  // 0x4018BB38
}

// Exact port of computeKiteSteeringDirection (RETAIL GAMECORE 0x401A28B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40193368 -- kite work and init data offsets
// UPGRADED: mods -- computeKiteSteeringDirection is hookable
// Returns the signed steering ratio toward the leader (a0 = work, f12 = the ratio limit).
inline float computeKiteSteeringDirection(float ratioLimit, ::gamecore::KiteWork* kiteWork) {
    AOM_MOD_HOOK(computeKiteSteeringDirection, ratioLimit, kiteWork);
    using namespace vu0;
    ::gamecore::KiteWork* const kite = kiteWork;
    // quat_matrix_mul below is the quaternion->matrix block times vf8 (0x40193544..0x401935B4).

    if (kite->isLeader != 0 || kite->playerParented != 0 || kite->leaderObj == 0 ||
        static_cast<const std::int32_t>(kite->leaderWork.addr) == 0)
        return 0.0f;

    ::manager::LayoutClass* const selfLayout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    ::manager::LayoutClass* const leaderLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kite->leaderObj)));
    const std::uint8_t* const curPathPos = reinterpret_cast<const std::uint8_t*>(&kite->curPathPoint);
    float dist;
    std::int32_t sign;
    if (::gamecore::Kite_CmpPathPoint(
            reinterpret_cast<const std::int32_t*>(curPathPos),
            reinterpret_cast<const std::int32_t*>(
                &::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                     static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->leaderWork.addr)))
                     ->nextPathPoint)) != 0) {
        dist = vsqrt(dot3(vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(selfLayout->posPtr.addr)),
                               load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(leaderLayout->posPtr.addr))),
                          vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(selfLayout->posPtr.addr)),
                               load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(leaderLayout->posPtr.addr)))));
        sign = -1;
    } else if (::gamecore::Kite_CmpPathPoint(
                   reinterpret_cast<const std::int32_t*>(curPathPos),
                   reinterpret_cast<const std::int32_t*>(
                       &::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                            static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->leaderWork.addr)))
                            ->prevPathPoint)) != 0) {
        dist = vsqrt(dot3(vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(selfLayout->posPtr.addr)),
                               load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(leaderLayout->posPtr.addr))),
                          vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(selfLayout->posPtr.addr)),
                               load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(leaderLayout->posPtr.addr)))));
        sign = 1;
    } else {
        // the two positions in the frame of the +0x680 -> +0x600 hop.
        const vec4f hop = load(kite->prevPathPoint.pos);
        vec4f hopDir = vsub(load(curPathPos), hop);
        if (vsqrt(dot3(hopDir, hopDir)) == 0.0f)
            return 0.0f;
        const vec4f selfFromHop =
            vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(selfLayout->posPtr.addr)), hop);
        const vec4f leaderFromHop =
            vsub(load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(leaderLayout->posPtr.addr)), hop);
        const float q = vrsqrt(1.0f, (hopDir.x * hopDir.x + hopDir.y * hopDir.y) + hopDir.z * hopDir.z);
        hopDir = {hopDir.x * q, hopDir.y * q, hopDir.z * q, hopDir.w};
        alignas(16) float a[4] = {hopDir.x, hopDir.y, hopDir.z, hopDir.w};
        alignas(16) float diffQuat[4];
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, ::ZUnitVector, a, ::YUnitVector);
        const vec4f r1 = quat_matrix_mul(load(diffQuat), selfFromHop);
        const vec4f r2 = quat_matrix_mul(load(diffQuat), leaderFromHop);
        dist = r2.z - r1.z;
        sign = (dist < 0.0f) ? -1 : 1;
    }

    const float scale = ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
                            static_cast<std::uint32_t>(static_cast<const std::int32_t>(kite->editWorkInitData.addr)))
                            ->groupArea;
    if (dist < 0.0f)
        dist = -dist;
    float ratio = ::gamecore::AI_GetInterRatio(dist, scale, scale + scale, 0.0f, ratioLimit);
    if (ratioLimit < ratio)
        ratio = ratioLimit;
    if (ratio < 0.0f)
        ratio = 0.0f;
    return ratio * static_cast<float>(sign);
}
