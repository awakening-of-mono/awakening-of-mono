#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "ai_util/animal_work_struct.h"

extern "C" const float ZUnitVector[4];
// RETAIL 0x401AB858 gamecore/math/random_grid_offset.h; the preview a1/a2 arguments are dropped
// (retail 0x401ABE78 calls it with only a0/a1/a2 = out, entity+0x100, entity).
void computeRandomGridOffset(void* outOffset, const ::gamecore::AnimalLayout* layout,
                             ::gamecore::KitePathWork* kitePathWork);

namespace gamecore {
inline void KiteSpecial_SetNewPathPoint(float* outPos, void* specialLayout, ::gamecore::KitePathWork* kiteWork,
                                        float* targetPos);  // wildlife/small_kite_special_path.h
}

// Exact port of entityTransformStateMachine (RETAIL GAMECORE 0x401ABE78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019B658 -- new points come from KiteSpecial_SetNewPathPoint (type 8) or computeRandomGridOffset
// UPGRADED: mods -- entityTransformStateMachine is hookable
inline void* entityTransformStateMachine(::gamecore::KitePathWork* entity, int32_t state) {
    AOM_MOD_HOOK(entityTransformStateMachine, entity, state);
    ::gamecore::KitePathPoint* const leaders = entity->leaderPoints;
    auto newPoint = [entity](void* out, void* target) {
        if (entity->animalId == ::gamecore::kAnimalKiteSpecial)
            ::gamecore::KiteSpecial_SetNewPathPoint(reinterpret_cast<float*>(out), &entity->specialLayout, entity,
                                                    reinterpret_cast<float*>(target));
        else
            computeRandomGridOffset(out, &entity->layout, entity);
    };

    if (state == 0) {
        std::memcpy(&leaders[2], &leaders[0], 0x20);
        if (leaders[0].pointIdx == -1) {
            leaders[0].pointIdx = 99;
            newPoint(&leaders[0], &entity->layout);
            return leaders;
        }
        if (entity->leaderArrived == 0 || leaders[1].pointIdx == -1)
            return leaders;
        if (entity->animalId == ::gamecore::kAnimalKiteSpecial) {
            ::gamecore::KiteSpecial_SetNewPathPoint(reinterpret_cast<float*>(&leaders[0]), &entity->specialLayout,
                                                    entity, reinterpret_cast<float*>(&leaders[2]));
            return leaders;
        }
        std::memcpy(&leaders[0], &leaders[1], 0x20);
        return leaders;
    }
    if (state != 1)
        return nullptr;

    std::memcpy(&leaders[3], &leaders[1], 0x20);
    if (leaders[1].pointIdx == -1)
        leaders[1].pointIdx = 100;
    else if (entity->leaderArrived == 0)
        return &leaders[1];
    newPoint(&leaders[1], &leaders[3]);
    return &leaders[1];
}
