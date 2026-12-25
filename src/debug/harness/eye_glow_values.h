#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Eye glow tuning (debug/ui/eye_glow_ui.h): the one-line form of the values ("Copy values"), its parser
// (the screenshot rig, AOM_EYE_GLOW_AT), and the colossus freeze state.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../../manager/geometry/eye_glow_backend.h"

namespace aom::dbg::eyeglow_values {

enum class EyeForce { Auto, Dark, Lit, Attack };
inline const char* const kEyeForceNames[] = {"auto", "dark", "lit", "attack"};

struct Freeze {
    bool on = false;
    EyeForce eyes = EyeForce::Auto;
};
inline Freeze& freeze() {
    static Freeze f;
    return f;
}

inline std::string line() {
    namespace eg = ::manager::eyeglow;
    const eg::Tune& t = eg::tune();
    char b[512];
    std::snprintf(b, sizeof b,
                  "eye_glow variant=%d strength=%.2f tint=%.2f,%.2f,%.2f halo_size=%.2f halo_pull=%.2f "
                  "halo_strength=%.3f halo_depth_test=%d bloom_gain=%.2f bloom_core=%.2f bloom_width=%.2f "
                  "pulse_period=%.0f pulse_depth=%.2f eye_brightness=%.2f eye_contrast=%.2f",
                  eg::variant(), t.strength, t.tint[0], t.tint[1], t.tint[2], t.haloSize, t.haloPull, t.haloStrength,
                  t.haloDepth ? 1 : 0, t.bloomGain, t.bloomCore, t.bloomWidth, t.pulsePeriod, t.pulseDepth,
                  t.eyeBrightness, t.eyeContrast);
    return b;
}

// Applies every key=value of `s` it knows (the line() keys, variant=-1 follows the setting, plus freeze=0/1 and
// eyes=auto|dark|lit|attack).
inline void apply(const char* s) {
    namespace eg = ::manager::eyeglow;
    eg::Tune& t = eg::tune();
    const char* p = s;
    while (*p) {
        while (*p == ' ')
            ++p;
        const char* eq = std::strchr(p, '=');
        const char* end = std::strchr(p, ' ');
        if (!end)
            end = p + std::strlen(p);
        if (eq && eq < end) {
            const std::string k(p, static_cast<size_t>(eq - p));
            const std::string v(eq + 1, static_cast<size_t>(end - eq - 1));
            const float f = static_cast<float>(std::atof(v.c_str()));
            if (k == "variant")
                eg::debugVariant() = std::min(std::max(std::atoi(v.c_str()), -1), 5);
            else if (k == "strength")
                t.strength = f;
            else if (k == "tint")
                std::sscanf(v.c_str(), "%f,%f,%f", &t.tint[0], &t.tint[1], &t.tint[2]);
            else if (k == "halo_size")
                t.haloSize = f;
            else if (k == "halo_pull")
                t.haloPull = f;
            else if (k == "halo_strength")
                t.haloStrength = f;
            else if (k == "halo_depth_test")
                t.haloDepth = f != 0.0f;
            else if (k == "bloom_gain")
                t.bloomGain = f;
            else if (k == "bloom_core")
                t.bloomCore = f;
            else if (k == "bloom_width")
                t.bloomWidth = f;
            else if (k == "pulse_period")
                t.pulsePeriod = f;
            else if (k == "pulse_depth")
                t.pulseDepth = f;
            else if (k == "eye_brightness")
                t.eyeBrightness = f;
            else if (k == "eye_contrast")
                t.eyeContrast = f;
            else if (k == "freeze")
                freeze().on = f != 0.0f;
            else if (k == "eyes")
                for (int i = 0; i < 4; ++i)
                    if (v == kEyeForceNames[i])
                        freeze().eyes = static_cast<EyeForce>(i);
        }
        p = end;
    }
}

}  // namespace aom::dbg::eyeglow_values

#endif  // AOM_DEBUG_TOOLS
