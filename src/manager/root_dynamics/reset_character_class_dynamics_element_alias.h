#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

void charrootdyn_getChainStatus(std::int32_t charaObj);

std::int32_t GetCharaVCollisionStatus(std::uint8_t* charClass);

void charrootdyn_setLandingStatus(std::uint8_t* obj, ::manager::GeometryPointer* geom_point, float time_scale);

void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat, const float* pos);

std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                            const float* posOffset, const float* localOffset);

void resetCharacterClassDynamicsElement(std::uint8_t* charClass);

}  // namespace manager
