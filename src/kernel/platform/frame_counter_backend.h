#pragma once
// The presented-picture counter of the performance overlay and the window title (PC extra). Kept apart
// from perf_overlay_backend.h so the debug tools can read it without the system headers.
#include <SDL.h>
#include <cstdint>

namespace kernel {
namespace platform {
namespace perfOverlay {

// Presented frames, counted over windows of at least kWindowMs.
struct FrameCounter {
    static constexpr std::uint64_t kWindowMs = 250;
    std::uint64_t windowStart = 0, last = 0;
    std::uint32_t frames = 0;
    double maxMs = 0.0;
    float fps = 0.0f, avgMs = 0.0f, worstMs = 0.0f;  // the last closed window
    std::uint32_t closed = 0;                        // bumped when a window closes
};
inline FrameCounter& frameCounter() {
    static FrameCounter c;
    return c;
}

// One presented picture (a GP pass that presents, or a frame_interpolation replay).
inline void notePresent() {
    FrameCounter& c = frameCounter();
    const std::uint64_t now = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    if (c.windowStart == 0) {
        c.windowStart = c.last = now;
        return;
    }
    const double ms = double(now - c.last) * 1000.0 / double(freq);
    c.last = now;
    if (ms > c.maxMs)
        c.maxMs = ms;
    ++c.frames;
    const double span = double(now - c.windowStart) * 1000.0 / double(freq);
    if (span >= double(FrameCounter::kWindowMs)) {
        c.fps = float(c.frames * 1000.0 / span);
        c.avgMs = float(span / c.frames);
        c.worstMs = float(c.maxMs);
        c.frames = 0;
        c.maxMs = 0.0;
        c.windowStart = now;
        ++c.closed;
    }
}

}  // namespace perfOverlay
}  // namespace platform
}  // namespace kernel
