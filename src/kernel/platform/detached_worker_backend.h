#pragma once
// The threads the game does not wait for when it closes (the character, look and game over image builds). They read
// objects static destruction frees, so main ends the process without it while one still runs. Their files are renamed
// into place when whole, so a build cut off is made again at the next start.
#include <atomic>

namespace kernel {
namespace platform {

// The thread's starter adds one before it starts it; the thread takes it off as its last act.
inline std::atomic<int>& detachedWorkers() {
    static std::atomic<int> n{0};
    return n;
}

}  // namespace platform
}  // namespace kernel
