#pragma once
// Match and unlimited on a machine that cannot run the game at its speed (PC setting frame_rate, no PS2 equivalent).
// There a late display frame runs every field that came due as its own GP pass and shows only the last
// (runtime::displayPacedFieldsDue). Once a pass costs about a field that never catches up: up to three of four pictures
// are made and thrown away. With 60 a late frame runs one pass that covers all of them. CatchUp sees the thrown-away
// passes take too much of the time and lets the loop run as 60 does, until a pass fits its field again.
#include <algorithm>

namespace kernel {
namespace platform {

struct CatchUp {
    static constexpr float kWindowMs = 500.0f;
    static constexpr float kUnseen = 0.15f;   // of the time, in passes nobody saw
    static constexpr float kCpuFits = 0.75f;  // of a field, a pass on the main thread: the replays need the rest
    static constexpr float kGpuFits = 0.9f;   // of a field, a tick's pictures on the GPU
    static constexpr float kWaitMin = 2000.0f, kWaitMax = 60000.0f;
    static constexpr float kLasted = 10000.0f;  // a return that held so long starts the wait over
    static constexpr float kGapMs = 1000.0f;    // a pause or a load, unless passes nobody saw fill it

    bool on = false;  // the loop runs as 60

    // After each GP pass: its time on the main thread, and its wait in bgfx::frame(). A pass without draws waits there
    // only for the pictures before it, so the wait is not its own: a GPU at its limit alone never turns this on.
    void notePass(float workMs, float presentMs, bool shown, bool drew) {
        const float ms = workMs + (drew ? presentMs : 0.0f);
        busyMs += ms;
        unseenMs += shown ? 0.0f : ms;
        ++passes;
    }
    // Once a display frame, `sinceMs` after the last one. `gpuMs`: a tick's pictures on the GPU, 0 or less while unknown.
    bool update(float sinceMs, float fieldMs, float gpuMs) {
        if (sinceMs > kGapMs && unseenMs <= sinceMs * kUnseen) {
            clear();
            return on;
        }
        wallMs += sinceMs;
        stateMs = std::min(stateMs + sinceMs, 10.0f * kWaitMax);
        if (wallMs < kWindowMs)
            return on;
        if (!on) {
            if (unseenMs > wallMs * kUnseen) {
                waitMs = stateMs < kLasted ? std::min(waitMs * 2.0f, kWaitMax) : kWaitMin;
                turn(true);
            }
        } else if (stateMs >= waitMs && passes > 0 && busyMs < static_cast<float>(passes) * fieldMs * kCpuFits &&
                   gpuMs < fieldMs * kGpuFits) {
            turn(false);
        }
        clear();
        return on;
    }

private:
    void turn(bool to) {
        on = to;
        stateMs = 0.0f;
    }
    void clear() {
        wallMs = busyMs = unseenMs = 0.0f;
        passes = 0;
    }
    float wallMs = 0.0f, busyMs = 0.0f, unseenMs = 0.0f;
    int passes = 0;
    float stateMs = kLasted;  // since the last turn
    float waitMs = kWaitMin;
};
inline CatchUp& catchUp() {
    static CatchUp c;
    return c;
}

}  // namespace platform
}  // namespace kernel
