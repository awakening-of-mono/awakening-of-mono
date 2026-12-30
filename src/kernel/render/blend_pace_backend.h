#pragma once
// The middle step of the in-between pictures (PC settings frame_rate match and unlimited, no PS2 equivalent).
// When a picture for every refresh no longer fits the GPU, the room (runtime::blendRoomHeld) used to stop them all and
// show each tick once: 60 a second from a GPU with time for 100. BlendPace gives the interval at which pictures do fit,
// or says that none worth drawing does. The pictures are handed over at that interval and blended for their own time, so
// the motion is even whatever the interval is, and it may follow the GPU's cost without a jump.
#include <algorithm>
#include <cmath>

namespace kernel {

struct BlendPace {
    // An interval over what a picture costs the GPU: about 90% busy. The timer misses part of the cost on some renderers
    // (Vulkan), so a picture that starts late raises it and pictures on time slowly lower it again (noteStart). While
    // the step is off nothing is learned, and it falls faster, or a value too high would keep the step off for good.
    static constexpr float kLoad = 1.12f, kLoadMax = 1.6f, kLoadUp = 0.01f, kLoadDown = 0.0001f, kLoadRest = 0.0005f;
    static constexpr float kLateMs = 1.0f;
    static constexpr float kPassGap = 0.5f;    // ms between a tick's hand-over and the next picture's start
    static constexpr float kPassShare = 0.7f;  // of a tick's CPU time: a shorter interval leaves none for the replays
    // In fields. Above kLeave the step gains nothing over a picture a tick; it starts at kEnter. Each start and stop
    // moves the picture by a tick, so they lie apart.
    static constexpr float kEnter = 0.88f, kLeave = 0.97f;
    static constexpr float kKeep = 0.05f;  // the interval stays while what is needed moves less than this
    // Ticks between a stop and the next start: twice as many each time it ran for less than kLasted.
    static constexpr int kRestMin = 120, kRestMax = 300, kLasted = 600;

    bool on = false;
    float periodMs = 0.0f;

    // Once a tick. `fullHeld`: the room holds the full rate off. `vsync`: a picture waits for the vblank, so only whole
    // refreshes are even. `costMs`: a picture's GPU time. `passMs`: from a tick's start to its picture's hand-over.
    bool update(bool fullHeld, bool vsync, float refreshHz, float costMs, float fieldMs, float passMs) {
        if (rest > 0)
            --rest;
        if (on)
            ran = std::min(ran + 1, kLasted);
        else
            load = std::max(load - kLoadRest, kLoad);
        if (!fullHeld || refreshHz <= 0.0f || costMs <= 0.0f) {
            on = false;
            return false;
        }
        const float refreshMs = 1000.0f / refreshHz;
        const float need = std::max({costMs * load, passMs * kPassShare, refreshMs});
        float period = need;
        if (vsync) {
            period = std::max(2.0f, std::ceil(need / refreshMs)) * refreshMs;
            if (!on || period < periodMs)  // a start or a shorter one must fit with something to spare
                period = std::max(2.0f, std::ceil(need * (1.0f + kKeep) / refreshMs)) * refreshMs;
        } else if (on && std::fabs(need - periodMs) < periodMs * kKeep) {
            period = periodMs;
        }
        if (period > fieldMs * (on ? kLeave : kEnter)) {
            if (on) {
                nextRest = ran < kLasted ? std::min(nextRest * 2, kRestMax) : kRestMin;
                rest = nextRest;
            }
            on = false;
            return false;
        }
        if (!on && rest > 0)
            return false;
        if (!on)
            ran = 0;
        on = true;
        periodMs = period;
        return true;
    }

    // Each picture's start while on, `lagMs` after it was due (below 0: before). One hiccup makes the next pictures late
    // as well, until the loop has caught up, so only a lag that grows counts.
    void noteStart(float lagMs) {
        const bool grew = lagMs > lag + kLateMs;
        load = grew ? std::min(load + kLoadUp, kLoadMax) : std::max(load - kLoadDown, kLoad);
        lag = grew ? lagMs : std::clamp(lagMs, 0.0f, lag);
    }

    // How long after its start every picture is handed over: as long as a tick's takes, but before the next one starts.
    float handOverMs(float passMs) const { return std::min(passMs, periodMs - kPassGap); }

private:
    int rest = 0, nextRest = kRestMin / 2, ran = 0;
    float load = kLoad, lag = 0.0f;
};

}  // namespace kernel
