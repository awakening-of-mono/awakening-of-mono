#pragma once
// The Mods page's Restart Now: after the shutdown the exe starts itself again, with the same command line, working
// folder, environment and console.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

#include "android_shell_backend.h"
#include "settings_backend.h"
#include "../debug/crash_report_writer.h"

namespace kernel {
namespace platform {

// Windows: the first restart's exe stays, waiting, so whoever started it still gets the last run's exit code. A run it
// started (kModsChildEnv set) asks for the next restart by ending with kModsRestartExitCode.
inline constexpr int kModsRestartExitCode = 75;
inline constexpr const char* kModsChildEnv = "AOM_MODS_CHILD";

// A restart's run takes AOM_PAD_SCRIPT_AFTER_RESTART (environment only, for headless checks) as its pad script, so
// a scripted press that asked for the restart does not repeat in the run it starts.
inline void modsRestartPadScript() {
    if (const char* s = std::getenv("AOM_PAD_SCRIPT_AFTER_RESTART"); s && *s) {
        const std::string next = s;
        hostSetEnv("AOM_PAD_SCRIPT", next.c_str());
        hostSetEnv("AOM_PAD_SCRIPT_AFTER_RESTART", "");
    }
}

#ifdef _WIN32
// Runs this exe again with this process's command line, working folder, environment and console, in a job that ends
// with this process, and waits for it. False: it could not start.
inline bool modsRunAndWait(int& exitCode) {
    std::wstring exe(32768, L'\0');  // the longest path Windows has
    const DWORD n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    if (n == 0 || n >= exe.size())
        return false;
    exe.resize(n);
    // The command line minus its first token (quoted or not), behind the exe's quoted path.
    const wchar_t* rest = GetCommandLineW();
    if (*rest == L'"') {
        ++rest;
        while (*rest && *rest != L'"')
            ++rest;
        if (*rest)
            ++rest;
    } else {
        while (*rest && *rest != L' ' && *rest != L'\t')
            ++rest;
    }
    std::wstring cmd = L"\"" + exe + L"\"" + rest;
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim = {};
        lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &lim, sizeof lim);
    }
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si,
                        &pi)) {
        std::fprintf(stderr, "[mods] could not restart (error %u)\n", static_cast<std::uint32_t>(GetLastError()));
        if (job)
            CloseHandle(job);
        return false;
    }
    if (job)
        AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (job)
        CloseHandle(job);
    exitCode = static_cast<int>(code);
    return true;
}
#endif

// main()'s last call, after the whole shutdown, when the Mods page asked for a restart: the exit code main returns. The
// Android app is started again by RestartActivity.
inline int modsRestart([[maybe_unused]] char** argv) {
#if defined(__ANDROID__) && AOM_ANDROID_APK
    const bool again = androidRestartApp();
    std::fprintf(stderr, "[mods] restarting the app%s\n", again ? "" : " failed: it only closes");
    return 0;
#else
#ifdef _WIN32
    if (const char* c = std::getenv(kModsChildEnv); c && std::strcmp(c, "1") == 0)
        return kModsRestartExitCode;
    modsRestartPadScript();
    ::kernel::debug::noteRunEnded();
    hostSetEnv(kModsChildEnv, "1");
    int code = kModsRestartExitCode;
    while (code == kModsRestartExitCode) {
        std::fprintf(stderr, "[mods] restarting\n");
        std::fflush(stderr);
        if (!modsRunAndWait(code))
            return 1;
    }
    return code;
#else
    modsRestartPadScript();
    ::kernel::debug::noteRunEnded();
    char self[4096];
#ifdef __APPLE__
    std::uint32_t size = sizeof self;
    if (_NSGetExecutablePath(self, &size) != 0)
        return 1;
#else
    const ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0)
        return 1;
    self[n] = 0;
#endif
    std::fprintf(stderr, "[mods] restarting\n");
    std::fflush(stderr);
    execv(self, argv);
    std::fprintf(stderr, "[mods] could not restart %s\n", self);
    return 1;
#endif
#endif
}

}  // namespace platform
}  // namespace kernel
