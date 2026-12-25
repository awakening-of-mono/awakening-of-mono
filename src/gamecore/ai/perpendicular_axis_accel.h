#pragma once
#include "entity_judge_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

extern "C" {
extern const float ZeroVector[4];   // preview 0x40033030 -- reloc name 'ZeroVector' decodes
                                    // +0x10 stale as 0x40033040 (see kernel/math/ios_math_constants.h)
extern const float YUnitVector[4];  // preview 0x40033050 -- reloc decodes stale as 0x40033060
extern const float ZUnitVector[4];  // preview 0x40033060 -- reloc decodes stale as 0x40033070
extern const float XUnitVector[4];  // preview 0x40033040 -- reloc decodes stale as 0x40033050
}

namespace kernel {
void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b, const float* fallbackAxis);
// KERNEL math helpers, real defs kernel/math/ios_math.h.
float iosGetRandom();
float iosGetSinf(float rad);
float iosGetCosf(float rad);
void iosAbsVector(float* out, const float* in);
float iosGetACosfExact(float val);
}

namespace gamecore {
float AI_GetTimeOfCurrMotion(float scale, uintptr_t charClass);
void SCRSetCharaMotionPlaySpeedRatioDirect(void* obj, float speedRatio);
// AI_GetAccelB / AI_GetAccelA -- GAMECORE 0x4018B150 / 0x4018B1A8 (R_MIPS_26 sym.sect=1,
// truetarget in the dump), real defs ai/ai_util/kinematics.h
// :32 and :62.  The two take their last two floats in the OPPOSITE order.
float AI_GetAccelB(float currentPos, float targetPos, float velocity, float time);
float AI_GetAccelA(float currentPos, float targetPos, float time, float velocity);
}

namespace gamecore {

// Exact port of computePerpendicularAxis (PREVIEW GAMECORE 0x4018D180)
// Name invented: not in the binary
// UPGRADED: mods -- computePerpendicularAxis is hookable
//   Computes perpendicular axis to two direction vectors with special case handling for
//   near-parallel vectors. Uses dot product test, cross product, and basis vector lookup.
//   Outputs rotation angles computed from the perpendicular axis.
inline void computePerpendicularAxis(::gamecore::BatWork* obj, const uint8_t* input_vec, float angle_param) {
    AOM_MOD_HOOK(computePerpendicularAxis, obj, input_vec, angle_param);
    using namespace vu0;

    uint8_t* vec_160 = reinterpret_cast<uint8_t*>(&obj->upAxis[0]);    // s1 = s0 + 352
    uint8_t* out_250 = reinterpret_cast<uint8_t*>(&obj->turnAxis[0]);  // base for output vector

    // Compute dot product: vf5 · vf6
    vec4f vf5 = load(input_vec);  // lqc2 vf5, 0(s2)
    vec4f vf6 = load(vec_160);    // lqc2 vf6, 0(s1)
    vec4f vf7;

    // vmul.xyz vf6, vf5, vf6 → multiply xyz components
    vec4f vf6_mul = vmul(vf6, vf5);  // vmul.xyz vf6, vf5, vf6

    // Sum components to get dot product (vaddabc.x.x + vmaddabc.x.y + vmaddbc.x.z)
    float dot = vf6_mul.x + vf6_mul.y + vf6_mul.z;

    constexpr float pos_thresh = 0.99f;   // 0x3F7D70A3
    constexpr float neg_thresh = -0.99f;  // 0xBF7D70A3

    // Branch 1: dot >= pos_thresh (vectors nearly parallel)
    if (dot >= pos_thresh) {                              // c.ole.s f0, f12 ; bc1f
        reinterpret_cast<uint32_t&>(obj->turnAngle) = 0;  // sw zero, 608(s0)
    } else {
        if (dot > neg_thresh) {
            // 0x4018d2c8 R_MIPS_26 -> 'iosGetACosfExact' (KERNEL 0x400113B0). f12 still holds the
            // dot product from 0x4018d1cc `mtc1 v0,f12`; the delay slot at 0x4018d2cc is a nop, so
            // the argument is dot.
            float angle_val = ::kernel::iosGetACosfExact(dot);
            obj->turnAngle = angle_val;

            // Reload and compute cross product
            vf5 = load(input_vec);   // lqc2 vf5, 0(s2)
            vf6 = load(vec_160);     // lqc2 vf6, 0(s1)
            vf7 = cross3(vf5, vf6);  // vopmula + vopmsub
            vf7.w = 0.0f;            // vsub.w vf7, vf7, vf7
            store(out_250, vf7);     // sqc2 vf7, 0(a0)
        } else {
            // Branch 3: anti-parallel (dot <= neg_thresh) -- rotate by pi about a fixed axis
            {
                float stack[4];
                // 0x4018d208 R_MIPS_26 -> 'iosAbsVector' (KERNEL 0x400118A8); a0=sp, a1=s1.
                ::kernel::iosAbsVector(stack, reinterpret_cast<const float*>(vec_160));

                constexpr float pi = 0x1.921fb40000000p+1;  // lui/ori 0x40490fda
                obj->turnAngle = pi;

                // Find max component index
                float absX = stack[0];
                float absY = stack[1];
                float absZ = stack[2];
                int axis_idx;

                if (absY < absX) {  // c.olt.s f2, f1 (branch if f2<f1)
                    axis_idx = (absZ < absX) ? 0 : 2;
                } else {
                    axis_idx = (absZ < absY) ? 1 : 2;
                }

                const float* const basis[3] = {YUnitVector, ZUnitVector, XUnitVector};
                store(out_250, load(basis[axis_idx]));  // lq v0,0(v1) ; sq v0, 592(s0)
            }
        }
    }
    // Normalize result vector
    vf5 = load(out_250);   // lqc2 vf5, 0(a0)
    vf7 = vmul(vf5, vf5);  // vmul.xyz vf7, vf5, vf5
    // Dot accumulate into .w: vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z
    float len_sq = vf7.x + vf7.y + vf7.z;

    const float q = vrsqrt(VF00.w, len_sq);
    store(out_250, vec4f{detail_vu0::vuMul(vf5.x, q), detail_vu0::vuMul(vf5.y, q), detail_vu0::vuMul(vf5.z, q), vf5.w});

    // Angle calculations
    float angle_260 = obj->turnAngle;
    float result1 = AI_GetAccelB(0.0f, 0.0f, angle_260, angle_param);
    obj->turnAccelB = result1;

    float result2 = AI_GetAccelA(0.0f, 0.0f, angle_param, result1);
    obj->turnAccelA = result2;
}

// Exact port of AI_UpdateWanderScatterState (RETAIL GAMECORE 0x4019B308)
// Name invented: not in the binary
// UPGRADED: mods -- AI_UpdateWanderScatterState is hookable
inline void AI_UpdateWanderScatterState(::gamecore::BatWork* bat) {
    AOM_MOD_HOOK(AI_UpdateWanderScatterState, bat);
    using namespace vu0;

    const uint32_t thisObj0 = static_cast<uint32_t>(::kernel::isysGetThisSubThread());

    const int32_t stateA = bat->prevState;
    const int32_t dispatchIndex = bat->state;
    if (stateA == dispatchIndex)
        return;

    reinterpret_cast<uint32_t&>(bat->stateTime) = 0;
    reinterpret_cast<uint32_t&>(bat->turnRate) = 0;
    if (static_cast<uint32_t>(dispatchIndex) >= 7u)
        return;

    switch (dispatchIndex) {
    case kBatStateRest: {
        bat->stateDuration = 3.0f;  // 0x40400000
        std::memcpy(bat->velocity, ZeroVector, 16);
        break;
    }
    case kBatStateDrop: {
        uint8_t* const charClass = reinterpret_cast<uint8_t*>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisObj0))));
        const float motionTime = AI_GetTimeOfCurrMotion(1.0f, reinterpret_cast<std::uintptr_t>(charClass));
        bat->stateDuration = motionTime * 0.9f;  // 0x3f666666

        std::memcpy(bat->prevWanderTarget, bat->wanderTarget, 16);  // back up the current point
        std::memcpy(bat->velocity, ZeroVector, 16);

        const uint32_t freshObj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(freshObj)));

        alignas(16) float quatBuf[4];
        ::kernel::GetDifferencialQuaternionWithNoRegularize(quatBuf, ZUnitVector, &bat->aiParamA0.dir[0], YUnitVector);
        quatBuf[0] = -quatBuf[0];
        quatBuf[1] = -quatBuf[1];
        quatBuf[2] = -quatBuf[2];  // .w untouched

        const float r1 = ::kernel::iosGetRandom();
        const ::gamecore::BatEditWorkInitData* p20 = bat->editWorkInitData.get();
        const float radiusScale = p20->flySubPointRadius;
        const float r2 = ::kernel::iosGetRandom();
        const float radius = r1 * radiusScale;
        const float angle = (r2 * 3.141592502593994f) + (r2 * 3.141592502593994f);  // 0x40490fda
        const float s = ::kernel::iosGetSinf(angle);
        const float c = ::kernel::iosGetCosf(angle);
        bat->wanderTarget[0] = radius * s;
        bat->wanderTarget[1] = radius * c;
        float z = bat->editWorkInitData->flySubPointDist;
        const float thresh = bat->aiParamA0.dist;
        if (thresh < z)
            z = thresh;
        bat->wanderTarget[2] = z;
        bat->wanderTarget[3] = 1.0f;

        store(bat->wanderTarget, quat_matrix_mul(load(quatBuf), load(bat->wanderTarget)));
        store(bat->wanderTarget,
              vadd_xyz(load(::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr)), load(bat->wanderTarget)));
        reinterpret_cast<uint32_t&>(bat->wanderTargetTime) = 0;
        break;
    }
    case kBatStateTurnUp: {
        bat->leftFlock = 1;
        bat->stateDuration = 1.0f;

        computePerpendicularAxis(bat, reinterpret_cast<const uint8_t*>(YUnitVector), 1.0f);

        std::memcpy(bat->prevWanderTarget, bat->wanderTarget, 16);  // back up the current point

        const uint32_t freshObj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(freshObj)));

        alignas(16) float quatBuf[4];
        ::kernel::GetDifferencialQuaternionWithNoRegularize(quatBuf, ZUnitVector, &bat->aiParamA0.dir[0], YUnitVector);
        quatBuf[0] = -quatBuf[0];
        quatBuf[1] = -quatBuf[1];
        quatBuf[2] = -quatBuf[2];

        const float r1 = ::kernel::iosGetRandom();
        const ::gamecore::BatEditWorkInitData* p20 = bat->editWorkInitData.get();
        const float radiusScale = p20->flySubPointRadius;
        const float r2 = ::kernel::iosGetRandom();
        const float radius = r1 * radiusScale;
        const float angle = (r2 * 3.141592502593994f) + (r2 * 3.141592502593994f);  // 0x40490fda
        const float s = ::kernel::iosGetSinf(angle);
        const float c = ::kernel::iosGetCosf(angle);
        bat->wanderTarget[0] = radius * s;
        bat->wanderTarget[1] = radius * c;
        float z = bat->editWorkInitData->flySubPointDist;
        const float thresh = bat->aiParamA0.dist;
        if (thresh < z)
            z = thresh;
        bat->wanderTarget[2] = z;
        bat->wanderTarget[3] = 1.0f;

        store(bat->wanderTarget, quat_matrix_mul(load(quatBuf), load(bat->wanderTarget)));
        store(bat->wanderTarget,
              vadd_xyz(load(::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr)), load(bat->wanderTarget)));
        reinterpret_cast<uint32_t&>(bat->wanderTargetTime) = 0;
        break;
    }
    case kBatStateFly: {
        bat->stateDuration = 5.0f;  // 0x40a00000
        break;
    }
    case kBatStateLand: {
        bat->stateDuration = 1.0f;
        computePerpendicularAxis(bat, reinterpret_cast<uint8_t*>(&bat->playerGroundPlane[0]), 1.0f);
        break;
    }
    case kBatStateDamage: {
        SCRSetCharaMotionPlaySpeedRatioDirect(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(thisObj0)),
                                              1.0f);
        ::manager::setCharacterObjCollisionProcFlag(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(thisObj0)), 1);
        break;
    }
    case kBatStateDead: {
        ::manager::setCharacterObjCollisionProcFlag(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(thisObj0)), 0);
        break;
    }
    default:
        break;
    }
}

}  // namespace gamecore
