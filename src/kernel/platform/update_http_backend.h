#pragma once
// One HTTPS GET with the certificate checked (no PS2 equivalent): WinHTTP on Windows, HttpURLConnection in the Android
// app (Updater.java), Mbed TLS with the system's certificates elsewhere. Redirects are followed, never from https to
// http. Blocks its own thread only; `cancel` ends it within a fraction of a second.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace kernel {
namespace platform {
namespace update {

enum class HttpResult {
    Ok,
    Offline,    // no such host, no connection, or it stopped answering
    Untrusted,  // the server's certificate does not hold
    Status,     // an answer that is not 200
    TooLarge,
    Refused,  // an address that is not https
    Cancelled,
    Stopped,  // `write` said no
};

struct HttpRequest {
    std::string url;
    std::uint64_t maxBytes = 0;
    int totalMs = 0;            // for all of it; 0: only a server that says nothing for a while is given up
    bool loopbackHttp = false;  // http to this machine is let through too, for the tests
    std::function<bool(const void* data, std::size_t n)> write;
};

HttpResult httpGet(const HttpRequest& request, const std::atomic<bool>& cancel, int& status);

struct Url {
    bool secure = false;
    std::string host, port, path;
};
// False for anything but a plain http or https address in printable ASCII, without a user name.
bool parseUrl(const std::string& text, Url& out);
bool urlAllowed(const std::string& text, bool loopbackHttp);

}  // namespace update
}  // namespace platform
}  // namespace kernel
