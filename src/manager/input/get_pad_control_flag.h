#pragma once

// Exact port of GetPadControlFlag (PREVIEW MANAGER 0x4024D2A8)
// UPGRADED: mods -- GetPadControlFlag is hookable
inline bool GetPadControlFlag() {
    AOM_MOD_HOOK(GetPadControlFlag);
    return padControlFlag() != 0;
}
