#pragma once
#include "animal_ai_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

// Exact port of computeTargetDirectionScalar (PREVIEW GAMECORE 0x40199900)
// Name invented: not in the binary
// UPGRADED: mods -- computeTargetDirectionScalar is hookable
inline void computeTargetDirectionScalar(::gamecore::KiteMinoWork* work) {
    AOM_MOD_HOOK(computeTargetDirectionScalar, work);
    using namespace vu0;

    if (static_cast<uint32_t>(work->isLeader) != 0) {
        vec4f defaultVec = load(::ZeroVector);
        store(work->partnerAvoidOffset, defaultVec);
        return;
    }

    ::gamecore::KiteMinoEditWorkInitData* target = work->editWorkInitData.get();

    float distVal = target->partnerAvoidDist;
    float threshold = work->partnerAIParam.distXZ;

    if (distVal < threshold) {
        float remaining = threshold - distVal;
        if (remaining > 5.0f) {
            remaining = 5.0f;
        }

        float tA = target->leaderSpeedRatio;
        float tB = target->speedRatioMin;
        float tC = target->speedRatioMax;
        float tD = target->forwardRatioMin;
        float tE = target->forwardRatioMax;

        float inputY = work->forwardSpeedRatio;

        float lineX = tA - tB;
        float lineZ = tE - tD;
        float lineDenom = tC - tB;
        float intersectY = (lineX * lineZ) / lineDenom + tD;

        float resultVal;

        if (inputY <= intersectY) {
            float base = target->partnerAvoidScaleMin;
            float upper = target->partnerAvoidScaleMid;

            float f1_num = inputY - tD;
            float f0_range = upper - base;
            float f2_den = intersectY - tD;

            resultVal = (f1_num * f0_range) / f2_den + base;
        } else {
            float base = target->partnerAvoidScaleMid;
            float upper = target->partnerAvoidScaleMax;

            float f1_num = inputY - intersectY;
            float f0_range = upper - base;
            float f2_den = tE - intersectY;

            resultVal = (f1_num * f0_range) / f2_den + base;
        }

        if (resultVal < target->partnerAvoidScaleMin) {
            resultVal = target->partnerAvoidScaleMin;
        }
        if (resultVal > target->partnerAvoidScaleMax) {
            resultVal = target->partnerAvoidScaleMax;
        }

        work->partnerAvoidScale = resultVal;

        vec4f srcVec = load(work->partnerAIParam.dirXZ);
        srcVec.x *= remaining;
        srcVec.z *= remaining;
        store(work->partnerAvoidOffset, srcVec);

        vec4f dstVec = load(work->partnerAvoidOffset);
        dstVec.x *= resultVal;
        dstVec.z *= resultVal;
        store(work->partnerAvoidOffset, dstVec);

        float rateParam = work->partnerAIParam.dirXZDot;
        float facingRatio = rateParam + 1.0f;
        facingRatio = facingRatio * 0.25f;
        float turnWeight = 1.0f - facingRatio;
        turnWeight = turnWeight * remaining;
        turnWeight = turnWeight * 3.0f;
        float avoidTurn = turnWeight * resultVal;

        // 40199a74..ba8: the forward axis of the +0x28 object, flattened and normalised, then
        // turned into this kite's frame by the +0x2B0 quaternion.
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(work->partnerObj))));
        vec4f dir = quat_matrix_mul(
            load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->quatPtr.addr))),
            load(::ZUnitVector));
        dir.y = 0.0f;  // 40199b04 sw zero,4(sp)
        {
            using detail_vu0::vuMadd;
            using detail_vu0::vuMul;
            const float len2 =
                vuMadd(vuMadd(vuMul(1.0f, vuMul(dir.x, dir.x)), 1.0f, vuMul(dir.y, dir.y)), 1.0f, vuMul(dir.z, dir.z));
            const float q = vrsqrt(VF00.w, len2);
            dir = {vuMul(dir.x, q), vuMul(dir.y, q), vuMul(dir.z, q), dir.w};
        }
        dir = quat_matrix_mul(load(work->invQuat), dir);

        float side = 1.0f - (dir.z + 1.0f) * 0.5f;
        if (0.0f < dir.x) {
            side = -side;
        }
        work->partnerAvoidTurn = side * avoidTurn;
    } else {
        // 40199bf0..c34: ease +0x2C0 and +0x300..+0x308 back to zero.
        ::gamecore::AI_UpdateVelocity(0.0f, 0.5f, &work->partnerAvoidTurn);
        ::gamecore::AI_UpdateVelocity(0.0f, 0.5f, &work->partnerAvoidOffset[0]);
        ::gamecore::AI_UpdateVelocity(0.0f, 0.5f, &work->partnerAvoidOffset[1]);
        ::gamecore::AI_UpdateVelocity(0.0f, 0.5f, &work->partnerAvoidOffset[2]);
    }
}
