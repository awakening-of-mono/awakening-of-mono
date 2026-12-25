#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetSinCosf (0x40010DD8)
#include "../ai/ai_util.h"
#include "../effects/discharge_work_struct.h"

namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}
namespace gamecore {
inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level);  // ai/ai_util/ai_geometry_queries.h
inline void spawnFallenEffectParticles(uint8_t* particle);                    // effects/arrow_water_main.h
}

// Exact port of updateRandomVectorJitter (RETAIL GAMECORE 0x40151760)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014CB28 -- particle fields -0x10, system fields +0x40
// UPGRADED: mods -- updateRandomVectorJitter is hookable
inline void updateRandomVectorJitter(int32_t* particleWords) {
    AOM_MOD_HOOK(updateRandomVectorJitter, particleWords);
    using vu0::VF00;
    using vu0::vec4f;

    auto* work = reinterpret_cast<::gamecore::SpecialEffectParticle*>(particleWords);
    ::gamecore::SpecialEffectSysWork* obj =
        ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));
    float scale = obj->jitterStrength;

    if (work->jitterActive == 0) {
        if (work->jitterPeriod < work->jitterTimer) {
            float random = ::kernel::iosGetRandom();
            float ratio = gamecore::AI_GetInterRatioOutCut(scale, 0.0f, 1.0f, 1.0f, 0.1f);
            work->jitterTimer = 0.0f;
            work->jitterPeriod = random * ratio;

            vec4f vf5 = VF00;
            random = ::kernel::iosGetRandom();
            vf5.x = (random + random) - 1.0f;
            random = ::kernel::iosGetRandom();
            vf5.z = (random + random) - 1.0f;

            vec4f vf7 = vu0::vmul(vf5, vf5);
            vec4f acc = vu0::vmulabc_x(VF00, vf7);
            acc = vu0::vmaddabc_y(acc, VF00, vf7);
            vf7 = vu0::vmaddbc_z(acc, VF00, vf7);
            float q = vu0::vrsqrt(VF00.w, vf7.w);
            vf5 = vu0::vmulq(vf5, q);
            vf5 = vu0::vmulbc_x(vf5, vu0::qmtc2(scale));
            vu0::store(work->jitterForce, vf5);

            obj =
                ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));
            work->jitterActive = 1;
        }
    } else if (work->jitterPeriod < work->jitterTimer) {
        work->jitterTimer = 0.0f;
        work->jitterPeriod = 0.1f;
        vu0::store(work->jitterForce, VF00);
        obj = ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));
        work->jitterActive = 0;
    }

    vec4f objVector = vu0::load(obj->force);
    vec4f workVector = vu0::load(work->jitterForce);
    objVector = vu0::vadd_xyz(objVector, workVector);
    vu0::store(obj->force, objVector);
}

// Exact port of integrateVelocityPosition (RETAIL GAMECORE 0x40151B08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014CE08 -- system fields +0x40, and a spin step that turns +0x1C by the side of the force
// UPGRADED: mods -- integrateVelocityPosition is hookable
inline void integrateVelocityPosition(int32_t* particleWords) {
    AOM_MOD_HOOK(integrateVelocityPosition, particleWords);
    const float& dt = gcGlobal()->animeDelta;
    auto* work = reinterpret_cast<::gamecore::SpecialEffectParticle*>(particleWords);
    ::gamecore::SpecialEffectSysWork* obj =
        ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));

    const float objectScale = obj->forceScale;
    const float maxDistance = obj->leashRadius;

    const vu0::vec4f force = vu0::vmulbc_x(vu0::load(obj->force), vu0::qmtc2(objectScale));  // sp+0x20
    const vu0::vec4f scaledVelocity = vu0::vmulbc_x(force, vu0::qmtc2(dt));

    vu0::vec4f velocity = vu0::load(work->velocity);
    velocity = vu0::vadd_xyz(velocity, scaledVelocity);
    vu0::store(work->velocity, velocity);

    const vu0::vec4f frameVelocity = vu0::vmulbc_x(velocity, vu0::qmtc2(dt));
    vu0::vec4f position = vu0::load(work->pos);
    position = vu0::vadd_xyz(position, frameVelocity);
    vu0::store(work->pos, position);

    const vu0::vec4f velocitySq = vu0::vmul(velocity, velocity);
    const float speed = vu0::vsqrt(velocitySq.x + velocitySq.y + velocitySq.z);
    work->speed = speed;
    work->distanceTravelled += speed * dt;

    const vu0::vec4f anchor = vu0::load(work->spawnPos);
    const vu0::vec4f delta = vu0::vsub(position, anchor);
    const vu0::vec4f deltaSq = vu0::vmul(delta, delta);
    const float distance = vu0::vsqrt(deltaSq.x + deltaSq.y + deltaSq.z);
    if (maxDistance < distance) {
        vu0::vec4f clampDelta = position;
        clampDelta.x = position.x - anchor.x;
        clampDelta.y = position.y - anchor.y;
        clampDelta.z = position.z - anchor.z;
        const vu0::vec4f clampDeltaSq = vu0::vmul(clampDelta, clampDelta);
        const float clampDistance = vu0::vsqrt(clampDeltaSq.x + clampDeltaSq.y + clampDeltaSq.z);
        clampDelta = vu0::vmulbc_x(clampDelta, vu0::qmtc2(maxDistance / clampDistance));
        vu0::store(work->pos, vu0::vadd_xyz(anchor, clampDelta));
    }

    obj = ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));
    const ::gamecore::SpecialEffectEditData* const geom =
        ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectEditData>(obj->editData.addr);
    if (geom->spinEnabled == 0)
        return;
    const float step = dt;
    auto normalizeXyz = [](vu0::vec4f v) {
        const float d = v.x * v.x + v.y * v.y + v.z * v.z;
        const float q = vu0::vrsqrt(1.0f, d);
        v.x *= q;
        v.y *= q;
        v.z *= q;
        return v;
    };
    alignas(16) vu0::vec4f flat = vu0::load(obj->force);  // sp+0x40, y cleared
    flat.y = 0.0f;
    flat = normalizeXyz(flat);
    alignas(16) const vu0::vec4f heading = normalizeXyz(vu0::load(work->velocity));  // sp+0x50
    const float side = static_cast<float>(::gamecore::AI_GetSideSignalFromDirLev(
        reinterpret_cast<const float*>(&heading), reinterpret_cast<const float*>(&flat)));
    const vu0::vec4f forceSq = vu0::vmul(force, force);
    const float forceLen = vu0::vsqrt(forceSq.x + forceSq.y + forceSq.z);

    float spin = work->spin;
    const float push = ::vu0::ps2_div(side * geom->spinPush * forceLen * step, work->randomFactor + 1.0f);
    const float drag = -spin * geom->drag * step;
    spin = spin + (drag + push);
    work->spin = spin;
    const float angle = work->heading + spin * step;
    work->heading = angle;
    ::kernel::iosGetSinCosf(&work->headingCos, angle);
}

// Exact port of updateAttractionForces (RETAIL GAMECORE 0x40151DB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014CF80 -- system fields +0x40; the spawn test against +0x38/+0x3C/+0x68 runs spawnFallenEffectParticles
// UPGRADED: mods -- updateAttractionForces is hookable
inline void updateAttractionForces(int32_t* particleWords) {
    AOM_MOD_HOOK(updateAttractionForces, particleWords);
    auto* work = reinterpret_cast<::gamecore::SpecialEffectParticle*>(particleWords);
    auto objOf = [particleWords]() {
        return ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectSysWork>(static_cast<std::uint32_t>(*particleWords));
    };
    auto addForce = [&objOf](const vu0::vec4f& v) {
        ::gamecore::SpecialEffectSysWork* const o = objOf();
        vu0::store(o->force, vu0::vadd_xyz(vu0::load(o->force), v));
    };

    vu0::store(objOf()->force, vu0::VF00);
    updateRandomVectorJitter(particleWords);

    ::gamecore::SpecialEffectSysWork* obj = objOf();
    const int32_t count = obj->entryCount;
    ::gamecore::GeometryWorkSample* entry = obj->entries10;
    if (0 < count) {
        for (int32_t i = 0; i < count; ++i, ++entry) {
            vu0::vec4f delta = vu0::load(work->pos);
            const vu0::vec4f entryPos = vu0::load(entry->pos);
            delta.x -= entryPos.x;
            delta.y -= entryPos.y;
            delta.z -= entryPos.z;
            const vu0::vec4f deltaSq = vu0::vmul(delta, delta);
            const float distance = vu0::vsqrt(deltaSq.x + deltaSq.y + deltaSq.z);
            const float ratio = gamecore::AI_GetInterRatioOutCut(distance, 0.0f, entry->radius, 1.0f, 0.0f);
            const float amount = (entry->strength * ratio) / distance;
            vu0::vec4f contribution = vu0::vmulbc_x(delta, vu0::qmtc2(amount));
            contribution.y = 0.0f;
            addForce(contribution);
        }
        obj = objOf();
    }

    addForce(vu0::vmulbc_x(vu0::load(work->velocity), vu0::qmtc2(-obj->drag)));

    obj = objOf();
    const float randomGate = obj->returnPull;
    const float randomThreshold = randomGate * 0.099999994f;  // 0x3DCCCCCC

    const vu0::vec4f target = vu0::load(work->spawnPos);
    const vu0::vec4f current = vu0::load(work->pos);
    vu0::vec4f direction = target;
    direction.x -= current.x;
    direction.y -= current.y;
    direction.z -= current.z;
    const vu0::vec4f directionSq = vu0::vmul(direction, direction);
    const float directionLength = vu0::vsqrt(directionSq.x + directionSq.y + directionSq.z);
    if (0.0f < directionLength) {
        direction = vu0::vmulbc_x(direction, vu0::qmtc2(1.0f / directionLength));
    }
    obj = objOf();

    const float ratio = gamecore::AI_GetInterRatioOutCut(directionLength, 0.0f, obj->leashRadius, 0.0f, randomGate);
    const vu0::vec4f randomContribution = vu0::vmulbc_x(direction, vu0::qmtc2(ratio * ratio));
    if (::kernel::iosGetRandom() < randomThreshold) {
        addForce(randomContribution);
    }

    integrateVelocityPosition(particleWords);

    obj = objOf();
    const ::gamecore::SpecialEffectEditData* const geom =
        ::kernel::ps2mem::ps2ptr<::gamecore::SpecialEffectEditData>(obj->editData.addr);
    const float speed = work->speed;
    const float travelled = work->distanceTravelled * (speed * geom->spawnSpeedFactor + 1.0f);
    if (geom->spawnDistance < travelled && geom->spawnSpeed < speed) {
        ::gamecore::spawnFallenEffectParticles(reinterpret_cast<uint8_t*>(work));
    }
    work->jitterTimer += gcGlobal()->animeDelta;
}
