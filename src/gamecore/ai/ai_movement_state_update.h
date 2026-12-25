#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../kernel/math/ios_math.h"            // iosGetACosfExact / iosGetASinfExact
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

extern "C" float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime);  // 0x4018B968

namespace gamecore {

inline void AI_GetVelocity3XYZ(float time, float* out, const float* accelA, const float* accelB, const float* accelC,
                               const float* vel0);  // 0x4018B780
inline void AI_GetPosition3XYZ(float time, float* out, const float* accelA, const float* accelB, const float* accelC,
                               const float* pos0, const float* vel);              // 0x4018B888
inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level);      // 0x4018BF70
inline std::int32_t AI_UpdateVelocity(float target, float rate, float* current);  // 0x4018AFA8

// Exact port of aiMovementStateUpdate (RETAIL GAMECORE 0x401A4228)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40195220 -- kite work offsets
// UPGRADED: mods -- aiMovementStateUpdate is hookable
// a0 is the animal work block; the caller passes its 32-bit PS2 address.
inline void aiMovementStateUpdate(int kiteWorkAddr) {
    AOM_MOD_HOOK(aiMovementStateUpdate, kiteWorkAddr);
    ::gamecore::KiteWork* const kiteWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::KiteWork>(static_cast<std::uint32_t>(kiteWorkAddr));
    using namespace vu0;
    ::gamecore::KiteWork* const kite = kiteWork;

    ::manager::LayoutClass* const lay = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    const float t = kite->moveStateTime;
    alignas(16) float curveVel[4];
    alignas(16) float curvePos[4];
    ::gamecore::AI_GetVelocity3XYZ(t, curveVel, &kite->splineAccelA[0], &kite->splineAccelB[0], &kite->splineAccelC[0],
                                   &kite->splineVel0[0]);
    ::gamecore::AI_GetPosition3XYZ(t, curvePos, &kite->splineAccelA[0], &kite->splineAccelB[0], &kite->splineAccelC[0],
                                   &kite->splinePos0[0], &kite->splineVel0[0]);
    curvePos[3] = 1.0f;
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(lay->posPtr.addr), curvePos, 16);

    // the flattened (y = 0) heading against +0x240.
    alignas(16) float headingXZ[4];
    vec4f flat = load(curveVel);
    flat.y = 0.0f;
    store(headingXZ, vmove_xyz(flat, vmulq(flat, vrsqrt(VF00.w, dot3(flat, flat)))));
    const vec4f dirLev = load(kite->forwardFlat);
    const float dot = (headingXZ[0] * dirLev.x + headingXZ[1] * dirLev.y) + headingXZ[2] * dirLev.z;
    const float angle = ::kernel::iosGetACosfExact(dot);
    const int side = ::gamecore::AI_GetSideSignalFromDirLev(&kite->forwardFlat[0], headingXZ);
    kite->facingDot = dot;
    // 0x40490FDA = pi, 0x3DCCCCCC, 0x438D5F25 = 282.74332.
    const float rot = ::AI_GetRotVelocity((kite->turnRate * 90.0f * 3.14159250f) / 180.0f,
                                          angle * static_cast<float>(side), 1.0f, 0.099999994f);
    kite->turnRate = (rot * 180.0f) / 282.74332f;

    // pitch of the unflattened velocity.
    alignas(16) float velDir[4];
    {
        const vec4f v = load(curveVel);
        store(velDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    const float pitch = ::kernel::iosGetASinfExact(velDir[1]);
    ::gamecore::AI_UpdateVelocity(pitch, 1.0f, &kite->pitch);
    ::gamecore::AI_UpdateVelocity(pitch, 1.0f, &kite->smoothedPitch);

    std::memcpy(kite->splineVel, curveVel, 16);
    std::memcpy(kite->velocity, ::ZeroVector, 16);
    alignas(16) float vec730Dir[4];
    {
        const vec4f v = load(kite->splineVel);
        store(vec730Dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    kite->pitch = ::kernel::iosGetASinfExact(vec730Dir[1]);
    kite->motionSpeedRatio = 1.0f;
    kite->leanSpeedRatio = 1.0f;
    reinterpret_cast<std::uint32_t&>(kite->paceSpeedRatio) = 0;
}

}  // namespace gamecore
