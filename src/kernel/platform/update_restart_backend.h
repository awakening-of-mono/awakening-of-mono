#pragma once
// main()'s last call when the updater asked for a restart: the files are swapped, then the game starts again, the old
// version when the new one did not go in.
#include "mod_launch_backend.h"
#include "update_backend.h"

namespace kernel {
namespace platform {

inline int updateRestart(char** argv) {
    update::swapNow();
#if defined(_WIN32) || defined(__ANDROID__)
    return modsRestart(argv);
#else
    // /proc/self/exe is the replaced file here, so the program is started by its name.
    modsRestartPadScript();
    ::kernel::debug::noteRunEnded();
    const std::string program = update::programToStart().string();
    std::fprintf(stderr, "[update] starting %s\n", program.c_str());
    std::fflush(stderr);
    execv(program.c_str(), argv);
    std::fprintf(stderr, "[update] could not start %s\n", program.c_str());
    return 1;
#endif
}

}  // namespace platform
}  // namespace kernel
