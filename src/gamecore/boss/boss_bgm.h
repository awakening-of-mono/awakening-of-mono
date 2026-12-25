#pragma once
#include "boss_common_decls.h"
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

extern uint32_t g_adpcmSeqBattle14;  // = *(&AdpcmSeq_battle_14)
extern uint32_t g_adpcmSeqPinch14;   // = *(&AdpcmSeq_pinch_14)

extern uint32_t g_adpcmSeqBattle14;  // = *(&AdpcmSeq_battle_14)
extern uint32_t g_adpcmSeqPinch14;   // = *(&AdpcmSeq_pinch_14)

inline void bgmPackageTickProc(void* scriptObj);

// Exact port of bgmScriptBossTickProc (PREVIEW GAMECORE 0x4012C600)
// 0x4012c60c `j 0x4012ad80` with a0 untouched: the argument is forwarded, not dead.
// UPGRADED: mods -- bgmScriptBossTickProc is hookable
inline void bgmScriptBossTickProc(void* scriptObj) {
    AOM_MOD_HOOK(bgmScriptBossTickProc, scriptObj);
    bgmPackageTickProc(scriptObj);
}
}  // namespace gamecore
