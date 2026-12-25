#pragma once

// Exact port of setv3f (PREVIEW MANAGER 0x40213900): Empty function (NOP).
// UPGRADED: mods -- setv3f is hookable

inline void setv3f() {
    AOM_MOD_HOOK(setv3f);
}
