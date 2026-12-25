#pragma once

#include <cstdint>
#include "gauge_highlight_rec_struct.h"

namespace gamecore {

inline float getDemoBarFade();  // demo/demo_bar.h
inline float getFadeValue();    // player/set_default_player_control_button.h

// Exact port of gauge_effect_update (RETAIL GAMECORE 0x401BB4C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A7200 -- returns early during a demo-bar or screen fade unless sect-5 +0x1744 is set
// UPGRADED: mods -- gauge_effect_update is hookable
inline void gauge_effect_update(int sel) {
    AOM_MOD_HOOK(gauge_effect_update, sel);
    if (getDemoBarFade() != 1.0f || getFadeValue() != 0.0f) {
        if (playerStatusDisableFadeCompare() == 0)
            return;
    }
    GaugeHighlightRec* rec = ::gaugeHighlightWork();
    for (int i = 0; i < 4; ++i) {
        if (sel == i) {
            if (rec[i].fadeState != kGaugeHighlightSelected) {
                rec[i].fadeState = kGaugeHighlightSelected;
                rec[i].alphaStep = 1.0f;
            }
        } else if (static_cast<std::uint32_t>(rec[i].fadeState - 1) >= 2u) {
            rec[i].fadeState = kGaugeHighlightUnselected;
            rec[i].alphaStep = 0x1.999998p-5f;  // 0x3D4CCCCC, one ulp below 0.05f
        }
        if (rec[i].fadeState != kGaugeHighlightIdle) {
            rec[i].fadeTimer = 0.0f;
        }
    }
}

}  // namespace gamecore
