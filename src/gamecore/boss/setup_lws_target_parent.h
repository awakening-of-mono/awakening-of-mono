#pragma once

#include "../../kernel/memory/ps2_memory.h"
#include "../script/character_work_retail_layout.h"

// Exact port of setupLWSTargetParent (RETAIL GAMECORE 0x401CBCE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3068 -- character work offsets
// UPGRADED: mods -- setupLWSTargetParent is hookable
inline void setupLWSTargetParent(uintptr_t selfObj) {
    AOM_MOD_HOOK(setupLWSTargetParent, selfObj);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    uintptr_t lws = _SCRSetupLWSWithTargetNodeParent(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_TTS_PLS_CHARGE")),
        selfObj, ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_HEAD")));
    aiWork->plsChargeLws = static_cast<uint32_t>(lws);
    ::_SCRStartLWS(lws, -1, 3, 0);
}
