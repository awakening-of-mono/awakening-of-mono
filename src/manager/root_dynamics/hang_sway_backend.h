#pragma once
// Hanging sway at the PS2's pass rate (PC upgrade, setting hang_sway; no PS2 equivalent). pendulum (RETAIL MANAGER
// 0x4026A4C8) damps, pushes and blends the hanging body once a pass. The PS2 ran 30 passes a second (softClockAdvance's
// 5000000 BUSCLK); the port runs one a field, so the same constants damp twice as hard and the wind, a push of one
// pass, lifts the body half as far against gravity. With the setting on, a pass worth r PS2 passes (its BUSCLK over
// 5000000: 0.5 at 60 a second, 0.6 at 50) runs each per-pass step as r of them:
//   v' = m v + c   (push after the damping)  ->  v' = m^r v + c (1 - m^r) / (1 - m)
//   v' = m (v + c) (push before the damping) ->  v' = m^r (v + c m (1 - m^r) / ((1 - m) m^r))
//   a blend b toward a target                ->  1 - (1 - b)^r
// Gravity's push g dt is already r PS2 pushes, so it is scaled once more by 1/r. Off, every factor is the binary's:
// damp(m) is m, blend(b) is b, the push factors are 1.0f.
#include <cmath>
#include <cstdint>
#include "../../gamecore/gamecore_cells_scalar.h"
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../kernel/platform/settings_backend.h"

namespace manager::hang_sway {

constexpr double kPs2PassBusClk = 5000000.0;

struct Pass {
    bool on = false;
    double r = 1.0;  // this pass in PS2 passes

    double pow(double m) const { return std::pow(m, r); }
    double share(double m) const { return m == 1.0 ? r : (1.0 - pow(m)) / (1.0 - m); }

    // A per-pass damping factor.
    float damp(float m) const { return on ? static_cast<float>(pow(m)) : m; }
    // A per-pass push added after the damping m.
    float pushAfter(float m) const { return on ? static_cast<float>(share(m)) : 1.0f; }
    // A per-pass push added before the damping m.
    float pushBefore(float m) const { return on ? static_cast<float>(m * share(m) / pow(m)) : 1.0f; }
    // Gravity's g dt added before the damping m.
    float fallBefore(float m) const { return on ? static_cast<float>(m * share(m) / (pow(m) * r)) : 1.0f; }
    // A per-pass blend toward a target.
    float blend(float b) const { return on ? static_cast<float>(1.0 - std::pow(1.0 - b, r)) : b; }
};

// Read once at the top of pendulum. A pass longer than 4 PS2 passes (the first pass, a stall) counts as 4.
inline Pass pass() {
    Pass out;
    out.on = ::kernel::platform::hangSwayOn();
    if (!out.on)
        return out;
    const double r = static_cast<double>(gcGlobal()->systemTick - gcGlobal()->prevSystemTick) / kPs2PassBusClk;
    out.r = r > 0.0 ? (r < 4.0 ? r : 4.0) : 1.0;
    return out;
}

}  // namespace manager::hang_sway
