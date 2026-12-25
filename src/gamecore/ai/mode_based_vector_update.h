#pragma once
#include "entity_judge_decls.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "ai_util/animal_work_struct.h"

// Exact port of dispatchModeBasedVectorUpdate (RETAIL GAMECORE 0x4019BCF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018DD50 -- bat work tail moved into the 0x5A0 layout
// UPGRADED: mods -- dispatchModeBasedVectorUpdate is hookable
inline void dispatchModeBasedVectorUpdate(::gamecore::BatWork* obj) {
    AOM_MOD_HOOK(dispatchModeBasedVectorUpdate, obj);
    using namespace vu0;

    uint32_t prev_mode = static_cast<uint32_t>(obj->prevMode);
    uint32_t mode = static_cast<uint32_t>(obj->mode);

    if (prev_mode == mode) {
        return;
    }

    // Mode changed - set flags
    obj->hasPathPoint = 1;
    reinterpret_cast<uint32_t&>(obj->modeTimer) = 0;
    reinterpret_cast<uint32_t&>(obj->wanderRerollTimer) = 0;

    if (mode >= 9) {
        return;
    }

    // Jump table 0x40232010: 1 -> bd40, 2/3/7 -> bd80, 4/5 -> bda0, 6 -> bdc8, 8 -> bdd8.
    switch (mode) {
    case ::gamecore::kBatModeRest: {
        float delta = ::kernel::iosGetRandom();
        // bytes wide, silently absorbing obj+36 as the pointer's high word.
        ::gamecore::BatEditWorkInitData* base_obj = obj->editWorkInitData.get();
        float accel = base_obj->restEventTimeRand;
        float current = base_obj->restEventTimeBase;
        float result = current + (accel * delta);
        obj->modeDuration = result;

        vec4f zero = load(::ZeroVector);
        store(obj->wanderOffset, zero);
        obj->playerNearPoint = 0;
        obj->playerNearPointLatch = 0;
        break;
    }

    case ::gamecore::kBatModeWaitAmbush:
    case ::gamecore::kBatModeWaitAttack:
    case ::gamecore::kBatModeWaitDefault: {
        vec4f zero = load(::ZeroVector);
        store(obj->wanderOffset, zero);
        obj->playerNearPoint = 0;
        obj->playerNearPointLatch = 0;
        break;
    }

    case ::gamecore::kBatModeFlyEvent:
    case ::gamecore::kBatModeFlyAmbush: {
        reinterpret_cast<uint32_t&>(obj->wanderRerollPeriod) = 0;
        float delta = ::kernel::iosGetRandom();
        ::gamecore::BatEditWorkInitData* base_obj = obj->editWorkInitData.get();
        float accel = base_obj->flyEventTimeRand;
        float current = base_obj->flyEventTimeBase;
        float result = current + (accel * delta);
        obj->modeDuration = result;
        break;
    }

    case ::gamecore::kBatModeAttack: {
        obj->playerNearPointLatch = 0;
        reinterpret_cast<uint32_t&>(obj->modeDuration) = 0;
        obj->playerNearPoint = 0;
        break;
    }

    case ::gamecore::kBatModeSelectNext: {
        reinterpret_cast<uint32_t&>(obj->modeDuration) = 0;

        uint32_t flag1 = static_cast<uint32_t>(obj->isLeader);
        uint32_t flag2 = static_cast<uint32_t>(obj->flockRole);

        if (flag1 != 0 || flag2 == 2) {
            // Early exit: just load constant
            vec4f zero = load(::ZeroVector);
            store(obj->wanderOffset, zero);
        } else {
            // Full VU0 path: generate normalized random direction
            ::gamecore::BatEditWorkInitData* base_obj = obj->editWorkInitData.get();
            float radius = base_obj->groupArea;

            // Generate 4 random values and store directly to obj+0x4D0
            // (Matching PS2: call random in delay slot, store result in next delay slot)
            float r0 = ::kernel::iosGetRandom();
            float r1 = ::kernel::iosGetRandom();
            float r2 = ::kernel::iosGetRandom();
            float r3 = ::kernel::iosGetRandom();

            // Build vec4 from random values
            vec4f random_vec = {r0, r1, r2, r3};
            store(obj->wanderOffset, random_vec);

            // VU0: load, multiply by 2.0f, store
            vec4f v = load(obj->wanderOffset);
            v = vmulbc_x(v, vec4f{2.0f, 0.0f, 0.0f, 0.0f});
            store(obj->wanderOffset, v);

            // VU0: load, subtract offset (vsub.xyz - preserves w), store
            v = load(obj->wanderOffset);
            vec4f offset = load(::All1Vector);
            v.x -= offset.x;
            v.y -= offset.y;
            v.z -= offset.z;
            store(obj->wanderOffset, v);

            // VU0: load, normalize xyz, store
            v = load(obj->wanderOffset);
            const float len2 =
                detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuMul(1.0f, detail_vu0::vuMul(v.x, v.x)), 1.0f,
                                                      detail_vu0::vuMul(v.y, v.y)),
                                   1.0f, detail_vu0::vuMul(v.z, v.z));
            const float q = vrsqrt(VF00.w, len2);
            v = {detail_vu0::vuMul(v.x, q), detail_vu0::vuMul(v.y, q), detail_vu0::vuMul(v.z, q), v.w};
            store(obj->wanderOffset, v);

            // VU0: load, multiply by radius, store
            v = load(obj->wanderOffset);
            v = vmulbc_x(v, vec4f{radius, 0.0f, 0.0f, 0.0f});
            store(obj->wanderOffset, v);
        }
        break;
    }

    default:
        // Mode 0 or unhandled - no-op
        break;
    }
}
