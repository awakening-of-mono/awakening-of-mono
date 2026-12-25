#pragma once

namespace MBlurState {
constexpr int MBLUR_ENABLE = 0x58ac;  // offset from RENDER_STATE_BASE 0x40309A80 (preview)
}
// Exact port of setMBlur (PREVIEW MANAGER 0x40213C10)
// UPGRADED: mods -- setMBlur is hookable
inline void setMBlur(int value) {
    AOM_MOD_HOOK(setMBlur, value);
    mBlur() = value;
}
