#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One of the four records at the cell gaugeHighlightWork (stride 0x10, walked by gauge_effect_update and
// updateWeaponSpriteFadeTimers). alpha is what the HUD draws read.
struct GaugeHighlightRec {
    float fadeTimer;         // guess
    float alpha;             // guess
    float alphaStep;         // guess
    std::int32_t fadeState;  // guess
};

static_assert(offsetof(GaugeHighlightRec, fadeTimer) == 0x00);
static_assert(offsetof(GaugeHighlightRec, alpha) == 0x04);
static_assert(offsetof(GaugeHighlightRec, alphaStep) == 0x08);
static_assert(offsetof(GaugeHighlightRec, fadeState) == 0x0C);
static_assert(sizeof(GaugeHighlightRec) == 0x10);
// GaugeHighlightRec::fadeState as its writers set it: 0 cleared by the life bars, 1 the gauge gauge_effect_update
// selects (alphaStep 1), 2 the others it lets fade (alphaStep 0.05), 3 SetPlayerStatusDispSw(0) hiding all four
// (alphaStep -0.05, fadeTimer 5).
enum GaugeHighlightFade : std::int32_t {
    kGaugeHighlightIdle = 0,
    kGaugeHighlightSelected = 1,
    kGaugeHighlightUnselected = 2,
    kGaugeHighlightHidden = 3,
};

}  // namespace gamecore
