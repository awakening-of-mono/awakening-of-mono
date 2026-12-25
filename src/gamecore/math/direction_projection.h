#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector / ::YUnitVectorInv
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"

namespace gamecore {

inline void AI_GetHitPosPerpendicular(float* outHit, const float* point, const float* lineStart, const float* lineEnd,
                                      intptr_t clamp);            // 0x4018BBC8
inline float AI_GetAreaDistScale2(float maxDist, float curDist);  // 0x4018BD80
inline int AI_CheckNormZero(const float* v);                      // 0x4018BE70

// Exact port of computeDirectionProjection (RETAIL GAMECORE 0x401A2EE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401939C8 -- kite work +0x29C/+0x240, init-data scale +0x0C
// UPGRADED: mods -- computeDirectionProjection is hookable
// The two axis operands are sect=0 DATA imports; the relocation names are YUnitVector and YUnitVectorInv.
inline void computeDirectionProjection(::gamecore::KiteWork* self, std::uint8_t* outDir, std::uint8_t* dataRaw,
                                       float inputScalar, std::int32_t axisSel) {
    AOM_MOD_HOOK(computeDirectionProjection, self, outDir, dataRaw, inputScalar, axisSel);
    ::gamecore::SmallAnimalAIParam* const data = reinterpret_cast<::gamecore::SmallAnimalAIParam*>(dataRaw);
    using namespace vu0;

    const std::int32_t thread = ::kernel::isysGetThisSubThread();
    const float distExcess = data->distXZ - inputScalar;
    vec4f moveDir = load(data->dirXZ);
    if (distExcess < 0.0f) {
        if (self->modeTimer < 3.0f) {
            // aim at the far side of the circle of radius inputScalar
            // about the target, then (the beq's delay slot) take +0x240 anyway.
            ::manager::LayoutClass* const lay =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));
            const float* const pos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(lay->posPtr.addr));
            alignas(16) float perpHit[4], selfPos[4], aheadPos[4], targetPos[4];
            std::memcpy(selfPos, pos, 16);
            store(aheadPos, vadd_xyz(load(pos), load(self->forwardFlat)));
            std::memcpy(targetPos, data->pos, 16);
            AI_GetHitPosPerpendicular(perpHit, targetPos, selfPos, aheadPos, 0);
            const vec4f h = vsub(load(perpHit), load(targetPos));
            const float d2 = (h.x * h.x + h.y * h.y) + h.z * h.z;
            // sqrt.s: the R5900 FPU returns the root of the magnitude for a negative operand.
            const float back = ::vu0::ps2_sqrt(std::fabs(inputScalar * inputScalar - d2));
            vec4f farPoint = vmulbc_x(load(self->forwardFlat), qmtc2(back));
            const vec4f a = load(perpHit);
            farPoint = {a.x + farPoint.x, a.y + farPoint.y, a.z + farPoint.z, a.w + farPoint.w};
            moveDir = vsub(load(data->pos), farPoint);
            moveDir.y = 0.0f;
            moveDir = vmove_xyz(moveDir, vmulq(moveDir, vrsqrt(VF00.w, dot3(moveDir, moveDir))));
            moveDir = load(self->forwardFlat);
        } else {
            moveDir = vmulbc_x(moveDir, qmtc2(-1.0f));
        }
    }

    const bool up = (distExcess < 0.0f) ? (-axisSel >= 0) : (axisSel >= 0);
    const vec4f axis = load(up ? ::YUnitVector : ::YUnitVectorInv);
    // vopmula/vopmsub: axis x dir, w cleared.
    const vec4f sideDir = {axis.y * moveDir.z - axis.z * moveDir.y, axis.z * moveDir.x - axis.x * moveDir.z,
                           axis.x * moveDir.y - axis.y * moveDir.x, 0.0f};

    const float* const p =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(self->editWorkInitData.addr));
    const float t = AI_GetAreaDistScale2(p[0x0C / 4], (distExcess < 0.0f) ? -distExcess : distExcess);
    // out = moveDir * t + sideDir * (1 - t), all four lanes.
    const float u = 1.0f - t;
    store(outDir, vec4f{moveDir.x * t + sideDir.x * u, moveDir.y * t + sideDir.y * u, moveDir.z * t + sideDir.z * u,
                        moveDir.w * t + sideDir.w * u});
    if (AI_CheckNormZero(reinterpret_cast<const float*>(outDir)) != 0) {
        store(outDir, vmove_xyz(load(outDir), vmulq(load(outDir), vrsqrt(VF00.w, dot3(load(outDir), load(outDir))))));
    } else {
        std::memcpy(outDir, self->forwardFlat, 16);
    }
}

}  // namespace gamecore
