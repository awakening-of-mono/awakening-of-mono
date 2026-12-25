#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"
#include "../ai/ai_util/animal_work_struct.h"

namespace gamecore {

// Kite_InitKitePathWork -- PREVIEW GAMECORE 0x4019B0B0, defined at ai/kite_path_work.h
inline void Kite_InitKitePathWork(float radius, float height, std::int32_t* work, std::int32_t obj);

// Exact port of Kite_InitKiteAdvertisePathWork (PREVIEW GAMECORE 0x4019C030)
// UPGRADED: mods -- Kite_InitKiteAdvertisePathWork is hookable
inline void Kite_InitKiteAdvertisePathWork(float radius, float height, std::int32_t* work, std::int32_t obj) {
    AOM_MOD_HOOK(Kite_InitKiteAdvertisePathWork, radius, height, work, obj);
    ::gamecore::KitePathWork* const workObj = reinterpret_cast<::gamecore::KitePathWork*>(work);
    Kite_InitKitePathWork(radius, height, work, obj);  // 4019c03c + its delay slot
    workObj->userPathId = 0;                           // 4019c048 sw zero,4(s0)
}

}  // namespace gamecore
