// The online co-op network layer alone (src/kernel/platform/net_selftest_backend.h): exit 0 on a pass.
#include <cstdio>
#include <string>

#include "../src/kernel/platform/net_codec_backend.h"
#include "../src/kernel/platform/net_selftest_backend.h"

int main() {
    std::string line;
    const bool ok = kernel::net::runSelfTest(kernel::net::fnv1a64(std::string("test_net")), line);
    std::printf("%s\n", line.c_str());
    return ok ? 0 : 1;
}
