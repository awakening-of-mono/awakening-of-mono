#pragma once
// Opening a page in the player's browser. A menu asks from a game fiber (request); the host frame opens it on the
// main thread's own stack (tick), where Android's Java call and the Windows shell belong, and the menu takes the
// result on a later frame.
#include <SDL.h>

#include "../debug/freeze_watch.h"
#ifdef _WIN32
#include <windows.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi")
#endif

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>

namespace kernel {
namespace platform {
namespace open_url {

#ifdef _WIN32
// The Windows shell refuses an address longer than this (2081 characters; Electron documents the same limit).
inline constexpr std::size_t kShellMax = 2048;

// The default browser's own command line for https, with the address in its place. `url` holds only percent-encoded
// text, so it needs no quoting of its own.
inline std::wstring browserCommand(std::wstring command, const std::wstring& url) {
    const std::size_t at = command.find(L"%1");
    if (at != std::wstring::npos)
        return command.replace(at, 2, url);
    return command + L" \"" + url + L"\"";
}

inline bool runBrowser(const std::string& url) {
    wchar_t exe[1024], command[2048];
    DWORD nExe = 1024, nCommand = 2048;
    const ASSOCF flags = ASSOCF_IS_PROTOCOL | ASSOCF_NOTRUNCATE;
    if (AssocQueryStringW(flags, ASSOCSTR_EXECUTABLE, L"https", L"open", exe, &nExe) != S_OK ||
        AssocQueryStringW(flags, ASSOCSTR_COMMAND, L"https", L"open", command, &nCommand) != S_OK)
        return false;
    std::wstring line = browserCommand(command, std::wstring(url.begin(), url.end()));
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
#endif

// Gives a page's address, shorter than the length it is asked for.
using Make = std::function<std::string(std::size_t)>;
inline constexpr std::size_t kMaxUrl = 8192;

inline bool open(const Make& make) {
    const std::string url = make(kMaxUrl);
#ifdef _WIN32
    if (url.size() > kShellMax) {
        if (runBrowser(url))
            return true;
        return SDL_OpenURL(make(kShellMax).c_str()) == 0;
    }
#endif
    return SDL_OpenURL(url.c_str()) == 0;
}

struct Request {
    enum class State { Idle, Asked, Done };
    State state = State::Idle;
    Make make;
    bool log = false, ok = false;  // log: a test's request, written to the log; its result is `ok` as given
};
inline Request& request() {
    static Request r;
    return r;
}

inline void ask(Make make) {
    request() = {Request::State::Asked, std::move(make), false, false};
}
inline void askLogged(Make make, bool ok) {
    request() = {Request::State::Asked, std::move(make), true, ok};
}

// Once per host frame, outside every fiber.
inline void tick() {
    Request& r = request();
    if (r.state != Request::State::Asked)
        return;
    if (r.log)
        std::fprintf(stderr, "[open-url] test, not opened (%s): %s\n", r.ok ? "ok" : "fail", r.make(kMaxUrl).c_str());
    else {
        const ::kernel::debug::FreezePause pause;
        r.ok = open(r.make);
    }
    r.state = Request::State::Done;
}

// Whether the address asked for has been dealt with; `ok`: a browser took it.
inline bool take(bool& ok) {
    Request& r = request();
    if (r.state != Request::State::Done)
        return false;
    ok = r.ok;
    r = {};
    return true;
}

}  // namespace open_url
}  // namespace platform
}  // namespace kernel
