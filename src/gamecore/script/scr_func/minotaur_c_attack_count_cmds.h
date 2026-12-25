#pragma once

#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncMinoCAtkCountInit (RETAIL GAMECORE 0x4016A168)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161AE8 -- character work offsets
// UPGRADED: mods -- SCRFuncMinoCAtkCountInit is hookable
inline void SCRFuncMinoCAtkCountInit(void* obj) {
    AOM_MOD_HOOK(SCRFuncMinoCAtkCountInit, obj);
    static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(obj))->atkCount = 0;
}

// Exact port of SCRFuncMinoCAddAtkCount (RETAIL GAMECORE 0x4016A188)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161B08 -- character work offsets
// UPGRADED: mods -- SCRFuncMinoCAddAtkCount is hookable
inline void SCRFuncMinoCAddAtkCount(void* obj) {
    AOM_MOD_HOOK(SCRFuncMinoCAddAtkCount, obj);
    static_cast<::gamecore::MinotaurCWork*>(GetSCRCharaAIWorkPtr(obj))->atkCount += 1;
}

// Exact port of SCRFuncMinoCAtkCountChack (PREVIEW GAMECORE 0x40161B30)
// UPGRADED: mods -- SCRFuncMinoCAtkCountChack is hookable
// PREVIEW body kept on purpose; retail renamed it SCRConditionMinoCAtkCountChack (count at +0x41E8).
inline bool SCRFuncMinoCAtkCountChack(void* obj, int32_t threshold) {
    AOM_MOD_HOOK(SCRFuncMinoCAtkCountChack, obj, threshold);
    return threshold < *reinterpret_cast<const int32_t*>(static_cast<const char*>(GetSCRCharaAIWorkPtr(obj)) + 0x41ac);
}

}  // namespace gamecore
