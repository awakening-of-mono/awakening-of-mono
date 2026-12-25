#pragma once

// Exact port of CopyScriptAnimationWindParam (PREVIEW MANAGER 0x40287DA8):
// UPGRADED: mods -- CopyScriptAnimationWindParam is hookable
inline void CopyScriptAnimationWindParam(uint64_t* dst, const uint64_t* src) {
    AOM_MOD_HOOK(CopyScriptAnimationWindParam, dst, src);
    for (int i = 0; i < 8; i++)
        dst[i] = src[i];
}
