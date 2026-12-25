#pragma once

#include "../player_common_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"

namespace gamecore {
inline intptr_t SCRGetBossWork(const char* obj);                                          // 0x40139070
inline void* SCRGetBossPartsDamageFromColAttr(uint32_t colAttr, void* bossObj);           // 0x40139130
inline void* SCRGetBackStageBossPartsDamageFromColAttr(uint32_t colAttr, void* bossObj);  // 0x401391C0
inline int32_t IsBossDeathNextAttack(int32_t obj, int32_t bossWork, int32_t attackInfo, int32_t hpVec,
                                     int32_t damageMode);  // 0x401393D0
}  // namespace gamecore
