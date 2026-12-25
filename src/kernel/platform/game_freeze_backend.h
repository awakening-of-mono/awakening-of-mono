#pragma once
// The game freeze (PC feature, no PS2 equivalent; photo mode): while frozen
// the host runs no GP pass, so no game logic, no pad delivery and no sound tick, and shows the last frame again.
// A request takes effect at the next display frame (runtime::freezeFrame); the clocks resume as if no time had
// passed. The debug transport's pause and step are this freeze.
#include <cstdint>

namespace kernel {
namespace platform {

struct GameFreeze {
    bool want = false;       // requested
    bool frozen = false;     // applied by runtime::freezeFrame
    bool stepping = false;   // a step pass runs this display frame
    int steps = 0;           // queued single GP passes, each one field
    bool soundHold = false;  // another host hold of the SPU2 (the debug Cutscene Director's freeze)
    std::uint64_t frozenFrames = 0;
};
inline GameFreeze& gameFreeze() {
    static GameFreeze f;
    return f;
}

inline bool isFrozen() {
    return gameFreeze().want;
}
inline void freeze() {
    gameFreeze().want = true;
}
inline void unfreeze() {
    GameFreeze& f = gameFreeze();
    f.want = false;
    f.steps = 0;
}
// Frozen: one more GP pass; running: freeze.
inline void freezeStep() {
    GameFreeze& f = gameFreeze();
    if (!f.want)
        f.want = true;
    else
        ++f.steps;
}

}  // namespace platform
}  // namespace kernel
