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

}  // namespace net
}  // namespace kernel
