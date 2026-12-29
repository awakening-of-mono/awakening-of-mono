// The online co-op network layer alone (src/kernel/platform/net_selftest_backend.h): exit 0 on a pass.
// --late: only the connection whose reply is given after a minute.
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/kernel/platform/net_codec_backend.h"
#include "../src/kernel/platform/net_selftest_backend.h"

int main(int argc, char** argv) {
    std::string line;
    const bool late = argc > 1 && std::strcmp(argv[1], "--late") == 0;
    const bool ok = late ? kernel::net::runLateReplyTest(60000, line)
                         : kernel::net::runSelfTest(kernel::net::fnv1a64(std::string("test_net")), line);
    std::printf("%s\n", line.c_str());
    return ok ? 0 : 1;
}
