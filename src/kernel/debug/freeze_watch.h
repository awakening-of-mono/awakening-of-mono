#pragma once
// Freeze recording: a watchdog thread writes a report with the main
// thread's stack when no frame completes for 15 s. It never stops the game and shows nothing.
#include <atomic>
#include <cstdint>

namespace kernel {
namespace debug {

// On the thread that runs the frames, just before the first one.
void freezeWatchStart();
// A frame is complete. The window's state counts until the next one.
void freezeBeat(bool minimised, bool focused);
// Work that may take long is getting on (game data was read). Any thread.
inline std::atomic<std::uint32_t> g_freezeProgress{0};
inline void freezeProgress() {
    g_freezeProgress.fetch_add(1, std::memory_order_relaxed);
}

// Around the event pump: it blocks while a window is dragged and while an app is in the background.
void freezePause(bool on);
struct FreezePause {
    FreezePause() { freezePause(true); }
    ~FreezePause() { freezePause(false); }
    FreezePause(const FreezePause&) = delete;
    FreezePause& operator=(const FreezePause&) = delete;
};

}  // namespace debug
}  // namespace kernel
