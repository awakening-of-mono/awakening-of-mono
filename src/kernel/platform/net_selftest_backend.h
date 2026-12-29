#pragma once
// AOM_NET_SELFTEST=1: at startup, a host and three guests connect in-process over localhost, every message type
// round-trips through the codec and the game messages through both channels, and one "[net-selftest]" line
// reports the result (net_selftest_backend.cpp). The game then starts as usual; online play stays off.
#include <cstdint>
#include <string>

namespace kernel {
namespace net {

// Returns true on a pass. line: the whole result line, "[net-selftest] PASS ..." or "[net-selftest] FAIL ...".
bool runSelfTest(uint64_t buildHash, std::string& line);

// Two ends on every address of this machine, the host given the reply only after delayMs: longer than libjuice's own
// 39.5 s needs the check timing CMakeLists.txt sets. Takes that long.
bool runLateReplyTest(uint32_t delayMs, std::string& line);

}  // namespace net
}  // namespace kernel
