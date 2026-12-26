#include "update_http_backend.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#elif defined(__ANDROID__)
#if AOM_ANDROID_APK
#include <SDL.h>
#include <jni.h>
#endif
#else
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "detached_worker_backend.h"
#endif

namespace kernel {
namespace platform {
namespace update {

bool parseUrl(const std::string& text, Url& out) {
    out = {};
    std::size_t at = 0;
    if (text.rfind("https://", 0) == 0) {
        out.secure = true;
        at = 8;
    } else if (text.rfind("http://", 0) == 0) {
        at = 7;
    } else {
        return false;
    }
    if (text.size() > 8192 ||
        std::any_of(text.begin(), text.end(), [](char c) { return c <= ' ' || c == '\\' || c == '"' || c > '~'; }))
        return false;
    const std::size_t end = std::min(text.find_first_of("/?#", at), text.size());
    std::string host = text.substr(at, end - at);
    out.port = out.secure ? "443" : "80";
    if (const std::size_t colon = host.find(':'); colon != std::string::npos) {
        out.port = host.substr(colon + 1);
        host.erase(colon);
        if (out.port.empty() || out.port.size() > 5 || out.port.find_first_not_of("0123456789") != std::string::npos)
            return false;
    }
    if (host.empty() ||
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != std::string::npos)
        return false;
    out.host = host;
    out.path = text.substr(end, text.find('#', end) - end);
    if (out.path.empty() || out.path[0] != '/')
        out.path.insert(0, "/");
    return true;
}

bool urlAllowed(const std::string& text, bool loopbackHttp) {
    Url u;
    return parseUrl(text, u) && (u.secure || (loopbackHttp && (u.host == "127.0.0.1" || u.host == "localhost")));
}

namespace {

constexpr int kConnectMs = 15000;
constexpr int kAnswerMs = 30000;  // without a single byte
[[maybe_unused]] constexpr int kMaxRedirects = 8;
[[maybe_unused]] constexpr int kMaxInterim = 5;  // answers 1xx before the real one
[[maybe_unused]] constexpr const char* kUserAgent = "AwakeningOfMono-Updater";

using Clock = std::chrono::steady_clock;
Clock::time_point deadline(const HttpRequest& request) {
    return request.totalMs > 0 ? Clock::now() + std::chrono::milliseconds(request.totalMs) : Clock::time_point::max();
}

// Counts what arrives against the limit and hands it on.
struct Sink {
    const HttpRequest& request;
    std::uint64_t got = 0;
    HttpResult give(const void* data, std::size_t n) {
        if (n > request.maxBytes - got)
            return HttpResult::TooLarge;
        got += n;
        return n == 0 || request.write(data, n) ? HttpResult::Ok : HttpResult::Stopped;
    }
};

#if defined(_WIN32)

// WinHTTP in its asynchronous form: a call that waits for the network can be given up at once.
struct Call {
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE closed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::atomic<DWORD> error{0}, bytes{0};
    std::atomic<bool> untrusted{false};
    HINTERNET session = nullptr, connection = nullptr, request = nullptr;
    Clock::time_point until = Clock::time_point::max();

    static void CALLBACK report(HINTERNET, DWORD_PTR context, DWORD what, LPVOID info, DWORD length) {
        Call* const c = reinterpret_cast<Call*>(context);
        if (c == nullptr)
            return;
        switch (what) {
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
            SetEvent(c->done);
            break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            c->bytes = length;
            SetEvent(c->done);
            break;
        case WINHTTP_CALLBACK_STATUS_SECURE_FAILURE:
            c->untrusted = true;
            break;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
            c->error = static_cast<WINHTTP_ASYNC_RESULT*>(info)->dwError;
            SetEvent(c->done);
            break;
        case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:
            SetEvent(c->closed);
            break;
        }
    }
    ~Call() {
        if (request) {
            // The callback may still run, and write into this object and the read buffer, until it reports the closing.
            WinHttpCloseHandle(request);
            WaitForSingleObject(closed, INFINITE);
        }
        if (connection)
            WinHttpCloseHandle(connection);
        if (session)
            WinHttpCloseHandle(session);
        CloseHandle(done);
        CloseHandle(closed);
    }
    // `started`: what the call that began the operation returned.
    HttpResult wait(BOOL started, const std::atomic<bool>& cancel) {
        if (!started) {
            error = GetLastError();
        } else {
            while (WaitForSingleObject(done, 50) == WAIT_TIMEOUT && !cancel && Clock::now() < until)
                ;
        }
        if (cancel)
            return HttpResult::Cancelled;
        if (Clock::now() >= until)
            return HttpResult::Offline;
        if (untrusted || error == ERROR_WINHTTP_SECURE_FAILURE)
            return HttpResult::Untrusted;
        if (error == ERROR_WINHTTP_REDIRECT_FAILED)
            return HttpResult::Refused;
        return error == 0 ? HttpResult::Ok : HttpResult::Offline;
    }
};

HttpResult transfer(const HttpRequest& request, const Url& url, const std::atomic<bool>& cancel, int& status) {
    std::vector<char> buffer(64 * 1024);  // outlives the call, which may still write into it
    Call c;
    c.until = deadline(request);
    const auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
    c.session = WinHttpOpen(wide(kUserAgent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
    if (!c.session)
        return HttpResult::Offline;
    WinHttpSetTimeouts(c.session, kConnectMs, kConnectMs, kAnswerMs, kAnswerMs);
    c.connection =
        WinHttpConnect(c.session, wide(url.host).c_str(), static_cast<INTERNET_PORT>(std::stoi(url.port)), 0);
    if (!c.connection)
        return HttpResult::Offline;
    c.request = WinHttpOpenRequest(c.connection, L"GET", wide(url.path).c_str(), nullptr, WINHTTP_NO_REFERER,
                                   WINHTTP_DEFAULT_ACCEPT_TYPES, url.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!c.request)
        return HttpResult::Offline;
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(&c);
    WinHttpSetOption(c.request, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context);
    WinHttpSetStatusCallback(c.request, &Call::report, WINHTTP_CALLBACK_FLAG_ALL_NOTIFICATIONS, 0);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP, redirects = kMaxRedirects;
    WinHttpSetOption(c.request, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
    WinHttpSetOption(c.request, WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS, &redirects, sizeof redirects);
    DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    WinHttpSetOption(c.request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);

    HttpResult r =
        c.wait(WinHttpSendRequest(c.request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, context),
               cancel);
    if (r == HttpResult::Ok)
        r = c.wait(WinHttpReceiveResponse(c.request, nullptr), cancel);
    if (r != HttpResult::Ok)
        return r;
    DWORD code = 0, size = sizeof code;
    WinHttpQueryHeaders(c.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &code, &size, WINHTTP_NO_HEADER_INDEX);
    status = static_cast<int>(code);
    if (code != 200)
        return HttpResult::Status;
    Sink sink{request};
    for (;;) {
        r = c.wait(WinHttpReadData(c.request, buffer.data(), static_cast<DWORD>(buffer.size()), nullptr), cancel);
        if (r != HttpResult::Ok || c.bytes == 0)
            return r;
        if ((r = sink.give(buffer.data(), c.bytes)) != HttpResult::Ok)
            return r;
    }
}

#elif defined(__ANDROID__) && AOM_ANDROID_APK

// Updater.java does the transfer on a Java thread and hands over its pieces; this thread is no fiber, so it may call Java.
HttpResult transfer(const HttpRequest& request, const Url&, const std::atomic<bool>& cancel, int& status) {
    JNIEnv* const env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if (env == nullptr || env->PushLocalFrame(16) != 0)
        return HttpResult::Offline;
    struct Frame {
        JNIEnv* env;
        ~Frame() {
            if (env->ExceptionCheck()) {
                env->ExceptionDescribe();
                env->ExceptionClear();
            }
            env->PopLocalFrame(nullptr);
        }
    } frame{env};
    jobject const activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (activity == nullptr)
        return HttpResult::Offline;
    jclass const cls = env->GetObjectClass(activity);
    jmethodID const open = env->GetStaticMethodID(
        cls, "updateOpen", "(Ljava/lang/String;Ljava/lang/String;III)Lcom/cylfox/awakeningofmono/Updater$Transfer;");
    if (open == nullptr)
        return HttpResult::Offline;
    jobject const t = env->CallStaticObjectMethod(cls, open, env->NewStringUTF(request.url.c_str()),
                                                  env->NewStringUTF(kUserAgent), kConnectMs, kAnswerMs, kMaxRedirects);
    if (t == nullptr || env->ExceptionCheck())
        return HttpResult::Offline;
    jclass const type = env->GetObjectClass(t);
    jmethodID const next = env->GetMethodID(type, "next", "(I)[B"), stop = env->GetMethodID(type, "stop", "()V"),
                    result = env->GetMethodID(type, "result", "()I");
    if (next == nullptr || stop == nullptr || result == nullptr)
        return HttpResult::Offline;
    Sink sink{request};
    std::vector<char> buffer;
    const Clock::time_point until = deadline(request);
    for (;;) {
        jbyteArray const piece = static_cast<jbyteArray>(env->CallObjectMethod(t, next, 50));
        if (env->ExceptionCheck())
            return HttpResult::Offline;
        if (piece == nullptr)
            break;
        const jsize n = env->GetArrayLength(piece);
        buffer.resize(static_cast<std::size_t>(n));
        env->GetByteArrayRegion(piece, 0, n, reinterpret_cast<jbyte*>(buffer.data()));
        env->DeleteLocalRef(piece);
        const HttpResult r = cancel                  ? HttpResult::Cancelled
                             : Clock::now() >= until ? HttpResult::Offline
                                                     : sink.give(buffer.data(), buffer.size());
        if (r != HttpResult::Ok) {
            env->CallVoidMethod(t, stop);
            return r;
        }
    }
    // The answer's status, or -1 no connection, -2 a certificate that does not hold.
    const jint code = env->CallIntMethod(t, result);
    if (code == -2)
        return HttpResult::Untrusted;
    if (code < 0)
        return HttpResult::Offline;
    status = code;
    return code == 200 ? HttpResult::Ok : HttpResult::Status;
}

#elif defined(__ANDROID__)

// The shell program has no Java and no updates.
HttpResult transfer(const HttpRequest&, const Url&, const std::atomic<bool>&, int&) {
    return HttpResult::Offline;
}

#else

struct Lookup {
    std::atomic<bool> done{false};
    addrinfo* list = nullptr;
    ~Lookup() {
        if (list)
            freeaddrinfo(list);
    }
};

// getaddrinfo cannot be given up, so it has a thread of its own that a cancelled request leaves behind.
std::shared_ptr<Lookup> lookUp(const Url& url, const std::atomic<bool>& cancel, Clock::time_point end) {
    auto found = std::make_shared<Lookup>();
    ++detachedWorkers();
    std::thread([found, url]() mutable {
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_flags = AI_ADDRCONFIG;
        // No interface but loopback: AI_ADDRCONFIG then finds nothing.
        if (url.host == "127.0.0.1" || url.host == "localhost")
            hints.ai_flags = 0;
        if (getaddrinfo(url.host.c_str(), url.port.c_str(), &hints, &found->list) != 0)
            found->list = nullptr;
        found->done = true;
        found.reset();
        --detachedWorkers();
    }).detach();
    const auto until = std::min(end, Clock::now() + std::chrono::milliseconds(kConnectMs));
    while (!found->done && !cancel && Clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return found->done ? found : nullptr;
}

// One connection, plain or TLS. Every wait is cut into short ones that look at `cancel`, and none goes past `end`.
struct Connection {
    const std::atomic<bool>& cancel;
    const Clock::time_point end;
    int fd = -1;
    bool secure = false;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    mbedtls_x509_crt roots;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context random;

    Connection(const std::atomic<bool>& c, Clock::time_point e) : cancel(c), end(e) {
        mbedtls_ssl_init(&ssl);
        mbedtls_ssl_config_init(&config);
        mbedtls_x509_crt_init(&roots);
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&random);
    }
    ~Connection() {
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&config);
        mbedtls_x509_crt_free(&roots);
        mbedtls_ctr_drbg_free(&random);
        mbedtls_entropy_free(&entropy);
        if (fd >= 0)
            close(fd);
    }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    bool ready(short events, int ms) const {
        const auto until = std::min(end, Clock::now() + std::chrono::milliseconds(ms));
        while (!cancel && Clock::now() < until) {
            pollfd p{fd, events, 0};
            const int n = poll(&p, 1, 50);
            if (n > 0)
                return true;
            if (n < 0 && errno != EINTR)
                return false;
        }
        return false;
    }

    HttpResult dial(const Url& url) {
        const auto found = lookUp(url, cancel, end);
        if (!found)
            return cancel ? HttpResult::Cancelled : HttpResult::Offline;
        for (const addrinfo* a = found->list; a && fd < 0; a = a->ai_next) {
#ifdef __APPLE__
            fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (fd < 0)
                continue;
            fcntl(fd, F_SETFL, O_NONBLOCK);
            fcntl(fd, F_SETFD, FD_CLOEXEC);
            const int on = 1;
            setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#else
            fd = socket(a->ai_family, a->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, a->ai_protocol);
            if (fd < 0)
                continue;
#endif
            int error = connect(fd, a->ai_addr, a->ai_addrlen) == 0 ? 0 : errno;
            // A dead address (IPv6 without a route) must not use up the time of the one after it.
            if (error == EINPROGRESS && ready(POLLOUT, a->ai_next ? kConnectMs / 3 : kConnectMs)) {
                socklen_t n = sizeof error;
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &n);
            }
            if (error != 0) {
                close(fd);
                fd = -1;
            }
            if (cancel)
                return HttpResult::Cancelled;
        }
        if (fd < 0)
            return HttpResult::Offline;
        secure = url.secure;
        return secure ? handshake(url) : HttpResult::Ok;
    }

    // The certificate lists of the distributions: Debian, Arch and Alpine; Fedora and its kin; openSUSE; NixOS.
    bool loadRoots() {
        const char* const env = std::getenv("SSL_CERT_FILE");
        for (const char* path :
             {env, "/etc/ssl/certs/ca-certificates.crt", "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",
              "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/certs/ca-bundle.crt",
              "/etc/ssl/cert.pem"})
            if (path && *path && mbedtls_x509_crt_parse_file(&roots, path) >= 0)
                return true;
        // Above 0 is a count of certificates it could not read, among others it could.
        return mbedtls_x509_crt_parse_path(&roots, "/etc/ssl/certs") >= 0 || roots.raw.p != nullptr;
    }

    static int sendSome(void* self, const unsigned char* data, std::size_t n) {
#ifdef __APPLE__
        constexpr int flags = 0;  // dial() set SO_NOSIGPIPE
#else
        constexpr int flags = MSG_NOSIGNAL;
#endif
        const ssize_t r = send(static_cast<Connection*>(self)->fd, data, n, flags);
        if (r >= 0)
            return static_cast<int>(r);
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? MBEDTLS_ERR_SSL_WANT_WRITE
                                                                         : MBEDTLS_ERR_NET_SEND_FAILED;
    }
    static int receiveSome(void* self, unsigned char* data, std::size_t n) {
        const ssize_t r = recv(static_cast<Connection*>(self)->fd, data, n, 0);
        if (r >= 0)
            return static_cast<int>(r);
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? MBEDTLS_ERR_SSL_WANT_READ
                                                                         : MBEDTLS_ERR_NET_RECV_FAILED;
    }

    HttpResult handshake(const Url& url) {
        if (!loadRoots())
            return HttpResult::Untrusted;
        if (mbedtls_ctr_drbg_seed(&random, mbedtls_entropy_func, &entropy, nullptr, 0) != 0 ||
            mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) != 0)
            return HttpResult::Offline;
        mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&config, &roots, nullptr);
        mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &random);
        if (mbedtls_ssl_setup(&ssl, &config) != 0 || mbedtls_ssl_set_hostname(&ssl, url.host.c_str()) != 0)
            return HttpResult::Offline;
        mbedtls_ssl_set_bio(&ssl, this, sendSome, receiveSome, nullptr);
        for (;;) {
            const int r = mbedtls_ssl_handshake(&ssl);
            if (r == 0)
                return HttpResult::Ok;
            if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) {
                if (ready(r == MBEDTLS_ERR_SSL_WANT_READ ? POLLIN : POLLOUT, kConnectMs))
                    continue;
                return cancel ? HttpResult::Cancelled : HttpResult::Offline;
            }
            return r == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED ? HttpResult::Untrusted : HttpResult::Offline;
        }
    }

    // The bytes moved, 0 at the end of the connection, -1 on a failure, a silent server or `cancel`.
    int move(unsigned char* in, const unsigned char* out, std::size_t n) {
        for (;;) {
            const int r = secure ? (in ? mbedtls_ssl_read(&ssl, in, n) : mbedtls_ssl_write(&ssl, out, n))
                                 : (in ? receiveSome(this, in, n) : sendSome(this, out, n));
            if (r >= 0)
                return r;
            if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || r == MBEDTLS_ERR_SSL_CONN_EOF)
                return 0;
            if (r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET)
                continue;
            if ((r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE) ||
                !ready(r == MBEDTLS_ERR_SSL_WANT_READ ? POLLIN : POLLOUT, kAnswerMs))
                return -1;
        }
    }
};

// The answer's bytes in order, through one buffer.
struct Answer {
    Connection& c;
    std::vector<unsigned char> buffer = std::vector<unsigned char>(64 * 1024);
    std::size_t at = 0, have = 0;
    bool ended = false, failed = false;

    bool fill() {
        if (at < have)
            return true;
        failed = failed || c.cancel || Clock::now() >= c.end;
        if (ended || failed)
            return false;
        const int n = c.move(buffer.data(), nullptr, buffer.size());
        at = 0;
        have = n > 0 ? static_cast<std::size_t>(n) : 0;
        ended = n == 0;
        failed = n < 0;
        return n > 0;
    }
    bool line(std::string& out) {
        out.clear();
        while (out.size() < 16 * 1024 && fill()) {
            const char ch = static_cast<char>(buffer[at++]);
            if (ch == '\n') {
                if (!out.empty() && out.back() == '\r')
                    out.pop_back();
                return true;
            }
            out += ch;
        }
        return false;
    }
    HttpResult body(Sink& sink, std::uint64_t n) {
        while (n != 0) {
            if (!fill())
                return c.cancel ? HttpResult::Cancelled : HttpResult::Offline;
            const std::size_t part = static_cast<std::size_t>(std::min<std::uint64_t>(n, have - at));
            const HttpResult r = c.cancel ? HttpResult::Cancelled : sink.give(&buffer[at], part);
            if (r != HttpResult::Ok)
                return r;
            at += part;
            n -= part;
        }
        return HttpResult::Ok;
    }
};

bool number(const std::string& s, int base, std::uint64_t& out) {
    if (s.empty() || s.size() > 15 ||
        s.find_first_not_of(base == 16 ? "0123456789abcdefABCDEF" : "0123456789") != std::string::npos)
        return false;
    out = std::strtoull(s.c_str(), nullptr, base);
    return true;
}

// One request without its redirect: `to` is set to the new address when the answer is one.
HttpResult once(const HttpRequest& request, const Url& url, const std::atomic<bool>& cancel, Clock::time_point end,
                int& status, std::string& to) {
    Connection c(cancel, end);
    if (const HttpResult r = c.dial(url); r != HttpResult::Ok)
        return r;
    const auto lost = [&] { return cancel ? HttpResult::Cancelled : HttpResult::Offline; };
    const std::string host = url.port == (url.secure ? "443" : "80") ? url.host : url.host + ":" + url.port;
    const std::string ask = "GET " + url.path + " HTTP/1.1\r\nHost: " + host + "\r\nUser-Agent: " + kUserAgent +
                            "\r\nAccept: */*\r\nConnection: close\r\n\r\n";
    for (std::size_t sent = 0; sent < ask.size();) {
        const int n = c.move(nullptr, reinterpret_cast<const unsigned char*>(ask.data()) + sent, ask.size() - sent);
        if (n <= 0)
            return lost();
        sent += static_cast<std::size_t>(n);
    }
    Answer a{c};
    std::string line;
    std::uint64_t length = 0;
    bool known = false, chunked = false;
    int interim = 0;
    do {
        std::uint64_t code = 0;
        known = chunked = false;
        to.clear();
        if (!a.line(line) || line.rfind("HTTP/1.", 0) != 0 || line.size() < 12 || !number(line.substr(9, 3), 10, code))
            return lost();
        status = static_cast<int>(code);
        for (int headers = 0;; ++headers) {
            if (headers > 200 || !a.line(line))
                return lost();
            if (line.empty())
                break;
            const std::size_t colon = line.find(':');
            if (colon == std::string::npos)
                return lost();
            std::string name = line.substr(0, colon), value = line.substr(colon + 1);
            std::transform(name.begin(), name.end(), name.begin(),
                           [](char ch) { return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch + 32) : ch; });
            value.erase(0, std::min(value.find_first_not_of(" \t"), value.size()));
            value.erase(value.find_last_not_of(" \t") + 1);
            if (name == "content-length") {
                if (!number(value, 10, length))
                    return lost();
                known = true;
            } else if (name == "transfer-encoding") {
                chunked = value == "chunked";
                if (!chunked)
                    return lost();
            } else if (name == "location") {
                to = value;
            }
        }
    } while (status >= 100 && status < 200 && ++interim <= kMaxInterim);
    if (status != 200) {
        if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308)
            to.clear();
        return HttpResult::Status;
    }
    to.clear();
    Sink sink{request};
    if (chunked) {
        for (;;) {
            if (!a.line(line) || !number(line.substr(0, line.find_first_of("; \t")), 16, length))
                return lost();
            if (length == 0)
                return HttpResult::Ok;
            if (const HttpResult r = a.body(sink, length); r != HttpResult::Ok)
                return r;
            if (!a.line(line) || !line.empty())
                return lost();
        }
    }
    if (known)
        return length > request.maxBytes ? HttpResult::TooLarge : a.body(sink, length);
    while (a.fill())
        if (const HttpResult r = a.body(sink, a.have - a.at); r != HttpResult::Ok)
            return r;
    return a.failed ? lost() : HttpResult::Ok;
}

HttpResult transfer(const HttpRequest& request, const Url& first, const std::atomic<bool>& cancel, int& status) {
    const Clock::time_point end = deadline(request);
    Url url = first;
    for (int i = 0; i <= kMaxRedirects; ++i) {
        std::string to;
        const HttpResult r = once(request, url, cancel, end, status, to);
        if (r != HttpResult::Status || to.empty())
            return r;
        if (to[0] == '/' && to.rfind("//", 0) != 0)
            to = (url.secure ? "https://" : "http://") + url.host + ":" + url.port + to;
        Url next;
        if (!urlAllowed(to, request.loopbackHttp && !url.secure) || !parseUrl(to, next))
            return HttpResult::Refused;
        url = next;
    }
    return HttpResult::Status;
}

#endif

}  // namespace

HttpResult httpGet(const HttpRequest& request, const std::atomic<bool>& cancel, int& status) {
    status = 0;
    Url url;
    if (!urlAllowed(request.url, request.loopbackHttp) || !parseUrl(request.url, url))
        return HttpResult::Refused;
    return transfer(request, url, cancel, status);
}

}  // namespace update
}  // namespace platform
}  // namespace kernel
