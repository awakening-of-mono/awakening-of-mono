#pragma once
// Host choice, no PS2 equivalent (user, 2026-10-25 and 2026-11-12): the port has no 50 Hz mode. It
// always runs retail's 59.94 Hz path (displaymode 0), whatever the display reports. The PAL 50/60 Hz
// boot screen, the 50 Hz movie alerts and the option menu's screen-ratio and progressive entries are
// not in the port. The aspect follows the window through autofit, not the option.
#include <cstring>
#include "settings_backend.h"

namespace kernel {
namespace platform {

struct DisplayAdaptBackend {
    // displaymode for every run: 0, the 59.94 Hz mode.
    static constexpr int kDisplayMode = 0;

    // display_options = 1 keeps the option menu's screen-ratio and progressive entries.
    static bool showDisplayOptions() {
        static const bool on = [] {
            const char* e = setting("AOM_DISPLAY_OPTIONS");
            return e != nullptr && std::strcmp(e, "1") == 0;
        }();
        return on;
    }

    // The PS2's 50 Hz screens (the boot 50/60 Hz choice, the bonus movies' 50 Hz alerts and note)
    // never show: each one leads into the 50 Hz mode.
    static constexpr bool showRefreshScreens() { return false; }
};

}  // namespace platform
}  // namespace kernel
