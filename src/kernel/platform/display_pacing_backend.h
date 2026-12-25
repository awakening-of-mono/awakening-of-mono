#pragma once
// Display pacing (PC setting frame_interpolation, no PS2 equivalent): while it runs, every GP pass
// covers exactly one field, so padRead raises one VBlank and iosGetTCount gives one field of game time,
// whatever the display does. field stays 0 while the pacing is off.
#include <cstdint>

namespace kernel {
namespace platform {

struct DisplayPacing {
    std::int64_t field = 0;  // one field on the perf counter; 0 while the pacing is off
    // For the camera blend: the display frame's start after its waits, the field of its last due pass,
    // the passes due, and the refresh the pacing reads.
    std::int64_t frameTime = 0, lastField = 0, due = 0;
    int refreshHz = 0;
};
inline DisplayPacing& displayPacing() {
    static DisplayPacing p;
    return p;
}

}  // namespace platform
}  // namespace kernel
